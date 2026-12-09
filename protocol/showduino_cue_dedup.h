#pragma once
// Showduino cue deduplication (round-2 cue-policy workstream).
//
// Problem (AUD-C01, audit §4 stages 4/5/8): a retry is unsafe in general
// because no receiver deduplicates. A lost ACK makes the sender retry a
// cue that already executed: a duplicated PLAY restarts the cue, a
// duplicated PULSE restarts the pulse, a stale PLAY replayed after STOP
// resurrects audio. This header is the single dedup rule every cue
// receiver applies:
//
//   * Every cue that can be retried carries a non-zero sequence number
//     (the routed seq assigned by the P4 link layer, or the Director's
//     indexed-transfer frame seq). Sequence 0 means "local / manual /
//     unsequenced" and is always executed, exactly as today.
//   * A receiver keeps a small ring of recently seen (seq, command)
//     pairs. A repeat of a pair already seen is a DUPLICATE: the receiver
//     re-sends its acknowledgement (ACCEPTED / IDLE / STATUS as the family
//     already does) WITHOUT executing the cue again — that is what makes
//     a lost-ACK retry safe.
//   * The same seq with a different command is STALE (a seq reuse /
//     replay of an old cue against a newer one): never execute, report
//     FAILED:<seq>:STALE.
//   * A seq older than everything seen (and not in the ring) is STALE.
//   * Sequence numbers wrap at 2^32; "newer" is the usual half-range
//     comparison, matching protocol/showduino_audio_execution.h.
//
// The ring holds 32 entries: a pixel clip compiles to up to 11 commands,
// so one clip's retries stay in the window, and several clips landing on
// one timestamp are covered. Receivers that already dedup one command
// (Audio Node execution Session) keep that mechanism for the foreground
// PLAY path and use this one for the other commands (VOLUME / STOP /
// SHOW:PAUSE) that the Session does not cover.
//
// Retry pacing on the sender side (CueRetry): fixed 500 ms between
// attempts, bounded by the policy's maxRetries — a retry is a second
// chance for a lost packet, not a loop. The sender never re-sends a cue
// whose receipt arrived late: it checks the receipt table first.
#include <stdint.h>
#include <stddef.h>
#include <string.h>

namespace ShowduinoCueDedup {

inline bool seqNewer(uint32_t a, uint32_t b) {
  const uint32_t delta = a - b;
  return delta != 0 && delta < 0x80000000u;
}

inline uint32_t fingerprint(const char *command) {
  // FNV-1a, 32-bit. Cheap, no tables, good enough to tell two different
  // commands sharing one seq apart (the STALE case).
  uint32_t h = 2166136261u;
  if (!command) return h;
  for (const unsigned char *p = (const unsigned char *)command; *p; ++p) {
    h ^= *p;
    h *= 16777619u;
  }
  return h;
}

enum class DedupResult : uint8_t {
  Execute = 0,    // first sight of this (seq, command): execute it
  Duplicate = 1,  // same (seq, command) seen before: re-ACK, do not execute
  Stale = 2,      // seq reused for another command, or older than the window
};

// Per-receiver dedup table. One instance per node / per command family
// that executes cues. Not thread-safe; call from the node's command path.
struct CueDedup {
  static constexpr size_t kCapacity = 32;
  struct Entry {
    uint32_t seq = 0;
    uint32_t fp = 0;
  };
  Entry entries[kCapacity] = {};
  size_t next = 0;
  uint32_t highWater = 0;
  bool haveHighWater = false;

  void clear() {
    for (auto &e : entries) e = Entry{};
    next = 0;
    highWater = 0;
    haveHighWater = false;
  }

  // seq == 0: unsequenced (local / manual / web) — always execute.
  DedupResult shouldExecute(uint32_t seq, const char *command) {
    if (seq == 0 || !command || !command[0]) return DedupResult::Execute;
    const uint32_t fp = fingerprint(command);
    for (const auto &e : entries) {
      if (e.seq == seq) {
        return e.fp == fp ? DedupResult::Duplicate : DedupResult::Stale;
      }
    }
    if (haveHighWater && !seqNewer(seq, highWater)) {
      return DedupResult::Stale;
    }
    entries[next] = Entry{seq, fp};
    next = (next + 1) % kCapacity;
    highWater = seq;
    haveHighWater = true;
    return DedupResult::Execute;
  }

  bool seen(uint32_t seq) const {
    for (const auto &e : entries) {
      if (e.seq == seq) return true;
    }
    return false;
  }

  // Peek without recording: what WOULD shouldExecute() return for this
  // (seq, command)? Round-3 M08 uses this so a resume is recorded only
  // once it is actually sent: a resume deferred (execution session not
  // ready yet) must stay re-issuable, while a resume already on the
  // wire is a Duplicate if a second snapshot asks for it again.
  DedupResult peek(uint32_t seq, const char *command) const {
    if (seq == 0 || !command || !command[0]) return DedupResult::Execute;
    const uint32_t fp = fingerprint(command);
    for (const auto &e : entries) {
      if (e.seq == seq) {
        return e.fp == fp ? DedupResult::Duplicate : DedupResult::Stale;
      }
    }
    if (haveHighWater && !seqNewer(seq, highWater)) {
      return DedupResult::Stale;
    }
    return DedupResult::Execute;
  }
};

// Sender-side retry pacing for one cue: bounded attempts, 500 ms apart.
// The caller owns the actual re-send; this only answers "may I retry
// yet, and have I run out?" A cue whose receipt arrived late must not
// be re-sent at all — the caller checks its receipt table before asking.
struct CueRetry {
  static constexpr uint32_t kRetryIntervalMs = 500;
  uint8_t attemptsMade = 0;  // attempts already sent (first send = 1)
  uint8_t maxRetries = 0;    // from ShowduinoCuePolicy::maxRetries(class)
  uint32_t lastAttemptMs = 0;
  bool started = false;

  void begin(uint8_t retries, uint32_t nowMs) {
    maxRetries = retries;
    attemptsMade = 1;
    lastAttemptMs = nowMs;
    started = true;
  }
  bool exhausted() const {
    return !started || attemptsMade > maxRetries;
  }
  // True once the retry interval has elapsed and attempts remain.
  bool retryDue(uint32_t nowMs) const {
    if (exhausted()) return false;
    return (uint32_t)(nowMs - lastAttemptMs) >= kRetryIntervalMs;
  }
  // Call when the retry is actually sent.
  void noteRetry(uint32_t nowMs) {
    ++attemptsMade;
    lastAttemptMs = nowMs;
  }
  uint8_t attemptsRemaining() const {
    if (!started || attemptsMade > maxRetries) return 0;
    return (uint8_t)(maxRetries - attemptsMade + 1);
  }
};

}  // namespace ShowduinoCueDedup

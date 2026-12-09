#pragma once
// Showduino node reconnection + state reconciliation (Round 3, AUD-M08).
//
// Problem (audit §4.3, AUD-M08): when a node drops out and comes back,
// the P4 only re-granted ownership and polled STATUS. Cues fired during
// the outage were gone, and a node that kept playing through the outage
// (a LOOP the P4 thinks stopped, a MOSFET channel left on, a lamp flame
// still burning) was never corrected — the 2 s STATUS poll reports state
// but does not reconcile it. Round 2 added a loud warning on reconnect
// when the Audio Node reported PLAYING/LOOPING; this header is the full
// handshake that warning was waiting for.
//
// Handshake (P4 is the authoritative show engine; the node never decides
// what the show wants):
//   1. Node (re)connects: ANNOUNCE. The P4 re-grants ownership, starts a
//      fresh epoch for that node (see NodeSeqEpoch) and sends the
//      reconcile query (<family>:RECONCILE).
//   2. Node replies with one snapshot line (RECONCILE:SNAPSHOT:...):
//      its identity, the last routed seq it processed, its view of the
//      show clock, its emergency flag, and its current outputs
//      (audio state + asset, pixel segments, lamp FX, MOSFET levels).
//      The query is read-only and is answered even while the node's
//      emergency is latched — the P4 needs the snapshot most then.
//      A node that never answers (old firmware) times out after 2 s
//      and the P4 falls back to the Round-2 behaviour (STATUS poll +
//      loud warning); see ReconcileSession.
//   3. The P4 runs reconcileNode() against what the active production
//      wants right now (ExpectedState, built by the P4 link from the
//      last cue it dispatched for that node) and the current show phase.
//      The outcome is a short list of corrective commands plus
//      diagnostics: what was kept, stopped, resumed, skipped and why.
//   4. Corrective commands go out as ordinary sequenced cues through
//      the link's normal route path, so they get receipts and the
//      existing dedup (protocol/showduino_cue_dedup.h) — no second
//      dedup scheme is invented here. The outcome is published to the
//      Director and Studio (NODE:RECONCILE:<family>:... + JSON fields)
//      so the operator can see what happened and why.
//
// Rules the reconciler enforces (see docs/node-reconciliation-protocol.md):
//   * Stale outputs are stopped, never left running because the P4
//     "didn't know": audio PLAYING/LOOPING the wrong asset (or any
//     asset when nothing is wanted), pixel segments when none are
//     wanted, a lamp FX that is not the wanted one, MOSFET channels
//     on that are not wanted (or past their pulse deadline).
//   * Expired cues are never replayed. A one-shot PLAY is never
//     re-issued: the P4 cannot prove it did not already play, so
//     replaying risks a double-fire. Only *continuing* outputs still
//     wanted at the current show time (a LOOP bed, a pixel effect, a
//     lamp FX) are re-issued, and only when the snapshot proves the
//     node is NOT already doing them.
//   * Duplicates are prevented with the existing primitives: a resume
//     is issued with a fresh seq (never a pre-outage seq — those are
//     dead once the epoch turns, see NodeSeqEpoch), and a resume the
//     P4 already issued this epoch is recognised as a Duplicate and
//     skipped, so a repeated snapshot cannot double-fire.
//   * A safety-critical output is NEVER automatically restored. A
//     MOSFET channel that is wanted but off stays off; the outcome
//     records RefuseSafetyRestore and needsOperator. Re-energising
//     needs a fresh authorisation (a fresh cue from the operator or a
//     fresh show), never the reconciler.
//   * Reconciliation commands that conflict with an emergency are
//     rejected: while the P4 is latched or the node reports emergency,
//     every active output is stopped, nothing is resumed or restored,
//     and no clock resync is sent. EMERGENCY_CLEAR does not clear
//     anything here — a fresh START is required (Round-2 latch rule).
//   * Per show phase: RUNNING reconciles fully; PAUSED stops stale
//     outputs, resyncs the clock to the frozen show time, and DEFERS
//     any resume until the operator resumes (a resume would advance
//     the show); STOPPED stops everything still running; EMERGENCY
//     stops everything and refuses every restore.
//   * A node whose identity does not match the one the P4 expects on
//     that link is not reconciled: its outputs are stopped (the safe
//     direction) and the operator is flagged.
//   * The show clock is resynced when the node's view disagrees with
//     the P4 by more than 1 s, or the node reports no clock at all
//     (and understands SHOW:CLOCK). A node that does not understand
//     the clock is flagged for the operator.
//
// What this header deliberately does NOT do:
//   * It does not know the show. The caller builds ExpectedState.
//     A link that cannot prove what is wanted builds an empty
//     expectation (haveWanted=false is not representable — instead the
//     caller passes wanted=false for every output), and the reconciler
//     then only stops stale outputs and resyncs the clock.
//   * It does not decide pixel *effect identity*: the snapshot carries
//     a segment count, not effect names (the C3 engine reports counts),
//     so a pixel node running the wrong effect with the same segment
//     count looks identical to the right one. That is a documented
//     limitation, bench-checked, not a silent gap.
//   * It is pure logic: no Arduino, no millis(), no String. The P4
//     links own the wall clock, the seq counter and the wire. Host
//     tests: tools/production-tests/test_node_reconcile.cpp.
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdio.h>

#include "showduino_cue_dedup.h"
#include "showduino_cue_policy.h"
#include "showduino_show_runtime.h"

namespace ShowduinoNodeReconcile {

// Show phase at reconcile time. Mapped from the P4's authoritative
// ShowState by phaseForShowState(); the P4 links track it from the
// show-clock broadcasts they route (CLOCK/PAUSE/RESUME), the output
// reset choke point (showResetOutputs -> OnShowStopped) and the
// emergency latch. Anything that is not RUNNING/PAUSED/EMERGENCY is
// STOPPED: an idle, loaded-but-not-started, finished or errored show
// wants no node output running.
enum class ShowPhase : uint8_t {
  Stopped = 0,
  Running = 1,
  Paused = 2,
  Emergency = 3,
};

inline ShowPhase phaseForShowState(ShowState s) {
  switch (s) {
    case SHOW_STATE_RUNNING: return ShowPhase::Running;
    case SHOW_STATE_PAUSED: return ShowPhase::Paused;
    case SHOW_STATE_EMERGENCY_STOP: return ShowPhase::Emergency;
    default: return ShowPhase::Stopped;
  }
}

inline const char *phaseName(ShowPhase p) {
  switch (p) {
    case ShowPhase::Running: return "RUNNING";
    case ShowPhase::Paused: return "PAUSED";
    case ShowPhase::Emergency: return "EMERGENCY";
    default: return "STOPPED";
  }
}

enum class NodeKind : uint8_t {
  Audio = 0,
  Pixel = 1,
  Lamp = 2,
  Mosfet = 3,
  Emergency = 4,  // no reconcilable outputs; never reconciled, see below
  Unknown = 5,
};

inline bool parseKind(const char *text, NodeKind &out) {
  if (!text) return false;
  if (!strcmp(text, "AUDIO")) { out = NodeKind::Audio; return true; }
  if (!strcmp(text, "PIXEL")) { out = NodeKind::Pixel; return true; }
  if (!strcmp(text, "LAMP")) { out = NodeKind::Lamp; return true; }
  if (!strcmp(text, "MOSFET")) { out = NodeKind::Mosfet; return true; }
  if (!strcmp(text, "EMERGENCY")) { out = NodeKind::Emergency; return true; }
  return false;
}

inline const char *kindName(NodeKind k) {
  switch (k) {
    case NodeKind::Audio: return "AUDIO";
    case NodeKind::Pixel: return "PIXEL";
    case NodeKind::Lamp: return "LAMP";
    case NodeKind::Mosfet: return "MOSFET";
    case NodeKind::Emergency: return "EMERGENCY";
    default: return "UNKNOWN";
  }
}

// ---------------------------------------------------------------------------
// Node snapshot: one RECONCILE:SNAPSHOT line from the node.
// Wire format (body after the NODE:<FAMILY>: prefix; fields are
// KEY=VALUE tokens separated by ':', unknown keys are ignored so old
// and new firmware stay parseable):
//   RECONCILE:SNAPSHOT:<KIND>:ID=<id>:LASTSEQ=<n>:SHOWMS=<n>:EM=<0|1>
//     :CLOCK=<0|1>:<kind fields>
// Kind fields:
//   AUDIO : STATE=<IDLE|PLAYING|LOOPING|PAUSED|FAULT|EMERGENCY>
//           :ASSET=<file|->[:PIXSEG=<n>]
//   PIXEL : SEGMENTS=<n>:BRIGHTNESS=<n>
//   LAMP  : FX=<name|->:ACTIVE=<0|1>
//   MOSFET: O=<a>,<b>,<c>,<d>   (levels 0..100 per channel)
// LASTSEQ is the last routed seq the node processed (0 = unknown: the
// node does not track it, or it rebooted before processing any cue).
// SHOWMS is the node's view of show time from its show clock (absent
// = the node has never been synced). CLOCK=1 means the node understands
// SHOW:CLOCK/PAUSE/RESUME (all current node firmware does; 0 is old
// firmware and is flagged to the operator).
// ---------------------------------------------------------------------------
struct NodeSnapshot {
  bool valid = false;
  NodeKind kind = NodeKind::Unknown;
  char nodeId[24] = "";
  uint32_t lastSeq = 0;
  bool haveLastSeq = false;
  uint32_t showMs = 0;
  bool haveShowMs = false;
  bool emergency = false;
  bool clockCapable = false;
  // Audio.
  char audioState[16] = "";
  char audioAsset[64] = "";
  bool audioActive = false;
  bool audioLooping = false;
  // Pixel (C3 node, or the Audio Node's GPIO22 pixel line, which the
  // audio snapshot reports as PIXSEG).
  uint8_t pixelActiveSegments = 0;
  bool pixelActive = false;
  uint8_t pixelBrightness = 255;
  // Lamp.
  char lampFx[24] = "";
  bool lampActive = false;
  // MOSFET.
  uint8_t mosfetLevels[4] = {0, 0, 0, 0};
  bool mosfetAnyOn = false;
  char parseError[48] = "";
};

namespace detail {
inline bool parseU32(const char *text, uint32_t &out) {
  if (!text || !*text) return false;
  uint32_t v = 0;
  for (const char *p = text; *p; ++p) {
    if (*p < '0' || *p > '9') return false;
    v = v * 10u + (uint32_t)(*p - '0');
  }
  out = v;
  return true;
}

inline void copyToken(char *dst, size_t dstLen, const char *src, size_t n) {
  if (!dst || dstLen == 0) return;
  if (n >= dstLen) n = dstLen - 1;
  memcpy(dst, src, n);
  dst[n] = '\0';
}
}  // namespace detail

// Parses a snapshot body. `line` is the report body after the
// NODE:<FAMILY>: prefix, e.g.
//   "RECONCILE:SNAPSHOT:AUDIO:ID=AUDIO-01:LASTSEQ=87:SHOWMS=45200:
//    EM=0:CLOCK=1:STATE=LOOPING:ASSET=bed.wav"
// Returns false (valid=false, parseError set) for anything malformed;
// the caller then falls back to the Round-2 STATUS poll + warning and
// flags the operator — it must never act on a half-parsed snapshot.
inline bool parseSnapshot(const char *line, NodeSnapshot &out) {
  out = NodeSnapshot{};
  if (!line || !*line) {
    strncpy(out.parseError, "EMPTY", sizeof(out.parseError) - 1);
    return false;
  }
  static const char kPrefix[] = "RECONCILE:SNAPSHOT:";
  const size_t kPrefixLen = sizeof(kPrefix) - 1;
  if (strncmp(line, kPrefix, kPrefixLen) != 0) {
    strncpy(out.parseError, "BAD_PREFIX", sizeof(out.parseError) - 1);
    return false;
  }
  const char *p = line + kPrefixLen;
  const char *colon = strchr(p, ':');
  if (!colon) {
    strncpy(out.parseError, "NO_KIND", sizeof(out.parseError) - 1);
    return false;
  }
  char kindTok[16] = "";
  detail::copyToken(kindTok, sizeof(kindTok), p, (size_t)(colon - p));
  if (!parseKind(kindTok, out.kind)) {
    strncpy(out.parseError, "BAD_KIND", sizeof(out.parseError) - 1);
    return false;
  }
  // Tokenise the KEY=VALUE tail in place on a bounded copy. Snapshot
  // lines are short (< 180 chars on the wire); anything longer is
  // refused rather than truncated into a different snapshot.
  char buf[200];
  const size_t tailLen = strlen(colon + 1);
  if (tailLen >= sizeof(buf)) {
    strncpy(out.parseError, "TOO_LONG", sizeof(out.parseError) - 1);
    return false;
  }
  strcpy(buf, colon + 1);
  // MAC-based identities (Audio and C3 Lamp) contain the field delimiter.
  // Protect the five internal colons of a complete MAC before tokenising,
  // then copy the original identity when its ID field is encountered.
  char macId[18] = "";
  char *macValue = nullptr;
  for (char *field = buf; field && *field; ) {
    if (!strncmp(field, "ID=", 3)) {
      char *value = field + 3;
      if (strlen(value) >= 17 && (value[17] == ':' || value[17] == '\0')) {
        bool mac = true;
        for (size_t i = 0; i < 17; ++i) {
          const char c = value[i];
          if (i % 3 == 2) {
            if (c != ':') mac = false;
          } else if (!((c >= '0' && c <= '9') ||
                       (c >= 'A' && c <= 'F') || (c >= 'a' && c <= 'f'))) {
            mac = false;
          }
        }
        if (mac) {
          memcpy(macId, value, 17);
          macId[17] = '\0';
          macValue = value;
          for (size_t i = 2; i < 17; i += 3) value[i] = '-';
        }
      }
      break;
    }
    field = strchr(field, ':');
    if (field) ++field;
  }
  char *save = nullptr;
  bool sawId = false;
  bool sawMosfetLevels = false;
  for (char *tok = strtok_r(buf, ":", &save); tok; tok = strtok_r(nullptr, ":", &save)) {
    char *eq = strchr(tok, '=');
    if (!eq || eq == tok) continue;  // unknown / keyless token: ignore
    *eq = '\0';
    const char *key = tok;
    const char *val = eq + 1;
    uint32_t n = 0;
    if (!strcmp(key, "ID")) {
      if (sawId) {
        strncpy(out.parseError, "DUPLICATE_ID", sizeof(out.parseError) - 1);
        return false;
      }
      const char *identity = val == macValue ? macId : val;
      detail::copyToken(out.nodeId, sizeof(out.nodeId), identity, strlen(identity));
      sawId = true;
    } else if (!strcmp(key, "LASTSEQ")) {
      if (detail::parseU32(val, n) && n != 0) {
        // LASTSEQ=0 means "unknown" (node tracks none, or rebooted
        // before processing any cue) — not a real seq.
        out.lastSeq = n;
        out.haveLastSeq = true;
      }
    } else if (!strcmp(key, "SHOWMS")) {
      if (detail::parseU32(val, n)) {
        out.showMs = n;
        out.haveShowMs = true;
      }
    } else if (!strcmp(key, "EM")) {
      out.emergency = (val[0] == '1');
    } else if (!strcmp(key, "CLOCK")) {
      out.clockCapable = (val[0] == '1');
    } else if (!strcmp(key, "STATE")) {
      detail::copyToken(out.audioState, sizeof(out.audioState), val, strlen(val));
    } else if (!strcmp(key, "ASSET")) {
      if (strcmp(val, "-") != 0) {
        detail::copyToken(out.audioAsset, sizeof(out.audioAsset), val, strlen(val));
      }
    } else if (!strcmp(key, "SEGMENTS") || !strcmp(key, "PIXSEG")) {
      if (detail::parseU32(val, n) && n <= 255) {
        out.pixelActiveSegments = (uint8_t)n;
        out.pixelActive = n != 0;
      }
    } else if (!strcmp(key, "BRIGHTNESS")) {
      if (detail::parseU32(val, n) && n <= 255) out.pixelBrightness = (uint8_t)n;
    } else if (!strcmp(key, "FX")) {
      if (strcmp(val, "-") != 0) {
        detail::copyToken(out.lampFx, sizeof(out.lampFx), val, strlen(val));
      }
    } else if (!strcmp(key, "ACTIVE")) {
      out.lampActive = (val[0] == '1');
    } else if (!strcmp(key, "O")) {
      if (sawMosfetLevels) {
        strncpy(out.parseError, "DUPLICATE_LEVELS", sizeof(out.parseError) - 1);
        return false;
      }
      sawMosfetLevels = true;
      // MOSFET levels "a,b,c,d" — each 0..100, else the whole field
      // is refused (a half-parsed level set must not drive a stop
      // decision for the wrong channel).
      uint8_t lv[4] = {0, 0, 0, 0};
      bool ok = true;
      const char *q = val;
      for (int i = 0; i < 4; ++i) {
        char num[8] = "";
        size_t k = 0;
        while (*q && *q != ',' && k + 1 < sizeof(num)) num[k++] = *q++;
        num[k] = '\0';
        uint32_t v = 0;
        if (!detail::parseU32(num, v) || v > 100) { ok = false; break; }
        lv[i] = (uint8_t)v;
        if (i < 3) {
          if (*q != ',') { ok = false; break; }
          ++q;
        }
      }
      if (!ok || *q != '\0') {
        strncpy(out.parseError, "BAD_LEVELS", sizeof(out.parseError) - 1);
        return false;
      }
      for (int i = 0; i < 4; ++i) out.mosfetLevels[i] = lv[i];
      out.mosfetAnyOn = (lv[0] || lv[1] || lv[2] || lv[3]);
    }
    // Any other KEY is ignored: forward compatibility with newer nodes.
  }
  if (!sawId) {
    strncpy(out.parseError, "NO_ID", sizeof(out.parseError) - 1);
    return false;
  }
  if (out.kind == NodeKind::Mosfet && !sawMosfetLevels) {
    strncpy(out.parseError, "MISSING_LEVELS", sizeof(out.parseError) - 1);
    return false;
  }
  out.audioActive = !strcmp(out.audioState, "PLAYING") ||
                    !strcmp(out.audioState, "LOOPING") ||
                    !strcmp(out.audioState, "PAUSED");
  out.audioLooping = !strcmp(out.audioState, "LOOPING");
  out.valid = true;
  return true;
}

// ---------------------------------------------------------------------------
// What the P4 wants this node to be doing right now. Built by the P4
// link from the last cue it dispatched for the node — the link is the
// only place that knows. A wanted output that is not live any more
// (untilMs != 0 and showMsNow >= untilMs) counts as expired.
//   audioCommand / pixelCommand / lampCommand are the exact wire lines
//     to (re)issue, e.g. "AUDIO:NODE:LOOP:bed.wav". The reconciler only
//     ever re-issues them when the snapshot proves the node is NOT
//     already doing that output.
//   audioLoop distinguishes a resumable LOOP bed from a one-shot PLAY:
//     a PLAY is never re-issued (see the header rules).
//   mosfetLevels are wanted levels used ONLY to tell a wanted ON
//     channel (keep it) from a stale one (stop it). They are never
//     re-issued: safety outputs are never automatically restored.
// ---------------------------------------------------------------------------
struct WantedOutput {
  bool audioWanted = false;
  bool audioLoop = false;  // true: LOOP bed (resumable); false: one-shot PLAY
  char audioAsset[64] = "";
  char audioCommand[96] = "";
  bool pixelWanted = false;
  char pixelCommand[96] = "";
  bool lampWanted = false;
  char lampFx[24] = "";
  char lampCommand[96] = "";
  bool mosfetWanted = false;
  uint8_t mosfetLevels[4] = {0, 0, 0, 0};
  // Show time until which the wanted set is live; 0 = until the show
  // ends or a later cue changes it.
  uint32_t untilMs = 0;
};

struct ExpectedState {
  NodeKind kind = NodeKind::Unknown;
  char nodeId[24] = "";
  WantedOutput wanted;
};

inline bool wantedLive(const WantedOutput &w, uint32_t showMsNow) {
  return w.untilMs == 0 || showMsNow < w.untilMs;
}

// ---------------------------------------------------------------------------
// Per-node sequence epoch (P4 side). The node's dedup table is wiped by
// a reboot, and the P4's outstanding receipts for that node are gone
// with the outage ("cues fired during the outage are gone", audit
// §4.3). So on every offline -> online transition the P4 turns the
// epoch: pre-outage seqs are dead and must never be re-sent, and the
// resume-issued table is cleared. A resume always uses a FRESH seq
// allocated by the link after the epoch turned; re-sending an old seq
// at a rebooted node would execute a cue the node has no memory of,
// and re-sending it at a merely-flapped node would double-fire if the
// original execution's ACK was the packet that was lost.
// nodeLastSeq records the last routed seq the node reports in its
// snapshot: nodeSaw(seq) answers "did the node process this cue?" and
// is how the P4 tells a cue that executed (keep / do not re-issue)
// from one that never arrived.
// ---------------------------------------------------------------------------
struct NodeSeqEpoch {
  uint32_t epoch = 0;
  ShowduinoCueDedup::CueDedup issued;  // resume commands issued this epoch
  uint32_t nodeLastSeq = 0;
  bool haveNodeLastSeq = false;

  void noteReconnect() {
    ++epoch;
    issued.clear();
    nodeLastSeq = 0;
    haveNodeLastSeq = false;
  }
  void noteSnapshot(uint32_t lastSeq) {
    nodeLastSeq = lastSeq;
    haveNodeLastSeq = true;
  }
  // True when seq is not newer than the last seq the node processed
  // (half-range compare, matching CueDedup::seqNewer). seq 0 means
  // "unsequenced" and is never "seen".
  bool nodeSaw(uint32_t seq) const {
    if (!haveNodeLastSeq || seq == 0) return false;
    if (seq == nodeLastSeq) return true;
    return !ShowduinoCueDedup::seqNewer(seq, nodeLastSeq);
  }
  // Dedup guard for resumes issued this epoch: first sight Executes
  // (and records), a repeat is a Duplicate (re-issue must be skipped),
  // a reused seq for another command is Stale.
  ShowduinoCueDedup::DedupResult shouldResume(uint32_t seq, const char *command) {
    return issued.shouldExecute(seq, command);
  }
  // Peek without recording (see CueDedup::peek): would this resume be
  // a Duplicate? The reconciler peeks; the link records the resume
  // with noteResumeSent() only once it is actually on the wire, so a
  // deferred resume stays re-issuable.
  ShowduinoCueDedup::DedupResult peekResume(uint32_t seq, const char *command) const {
    return issued.peek(seq, command);
  }
  void noteResumeSent(uint32_t seq, const char *command) {
    (void)issued.shouldExecute(seq, command);
  }
};

// ---------------------------------------------------------------------------
// Reconcile session: the P4-side wait for the snapshot. The query is
// sent on ANNOUNCE; the snapshot must arrive within kTimeoutMs or the
// P4 falls back to the Round-2 behaviour (STATUS poll + loud warning)
// and flags the operator — an old-firmware node that never answers
// RECONCILE must not stall the show.
// ---------------------------------------------------------------------------
struct ReconcileSession {
  enum State : uint8_t { Idle = 0, AwaitingSnapshot = 1, Complete = 2, TimedOut = 3 };
  static constexpr uint32_t kTimeoutMs = 2000;
  State state = Idle;
  uint32_t queryMs = 0;

  void begin(uint32_t nowMs) {
    state = AwaitingSnapshot;
    queryMs = nowMs;
  }
  // True when a snapshot arriving now completes the wait.
  bool onSnapshot(uint32_t /*nowMs*/) {
    if (state != AwaitingSnapshot) return false;
    state = Complete;
    return true;
  }
  // True only on the tick that trips the timeout.
  bool tick(uint32_t nowMs) {
    if (state != AwaitingSnapshot) return false;
    if ((uint32_t)(nowMs - queryMs) >= kTimeoutMs) {
      state = TimedOut;
      return true;
    }
    return false;
  }
  void reset() { state = Idle; queryMs = 0; }
  bool awaiting() const { return state == AwaitingSnapshot; }
};

// ---------------------------------------------------------------------------
// Outcome.
// ---------------------------------------------------------------------------
enum class ActionKind : uint8_t {
  Keep = 0,              // node output matches what is wanted; no command
  StopOutput = 1,        // command stops a stale output
  ResyncClock = 2,       // command resyncs the node's show clock
  ResumeOutput = 3,      // command re-issues a wanted continuing output
  SkipExpired = 4,       // a resume was due but its window has passed
  SkipDuplicate = 5,     // a resume was already issued this epoch
  SkipStale = 6,         // a resume seq was reused for another command
  RefuseSafetyRestore = 7,  // a wanted safety output is off; stays off
  RejectEmergencyConflict = 8,  // a restore/resume refused: emergency active
  DeferToResume = 9,     // a resume is due but the show is paused
  Note = 10,             // diagnostics only; no command, no state change
};

struct ReconcileAction {
  ActionKind kind = ActionKind::Note;
  char command[96] = "";  // wire line to send; "" when no command
  char reason[80] = "";
  ShowduinoCuePolicy::CueClass cls = ShowduinoCuePolicy::CueClass::Decorative;
};

struct ReconcileOutcome {
  ReconcileAction actions[8];
  uint8_t actionCount = 0;
  uint8_t stopped = 0;
  uint8_t kept = 0;
  uint8_t resumed = 0;
  uint8_t skipped = 0;
  uint8_t refused = 0;
  uint8_t rejected = 0;
  uint8_t deferred = 0;
  bool needsOperator = false;
  bool emergencyConflict = false;
  bool identityMismatch = false;
  char summary[192] = "";
};

namespace detail {
inline bool addAction(ReconcileOutcome &o, ActionKind kind, const char *command,
                      const char *reason, ShowduinoCuePolicy::CueClass cls) {
  if (o.actionCount >= 8) return false;
  ReconcileAction &a = o.actions[o.actionCount++];
  a.kind = kind;
  if (command) {
    strncpy(a.command, command, sizeof(a.command) - 1);
    a.command[sizeof(a.command) - 1] = '\0';
  } else {
    a.command[0] = '\0';
  }
  if (reason) {
    strncpy(a.reason, reason, sizeof(a.reason) - 1);
    a.reason[sizeof(a.reason) - 1] = '\0';
  } else {
    a.reason[0] = '\0';
  }
  a.cls = cls;
  switch (kind) {
    case ActionKind::StopOutput: ++o.stopped; break;
    case ActionKind::Keep: ++o.kept; break;
    case ActionKind::ResumeOutput: ++o.resumed; break;
    case ActionKind::SkipExpired:
    case ActionKind::SkipDuplicate:
    case ActionKind::SkipStale: ++o.skipped; break;
    case ActionKind::RefuseSafetyRestore: ++o.refused; break;
    case ActionKind::RejectEmergencyConflict: ++o.rejected; break;
    case ActionKind::DeferToResume: ++o.deferred; break;
    default: break;
  }
  return true;
}

inline void appendSummary(char *dst, size_t dstLen, const char *text) {
  if (!dst || dstLen == 0 || !text || !*text) return;
  const size_t used = strlen(dst);
  if (used + 2 >= dstLen) return;
  if (used) {
    dst[used] = ';';
    dst[used + 1] = ' ';
    dst[used + 2] = '\0';
  }
  strncat(dst, text, dstLen - strlen(dst) - 1);
}

// A resume candidate: only RUNNING may send it, only with a fresh seq,
// only once per epoch, and never for a safety output. Every refusal
// path records WHY so the operator (and the bench checklist) can see it.
// nextFresh is the link's fresh-seq counter: each emitted resume takes
// the next seq from it, so two resumes in one outcome never share a
// seq (sharing one would make the second look Stale in the dedup
// table). The link must stamp the j-th ResumeOutput action on the wire
// with freshSeqBase + j, in action order. The seq block is allocated
// ONCE PER EPOCH by the link (not once per reconcile run): a second
// snapshot in the same epoch reuses the same base, so a resume already
// sent is recognised as a Duplicate and skipped, while a resume that
// was deferred (never sent) is still re-issuable — the reconciler only
// PEEKS (NodeSeqEpoch::peekResume); the link records the resume with
// noteResumeSent() once it is actually on the wire.
inline void maybeResume(ReconcileOutcome &o, ShowPhase phase, NodeSeqEpoch *epoch,
                        uint32_t &nextFresh, const char *command, const char *what,
                        ShowduinoCuePolicy::CueClass cls, bool safety) {
  char reason[80];
  if (safety) {
    snprintf(reason, sizeof(reason), "SAFETY_NEVER_AUTO_RESTORE:%s", what);
    addAction(o, ActionKind::RefuseSafetyRestore, nullptr, reason,
              ShowduinoCuePolicy::CueClass::SafetyCritical);
    o.needsOperator = true;
    return;
  }
  if (phase == ShowPhase::Paused) {
    snprintf(reason, sizeof(reason), "DEFERRED_TO_RESUME:%s", what);
    addAction(o, ActionKind::DeferToResume, nullptr, reason, cls);
    return;
  }
  if (phase != ShowPhase::Running) {
    // STOPPED / EMERGENCY reach here only if the caller failed to
    // filter; never send a resume from those phases.
    snprintf(reason, sizeof(reason), "NOT_RESUMED_PHASE_%s:%s", phaseName(phase), what);
    addAction(o, ActionKind::Note, nullptr, reason, cls);
    return;
  }
  if (!epoch || nextFresh == 0) {
    snprintf(reason, sizeof(reason), "NO_FRESH_SEQ:%s", what);
    addAction(o, ActionKind::DeferToResume, nullptr, reason, cls);
    return;
  }
  const uint32_t seq = nextFresh++;
  // Peek only: recording happens in the link once the resume is
  // actually sent (see the maybeResume header comment). A deferred
  // resume is therefore still re-issuable on the next run.
  const ShowduinoCueDedup::DedupResult d =
      epoch ? epoch->peekResume(seq, command)
            : ShowduinoCueDedup::DedupResult::Execute;
  if (d == ShowduinoCueDedup::DedupResult::Duplicate) {
    snprintf(reason, sizeof(reason), "DUPLICATE_RESUME:%s", what);
    addAction(o, ActionKind::SkipDuplicate, nullptr, reason, cls);
    return;
  }
  if (d == ShowduinoCueDedup::DedupResult::Stale) {
    snprintf(reason, sizeof(reason), "STALE_RESUME_SEQ:%s", what);
    addAction(o, ActionKind::SkipStale, nullptr, reason, cls);
    return;
  }
  addAction(o, ActionKind::ResumeOutput, command, what, cls);
}
}  // namespace detail

// The reconciler. Pure function of (snapshot, expected, phase, show
// time, epoch, fresh seq for any resume). The caller sends every action
// with a non-empty command through its normal sequenced route path, in
// order, and publishes the outcome to Director/Studio.
//   freshSeqBase: the first seq of the link's fresh-seq block for this
//     EPOCH (allocated once per reconnect by the link, 8 seqs reserved:
//     at most 8 actions, so at most 8 resumes per outcome). The j-th
//     ResumeOutput action (in action order) must be stamped on the wire
//     with freshSeqBase + j — the reconciler's duplicate guard peeks
//     exactly those seqs, and the link records each one with
//     noteResumeSent() once it is sent. A second snapshot in the same
//     epoch reuses the same base, so an already-sent resume is skipped
//     as a Duplicate. 0 means "no seq available": resumes become
//     DeferToResume.
//   epoch: the link's per-node epoch; nullptr means "no epoch tracking
//     (test-only)": resumes are still emitted, but the duplicate guard
//     cannot run — production links always pass one.
inline ReconcileOutcome reconcileNode(const NodeSnapshot &snap, const ExpectedState &exp,
                                      ShowPhase phase, uint32_t showMsNow,
                                      NodeSeqEpoch *epoch, uint32_t freshSeqBase) {
  uint32_t nextFresh = freshSeqBase;
  using namespace ShowduinoCuePolicy;
  ReconcileOutcome o;
  char tmp[96];

  if (!snap.valid) {
    detail::addAction(o, ActionKind::Note, nullptr, "SNAPSHOT_UNPARSEABLE",
                      CueClass::ProductionCritical);
    snprintf(o.summary, sizeof(o.summary), "snapshot unparseable (%s); STATUS poll + operator check",
             snap.parseError[0] ? snap.parseError : "?");
    o.needsOperator = true;
    return o;
  }
  if (epoch) epoch->noteSnapshot(snap.haveLastSeq ? snap.lastSeq : 0);

  const bool emergency = (phase == ShowPhase::Emergency) || snap.emergency;
  if (emergency) o.emergencyConflict = true;

  // Identity: the node that came back must be the one the P4 expects
  // on this link. A wrong node is never reconciled into the show: its
  // outputs are stopped (the safe direction) and the operator is
  // flagged. A missing id on either side is not a mismatch — an old
  // node may report no id — but a present, different id is.
  bool mismatch = false;
  if (exp.nodeId[0] && snap.nodeId[0] && strcmp(exp.nodeId, snap.nodeId) != 0) mismatch = true;
  if (exp.kind != NodeKind::Unknown && snap.kind != NodeKind::Unknown &&
      exp.kind != snap.kind) {
    mismatch = true;
  }
  if (mismatch) {
    o.identityMismatch = true;
    o.needsOperator = true;
    detail::addAction(o, ActionKind::Note, nullptr, "IDENTITY_MISMATCH",
                      CueClass::ProductionCritical);
    detail::appendSummary(o.summary, sizeof(o.summary), "identity mismatch: outputs stopped, no resume");
  }

  const WantedOutput &w = exp.wanted;
  const bool live = wantedLive(w, showMsNow);
  // In an emergency, or when the show is stopped, nothing is "wanted":
  // every live output is stale by definition. A mismatched identity
  // likewise wants nothing: its outputs are stopped and nothing is
  // resumed (see the mismatch block above).
  const bool wantAudio =
      live && w.audioWanted && !emergency && phase != ShowPhase::Stopped && !mismatch;
  const bool wantPixel =
      live && w.pixelWanted && !emergency && phase != ShowPhase::Stopped && !mismatch;
  const bool wantLamp =
      live && w.lampWanted && !emergency && phase != ShowPhase::Stopped && !mismatch;
  const bool wantMosfet =
      live && w.mosfetWanted && !emergency && phase != ShowPhase::Stopped && !mismatch;

  // --- Audio ------------------------------------------------------------
  if (snap.kind == NodeKind::Audio) {
    if (snap.audioActive) {
      if (emergency || phase == ShowPhase::Stopped || !wantAudio) {
        detail::addAction(o, ActionKind::StopOutput, "AUDIO:NODE:STOP",
                          emergency ? "EMERGENCY_STOP_AUDIO"
                                    : (phase == ShowPhase::Stopped ? "SHOW_STOPPED_AUDIO"
                                                                   : "STALE_AUDIO"),
                          CueClass::ProductionCritical);
        detail::appendSummary(o.summary, sizeof(o.summary), "stopped stale audio");
      } else if (strcmp(snap.audioAsset, w.audioAsset) != 0) {
        // Wrong asset playing: stop it, then resume the wanted loop
        // (only a LOOP is resumable; a wrong one-shot is just stopped).
        detail::addAction(o, ActionKind::StopOutput, "AUDIO:NODE:STOP", "WRONG_ASSET_AUDIO",
                          CueClass::ProductionCritical);
        detail::appendSummary(o.summary, sizeof(o.summary), "stopped wrong-asset audio");
        if (w.audioLoop && w.audioCommand[0]) {
          detail::maybeResume(o, phase, epoch, nextFresh, w.audioCommand, w.audioAsset,
                              CueClass::ProductionCritical, false);
          detail::appendSummary(o.summary, sizeof(o.summary), "resumed wanted loop");
        }
      } else if (!strcmp(snap.audioState, "PAUSED") && phase == ShowPhase::Running) {
        // Node frozen mid-clip while the show runs: the clock RESUME
        // broadcast unfreezes it; send it explicitly here so the
        // reconcile does not wait for the next 5 s tick. Checked
        // before the loop-vs-once branch below: a paused LOOP is not
        // a once-play, it is a frozen loop.
        snprintf(tmp, sizeof(tmp), "AUDIO:NODE:SHOW:RESUME:%lu",
                 (unsigned long)showMsNow);
        detail::addAction(o, ActionKind::ResyncClock, tmp, "NODE_PAUSED_SHOW_RUNNING",
                          CueClass::ProductionCritical);
        detail::appendSummary(o.summary, sizeof(o.summary), "resumed paused node clock");
      } else if (w.audioLoop && !snap.audioLooping) {
        // Same asset, but playing once where the show wants a loop:
        // the bed would end early. Re-issue the LOOP (fresh seq); the
        // restart glitch is the documented price of a correct bed.
        detail::maybeResume(o, phase, epoch, nextFresh, w.audioCommand, w.audioAsset,
                            CueClass::ProductionCritical, false);
        detail::appendSummary(o.summary, sizeof(o.summary), "loop re-issued (was once)");
      } else {
        detail::addAction(o, ActionKind::Keep, nullptr, "AUDIO_MATCHES",
                          CueClass::ProductionCritical);
        detail::appendSummary(o.summary, sizeof(o.summary), "audio matches");
      }
    } else {
      // Node idle.
      if (emergency) {
        // Nothing running, nothing to stop; a resume is refused.
        detail::addAction(o, ActionKind::RejectEmergencyConflict, nullptr,
                          "EMERGENCY_NO_AUDIO_RESUME", CueClass::ProductionCritical);
        o.needsOperator = true;
      } else if (wantAudio && w.audioLoop && w.audioCommand[0]) {
        detail::maybeResume(o, phase, epoch, nextFresh, w.audioCommand, w.audioAsset,
                            CueClass::ProductionCritical, false);
        detail::appendSummary(o.summary, sizeof(o.summary), "loop resumed from idle");
      } else if (wantAudio && !w.audioLoop) {
        // A wanted one-shot PLAY is gone: it may already have played
        // before the outage, so it is never re-issued (double-fire).
        // The show continues; the operator sees the note.
        snprintf(tmp, sizeof(tmp), "ONE_SHOT_GONE:%s", w.audioAsset);
        detail::addAction(o, ActionKind::Note, nullptr, tmp, CueClass::ProductionCritical);
        detail::appendSummary(o.summary, sizeof(o.summary), "one-shot cue gone, not replayed");
      } else if (!live && w.audioWanted) {
        detail::addAction(o, ActionKind::SkipExpired, nullptr, "EXPIRED_AUDIO",
                          CueClass::ProductionCritical);
        detail::appendSummary(o.summary, sizeof(o.summary), "wanted audio expired");
      }
    }
    // The Audio Node's GPIO22 pixel line is part of the audio snapshot.
    if (snap.pixelActive) {
      if (!wantPixel) {
        detail::addAction(o, ActionKind::StopOutput, "AUDIO:NODE:PIXEL:BLACKOUT",
                          "STALE_AUDIO_PIXELS", CueClass::Decorative);
        detail::appendSummary(o.summary, sizeof(o.summary), "stopped stale audio-node pixels");
      } else {
        detail::addAction(o, ActionKind::Keep, nullptr, "AUDIO_PIXELS_MATCH",
                          CueClass::Decorative);
      }
    } else if (wantPixel && w.pixelCommand[0]) {
      if (phase == ShowPhase::Running || phase == ShowPhase::Paused) {
        detail::maybeResume(o, phase, epoch, nextFresh, w.pixelCommand, "AUDIO_PIXELS",
                            CueClass::Decorative, false);
      }
    }
  }

  // --- Pixel ------------------------------------------------------------
  if (snap.kind == NodeKind::Pixel) {
    if (snap.pixelActive) {
      if (emergency || phase == ShowPhase::Stopped || !wantPixel) {
        detail::addAction(o, ActionKind::StopOutput, "PIXEL:BLACKOUT",
                          emergency ? "EMERGENCY_BLACKOUT"
                                    : (phase == ShowPhase::Stopped ? "SHOW_STOPPED_PIXELS"
                                                                   : "STALE_PIXELS"),
                          CueClass::Decorative);
        detail::appendSummary(o.summary, sizeof(o.summary), "stopped stale pixels");
      } else {
        // Limitation (documented): the snapshot carries a segment
        // count, not effect names, so a wrong effect with the same
        // count is indistinguishable from the right one. Keep.
        detail::addAction(o, ActionKind::Keep, nullptr, "PIXELS_ACTIVE_MATCH",
                          CueClass::Decorative);
        detail::appendSummary(o.summary, sizeof(o.summary), "pixels active as wanted");
      }
    } else if (wantPixel && w.pixelCommand[0]) {
      detail::maybeResume(o, phase, epoch, nextFresh, w.pixelCommand, "PIXELS",
                          CueClass::Decorative, false);
      detail::appendSummary(o.summary, sizeof(o.summary), "pixel effect resumed from idle");
    } else if (!live && w.pixelWanted) {
      detail::addAction(o, ActionKind::SkipExpired, nullptr, "EXPIRED_PIXELS",
                        CueClass::Decorative);
      detail::appendSummary(o.summary, sizeof(o.summary), "wanted pixels expired");
    }
  }

  // --- Lamp ---------------------------------------------------------------
  if (snap.kind == NodeKind::Lamp) {
    if (snap.lampActive) {
      if (emergency || phase == ShowPhase::Stopped || !wantLamp) {
        detail::addAction(o, ActionKind::StopOutput, "LAMP:NODE:EXTINGUISH",
                          emergency ? "EMERGENCY_EXTINGUISH"
                                    : (phase == ShowPhase::Stopped ? "SHOW_STOPPED_LAMP"
                                                                   : "STALE_LAMP"),
                          CueClass::ProductionCritical);
        detail::appendSummary(o.summary, sizeof(o.summary), "stopped stale lamp");
      } else if (w.lampFx[0] && snap.lampFx[0] && strcmp(snap.lampFx, w.lampFx) != 0) {
        detail::addAction(o, ActionKind::StopOutput, "LAMP:NODE:EXTINGUISH",
                          "WRONG_LAMP_FX", CueClass::ProductionCritical);
        detail::appendSummary(o.summary, sizeof(o.summary), "stopped wrong lamp FX");
        if (w.lampCommand[0]) {
          detail::maybeResume(o, phase, epoch, nextFresh, w.lampCommand, w.lampFx,
                              CueClass::ProductionCritical, false);
        }
      } else {
        detail::addAction(o, ActionKind::Keep, nullptr, "LAMP_MATCHES",
                          CueClass::ProductionCritical);
        detail::appendSummary(o.summary, sizeof(o.summary), "lamp matches");
      }
    } else if (wantLamp && w.lampCommand[0]) {
      detail::maybeResume(o, phase, epoch, nextFresh, w.lampCommand, w.lampFx,
                          CueClass::ProductionCritical, false);
      detail::appendSummary(o.summary, sizeof(o.summary), "lamp resumed from idle");
    } else if (!live && w.lampWanted) {
      detail::addAction(o, ActionKind::SkipExpired, nullptr, "EXPIRED_LAMP",
                        CueClass::ProductionCritical);
      detail::appendSummary(o.summary, sizeof(o.summary), "wanted lamp expired");
    }
  }

  // --- MOSFET -------------------------------------------------------------
  // Safety outputs: stop stale ON channels immediately (the fail-safe
  // direction), keep wanted ones, and NEVER re-energise a channel that
  // is off. A wanted-but-off channel is RefuseSafetyRestore + operator.
  if (snap.kind == NodeKind::Mosfet) {
    for (int ch = 0; ch < 4; ++ch) {
      const uint8_t reported = snap.mosfetLevels[ch];
      const uint8_t wanted = wantMosfet ? w.mosfetLevels[ch] : 0;
      if (reported > 0) {
        if (emergency || phase == ShowPhase::Stopped || wanted == 0) {
          snprintf(tmp, sizeof(tmp), "MOSFET:NODE:OUT:%d:OFF", ch + 1);
          detail::addAction(o, ActionKind::StopOutput, tmp,
                            emergency ? "EMERGENCY_MOSFET_OFF"
                                      : (phase == ShowPhase::Stopped ? "SHOW_STOPPED_MOSFET"
                                                                     : "STALE_MOSFET"),
                            CueClass::SafetyCritical);
          detail::appendSummary(o.summary, sizeof(o.summary), "stopped stale MOSFET");
        } else if (reported != wanted) {
          // Wrong level: stop it (safe direction). Setting the wanted
          // level would be restoring a safety output — refused below
          // by the off-channel rule once it reports off.
          snprintf(tmp, sizeof(tmp), "MOSFET:NODE:OUT:%d:OFF", ch + 1);
          detail::addAction(o, ActionKind::StopOutput, tmp, "WRONG_MOSFET_LEVEL",
                            CueClass::SafetyCritical);
          detail::appendSummary(o.summary, sizeof(o.summary), "stopped wrong-level MOSFET");
        } else {
          detail::addAction(o, ActionKind::Keep, nullptr, "MOSFET_MATCHES",
                            CueClass::SafetyCritical);
        }
      } else if (wanted > 0) {
        // Wanted on, reported off: never re-energise automatically.
        snprintf(tmp, sizeof(tmp), "SAFETY_NEVER_AUTO_RESTORE:MOSFET_OUT_%d", ch + 1);
        detail::addAction(o, ActionKind::RefuseSafetyRestore, nullptr, tmp,
                          CueClass::SafetyCritical);
        o.needsOperator = true;
        detail::appendSummary(o.summary, sizeof(o.summary), "MOSFET restore refused (safety)");
      }
    }
    if (!live && w.mosfetWanted && !snap.mosfetAnyOn) {
      detail::addAction(o, ActionKind::SkipExpired, nullptr, "EXPIRED_MOSFET",
                        CueClass::SafetyCritical);
    }
  }

  // --- Emergency conflicts for anything still wanted ----------------------
  // A wanted output that was not resumed above because of the emergency
  // gets an explicit rejection record (the per-kind branches above
  // already refused MOSFET restores and audio resumes; this covers the
  // pixel/lamp resume paths when the phase is Emergency).
  if (emergency) {
    const bool anyWanted = w.audioWanted || w.pixelWanted || w.lampWanted || w.mosfetWanted;
    if (anyWanted && o.resumed == 0) {
      bool already = false;
      for (uint8_t i = 0; i < o.actionCount; ++i) {
        if (o.actions[i].kind == ActionKind::RejectEmergencyConflict) already = true;
      }
      if (!already) {
        detail::addAction(o, ActionKind::RejectEmergencyConflict, nullptr,
                          "EMERGENCY_NO_RESTORE", CueClass::ProductionCritical);
      }
    }
    o.needsOperator = true;
    detail::appendSummary(o.summary, sizeof(o.summary), "emergency: no restore, fresh START required");
  }

  // --- Show clock -----------------------------------------------------------
  // Resync when the node understands the clock and its view disagrees
  // with the P4 by more than 1 s (or it has never been synced) — but
  // never during an emergency (a sync must never look like a resume),
  // never when the show is stopped (START sends CLOCK:0 itself), and
  // never for a mismatched identity (not our node to sync).
  if (!emergency && phase != ShowPhase::Stopped && snap.clockCapable && !mismatch) {
    bool needSync = false;
    if (!snap.haveShowMs) {
      needSync = true;
    } else {
      const uint32_t diff = showMsNow > snap.showMs ? (showMsNow - snap.showMs)
                                                    : (snap.showMs - showMsNow);
      needSync = diff > 1000;
    }
    if (needSync) {
      // Per-family clock line; the link rewrites the family prefix for
      // Pixel/Lamp/Mosfet (see docs/node-reconciliation-protocol.md §4).
      // The reconciler emits the audio spelling; links translate.
      if (phase == ShowPhase::Paused) {
        snprintf(tmp, sizeof(tmp), "AUDIO:NODE:SHOW:PAUSE:%lu", (unsigned long)showMsNow);
        detail::addAction(o, ActionKind::ResyncClock, tmp, "CLOCK_FROZEN_RESYNC",
                          CueClass::ProductionCritical);
      } else {
        snprintf(tmp, sizeof(tmp), "AUDIO:NODE:SHOW:CLOCK:%lu", (unsigned long)showMsNow);
        detail::addAction(o, ActionKind::ResyncClock, tmp, "CLOCK_DRIFT_RESYNC",
                          CueClass::ProductionCritical);
      }
      detail::appendSummary(o.summary, sizeof(o.summary), "clock resynced");
    }
  } else if (!emergency && phase != ShowPhase::Stopped && !snap.clockCapable && !mismatch) {
    detail::addAction(o, ActionKind::Note, nullptr, "NO_CLOCK_CAP_OLD_FIRMWARE",
                      CueClass::ProductionCritical);
    o.needsOperator = true;
    detail::appendSummary(o.summary, sizeof(o.summary), "node has no show clock (old firmware)");
  }

  if (o.actionCount == 0) {
    snprintf(o.summary, sizeof(o.summary), "node already in sync");
  }
  if (o.summary[0] == '\0') {
    snprintf(o.summary, sizeof(o.summary), "reconciled");
  }
  return o;
}

// Translates an audio-spelled show-clock line (the reconciler's
// canonical spelling, "AUDIO:NODE:SHOW:CLOCK|PAUSE|RESUME:<ms>") to
// another family's spelling ("PIXEL:SHOW:CLOCK:<ms>",
// "LAMP:SHOW:PAUSE:<ms>", "MOSFET:SHOW:RESUME:<ms>"). The lamp link
// re-adds its node id itself (LAMP:NODE:<id>:SHOW:...). Returns false
// when the input is not a clock line.
inline bool translateClockLine(const char *cmd, const char *family, char *out,
                               size_t outLen) {
  if (!cmd || !family || !out || outLen == 0) return false;
  const char *show = strstr(cmd, ":SHOW:");
  if (!show) return false;
  // show+1 is "SHOW:CLOCK:<ms>" (or PAUSE / RESUME).
  const int n = snprintf(out, outLen, "%s:%s", family, show + 1);
  return n > 0 && (size_t)n < outLen;
}

}  // namespace ShowduinoNodeReconcile

#pragma once
// Showduino cue failure policy (round-2 cue-policy workstream).
//
// One classification, used by every layer that can fail a cue:
//   * the .shdo compiler (protocol/showduino_shdo.h validates an author's
//     declared `cueClass` against the default for the clip type/route),
//   * Studio (js/showduino-cue-policy.js mirrors this file exactly),
//   * the P4 runtime (ShowRuntimeOwner.h decides abort / continue /
//     fail-safe from the compiled command at dispatch time).
//
// Classes (Toby's program item 3 settles the open HIGHs question "should a
// missing pixel receipt abort the show like audio does?": no — pixel cues
// are decorative by default, so a missing pixel receipt is logged and the
// show continues; foreground audio is production-critical and aborts):
//   DECORATIVE          pixel effects, ambience bed, volume trims, log/test
//                       cues. Bounded retries, then continue (log it).
//   PRODUCTION_CRITICAL foreground audio, lamp cues, blackout. Bounded
//                       retries, then a controlled show stop (outputs to a
//                       safe state, operator-visible reason).
//   SAFETY_CRITICAL     ESTOP pixels, every MOSFET output, emergency cues.
//                       No cue retry at all: invoke the fail-safe
//                       immediately (all-off / ESTOP latch as applicable).
//                       Retrying a safety cue could re-energise an output
//                       the fail-safe just switched off.
//
// Retry bounds are deliberately small: a retry is a second chance for a
// lost packet, not a loop. Retries are deduplicated at every receiver
// (protocol/showduino_cue_dedup.h), so a retried cue executes exactly once
// even if the original acknowledgement was lost.
//
// Node-loss ESTOP reconciliation (AUD-C01, 3-abort rule):
//   * safety-critical node loss  -> fail-safe immediately (no 3-count);
//   * production-critical loss   -> controlled stop, counts toward the
//     existing 3-consecutive-abort ESTOP streak;
//   * decorative node loss      -> continue after retries, never counts
//     toward the streak, never aborts.
//
// Unknown commands classify as PRODUCTION_CRITICAL: failing safe (stop)
// rather than silently continuing is the right default for a cue the
// runtime does not recognise.
#include <stdint.h>
#include <stddef.h>
#include <string.h>

namespace ShowduinoCuePolicy {

enum class CueClass : uint8_t {
  Decorative = 0,
  ProductionCritical = 1,
  SafetyCritical = 2,
};

enum class FailureAction : uint8_t {
  Continue = 0,      // log the failure, keep the show running
  ControlledStop = 1,  // stop the show, outputs to a safe state, visible reason
  FailSafe = 2,      // invoke fail-safe immediately (all-off / ESTOP latch)
};

enum class FailureKind : uint8_t {
  ReceiptTimeout = 0,  // cue sent, no ACCEPTED/STARTED receipt in time
  Rejected = 1,        // node or link explicitly rejected the cue
  NodeLoss = 2,        // required node went offline / not ready mid-show
  OfflineAtStart = 3,  // required node not ready at SHOW:START preflight
};

// Maximum retries AFTER the first attempt (attempts = retries + 1).
// Safety cues are never retried: the fail-safe runs instead.
inline uint8_t maxRetries(CueClass cls) {
  switch (cls) {
    case CueClass::Decorative: return 2;         // 3 attempts total
    case CueClass::ProductionCritical: return 3;  // 4 attempts total
    case CueClass::SafetyCritical: return 0;      // no retry, fail-safe
  }
  return 0;
}

inline const char *className(CueClass cls) {
  switch (cls) {
    case CueClass::Decorative: return "decorative";
    case CueClass::ProductionCritical: return "production-critical";
    case CueClass::SafetyCritical: return "safety-critical";
  }
  return "production-critical";
}

// Parse an authored cueClass string. Accepts the canonical names plus
// short aliases ("production", "critical", "safety", "deco"). Returns
// false for anything else (caller refuses the document).
inline bool parseClass(const char *text, CueClass &out) {
  if (!text || !*text) return false;
  if (!strcmp(text, "decorative") || !strcmp(text, "deco")) {
    out = CueClass::Decorative;
    return true;
  }
  if (!strcmp(text, "production-critical") || !strcmp(text, "production") ||
      !strcmp(text, "critical")) {
    out = CueClass::ProductionCritical;
    return true;
  }
  if (!strcmp(text, "safety-critical") || !strcmp(text, "safety")) {
    out = CueClass::SafetyCritical;
    return true;
  }
  return false;
}

// Default class for a compiled runtime command. This is the runtime's
// only source of truth once a cue is on the wire: the .shdo cueClass
// declaration is validated against this default at compile time (a
// safety default may never be downgraded), and the P4 classifies the
// command again at dispatch, so a hand-built timeline cannot smuggle a
// MOSFET cue in as decorative.
inline CueClass classifyCommand(const char *command) {
  if (!command || !*command) return CueClass::ProductionCritical;
  // Safety first: ESTOP / emergency / MOSFET, in any spelling.
  if (!strncmp(command, "ESTOP:", 6) || !strncmp(command, "EMERGENCY:", 10) ||
      !strncmp(command, "MOSFET:", 7)) {
    return CueClass::SafetyCritical;
  }
  // Foreground audio on the Audio Node is the story: PLAY / LOOP / STOP.
  // VOLUME alone is decorative (a wrong volume is survivable).
  if (!strncmp(command, "AUDIO:NODE:PLAY", 15) ||
      !strncmp(command, "AUDIO:NODE:LOOP", 15) ||
      !strncmp(command, "AUDIO:NODE:STOP", 15)) {
    return CueClass::ProductionCritical;
  }
  if (!strncmp(command, "AUDIO:NODE:VOLUME:", 18)) {
    return CueClass::Decorative;
  }
  // Audio-node pixel line is a pixel effect, not foreground audio.
  if (!strncmp(command, "AUDIO:NODE:PIXEL:", 17)) {
    return CueClass::Decorative;
  }
  // Lamp cues (flame is story-critical in The Chamber): production.
  if (!strncmp(command, "LAMP:", 5)) return CueClass::ProductionCritical;
  // Pixel: blackout / off at show end matters; every other pixel cue is
  // a decorative effect.
  if (!strncmp(command, "PIXEL:", 6)) {
    if (strstr(command, ":BLACKOUT") != nullptr || strstr(command, ":OFF") != nullptr) {
      return CueClass::ProductionCritical;
    }
    return CueClass::Decorative;
  }
  // Ambience bed is decorative; stopping it is production-critical
  // (a bed that will not stop is audible through the next scene).
  if (!strncmp(command, "AMBIENCE:", 9)) {
    if (!strncmp(command, "AMBIENCE:STOP", 13)) {
      return CueClass::ProductionCritical;
    }
    return CueClass::Decorative;
  }
  // Log / test markers never affect the audience.
  if (!strncmp(command, "INTERNAL:", 9)) return CueClass::Decorative;
  return CueClass::ProductionCritical;  // unknown: fail safe, stop.
}

// Default class for an authored clip, by clip type and device route.
// `route` is the device binding route ("" when unbound). Used by the
// .shdo compiler and Studio; the runtime re-derives from the command.
inline CueClass classifyClipType(const char *type, const char *route) {
  if (!type || !*type) return CueClass::ProductionCritical;
  if (!strcmp(type, "mosfet")) return CueClass::SafetyCritical;
  if (!strcmp(type, "pixel")) {
    // ESTOP-node pixels are safety cues even though they look like pixels.
    if (route && !strcmp(route, "estop-node-pixels")) {
      return CueClass::SafetyCritical;
    }
    return CueClass::Decorative;
  }
  if (!strcmp(type, "audio")) {
    if (route && !strcmp(route, "p4-ambience")) {
      return CueClass::Decorative;
    }
    return CueClass::ProductionCritical;
  }
  if (!strcmp(type, "lamp") || !strcmp(type, "lighting") || !strcmp(type, "fx")) {
    return CueClass::ProductionCritical;
  }
  if (!strcmp(type, "test") || !strcmp(type, "log")) {
    return CueClass::Decorative;
  }
  return CueClass::ProductionCritical;
}

// What happens when a cue of this class fails, after its retries are
// exhausted (or immediately, for safety cues, which have no retries).
inline FailureAction decideFailure(CueClass cls, FailureKind /*kind*/) {
  switch (cls) {
    case CueClass::Decorative: return FailureAction::Continue;
    case CueClass::ProductionCritical: return FailureAction::ControlledStop;
    case CueClass::SafetyCritical: return FailureAction::FailSafe;
  }
  return FailureAction::ControlledStop;
}

// Does a failed cue of this class count toward the AUD-C01
// 3-consecutive-node-loss-abort ESTOP streak? Decorative failures never
// do; safety failures escalate immediately instead of counting.
inline bool countsTowardNodeLossEstop(CueClass cls) {
  return cls == CueClass::ProductionCritical;
}

// A declared cueClass may upgrade a cue (decorative -> production, or
// anything -> safety) but may never downgrade a safety default: an author
// must not be able to relabel a MOSFET or ESTOP-pixel cue as decorative
// and thereby dodge the fail-safe. Returns false when the declaration
// is a forbidden downgrade.
inline bool declarationAllowed(CueClass declared, CueClass def) {
  if (def == CueClass::SafetyCritical && declared != CueClass::SafetyCritical) {
    return false;
  }
  return true;
}

}  // namespace ShowduinoCuePolicy

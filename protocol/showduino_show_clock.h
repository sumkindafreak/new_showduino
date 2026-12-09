#pragma once
// Showduino show clock (round-2 cue-policy workstream, completes AUD-H24).
//
// Remote nodes used to run on their own wall clocks, so P4 pause could
// not freeze them: a pixel chase, a MOSFET fade and a lamp flame all kept
// moving while the timeline was paused. Every node now tracks SHOW time
// instead: the P4 is the clock authority and broadcasts it.
//
// Wire format (P4 -> nodes, wrapped per family — see
// docs/pause-resume-protocol.md for the full table):
//   SHOW:CLOCK:<showMs>    periodic sync while RUNNING (every 5 s) and
//                          once at SHOW:START with showMs 0 (new show)
//   SHOW:PAUSE:<showMs>    freeze at this show time
//   SHOW:RESUME:<showMs>   continue from this show time
// Each node strips its family prefix and feeds the bare SHOW:* line to
// ShowClock below. Nodes never invent show time: a node that has never
// been synced reports its clock as unknown and keeps its last frame
// until the first sync arrives.
//
// Emergency lockout (the safety half of the protocol):
//   * PAUSE / RESUME are rejected while an emergency is active — a pause
//     must never mask an ESTOP, and a resume must never restart a show
//     the emergency just stopped.
//   * If ESTOP fires while a node is paused, the pause is latched
//     (estopWhilePaused): RESUME stays rejected even after the emergency
//     is cleared. Only a fresh show (SHOW:CLOCK:0 at SHOW:START) clears
//     the latch. Clearing an emergency must never resume a show by
//     itself — the operator restarts deliberately.
//   * The ESTOP pixel line never pauses at all: emergency white always
//     wins over a frozen effect (see EstopPixelProtocol).
//
// Timing model: the node stores the show time at the last sync plus the
// wall-clock delta since that sync, and freezes that value while paused.
// On resume the anchor is re-based, so effects continue from the frozen
// show time instead of jumping ahead by the paused duration. The P4
// itself already does the equivalent shift for its local pixels/IO
// (AUD-H24); this is the remote half, using the same rule.
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdio.h>

namespace ShowduinoShowClock {

struct ShowClock {
  uint32_t showMs = 0;       // show time at the anchor
  uint32_t wallAnchorMs = 0;  // wall clock (millis()) at the anchor
  uint32_t frozenShowMs = 0;  // show time frozen by PAUSE
  bool synced = false;       // ever received a CLOCK / PAUSE / RESUME
  bool running = false;      // show is running (not paused)
  bool paused = false;
  bool estopLatched = false;        // an emergency is (or was) active
  bool estopWhilePaused = false;    // ESTOP fired while paused: no resume

  void clear() { *this = ShowClock{}; }

  // Show time right now, from the node's wall clock. While paused this
  // is the frozen time; before the first sync it is 0 (unknown).
  uint32_t now(uint32_t wallNowMs) const {
    if (!synced) return 0;
    if (paused) return frozenShowMs;
    return showMs + (uint32_t)(wallNowMs - wallAnchorMs);
  }

  // New show starting: show time 0. Also the only thing that clears an
  // ESTOP-interrupted-pause latch — a fresh start is a deliberate
  // operator act, an emergency clear is not.
  void start(uint32_t wallNowMs) {
    showMs = 0;
    frozenShowMs = 0;
    wallAnchorMs = wallNowMs;
    synced = true;
    running = true;
    paused = false;
    estopLatched = false;
    estopWhilePaused = false;
  }

  // Periodic sync from the P4. showMs == 0 means a new show (see start).
  // While paused, a sync only corrects the frozen time if the P4 says
  // the frozen time moved (it should not); it never unpauses a node.
  void sync(uint32_t showTimeMs, uint32_t wallNowMs) {
    if (showTimeMs == 0) {
      // A sync to 0 is a new show (SHOW:START): it clears the pause and
      // the ESTOP-interrupted-pause latch unconditionally. A fresh start
      // is a deliberate operator act; an emergency clear is not.
      start(wallNowMs);
      return;
    }
    if (paused) {
      frozenShowMs = showTimeMs;
      return;
    }
    showMs = showTimeMs;
    wallAnchorMs = wallNowMs;
    synced = true;
    running = true;
  }

  // Freeze at showTimeMs. Rejected while an emergency is active.
  bool pause(uint32_t showTimeMs, uint32_t wallNowMs, bool emergencyActive) {
    if (emergencyActive || estopLatched) return false;
    if (paused) {
      frozenShowMs = showTimeMs;
      return true;  // idempotent: a repeated PAUSE re-asserts the freeze
    }
    frozenShowMs = showTimeMs;
    wallAnchorMs = wallNowMs;
    paused = true;
    running = false;
    synced = true;
    return true;
  }

  // Continue from showTimeMs. Rejected while an emergency is active,
  // and rejected forever after an ESTOP interrupted a pause, until a
  // fresh show starts. A resume when not paused is a no-op success
  // (idempotent: a repeated RESUME after a lost ACK is harmless).
  bool resume(uint32_t showTimeMs, uint32_t wallNowMs, bool emergencyActive) {
    if (emergencyActive || estopLatched || estopWhilePaused) return false;
    if (!paused) {
      sync(showTimeMs, wallNowMs);
      return true;
    }
    showMs = showTimeMs;
    wallAnchorMs = wallNowMs;
    frozenShowMs = showTimeMs;
    paused = false;
    running = true;
    synced = true;
    return true;
  }

  // ESTOP asserted on this node. Freezes the clock where it is; if the
  // node was paused, latches that fact so RESUME can never restart it.
  void onEmergency(uint32_t wallNowMs) {
    if (paused) {
      frozenShowMs = now(wallNowMs);
      estopWhilePaused = true;
    } else if (synced) {
      showMs = now(wallNowMs);
      wallAnchorMs = wallNowMs;
    }
    estopLatched = true;
    running = false;
  }

  // Emergency cleared on this node. Deliberately does NOT clear
  // estopWhilePaused and does NOT resume anything.
  void onEmergencyCleared() { estopLatched = false; }

  // Apply one bare SHOW:* line. Returns false when the line is not a
  // show-clock command, or when the command is refused (emergency /
  // latched pause); the caller reports the refusal in its own dialect.
  // `emergencyActive` is the node's own emergency state.
  bool apply(const char *line, uint32_t wallNowMs, bool emergencyActive) {
    if (!line) return false;
    uint32_t t = 0;
    if (parseShowTime(line, "SHOW:PAUSE:", &t)) return pause(t, wallNowMs, emergencyActive);
    if (parseShowTime(line, "SHOW:RESUME:", &t)) return resume(t, wallNowMs, emergencyActive);
    if (parseShowTime(line, "SHOW:CLOCK:", &t)) {
      if (emergencyActive) return false;  // never re-sync under ESTOP
      sync(t, wallNowMs);
      return true;
    }
    return false;
  }

  static bool parseShowTime(const char *line, const char *prefix, uint32_t *out) {
    if (!line || !prefix || !out) return false;
    const size_t n = strlen(prefix);
    if (strncmp(line, prefix, n) != 0) return false;
    const char *p = line + n;
    if (!*p) return false;
    uint32_t v = 0;
    for (; *p; ++p) {
      if (*p < '0' || *p > '9') return false;
      const uint32_t d = (uint32_t)(*p - '0');
      if (v > (0xFFFFFFFFu - d) / 10u) return false;
      v = v * 10u + d;
    }
    *out = v;
    return true;
  }

  // Wire encoders (P4 side). `kind` is "CLOCK", "PAUSE" or "RESUME".
  static bool format(char *out, size_t cap, const char *kind, uint32_t showTimeMs) {
    if (!out || cap == 0 || !kind) return false;
    const int n = snprintf(out, cap, "SHOW:%s:%lu", kind, (unsigned long)showTimeMs);
    return n > 0 && (size_t)n < cap;
  }
};

}  // namespace ShowduinoShowClock

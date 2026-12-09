// Round-3 (AUD-H24) host test: the real shared pixel engine
// (firmware/shared-pixel/ShowduinoPixelEngine.cpp — C3 Pixel Node and
// ESTOP pixel line) on host, against the Arduino stub in
// tools/lamp-node-tests/stubs and the NeoPixel double in
// tools/led-backend-tests/stubs. `testNow` is the mock wall clock.
// Arduino String / node-config / random() are doubled in-file; board
// pins come from -D flags (see the compile line below).
//
// What is pinned here:
//  * SHOW:PAUSE freezes the frame — service() renders nothing while
//    paused, even over 5 s of wall time;
//  * SHOW:RESUME continues from the frozen frame — a run with a pause
//    produces byte-identical frames to a run without one at the same
//    flame time (same tick count, same elapsed time);
//  * a boundary cue STARTed mid-pause is re-anchored at the resume
//    (its segment stays active and renders from elapsed 0) instead of
//    expiring instantly, which is what the pre-Round-3 shift did when
//    startedMs + pausedMs landed past nowMs and elapsed underflowed;
//  * this file compiles at all — Round 2 left a duplicate
//    pixelEngineEmergency() definition in the shared engine, so the
//    C3 Pixel Node sketch could not compile on the Round 2 branch.
// Compile:
//   g++ -std=c++17 -Wall -Wextra
//     -DSHOWDUINO_PIXEL_DATA_PIN=2
//     -DSHOWDUINO_PIXEL_ORDER='(NEO_GRB+NEO_KHZ800)'
//     -DSHOWDUINO_PIXEL_DATA_RESISTOR_OHMS=330
//     -Itools/lamp-node-tests/stubs -Itools/led-backend-tests/stubs
//     -I. -Ifirmware/shared-pixel
//     tools/production-tests/test_pixel_engine_pause.cpp
//     -o tools/production-tests/pixel_engine_pause_tests
#define SHOWDUINO_LOG_H
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <Arduino.h>
// Deterministic Arduino random() overloads for the host harness.
static uint32_t sRandState = 0x12345678u;
inline long random(long max) {
  sRandState = sRandState * 1664525u + 1013904223u;
  return (long)((sRandState >> 8) % (uint32_t)(max > 0 ? max : 1));
}
inline long random(long min, long max) {
  if (max <= min) return min;
  return min + random(max - min);
}
inline bool isDigit(char c) { return c >= '0' && c <= '9'; }
#define constrain(amt, low, high) \
  ((amt) < (low) ? (low) : ((amt) > (high) ? (high) : (amt)))
// Minimal Arduino String double (only what the engine uses).
class String {
  std::string s_;
 public:
  String() {}
  String(const char *c) : s_(c ? c : "") {}
  int length() const { return (int)s_.size(); }
  int indexOf(char c, int from = 0) const {
    size_t p = s_.find(c, (size_t)from);
    return p == std::string::npos ? -1 : (int)p;
  }
  String substring(int from, int to = -1) const {
    if (to < 0) to = (int)s_.size();
    return String(s_.substr((size_t)from, (size_t)(to - from)).c_str());
  }
  long toInt() const { return strtol(s_.c_str(), nullptr, 10); }
  void toUpperCase() {
    for (auto &c : s_) c = (char)toupper((unsigned char)c);
  }
  const char *c_str() const { return s_.c_str(); }
  char operator[](unsigned i) const {
    return i < s_.size() ? s_[i] : '\0';
  }
  bool operator==(const char *c) const { return s_ == (c ? c : ""); }
  bool operator!=(const char *c) const { return !(*this == c); }
};
// Node-config doubles: a fixed 8-pixel line at full brightness.
inline uint8_t nodeConfigGetU8(const char *, uint8_t d) { return d; }
inline uint16_t nodeConfigGetU16(const char *, uint16_t d) { return d; }
inline void nodeConfigSetU8(const char *, uint8_t) {}
inline void nodeConfigSetU16(const char *, uint16_t) {}
#include "firmware/shared-pixel/ShowduinoPixelEngine.cpp"

static void cmd(const char *c) {
  char reply[128] = {};
  assert(pixelEngineHandleCommand(c, reply, sizeof(reply)));
}
static void stepTicks(unsigned n) {
  for (unsigned i = 0; i < n; ++i) {
    testNow += 20;  // SHOWDUINO_PIXEL_FRAME_MS
    pixelEngineService();
  }
}
static uint32_t frameHash() {
  // Hash the strip buffer (what the LEDs would show).
  uint32_t h = 2166136261u;
  for (uint16_t i = 0; i < sStrip->numPixels(); ++i) {
    const uint32_t px = sStrip->getPixelColor(i);
    h ^= px & 0xFF;
    h *= 16777619u;
    h ^= (px >> 8) & 0xFF;
    h *= 16777619u;
    h ^= (px >> 16) & 0xFF;
    h *= 16777619u;
  }
  return h;
}

int main() {
  // ---- Reference run: no pause ------------------------------------
  testNow = 0;
  pixelEngineSetConfiguredCount(8);
  assert(pixelEngineBegin());
  cmd("PIXEL:SEGMENT:0:RANGE:0:8");
  cmd("PIXEL:SEGMENT:0:FX:CHASE");
  cmd("PIXEL:SEGMENT:0:COLOR:255:0:0");
  cmd("PIXEL:SEGMENT:0:SPEED:50");
  cmd("PIXEL:SEGMENT:0:START");
  stepTicks(25);  // flame time 500
  cmd("PIXEL:SEGMENT:1:RANGE:0:8");
  cmd("PIXEL:SEGMENT:1:FX:CHASE");
  cmd("PIXEL:SEGMENT:1:COLOR:0:0:255");
  cmd("PIXEL:SEGMENT:1:SPEED:50");
  cmd("PIXEL:SEGMENT:1:DURATION:1000");
  cmd("PIXEL:SEGMENT:1:START");
  stepTicks(25);  // flame time 1000
  const uint32_t refHash = frameHash();
  assert(sSegments[0].active && sSegments[1].active);

  // ---- Pause run: same flame time, 5 s wall pause in the middle ---
  testNow = 0;
  pixelEngineRelease();
  pixelEngineSetConfiguredCount(8);
  assert(pixelEngineBegin());
  cmd("PIXEL:SEGMENT:0:RANGE:0:8");
  cmd("PIXEL:SEGMENT:0:FX:CHASE");
  cmd("PIXEL:SEGMENT:0:COLOR:255:0:0");
  cmd("PIXEL:SEGMENT:0:SPEED:50");
  cmd("PIXEL:SEGMENT:0:START");
  stepTicks(25);  // flame time 500
  const uint32_t frozenHash = frameHash();
  assert(pixelEngineOnShowPaused(testNow));  // pause at wall 500
  assert(pixelEngineShowPaused());
  // 5 s of wall time passes; the service must render nothing.
  for (unsigned i = 0; i < 250; ++i) {
    testNow += 20;
    pixelEngineService();
  }
  assert(frameHash() == frozenHash);  // frozen the whole pause
  // Boundary cue: segment 1 is STARTed mid-pause (wall 3000). The P4
  // dispatched it just before SHOW:PAUSE; it arrives after. It must
  // be accepted, and on resume it must run from elapsed 0 — not
  // expire instantly from an underflowed elapsed time.
  testNow = 3000;
  cmd("PIXEL:SEGMENT:1:RANGE:0:8");
  cmd("PIXEL:SEGMENT:1:FX:CHASE");
  cmd("PIXEL:SEGMENT:1:COLOR:0:0:255");
  cmd("PIXEL:SEGMENT:1:SPEED:50");
  cmd("PIXEL:SEGMENT:1:DURATION:1000");
  cmd("PIXEL:SEGMENT:1:START");
  assert(frameHash() == frozenHash);  // the cue alone renders nothing
  testNow = 5500;
  assert(pixelEngineOnShowResumed(testNow));
  assert(!pixelEngineShowPaused());
  stepTicks(25);  // flame time 1000
  assert(frameHash() == refHash);  // identical to the no-pause run
  assert(sSegments[0].active);
  assert(sSegments[1].active);  // boundary segment survived the resume

  // Emergency overrides the pause: white wins, pause clears.
  assert(pixelEngineOnShowPaused(testNow));
  pixelEngineOnEmergency(true);
  assert(!pixelEngineShowPaused());
  for (uint16_t i = 0; i < sStrip->numPixels(); ++i) {
    assert(sStrip->getPixelColor(i) == 0xFFFFFFu);
  }
  pixelEngineOnEmergency(false);
  assert(!pixelEngineShowPaused());

  printf("PASS: shared pixel engine pause: frame frozen while paused, "
         "byte-identical frames at the same flame time with and without "
         "a 5 s pause, boundary cue STARTed mid-pause survives resume, "
         "emergency overrides pause\n");
  return 0;
}

// Round-3 (AUD-H24) host test: the C3 lamp flame phase across a pause.
// The real LampEffects.cpp runs on host against the Arduino stub in
// tools/lamp-node-tests/stubs and the NeoPixel double in
// tools/led-backend-tests/stubs. `testNow` is the mock wall clock.
// Arduino random() is emulated deterministically (fixed-seed LCG) so
// the test is reproducible.
//
// What is pinned here:
//  * a wall-clock-gated step (GAS_LEAK, 150 ms gate; STROBE, 100 ms
//    gate) fires on schedule after a resume — not immediately, as it
//    did before lampEffectsOnShowResumed shifted the step timers;
//  * repeated pauses do not drift the gate;
//  * an effect reconfigured mid-pause (timers reset) starts promptly
//    on resume instead of inheriting a shifted zero timer.
// Compile:
//   g++ -std=c++17 -Wall -Wextra
//     -Itools/lamp-node-tests/stubs -Itools/led-backend-tests/stubs
//     -I. -Ifirmware/c3-lamp-node/ShowduinoC3LampNode/src
//     tools/lamp-node-tests/test_c3_lamp_pause.cpp -o /tmp/c3_lamp_pause_tests
#define SHOWDUINO_LOG_H
#include <cstdint>
#include <cstdio>
#include <cassert>
#include <cstdlib>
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
#include "firmware/c3-lamp-node/ShowduinoC3LampNode/src/LampEffects.cpp"

static Adafruit_NeoPixel strip(SHOWDUINO_LAMP_PIXEL_COUNT, 2,
                               NEO_GRB + NEO_KHZ800);

static void tickGasLeak(uint32_t now) {
  lampEffectsTick(strip, SHOWDUINO_LAMP_FX_GAS_LEAK, 100, 50, 50,
                  255, 180, 40, now);
}
static void tickStrobe(uint32_t now) {
  lampEffectsTick(strip, SHOWDUINO_LAMP_FX_STROBE, 100, 50, 50,
                  255, 180, 40, now);
}
// The gas-leak pixel is the only lit pixel after a fire; 0 means the
// strip is dark (no fire yet, or the gate held the frame).
static int litPixel() {
  for (int i = 0; i < (int)strip.numPixels(); ++i) {
    if (strip.getPixelColor((uint16_t)i) != 0) return i;
  }
  return -1;
}

int main() {
  strip.begin();
  // ---- GAS_LEAK: 150 ms gate --------------------------------------
  lampEffectsReset(SHOWDUINO_LAMP_FX_GAS_LEAK);
  tickGasLeak(1000);  // first fire: lastLeak 0 -> 1000, leakPixel 0 -> 1
  assert(s.lastLeak == 1000 && s.leakPixel == 1);
  assert(litPixel() == 0);
  tickGasLeak(1100);  // 100 ms < 150 ms gate: no fire
  assert(s.lastLeak == 1000 && s.leakPixel == 1);
  // Pause at wall 1100, resume at wall 11100 (10000 ms paused).
  lampEffectsOnShowResumed(10000, 1100, 11100);
  assert(s.lastLeak == 11000);  // shifted, not left at 1000
  tickGasLeak(11100);  // 100 ms since the (shifted) last fire: no fire
  assert(s.leakPixel == 1);
  assert(litPixel() == 0);
  tickGasLeak(11149);  // 149 ms: still gated
  assert(s.leakPixel == 1);
  tickGasLeak(11150);  // 150 ms: fires on schedule
  assert(s.leakPixel == 2);
  assert(litPixel() == 1);

  // Repeated pauses do not drift the gate: three more 5 s pauses, each
  // taken 50 ms after the last fire, each time the next fire lands
  // exactly one gate after the (shifted) last fire.
  uint32_t lastFire = 11150;
  for (int cycle = 0; cycle < 3; ++cycle) {
    const uint32_t atPause = lastFire + 50;
    const uint32_t resumeAt = atPause + 5000;
    lampEffectsOnShowResumed(5000, atPause, resumeAt);
    assert(s.lastLeak == lastFire + 5000);
    tickGasLeak(resumeAt + 99);  // 149 ms after the shifted last fire
    assert(s.leakPixel == 2 + cycle);
    tickGasLeak(resumeAt + 100);  // 150 ms: fires on schedule
    assert(s.leakPixel == 3 + cycle);
    lastFire = resumeAt + 100;
  }

  // ---- STROBE: 100 ms gate, toggle state ---------------------------
  lampEffectsReset(SHOWDUINO_LAMP_FX_STROBE);
  tickStrobe(2000);  // first toggle: lastToggle 2000, strobeOn true
  assert(s.lastToggle == 2000 && s.strobeOn);
  tickStrobe(2050);  // 50 ms: gated, no toggle
  assert(s.strobeOn);
  lampEffectsOnShowResumed(8000, 2050, 10050);
  assert(s.lastToggle == 10000);
  tickStrobe(10050);  // 50 ms since the (shifted) toggle: still gated
  assert(s.strobeOn);
  tickStrobe(10100);  // 100 ms: toggles on schedule
  assert(!s.strobeOn);

  // ---- Effect reconfigured mid-pause: fresh timers -----------------
  // An IGNITE / FX cue during the pause resets the effect state
  // (timers zero). On resume a zero timer must stay zero — a fresh
  // effect fires promptly instead of waiting out a shifted interval.
  lampEffectsReset(SHOWDUINO_LAMP_FX_GAS_LEAK);
  assert(s.lastLeak == 0);
  lampEffectsOnShowResumed(4000, 30000, 34000);
  assert(s.lastLeak == 0);
  tickGasLeak(34000);  // fresh effect: fires at once
  assert(s.leakPixel == 1);

  printf("PASS: C3 lamp pause: gated flame steps fire on schedule after "
         "resume (no early step), no drift over repeated pauses, "
         "mid-pause reconfigure starts promptly\n");
  return 0;
}

// Round-3 (AUD-H24) host test: the S3 lamp flame clock.
// The real LampEngine.cpp runs on host against the Arduino / NeoPixel /
// FastLED doubles in tools/lamp-node-tests/stubs and
// tools/led-backend-tests/stubs (same harness as test_engine_backends.cpp).
// `testNow` is the mock wall clock (millis()).
//
// What is pinned here:
//  * a pause freezes the flame frame — service() advances nothing while paused;
//  * the flame phase is continuous across a pause — a run with pauses
//    produces byte-identical frames to a run without pauses at the same
//    flame time (same tick count, same flame time), including an ignition
//    interrupted mid-phase and 5 repeated pauses;
//  * the carbide machine measures elapsed time in flame time, so an
//    ignition paused mid-phase does not skip ahead on resume;
//  * emergency overrides a pause (white wins, pause clears).
// Compile (legacy NeoPixel backend; the flame clock is backend-independent):
//   g++ -std=c++17 -Wall -Wextra -DSHOWDUINO_LAMP_USE_FASTLED=0
//     -Itools/lamp-node-tests/stubs -Itools/led-backend-tests/stubs
//     -Ifirmware/s3-lamp-node/ShowduinoS3LampNode
//     -Ifirmware/s3-lamp-node/ShowduinoS3LampNode/src
//     tools/lamp-node-tests/test_lamp_pause.cpp -o /tmp/lamp_pause_tests
#define SHOWDUINO_LOG_H
#include <cassert>
#include <cstdio>
#include <cstring>
#include <Arduino.h>
#ifndef LAMP_ENGINE_SOURCE
#define LAMP_ENGINE_SOURCE "../../firmware/s3-lamp-node/ShowduinoS3LampNode/src/LampEngine.cpp"
#endif
#include LAMP_ENGINE_SOURCE

static uint8_t savedBrightness = 60;
static ShowduinoLampSound sound = SHOWDUINO_LAMP_SND_NONE;
uint8_t lampConfigBrightness() { return savedBrightness; }
void lampConfigSetBrightness(uint8_t v) { savedBrightness = v; }
uint8_t lampConfigFlameActivity() { return 65; }
uint8_t lampConfigFlickerAmount() { return 45; }
uint8_t lampConfigIgnitionSpeed() { return 100; }
uint8_t lampConfigJewelCore() { return 3; }
void lampAudioPlay(ShowduinoLampSound v) { sound = v; }
void lampAudioStop() { sound = SHOWDUINO_LAMP_SND_NONE; }

struct Snap {
  uint8_t rgb[SHOWDUINO_LAMP_PIXEL_COUNT][3];
  int state;
  int visual;
};
static Snap snapshot() {
  Snap s;
  for (unsigned i = 0; i < SHOWDUINO_LAMP_PIXEL_COUNT; ++i) {
    lampEnginePixelRgb((uint8_t)i, &s.rgb[i][0], &s.rgb[i][1], &s.rgb[i][2]);
  }
  s.state = (int)lampEngineCarbide();
  s.visual = (int)lampEngineVisual();
  return s;
}
static bool snapEqual(const Snap &a, const Snap &b) {
  // Field-by-field: the struct has padding between rgb and the ints,
  // so memcmp would compare uninitialised padding bytes.
  if (a.state != b.state || a.visual != b.visual) return false;
  for (unsigned i = 0; i < SHOWDUINO_LAMP_PIXEL_COUNT; ++i) {
    for (unsigned c = 0; c < 3; ++c) {
      if (a.rgb[i][c] != b.rgb[i][c]) return false;
    }
  }
  return true;
}

static void stepTicks(unsigned n) {
  for (unsigned i = 0; i < n; ++i) {
    testNow += 25;
    lampEngineService();
  }
}

// Pause for `wallMs` of mock wall time, asserting the frame does not
// move at all while paused, then resume.
static void doPause(uint32_t wallMs) {
  const Snap frozen = snapshot();
  assert(lampEngineOnShowPaused(testNow));
  assert(lampEngineShowPaused());
  const uint32_t wallEnd = testNow + wallMs;
  while (testNow < wallEnd) {
    testNow += 25;
    lampEngineService();
  }
  assert(snapEqual(snapshot(), frozen));  // frozen the whole pause
  assert(lampEngineOnShowResumed(testNow));
  assert(!lampEngineShowPaused());
}

// Ignite and run to flame time 2000 ms (80 x 25 ms ticks), with the
// given pauses inserted. Returns the frame at flame time 2000.
static Snap runToFlame2000(int pauses, uint32_t pauseWallMs) {
  testNow = 0;
  lampEngineBlackoutEarly();
  lampEngineBegin();
  lampEngineApplyEvent(SHOWDUINO_CARBIDE_EV_IGNITE);
  int done = 0;
  for (int p = 0; p < pauses; ++p) {
    stepTicks(16);
    done += 16;
    doPause(pauseWallMs);
  }
  stepTicks(80 - (unsigned)done);
  assert(lampEngineCarbide() == SHOWDUINO_CARBIDE_BURNING);
  return snapshot();
}

int main() {
  // Reference: no pause at all.
  const Snap ref = runToFlame2000(0, 0);

  // One 30 s wall pause mid-ignition (flame time 1000, still IGNITING):
  // the frame at flame time 2000 must be identical to the reference.
  const Snap onePause = runToFlame2000(1, 30000);
  assert(snapEqual(onePause, ref));

  // Five 7 s wall pauses spread through the run: still identical.
  const Snap fivePauses = runToFlame2000(5, 7000);
  assert(snapEqual(fivePauses, ref));

  // Mid-ignition continuity, observed directly: pause at flame time
  // 1000 (800 ms into the 1600 ms ignition), hold 60 s of wall time,
  // resume — the machine must still be IGNITING with 800 ms elapsed,
  // not BURNING (the pre-Round-3 wall clock would have completed it).
  testNow = 0;
  lampEngineBlackoutEarly();
  lampEngineBegin();
  lampEngineApplyEvent(SHOWDUINO_CARBIDE_EV_IGNITE);
  stepTicks(40);  // flame time 1000: STRIKING (220 ms) done, IGNITING
  assert(lampEngineCarbide() == SHOWDUINO_CARBIDE_IGNITING);
  // 25 ms tick quantisation: the STRIKING->IGNITING step is observed at
  // the first tick at or after 220 ms, i.e. flame time 225, so elapsed
  // at flame time 1000 is 775 ms.
  assert(showduino_carbide_elapsed_ms(&sMach) == 775);
  doPause(60000);
  assert(lampEngineCarbide() == SHOWDUINO_CARBIDE_IGNITING);
  assert(showduino_carbide_elapsed_ms(&sMach) == 775);
  stepTicks(33);  // flame time 1825: ignition (220 + 1600) completes
  assert(lampEngineCarbide() == SHOWDUINO_CARBIDE_BURNING);

  // Emergency overrides a pause: white wins while paused, the pause
  // clears, and the engine does not resume the frozen flame by itself.
  testNow = 0;
  lampEngineBlackoutEarly();
  lampEngineBegin();
  lampEngineApplyEvent(SHOWDUINO_CARBIDE_EV_IGNITE);
  stepTicks(80);
  assert(lampEngineCarbide() == SHOWDUINO_CARBIDE_BURNING);
  assert(lampEngineOnShowPaused(testNow));
  lampEngineOnEmergency(true);
  assert(!lampEngineShowPaused());
  for (unsigned i = 0; i < SHOWDUINO_LAMP_PIXEL_COUNT; ++i) {
    uint8_t r, g, b;
    lampEnginePixelRgb((uint8_t)i, &r, &g, &b);
    assert(r == 255 && g == 255 && b == 255);
  }
  lampEngineOnEmergency(false);
  assert(!lampEngineShowPaused());
  for (unsigned i = 0; i < SHOWDUINO_LAMP_PIXEL_COUNT; ++i) {
    uint8_t r, g, b;
    lampEnginePixelRgb((uint8_t)i, &r, &g, &b);
    assert(r == 0 && g == 0 && b == 0);
  }
  // A fresh pause after the emergency still works.
  assert(lampEngineOnShowPaused(testNow));
  assert(lampEngineOnShowResumed(testNow));

  printf("PASS: S3 lamp pause: frame frozen while paused, flame phase "
         "continuous across 1x30 s and 5x7 s pauses (byte-identical "
         "frames at the same flame time), ignition not skipped by a "
         "60 s wall pause, emergency overrides pause\n");
  return 0;
}

#include "MosfetOutputEngine.h"
#include "MosfetIdentifierPixels.h"
#include "../BoardConfig.h"
#include "MosfetRecoveryStore.h"
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

static ShowduinoMosfetEngine sEng;
static const int kPins[4] = {
  SHOWDUINO_MOSFET_OUT1_GPIO,
  SHOWDUINO_MOSFET_OUT2_GPIO,
  SHOWDUINO_MOSFET_OUT3_GPIO,
  SHOWDUINO_MOSFET_OUT4_GPIO
};
static bool sPwmReady = false;
static SemaphoreHandle_t sEngineMutex = nullptr;
bool mosfetOutputStateTake() {
  return sEngineMutex && xSemaphoreTakeRecursive(sEngineMutex, portMAX_DELAY) == pdTRUE;
}
void mosfetOutputStateGive() { xSemaphoreGiveRecursive(sEngineMutex); }
// ESP-NOW callbacks and loop() may run on different tasks. Keep output state,
// authority transitions ordered as one operation.
using EngineLock = MosfetOutputStateLock;
static void writeDuty(uint8_t idx, uint8_t pct) {
  if (idx >= 4) return;
  const uint32_t maxDuty = (1u << SHOWDUINO_MOSFET_PWM_BITS) - 1u;
  uint32_t duty = (pct >= 100) ? maxDuty : ((uint32_t)pct * maxDuty) / 100u;
  if (!sPwmReady) {
    digitalWrite(kPins[idx], duty ? HIGH : LOW);
    return;
  }
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcWrite(kPins[idx], duty);
#else
  ledcWrite(idx, duty);
#endif
}

void mosfetOutputEngineSafeGpioFirst() {
  for (int i = 0; i < 4; ++i) {
    pinMode(kPins[i], OUTPUT);
    digitalWrite(kPins[i], LOW);
  }
}

void mosfetOutputEngineBegin() {
  mosfetOutputEngineSafeGpioFirst();
  if (!sEngineMutex) sEngineMutex = xSemaphoreCreateRecursiveMutex();
  EngineLock lock;
  if (!lock) {
    Serial.println("[MOSFET][ERROR] Output synchronization unavailable; outputs stay off");
    return;
  }
  for (int i = 0; i < 4; ++i) {
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
    ledcAttach(kPins[i], SHOWDUINO_MOSFET_PWM_HZ, SHOWDUINO_MOSFET_PWM_BITS);
    ledcWrite(kPins[i], 0);
#else
    ledcSetup(i, SHOWDUINO_MOSFET_PWM_HZ, SHOWDUINO_MOSFET_PWM_BITS);
    ledcAttachPin(kPins[i], i);
    ledcWrite(i, 0);
#endif
  }
  sPwmReady = true;
  showduino_mosfet_engine_begin(&sEng, writeDuty);
  // Never apply a saved output level. Clear legacy recovery data for migration.
  uint8_t legacyLevels[4] = {};
  mosfetRecoveryLoad(legacyLevels);
  const uint8_t safeLevels[4] = {};
  if (!mosfetRecoverySave(safeLevels)) {
    Serial.println("[MOSFET][WARN] Legacy recovery data not cleared; restore remains disabled");
  }
  Serial.println("[MOSFET] Output engine ready (LEDC duty 0)");
}

void mosfetOutputEngineLoop() {
  EngineLock lock;
  if (!lock) return;
  showduino_mosfet_engine_tick(&sEng, millis());
}

void mosfetOutputEngineAllOff(const char *reason) {
  EngineLock lock;
  if (!lock) { mosfetOutputEngineSafeGpioFirst(); return; }
  showduino_mosfet_engine_all_off(&sEng, reason ? reason : "ALL_OFF");
  mosfetIdentifierPixelsAllOff();
  Serial.printf("[MOSFET] ALL OFF (%s)\n", reason ? reason : "");
}

bool mosfetOutputEngineSetLevel(uint8_t ch, uint8_t level) {
  EngineLock lock;
  if (!lock) return false;
  return showduino_mosfet_engine_set_level(&sEng, ch, level) != 0;
}
bool mosfetOutputEngineOn(uint8_t ch) {
  return mosfetOutputEngineSetLevel(ch, 100);
}
bool mosfetOutputEngineOff(uint8_t ch) {
  return mosfetOutputEngineSetLevel(ch, 0);
}
bool mosfetOutputEnginePulse(uint8_t ch, uint8_t level, uint32_t ms) {
  EngineLock lock;
  if (!lock) return false;
  return showduino_mosfet_engine_pulse(&sEng, ch, level, ms, millis()) != 0;
}
bool mosfetOutputEngineFade(uint8_t ch, uint8_t level, uint32_t ms) {
  EngineLock lock;
  if (!lock) return false;
  return showduino_mosfet_engine_fade(&sEng, ch, level, ms, millis()) != 0;
}
void mosfetOutputEngineLevels(uint8_t out[4]) {
  if (!out) return;
  EngineLock lock;
  if (!lock) { memset(out, 0, 4); return; }
  showduino_mosfet_engine_levels(&sEng, out);
}

void mosfetOutputEnginePauseForControlLoss() {
  // Loss of authority cancels all timed effects and de-energizes every output.
  mosfetOutputEngineAllOff("CONTROL_LOST");
}

void mosfetOutputEngineResumeOnGrant() {
  // A fresh grant permits future commands; it must never replay old outputs.
  mosfetOutputEngineAllOff("FRESH_GRANT");
}

void mosfetOutputEnginePauseForShow(uint32_t nowMs) {
  EngineLock lock;
  if (!lock) { mosfetOutputEngineSafeGpioFirst(); return; }
  showduino_mosfet_engine_pause(&sEng, nowMs);
  mosfetIdentifierPixelsAllOff();
  Serial.println("[MOSFET] SHOW PAUSE: all effects cancelled");
}

void mosfetOutputEngineResumeForShow(uint32_t nowMs) {
  EngineLock lock;
  if (!lock) return;
  showduino_mosfet_engine_resume(&sEng, nowMs);
  Serial.println("[MOSFET] SHOW RESUME: no previous output restored");
}

bool mosfetOutputEngineShowPaused() {
  EngineLock lock;
  return !lock || showduino_mosfet_engine_show_paused(&sEng) != 0;
}

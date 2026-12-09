#ifndef SHOWDUINO_MOSFET_OUTPUT_ENGINE_H
#define SHOWDUINO_MOSFET_OUTPUT_ENGINE_H

#include <Arduino.h>
#include "../../../protocol/showduino_mosfet_engine.h"

void mosfetOutputEngineBegin();
void mosfetOutputEngineLoop();
void mosfetOutputEngineAllOff(const char *reason);
bool mosfetOutputEngineSetLevel(uint8_t ch1to4, uint8_t level);
bool mosfetOutputEngineOn(uint8_t ch1to4);
bool mosfetOutputEngineOff(uint8_t ch1to4);
bool mosfetOutputEnginePulse(uint8_t ch1to4, uint8_t level, uint32_t ms);
bool mosfetOutputEngineFade(uint8_t ch1to4, uint8_t level, uint32_t ms);
void mosfetOutputEngineLevels(uint8_t out[4]);
void mosfetOutputEngineSafeGpioFirst();
void mosfetOutputEnginePauseForControlLoss();
void mosfetOutputEngineResumeOnGrant();
// Round-2 pause/resume: freeze fades/pulses at the show clock (the
// pure engine shifts fade/pulse deadlines by the paused duration).
// Refused while an emergency is active; a pause interrupted by ESTOP
// is latched off at the protocol layer until a fresh show.
void mosfetOutputEnginePauseForShow(uint32_t nowMs);
void mosfetOutputEngineResumeForShow(uint32_t nowMs);
bool mosfetOutputEngineShowPaused();
// Shared task lock for atomic owner/output transitions inside this node.
bool mosfetOutputStateTake();
void mosfetOutputStateGive();

class MosfetOutputStateLock {
 public:
  MosfetOutputStateLock() : locked_(mosfetOutputStateTake()) {}
  ~MosfetOutputStateLock() { if (locked_) mosfetOutputStateGive(); }
  MosfetOutputStateLock(const MosfetOutputStateLock&) = delete;
  MosfetOutputStateLock& operator=(const MosfetOutputStateLock&) = delete;
  explicit operator bool() const { return locked_; }
 private:
  bool locked_;
};

#endif

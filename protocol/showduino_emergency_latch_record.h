#ifndef SHOWDUINO_EMERGENCY_LATCH_RECORD_H
#define SHOWDUINO_EMERGENCY_LATCH_RECORD_H
#include <stdint.h>
// Erased, absent or unknown storage must never mean clear.
constexpr uint8_t SHOWDUINO_LATCH_UNKNOWN = 0xff;
constexpr uint8_t SHOWDUINO_LATCH_ACTIVE = 0x5a;
constexpr uint8_t SHOWDUINO_LATCH_CLEAR = 0xa5;
inline uint8_t showduinoEmergencyRecord(bool active) {
  return active ? SHOWDUINO_LATCH_ACTIVE : SHOWDUINO_LATCH_CLEAR;
}
inline bool showduinoEmergencyRecordRequiresLatch(uint8_t record) {
  return record != SHOWDUINO_LATCH_CLEAR;
}
#endif

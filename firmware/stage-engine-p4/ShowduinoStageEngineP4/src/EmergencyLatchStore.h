#ifndef SHOWDUINO_EMERGENCY_LATCH_STORE_H
#define SHOWDUINO_EMERGENCY_LATCH_STORE_H

#include "../../../protocol/showduino_emergency_latch.h"

/*
 * NVS (Preferences) backing for the Showduino emergency latch.
 *
 * Namespace "emergency", keys:
 *   "magic"   (uint32) SHOWDUINO_EMERGENCY_LATCH_MAGIC — marks a valid record.
 *   "latched" (uint8)  0 = clear, 1 = latched.
 *
 * No record yet (first boot) loads as clear, not as a fault. A record
 * with the wrong magic or an out-of-range value loads as a fault (the
 * protocol header treats it as not-latched + storeFault). The load
 * opens the namespace read-write on purpose: Preferences::begin in
 * read-only mode fails when the namespace does not exist yet, which
 * would misreport a first boot as a store fault.
 */

ShowduinoEmergencyLatchStore emergencyLatchStore();

#endif /* SHOWDUINO_EMERGENCY_LATCH_STORE_H */

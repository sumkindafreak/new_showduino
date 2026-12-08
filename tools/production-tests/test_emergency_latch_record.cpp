#include <cassert>
#include <cstdio>
#include "../../protocol/showduino_emergency_latch_record.h"
int main() {
  for (unsigned n = 0; n < 256; ++n)
    assert(showduinoEmergencyRecordRequiresLatch(static_cast<uint8_t>(n)) ==
           (n != SHOWDUINO_LATCH_CLEAR));
  assert(showduinoEmergencyRecordRequiresLatch(showduinoEmergencyRecord(true)));
  assert(!showduinoEmergencyRecordRequiresLatch(showduinoEmergencyRecord(false)));
  puts("Emergency latch record: all 256 boot values verified");
}

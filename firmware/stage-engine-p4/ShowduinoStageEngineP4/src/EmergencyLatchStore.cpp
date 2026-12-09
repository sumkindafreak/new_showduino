#include "EmergencyLatchStore.h"

#include <Preferences.h>

namespace {

int latchStoreLoad(void *ctx, uint8_t *latchedOut) {
  (void)ctx;
  if (!latchedOut) return -1;
  Preferences prefs;
  /* Read-write on purpose: a read-only begin fails when the namespace
   * does not exist yet, which would misreport a first boot as a fault. */
  if (!prefs.begin("emergency", false)) return -1;
  const bool hasMagic = prefs.isKey("magic");
  const uint32_t magic = prefs.getUInt("magic", 0);
  const uint8_t latched = prefs.getUChar("latched", 0);
  prefs.end();
  if (!hasMagic) return 0; /* Never written: first boot. */
  if (magic != SHOWDUINO_EMERGENCY_LATCH_MAGIC) return -1; /* Corrupt. */
  if (latched > 1) return -1;                              /* Corrupt. */
  *latchedOut = latched;
  return 1;
}

int latchStoreSave(void *ctx, uint8_t latched) {
  (void)ctx;
  Preferences prefs;
  if (!prefs.begin("emergency", false)) return 0;
  const bool ok = prefs.putUInt("magic", SHOWDUINO_EMERGENCY_LATCH_MAGIC) > 0 &&
                  prefs.putUChar("latched", latched ? 1 : 0) > 0;
  prefs.end();
  return ok ? 1 : 0;
}

} /* namespace */

ShowduinoEmergencyLatchStore emergencyLatchStore() {
  ShowduinoEmergencyLatchStore store;
  store.ctx = nullptr;
  store.load = latchStoreLoad;
  store.save = latchStoreSave;
  return store;
}

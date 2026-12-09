#include <cstdio>
#include <cstring>

#include "showduino_emergency_latch.h"

static int failures = 0;
static int passes = 0;

static void expect(bool condition, const char *name) {
  std::printf("%s  %s\n", condition ? "PASS" : "FAIL", name);
  if (condition) ++passes;
  else ++failures;
}

/* RAM-backed fake store. `mode` selects the load outcome the test wants:
 * 0 = no record yet, 1 = valid record, -1 = read error, -2 = corrupt magic
 * (simulated by load returning -1), -3 = out-of-range latched byte. */
struct FakeStore {
  int mode = 0;
  uint8_t saved = 0;
  int saveCalls = 0;
  int saveFail = 0; /* when set, save() reports failure */
  uint8_t lastSaved = 0;
};

static int fakeLoad(void *ctx, uint8_t *latchedOut) {
  auto *s = static_cast<FakeStore *>(ctx);
  if (s->mode == 0) return 0;
  if (s->mode == -1 || s->mode == -2) return -1;
  if (s->mode == -3) {
    *latchedOut = 7; /* out of range */
    return 1;
  }
  *latchedOut = s->saved;
  return 1;
}

static int fakeSave(void *ctx, uint8_t latched) {
  auto *s = static_cast<FakeStore *>(ctx);
  ++s->saveCalls;
  s->lastSaved = latched;
  if (s->saveFail) return 0;
  s->saved = latched;
  return 1;
}

static ShowduinoEmergencyLatchStore makeStore(FakeStore *fake) {
  ShowduinoEmergencyLatchStore store;
  store.ctx = fake;
  store.load = fakeLoad;
  store.save = fakeSave;
  return store;
}

int main() {
  std::printf("Showduino emergency latch persistence + input-level host tests\n\n");

  /* 1 — First boot, no record: clear, no fault, no restore. */
  {
    FakeStore fake;
    fake.mode = 0;
    ShowduinoEmergencyLatch latch;
    const ShowduinoEmergencyLatchStore store = makeStore(&fake);
    showduino_emergency_latch_init(&latch, &store);
    expect(!showduino_emergency_latch_is_latched(&latch), "first boot with no record is not latched");
    expect(!showduino_emergency_latch_was_restored(&latch), "first boot reports no restore");
    expect(!showduino_emergency_latch_store_fault(&latch), "first boot with no record is not a store fault");
    expect(fake.saveCalls == 0, "init never writes the store");
  }

  /* 2 — Assert persists latched=1 and bumps the assertion sequence. */
  {
    FakeStore fake;
    ShowduinoEmergencyLatch latch;
    const ShowduinoEmergencyLatchStore store = makeStore(&fake);
    showduino_emergency_latch_init(&latch, &store);
    expect(showduino_emergency_latch_assert(&latch) == 1, "assert persists");
    expect(showduino_emergency_latch_is_latched(&latch), "assert latches in RAM");
    expect(fake.saved == 1 && fake.lastSaved == 1, "assert wrote latched=1 to the store");
    expect(latch.assertionSeq == 1, "first assertion is sequence 1");
    expect(showduino_emergency_latch_assert(&latch) == 1, "re-assert persists again");
    expect(latch.assertionSeq == 2, "re-assert supersedes (sequence increments)");
  }

  /* 3 — Restore across a reboot: a stored latched=1 comes back latched. */
  {
    FakeStore fake;
    fake.mode = 1;
    fake.saved = 1; /* as left by the previous boot's assert */
    ShowduinoEmergencyLatch latch;
    const ShowduinoEmergencyLatchStore store = makeStore(&fake);
    showduino_emergency_latch_init(&latch, &store);
    expect(showduino_emergency_latch_is_latched(&latch), "latched state survives a reboot (restored)");
    expect(showduino_emergency_latch_was_restored(&latch), "restore is reported");
    expect(!showduino_emergency_latch_store_fault(&latch), "clean restore is not a fault");
  }

  /* 4 — A healthy input does NOT clear a restored latch. Init is the
   * only thing that runs at boot; nothing in it clears on input health.
   * (Input health is an input to the clear path, never to restore.) */
  {
    FakeStore fake;
    fake.mode = 1;
    fake.saved = 1;
    ShowduinoEmergencyLatch latch;
    const ShowduinoEmergencyLatchStore store = makeStore(&fake);
    showduino_emergency_latch_init(&latch, &store);
    /* Simulate: button released at boot (raw HIGH with asserted LOW). */
    expect(showduino_estop_loop_open_from_raw(1, 0) == 0, "momentary input: released button reads healthy");
    expect(showduino_emergency_latch_is_latched(&latch),
           "healthy input at boot does not clear a restored latch");
    expect(fake.saveCalls == 0, "boot restore writes nothing");
  }

  /* 5 — Clear persists latched=0; a later boot then comes back clear. */
  {
    FakeStore fake;
    fake.mode = 1;
    fake.saved = 1;
    ShowduinoEmergencyLatch latch;
    const ShowduinoEmergencyLatchStore store = makeStore(&fake);
    showduino_emergency_latch_init(&latch, &store);
    expect(showduino_emergency_latch_is_latched(&latch), "latched before clear");
    expect(showduino_emergency_latch_clear(&latch) == 1, "clear persists");
    expect(!showduino_emergency_latch_is_latched(&latch), "clear unlatches in RAM");
    expect(!showduino_emergency_latch_was_restored(&latch), "clear drops the restored flag");
    expect(fake.saved == 0 && fake.lastSaved == 0, "clear wrote latched=0 to the store");
    ShowduinoEmergencyLatch nextBoot;
    showduino_emergency_latch_init(&nextBoot, &store);
    expect(!showduino_emergency_latch_is_latched(&nextBoot), "boot after an authorised clear is clear");
  }

  /* 6 — Clear when nothing is latched is a no-op success (no write). */
  {
    FakeStore fake;
    ShowduinoEmergencyLatch latch;
    const ShowduinoEmergencyLatchStore store = makeStore(&fake);
    showduino_emergency_latch_init(&latch, &store);
    expect(showduino_emergency_latch_clear(&latch) == 1, "clear with nothing latched succeeds");
    expect(fake.saveCalls == 0, "clear with nothing latched writes nothing");
  }

  /* 7 — Corrupt record: not latched, fault flagged, never trusted. */
  {
    FakeStore fake;
    fake.mode = -2; /* bad magic */
    ShowduinoEmergencyLatch latch;
    const ShowduinoEmergencyLatchStore store = makeStore(&fake);
    showduino_emergency_latch_init(&latch, &store);
    expect(!showduino_emergency_latch_is_latched(&latch), "corrupt record is not trusted as latched");
    expect(showduino_emergency_latch_store_fault(&latch), "corrupt record raises a store fault");
    expect(!showduino_emergency_latch_was_restored(&latch), "corrupt record reports no restore");
  }

  /* 8 — Read error: same fail-visible treatment as corrupt. */
  {
    FakeStore fake;
    fake.mode = -1;
    ShowduinoEmergencyLatch latch;
    const ShowduinoEmergencyLatchStore store = makeStore(&fake);
    showduino_emergency_latch_init(&latch, &store);
    expect(!showduino_emergency_latch_is_latched(&latch), "read error is not trusted as latched");
    expect(showduino_emergency_latch_store_fault(&latch), "read error raises a store fault");
  }

  /* 9 — Out-of-range stored byte: corrupt, not latched, fault flagged. */
  {
    FakeStore fake;
    fake.mode = -3;
    ShowduinoEmergencyLatch latch;
    const ShowduinoEmergencyLatchStore store = makeStore(&fake);
    showduino_emergency_latch_init(&latch, &store);
    expect(!showduino_emergency_latch_is_latched(&latch), "out-of-range stored byte is not trusted as latched");
    expect(showduino_emergency_latch_store_fault(&latch), "out-of-range stored byte raises a store fault");
  }

  /* 10 — Save failure on assert: RAM latch still holds, fault flagged. */
  {
    FakeStore fake;
    fake.saveFail = 1;
    ShowduinoEmergencyLatch latch;
    const ShowduinoEmergencyLatchStore store = makeStore(&fake);
    showduino_emergency_latch_init(&latch, &store);
    expect(showduino_emergency_latch_assert(&latch) == 0, "assert reports a failed persist");
    expect(showduino_emergency_latch_is_latched(&latch), "RAM latch still holds after a failed persist");
    expect(showduino_emergency_latch_store_fault(&latch), "failed assert persist raises a store fault");
    expect(fake.saved == 0, "failed persist really did not write");
  }

  /* 11 — Save failure on clear: RAM clears, fault flagged; the store
   * still says latched, so a reboot re-asserts (fail-safe direction). */
  {
    FakeStore fake;
    fake.mode = 1;
    fake.saved = 1;
    fake.saveFail = 1;
    ShowduinoEmergencyLatch latch;
    const ShowduinoEmergencyLatchStore store = makeStore(&fake);
    showduino_emergency_latch_init(&latch, &store);
    expect(showduino_emergency_latch_clear(&latch) == 0, "clear reports a failed persist");
    expect(!showduino_emergency_latch_is_latched(&latch), "RAM clears even when the persist fails");
    expect(showduino_emergency_latch_store_fault(&latch), "failed clear persist raises a store fault");
    expect(fake.saved == 1, "store still says latched after a failed clear persist");
    ShowduinoEmergencyLatch nextBoot;
    showduino_emergency_latch_init(&nextBoot, &store);
    expect(showduino_emergency_latch_is_latched(&nextBoot),
           "reboot after a failed clear persist re-asserts the latch");
  }

  /* 12 — No store attached: latch works in RAM only, never faults. */
  {
    ShowduinoEmergencyLatch latch;
    showduino_emergency_latch_init(&latch, nullptr);
    expect(showduino_emergency_latch_assert(&latch) == 1, "assert without a store succeeds in RAM");
    expect(showduino_emergency_latch_is_latched(&latch), "RAM-only latch holds");
    expect(!showduino_emergency_latch_store_fault(&latch), "RAM-only latch never reports a store fault");
    expect(showduino_emergency_latch_clear(&latch) == 1, "clear without a store succeeds in RAM");
  }

  /* 13 — Input level mapping (P4 GPIO25, INPUT_PULLUP). Installed
   * wiring is a momentary NO push button, asserted LOW: released HIGH
   * is healthy, pressed LOW asserts emergency. The helper takes the
   * asserted level as a parameter, so the alternate NC-loop mapping
   * (asserted HIGH: closed loop LOW healthy, open loop HIGH asserts)
   * is covered too — it applies only if the input is ever rewired. */
  {
    expect(showduino_estop_loop_open_from_raw(1, 0) == 0, "momentary mapping: HIGH (released) is healthy");
    expect(showduino_estop_loop_open_from_raw(0, 0) == 1, "momentary mapping: LOW (pressed) asserts emergency");
    /* NC-loop parameterisation, for reference only (not installed):
     * a disconnected wire floats to the pull-up (HIGH) and asserts. */
    expect(showduino_estop_loop_open_from_raw(0, 1) == 0, "NC-loop mapping: LOW (closed to GND) is healthy");
    expect(showduino_estop_loop_open_from_raw(1, 1) == 1, "NC-loop mapping: HIGH (open loop) asserts emergency");
    expect(showduino_estop_loop_open_from_raw(1, 1) == 1, "NC-loop mapping: disconnected wire reads HIGH, asserts emergency");
  }

  /* 14 — Reset returns the latch to a clean slate. */
  {
    FakeStore fake;
    fake.mode = 1;
    fake.saved = 1;
    ShowduinoEmergencyLatch latch;
    const ShowduinoEmergencyLatchStore store = makeStore(&fake);
    showduino_emergency_latch_init(&latch, &store);
    showduino_emergency_latch_reset(&latch);
    expect(!showduino_emergency_latch_is_latched(&latch), "reset clears the latch");
    expect(!showduino_emergency_latch_was_restored(&latch), "reset clears the restored flag");
    expect(!showduino_emergency_latch_store_fault(&latch), "reset clears the fault flag");
    expect(latch.assertionSeq == 0, "reset clears the assertion sequence");
  }

  std::printf("\n%d passed, %d failed\n", passes, failures);
  return failures == 0 ? 0 : 1;
}

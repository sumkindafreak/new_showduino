#ifndef SHOWDUINO_EMERGENCY_LATCH_H
#define SHOWDUINO_EMERGENCY_LATCH_H

/*
 * Host-testable Showduino emergency latch: persistence + input level mapping.
 *
 * Round-3 emergency decisions (authorised; see docs/emergency-latch-persistence.md):
 *
 *   1. A latched emergency PERSISTS across P4 reboots and power cycles.
 *      The latched state is written to non-volatile storage on every
 *      assertion and every authorised clear, and restored on boot.
 *   2. A healthy physical emergency input does NOT auto-clear a latched
 *      emergency. Clearing still needs the healthy input AND the existing
 *      two-stage Director confirmation (showduino_emergency_button.h).
 *   3. The P4 emergency input is a MOMENTARY normally-open push button
 *      to GND on GPIO25 (INPUT_PULLUP), confirmed installed wiring
 *      (Toby, 2026-12-07). Released reads HIGH (healthy); pressed reads
 *      LOW (emergency asserted). This header's level helper takes the
 *      asserted level as a parameter and pins that polarity so a
 *      future LOW/HIGH flip is caught by the host tests. It is NOT a
 *      normally-closed loop: do not change the asserted level to HIGH
 *      without rewiring + bench gate B-EMG-NC-2 (see BoardConfig.h).
 *
 * This header owns only the latch record and the level mapping. The
 * two-stage clear authorisation, debounce, and the Locate hold stay in
 * showduino_emergency_button.h / the P4 EmergencyInput module, and the
 * runtime consequences (performance invalidation, RESUME refusal, safe
 * idle) stay in ShowRuntimeOwner.h. Nothing here depends on a loaded
 * production, a .shdo file, or any audio asset.
 *
 * Persistence is behind a small store interface so the host tests can
 * use a RAM-backed fake while the P4 uses NVS (Preferences) — see
 * firmware/stage-engine-p4/ShowduinoStageEngineP4/src/EmergencyLatchStore.cpp.
 *
 * Store failure policy (deliberate, fail-visible not fail-silent):
 *   - Load finds no record yet (first boot): not latched, no fault.
 *   - Load fails or the record is corrupt (bad magic / out-of-range
 *     value): NOT latched, storeFault set. A corrupt record cannot
 *     prove a latch existed, and asserting emergency on every boot
 *     because NVS is unreadable would brick the rig; the fault flag
 *     is reported in the console status and capabilities instead, and
 *     NVS health is a bench item. The loop itself still asserts
 *     emergency independently of the store.
 *   - Save fails on assert: the latch still holds in RAM (the show
 *     stays stopped), storeFault set, and the failure is logged; the
 *     latch will NOT survive the next reboot, which is a fault to fix,
 *     not a state to trust.
 *   - Save fails on clear: the store still says latched, so a reboot
 *     re-asserts the latch (fail-safe direction). The failure is
 *     logged and flagged.
 *
 * Showduino software emergency handling is NOT a substitute for
 * independent, appropriately rated hardware safety systems. Software
 * testing alone is not safety certification — see
 * docs/emergency-latch-persistence.md.
 */

#include <stdint.h>
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Magic that marks a valid persisted latch record ("ESTO"). The P4
 * NVS store writes it beside the latched byte; a record without it is
 * treated as corrupt, never as latched. */
#define SHOWDUINO_EMERGENCY_LATCH_MAGIC 0x4553544FUL

typedef struct ShowduinoEmergencyLatchStore {
  void *ctx;
  /*
   * Load the persisted record.
   *   1: valid record present, *latchedOut set to 0 or 1.
   *   0: no record exists yet (first boot — not an error).
   *  -1: read error, or the record is corrupt (bad magic / bad value).
   */
  int (*load)(void *ctx, uint8_t *latchedOut);
  /* Persist the latched byte. Returns 1 on success, 0 on write failure. */
  int (*save)(void *ctx, uint8_t latched);
} ShowduinoEmergencyLatchStore;

typedef struct ShowduinoEmergencyLatch {
  uint8_t latched;       /* emergency currently latched (RAM truth) */
  uint8_t restored;      /* latched state was read back from the store at boot */
  uint8_t storeFault;    /* last load/save failed, or stored record corrupt */
  uint8_t hasStore;      /* a store was attached at init */
  uint32_t assertionSeq; /* increments on every assertion (supersedes a pending clear) */
  ShowduinoEmergencyLatchStore store;
} ShowduinoEmergencyLatch;

static inline void showduino_emergency_latch_reset(ShowduinoEmergencyLatch *l) {
  if (!l) return;
  memset(l, 0, sizeof(*l));
}

static inline void showduino_emergency_latch_init(ShowduinoEmergencyLatch *l,
                                                  const ShowduinoEmergencyLatchStore *store) {
  if (!l) return;
  showduino_emergency_latch_reset(l);
  if (!store || !store->load || !store->save) return;
  l->store = *store;
  l->hasStore = 1;
  uint8_t saved = 0;
  const int rc = store->load(store->ctx, &saved);
  if (rc == 1) {
    if (saved > 1) {
      /* Out-of-range value: corrupt record, not a latch. */
      l->storeFault = 1;
      return;
    }
    l->latched = saved;
    l->restored = saved;
    return;
  }
  if (rc == 0) return; /* No record yet: first boot, clear, no fault. */
  l->storeFault = 1;   /* Read error / corrupt record. */
}

/* Assert (latch) the emergency and persist it. Returns 1 when the
 * latch is persisted (or no store is attached), 0 when the persist
 * failed — the RAM latch still holds and storeFault is set. */
static inline int showduino_emergency_latch_assert(ShowduinoEmergencyLatch *l) {
  if (!l) return 0;
  l->latched = 1;
  l->assertionSeq++;
  if (!l->hasStore) return 1;
  if (l->store.save(l->store.ctx, 1)) return 1;
  l->storeFault = 1;
  return 0;
}

/* Clear a latched emergency and persist the clear. Callers must have
 * already enforced the clear preconditions (healthy loop + two-stage
 * Director confirmation). Returns 1 on success (or when nothing was
 * latched), 0 when the persist failed — the store still says latched,
 * so a reboot re-asserts (fail-safe direction). */
static inline int showduino_emergency_latch_clear(ShowduinoEmergencyLatch *l) {
  if (!l) return 0;
  if (!l->latched) return 1;
  l->latched = 0;
  l->restored = 0;
  if (!l->hasStore) return 1;
  if (l->store.save(l->store.ctx, 0)) return 1;
  l->storeFault = 1;
  return 0;
}

static inline int showduino_emergency_latch_is_latched(const ShowduinoEmergencyLatch *l) {
  return (l && l->latched) ? 1 : 0;
}

static inline int showduino_emergency_latch_was_restored(const ShowduinoEmergencyLatch *l) {
  return (l && l->restored) ? 1 : 0;
}

static inline int showduino_emergency_latch_store_fault(const ShowduinoEmergencyLatch *l) {
  return (l && l->storeFault) ? 1 : 0;
}

/*
 * Emergency-input level mapping (P4 GPIO25, INPUT_PULLUP).
 *   rawLevel == assertedLevel  -> input asserted  -> emergency asserted.
 *   rawLevel != assertedLevel  -> input released  -> healthy.
 * Installed wiring is a momentary NO push button, asserted level LOW:
 * released reads HIGH (healthy), pressed reads LOW (asserted). The
 * helper is explicit about which polarity it is given, so a polarity
 * flip is a one-line, test-visible change; it also covers the
 * normally-closed loop mapping (asserted HIGH: closed loop LOW is
 * healthy, open loop / cut / disconnected wire reads HIGH and asserts)
 * for use only if the input is ever rewired to an NC loop.
 * NOTE on the momentary mapping: a disconnected wire floats to the
 * pull-up (HIGH = healthy), so a cut wire does NOT fail safe on this
 * input — that is a property of the momentary NO wiring, not of this
 * mapping, and is a bench/commissioning item.
 */
static inline int showduino_estop_loop_open_from_raw(int rawLevel, int assertedLevel) {
  return (rawLevel == assertedLevel) ? 1 : 0;
}

#ifdef __cplusplus
}
#endif

#endif /* SHOWDUINO_EMERGENCY_LATCH_H */

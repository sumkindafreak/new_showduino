# Showduino emergency latch: persistence, momentary input, and invalidation (Round 3)

Authoritative record for the Round-3 emergency-system work (workstream WS1,
target February 2027), as integrated onto firmware main. It states what the
P4 Stage Engine does, where it is implemented, and what still needs a bench
to prove. It does not replace the bench: **nothing in this document is a
physical acceptance record.**

> **Adaptation note (integration, 2026-12-07):** WS1 implemented this work
> for a normally-closed loop on GPIO25. Toby confirmed 2026-12-07 that the
> installed GPIO25 wiring is a **momentary normally-open push button**
> (active-LOW), so the NC-loop change was **not** applied: the asserted
> level stays LOW, the pin stays GPIO25, and every NC-loop passage in
> this document has been reworded to the installed momentary wiring.
> The latch persistence and performance-invalidation logic is
> polarity-independent and is ported as WS1 wrote it. Any future move to
> an NC loop needs the wiring replaced first plus bench gate B-EMG-NC-2.

## 1. The authorised rules

1. **A latched emergency persists across P4 reboots and power cycles.**
   The latch is written to non-volatile storage (NVS) on every assertion
   and every authorised clear, and restored on boot.
2. **A healthy physical input does NOT auto-clear a latched emergency.**
   Clearing needs a healthy (released) input **and** the existing two-stage
   Director confirmation (request → confirm within 12 s).
3. **Any emergency interruption invalidates the current performance.**
   The interrupted performance can never be resumed.
4. **Clearing returns the system to a safe idle state** (runtime IDLE,
   timeline stopped, outputs in their safe state).
5. **RESUME is refused after any emergency interruption.** A deliberate
   new START is required. (This supersedes the Round-2 rule, under which
   a running show interrupted by ESTOP could be resumed after the clear;
   only an ESTOP-interrupted *pause* latched RESUME off.)
6. **Emergency lighting stays independent of production playback and
   audio-file availability.** The emergency-white path reads no .shdo
   file, no loaded production, and no audio asset.

## 2. Latch persistence — how it works

### Code

- `protocol/showduino_emergency_latch.h` — host-testable latch logic plus
  the input level mapping helper. It owns no hardware and no production state.
- `firmware/stage-engine-p4/ShowduinoStageEngineP4/src/EmergencyLatchStore.{h,cpp}`
  — the P4 NVS backing: `Preferences` namespace `"emergency"`, keys
  `"magic"` (`uint32`, `SHOWDUINO_EMERGENCY_LATCH_MAGIC` = `0x4553544F`,
  `"ESTO"`) and `"latched"` (`uint8`, 0/1).
- `ShowduinoStageEngineP4.ino` — `gEmergencyLatch` (global), restored in
  `setup()` after `emergencyInputBegin()` and before any show can start;
  re-asserted after `gRuntime.bootToIdle()` via
  `triggerEmergency(EmergencySource::Restored)` (source id 6).

### Behaviour

| Situation | Result |
| --- | --- |
| First boot, no NVS record | Not latched, no fault. |
| Boot, stored `latched=1` | Latch restored; full emergency state re-asserted (outputs safe, emergency pixels white, Director notified with `STATE:EMERGENCY:ACTIVE`). Input health is irrelevant to the restore. |
| Boot, stored `latched=0` | Clear. |
| Boot, NVS record corrupt (bad magic / out-of-range value) or unreadable | **Not** latched, store fault flagged (`ESTOP:LATCH:CLEAR(store-fault)` + console warning). A corrupt record cannot prove a latch existed, and asserting emergency on every boot because NVS is unreadable would brick the rig. The fault is reported instead of hidden; the physical button still asserts emergency independently of the store. NVS health is a bench item. |
| Assert, NVS save fails | Latch still holds in RAM (the show stays stopped); fault flagged and logged. It will **not** survive the next reboot — a fault to fix, not a state to trust. |
| Clear, NVS save fails | RAM clears, fault flagged; the store still says latched, so the next boot re-asserts (fail-safe direction). |

The store interface (`ShowduinoEmergencyLatchStore`: `load`/`save` function
pointers) exists so the host tests can use a RAM-backed fake while the P4
uses NVS. Host coverage is in
`tools/production-tests/test_emergency_latch.cpp` (53 checks, wired into
`tools/production-tests/run_tests.sh`).

### What the restore does and does not do

- It re-asserts the **latch and the safe outputs** (see §5). It does not
  restart, resume, or rebuild any performance.
- A Director that connects after the boot learns the latched state from
  the HELLO reply: `sendCapabilities()` reports `ESTOP:LATCH:ACTIVE(restored)`.
- The `restored` flag is diagnostic only; the latch behaves identically
  whether it was asserted live or restored.

## 3. The momentary input — SUS-06 pinned to the installed wiring

### The discrepancy

- The user profile's pin map and the established installation wiring
  describe GPIO25 as a **momentary normally-open push button** to GND
  (`INPUT_PULLUP`, released = HIGH = healthy, pressed = LOW = emergency),
  with `SHOWDUINO_ESTOP_ASSERTED_LEVEL LOW`.
- Round 3 WS1 instead implemented a **normally-closed loop** (asserted
  level HIGH: closed = LOW = healthy, open = HIGH = emergency), on the
  understanding that the installed wiring was an NC loop.
- A momentary NO button and an NC loop are opposite polarities and
  cannot share one input configuration: NC-loop firmware with a
  momentary NO button fitted would sit in permanent emergency (released
  = HIGH = asserted under the NC mapping).

### The resolution (integration, 2026-12-07)

Toby confirmed 2026-12-07 the installed GPIO25 wiring is the momentary
NO push button. **The NC-loop change was therefore NOT applied.** The
pin did not change (still P4 GPIO25), the mode did not change (still
`INPUT_PULLUP`), and the asserted level did **not** change (stays LOW):

| | Installed (momentary) | WS1 NC loop (NOT applied) |
| --- | --- | --- |
| `SHOWDUINO_ESTOP_ASSERTED_LEVEL` | `LOW` | `HIGH` |
| Healthy | Released, pin HIGH | Closed loop, pin LOW |
| Emergency | Pressed, pin LOW | Open loop, pin HIGH |
| Disconnected wire | Pin HIGH (pull-up) = **healthy** — silent failure | Pin HIGH (pull-up) = **emergency** — fails safe |

Wiring as installed: GPIO25 → momentary NO push button → GND. The
BoardConfig.h comment pins this (F-01): do not flip the asserted level
and do not reword the input as an NC loop without rewiring + bench gate
B-EMG-NC-2.

One failure mode this mapping does **not** cover: a disconnected or cut
wire floats to the pull-up and reads healthy, so a broken button wire
does **not** assert emergency. That is a property of the momentary NO
wiring with a pull-up, not of the level mapping, and is a commissioning
item (continuity checks on the button wiring), not something software
can detect on this pin.

### Where the change lives

- `firmware/stage-engine-p4/ShowduinoStageEngineP4/BoardConfig.h` —
  pinning comment only (F-01): momentary NO confirmed, asserted level
  stays LOW, NC loop explicitly forbidden without rewiring + B-EMG-NC-2.
  No level change.
- `src/EmergencyInput.{h,cpp}` — unchanged by this integration: still
  momentary docs + log wording ("button PRESSED / RELEASED").
- `protocol/showduino_emergency_button.h` — unchanged: a "press" in
  that header is the post-debounce press event.
- `protocol/showduino_emergency_latch.h` —
  `showduino_estop_loop_open_from_raw(raw, assertedLevel)` pins the
  polarity in host tests as a parameter (momentary: LOW asserts;
  NC-loop parameterisation also covered for reference only).
- `ShowduinoStageEngineP4.ino` — console status reports
  `btn=PRESSED/RELEASED` and `latch=...`; capabilities report
  `ESTOP:LATCH:...`; clear-reject logs say "button asserted". The wire
  codes the Director parses (`BUTTON_ACTIVE`, `ERR:ESTOP_HELD`) are
  **unchanged** for compatibility.
- `src/StageDiagnostics.cpp` — [08] test prompts unchanged (press/release
  the button); not reworded to loop open/close.

### The wireless stations match — deliberately

The C3 Emergency Nodes keep their **momentary NO pushbutton** on GPIO4
(`INPUT_PULLUP`, pressed = LOW; `firmware/c3-emergency-node/.../BoardConfig.h`).
They assert the global latch over ESP-NOW and can never clear it. The P4
input and the wireless stations now share the same momentary polarity.

## 4. Clear preconditions, invalidation, safe idle

### Clear (unchanged in shape, now complete in fact)

1. The physical button must be **released (healthy)** — a pressed button
   blocks both the request and the confirm (`BUTTON_ACTIVE` / `ERR:ESTOP_HELD`).
2. The Director must complete the two-stage confirmation
   (`EMERGENCY:CLEAR` → `EMERGENCY:CLEAR_CONFIRM` within 12 s;
   `showduino_emergency_button.h`). A new assertion supersedes a pending
   clear; expiry cancels it.
3. On clear, the latch is persisted as `latched=0` (see §2).

The USB maintenance path (`EMERGENCY:CLEAR` on the local console,
`clearEmergencyStop()`) follows the same button-released rule.

### Invalidation and RESUME refusal

`ShowRuntimeOwner.h` (`emergencyInvalidatedPerformance`):

- Set in `onEmergencyStop()` when the timeline was **Running or Paused**
  at assertion time. `rt.aborted` is set as well, so the aborted
  performance is visible on the `SHOW:RUNTIME` wire line.
- **Not** set when no performance was active (idle / loaded / finished):
  an emergency with nothing playing invalidates nothing, and a later
  show starts, pauses, and resumes normally.
- `handleResume()` refuses while it is set:
  `REJECTED:SHOW:EMERGENCY_INVALIDATED`. The older, narrower reply
  `REJECTED:SHOW:ESTOP_INTERRUPTED_PAUSE` is still returned first when
  the interrupted show was already paused (the `estopInterruptedPause`
  latch is kept for that case and for node-level compatibility).
- Cleared by a deliberate fresh `SHOW:START` (`handleRun`, which also
  clears `rt.aborted`), by a deliberate scene start
  (`handleStartScene` — a scene start is a fresh start from a
  checkpoint), or by a normal `SHOW:STOP`. A `SHOW:STOP` taken
  **during** the emergency keeps the flag until the clear lands, so the
  clear still returns to safe IDLE.
- `onEmergencyCleared()` returns to **safe IDLE** with the frozen
  timeline stopped when a performance was invalidated. The loaded
  production stays loaded (cues + name intact), so a deliberate new
  START can run it from the beginning. With no invalidated performance,
  the previous behaviour stands (IDLE, or SHOW_LOADED when a production
  is selected but not running).

### Node-level resume (scope note)

The specialist nodes keep their Round-2 pause-scoped latch
(`estopWhilePaused` in `protocol/showduino_show_clock.h`): a node refuses
`RESUME` after an ESTOP interrupted its pause. The show-level rule above
does not depend on extending that latch, because nodes only resume on a
P4 `RESUME` broadcast and the P4 never broadcasts one after an
invalidated performance. Harmonising the shared clock to latch resume
off for running shows too is a possible follow-up; it is not required
for the P4-authoritative `SHOW:RESUME` rule. See
`docs/pause-resume-protocol.md` §4.

## 5. Emergency lighting independence (verified in code)

The emergency-white path reads no production, no .shdo file, and no audio
asset:

- `triggerEmergency()` calls `emergencyPixelsSetWhite()` (GPIO24
  signage line, RMT-driven, `src/EmergencyPixels.cpp`) and
  `showPixelsOnEmergency(true)` (GPIO23 show line,
  `src/ShowPixels.cpp:521` — renders emergency white directly from the
  local pixel engine) **unconditionally**, before any audio is attempted.
- `stageAudioStartEmergency()` failing (missing `emergency.wav`, no SD)
  only logs a warning; the latch stays active — the existing
  `triggerEmergency()` code already says so, and the boot log repeats it.
- Emergency takes priority over effects, tests, ownership changes, and
  blackouts (repo `AGENTS.md`); saved show brightness must not dim
  emergency white.
- Clearing returns signage to locator green and leaves show pixels OFF;
  interrupted effects never auto-resume.

The RMT/white rendering itself is hardware-only and has no host test
(the audit already recorded this as bench-only); the independence claim
above is a code trace, and the behaviour is a bench item (§7).

## 6. Diagnostics

- USB console status (`printLocalConsoleStatus()`):
  `emergency=ACTIVE|CLEAR btn=PRESSED|RELEASED latch=ACTIVE|ACTIVE(restored)|CLEAR|CLEAR(store-fault)
  locate_hold=... pending_clear=...`, plus `gpio25 btn=... stable=...`.
- Capabilities (HELLO reply, `sendCapabilities()`):
  `ESTOP:LATCH:<status>`. A Director connecting after boot learns a
  restored latch here.
- Serial logs on assert/clear/persist-failure, and the boot log notes a
  restored latch or a store fault.
- WebUI/API source name (`src/WebApiHandlerBase.h`): source ids now
  include 6 = `restored` (5 = `node-loss` arrives with F-03).

## 7. Bench tests this work needs

These are **not** passed — there is no hardware in this workstream.
They belong in the Round-3 bench checklist (see also
`docs/physical-test-checklist.md`):

1. **B-EMG-LATCH-1 — latch survives reboot.** Start a show, assert
   emergency (press the button), reboot the P4 with the button released.
   Expect: emergency still latched on boot, `ESTOP:LATCH:ACTIVE(restored)`
   in capabilities, show cannot start, Director shows ACTIVE.
2. **B-EMG-LATCH-2 — latch survives a full power cycle.** As 1, with
   mains power removed (not just reset) and the button released throughout.
3. **B-EMG-LATCH-3 — healthy input never clears.** After 1/2, with the
   button released and no Director action, confirm the latch is still active
   after 60 s and after a second reboot.
4. **B-EMG-LATCH-4 — clear still needs released button + two-stage confirm.**
   With the button held pressed, Director clear request and confirm are both
   rejected (`BUTTON_ACTIVE`); release the button, request, confirm within
   12 s → cleared, `ESTOP:LATCH:CLEAR`, runtime IDLE.
5. **B-EMG-LATCH-5 — RESUME refused, new START required.** Interrupt a
   running show with emergency, clear, attempt `SHOW:RESUME` → refused
   (`REJECTED:SHOW:EMERGENCY_INVALIDATED`); `SHOW:START` runs the same
   production from the beginning. Repeat with the show paused when
   ESTOP fires → refused (`REJECTED:SHOW:ESTOP_INTERRUPTED_PAUSE`).
6. **B-EMG-LATCH-6 — safe idle on clear.** After 5, confirm the runtime
   is IDLE, the timeline is stopped, show pixels are OFF, signage is
   locator green, and nothing auto-resumes.
7. **B-EMG-BTN-1 — momentary button wiring.** With the button released,
   the P4 runs normally. Press the button → emergency asserts. Release
   → latch stays active (no auto-clear). Measure GPIO25: released ≈
   3.3 V, pressed ≈ 0 V (pull-up).
8. **B-EMG-NC-2 — gate before any NC-loop move.** Confirm the installed
   contacts are momentary NO (continuity only while pressed). If the
   input is ever rewired to NC contacts, re-run the NC bench items and
   only then flip the asserted level — never before.
9. **B-EMG-BTN-3 — Locate hold.** Hold the button pressed for 8 s →
   Director Locate requested once; releasing the button does not clear
   the latch.
10. **B-EMG-LIGHT-1 — emergency lighting independence.** Delete or
    corrupt `emergency.wav` (and unload any production) and assert
    emergency. Expect: GPIO24 signage all white, GPIO23 all white,
    latch active; the missing audio is a logged warning only.
11. **B-EMG-STORE-1 — NVS health.** After several assert/clear cycles,
    confirm the console status never shows `CLEAR(store-fault)` and
    the latch state is correct after each reboot. (A store fault on the
    bench means NVS/partition work, not a latch-logic change.)

## 8. Safety boundary — read this first

Showduino's software emergency handling is **not** a substitute for
independent, appropriately rated hardware safety systems (hardwired
e-stop chain, fire/evacuation systems, mains isolation, or a safety
PLC where the venue requires one). The momentary button input, the NVS
latch, and the pixel overrides are theatrical/show-control safety
behaviour, implemented and host-tested in software. **Software testing
alone is not safety certification.** Venue use needs a site-specific risk
assessment, independent safety systems verified separately from
Showduino, and physical acceptance of the bench tests in §7 (plus the
audit's B-EMG-1…7). Do not present host-test results as proof of
physical safety behaviour.

## 9. Host tests

- `tools/production-tests/test_emergency_latch.cpp` (new, 53 checks):
  first boot, assert/restore/clear persistence, healthy input never
  clears a restored latch, corrupt/read-error/out-of-range store
  handling, save-failure directions, no-store RAM-only mode, input
  level mapping for both polarities (installed momentary first), reset.
- `tools/production-tests/test_timeline_runtime.cpp` (updated by F-03):
  ESTOP during a running show invalidates + refuses resume with
  `EMERGENCY_INVALIDATED`, clear returns to safe IDLE, fresh START
  re-runs from cue 0, ESTOP-interrupted pause keeps its
  `ESTOP_INTERRUPTED_PAUSE` reply, safe-stop-during-emergency clears
  to IDLE with the production still loaded, and emergencies with no
  active performance invalidate nothing (new
  `testEmergencyWithNoPerformance`).
- `tools/production-tests/test_scene_recovery.cpp` (updated by F-03): the
  emergency→clear→scene-start flow now expects IDLE after the clear,
  and a scene start after an invalidation clears the flag so a later
  pause/resume works normally.
- Full production suite: **682 PASS, 0 FAIL** on the Round-3 branch
  (baseline 599 + 53 new latch checks + 30 new/changed runtime
  expectations). The standalone `shdo_validator_diff` step still
  SKIPs without a website checkout, as on the base.
- `tools/emergency-button-tests/test_emergency_button.cpp`: ALL PASS
  (comment-only change to its header).
- `tools/protocol-tests/run_tests.sh`: 2 pre-existing failures on the
  base commit too (stale pixel-default expectations vs the AUD-M29
  rule) — unrelated to this workstream.

## 10. What changed, file by file

| File | Change |
| --- | --- |
| `protocol/showduino_emergency_latch.h` (new) | Latch record + store interface + input level helper (momentary wording; NC parameterisation for reference only). |
| `protocol/showduino_emergency_button.h` | Unchanged (momentary press event). |
| `firmware/.../src/EmergencyLatchStore.{h,cpp}` (new) | NVS store (`emergency` / `magic` + `latched`). |
| `firmware/.../ShowduinoStageEngineP4.ino` | Latch init/restore in `setup()`; persist on assert/clear; `EmergencySource::Restored` (id 6); latch diagnostics; momentary wording kept. |
| `firmware/.../BoardConfig.h` | Pinning comment only (F-01): momentary NO confirmed, asserted level stays LOW. NC-loop change NOT applied. |
| `firmware/.../src/EmergencyInput.{h,cpp}` | Unchanged (momentary). |
| `firmware/.../ShowRuntimeOwner.h` | `emergencyInvalidatedPerformance`, RESUME refusal, safe-idle clear, `rt.aborted` marking (F-03). |
| `firmware/.../src/StageDiagnostics.cpp` | [08] test prompts unchanged (press/release). |
| `firmware/.../src/WebApiHandlerBase.h` | Source name for id 6 (`restored`); id 5 (`node-loss`) with F-03. |
| `tools/production-tests/test_emergency_latch.cpp` (new) + `run_tests.sh` | New host suite. |
| `tools/production-tests/test_timeline_runtime.cpp`, `test_scene_recovery.cpp` | Updated pinned expectations to the Round-3 rules (F-03). |
| Docs (see §3) | Momentary pinning + persistence + invalidation + safety disclaimer. |

## 11. Open points for Toby

1. **The installed wiring is a momentary NO button — confirmed.**
   The NC-loop firmware change was deliberately **not** applied, so no
   rewiring is needed for this integration. If the input is ever moved
   to NC contacts, the wiring must be replaced **before** any NC-loop
   firmware is flashed — otherwise the rig will sit in permanent
   emergency. Bench test B-EMG-NC-2 is the gate. (No pin reassignment:
   the change would be level-only, GPIO25 unchanged.)
2. **Node-level resume latch stays pause-scoped** (§4). The P4 rule
   covers the show; harmonising the shared show clock is optional
   follow-up, not a blocker.
3. **A disconnected button wire reads healthy.** This is inherent to a
   momentary NO input with a pull-up; it needs commissioning continuity
   checks on the button wiring, not more software.
4. **NVS partition health** is assumed (the P4 already uses
   `Preferences` for system audio). If the bench ever shows
   `CLEAR(store-fault)`, that is a partition/NVS fault to fix, not a
   latch-logic fault.

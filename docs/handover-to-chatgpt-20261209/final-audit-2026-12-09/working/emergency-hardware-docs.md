# Showduino — Final audit: emergency system, hardware evidence, documentation consistency

**Auditor:** emergency-systems / hardware-evidence auditor · **Date:** 2026-12-09
**Brief:** Toby's final cross-repository audit brief, 9 Dec 2026 · **Target release:** Feb 2027
**Scope:** (1) emergency system, (2) Toby's hardware verification records, (3) documentation consistency.
**Basis read in full:** `~/workspace/showduino-dev/AUDIT_REFRESH_2026-12-09.md` (incl. §1 limits),
`~/workspace/showduino-dev/handover-docs/AUDIT_TRACKER.md`,
`~/workspace/showduino-dev/handover-docs/BENCH_TEST_CHECKLIST.md`,
`~/workspace/showduino-dev/SESSION_2_IMPLEMENTATION_REPORT_2026-12-08.md`,
`~/workspace/showduino-dev/IMPLEMENTATION_FIRMWARE_2026-12-07.md`,
`~/workspace/showduino-review/AUDIT_RECONCILIATION_2026-12-07.md`;
plus, by targeted read/grep (no execution of repo content, no git/test runs):
`~/workspace/showduino-dev/new_showduino/` (local branch `muse/dev-integration-2026-12-07`, HEAD `b846e95`),
`~/workspace/showduino-review/{SHDO_AUDIT.md,HANDOVER.md,BENCH_CHECKLIST.md,ROUND2_REPORT.md,HIGHS_FIX_REPORT.md}`,
`~/workspace/showduino-review/round3/reports/{docs-audit.md,audio-inventory.md,ws-emergency.md,ws-h24.md}`,
`~/workspace/showduino-dev/handover-docs/{CURRENT_SYSTEM_STATE.md,KNOWN_ISSUES.md,INTEGRATION_REGISTER.md,RELEASE_READINESS.md,DEVELOPMENT_HANDOVER.md}`.

**Audit only. No merge, push, delete, or force-push. No firmware overwritten. No new features.
No hardware assumptions changed. Nothing in `~/workspace/showduino-review/round3/` was executed;
`~/workspace/showduino-review/repo/` (stale 30 Nov snapshot, `94af311`) was not used as evidence.**

## 0. Verdicts (headline)

### 0.1 Emergency system — NOT SAFE TO RELY ON YET, but the design on the integration branch is sound in code

- **What is genuinely safe (in code, host-tested only):** the momentary-button input handling,
  the NVS persistent latch (F-02), the performance-invalidation / RESUME-refused rule (F-03),
  the two-stage Director clear that refuses while the button is held, the all-node emergency
  fan-out, and emergency-white lighting that does not depend on playback or audio files.
  All of this exists **only on the local integration branch** (`muse/dev-integration-2026-12-07`,
  HEAD `b846e95`, 7 commits ahead of main `c0c2ddff`, 12 behind main `3f17752`). It is **not on
  main**, **never compiled** (no Arduino/ESP-IDF/PlatformIO toolchain exists in this VM),
  **never flashed, never bench-tested**. Host tests (Session 2, 2026-12-08 00:11: production
  536 PASS incl. latch suite 53/0; director 138 PASS) were **carried, not re-run** in the
  9 Dec refresh (execution-risk notices) — do not cite them as current until re-run.
- **What is NOT safe / does not exist:**
  1. **No fail-safe broken-wire detection on the P4 GPIO25 input.** A cut wire floats HIGH
     (pull-up) = healthy. This is a property of the confirmed momentary normally-open wiring,
     not a bug that can be fixed in software on this pin. There is **no** broken-wire detection
     anywhere in code; a continuity check at commissioning is the only mitigation, and it is
     not a runtime safety function. B-EMG-6 as written **cannot pass by design** and must be
     reworded (Toby decision D-8 in the refresh report).
  2. **Main (`3f17752`) still runs the old emergency rules:** RAM-only latch (lost on reboot),
     and RESUME after emergency is still possible (`ShowRuntimeOwner.h:419-445,506-525` on main).
     Anyone flashing main today gets neither F-02 nor F-03.
  3. **No bench proof at all.** Zero bench tests have passed anywhere in this programme
     (§2). Every emergency claim below is code + host-test evidence only.
  4. **Software emergency handling is not safety certification** and is not a substitute for
     independent, appropriately rated hardware safety systems (stated in
     `docs/emergency-latch-persistence.md` §8, `docs/emergency-node.md:18`, and the WS1 report).
     Venue use needs a site-specific risk assessment and physical acceptance.
- **One residual code gap (defence-in-depth, not a live hole on the tested path):**
  `handleRun()`'s resume-from-PAUSED path does not consult `emergencyInvalidatedPerformance`
  directly; it relies on `onEmergencyCleared()` having forced IDLE. Pin with a host test
  when the suites re-run (§1.5).

### 0.2 Hardware verification evidence — real history exists, but it validates NOTHING current

- Toby **did** hardware-test Showduino in Oct–Nov 2026: first combined audio/visual playback
  29 Oct 2026; a 22-second full-node show owner-reported running 2 Nov 2026; individual
  Audio Node / P4 pixel checks 27 Oct 2026. **None of it is a signed pass, none records the
  firmware revision/commit flashed, and none of it validates the current integration branches
  or main.** The only safety-relevant bench record is a **FAIL**: 31 Oct 2026 Emergency
  clearance failures + unresponsive Director (safety gate FAIL/BLOCKED), later owner-reported
  fixed in a local flashed copy (2 Nov) — again with no revision recorded and no signed
  re-test. See the full register in §2.
- **STOMP V0.1.0 "bench-verified" provenance FAILS:** no dated bench record, revision, or
  log for V0.1.0 was found anywhere searched. The only source is a parenthetical assertion
  in the bench checklist itself ("V0.1.0 was bench-confirmed before"). Treat V0.1.0 as
  **unverified until B-STOMP-1 re-verifies it** (§2.7). This corrects the brief's premise,
  which presented V0.1.0 bench verification as established fact.

### 0.3 Documentation — the worst errors are safety-relevant and still live on main

- **Worst:** `docs/comms-ota.md:108` (firmware repo, on main and on the integration branch):
  "P4 GPIO25 hardwired NC remains independent of Comms" — **false**. Installed wiring is a
  momentary NO push button. An operator/maintainer following this doc would expect a cut wire
  to assert emergency; on the real wiring it does the opposite. Unmerged branch
  `docs/gpio25-wiring-2026-12-08` may fix it; **not verified** whether it touches this file.
- **Second worst:** `Showduino_Manual.docx` (website repo root) describes relay/DMX hardware
  and an **"Auto Resume Last Show"** setting — the compiler refuses relay/DMX outright and
  the safety contract forbids auto-resume. An operator following it would author un-runnable
  shows and expect forbidden behaviour.
- **Third:** the handover bench checklist itself is stale in three safety places: B-EMG-NC-2
  still instructs confirming an NC loop; B-EMG-6 still demands cut-wire = asserted; B-OTA-1
  still says "no in-code block exists today" (the Comms apply-path gate was verified on
  9 Dec — see §1.8). Full list in §3.

### Classification key used in this report (per task brief)

| Task classification | Meaning here |
|---|---|
| VERIFIED FIXED | Hardware-confirmed (bench pass with log + revision). **Nothing in scope qualifies.** |
| IMPLEMENTED — firmware compilation confirmed | Sketch compiled with a real toolchain. **Nothing in scope qualifies** (no toolchain in VM; no CI run on the branches). |
| IMPLEMENTED — host tests passed | Code on a branch + host suite green (Session 2, 2026-12-08, carried not re-run). |
| IMPLEMENTED — awaiting compilation | Code on a branch, host tests not run or not applicable. |
| PARTIALLY IMPLEMENTED | Part of the function exists; a named part is missing/blocked. |
| UNRESOLVED — coding required | No code on any integration branch. |
| BLOCKED — external dependency | Needs something outside code (Toby's files, a decision, a reflash, bench access). |
| SUPERSEDED | Replaced by a later authorised decision. |
| DUPLICATE | Same defect/record as another item. |
| OPTIONAL — not required for initial release | Out of the Feb 2027 release candidate by decision. |

Note: the tracker (`AUDIT_TRACKER.md`) uses different labels (FIXED—AWAITING HARDWARE
VERIFICATION / PARTIALLY FIXED / UNRESOLVED / BLOCKED). Where this report cites a tracker
row, both labels are given.

---

## 1. Emergency system reconciliation

Authoritative wiring fact (Toby, 2026-12-07 23:47 GMT, pinned in code):
**P4 GPIO25 = momentary push button, normally-open, active-LOW, to GND.**
`firmware/stage-engine-p4/ShowduinoStageEngineP4/BoardConfig.h:142-165`:
`SHOWDUINO_ESTOP_GPIO 25`, `SHOWDUINO_ESTOP_ASSERTED_LEVEL LOW`,
`SHOWDUINO_ESTOP_PIN_MODE INPUT_PULLUP`, 30 ms debounce, 8 s locate-hold,
12 s clear-request timeout. Comment block (lines 149-155) pins the wiring and forbids
changing the asserted level to HIGH or rewording as NC without rewiring + bench gate
B-EMG-NC-2. Pin stays GPIO25. WS1's NC-loop flip was **correctly rejected and NOT applied**
(Session 2 commit `568d65f`, F-01 adapted).

The C3 wireless Emergency Nodes are a **different** input and must not be conflated:
momentary NO pushbutton to GND, `INPUT_PULLUP`, **GPIO4** (not GPIO25),
`firmware/c3-emergency-node/ShowduinoC3EmergencyNode/BoardConfig.h:10,15,32`,
`docs/emergency-node.md:62`. Pressed = LOW = assert.

### 1.1 Emergency activation

| Aspect | Evidence | Status |
|---|---|---|
| P4 physical press asserts + latches | `BoardConfig.h:142-165`; `src/EmergencyInput.h` ("Press latches, release never clears, button never clears"); `ShowduinoStageEngineP4.ino:399` `emergencyLocked` set | IMPLEMENTED — host tests passed (main + branch; behaviour host-tested in latch suite) |
| Press → all-node fan-out before audio | `.ino:422-430`: `stageAudioStopShow()`, `stageAmbienceOnEmergency(true)`, `audioNodeLinkOnEmergency(true)`, `lampNodeLinkOnEmergency(true)`, `pixelNodeLinkOnEmergency(true)`, `mosfetNodeLinkOnEmergency(true)`, `emergencyNodeLinkOnEmergency(true)`, then `gRuntime.onEmergencyStop(...)`; emergency pixels at `:431-432` **before** `stageAudioStartEmergency()` (`:445`) | IMPLEMENTED — host tests passed (code-verified on main `c0c2ddff`; F-05 preserved verbatim in Session 2) |
| Director ESP-NOW emergency bypass | `EspNowTransport.h:103,139` — `EMERGENCY:` commands bypass a stuck radio callback; safety clearance uses the P4 application ACK, never the radio callback | IMPLEMENTED — host tests passed (main) |
| Director refuses timeline ops while emergency-locked | `ShowduinoDirector8048S050.ino:934-952` indexed send aborts when `emergencyLocked`; `uploadShowTimelineToStage` / `requestShowRun` refuse while emergency-locked | IMPLEMENTED — host tests passed (main) |
| Wireless C3 node asserts global latch | `docs/emergency-node.md:14,26,65`: pressed → LOW → local latch + `ESTOP:ASSERT` **first**, then Pixel Emergency White; Comms forwards; P4 is global authority | IMPLEMENTED — host tests passed for the protocol path; **node hardware behaviour unbench-tested** (GPIO4 "physically unverified until bench commissioning", `emergency-node.md:67`) |
| Wireless nodes may assert, never clear | `docs/emergency-node.md:46,48`; Comms `ProtocolBridge.cpp:340-345` drops Emergency Node clear tokens except `EMERGENCY:CLEAR` / `SHOWDUINO_ESTOP_GLOBAL_OBSERVED` | IMPLEMENTED — host tests passed |

### 1.2 Latching (RAM latch on main; persistent latch on branch only)

| Aspect | Evidence | Status |
|---|---|---|
| RAM latch: press latches, release never clears | `EmergencyInput.h` header doc; `.ino:98` `emergencyLocked` RAM bool, set `:399`, cleared `:477` (main) | IMPLEMENTED — host tests passed (main) |
| Persistent latch across reboot / power cycle (F-02) | Session 2 commit `6714f86`: new `protocol/showduino_emergency_latch.h`, `src/EmergencyLatchStore.h/.cpp` (NVS `Preferences`, namespace `emergency`, keys `magic` `0x4553544F` + `latched`); restore in `setup()` before any show state is accepted; set on every `triggerEmergency()`; source id 6 `Restored`. Doc: `docs/emergency-latch-persistence.md` (branch version, adapted to momentary input). Host: latch suite 53 passed / 0 failed; production suite 536 PASS (Session 2, carried) | IMPLEMENTED — host tests passed (branch only; **not on main**; never compiled, never flashed, never bench-tested). On main: **UNRESOLVED — coding required** is the wrong label — the code exists on the branch; the correct statement is: main lacks it, branch implements it, bench item B-EMG-4 / B-EMG-LATCH-1/2 outstanding |
| Healthy input does NOT auto-clear a restored latch | Latch restore reads only the NVS record; loop health is never an input to `showduino_emergency_latch_init`; host test "healthy loop at boot does not clear a restored latch" (WS1 report) | IMPLEMENTED — host tests passed (branch only) |
| Corrupt / unreadable NVS record | `docs/emergency-latch-persistence.md`: corrupt record (bad magic / out-of-range) → **NOT latched**, store fault flagged (`ESTOP:LATCH:CLEAR(store-fault)` + console warning). Deliberate fail-open choice: "asserting emergency on every boot because NVS is unreadable would brick the rig". The physical button still asserts independently of the store | IMPLEMENTED — host tests passed (branch). **Safety limitation, record it:** a corrupted NVS record silently downgrades the persistence guarantee to RAM-only behaviour; the fault is *reported* (not hidden), but an operator who misses the console/STATUS flag will believe the latch persisted when it did not. Bench item B-EMG-STORE-1 (NVS health across assert/clear cycles) is the check. Recommend: surface `store-fault` on the Director UI, not only console/STATUS |

### 1.3 Authorised clearing

| Aspect | Evidence | Status |
|---|---|---|
| Two-stage Director clear (request → confirm, 12 s window) | `EmergencyInput.h`: `emergencyInputBeginDirectorClear` / `emergencyInputConfirmDirectorClear`, `emergencyInputPendingClearValid`, `emergencyInputCancelClear`, `emergencyInputTakeClearSuperseded`; `BoardConfig.h` 12 s timeout; `.ino:506-602` `clearEmergencyStop` / `applyEmergencyClear` | IMPLEMENTED — host tests passed (main + branch) |
| Clear refused while button still active | `.ino:508-511` USB/maintenance clear "still refuses a physically open loop"; WS1: loop-open blocks request and confirm (`BUTTON_ACTIVE` / `ERR:ESTOP_HELD` wire codes, parsed by Director) | IMPLEMENTED — host tests passed |
| New assertion cancels a pending clear | `emergencyInputTakeClearSuperseded`; `docs/emergency-latch-persistence.md` §4; physical-test-checklist Locate section (same rule) | IMPLEMENTED — host tests passed |
| Clear returns to safe IDLE, never to PAUSED | F-03 `onEmergencyCleared()` (`ShowRuntimeOwner.h`, branch): invalidated performance → `timeline.Stop()` + IDLE; production stays loaded so a new START can run it from the beginning. No-performance case keeps IDLE / SHOW_LOADED | IMPLEMENTED — host tests passed (branch only; main returns to PAUSED — see §1.5) |
| Director does not surface the new refusal reason | WS1 report follow-up #3: P4 refuses RESUME with `REJECTED:SHOW:EMERGENCY_INVALIDATED`, but the Director has no handler showing that reason (same pre-existing gap for `REJECTED:SHOW:ESTOP_INTERRUPTED_PAUSE`). Operator sees a refused RESUME with no "start a new show" guidance | UNRESOLVED — coding required (Director UI; small, safety-relevant UX gap) |
| Comms traffic suppression while emergency active | **Not verified from code.** IMPLEMENTATION report §1.1: "whether Comms suppresses non-emergency traffic while `sEmergencyActive` (no suppression found in the lines read; needs a targeted read of `ProtocolBridge.cpp` send paths)". This audit re-read `ProtocolBridge.cpp:320-453`: `fanoutEmergency()` fans out on change; `onDirectorCommand()` forwards Director commands to the P4 UART unconditionally (no `sEmergencyActive` check in the lines read). **No suppression found — treat as absent until a targeted read proves otherwise.** Non-emergency Director commands can still reach the P4 during an emergency; the P4 refuses show ops, but the path is not gated at Comms | UNRESOLVED — coding required (or verify-and-close with a cited targeted read) |

### 1.4 Prevention of automatic show restart

| Aspect | Evidence | Status |
|---|---|---|
| RESUME refused after any emergency; new START required (F-03, Round 3 rule) | Session 2 commit `1d07a86`: `ShowRuntimeOwner.h:81-82` `emergencyInvalidatedPerformance` + accessor; set in `onEmergencyStop()` (`:661`) when timeline was Running or Paused; `handleResume()` (`:683`) refuses `REJECTED:SHOW:EMERGENCY_INVALIDATED`; cleared only by deliberate fresh `SHOW:START` (`:469`), scene start (`:521`), or normal `SHOW:STOP` (`:602`, only when not abort-from-estop). `rt.aborted = 1` so it shows on `SHOW:RUNTIME`. Supersedes the Round 2 "clear-then-resume" rule | IMPLEMENTED — host tests passed (branch only). **On main: the old rule still applies** — `handleResume()` allows resume from `SHOW_STATE_EMERGENCY_STOP` and `onEmergencyCleared()` returns a paused timeline to PAUSED. Main is therefore non-compliant with the Round 3 decision |
| START / LOAD / PAUSE / RESUME rejected while emergency active | `ShowRuntimeOwner.h:211-212` (LOAD), `:332-333` (START), `:422-423` (RESUME, legacy path), `.ino:999-1000,1041,1053,1075,1084,1099`; STOP always works during emergency (`ShowRuntimeOwner.h:447-475` `handleStop`) | IMPLEMENTED — host tests passed (main + branch) |
| `handleRun()` resume-from-PAUSED path does not consult the invalidation flag | `ShowRuntimeOwner.h` `handleRun()`: `const bool resume = rt.state == SHOW_STATE_PAUSED; … if (resume) timeline.Resume();` — no `emergencyInvalidatedPerformance` check on that path (refresh report §4 also flagged this). It relies on `onEmergencyCleared()` having forced IDLE, so PAUSED + invalidated should not coexist on the tested path. **Residual defence-in-depth gap, not a demonstrated live hole.** Recommend a host test pinning `SHOW:START` while PAUSED + invalidated → refused / fresh start, when suites re-run | PARTIALLY IMPLEMENTED (branch) — one path unguarded; add the explicit check or a pinning test |
| `handleStartScene()` clears the invalidation flag | `ShowRuntimeOwner.h:521`: scene start is treated as a deliberate fresh start, like `SHOW:START`. Intended per WS1 (fixed a real bug found in testing). Acceptable, but note: a scene start after an emergency is a *fresh start*, not a resume — the operator must understand it re-runs from that scene, it does not continue the interrupted performance | IMPLEMENTED — host tests passed (branch; intended behaviour, record the operator meaning) |
| STOP during emergency keeps the flag until clear lands | `handleStop()`: `if (!abortFromEstop) emergencyInvalidatedPerformance = false;` — a STOP taken *during* the emergency keeps the invalidation so the clear still lands in safe IDLE | IMPLEMENTED — host tests passed (branch) |
| "Auto Resume Last Show" | No such setting exists in Studio or the Director (`docs/studio/production-format.md` §3: `autoResume = false`, `productionCannotDisable = true`). The only place it appears is the obsolete `Showduino_Manual.docx` (§3, D-10) | SUPERSEDED (as a product behaviour); the doc is the defect, not the code |

### 1.5 Broken-wire detection — state plainly what exists and what does NOT exist

**What does NOT exist: any fail-safe broken-wire detection on the P4 GPIO25 input.**

- Installed wiring is momentary NO to GND with `INPUT_PULLUP`. Released = HIGH = healthy.
  A cut/disconnected wire floats to the pull-up = **HIGH = healthy**. The P4 cannot distinguish
  "button released" from "wire cut". **A severed emergency wire is a silent failure.**
- A short to GND is the opposite direction and *does* fail safe on this wiring (pulled LOW =
  emergency asserted). The unsafe direction is specifically the open circuit.
- The WS1 NC-loop design *would* have failed safe on a cut wire (open = HIGH = emergency) —
  that is precisely why WS1 chose it — but it was correctly rejected because Toby confirmed
  the installed wiring is momentary NO, and NC firmware + NO button = permanent emergency.
- **No continuity check exists in software.** `EmergencyInput` debounces and reads the pin;
  nothing measures loop continuity, impedance, or end-of-line resistance. A bench continuity
  check (multimeter / commissioning inspection) is a *commissioning* control, not a runtime
  safety function, and it goes stale the moment the rig is moved or a connector works loose.
- Consequences for the bench checklist:
  - **B-EMG-6 ("Cut the C3 emergency button wire. Cut wire treated as asserted (fail-safe)")**
    **cannot pass as written** on the confirmed wiring. It must be reworded into a
    continuity/commissioning check (Toby decision D-8, refresh §8). Do **not** downgrade or
    rewrite the safety acceptance criterion to make a test pass — rewording B-EMG-6 is
    legitimate only because the *criterion itself* (fail-safe on cut wire) is false for the
    installed wiring; the rewording must say so explicitly and record the residual risk,
    not pretend the check now proves fail-safety.
  - **B-EMG-NC-2 is answered** (momentary confirmed 2026-12-07 23:47; no rewire needed) — but
    the handover bench checklist still prints the old NC wording (§3). Fix the checklist.
  - The WS1 bench items B-EMG-NC-1/NC-2/NC-3 (open at connector, cut mid-run, disconnected
    wire all assert) are **NC-loop tests and do not apply** to the installed wiring. Do not
    run them expecting a pass; replace with a momentary-button commissioning check (press →
    assert; release → stays latched; measure GPIO25 ≈ 3.3 V released / ≈ 0 V pressed).
- **Corrective measures recommended (for Toby / coordinator decision, not implemented here):**
  1. Short term (Feb 2027): documented commissioning continuity check before every run
     (press-test the button + visual/connector inspection), recorded in the bench log;
     add a pre-show self-test prompt on the Director ("press E-stop, confirm latch, clear").
  2. Medium term: rewire GPIO25 as a genuine NC loop (or dual-channel) with WS1 firmware,
     which *does* fail safe on a cut wire — at the cost of replacing the button and re-running
     B-EMG-NC-1/2/3. This is the only route to a fail-safe open-circuit behaviour on this pin.
  3. Do **not** attempt a software "fix" (e.g. periodic pull-down pulsing) without a hardware
     design review: the P4 pin has no end-of-line resistor in the recorded wiring, and any
     such scheme changes the input circuit, not just the code.
  4. A short to GND in an NC loop reads healthy — that residual applies to the NC option,
     not to the installed NO wiring. Record whichever residual applies to the wiring actually
     fitted; do not copy residuals between wiring models (the README already makes this
     mistake — §3).

### 1.6 Remote emergency node communication loss

| Aspect | Evidence | Status |
|---|---|---|
| C3 node local latch + re-assert on reconnect | `docs/emergency-node.md:76`: button still PRESSED → station remains latched and re-asserts; pixels remain Emergency White. `docs/emergency-node-reconnect.md` (firmware 0.3.2): discovery/heartbeat + assert frames to broadcast while Comms link stale; fresh Comms replies restore unicast; channel-follow scan stays active during link loss; **no reboot, latch clear, or automatic rearm is added**; OLED says SEARCHING / LINK LOST; `STATUS radio=0` reflects a stale link | IMPLEMENTED — host tests passed for transport/diagnostics; **hardware reconnection NOT verified** (doc: "Hardware reconnection remains to be verified: interrupt Comms, observe SEARCHING / LINK LOST, restore Comms, and check LINK OK plus P4/Director online state. Repeat with a latched node; reconnection must preserve the latch and must never clear P4 emergency") |
| Comms fan-out on emergency change | `ProtocolBridge.cpp:363-374` `fanoutEmergency()`: on change only, forwards `EMERGENCY:STOP`/`EMERGENCY:CLEAR` to Audio, Lamp, all Pixel, all MOSFET nodes; sends `SHOWDUINO_ESTOP_ACK_LATCHED` / `SHOWDUINO_ESTOP_GLOBAL_OBSERVED` to Emergency Nodes, plus `EMERGENCY:CLEAR` to them when clearing. `sEmergencyActive` tracked at `:18,402-433,624` | IMPLEMENTED — host tests passed (main) |
| Comms reboot window | `docs/comms-ota.md`: during Comms reboot, wireless nodes temporarily lose the transport bridge (expected); P4 remains running; hardwired GPIO25 remains functional; Director should show COMMS RESTARTING / RECONNECTING from last-known state | IMPLEMENTED — host tests passed (documented behaviour; bench item outstanding) |
| Node-loss escalation to ESTOP (P4) | Branch `ShowRuntimeOwner.h:63-68,223-238`: `nodeLossAbortCount`, `kNodeLossEstopAfterAborts = 3` — repeated node-loss aborts escalate to ESTOP via `nodeLossEstopFn`. **Threshold 3 is a judgement call for Toby** (Session 2 / IMPLEMENTATION report). Host-tested only | IMPLEMENTED — host tests passed (branch only; threshold unvalidated on hardware) |
| Node reconnect state snapshot / resync (M08) | Spec only on the branch (`docs/node-reconciliation-protocol.md`, commit `f15414f`); code blocked on Round 2 rebase (missing `showduino_cue_dedup.h`, `showduino_cue_policy.h`; `showduino_show_runtime.h` **is** present — refresh §4 correction). On reconnect today the P4 re-grants ownership and requests inventory page 0 only; cues fired during the outage are gone; a still-LOOPING track is flagged by the 2 s STATUS poll but not corrected (SHDO_AUDIT §3.3 M08; AUDIT_TRACKER M08) | PARTIALLY IMPLEMENTED (spec + P4 stale-playback flag; node-side replies uncompiled, handshake unbuilt). Bench B-M08-1 / B-REP-4 outstanding |
| Emergency Node pixel line on comms loss | Emergency White overrides all FX/TEST/Locate on the node (`docs/emergency-node.md:91`); node holds its local latch while disconnected | IMPLEMENTED — host tests passed (code); bench outstanding |

### 1.7 Safe output states (per node, on emergency)

| Node / output | Safe state on emergency | Evidence |
|---|---|---|
| MOSFET OUT1–4 | All OFF immediately; no restore without a fresh command; reboot starts OFF | `MosfetOutputEngine.cpp:120,125` `AllOff("CONTROL_LOST")` / `AllOff("FRESH_GRANT")`; `MosfetNodeState.cpp:61` `AllOff("EMERGENCY")`. AUD-C02 FIXED—AWAITING HARDWARE VERIFICATION (tracker). Bench B-EMG-1/2/9 outstanding; B-EMG-9 (safety cue fails → fail safe immediately, no retry, no 3-count wait) is in tension with the node-loss 3-abort escalation — record: B-EMG-9 is about a *safety cue failing*, the 3-abort rule is about *repeated node-loss aborts*; they are different triggers and must be bench-tested separately |
| Audio Node | Show playback stops (`stageAudioStopShow()`); `EMERGENCY_STOP` has retrigger protection (repeats while already EMERGENCY must not restart the emergency asset); missing file is explicit (`FILE_NOT_FOUND`, `AudioCommand.cpp:175,210,266`) | IMPLEMENTED — host tests passed (main). Emergency audio itself is best-effort: missing `emergency.wav` / no SD only logs a warning; latch stays active |
| P4 onboard ambience | Stopped on emergency (`stageAmbienceOnEmergency(true)`) | IMPLEMENTED — host tests passed (main) |
| P4 show pixels GPIO23 | All white, ignoring saved brightness; effect commands rejected `PIXEL:REJECTED:EMERGENCY_ACTIVE` while active; line OFF until P4 resync after clear | Code-verified (B-EMG-10; **no host test covers this — bench-only**) |
| P4 signage GPIO24 | All white (RMT, `EmergencyPixels.cpp` / `emergencyPixelsSetWhite()`); signage returns to locator green on clear | IMPLEMENTED — host tests passed for the call path; white rendering itself is hardware-only (bench B-EMG-LIGHT-1) |
| Lamp | Defined emergency state via `lampNodeLinkOnEmergency(true)`; flame phase continuity is WS2 (H24) territory, engine layer only | PARTIALLY IMPLEMENTED (fan-out exists; H24 node wiring blocked on Round 2 rebase) |
| Pixel nodes (C3) | Entire configured line bright white; emergency overrides FX/TEST/Locate | IMPLEMENTED — host tests passed (code); bench B-EMG-10 outstanding |
| Emergency Node pixels GPIO2 | Emergency White first after assert | IMPLEMENTED — host tests passed (code); bench outstanding |
| Director | Emergency-locked: timeline upload + show run refused; clear is two-stage with P4 application ACK | IMPLEMENTED — host tests passed (main) |
| Comms OTA | Aborts on emergency (see §1.8) | IMPLEMENTED — host tests passed for the entry gate (branch/main — see §1.8) |

**Emergency lighting independence — verified in code, not on hardware:** `triggerEmergency()`
calls `emergencyPixelsSetWhite()` (GPIO24) and `showPixelsOnEmergency(true)` (GPIO23)
unconditionally, before any audio attempt; no `.shdo` file, loaded production, or audio asset
is read on this path (WS1 report §(a); `docs/emergency-latch-persistence.md` §5). Bench
item B-EMG-7 (delete/corrupt `emergency.wav`, assert emergency → still signalled by
light/state) and B-EMG-LIGHT-1 are outstanding. **Emergency signage is never decorative:**
cue-policy rule (WS4, unfinished) — emergency-signage-never-decorative is a *carried-class*
rule in the WS4 firmware mirror (`protocol/showduino_cue_policy.h` in the ws-policy tree),
but the end-to-end carried-class path (ShdoCue → compiler stamp → Director `CLS:` emit/refuse
→ P4 `handleTlCue` strip + `effectiveClass` dispatch) is **untraced** and WS4 was cancelled
incomplete. Do not claim the rule is enforced end-to-end.

### 1.8 OTA interaction with emergency (correction to the Session 1 record)

- The Session 1 blanket claim "OTA never checks show/emergency state" is **wrong for the
  Comms apply path as it stands on this branch** (refresh §4): `CommsOta.cpp`
  `commsOtaRequestApply()` calls `showduino_comms_ota_reject_reason()` with
  `protocolBridgeShowRunning()`, `protocolBridgeEmergencyActive()`, maintenance-observed
  and P4-alive, and refuses before any download; the download loop also aborts mid-stream
  on emergency. Bench item B-OTA-1 **can now run** against the entry gate.
- What remains genuinely open: the shared stub `showduino_update_apply_allowed()`
  (`protocol/showduino_update_manager.h:304-308`) still ignores both args, returns 0, and
  has **no firmware caller**; **TLS is unverified** (`client.setInsecure()`,
  `CommsOta.cpp:345`); **no manifest authentication**; **no signed manifest**.
  **OTA remains unsafe on untrusted networks; do not present the entry gate as a full fix.**
  The handover bench checklist's B-OTA-1 row still says "no in-code block exists today
  (`CommsOta.cpp:369` goes straight to `Update.begin`)" — **stale, correct the checklist**
  (§3). Note `docs/comms-ota.md` *preconditions* section already lists "show not running /
  no global emergency / maintenance observed" — that doc section is consistent with the
  entry gate; its GPIO25 line is the false part.

### 1.9 Emergency-related test inventory (what the host suites do and do not cover)

- Covered (host, Session 2): latch suite 53 checks (`tools/production-tests/test_emergency_latch.cpp`);
  `test_timeline_runtime.cpp` (running-show invalidation, clear → IDLE, fresh START from cue 0,
  interrupted-pause reply, safe-stop-during-emergency, no-performance case);
  `test_scene_recovery.cpp` (clear → IDLE; scene start clears the flag);
  `tools/emergency-button-tests/` ALL PASS; `tools/director-tests/test_emergency_clear_flow.cpp`.
- **Not covered by any host test:** B-EMG-10 pixel emergency-white path (bench-only, stated in
  the checklist); the white rendering itself (hardware-only); the `handleRun()` PAUSED-resume
  path vs the invalidation flag (§1.4); Comms non-emergency traffic suppression (§1.3);
  NVS store-fault surfacing on the Director (§1.2).
- **Not run at all:** no Arduino/ESP-IDF compile of any sketch; no CI run on either integration
  branch (branches are local-only, never pushed); host suites not re-run 9 Dec (carried).

---

## 2. Hardware verification register

**Method note:** a "record" here is a dated, written bench observation in the workspace
(`~/workspace/showduino-review/`, `~/workspace/showduino-dev/new_showduino/docs/`,
handover docs). Owner reports in chat, as relayed by those documents, are recorded as
owner-reported, not as signed passes. **A test with no log entry is not a pass**
(bench checklist §0). **No bench test has ever passed anywhere in this programme**
(HANDOVER §7; BENCH_CHECKLIST.md entirely unticked; AUDIT_REFRESH §5: "Hardware-verified:
NOTHING. 0 VERIFIED FIXED").

**Revision mapping rule applied throughout:** historical bench observations (Oct–Nov 2026)
were made on Toby's local flashed working copy. The documents **do not record** the git
commit, build stamp (`FW:` reply), or per-device firmware versions for any of them. They
therefore validate **neither** main (`c0c2ddff` / `3f17752`) **nor** the integration branches
(firmware `b846e95`, website `618971d`). The 2 Nov note explicitly warns: "Preserve the
working local folder and assets; don't overwrite it with older main or older PR #47–#50
sources" — i.e. the bench baseline was *ahead of / different from* GitHub main at the time.

### 2.1 Register of records that exist

| # | What was tested | When | On which firmware / revision | Result | Validates current branches? |
|---|---|---|---|---|---|
| R-01 | First combined audio/visual playback (first show combining audio + visual effects) | **29 Oct 2026** | Local flashed working copy; **no commit / build stamp recorded** | Achieved (owner-reported milestone). "Some teething issues remain." (FINISH_LINE_STATUS_2026-10-30:84; SHDO_AUDIT §9.1) | **No.** Milestone only. No cue-by-cue record, no revision, no repeat. "Do not describe the system as never having played a show" — equally, do not describe it as having passed a show |
| R-02 | Audio Node NeoPixels visible output; P4 NeoPixels visible output (individual checks) | **27 Oct 2026** | Local flashed copy; **no revisions, pixel counts, or cue sequence supplied** | Pass (owner confirmed in chat) — physical visual-output passes, not simulation (SHOWDUINO_BENCH_RESULT_RECORD.md) | **No.** Individual output checks only; explicitly "Do not infer … mark the combined normal/Emergency acceptance passes complete from these checks" |
| R-03 | Audible dinosaur playback with "Both outputs selected" | ~27 Oct 2026 (same record as R-02) | As R-02 | Heard, but **audio stuttering still an open issue**; MP3 hardware playback not yet passed (BENCH_RESULT_RECORD.md) | **No.** And it evidences an open audio defect, not a pass |
| R-04 | 22-second full-node production runs (all-nodes bench test: audio + pixels + lamp + MOSFET) | **2 Nov 2026** (owner report; "later owner report … supersedes the earlier failure as the latest observation, not as a signed pass") | Local flashed firmware; **exact flashed hashes not recorded**; "working local 22-second show" (physical-test-checklist.md header; USER_MANUAL:9) | Owner-reported running. **NOT signed:** no LOAD → START → COMPLETE log, no timing/node-output record, no repeat | **No.** Single owner-reported run on an unrecorded build |
| R-05 | Emergency clearance (after 31 Oct failure) | **2 Nov 2026** (owner report) | Local flashed copy; **no revision recorded** | Owner reports clearance **fixed in the local flashed copy**. "It does **not** independently establish repeated clear/no-resume safety acceptance, exact flashed hashes, or a signed full-scenario LOAD → START → COMPLETE record" (FINISH_LINE_STATUS_2026-10-30:24) | **No.** Supersedes the 31 Oct failure *as the latest observation*, not as acceptance |
| R-06 | Emergency clearance + Director responsiveness during show / Cue Library testing | **31 Oct 2026** | Local flashed builds; "Preserve exact flashed builds" — i.e. builds were **not** recorded in the report | **FAIL / BLOCKED (safety gate).** Owner-reported Emergency clearance failures and intermittent unresponsive Director. Instruction: do not mark Emergency/clear PASS, do not run with live hazardous loads, do not treat Director reset as an Emergency clear; test with isolated low-power outputs only after investigation (physical-test-checklist.md header) | **No** — and it is the only *signed-style* safety verdict in the record, and it is a fail. It remains in the record and must not be silently erased by the 2 Nov owner report |
| R-07 | Audio Node bench fixes (firmware 0.4.4): Director layout/theme, SD inventory (nested WAVs incl. `show_machine`, 63-char paths), GPIO5 status vs GPIO22 strip, emergency white on both outputs | Undated in doc; firmware **0.4.4** named (`docs/audio-node-bench-fixes.md`) | Audio Node **0.4.4** + "updated P4, and updated Director" (versions not stated) | Doc is a **bench acceptance list, not a result**: "Bench acceptance after upload" steps 1–5 are instructions (upload, check boot reports, SELECT ASSET paging, GPIO5 test, emergency white + clear + reboot count preservation). **No ticked results in the doc.** "Compilation and software checks do not replace physical verification" | **No.** Acceptance criteria exist; no evidence they were run/passed |
| R-08 | `test.wav` measured 4.000 s (stereo, 44,100 Hz, 16-bit); `bench_sync.wav` measured 4.000 s (mono, 16,000 Hz, 16-bit) | **4 Dec 2026** (Round 3 audio inventory) | Repo copies (`test_assets/test.wav`, `examples/productions/assets/bench_sync.wav`); measured with Python `wave` + `ffprobe` | Measured, not bench playback. First-audio-test window corrected 22,000 → 4,000 ms on this evidence | **Partially reusable:** file lengths are facts about the repo files; they do **not** prove the files are on the Audio Node SD (presence there is unconfirmed — §2.2) |
| R-09 | Physical acceptance 1.0.0-rc.1 | **11 Sep 2026** (`docs/release/physical-acceptance-1.0.0-rc.1-2026-09-11.md`) | Validation host | Found **no attached Showduino hardware** on the validation host. Every physical item BLOCKED / NOT RUN | **No.** A null result, recorded honestly |

### 2.2 Records that are missing (gaps — each is a bench item, not a code item)

| Missing record | Why it matters | Bench item |
|---|---|---|
| Any signed LOAD → START → COMPLETE run of any production, with P4 `FW:` stamp + git commit per device | Repeatability is unproven; R-01/R-04 are single owner-reported runs | B-0-3, B-REP-1/2/3/7 |
| Any repeated performance (same show twice back-to-back, 3× with interruptions) | Stale LOOP audio / held pixels / latched MOSFET state across runs is unproven (M09, H05/H07) | B-REP-1, B-REP-7 |
| Audio/visual synchronisation measurement (cue timing vs audio, Emergency line 200 ms after Audio line) | SUS-01-adjacent timing; the 200 ms stagger is asserted in `audio-dual-pixel-bench.txt`, never measured | B-CUE-5, B-AUD-3, B-REP-5 |
| Mid-show emergency assert → safe outputs → physical release → authorised clear → no-auto-resume, logged | The core safety acceptance; R-06 failed it, R-05 claims a fix with no log | B-EMG-3/4/8, B-EMG-LATCH-1–6 |
| Emergency latch surviving P4 reboot / power cycle (F-02) | The headline Round 3 safety feature; host-tested only | B-EMG-4, B-EMG-LATCH-1/2/3 |
| Cut-wire / continuity behaviour on the installed momentary wiring | The fail-safe gap (§1.5); needs the reworded commissioning check, not B-EMG-6 as written | Reworded B-EMG-6 (D-8), B-EMG-NC-2 (answered) |
| Node commissioning records (Pixel Node ID/name/count, MOSFET GPIO verification, Lamp, Emergency Node GPIO4) | Pixel checklist all unticked; MOSFET pin map is "SOFTWARE DEFINED / HARDWARE UNVERIFIED", `SHOWDUINO_MOSFET_GPIO_VERIFIED` must stay 0; identifier NeoPixels (GPIO25 on the MOSFET node — a *different* GPIO25 from the P4's, see §3) unverified | Physical-test-checklist Pixel/MOSFET sections; B-LGT-8 (M29) |
| Audio Node SD-card contents: `test.wav`, `system-test.wav`, `bench_sync.wav` presence on the node SD | Repo presence ≠ SD presence (audio-inventory: test.wav/bench_sync.wav "not confirmed on the Audio Node SD"; system-test.wav missing from the repo entirely) | B-AUD-1, B-REP-5 |
| 11 Time Machine Audio Node files + `machine.wav` / `whales.wav` (P4 ambience) | **M21 BLOCKED** — none in the repo; durations unverified; blocks B-REP-5/6 and any Time Machine verification | B-REP-5/6, M21 |
| MP3 loop-gap listen; WAV loop-restart gap listen | SUS-03 confirmed real (MP3 decoder restart, no gap silence queued); SUS-08 WAV gap unverified; WAV-only authoring stands until MP3 is physically verified | B-AUD-3/5/8 |
| Corrupt/truncated WAV behaviour on the Audio Node | No corrupt-file guard found in the code lines read; behaviour unrecorded | B-AUD-4 |
| STOMP V0.1.0 bench record (date, revision, log) | See §2.7 — no record found; the claim rests on a single parenthetical | B-STOMP-1 |
| S3 Studio reflash confirmation (`GET /api/comms` `webuiBuild`) | Device still runs an old bundle; current bundle is `2b4c04cc9e3c` (44 assets, from website `618971d`); main's bundle is `1f712faafdda` (47 assets) | B-S3-1/2/3 |
| Comms OTA refusal during show/emergency (entry gate) | Now testable (refresh §4 correction); never bench-run | B-OTA-1 |
| Director 10× boot, Audio Node power-cycle 10×, Lamp join stability, Comms STA/channel behaviour | Radio/power-cycle blockers in the physical-test-checklist; all unticked; "Audio power-on vs Director remains a BLOCKER for tagging 1.0.0 until the 10× test passes" | Physical-test-checklist radio section |
| MOSFET output drop during Director-only reconnect (reported 2 Nov) | Needs targeted retest, incl. PR #58 paired P4/MOSFET fix for held outputs | Physical-test-checklist header; B-REP-4 / B-M08-1 |

### 2.3 Audio and visual synchronisation — what is known

- **First playback 29 Oct 2026 (R-01)** is the only combined audio/visual record, and it is a
  milestone ("played its first show combining audio and visual effects"), not a synchronisation
  measurement. No timing log, no per-cue record.
- The 22-second production (R-04) has an expected cue-time table
  (`examples/productions/ALL_NODES_BENCH_TEST.md`) but no observed-vs-expected timing record.
- Known timing hazards, all unmeasured: SUS-01 (336-vs-346 — most likely counting different
  artifacts; needs bench log B-CUE-1, not more code reading); the 200 ms Emergency-line stagger
  (B-CUE-5); WAV loop restart every 4 s in a 54 s loop (SUS-08, ~13 restarts, audible stutter
  if the gap is real); MP3 loop gap (SUS-03, confirmed mechanism); H16 lamp mistiming
  (UNSTABLE @16000 lost — flame needs ~16820 ms); pixel Fire frame cost at 512 px (SUS-12).
- **Do not claim synchronisation is verified.** It is not.

### 2.4 Repeated performances — what is known

- Nothing. No production has a logged second run. B-REP-1/2/3/7 are all NOT YET RUN.
  The code hazards are known (stale/duplicate cues M09 — load-failure recording only, dedup
  still Round 2; no output reset on LOAD in the stale clone, partial `resetOutputs` progress
  on main/branch per H05; global brightness persistence M33), but whether they bite on
  hardware is unobserved.

### 2.5 Emergency line corrections — what is known

- R-06 (31 Oct 2026) FAIL/BLOCKED → R-05 (2 Nov 2026) owner-reported fixed in local copy.
  That is the entire correction history, and it has no revision, no log, and no signed re-test.
  The F-02/F-03 code that now addresses the underlying rules (persistent latch, RESUME refused)
  was written 7–8 Dec 2026 on a branch that has never been flashed. **The 2 Nov "fix" and the
  Dec F-02/F-03 code are different things; do not merge them in the record.** The 2 Nov fix was
  to an unknown local build; F-02/F-03 are unflashed.

### 2.6 Node commissioning — what is known

- Pixel Node: commissioning checklist (flash identical C3 firmware, boot dark / NOT INITIALISED,
  commission ID + name, segments persist across reboot, two-node independence, 10× power-cycle
  join stability) — **all unticked, NEEDS HARDWARE TEST**.
- MOSFET Node: software pin map defined (OUT1–4 = GPIO 16/17/26/27; LED GPIO23); physical
  validation required before production use; outputs OFF at idle, glitch measurement, 25/50/75/100%
  + pulse/fade, active + reset → OFF, active + authority loss → OFF, emergency → OFF, clear →
  remains OFF — **all unticked**. Identifier NeoPixels on the MOSFET node's own GPIO25
  (four WS2812, violet chase → dim status) — **all 17 sub-checks unticked**.
- Lamp Node: C3 (7 × WS2812) and S3 variants exist in code; flame timing bench-check outstanding
  (SUS-12-adjacent); first-lamp-cue IGNITE (B-LGT-13) unrun.
- Emergency Node: firmware 0.3.2 (reconnect behaviour, §1.6); GPIO4 physical verification pending;
  OLED/SEARCHING behaviour hardware-unverified.
- Audio Node: firmware 0.4.4 acceptance list exists (R-07) with no recorded results; SD inventory
  behaviour (nested WAVs, 63-char paths) is a *fix description*, not a passed test.

### 2.7 STOMP V0.1.0 — provenance failure (correction to the brief)

- The brief states STOMP V0.1.0 "was bench-verified (boot, OLED, all 4 NeoPixels, status pixel,
  footswitches A/B/C, simultaneous switches, no repeat presses when held) — preserve".
- **Search result:** a repo-wide grep for `stomp` (case-insensitive) across
  `~/workspace/showduino-review/`, `~/workspace/showduino-dev/handover-docs/`, and
  `~/workspace/showduino-dev/new_showduino/docs/` finds **no dated bench record, no revision,
  no log, and no code** for any STOMP version. SHDO_AUDIT: "STOMP is absent everywhere — zero
  hits in Studio and zero hits in a repo-scoped firmware search." Main has zero `stomp` hits
  in firmware/protocol/docs/tools. PR #83 (`feature/performer-input-node`) is a stale isolated
  prototype (4 ahead / 101 behind main), README uses legacy NeoPixel, never inspected (git
  operation blocked).
- The **only** source for the V0.1.0 bench claim is the bench checklist's own B-STOMP-1 row:
  "(V0.1.0 was bench-confirmed before; re-verify on the integration candidate before relying
  on it.)" — a parenthetical with no date, operator, revision, or log. That is not evidence;
  it is an assertion inside the document that would rely on it.
- **Classification: V0.1.0 bench verification is UNVERIFIED (provenance missing).** B-STOMP-1
  must be treated as a first verification, not a re-verification, until a dated record is
  produced. V0.2.0 (Start/Next/Stop, acks, emergency lockout, replay protection, FastLED
  60/255, WebUI, OLED, persistent settings) has **no code in main** and no code written in
  Session 2 — **OPTIONAL — not required for initial release** (keep out of the release
  candidate until host-tested and bench-tested on its own; must not gate February readiness).

### 2.8 What the historical tests DO and DO NOT validate — summary

- They **do** establish: the system has played audio + visuals together on real hardware
  (29 Oct 2026); individual pixel lines light; a 22-second production ran once (owner-reported);
  an Emergency-clear failure existed and was owner-reported fixed in a local copy.
- They **do not** establish: that any current code (main `3f17752`, firmware branch `b846e95`,
  website branch `618971d`) works on hardware; that emergency clearing works repeatably; that
  any show repeats cleanly; that audio/visual timing is correct; that any node is commissioned;
  that STOMP V0.1.0 works; or that the system is safe for a live audience.
- **The correct sentence is:** "Showduino was hardware-tested in Oct–Nov 2026 on unrecorded
  local builds, with one safety-gate failure and owner-reported (unsigned) fixes; none of that
  evidence transfers to the current integration branches, which have never been compiled,
  flashed, or bench-tested."

---

## 3. Documentation consistency

### 3.1 Method

Docs audited against implementation at the **integration-branch state** (firmware `b846e95`,
website `618971d`) and main (`3f17752` / `06820c8`), using the Round 3 WS7 docs audit
(`round3/reports/docs-audit.md`, 16 findings D-01–D-17, base Round 2 `dd53caa`/`e132350`,
findings only, no repo docs edited) as baseline, re-checked where the 7–9 Dec work changed
the truth. Findings are ordered worst-first. "Live claim" = wording an operator would act
on today; dated historical records (e.g. `docs/documentation-review-2026-10-07.md`,
finish-line status snapshots) are flagged only where they state a live claim.

### 3.2 Inconsistency list

| # | Location | What it says (wrong / stale) | What the code / confirmed fact is | Severity | Fix |
|---|---|---|---|---|---|
| D-A | `new_showduino/docs/comms-ota.md:108` (main + branch) | "P4 GPIO25 hardwired NC remains independent of Comms." | Momentary NO push button, active-LOW. A cut wire floats HIGH = healthy — the exact opposite of NC fail-safe. | **HIGH — safety** | Reword to momentary NO; state the cut-wire behaviour explicitly. Check whether unmerged branch `docs/gpio25-wiring-2026-12-08` touches this file (not verified 9 Dec) |
| D-B | Website repo root `Showduino_Manual.docx` (v0.1, 2025-04-11) | Relay prop triggering, DMX add-on (512-ch universe), "Auto Resume Last Show" UI setting, GoreFX Terminal / Lantern Light Pulse / R3 Terminal | Compiler refuses relay/DMX/trigger outright (`showduino_shdo.h:1705-1709` `SHDO_UNSUPPORTED_ACTION`; Studio deploy refuses too); safety contract forbids auto-resume (`production-format.md` §3); no such setting exists | **HIGH — safety** | Remove from repo root or move to `archive/` labelled superseded 2025 FX-Controller concept. Must not be presented/linked as the manual (WS7 D-10) |
| D-C | `handover-docs/BENCH_TEST_CHECKLIST.md` §1 B-EMG-NC-2 | "Confirm the GPIO25 wiring is a normally-closed loop … Wiring is confirmed NC **before** any WS1 firmware is flashed. If it is a momentary NO button, replace it first" | Momentary NO confirmed by Toby 2026-12-07 23:47; WS1 NC firmware correctly **not** flashed; F-01 adapted to momentary. The gate as printed would demand replacing correct wiring | **HIGH — safety (checklist)** | Rewrite: confirm momentary NO (press → LOW/assert, release → HIGH/healthy, latch holds); record button type in parts register |
| D-D | `handover-docs/BENCH_TEST_CHECKLIST.md` §2.1 B-EMG-6 + §1 note | "Cut the C3 emergency button wire. Cut wire treated as asserted (fail-safe)" (also says "the wiring model is now the NC loop, not momentary active-LOW — confirm NC first") | Cut wire on momentary NO floats HIGH = healthy; cannot pass as written. (Note: "C3 emergency button wire" is itself ambiguous — the P4 GPIO25 wire and the C3 GPIO4 wire are different circuits with the same momentary-NO failure mode) | **HIGH — safety (checklist)** | Reword to a continuity/commissioning check with the residual risk stated (Toby D-8); do not present it as fail-safe proof |
| D-E | `handover-docs/BENCH_TEST_CHECKLIST.md` §1 B-OTA-1 | "no in-code block exists today (`CommsOta.cpp:369` goes straight to `Update.begin`). The update must be refused … until the fix lands, this test is expected to FAIL" | Comms apply path **does** gate (refresh §4, verified 9 Dec): `commsOtaRequestApply()` + `showduino_comms_ota_reject_reason()`; download aborts mid-stream on emergency. (Shared stub still uncalled; TLS/auth/signature still open — §1.8) | MEDIUM | Update to: test the entry gate; OTA still unsafe on untrusted networks |
| D-F | `handover-docs/BENCH_TEST_CHECKLIST.md` §0 + §2.6 B-S3-1 | S3 bundle `caf96e6b4016` (Round 2) / WS6 `7b7a9c1e5512` (52 assets); "54 assets (Round 2)" | Current regenerated bundle is `2b4c04cc9e3c`, **44 assets**, from website `618971d`; main's bundle is `1f712faafdda`, 47 assets. Device has none of them | MEDIUM | Update SHAs/asset counts; confirm via `GET /api/comms` against the bundle actually flashed |
| D-G | `new_showduino/README.md:120` | "Their documented NC input arrangement is **different from the P4's momentary button**" (of the wireless Emergency Nodes) | The C3 nodes are momentary NO (GPIO4, INPUT_PULLUP) — there is no NC arrangement on either side. The sentence misattributes NC to the wireless nodes (WS7 D-05/D-06 family) | MEDIUM | "Both are momentary NO; P4 GPIO25, C3 GPIO4; do not copy pin assumptions between them" |
| D-H | `new_showduino/docs/documentation-review-2026-10-07.md:28` | "Wireless station uses NC input \| GPIO4 momentary active-LOW pushbutton …" (self-contradictory row) | C3 GPIO4 momentary NO, INPUT_PULLUP | MEDIUM (dated review — live claim in a table) | Correct the row (WS7 D-05). Dated record: correct, don't delete the review |
| D-I | `new_showduino/docs/v1-feature-matrix.md:37` | "C3 NC input GPIO unconfirmed" | C3 GPIO4 momentary NO; what is unconfirmed is **physical bench verification** of that pin, not whether it is NC | MEDIUM | "C3 GPIO4 momentary NO input, physical verification pending" (WS7 D-06) |
| D-J | `new_showduino/docs/emergency-node.md:46` | "No Emergency Node packet, WebUI, button-release, **or reboot** may clear P4 emergency … or the global latch." | **False on main** (RAM latch; reboot with healthy loop clears it). **True on the integration branch** (F-02 NVS latch) — but the branch is unflashed/unmerged. The sentence is branch-dependent and currently false for what is actually flashed | MEDIUM | Branch-conditional wording until F-02 is merged + flashed + bench-passed; then the sentence becomes true (WS7 D-07) |
| D-K | `new_showduino/docs/manual/SHOWDUINO_USER_MANUAL.md:163,187` + `SHOWDUINO_QUICK_START.md:68-72` | "run/resume after review" / "a separate deliberate run/resume decision is required" after emergency | Round 3 rule: **RESUME refused after any emergency; new START required.** The manuals describe the pre-Round-3 position. True-ish on main (old rule), false on the branch (new rule) | MEDIUM | Change to "a new START (RESUME is refused after any emergency)" once F-03 lands (WS7 D-13); until then, mark as pending the F-03 merge |
| D-L | `new_showduino/docs/manual/SHOWDUINO_MANUAL_GAPS.md:29` (GAP-004) | "Emergency across power loss | **OPEN POLICY / SAFETY GAP** | Decide, implement and test … never claim persistence" | Policy **decided** Round 3 (latched across reboots/power cycles — WS1 implementing, F-02 on branch, unbench-tested). The "never claim persistence" caution must stay until bench proof, but the policy is no longer open | MEDIUM | Update to "DECIDED (Round 3) — implementation on branch, bench outstanding" (WS7 D-16) |
| D-M | `new_showduino/docs/pixel-default-policy.md:3` + `docs/manual/SHOWDUINO_USER_MANUAL.md:87` | "Explicit show-line requests below 10 are normalised to 10" / "defaults to **at least 10**" | M29 rule: 10 is the default for *missing/zero/invalid* stored counts only; an explicitly commissioned count of 1..maximum is honoured as-is (`protocol/showduino_pixel_defaults.h`; `AGENTS.md` in the firmware repo states the rule correctly) | MEDIUM | Replace with the M29 rule (WS7 D-01, D-12). The repo `AGENTS.md` is already correct — use it as the wording source |
| D-N | `new_showduino/docs/audio-node.md:143,267,310` | "MP3 / Ogg / FLAC are PLANNED" / "No MP3 framework" / MP3 decode out-of-scope | Audio Node decodes MP3 today (`AudioMp3Playback.cpp`, `AudioGeneratorMP3`); advertises `AUDIO:CAPS:WAV,MP3,…`. MP3 is **experimental, not bench-verified**, with a known loop gap (SUS-03). Ogg/FLAC remain unimplemented | MEDIUM | Rewrite to the DOC-01 position: firmware accepts MP3; experimental; WAV-only authoring until physically verified (WS7 D-02) |
| D-O | `new_showduino/docs/command-protocol.md:213` | Production PIXEL cues "remain future integration work" | Compiler accepts `pixel` clips (`shdoCompilePixel`); Studio compiles/deploys them; all four supplied productions RAM-deployable (3-of-4 on the branch; Time Machine blocked only on ambience) | MEDIUM | Delete/rewrite (WS7 D-03) |
| D-P | `new_showduino/docs/studio/cue-system.md:61,64,119` | `relay` and `dmx` listed as the "v1 authoring set" | All three implementations refuse them outright (firmware, Studio, validator V06). No DMX capability exists to declare; Relay Node is retired | MEDIUM | Move to "refused / legacy import only" (WS7 D-04) |
| D-Q | Website `docs/STUDIO_CREATOR_DEPLOYMENT.md:71-75` | Ambience RAM deploy "does not yet" work; "Use Persist to SD … until the RAM-deploy gap is closed" | Round 2 fixed this: `compileAmbience()` exists; both envelopes admit `AMBIENCE:`; all four productions RAM-deployable via Studio (on the integration branch; Time Machine still needs `compileAmbience` on the firmware side — H21 partial) | MEDIUM | Replace with current state; note the Time Machine persist size (55,816 B canonical vs 49,152 B limit; plain-compact 45,920 B fits) (WS7 D-08) |
| D-R | `new_showduino/docs/studio/production-format.md` §3/§7 + website `docs/STUDIO_V4_FEATURES.md` | No mention of `cueClass`; no mention of 48 KiB / 512-cue / 63-char limits | Round 2 added `cueClass` (compiler validates it; safety downgrade → `SHDO_SAFETY_WEAKENED`); limits are firmware-checked (`SHOWDUINO_SHDO_MAX_BYTES` 48 KiB, `SHOWDUINO_SHDO_MAX_CUES` 512, 63-char commands) | MEDIUM | Add `cueClass` subsection + limits to §7 (WS7 D-15). **Also note the 512-vs-2048 cue-cap conflict (C-1):** `showduino_shdo.h:33` says 512, `showduino_timeline_transfer.h:12` / Director says 2048 — the docs must not state one cap as settled until Toby decides (D-1) |
| D-S | `new_showduino/docs/studio/deployment.md` §2–8 | `DeploymentPackage` with `manifest.sha256`, `validation-report.json`, `deploy.json`, rollback/status model, presented as the deployment specification | None of `deploy.json`, `manifest.sha256`, or the rollback/status model exists in either repo (zero hits). Implemented paths are SHDO v2 persist (`/api/productions/deploy/*`) and RAM timeline (`/api/studio-timeline`) | LOW–MEDIUM | Label §2–8 explicitly as target design, not current behaviour (WS7 D-14) |
| D-T | `new_showduino/docs/studio/production-format.md:214` | "`show.json` / `timeline.json` remain transitional bridges until the P4 owns persistent production storage directly" | P4 already owns persistent production storage (SHDO v2 persist → SD `manifest.json` + `timeline.json`) | LOW | Rewrite §6 (WS7 D-09) |
| D-U | Website `docs/STUDIO_AUDIO_INTEGRATION.md` §3 A1 | "`GET /api/system` … carries `audioNode.inventory`" | P4 `/api/system` carries inventory **metadata only** (revision/pageSize/total/page/scanComplete/knownCount); file names only via `AUDIO:NODE:INVENTORY:<page>` | LOW | Correct (WS7 D-11) |
| D-V | Imported Personal Memory Profile `~/workspace/user/files/Personal_Memory_Profile_2026-12-02_0_2l7b.md:37` | "GPIO25: normally-closed emergency input, pull-up, 30 ms debounce" | Momentary NO active-LOW. This line is the origin of SUS-06 | LOW (external source) | **Do NOT edit** (Toby's instruction, 2026-12-02). Fix is the bench continuity test + Toby deciding what to do with the profile line (WS7 D-17). Also note profile line 52 ("MOSFET: … GPIO25 NeoPixel ID line") is *not* a contradiction — that GPIO25 is on the MOSFET node board, a different GPIO25 |
| D-W | `docs/emergency-latch-persistence.md` (branch version) | Authoritative latch record, adapted to momentary input — **correct as the branch record**, but §3 retains the NC-loop passages as "reference only" / historical comparison tables | A reader skimming the NC tables can mistake them for the installed wiring. The header note (Toby confirmed momentary) is present but the NC material is extensive | LOW | Add a one-line banner at the top of §3: "NC passages below are the rejected WS1 design, retained for reference only — installed wiring is momentary NO" |
| D-X | Production files: Time Machine notes ("New timed-ambience firmware required"); all-nodes notes ("runtime format v1 does not accept ESTOP cue type"); audio-dual clip names ("Red/Green/Blue estop-pixels" with swapped colours) | Stale / wrong metadata in shipped example productions | Ambience branch exists; ESTOP route accepted; audit A6 records colour params Blue/Red/Green respectively (names wrong) | LOW | Correct the notes/names (AUD-L09, M19). Inert but misleading in files used for bench acceptance |

**Also checked and found current (no finding):** pixel line counts (`PIXEL_LINE_MAX` 1
everywhere; no doc still describes lines 1–32); GPIO24 signage (10-pixel fixed sign groups,
up to 100 px — distinct from programmable lines); upload envelope widened in code + header
(stale "PIXEL/AUDIO:NODE only" wording survives only in the dated review doc
`docs/documentation-review-2026-10-07.md:30`, a historical record); MP3 authoring position
in website docs (WAV-only, experimental firmware MP3 — DOC-01/03/07 verified in place);
`.shdo` clip types in `docs/STUDIO_V4_FEATURES.md` (relay/DMX refused; 48 KiB / 512 / 63 chars
listed); pause/resume spec `docs/pause-resume-protocol.md` matches the Round 2 show-clock
implementation; cue policy `docs/cue-failure-policy.md` matches code incl. "missing pixel
receipt never aborts" and the 3-abort rule; S3 overlay-differences doc current for its bundle;
production-storage cue inventory lists AMBIENCE/PIXEL/AUDIO/LAMP/MOSFET/ESTOP/TEST/LOG.
**Gap in coverage (not a finding): no troubleshooting guide exists in either repo.**

### 3.3 Legacy LED library references (FastLED mandatory — not in force)

Grep of the integration branch (`firmware/`, `protocol/`, `tools/`, excluding test stubs)
confirms the Session 1 inventory is still accurate in substance:

- `Adafruit_NeoPixel` referenced in **16 files** under `firmware/` + `protocol/` on the branch:
  C3 Lamp (`BoardConfig.h`, `LampEffects.{h,cpp}` — 26 hits in `LampEffects.cpp` alone,
  `LampEngine.{h,cpp}`), Audio Node (`AudioPixelEngine.cpp`, `AudioPixelFrame.h`,
  `AudioStatusPixel.cpp` — GPIO5 1-px status indicator), C3 Pixel Node (`BoardConfig.h`),
  Director ambient pixels (`DirectorAmbientPixels.cpp` — `using AmbientStrip = Adafruit_NeoPixel`),
  MOSFET identifier pixels (`MosfetIdentifierPixels.cpp`), S3 Lamp (`LampEngine.cpp`),
  shared-pixel shim (`ShowduinoLedStrip.h`, `ShowduinoPixelEngine.cpp`), legacy AVR Mega sketch
  (`showduino_mega_v1.ino`, 12 hits — out of scope for migration), plus README mentions
  (Audio Node README "plus **Adafruit NeoPixel**"; Director README; controller-cyd README;
  MOSFET README).
- `firmware/shared-pixel/ShowduinoLedStrip.h:9-11`: **"Legacy remains the default"**,
  `SHOWDUINO_LED_USE_FASTLED` defaults to **0**. Only two translation units opt in
  (`SHOWDUINO_LED_USE_FASTLED 1`): Director ambient pixels and the S3 Lamp engine.
  Only 5 files reference FastLED at all. **The "FastLED mandatory" decision is therefore NOT
  in force in main or on the integration branch.**
- **Do not bulk-migrate.** Staged plan per IMPLEMENTATION report §4: C3 Lamp first (biggest
  site; flame timing bench-check), then C3 Pixel + MOSFET identifiers, then Audio Node
  show/status pixels (keep GPIO5 working); **emergency pixels: do not touch**
  `EmergencyPixels.cpp` / `emergencyPixelsSetWhite()` without a dedicated validation pass
  (safety-critical, RMT-driven); Executor Mega stays on NeoPixel.
- STOMP #83 README also uses legacy NeoPixel (stale prototype — §2.7).
- Note on wording: "NeoPixel" as a *hardware* term (WS2812 / NeoPixel LEDs) in READMEs and
  pin tables is not a library violation; the finding is about the **Adafruit_NeoPixel library
  includes and types** in code, and the shim default. The two should not be conflated in a
  migration ticket.

### 3.4 Obsolete development plans / stale release instructions

- `docs/manual/SHOWDUINO_MANUAL_GAPS.md` GAP-004 (D-L above); `docs/manual/SHOWDUINO_FINISH_LINE_*.md`
  status snapshots (Oct–Nov 2026) are dated records — treat as history, not live claims; the
  30 Oct status correctly records the 29 Oct milestone and the unsigned 2 Nov reports.
- Release doc `docs/release/physical-acceptance-1.0.0-rc.1-2026-09-11.md` is a dated snapshot
  that explicitly says "Do not tag v1.0.0 from this record" — stale version numbers inside it
  are expected, not a live claim. **Do not tag v1.0.0 from it.**
- `docs/studio/deployment.md` (D-S) and `docs/manual/SHOWDUINO_MANUAL_GAPS.md` are the two
  live docs most likely to mislead an integrator about what exists.
- The bench checklist §0 still instructs benching "the integration candidate assembled per
  `INTEGRATION_REGISTER.md` §4 (HIGHs PRs merged → Round 2 rebased → Round 3 integrated)" —
  that candidate **does not exist yet** (Round 2 rebase not done). Bench on the current
  integration branches instead, and record exactly which branch/commit was flashed.

### 3.5 Authoritative source of truth per subsystem

(One source each. "Branch" = integration branch `muse/dev-integration-2026-12-07` @ `b846e95`
unless stated; where branch and main disagree, the branch is the truth for the *intended*
system and main is the truth for *what is actually flashed today* — say which you mean.)

| Subsystem | Authoritative source (file + location) | Note |
|---|---|---|
| P4 GPIO25 wiring + input behaviour | `firmware/stage-engine-p4/ShowduinoStageEngineP4/BoardConfig.h:142-165` (pinned comment, Toby 2026-12-07) | Overrides every doc, incl. `comms-ota.md:108` and the Personal Memory Profile |
| Emergency latch rules (persist / no auto-clear / two-stage clear / invalidation / RESUME refused) | `new_showduino/docs/emergency-latch-persistence.md` (branch version) + `protocol/showduino_emergency_latch.h` + `ShowRuntimeOwner.h:81-82,661,683` | Main implements the *old* rules; cite the branch doc only for the intended system |
| C3 Emergency Node input + behaviour | `new_showduino/docs/emergency-node.md` + `firmware/c3-emergency-node/ShowduinoC3EmergencyNode/BoardConfig.h` (GPIO4) | GPIO4 physical verification still pending |
| Emergency Node reconnect | `new_showduino/docs/emergency-node-reconnect.md` (firmware 0.3.2) | Hardware reconnection unverified |
| Show runtime state machine (START/PAUSE/RESUME/STOP, invalidation) | `firmware/stage-engine-p4/ShowduinoStageEngineP4/ShowRuntimeOwner.h` (branch) | Main's copy is the old state machine — do not cite main for the new rules |
| MOSFET fail-safe | `firmware/mosfet-node-esp32/ShowduinoMosfetNode/src/MosfetOutputEngine.cpp:120,125` + `MosfetNodeState.cpp:61` | Bench outstanding (B-EMG-1/2/9) |
| Pixel defaults / commissioned counts | `protocol/showduino_pixel_defaults.h` + firmware-repo `AGENTS.md` (M29 rule) | `docs/pixel-default-policy.md:3` is stale (D-M) |
| Pixel engine / emergency white | `firmware/shared-pixel/ShowduinoPixelEngine.cpp` (`pixelEngineEmergency()` — single definition on the branch; F-06 de-duplication) | B-EMG-10 bench-only, no host test |
| LED backend policy (FastLED vs NeoPixel) | `firmware/shared-pixel/ShowduinoLedStrip.h:9-11` (default = legacy NeoPixel — the *actual* policy today) | "FastLED mandatory" is a decision, not the implemented state |
| Audio routing (P4 ambience vs Audio Node SFX) | `round3/reports/audio-inventory.md` (2026-12-04) + `shdoCompileAudio` in `protocol/showduino_shdo.h:922-973` | Ambience = P4 onboard unless explicitly specified otherwise |
| Audio file inventory / durations | `round3/reports/audio-inventory.md` | Only `test.wav` / `bench_sync.wav` measured (4.000 s each); 16 files missing |
| Cue caps / deploy limits | `protocol/showduino_deploy.h:26` (48 KiB) + `protocol/showduino_shdo.h:33` (512) — **in conflict with** `protocol/showduino_timeline_transfer.h:12` (2048) | C-1 undecided; do not state one cap as settled |
| Cue policy / carried class / emergency-signage-never-decorative | `docs/cue-failure-policy.md` (both repos) for the *policy*; `protocol/showduino_cue_policy.h` (ws-policy tree only) for the *firmware mirror* | End-to-end enforcement untraced; WS4 cancelled incomplete |
| Node reconciliation (M08) | `new_showduino/docs/node-reconciliation-protocol.md` (spec only, branch) | Code blocked on Round 2 rebase |
| Comms OTA | `new_showduino/docs/comms-ota.md` **except** its GPIO25 line (D-A) + `firmware/s3-comms-controller/.../src/update/CommsOta.cpp` (entry gate) | Entry gate verified; TLS/auth/signature open |
| S3 Studio bundle identity | `tools/embed-webui/last-build.json` in the firmware clone (current: build `2b4c04cc9e3c`, 44 assets, from website `618971d`) | Device still runs an older bundle; confirm via `GET /api/comms` |
| Studio authoring / deploy / validator | Website branch `muse/dev-studio-integration-2026-12-07` @ `618971d` (`js/studio-deploy.js`, `js/studio-package.js`) | WS4/WS5 have no code on any integration branch |
| Bench acceptance (what must pass, in what order) | `handover-docs/BENCH_TEST_CHECKLIST.md` **as corrected by §3.2 D-C/D-D/D-E/D-F** + `~/workspace/showduino-review/BENCH_CHECKLIST.md` (Round 2 source; full wording governs where duplicated) | Nothing in either checklist has passed |
| Release readiness / integration sequence | `handover-docs/INTEGRATION_REGISTER.md` + `handover-docs/RELEASE_READINESS.md` | Round 2 rebase is the single biggest remaining step |
| Historical bench evidence | `new_showduino/docs/manual/SHOWDUINO_FINISH_LINE_STATUS_2026-10-30.md` + `docs/manual/SHOWDUINO_BENCH_RESULT_RECORD.md` + `docs/physical-test-checklist.md` (headers) | Owner-reported, unsigned, unrevisioned — see §2 |

---

## 4. Per-item reconciliations (emergency- and hardware-related)

Tracker labels in brackets are the AUDIT_TRACKER.md classifications as of the 9 Dec refresh
(0 VERIFIED FIXED / 8 FIXED—AWAITING / 6 PARTIALLY FIXED / 62 UNRESOLVED / 1 BLOCKED / 0 SUPERSEDED).

| Item | Subject | Classification (this audit) | Evidence |
|---|---|---|---|
| SUS-02 | Emergency behaviour largely unverified at audit; latched-across-reboot question | **IMPLEMENTED — host tests passed** (branch; code) / **VERIFIED FIXED: no** | WS1 latch (F-02) + invalidation (F-03) ported to branch (`6714f86`, `1d07a86`), latch suite 53/0, production 536 PASS (Session 2, carried). Bench B-EMG-1–4 / B-EMG-LATCH-1–6 still required. Round 2 "clear-then-resume" rule **SUPERSEDED** by the Round 3 RESUME-refused rule |
| SUS-06 | P4 GPIO25 NC vs momentary active-LOW | **SUPERSEDED as a question; RESOLVED as a fact** — installed wiring confirmed momentary NO (Toby 2026-12-07 23:47); WS1 NC-loop change **rejected, not applied** | `BoardConfig.h:149-155` pinning comment; F-01 commit `568d65f`. Residual: cut wire does NOT fail safe (§1.5); `docs/comms-ota.md:108` + profile line 37 still say NC (D-A, D-V) |
| SUS-01 | 336-vs-346 cue discrepancy | **UNRESOLVED — coding required: no; BLOCKED — external dependency: bench log** | Indexed transfer path in main makes in-flight duplication implausible; most likely counting different artifacts (pixel-clip expansion +10 fits arithmetically). No bench log exists. Settlement needs B-CUE-1 (Director `sent` + hashes, same artifacts) |
| SUS-03 | MP3 loop gap | **UNRESOLVED — coding required** (confirmed real, NOT FIXED) | MP3 decoder present (`AudioMp3Playback.cpp`); WAV-only authoring stands until MP3 physically verified. Bench B-AUD-3/5 |
| SUS-08 | WAV loop-restart gap (normal path) | **UNRESOLVED — coding required** (ruled out per Round 2 tracker; bench listen still required) | `bench_sync.wav` 4 s looped 54 s (~13 restarts). Bench B-AUD-3 |
| SUS-12 | C3 pixel frame cost at 512 px, Fire | **UNRESOLVED — coding required** (confirmed mechanism, NOT FIXED) | Needs bench timing, not assumption. Bench B-LGT-9 |
| AUD-C02 | MOSFET node fail-safe | **IMPLEMENTED — host tests passed** [tracker: FIXED—AWAITING HARDWARE VERIFICATION] | Fail-safe in main `c0c2ddff` (`MosfetOutputEngine.cpp:120,125`, `MosfetNodeState.cpp:61`); MOSFET host tests green (Session 2). Bench B-EMG-1/2/9 outstanding |
| AUD-C05 | `SHOW:START` node-presence gate (P4) | **IMPLEMENTED — host tests passed** (likely; provenance unconfirmed) [tracker: UNRESOLVED, flagged likely FIXED—AWAITING] | `preflight()` + `NODE_NOT_READY` found in working-tree `ShowRuntimeOwner.h:121+` (refresh §4; also visible in `handleRun()` in this audit's read). Provenance needs one `git diff` (blocked 9 Dec by execution-risk notice). **Do not reclassify to fixed until that diff runs and host tests re-run** |
| AUD-H04 | `SHOW:STOP` / completion stop remote nodes | **UNRESOLVED — coding required** [tracker: UNRESOLVED] | STOP is P4-local only in the checked clone; no `AUDIO:NODE:STOP` / `LAMP:NODE:EXTINGUISH` / remote pixel blackout on STOP (contrast STARTAT). H05 partial `resetOutputs` progress noted in refresh §4 (`handleTlEnd`, fresh START, normal STOP) does not close H04 |
| AUD-H05 | Output reset on START / LOAD | **PARTIALLY IMPLEMENTED** [tracker: UNRESOLVED] | `resetOutputs("TIMELINE_LOAD")` in `handleTlEnd()`, `resetOutputs("SHOW_START")` on fresh START, `resetOutputs("SHOW_STOP")` on normal STOP (refresh §4). LOAD-path coverage incomplete; item stays open |
| AUD-H24 | Pause does not pause effects; STARTAT never reconstructs state | **PARTIALLY IMPLEMENTED** [tracker: PARTIALLY FIXED] | WS2 engine layer ported (commit `b0e1ec8`): audio-node pixel freeze, lamp flame-phase continuity (C3+S3), MOSFET show-clock re-anchor; host evidence green (Session 2). **Node protocol wiring BLOCKED on Round 2 rebase** (no `showduino_show_clock.h`, no `SHOW:PAUSE` handling, no `PIXEL:SHOW` broadcasts). Bench B-AUD-2/8, B-LGT-1/12 outstanding |
| AUD-M08 | No state snapshot / resync on node reconnect | **PARTIALLY IMPLEMENTED** (spec + P4 stale-playback flag only) [tracker: UNRESOLVED] | Spec `docs/node-reconciliation-protocol.md` (commit `f15414f`); code blocked on Round 2 rebase (missing `showduino_cue_dedup.h`, `showduino_cue_policy.h`; `showduino_show_runtime.h` present — refresh correction). 167-check suite cannot compile on main; node-side replies uncompiled. Bench B-M08-1 / B-REP-4 outstanding. **Do not claim M08 fixed until node-side code compiles and a bench reconnect test passes** |
| AUD-M09 | Stale/duplicate cues contaminate later performances | **PARTIALLY IMPLEMENTED** [tracker: PARTIALLY FIXED] | F-03 load-failure recording (`tlLoadFailed` / `tlLoadFailReason` / `tlLoadCueRejected`, commit `1d07a86`); production suite 527 PASS incl. M09 path (Session 2). Duplicate-acceptance itself needs Round 2 dedup header (absent from main) |
| AUD-M24 | Studio e-stop test covers routing only | **UNRESOLVED — coding required** [tracker: UNRESOLVED] | `tests/studio-estop-node-pixels.test.cjs` covers routing only, not safety behaviour (test contents not re-read this pass — per tracker caveat) |
| AUD-M21 | Time Machine audio `durationMs` unverified vs real file lengths | **BLOCKED — external dependency (Toby: 11 real files)** [tracker: BLOCKED] | 11 Audio Node files + `machine.wav` / `whales.wav` missing from the repo; only `test.wav` / `bench_sync.wav` measured (4.000 s each). Nothing fabricated. Blocks B-REP-5/6 and any Time Machine verification |
| AUD-H02 | Deploy-time audio file validation | **UNRESOLVED — coding required** [tracker: UNRESOLVED] | `shdoCompileAudio` checks only non-empty / no `..`; no existence/extension/format/inventory check. Missing file discovered only at showtime (`AUDIO:FAILED:FILE_NOT_FOUND`). Bench B-AUD-4 |
| AUD-C07 / AUD-M17 | S3 Studio stale/diverged; S3 Studio lacks P4 limits + audio checks | **PARTIALLY IMPLEMENTED** [tracker: PARTIALLY FIXED both] | Bundle regenerated on branch: build `2b4c04cc9e3c` from website `618971d`, 44 assets, overlay converged to 1 file (`js/audio_browser.js`); `last-build.json` lists the limits/audio-check/pixel-constants files (refresh §4). **Device reflash outstanding (B-S3-1)** — the S3 runs an older bundle |
| AUD-M29 | `PIXEL:COUNT:1–9` silently becomes 10 | **IMPLEMENTED — host tests passed** [tracker: FIXED—AWAITING HARDWARE VERIFICATION] | Fix ported (commit `b846e95`, `showduino_pixel_boot_count` header + 8 host checks); production suite 536 PASS incl. boot-count checks. Bench B-LGT-8 outstanding. Docs still stale (D-M) |
| B-EMG-6 | Cut-wire test as written | **Test defect — SUPERSEDED as written** (not a code defect) | Cannot pass on momentary wiring (§1.5). Reword to continuity/commissioning check (Toby D-8), stating the residual risk |
| B-EMG-NC-2 | Confirm NC loop before any WS1 flash | **SUPERSEDED — answered** (momentary confirmed; no rewire) | Toby 2026-12-07 23:47. Checklist text still prints the NC instruction (D-C) |
| B-OTA-1 | OTA refused during show/emergency | **IMPLEMENTED — host tests passed** (entry gate only) / test now runnable | Comms apply-path gate verified 9 Dec (refresh §4). Full OTA safety still open (TLS/auth/signature). Checklist text stale (D-E) |
| STOMP V0.1.0 | Bench-verified node behaviour | **UNVERIFIED — provenance missing** (see §2.7) | No dated record found; only the checklist's own parenthetical. Re-verify via B-STOMP-1 as a first verification |
| STOMP V0.2.0 | Start/Next/Stop, acks, emergency lockout, replay protection, FastLED 60/255, WebUI, OLED | **OPTIONAL — not required for initial release** (no code anywhere) | Zero `stomp` hits in main; PR #83 stale prototype uninspected; no code written in Session 2. Keep out of the release candidate |
| WS4 cue policy (incl. emergency-signage-never-decorative, author upgrades preserved) | Cue policy consistency | **UNRESOLVED — coding required** (WS4 cancelled incomplete) | Firmware mirror exists in ws-policy tree (`protocol/showduino_cue_policy.h` with carried-class section); end-to-end path untraced; no JS test assertions; M30 / SUS-03 / SUS-12 / Round 2 regressions untouched. Test runs need extended approval for Round 3 trees (Toby D-4) |
| WS5 validator (incl. emergency-path validation) | Validator integrated into all six Studio paths | **UNRESOLVED — coding required** (WS5 cancelled incomplete) | Designed/written, never run as a set; S3 half not built (`.cjs` MIME missing in `embed_webui.py`); `last-build.json` on the branch has no validator files |
| FastLED migration | FastLED mandatory for addressable LEDs | **UNRESOLVED — coding required** (staged plan only) | Legacy NeoPixel default still in force (§3.3); 16 files reference `Adafruit_NeoPixel` on the branch. Do not bulk-migrate; do not touch emergency pixels without a dedicated validation pass |

---

## 5. Genuine safety limitations (consolidated — for the release gate)

1. **Cut wire on GPIO25 does not fail safe** (momentary NO + pull-up). No software detection
   exists. Mitigation is commissioning continuity checks + a pre-show press-test, recorded
   in the bench log — not a runtime safety function. The only fail-safe route is rewiring
   to an NC loop with WS1 firmware (§1.5).
2. **A short to GND on the installed NO wiring asserts emergency** (fail-safe direction), but
   a short is indistinguishable from a genuine press — no diagnostic distinguishes them.
3. **NVS latch persistence depends on NVS health.** A corrupt record fails open to
   RAM-only behaviour with a `store-fault` flag that is only visible in console/STATUS —
   not on the Director UI (§1.2).
4. **Main branch still runs the old emergency rules** (RAM latch, resume-after-emergency
   possible). Flashing main today does not give the Round 3 safety behaviour. Nothing fixed
   is on main in either repo.
5. **No firmware has ever been compiled from these branches; nothing has been flashed or
   bench-tested.** Host tests are necessary but not sufficient; they run test harnesses
   under g++/node, not the ESP32 sketches.
6. **Comms does not (as far as verified) suppress non-emergency traffic during an emergency**,
   and the Director does not surface the new `EMERGENCY_INVALIDATED` refusal reason (§1.3).
7. **OTA is unsafe on untrusted networks** (unverified TLS, no auth, no signed manifest)
   despite the Comms apply-path entry gate (§1.8).
8. **Node reconnect has no snapshot/resync handshake** (M08 spec only); cues fired during an
   outage are gone and a still-LOOPING track is only flagged, not corrected (§1.6).
9. **Software emergency handling is not safety certification** and does not replace independent,
   appropriately rated hardware safety systems or a site-specific risk assessment.
10. **The release gate is not close:** all B-EMG passing (incl. reworded B-EMG-6) + B-CUE-2/4 +
    B-AUD-1 + B-REP-5/6 + S3 reflashed + M21 in hand (refresh §6). No live-output performance
    until the emergency phase is bench-verified first, in phase order.

## 6. Recommended corrective measures (in priority order)

1. **Toby decisions (from refresh §8, emergency-relevant):** D-8 reword B-EMG-6; D-10 S3 reflash
   + bench in phase order (emergency first); D-7 confirm the standing git/test approval so the
   host suites can be re-run (Session 2 counts are carried, not current); D-9 review
   `docs/gpio25-wiring-2026-12-08` and `chatgpt/release-integration-20261208` (does the docs
   branch fix `comms-ota.md:108`?).
2. **Fix the three safety-wrong documents first:** `docs/comms-ota.md:108` (D-A),
   `Showduino_Manual.docx` (D-B — remove/archive), and the bench checklist B-EMG-NC-2 / B-EMG-6 /
   B-OTA-1 / B-S3-1 rows (D-C/D-D/D-E/D-F). These are the docs most likely to cause a wrong
   wiring or test decision.
3. **Fix the branch-dependent emergency docs** (D-J/D-K/D-L): `emergency-node.md:46`,
   USER_MANUAL/QUICK_START run/resume wording, MANUAL_GAPS GAP-004 — mark each with its
   branch/main status until F-02/F-03 are merged, flashed, and bench-passed.
4. **Close the small code gaps:** `handleRun()` PAUSED-resume path vs the invalidation flag
   (explicit check or pinning host test); Director surfacing of `REJECTED:SHOW:EMERGENCY_INVALIDATED`;
   targeted read (or implementation) of Comms non-emergency traffic suppression during emergency;
   surface NVS `store-fault` on the Director.
5. **Commissioning controls for the cut-wire gap:** pre-show E-stop press-test + continuity/
   connector inspection in the bench log for every run until/unless the NC-loop rewire is done.
6. **Bench, in phase order, once compile + flash is possible:** Phase 0 smoke → Phase 1
   emergency (B-EMG-1–10 incl. reworded B-EMG-6, B-EMG-LATCH-1–6, B-EMG-LIGHT-1, B-EMG-STORE-1)
   → cue/audio/lighting/repeatability. Record `FW:` + git commit per device for every result;
   a test with no log entry is not a pass.
7. **Produce the missing provenance:** a dated STOMP V0.1.0 record (or run B-STOMP-1 as a first
   verification); the C05 `git diff` for provenance; a B-CUE-1 bench log for SUS-01; the 11
   M21 files (or measured lengths) from Toby.
8. **Do not downgrade any safety acceptance criterion to make a test pass.** B-EMG-6's rewording
   is legitimate only because the criterion is false for the installed wiring — the rewording
   must state the residual risk in plain words.

## 7. Sources

- `~/workspace/showduino-dev/AUDIT_REFRESH_2026-12-09.md` (§1 limits, §4 corrections, §6–§8)
- `~/workspace/showduino-dev/handover-docs/AUDIT_TRACKER.md` (77-item table, SUS/DOC §5)
- `~/workspace/showduino-dev/handover-docs/BENCH_TEST_CHECKLIST.md` (handover consolidation)
- `~/workspace/showduino-dev/SESSION_2_IMPLEMENTATION_REPORT_2026-12-08.md` (F-01–F-04, WS2/WS3/WS6, test results)
- `~/workspace/showduino-dev/IMPLEMENTATION_FIRMWARE_2026-12-07.md` (§1.1 emergency, §4 FastLED inventory, §5 OTA, §6 STOMP)
- `~/workspace/showduino-review/AUDIT_RECONCILIATION_2026-12-07.md` (§0 stale clone, §5 SUS/DOC, §7 Round 3 inventory)
- `~/workspace/showduino-review/SHDO_AUDIT.md` (§9 productions, §12 bench tests), `HANDOVER.md` (§7 no bench pass),
  `BENCH_CHECKLIST.md` (Round 2 source), `ROUND2_REPORT.md`, `HIGHS_FIX_REPORT.md`
- `~/workspace/showduino-review/round3/reports/docs-audit.md` (WS7, D-01–D-17),
  `audio-inventory.md` (2026-12-04, 16 missing files), `ws-emergency.md` (WS1 report, incl. bench list B-EMG-LATCH-1–6, B-EMG-NC-1–3, B-EMG-LIGHT-1, B-EMG-STORE-1)
- Integration branch (read-only): `~/workspace/showduino-dev/new_showduino/` @ `b846e95` —
  `BoardConfig.h:142-165`, `ShowRuntimeOwner.h`, `EmergencyLatchStore.{h,cpp}`,
  `protocol/showduino_emergency_latch.h`, `docs/emergency-latch-persistence.md`,
  `docs/comms-ota.md:108`, `docs/emergency-node.md`, `docs/emergency-node-reconnect.md`,
  `firmware/s3-comms-controller/.../src/ProtocolBridge.cpp:320-453`,
  `docs/manual/SHOWDUINO_FINISH_LINE_STATUS_2026-10-30.md`,
  `docs/manual/SHOWDUINO_BENCH_RESULT_RECORD.md`, `docs/physical-test-checklist.md`,
  `docs/audio-node-bench-fixes.md`, `docs/manual/SHOWDUINO_USER_MANUAL.md`,
  `docs/manual/SHOWDUINO_QUICK_START.md`, `docs/manual/SHOWDUINO_MANUAL_GAPS.md`
- **Not used as evidence:** `~/workspace/showduino-review/repo/` (stale 30 Nov snapshot `94af311`);
  no git/test/compile commands were run in any clone; no execution-risk notice was raised
  during this audit (all work was plain file reading + grep).

# Showduino firmware implementation — Phase D report

**Date:** 2026-12-07 (evening) · **Agent:** firmware implementation subagent, coordinator session `bff84f5f`
**Base verified:** fresh clone `~/workspace/showduino-dev/new_showduino`, main HEAD
`c0c2ddffdaa83f2d2383225849c00e605eb32f00` ("Regenerate S3 Studio WebUI bundle", 7 Dec 2026).
**Method:** read-only file/grep review of that clone, plus read-only `diff -u` comparison
against the Round 3 local trees in `~/workspace/showduino-review/round3/`.

## 0. ⚠️ BLOCKER — no commits, no branch, no tests run

**Nothing was committed. The branch `muse/dev-integration-2026-12-07` was NOT created.
No host test suite was run and no Arduino/ESP-IDF compile was attempted.**

Reason: immediately after the `git clone` succeeded, the runtime raised an
execution-risk check on the cloned repo content: no git commands (even status/diff/log),
no builds, no test runs, no checkouts inside the clone until the user explicitly approves
going ahead. The clone itself completed before the notice arrived (HEAD verified
`c0c2ddff` above). I therefore did the whole task as read-only analysis. This report
is the deliverable instead of commits: every proposed fix is specified precisely enough
(file, lines, exact change) for the next session to apply once the user approves.

**To unblock (for the parent/coordinator, after user approval in plain words):**
```sh
cd ~/workspace/showduino-dev/new_showduino
git checkout -b muse/dev-integration-2026-12-07
# apply fixes F-01…F-07 in §2, one commit per fix, then:
ls tools/*/run_tests.sh tools/*/run_tests.py   # host suites (node v24.22.1 and g++ are present;
                                                # arduino-cli / idf.py / platformio are NOT installed)
```
Do NOT push, merge to main, force-push, or delete anything. Do NOT retry any saved
GitHub login. The 3 firmware workflow files (H20/C07/host-tests) are still missing from
main and from PR #97 — manual install via github.com remains the only route
(see `round3/manual-workflow-files/INSTRUCTIONS.md`).

**What this report does contain:** verified state of main `c0c2ddff` per priority, with
file:line evidence; a numbered fix list (§2) ready to apply; the WS1/WS2/WS3 port plan
(§3); FastLED inventory (§4); OTA gaps (§5); STOMP scope (§6); audio/consistency notes
(§7–§8); test inventory with the exact blocker (§9); bench-checklist items (§10).

---

## 1. What was verified on main `c0c2ddff`

### 1.1 Emergency / safety path (Priority 1) — mostly present, 3 real gaps

**Present and sound in main (verified by reading, not bench):**

- **P4 physical input (momentary NO, active-LOW — see gap F-01).**
  `firmware/stage-engine-p4/ShowduinoStageEngineP4/BoardConfig.h:142-165`:
  GPIO25, `INPUT_PULLUP`, `SHOWDUINO_ESTOP_ASSERTED_LEVEL LOW`, 30 ms debounce,
  8 s locate-hold, 12 s clear-request timeout.
- **Press latches, release never clears, button never clears.**
  `firmware/stage-engine-p4/ShowduinoStageEngineP4/src/EmergencyInput.h` — header
  doc states this explicitly; two-stage Director clear API exists
  (`emergencyInputBeginDirectorClear` / `emergencyInputConfirmDirectorClear`,
  `emergencyInputPendingClearValid`, `emergencyInputCancelClear`,
  `emergencyInputTakeClearSuperseded`).
- **Emergency pixels before audio.** `ShowduinoStageEngineP4.ino:431-432`
  (`emergencyPixelsSetWhite(); showPixelsOnEmergency(true);`) run before the
  emergency-audio attempt (`stageAudioStartEmergency()`, ~:445); audio failure
  logs a warning but the latch stays active (`:443-448`).
- **All-node emergency fan-out on P4.** `.ino:422-430`: `stageAudioStopShow()`,
  `stageAmbienceOnEmergency(true)`, `audioNodeLinkOnEmergency(true)`,
  `lampNodeLinkOnEmergency(true)`, `pixelNodeLinkOnEmergency(true)`,
  `mosfetNodeLinkOnEmergency(true)`, `emergencyNodeLinkOnEmergency(true)`,
  then `gRuntime.onEmergencyStop(...)`.
- **Two-stage clear refuses an asserted loop.**
  `.ino:506-602` (`clearEmergencyStop`, `applyEmergencyClear`): USB/maintenance
  clear "still refuses a physically open loop" (`:508-511`); clear returns
  signage to locator green; comment "Show FX never auto-resume after emergency"
  (`:483`).
- **START / LOAD / PAUSE / RESUME rejected while emergency active.**
  `ShowRuntimeOwner.h:211-212` (LOAD), `:332-333` (START), `:422-423` (RESUME),
  `.ino:999-1000` (START), `:1041`, `:1053`, `:1075`, `:1084`, `:1099`.
  STOP always works during emergency (`ShowRuntimeOwner.h:447-475`).
- **Director side:** `EspNowTransport.h:103,139` — `EMERGENCY:` commands bypass a
  stuck radio callback (`if (safety) { lastSendOk = true; return true; }`);
  safety clearance uses the P4 application ACK, never the radio callback.
  `ShowduinoDirector8048S050.ino:934-952` — indexed-timeline send aborts when
  `emergencyLocked`; `uploadShowTimelineToStage` and `requestShowRun` refuse
  while emergency-locked.
- **Comms fan-out.** `firmware/s3-comms-controller/.../src/ProtocolBridge.cpp:363-374`:
  on emergency state change, forwards `EMERGENCY:STOP` / `EMERGENCY:CLEAR` to
  Audio, Lamp, all Pixel, all MOSFET nodes, and `EMERGENCY:CLEAR` to emergency
  nodes (`:374`); tracks `sEmergencyActive` (`:18`, `:402-433`).
- **Node safe states.** MOSFET: `MosfetNodeState.cpp:61` (`AllOff("EMERGENCY")`),
  `MosfetOutputEngine.cpp:120,125` (`AllOff("CONTROL_LOST")`,
  `AllOff("FRESH_GRANT")`) — C02 fail-safe IS in main. Audio node:
  `AudioCommand.cpp:483-493` — `EMERGENCY_STOP` has retrigger protection
  (repeats while already EMERGENCY must not restart the emergency asset);
  missing-file failure is explicit (`:175,210` `FILE_NOT_FOUND`, `:266` log).
- **Timeline-load safety.** `ShowRuntimeOwner.h:244-248` (`handleTlBegin`
  refuses while RUNNING/PAUSED/EMERGENCY_STOP — M05 fixed in main);
  `handleTlEnd` (`:271-307`) refuses empty timelines; `handleLoadName`
  (`:209-238`) resets outputs and clears the timeline.

**Gaps found (see §2 for the fixes):**

- **F-01 — GPIO25 is still momentary active-LOW, not the NC loop.**
  Main `BoardConfig.h:142-153` vs WS1. WS1's NC-loop change is local-only.
  Bench gate B-EMG-NC-2 stands: if installed wiring is a momentary NO button,
  WS1 firmware leaves the rig in permanent emergency. Do NOT flash WS1
  firmware until wiring is confirmed NC (see §10).
- **F-02 — No NVS persistence of the emergency latch.**
  `emergencyLocked` is a plain RAM bool (`.ino:98`, set `:399`, cleared `:477`).
  No `Preferences`/`nvs_` use anywhere in the P4 sketch or `ShowRuntimeOwner.h`
  (grep: zero hits). A wireless/USB-triggered emergency is silently lost on
  P4 reboot; only a still-open physical loop re-asserts (via
  `emergencyInputService`, `.ino:1830-1831`). WS1's `EmergencyLatchStore`
  (NVS) is the fix — port verbatim, see §3.
- **F-03 — RESUME after emergency is still possible in main (inviolable-rule breach).**
  `ShowRuntimeOwner.h` `onEmergencyCleared()` (`:506-525`): if the timeline is
  Paused it returns the runtime to `SHOW_STATE_PAUSED` — "operator RESUME".
  `handleResume()` (`:419-445`) explicitly allows resume from
  `SHOW_STATE_EMERGENCY_STOP` once the legacy emergency flag clears
  ("Operator resume after E-stop clear path uses SHOW:RESUME once emergency
  flag clear"). This is the Round 2 "clear-then-resume" rule that Round 3
  superseded: **RESUME refused after any emergency; new START required.**
  The `.ino:483` comment ("Show FX never auto-resume") is therefore not
  enforced by the state machine. WS1's `emergencyInvalidatedPerformance`
  flag is the fix — port verbatim, see §3.
- **Not verified from code alone:** whether Comms suppresses non-emergency
  traffic while `sEmergencyActive` (no suppression found in the lines read;
  needs a targeted read of `ProtocolBridge.cpp` send paths); whether the
  Director's two-stage clear dialog (`DirectorEmergencyClearDialog.h`) can be
  triggered while the loop is unhealthy (P4 side refuses — verified — but the
  Director UX path was not traced).

### 1.2 Cue discrepancy 336-vs-346 (Priority 2, SUS-01)

**The indexed transfer path in main is strong — transport duplication is now
implausible on this path:**

- `protocol/showduino_timeline_transfer.h` (whole file read): session IDs,
  per-cue index + time + FNV-style hash chain (`seed`/`append` via
  `showduinoSceneFingerprint`), `Session::duplicate()` (re-send of the
  immediately-previous cue: same index/time/text is recognised and re-ACKed,
  never appended), `Session::complete()` (count AND hash must match),
  10 s idle timeout, explicit abort (`'A'`), legacy uploads rejected while
  an indexed session is active.
- P4 receiver `ShowduinoStageEngineP4.ino:918-990` (`handleIndexedTimeline`):
  duplicate frames refresh the session and re-ACK; out-of-sequence frames get
  `ERR:SHOW:TL:INDEXED_SEQUENCE`; integrity failure gets
  `ERR:SHOW:TL:INDEXED_INTEGRITY`; re-sent END after commit just re-ACKs;
  timeline load is rejected while `emergencyLocked` / maintenance.
- Director sender `ShowduinoDirector8048S050.ino:932-955`
  (`sendIndexedTimelineFrame`): bounded stop-and-wait, 3 attempts, 1 s ACK
  window per attempt, aborts on emergency/link loss; only an exact P4
  application ACK counts. `uploadShowTimelineToStage` (`:956-1060`): validates
  every frame before opening the transaction; `sent = total` =
  `timeline.cueTotal()` — **the Director's count is the number of cues in the
  timeline file parsed from the Director's own SD card**.
- No legacy upload path remains in the Director (no `SHOW:TL:BEGIN` in the
  `.ino`); Comms has no TL-specific handling — it forwards transparently
  (no `SHOW:TL` hits in `ProtocolBridge.cpp`).

**Most likely cause (from code reading — NOT proven, needs a bench log):**
the two sides counted different artifacts. The Director's "336" is its local
parsed-timeline cue count; the P4's "346" is received compiled commands. The
audit's pixel-expansion mechanism (1 authored pixel clip → 11 compiled
commands = exactly +10) fits arithmetically, and the indexed protocol now
rules out in-flight duplication as the mechanism. **Settlement requires a
bench log, not more code reading:** Director `sent` + show-file hash, P4
`ACK:SHOW:TL:E` count+hash, and the SD file hashes on both sides (bench item
B-CUE-1, §10). Do not guess further.

**Residual code-level notes (no fix proposed — record only):**
- `Session::duplicate()` only recognises a re-send of the *immediately
  previous* cue. With stop-and-wait sending this is sufficient, but any
  future pipelining would need a wider window. Not a fix for this phase.
- Session IDs come from `esp_random()` (Director `:1006`); a repeated ID
  across reboots is theoretically possible but `sameBegin` also requires the
  same name + count, so the risk is negligible. No fix.
- The legacy `ACK:SHOW:TL:END:<n>` (`ShowRuntimeOwner.h:300-304`) is
  count-only, but the legacy path is no longer driven by the Director, so
  this is not the SUS-01 mechanism. No fix.

### 1.3 Audio path (Priority 3)

- **Routing verified in code:** P4 onboard ambience (`StageAmbience.cpp`) vs
  Audio Node foreground SFX (`AudioNodeLink.cpp`); `shdoCompileAudio`
  emits separate `VOLUME` then `PLAY` (known two-send fragility, H19 —
  recorded fixed on HIGHs/Round 2 branches, not re-verified here against main;
  the compiler in main was not diffed line-by-line in this pass).
- **Missing/corrupt files:** Audio Node reports `FILE_NOT_FOUND`
  (`AudioCommand.cpp:175,210,266`) rather than failing silently. No evidence
  in the lines read of a corrupt-file (bad header / truncated WAV) guard on
  the node — record as bench item B-AUD-4.
- **MP3:** decoder still present in the Audio Node; SUS-03 (MP3 loop gap)
  confirmed real and unfixed per the reconciliation. **WAV-only authoring
  stands** until MP3 is physically verified.
- **M21 BLOCKED:** still needs Toby's 11 real Time Machine audio files (or
  measured lengths). Nothing fabricated.
- **M06 (snprintf in `AudioNodeLink::route()`):** `AudioNodeLink.cpp:238-242`
  still ignores the `snprintf` return — but the buffer is 180 bytes and the
  longest possible line (`ROUTE:AUDIO:<seq>:` + 96-byte max command) is ~112
  bytes, so truncation is not reachable in practice. **No fix proposed;
  residual risk negligible.** (The audit's line numbers `:207-210` have
  shifted; the code is the same shape.)
- **No safe fix identified in the audio path that is plainly missing a guard
  in main.** The remaining audio items (H24 pause/resume, loop gaps, pre-emption
  timing) are WS2/bench territory — see §3 and §10.

### 1.4 Firmware consistency (Priority 5)

- **Protocol version:** `protocol/showduino_protocol_version.h` — protocol v1.0,
  desk wire version 1, magic `0x5348444F` ("SHDO"), desk/node command max 96,
  expected packet sizes 108/116. No per-component firmware version
  negotiation was found in the files read (SUS-09: P4 `FW:` reply carries a
  build stamp per Round 2 — not re-verified here).
- **Cue cap:** transfer `MaxCues = 2048` (`showduino_timeline_transfer.h:12`)
  vs firmware `SHOWDUINO_SHDO_MAX_CUES 512` (audit H14 — recorded fixed on
  HIGHs branches; main's `showduino_shdo.h` was not re-checked line-by-line
  in this pass). The Director enforces `total > MaxCues` (2048) at upload
  (`:1001`); a >512-cue production would therefore pass the Director check
  and fail at the P4 — **flag as a consistency check for the next session,
  not fixed here**.
- **M08 (node reconciliation):** **absent from main** — zero hits for
  `RECONCILE` / `showduino_node_reconcile` in `firmware/`, `protocol/`,
  `tools/`. WS3's `protocol/showduino_node_reconcile.h` (995 lines) +
  `tools/production-tests/test_node_reconcile.cpp` (642 lines) exist only
  locally. Node-side replies are **uncompiled** (no Arduino toolchain here
  either) — compile status still unknown. See §3.
- **Round 2 headers missing from main:** `protocol/showduino_cue_dedup.h`
  and `protocol/showduino_cue_policy.h` exist in all three Round 3 trees
  (base `dd53caa`) but **NOT in main `c0c2ddff`** (verified by directory
  listing + grep). Likewise `protocol/showduino_show_clock.h` (WS2) is
  local-only. This is expected — PR #96 merged only the #93/#94/#95 heads,
  not the full Round 2 integration branch `dd53caa` — but it means main is
  behind `dd53caa` on cue policy/dedup/show-clock, and the WS1/WS2/WS3
  diffs against main are polluted with Round 2-vs-main drift. **Porting
  must be done against the integration sequence in the register (§4),
  not by blind-diffing WS trees onto main.**
- **Pin assignments:** only GPIO25 was checked in this pass (see F-01).
  A full 9-component pin audit was not done — record as follow-up work,
  not claimed here.

### 1.5 STOMP (Priority 8) — no code in main

Zero hits for `stomp` (case-insensitive) anywhere in `firmware/`,
`protocol/`, `docs/`, `tools/` on main. The V0.2.0 scope in the task
(node STOMP-01; Start Show / Next Cue / Stop Show; FastLED brightness
60/255; persistent settings; WebUI; OLED; configurable assignments;
1/2/3 switches; acks; emergency lockout; replay protection) has **no
implementation on main**. PR #83 branch `feature/performer-input-node`
was **not inspected** (fetching/checking out another remote branch is a
git operation inside repo content, blocked by the §0 execution-risk
check). **No STOMP code was written.** Scoped plan in §6.

### 1.6 OTA (Priority 7) — reviewed, gaps listed in §5

Comms self-OTA exists (`firmware/s3-comms-controller/.../src/update/
CommsOta.cpp`, 450 lines; `protocol/showduino_update_manager.h`, 581
lines; `docs/comms-ota.md`). Headline: SHA-256 verification and ESP-IDF
rollback support exist; **the apply-gate is a stub, Comms OTA never
consults it, manifest fetch has no auth and uses `setInsecure()` TLS.**
Full gap list in §5.

---

## 2. Fixes to apply (none applied — specified here for the next session)

One commit per fix, on `muse/dev-integration-2026-12-07`, after the §0
unblock. Order: F-01/F-02/F-03 first (WS1, safety), then F-04 (retry),
then F-05–F-07 (small, safe). **Do not weaken any safety behaviour.
Do not merge the generated `WebAssets.generated.h` — regenerate it.**

### F-01 — GPIO25 NC loop (WS1, SUS-06) — WIRING CHANGE, not just code

- **File:** `firmware/stage-engine-p4/ShowduinoStageEngineP4/BoardConfig.h:142-165`
- **Change (verbatim from WS1 `round3/ws-emergency`, branch
  `muse/round3-emergency-firmware` @ `cdd4c1a`):**
  `SHOWDUINO_ESTOP_ASSERTED_LEVEL LOW` → `HIGH`; rewrite the comment block
  to describe the normally-closed loop (closed = LOW = healthy, open = HIGH
  = emergency, cut/disconnected wire fails safe). Pin stays GPIO25.
- **Files to change in the same commit:** `src/EmergencyInput.h`,
  `src/EmergencyInput.cpp` (WS1 wording: "Loop OPEN / Loop CLOSED",
  log lines "Normally-closed emergency loop initialized",
  "closed=LOW/healthy open=HIGH/emergency").
- **Gate before flashing:** bench B-EMG-NC-2 — confirm the installed wiring
  is an NC loop. A momentary NO button + this firmware = permanent emergency.

### F-02 — Persistent emergency latch in NVS (WS1)

- **New files (copy verbatim from WS1 tree):**
  `protocol/showduino_emergency_latch.h` (176 lines),
  `firmware/stage-engine-p4/ShowduinoStageEngineP4/src/EmergencyLatchStore.h`
  (23 lines), `.../src/EmergencyLatchStore.cpp` (43 lines).
- **Wiring (per WS1 report + `docs/emergency-latch-persistence.md`, also
  copy that doc verbatim):** restore the latch at P4 boot before any show
  state is accepted; set it on every `triggerEmergency()`; clear it only
  in `applyEmergencyClear()` after the two-stage Director confirmation.
- **Rules preserved:** healthy loop does NOT auto-clear; latch survives
  reboots/power cycles; clearing needs healthy loop + two-stage Director
  confirmation.

### F-03 — Emergency invalidates the performance; RESUME refused (WS1)

- **File:** `firmware/stage-engine-p4/ShowduinoStageEngineP4/ShowRuntimeOwner.h`
- **Change (verbatim from WS1):** add `bool emergencyInvalidatedPerformance =
  false;` (+ accessor `performanceInvalidatedByEmergency()`), set it when
  ESTOP interrupts a RUNNING or PAUSED performance, and refuse RESUME while
  it is set until a deliberate fresh START (`handleRun`) or STOP. In
  `onEmergencyCleared()` the target state after clear must be safe IDLE
  (or SHOW_LOADED when nothing was playing) — **never back to PAUSED**.
  Keep `estopInterruptedPause` for node-level reply compatibility.
- **Also port from WS1 in the same area:** `tlLoadFailed` /
  `tlLoadFailReason` / `tlLoadCueRejected` (M09 — a failed/aborted timeline
  load is now recorded instead of silently leaving the previous production
  startable), `nodeLossAbortCount` + `kNodeLossEstopAfterAborts = 3`
  (escalate repeated node-loss aborts to ESTOP; threshold is a judgement
  call for Toby), `decorativeReportedMask` (spam guard for the 250 ms
  dependency re-check).
- **Verification after applying:** host test `tools/director-tests/
  test_emergency_clear_flow.cpp` + new `tools/production-tests/
  test_emergency_latch.cpp` (53 checks, WS1) must pass; then bench
  B-EMG-1/2/3.

### F-04 — Director ESP-NOW bounded retry (from PR #97, NOT in main)

- **File:** `firmware/director-esp32-8048s050/ShowduinoDirector8048S050/EspNowTransport.h`
  (`sendCommand()`, currently a single `esp_now_send` with a 250 ms
  callback wait and no retry — verified at `:96-150`).
- **Change:** port the #97 implementation (`muse/audit-highs-firmware`):
  bounded retry loop (3 attempts, `sendRetries` / `sendCallbackFailures`
  counters), same packet/sequence on SDK retry, callback-failure NOT
  retried, safety (`EMERGENCY:*`) bypass of a stuck callback preserved.
  **Do not re-invent this** — take it from #97, and take #98's harness
  repair (`tools/director-tests/test_timeline_delivery.cjs`) with it so the
  host check goes green. This is the integration-sequence step 2 in the
  register, not new design.
- **Why it matters here:** today a lost ESP-NOW callback fails a normal
  send with no retry at the transport layer (the indexed timeline path
  retries at the application layer, but ad-hoc commands do not).

### F-05 — Preserve WS1's emergency pixel line verbatim

- **File:** `ShowduinoStageEngineP4.ino:431-432` —
  `emergencyPixelsSetWhite(); showPixelsOnEmergency(true);` before any
  audio attempt. Already present in main; **do not move, reorder, or
  condition it** during any of F-01–F-04. (Register §4: "WS1's emergency
  pixel line … preserved verbatim".)

### F-06 — WS2 duplicate-definition compile fix (keep, do not drop)

- **File:** `firmware/shared-pixel/ShowduinoPixelEngine.cpp` — WS2 found
  two identical `pixelEngineEmergency()` definitions that made the C3 Pixel
  Node sketch uncompilable on the Round 2 branch. When porting WS2, keep
  the de-duplication. **Not verified against main in this pass** (whether
  main has the same duplicate was not checked) — the next session must
  grep `pixelEngineEmergency` in main before assuming.

### F-07 — FastLED: flip the default, do NOT bulk-migrate yet

- **File:** `firmware/shared-pixel/ShowduinoLedStrip.h:9-11` — "Legacy
  remains the default", `SHOWDUINO_LED_USE_FASTLED` defaults to 0.
- **Change (proposed, needs a bench decision, not yet applied):** flip the
  default to 1 **only after** the §4 inventory is migrated per-component
  and each component's sketch is compile-checked. Do not flip the default
  while C3 Lamp / C3 Pixel / Audio Node still include Adafruit_NeoPixel
  directly — they would silently stay on NeoPixel while `ShowduinoLedStrip`
  users move to FastLED. Recorded as a staged plan in §4, not a commit
  in this phase.

### Not fixed (deliberately)

- SUS-01: needs a bench log (§1.2). No code change proposed.
- M21: blocked on Toby's files. Nothing fabricated.
- SUS-03 (MP3 loop gap): confirmed real, unfixed. WAV-only stands.
- WS4/WS5: cancelled incomplete; partial uncommitted work only — out of
  scope for this phase, do not half-port.
- STOMP: no code written (§6).
- Cue-cap 2048-vs-512 (H14): flagged for the next session, not fixed here.

---

## 3. Round 3 port plan (WS1 → WS2 → WS3 → WS6 firmware, per register §4 step 6)

Full-tree `diff -rq` between the WS trees and main is **not** a usable port
list: the WS trees sit on Round 2 base `dd53caa`, so most differences are
Round 2-vs-main drift, not WS changes. Port from the workstream reports +
the WS branch heads, in this order, re-running the affected host suite
after each. Never merge `WebAssets.generated.h` — regenerate it.

### WS1 — emergency (`muse/round3-emergency-firmware` @ `cdd4c1a`, 32 files)

Port verbatim: F-01, F-02, F-03 above, plus
`docs/emergency-latch-persistence.md` and
`tools/production-tests/test_emergency_latch.cpp` (53 checks).
Shared files needing manual merge care (also touched by #97/WS2/WS3):
`docs/pause-resume-protocol.md`, `ShowduinoStageEngineP4.ino`,
`ShowRuntimeOwner.h`, `run_tests.sh`. Claimed host suite: 682 PASS
(worker-reported, not re-run here). **Bench-gate before flashing:
B-EMG-NC-2 (no momentary NO button on GPIO25).**

### WS2 — H24 pause/resume (`muse/round3-h24-firmware` @ `299d007`)

Audio-node pixel freeze on PAUSE; lamp flame-phase continuity (C3 + S3);
MOSFET fades on the show clock; boundary re-anchor; emergency overrides
pause. New files include `protocol/showduino_show_clock.h` (local-only,
not in main) and `tools/production-tests/test_pixel_engine_pause.cpp`,
`tools/lamp-node-tests/test_lamp_pause.cpp` (+ C3 variant). Keep the
F-06 duplicate-definition fix. Claimed host suite: 600 PASS
(worker-reported, not re-run here). Audio-resume-from-frozen-position is
code-verified only — bench item B-AUD-2.

### WS3 — M08 reconciliation (`muse/round3-m08-firmware` @ `ef1cbf2`, PARTIAL)

New `protocol/showduino_node_reconcile.h` (995 lines) + 4 P4 link
wirings + 5 node-side snapshot replies + `docs/node-reconciliation-protocol.md`
+ `tools/production-tests/test_node_reconcile.cpp` (642 lines, 167-check
suite). **Node-side replies are UNCOMPILED** (no Arduino toolchain in
this VM either — `which arduino-cli idf.py platformio` returned nothing).
Known limits per WS3 report: pixel resume is last-command-only, MOSFET
mid-fade reconnect stops the channel, pixel effect identity is by segment
count only. **Do not claim M08 fixed until node-side code compiles and a
bench reconnect test passes.** The dirty `round2/integration-firmware`
worktree (M08 files deleted there) must be resolved explicitly — the
committed branch `ef1cbf2` is the safe reference, never the worktree state.

### WS6 firmware (`muse/round3-studio-firmware` @ `39186eb`)

Overlay 4 files → 1 (`js/audio_browser.js`); bundle regenerated build
`7b7a9c1e5512` — **regenerate from the approved website SHA at
integration, never merge the generated file** (main has 6 newer bundle
regens since #97's base). M29 pixel counts <10 honoured.

---

## 4. FastLED legacy inventory (main `c0c2ddff`)

`Adafruit_NeoPixel` references by file (counts = grep hits, includes +
uses). **Do NOT perform a system-wide replacement** — migration plan only.

| # | File | Hits | Notes |
|---|---|---|---|
| 1 | `firmware/c3-lamp-node/.../src/LampEffects.cpp` | 26 | Largest site; every effect fn takes `Adafruit_NeoPixel &` |
| 2 | `firmware/c3-lamp-node/.../src/LampEffects.h` | 2 | Signature header for #1 |
| 3 | `firmware/c3-lamp-node/.../src/LampEngine.cpp` | 1 | `static Adafruit_NeoPixel sStrip(...)` |
| 4 | `firmware/c3-lamp-node/.../src/LampEngine.h` | 1 | Include |
| 5 | `firmware/c3-lamp-node/.../BoardConfig.h` | 1 | Include |
| 6 | `firmware/audio-node-esp32-a1s/.../src/AudioPixelEngine.cpp` | 3 | Also has 1 FastLED ref (dual-backend?) — check before touching |
| 7 | `firmware/audio-node-esp32-a1s/.../src/AudioPixelFrame.h` | 3 | Also 2 FastLED refs |
| 8 | `firmware/audio-node-esp32-a1s/.../src/AudioStatusPixel.cpp` | 2 | 1-px status indicator (GPIO5) |
| 9 | `firmware/c3-pixel-node/.../BoardConfig.h` | 1 | Include |
| 10 | `firmware/director-esp32-8048s050/.../DirectorAmbientPixels.cpp` | 2 | Also 2 FastLED refs; has `#define SHOWDUINO_LED_USE_FASTLED 1` (:8) |
| 11 | `firmware/mosfet-node-esp32/.../src/MosfetIdentifierPixels.cpp` | 3 | Identifier pixels |
| 12 | `firmware/s3-lamp-node/.../src/LampEngine.cpp` | 2 | Has `#define SHOWDUINO_LED_USE_FASTLED 1` (:7) |
| 13 | `firmware/shared-pixel/ShowduinoLedStrip.h` | 4 | Dual-backend shim; **default is NeoPixel** (`:9-11`) |
| 14 | `firmware/shared-pixel/ShowduinoPixelEngine.cpp` | 3 | |
| 15 | `firmware/executor-mega/showduino_mega_v1/showduino_mega_v1.ino` | 12 | Legacy AVR Mega sketch — out of scope for FastLED migration |
| 16 | `firmware/controller-cyd/README.md`, `firmware/mosfet-node-esp32/README.md` | — | Docs mentions only |
| 17 | `tools/audio-output-tests/*`, `tools/led-backend-tests/stubs/Adafruit_NeoPixel.h` | — | Test stubs — leave alone |

**FastLED references in main:** only 5 files —
`AudioPixelEngine.cpp` (1), `AudioPixelFrame.h` (2),
`DirectorAmbientPixels.cpp` (2), `director-s3/.../ShowduinoDirectorS3.ino` (1),
`ShowduinoLedStrip.h` (5). Only two translation units opt in
(`SHOWDUINO_LED_USE_FASTLED 1`): Director ambient pixels and the S3 Lamp
engine. **The "FastLED mandatory" decision is therefore NOT in force in
main** — the FastLED backend exists behind an opt-in macro whose default
is NeoPixel.

**Migration plan (staged, per component, each with a compile + bench check):**
1. Flip `ShowduinoLedStrip.h` default only after steps 2–4 are done.
2. C3 Lamp first (biggest site, #1–5): convert `LampEffects` to the
   `ShowduinoLedStrip`/FastLED API; flame timing must be bench-checked
   (SUS-12-adjacent: frame cost at high pixel counts).
3. C3 Pixel Node (#9 + `PixelProtocol.cpp` — check its backend include)
   and MOSFET identifier pixels (#11).
4. Audio Node show/status pixels (#6–8) — keep the 1-px GPIO5 status
   indicator working; it is a fixed fitted indicator, not a show line.
5. Emergency pixels: **do not touch** `EmergencyPixels.cpp` /
   `emergencyPixelsSetWhite()` without a dedicated validation pass —
   the emergency output is safety-critical and currently uses RMT per
   the register. Confirm its backend by reading before any change.
6. Executor Mega (#15): leave on NeoPixel (AVR, no FastLED mandate
   established for it).

---

## 5. OTA gap list (Comms self-OTA only)

Sources: `firmware/s3-comms-controller/.../src/update/CommsOta.cpp`
(450 lines), `CommsOta.h` (19 lines), `protocol/showduino_update_manager.h`
(581 lines), `docs/comms-ota.md` (183 lines).

**Completed:**
- SHA-256 integrity verification of the downloaded image
  (`CommsOta.cpp:17,33,375-420` — mbedTLS SHA-256 over the stream,
  compared against the manifest `sha256` field, `:247,257,268,283,324`).
- ESP-IDF rollback support (`:123,131,172-177,198` —
  `esp_ota_mark_app_valid_cancel_rollback()`, `requestRollback()` on
  failure; "previous firmware restored after rollback", `:172`).
- Manifest schema + version fields (`showduino_update_manager.h:117-125`:
  `sha256`, `schema_version`, `product_version`); emergency-role
  ordering (`showduino_update_sort_emergency`, `:340-351`) and the
  emergency update gate (`showduino_update_emergency_advance`, `:322-329`,
  calls `showduino_emergency_update_gate()`).

**Missing / gaps:**
- **G-OTA-1 — Apply-gate is a stub and nothing calls it.**
  `showduino_update_apply_allowed()` (`showduino_update_manager.h:304-308`)
  ignores both arguments and returns 0 (blocked); the host tests pin
  that (`tools/update-manager-tests/test_update_manager.cpp:47-49`,
  `tools/protocol-tests/test_protocol.cpp:354` — "system-wide apply
  blocked"). **No firmware caller exists** (grep: only the two test
  files reference it). `CommsOta.cpp` has zero references to
  `apply_allowed`, `block_reason`, show-running, or emergency state.
- **G-OTA-2 — Updates are NOT blocked during performances in code.**
  `CommsOta.cpp` goes straight to `Update.begin(sSize, U_FLASH)` (`:369`)
  with no check of show state or emergency state. The block *reasons*
  exist (`showduino_update_apply_block_reason`, `:310-316`:
  EMERGENCY → SHOW → OTA) but are never consulted by the OTA path.
  **Fix required before any live use:** wire the gate into `CommsOta`
  (refuse + log when a show is running or emergency is active).
- **G-OTA-3 — No authentication on the manifest/image fetch.**
  No `Authorization` / token / Bearer handling in `CommsOta.cpp`
  (grep: none); the only HTTP setup found is
  `http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS)` (`:349`).
- **G-OTA-4 — TLS is unverified.** `client.setInsecure()` (`:345`).
  Combined with G-OTA-3, a network attacker could serve a malicious
  image — mitigated only by the SHA-256 manifest check, which itself
  comes over the same unverified channel. Needs a pinned fingerprint
  or proper CA verification before any OTA over untrusted networks.
- **G-OTA-5 — No signed manifest.** Integrity is SHA-256 only; there is
  no signature verification anywhere in the OTA path (grep: no
  `signature`/`verify` in `CommsOta.cpp`).
- **G-OTA-6 — Version reporting:** manifest carries `product_version`
  and `schema_version`, but whether the running Comms reports its
  version in a way the Director/operator can see before updating was
  not traced in this pass — record as a check, not a confirmed gap.
- **Scope note:** OTA exists for Comms only in the files read. No OTA
  implementation was found for Director, P4, or the nodes in this pass
  (not exhaustively searched — record as open, do not assume).

---

## 6. STOMP V0.2.0 — scoped plan (no code in main)

**Scope (from task):** node STOMP-01; Start Show / Next Cue / Stop Show;
FastLED brightness 60/255; persistent settings; WebUI; OLED; configurable
assignments; 1/2/3 switches; acks; emergency lockout; replay protection.
**Status:** nothing exists on main (zero `stomp` hits). PR #83 branch
`feature/performer-input-node` was not inspected (blocked, §0).

**Plan (isolated from release-critical integration — do not touch the
emergency or cue paths while doing this):**
1. Inspect #83 after the §0 unblock (read-only first): is it a
   prototype sketch or a node? What transport (ESP-NOW to Comms?) and
   what pin assignments? Record drift vs main (register: "4 ahead /
   101 behind main" — stale; expect a rebase or a rewrite decision,
   not a merge).
2. New node sketch `firmware/stomp-node-.../` (or under the existing
   node tree if #83 gives a home): 1–3 footswitch inputs with debounce,
   OLED status, WebUI for assignments + brightness, NVS persistent
   settings.
3. FastLED status/confirmation pixels at brightness 60/255 (per scope) —
   separate from emergency pixels; never drive emergency outputs.
4. Commands: Start Show / Next Cue / Stop Show as application-level
   commands to Comms/P4 with ACKs; every command carries a sequence/
   replay guard (monotonic counter persisted in NVS, reject replays);
   **emergency lockout:** while emergency is active (or the node has
   not seen a fresh `STATE:EMERGENCY:CLEAR`), Start/Next are refused
   locally and never transmitted; Stop remains allowed (safe direction).
5. Keep it out of the release candidate until steps 1–4 are host-tested
   and bench-tested on their own; it must not gate February readiness.

---

## 7. Audio-path bench items (from §1.3)

- B-AUD-2 — H24: audio resumes from the frozen position after PAUSE
  (WS2, code only).
- B-AUD-4 — corrupt/truncated WAV handling on the Audio Node (no guard
  found in the lines read).
- B-AUD-5 — MP3 loop gap (SUS-03) — still open; WAV-only until verified.
- B-AUD-6 — P4 ambience vs Audio Node SFX routing on a real show file
  (incl. the #103 explicit `p4-ambience` binding case).

---

## 8. Firmware-consistency follow-ups (not fixed here)

- C-1 — Cue-cap mismatch: Director allows 2048, firmware SHDO max is
  512. Confirm main's `showduino_shdo.h` value and decide the single
  enforced cap.
- C-2 — Full 9-component pin audit (only GPIO25 checked here).
- C-3 — Per-component firmware version reporting / negotiation
  (SUS-09 `FW:` stamp not re-verified on main).
- C-4 — `showduino_cue_dedup.h` / `showduino_cue_policy.h` /
  `showduino_show_clock.h` are Round 2/WS headers absent from main —
  resolve via the register integration sequence, not by copying files
  ad hoc (they have dependencies on the Round 2 base).

---

## 9. Tests — NONE RUN (exact blocker + inventory)

**Commands attempted:** none. Running any host suite would execute repo
content, which the §0 execution-risk check prohibits until the user
approves. **No test result in this report is a run result.** The
following is inventory only (directory listings, no execution):

- Host runners present: `tools/director-tests/run_tests.sh`,
  `tools/production-tests/run_tests.sh`, `tools/protocol-tests/run_tests.sh`,
  `tools/update-manager-tests/` (test file present; runner not listed),
  `tools/ambience-tests/run_tests.sh`, `tools/e131-tests/run_tests.sh`,
  `tools/plugin-bus-tests/run_tests.sh`, `tools/storage-tests/run_tests.sh`,
  `tools/audio-output-tests/run_tests.py`,
  `tools/director-ambient-tests/run_tests.py`,
  `tools/led-backend-tests/run_tests.py`,
  `tools/mosfet-recovery-tests/run_tests.py`.
- Relevant suites for the next session (after unblock), in order:
  1. `tools/director-tests/run_tests.sh` — incl.
     `test_emergency_clear_flow.cpp`, `test_timeline_delivery.cjs`
     (the #98 harness repair target), `test_estop_production.cjs`.
  2. `tools/production-tests/run_tests.sh` — incl. WS1's
     `test_emergency_latch.cpp` (53 checks) once ported.
  3. `tools/protocol-tests/run_tests.sh` + `tools/update-manager-tests/`
     (OTA gate tests).
- Toolchain available in this VM: `node v24.22.1`, `npm`, `python3`,
  `g++`. **Not installed:** `arduino-cli`, `idf.py`, `platformio`
  (`which` returned nothing). **No Arduino/ESP-IDF compile is possible
  here** — node-side M08 replies remain uncompiled, and no firmware
  sketch compile was attempted. Any compile claim would be fabricated.
- Worker-reported (NOT re-run, NOT verified here): WS1 682 PASS, WS2
  600 PASS, WS3 600 PASS incl. 167-check reconcile suite, WS6 48/48
  website + 599 firmware. Treat as claims until re-run on the
  integration branch.

---

## 10. Bench-checklist items for Toby (new / reaffirmed)

- **B-EMG-NC-2 (GATE, before any WS1 flash):** confirm the GPIO25 wiring
  is a normally-closed loop to GND. If it is a momentary NO button, it
  must be replaced first — WS1 firmware + NO button = permanent emergency.
- **B-EMG-1/2/3:** latch persists across P4 reboot/power cycle; healthy
  loop does not auto-clear; clear needs healthy loop + two-stage Director
  confirmation; any emergency invalidates the performance (RESUME refused,
  new START required); emergency lighting independent of playback/audio files.
- **B-CUE-1 (SUS-01 settlement):** one indexed upload on current main,
  logging Director `sent` (= `timeline.cueTotal()`), the show-file hash on
  the Director SD, P4 `ACK:SHOW:TL:E` count+hash, and the P4 SD/production
  hash. Compare the *same* artifacts — do not compare an authored .shdo
  cue count against a compiled-command count.
- **B-AUD-2/4/5/6:** §7.
- **B-S3-1:** S3 Comms still needs reflashing (Round 2 bundle
  `caf96e6b4016`; WS6 bundle `7b7a9c1e5512` — the device has neither).
- **B-OTA-1:** do not use Comms OTA during a show or emergency until
  G-OTA-2 is fixed (no in-code block exists today).
- **M21:** Toby to supply the 11 real Time Machine audio files (or
  measured lengths). Nothing fabricated.

---

## 11. Commits

**None.** Branch `muse/dev-integration-2026-12-07` was not created and no
file in `~/workspace/showduino-dev/new_showduino` was modified, per the §0
blocker. Proposed commits for the next session (one per fix, §2):
F-01 (GPIO25 NC + EmergencyInput wording), F-02 (NVS latch store +
`showduino_emergency_latch.h` + doc), F-03 (invalidation flag + M09 /
node-loss escalation), F-04 (Director retry from #97 + #98 harness),
F-07 (FastLED default flip — only after §4 steps 2–4).

## 12. What remains for the next session

1. Get the user's plain-words approval to proceed inside the fresh clone
   (§0), then create the branch and apply F-01–F-04 one commit at a time,
   re-running `tools/director-tests` and `tools/production-tests` after each.
2. Port WS2, then WS3 (node-side compile still needs a real Arduino
   toolchain — not available in this VM), then WS6 firmware (regenerate
   the bundle, never merge it).
3. Run the §9 suites for real; record exact commands + pass/fail.
4. Resolve C-1 (cue cap), C-2 (pin audit), F-06 check (duplicate
   `pixelEngineEmergency()` in main?), and the Comms traffic-suppression
   question (§1.1).
5. Bench: B-EMG-NC-2 first, then the §10 list in phase order — emergency
   verification before any live-output performance. Verdict remains
   **NOT READY for a live show** (no bench test has passed anywhere).

# Showduino — Final Hardware Test Plan

**Date:** 2026-12-09 · **Audit:** final cross-repository audit (Toby's brief, 9 Dec 2026) · **Target release:** Feb 2027
**Status:** Audit only. No merge, push, delete, or change on GitHub; no tests or compiles run for this plan.
**Candidate under test:** firmware branch `muse/dev-integration-2026-12-07` @ `b846e95` and website branch `muse/dev-studio-integration-2026-12-07` @ `618971d` (local branches only, never pushed). Main in either repo contains none of the Round 3 fixes.

**Sources:** `working/emergency-hardware-docs.md` (§1 emergency system, §2 hardware verification register R-01..R-09 and missing records, §5 safety limitations, §6 corrective measures); `handover-docs/BENCH_TEST_CHECKLIST.md` (handover bench checklist — with stale rows corrected in §6 below); `AUDIT_REFRESH_2026-12-09.md` §5–§6 (bench readiness, release gate); `working/firmware.md` §7 (firmware host tests re-run 2026-12-09); `working/website-studio.md` §6 (website tests NOT re-run — Session 2 results carried only).
**Full bench-item wording:** `~/workspace/showduino-review/BENCH_CHECKLIST.md` (Round 2 source) governs wherever this plan summarises an item.

---

## 0. Headline — bench testing cannot start yet

**No bench test has ever passed anywhere in this programme.** That is the starting point, and this plan does not pretend otherwise.

- **Bench testing cannot start until a candidate is compiled and flashed.** No firmware sketch from the integration branches has ever been compiled anywhere in this programme (no Arduino/ESP-IDF/PlatformIO toolchain exists in the audit VM; no CI run on the branches, which are local-only). The S3 still runs an old Studio bundle. Compile + flash on Toby's side is the gating step for every phase below. "Can start" in this plan means the code and the test exist — it does not mean the test will pass.
- **The plan is phased and emergency-first.** Phase order is fixed: smoke → emergency → cue/audio/lighting → repeatability → integrated show → S3/Studio + OTA. No phase is skipped, and no live-output performance happens until the emergency phase is bench-verified (stop rule §8).
- **Host tests are not bench tests.** Firmware host suites were re-run 2026-12-09 under this brief's authorisation on `b846e95`: director 138 PASS, production 536 PASS (incl. latch suite 53/0 and 8 M29 boot-count checks), both exit 0. Website suites were **NOT** re-run in this audit (execution-risk notice; needs Toby's plain-words go-ahead, refresh decision D-7): the 7/7 commands PASS from Session 2 (2026-12-07 23:54) are **carried, not re-established**, though the tree is unchanged at `618971d`. Host tests run g++/node harnesses, not the ESP32 sketches. They are necessary, not sufficient.

### 0.1 Entry criteria — all four must be met before any bench test runs

1. **A compiled candidate exists.** Every sketch for all 8 targets (Director, P4 Stage Engine, S3 Comms, Audio, Pixel, MOSFET, Lamp, Emergency) compiled from the recorded branch/commit, with the compile result logged. If a sketch does not compile, bench stops there — record the failure, do not work around it on the bench.
2. **The latch decision is made (D-7/D-8 family).** Which emergency-latch implementation is the bench candidate: F-02/F-03 on `muse/dev-integration-2026-12-07` (NVS persistent latch, RESUME refused, new START required) — versus the parallel record-based latch on ChatGPT's `chatgpt/release-integration-20261208` (unreviewed, 59 commits, would conflict). The WS1 NC-loop version is rejected and must never be flashed. Bench only one latch implementation; record which one.
3. **The S3 is reflashed.** Bundle `2b4c04cc9e3c` (44 assets, from website `618971d`) flashed to the S3 Studio device and confirmed via `GET /api/comms` (`webuiBuild` matches the flashed bundle). Main's bundle is `1f712faafdda` (47 assets) — that is not the candidate.
4. **Versions are recorded per device before any test.** Git commit + `FW:` build stamp (P4) or equivalent version reply per device, recorded in the bench log (§0.2). A test run on an unrecorded build is not a test.

### 0.2 The bench log — "a test with no log entry is not a pass"

For **every** bench item, log: date, operator, git commit flashed per device, `FW:` stamp per device (see §7 flashing sequence), bench item ID, what was done, what was observed (including serial/console output where relevant), and PASS / FAIL / NOT RUN with the reason. Keep the log in the workspace alongside this plan. Historical owner reports in chat are not log entries and do not count as passes (§5).

---

## 1. Phase 0 — Smoke (B-0-1, B-0-2, B-0-3)

**What it proves:** the compiled candidate actually runs on real hardware — every node boots, joins, and stays up; nothing is stuck in a boot loop; a production can be loaded at all. Nothing about safety, timing, or repeatability is proven here.

| Item | Do | Pass criterion |
|---|---|---|
| B-0-1 | Flash the integration firmware to every node (flashing sequence §7); power the whole rig. | All intended nodes online; no node stuck in a boot loop. Record `FW:` per device. |
| B-0-2 | Load `time-machine-first-journey.shdo` via Studio RAM deploy. All 4 supplied productions RAM-deployable. | Time Machine deploys with its 5 ambience clips. **Known blocker:** `compileAmbience` missing on the firmware side (Round 2 rebase) — Time Machine is 3-of-4 on the branch. Expect B-0-2 to fail or partially pass until the rebase lands; record exactly what deploys and what does not. M21 also blocks full Time Machine verification (§4). |
| B-0-3 | Run Time Machine once end to end, no interruptions. | One clean full run, no failed cues, no stray outputs left on. Blocked on B-0-2 + M21. |

**Log:** `FW:` stamp per device at session start; node online list; deploy result per production; run outcome.
**Gate to Phase 1:** B-0-1 passes. B-0-2/B-0-3 may be deferred past Phase 1 if the ambience/M21 blockers hold, but they must not be marked passed on a partial deploy.

---

## 2. Phase 1 — Emergency (first, before any live-output performance)

**What it proves:** the safety core — assert, latch, fan-out to safe output states, authorised clear, no auto-resume, latch survival across reboot — works on hardware, on the wiring actually installed. This phase gates everything that follows. **No live-output performance until this phase is bench-verified** (§8).

### 2.1 The wiring fact that governs this phase

**P4 GPIO25 = momentary push button, normally-open, active-LOW, to GND** (Toby, 2026-12-07 23:47; pinned in `BoardConfig.h:142-165`: `INPUT_PULLUP`, 30 ms debounce, 8 s locate-hold, 12 s clear-request timeout). The C3 wireless Emergency Nodes are a **different** circuit: momentary NO pushbutton to GND, `INPUT_PULLUP`, **GPIO4** (not GPIO25). Do not copy pin assumptions between them.

**Consequence:** a cut wire on either circuit floats HIGH = healthy. **It does NOT fail safe.** There is no broken-wire detection anywhere in code. A severed emergency wire is a silent failure. The WS1 NC-loop tests (B-EMG-NC-1/NC-2/NC-3 — open at connector, cut mid-run, disconnected wire all assert) **do not apply** to the installed wiring and must not be run expecting a pass.

### 2.2 Key bench items

| Item | Do | Pass criterion |
|---|---|---|
| B-EMG-1 | MOSFET output ON, then power off / disconnect the controlling authority. | Output goes OFF on loss and does NOT restore without a fresh command. |
| B-EMG-2 | Reboot the MOSFET node with outputs previously ON. | All outputs start OFF. |
| B-EMG-3 | Assert emergency mid-show; two-step clear (CLEAR_REQUEST → CLEAR_CONFIRM, 12 s window); clear attempt while the button is still active. | Timeline stops; pixels all-white (or specified override); audio stops; MOSFET off; lamp in defined emergency state; clear blocked while button active (`BUTTON_ACTIVE` / `ERR:ESTOP_HELD`), works after release within 12 s. |
| B-EMG-4 | Assert emergency, reboot the P4. | Emergency state survives (F-02 NVS latch; healthy loop does not auto-clear); show cannot restart without a manual clear. Record the behaviour either way; a show must not restart silently out of an emergency. **Main (3f17752) still runs the old rules** (RAM-only latch, RESUME possible) — this test only means something on the branch candidate. |
| B-EMG-5 | Cut power to the P4 during a `.shdo` persist (between manifest and timeline writes). | Old production loads, or load fails cleanly with a visible indication — never a half-written production presented as good. |
| B-EMG-6 (REWORDED — see §6) | **Continuity / commissioning check, not a fail-safe test:** with the rig powered down, check continuity of the GPIO25 button circuit (press → closed / LOW; release → open / HIGH ≈ 3.3 V); press-test the button and confirm the latch asserts and holds after release; inspect connectors. Same check for the C3 node GPIO4 circuit. | Continuity confirmed and recorded; press → assert, release → stays latched; measured GPIO25 ≈ 3.3 V released / ≈ 0 V pressed. **This check does NOT prove fail-safety.** The residual risk — a cut wire reads healthy — must be written in the log entry. Requires Toby decision D-8 to adopt the rewording. |
| B-EMG-7 | Delete or corrupt `emergency.wav` on the P4, then assert emergency. | Emergency still signalled (light/state) without the audio file. Emergency lighting is independent of playback/audio files. |
| B-EMG-8 | Run a show, assert emergency while PAUSED. Clear. Try RESUME. | **RESUME stays refused after the clear until a fresh show is started** (Round 3 rule, F-03; `REJECTED:SHOW:EMERGENCY_INVALIDATED`). The Round 2 "clear-then-resume" rule is superseded. Note: the Director does not yet surface that refusal reason — record what the operator actually sees. |
| B-EMG-9 | Power off the safety-critical node path (MOSFET node) mid-show so a safety cue fails. | Show fails safe immediately (no retry, no 3-count wait). Distinct from the node-loss 3-abort escalation to ESTOP (repeated node-loss aborts) — test the two triggers separately. |
| B-EMG-10 | Trigger the pixel engine emergency-white path. | Full-bright white (255,255,255) ignoring saved brightness; effect commands rejected with `PIXEL:REJECTED:EMERGENCY_ACTIVE` while active; line OFF until P4 resync after clear. **Bench-only — no host test covers this.** |
| B-EMG-LATCH-1–6 | Latch suite on hardware (from WS1 report): assert → latch; release never clears; reboot/power-cycle preserves latch; healthy loop at boot does not clear a restored latch; two-stage Director clear works; new assertion cancels a pending clear. | Each item passes as specified. Corrupt-NVS behaviour is B-EMG-STORE-1, below. |
| B-EMG-LIGHT-1 | Assert emergency with no production loaded and no audio files present. | Emergency-white lighting (P4 GPIO23 show pixels, GPIO24 signage, Pixel nodes, Emergency Node GPIO2) renders bright white, independent of any `.shdo` file, loaded production, or audio asset. |
| B-EMG-STORE-1 | Assert/clear cycles with NVS inspection: check the latch store survives repeated assert/clear cycles; if a corrupt record can be induced, confirm the `store-fault` flag appears. | Latch persists across cycles; a corrupt record fails open to RAM-only behaviour **with the fault flagged** (`ESTOP:LATCH:CLEAR(store-fault)` + console warning). Record that the flag is console/STATUS-only — it is not surfaced on the Director UI. |
| B-EMG-NO-2 | Confirm the GPIO25 wiring is the momentary NO push button (press → LOW/assert, release → HIGH/healthy, latch holds); record button type in the parts register. | **Already answered** (Toby 2026-12-07 23:47; F-01 adapted to momentary, NC-loop flip correctly not applied). This item is a confirmation + record, not a rewire gate. No rewire needed. |

**Also observe and log (not pass/fail on their own):** Director refuses timeline upload / show run while emergency-locked; Comms fan-out reaches Audio, Lamp, all Pixel, all MOSFET nodes; Emergency Node re-asserts on reconnect while still pressed and never clears the P4 latch; Comms reboot window (P4 keeps running, GPIO25 stays functional, Director shows COMMS RESTARTING / RECONNECTING). **Known gap to record, not to hide:** Comms does not (as far as verified) suppress non-emergency traffic during an emergency, and the `handleRun()` PAUSED-resume path does not consult the invalidation flag directly (relies on `onEmergencyCleared()` having forced IDLE).

**Pass criteria for the phase:** every item above passes (B-EMG-6 in its reworded form, once D-8 is adopted). A single FAIL stops the phase — fix, reflash, re-run from Phase 0, and log the new build.
**Log:** per item: `FW:` + commit, time of assert/clear, observed output state per node (MOSFET metered OFF, audio silent, pixels white), Director display, and the bench-log entry. A test with no log entry is not a pass.

---

## 3. Phase 2 — Cue / audio / lighting

**What it proves:** cues reach the right nodes exactly once, in order, on time; audio plays (and fails visibly when it cannot); lighting renders as authored. Run only after Phase 1 passes.

### 3.1 Cue delivery and timing

| Item | Do | Pass criterion |
|---|---|---|
| B-CUE-1 | One indexed upload on the candidate, logging Director `sent` (= `timeline.cueTotal()`), the show-file hash on the Director SD, P4 `ACK:SHOW:TL:E` count+hash, and the P4 SD/production hash. | Counters agree; the fingerprint in the ACK matches the staged timeline's content. **Compare the same artifacts** — do not compare an authored `.shdo` cue count against a compiled-command count. This settles SUS-01 (336-vs-346), most likely counting different artifacts (pixel-clip expansion +10 fits arithmetically). |
| B-CUE-2 (injected failure) | Interrupt ESP-NOW mid-show for 5 s, then restore. | No cue fires twice; no cue fires late out of sequence; show pauses cleanly or resyncs to the show clock — never silently continues offset. |
| B-CUE-3 | Send a `PLAY` to a powered-off Audio Node. | A bounded PENDING that clears with a visible failure, not a hang. |
| B-CUE-4 (injected failure) | Deliberately replay a `PLAY` cue (same sequence number). | Cue executes exactly once; duplicate re-sends its ACK without re-executing. |
| B-CUE-5 | Run `audio-dual-pixel-bench.shdo`; measure whether the Emergency line starts 200 ms after the Audio line. | ~200 ms (measured, not assumed). |
| B-CUE-6 (injected failure) | Fail a Studio RAM deploy mid-list (kill the S3 HTTP mid-upload), then press START. | Old timeline either does not run, or runs with a clear load-failed indication — never a silent stale show. |
| B-CUE-7 | Load a large timeline with a slow P4 (SD scan); watch the 2 s ACK timeout. | Operator sees UNVERIFIED rather than a false success; P4's eventual completion is reported. |
| B-CUE-8 | Run a show with the Pixel node powered off. | Show continues (decorative); missing pixel receipt logged, never aborts the show. |
| B-CUE-9 | Audio Node powered off at start, then failing mid-show. | Show refuses to start with the Audio Node offline; mid-show failure triggers a controlled show stop, not silence. |
| B-CUE-10 | Upload the same timeline twice from the Director. | Cue count unchanged — duplicate staged cues not appended. |
| B-CUE-11 | Deploy two productions with the same cue count but different commands; compare the `TL:END` ACKs. | ACKs differ (content fingerprint). **Note:** legacy `ACK:SHOW:TL:END` is count-only (L01 open); settle on the indexed path at bench time. |

### 3.2 Audio

| Item | Do | Pass criterion |
|---|---|---|
| B-AUD-1 | Power off the Audio Node, start each supplied production. | Show refuses to start (or stops immediately with a visible reason) — never runs in silence. |
| B-AUD-2 / B-AUD-8 | Pause mid-show during audio playback, wait 10 s, resume. | Audio freezes on pause; on resume it continues from the frozen point (not wall-clock). **Known partial:** WS2 node protocol wiring is blocked on the Round 2 rebase (engines exist, unwired) — run to confirm the gap, not to pass, until the wiring lands. |
| B-AUD-3 | Listen to one `bench_sync.wav` loop restart; repeat for MP3 if MP3 is to be supported. | WAV gap as designed; MP3 gap measured and recorded (SUS-03 — MP3 loop is a full decoder restart, no gap silence queued). **WAV-only authoring stands until MP3 is physically verified.** |
| B-AUD-4 | Deploy a show naming an audio file absent from the Audio Node SD and start it; also present a corrupt/truncated WAV. | Missing file discovered before showtime (deploy-time validation) or fails visibly at showtime (`FAILED:FILE_NOT_FOUND`) — never silent. Corrupt-file behaviour recorded (no corrupt-file guard was found in the code lines read). |
| B-AUD-5 | Loop an MP3 file on the Audio Node and listen at the loop point; repeat for WAV. Two overlapping audio clips: the first clip's STOP must not silence the second. | WAV loop restart gap as designed; MP3 loop gap measured and recorded. Per-clip STOP behaves correctly. |
| B-AUD-6 | (a) Volume: author a clip with volume 101 and play it. (b) Routing: run a real show file and confirm P4 onboard ambience vs Audio Node foreground SFX routing, incl. the #103 explicit `p4-ambience` binding case. | (a) Volume refused or clamped as specified, not silently played at 100. (b) Ambience plays through P4 onboard audio; foreground SFX through the Audio Node; the explicit `p4-ambience` clip is bound and plays (not dropped). **ID collision warning:** B-AUD-6 is used for both the Round 2 volume test and the handover routing test — record both under their source-file wording, do not merge them. |
| B-AUD-7 | Measure a full Audio Node inventory at 1 file/page, 15 s poll. | Duration recorded; fast enough for showtime use. |

### 3.3 Lighting / physical effects

| Item | Do | Pass criterion |
|---|---|---|
| B-LGT-1 | Pause mid-show during a MOSFET fade and a pixel chase; then `SHOW:STARTAT` to a mid-show point. | Fade and chase freeze on pause and resume from frozen show time; STARTAT reconstructs earlier latched lighting. **WS2 wiring blocker applies (see B-AUD-2).** |
| B-LGT-2 | Retimed lamp sequence (IGNITE @15000, UNSTABLE ≥17000, FLARE ≥18000, EXTINGUISH ≥19000). | UNSTABLE and FLARE both visible at the right times. **Blocked:** H16 open — the all-nodes lamp sequence is still mistimed in the file (UNSTABLE @16000 lost). |
| B-LGT-3 | Time Machine lamp: FLARE @172000 visible, back to BURNING after 900 ms; EXTINGUISH @178000 ends the lamp. | As specified. Blocked on M21 (Time Machine files). |
| B-LGT-4 | Bench-observe BREATHE, RAINBOW, CHASE, SOLID on each pixel line, and an unknown effect token (`FX:FOO`). | Each renders as named; unknown token refused visibly, not rendered as something else. |
| B-LGT-5 | 17 sequential non-overlapping pixel clips on one device. | All 17 run (slot reuse works). |
| B-LGT-6 | Two clips on "L1" and "L2" of the same output with overlapping ranges. | Behaviour matches the (now honest) line model — no silent double-drive of one strip. |
| B-LGT-7 | Set pixel global brightness (e.g. 128), run a show, then a second show with no global-brightness cue. | Second show not silently dimmed; `/api/lighting` reports live brightness and Studio shows it; reset command restores 255. |
| B-LGT-8 | Commission a 3-pixel line (`PIXEL:COUNT:3`); count lit pixels. | Exactly 3 lit (M29 — the 10-pixel floor is for uncommissioned lines only; a commissioned 1–9 count is honoured as-is). Directly tests the Session 2 M29 fix. |
| B-LGT-9 | Fire effect on a 512 px C3 line; time a full frame. | Full Fire frame at 512 px fits the 20 ms gate (SUS-12 — measure it, don't assume it). |
| B-LGT-10 | 2 s `FADE_IN` with a 60 s duration. | Reaches full brightness at ~2 s and holds for the remaining 58 s (M31 — independent fade time). Code gap open (M31 unresolved). |
| B-LGT-11 | Lamp clip with non-default speed/intensity/randomness (`SPD=`/`INT=`/`RAND=`). | Speed, intensity and randomness visibly change the flame (M34). Code gap open (M34 unresolved). |
| B-LGT-12 | Pause mid-show with the lamp burning, wait, resume. | **Known gap:** flame phase jumps on resume (H24 remote half) — record what you see; known partial, not a pass. (WS2 claims the fix in code only — bench decides.) |
| B-LGT-13 | Send `IGNITE` to the C3 lamp node as the first lamp cue of a show. | Flame starts. |

**Log:** per item: cue log / ACK counts, observed-vs-expected timing (with measured numbers, not "looked right"), audio heard or not heard per clip, pixel counts actually lit, and the `FW:` + commit.

---

## 4. Phase 3 — Repeatability (B-REP-1–7)

**What it proves:** a show can be run again — and again, with interruptions — without stale state leaking between runs. This is where the historical record is thinnest: no production has a logged second run.

| Item | Do | Pass criterion |
|---|---|---|
| B-REP-1 | Run Time Machine twice back-to-back with no intervening load. | Second run identical — no stale LOOP audio, held pixels, or latched MOSFET state. Blocked on M21 for Time Machine; run on another supplied production if Time Machine is blocked, and say so. |
| B-REP-2 | Press STOP mid-show; list every output still running. Repeat after `SHOW:STARTAT`. | Nothing keeps running after STOP (other than defined emergency/lamp states). |
| B-REP-3 | Load a different production after a show without power-cycling. | No old-show output persists into the new production. |
| B-REP-4 / B-M08-1 | Power-cycle the Audio Node mid-show; observe reconnection, whether cues fired during the outage are gone, and whether a still-LOOPING track is reconciled. | P4 warns loudly about stale playback on reconnect; cues fired during the outage are gone, not replayed; the reconcile handshake (snapshot/resync, `docs/node-reconciliation-protocol.md`) works as specified. **Do not claim M08 fixed until node-side code compiles and this test passes** — today the P4 flags stale playback but does not auto-stop it, and the full handshake is spec only (Round 2 rebase blocker). |
| B-REP-5 | For every file named by the four productions, confirm it is on the correct SD card, in 16-bit PCM WAV at an accepted rate, and measure its real length against the authored `durationMs`. | Every file present and in format; every measured length recorded. Any mismatch is written down — this is the M21 evidence. **BLOCKED until Toby supplies the 11 real Time Machine files (M21). Nothing fabricated.** |
| B-REP-6 | Set every Time Machine audio `durationMs` to its measured file length (or document the intended cut/gap per cue). | Windows match measured lengths, or each intended cut/gap is documented per cue. **BLOCKED (M21).** |
| B-REP-7 | Same show 3 times in a row with comms interruptions (B-CUE-2) in the middle run. | Runs 1 and 3 identical; run 2 recovers cleanly without stale state carrying into the next run. |

**Log:** full run logs for each repetition (LOAD → START → COMPLETE), output-state inventory after each STOP, and the reconnect observation for B-REP-4/B-M08-1.

---

## 5. Phase 4 — Integrated show

**What it proves:** the whole system together, end to end, on a real production — the only phase that can speak to "one complete reliable repeatable performance". This phase is not a substitute for Phases 1–3; it is the check that the parts compose.

- **B-CUE-1** (SUS-01, 336-vs-346): the integrated-show run must log Director `sent`, show-file hash, P4 ACK count+hash, and P4 SD/production hash for the same artifacts (§3.1). The discrepancy is settled by this bench log, not by more code reading.
- **B-CUE-2 / B-CUE-4** (injected failures): ESP-NOW interruption and duplicate-PLAY replay, run inside a full show (§3.1).
- **B-AUD-1**: Audio Node offline → show refuses to start, inside the integrated run (§3.2).
- **B-REP-5 / B-REP-6**: audio inventory and durations for the production being run (§4) — blocked on M21 for Time Machine.
- **B-0-3** (clean full run, no interruptions) is the Phase 4 acceptance run for the chosen production; B-REP-1/B-REP-7 (repeated runs) are its repeatability proof.

**Choice of production:** Time Machine is the target production, but it is blocked on M21 (11 files) and `compileAmbience`. If those are not in hand, run Phase 4 on the best available supplied production and record explicitly that Time Machine verification is still outstanding. Do not substitute another production's pass for Time Machine's.

**Pass criteria:** one clean full run (B-0-3) + B-CUE-1 counters agreeing + B-CUE-2/4 + B-AUD-1 passing in-show + B-REP-5/6 evidence for that production's files.
**Log:** the complete LOAD → START → COMPLETE log for the integrated run, with `FW:` + commit per device, cue-by-cue where the production has an expected cue-time table, and timing measurements (not impressions) for B-CUE-5 / B-AUD-3 where they apply.

---

## 6. Phase 5 — S3 / Studio + OTA (B-S3-1/2/3, B-OTA-1)

**What it proves:** the Studio the operator actually uses is the current build, and OTA cannot hurt a running show. This phase runs last because it depends on the S3 reflash (§0.1, criterion 3) and because OTA must never be exercised against a show that has not already passed Phases 1–4.

| Item | Do | Pass criterion |
|---|---|---|
| B-S3-1 | After reflash, open the S3 Studio and check `GET /api/comms`. | `webuiBuild` is the bundle actually flashed: **`2b4c04cc9e3c`, 44 assets** (from website `618971d`). Record `assetCount` and `assetBytes`. (The checklist's `caf96e6b4016` / `7b7a9c1e5512` / "54 assets" figures are stale — see §7 corrections.) |
| B-S3-2 | Author and RAM-deploy a production from the S3 Studio (not the website). | Deploy succeeds from the S3 Studio; ambience clips deploy (H10 deploy half). **Blocked in part:** needs `compileAmbience` (Round 2 rebase) for Time Machine's ambience. |
| B-S3-3 | Compare the S3 Studio against the website Studio for the same production. | No unexplained difference. The intended overlay divergence is now 1 file (`js/audio_browser.js`, WS6 convergence) — the checklist's 4-file allow-list predates that; confirm the current intended set at bench time and record it. |
| B-OTA-1 | Attempt a Comms OTA update while a show is running, and while emergency is active. | The update is **refused + logged** in both cases (Comms apply-path entry gate: `commsOtaRequestApply()` + `showduino_comms_ota_reject_reason()`; download loop aborts mid-stream on emergency). **This is a test of the entry gate only.** OTA is still unsafe on untrusted networks — TLS unverified (`client.setInsecure()`, `CommsOta.cpp:345`), no manifest authentication, no signed manifest, shared apply stub uncalled. Do not use OTA live until those are fixed. The ChatGPT branch disables remote OTA apply for the bench candidate — a third posture to reconcile before any live OTA use. |

**Also:** B-STOMP-1 — bench-confirm STOMP V0.1.0 behaviour on the STOMP node (boot, OLED, all 4 NeoPixels, status pixel, footswitches A/B/C, simultaneous switches, no repeat presses when held). **This is a first verification, not a re-verification:** the "V0.1.0 was bench-verified" claim has no dated record, revision, or log anywhere searched — only the checklist's own parenthetical. STOMP V0.2.0 has no code in main and is out of the release candidate until host-tested and bench-tested on its own; it does not gate February readiness.

**Log:** `GET /api/comms` output verbatim, deploy result from the S3 Studio, OTA refusal log lines, STOMP observations per item.

---

## 7. Corrections to the handover bench checklist

The handover checklist (`handover-docs/BENCH_TEST_CHECKLIST.md`, 2026-12-07) is the working bench document, but the following rows are stale or wrong. **Apply these corrections before benching; do not bench from the uncorrected text.**

| # | Checklist as printed | Correction (this audit) |
|---|---|---|
| **B-EMG-NC-2** (§1, gate "FIRST, before any WS1 flash") | "Confirm the GPIO25 wiring is a normally-closed loop … If it is a momentary NO button, replace it first — WS1 firmware + NO button = permanent emergency." | **Answered, not a gate.** Installed wiring is a momentary NO push button (Toby 2026-12-07 23:47); WS1's NC-loop change was correctly **not** applied; F-01 was adapted to momentary. The printed gate would demand replacing correct wiring. Reword to B-EMG-NO-2 (§2.2): confirm momentary NO (press → LOW/assert, release → HIGH/healthy, latch holds) and record button type in the parts register. |
| **B-EMG-6** (§2.1 + §1 note) | "Cut the C3 emergency button wire. Cut wire treated as asserted (fail-safe)" (+ "the wiring model is now the NC loop, not momentary active-LOW — confirm NC first"). | **Cannot pass as written — test defect, not a code defect.** On the confirmed momentary wiring a cut wire floats HIGH = healthy. Reword to the continuity/commissioning check in §2.2 (Toby decision D-8). The rewording must state the residual risk explicitly (cut wire reads healthy; no runtime detection) — do not present it as fail-safe proof. Do not downgrade a safety criterion to make a test pass; this rewording is legitimate only because the criterion itself is false for the installed wiring. Note the ambiguity: "C3 emergency button wire" conflates the P4 GPIO25 circuit and the C3 GPIO4 circuit — check both, separately. |
| **B-OTA-1** (§1) | "No in-code block exists today (`CommsOta.cpp:369` goes straight to `Update.begin`). The update must be refused + logged; until the fix lands, this test is expected to FAIL." | **Stale.** The Comms apply path **does** gate (verified 9 Dec, refresh §4): `commsOtaRequestApply()` calls `showduino_comms_ota_reject_reason()` with show-running, emergency-active, maintenance-observed and P4-alive, and refuses before any download; the download loop aborts mid-stream on emergency. B-OTA-1 can now run against the entry gate and is expected to **pass the gate**. The shared stub `showduino_update_apply_allowed()` is still uncalled, and TLS/auth/signature are still open — OTA remains unsafe on untrusted networks. |
| **B-S3-1** (§0 + §1 + §2.6) | Bundle `caf96e6b4016` (Round 2) / WS6 `7b7a9c1e5512` (52 assets); "54 assets (Round 2)". | **Stale SHAs and counts.** Current regenerated bundle is **`2b4c04cc9e3c`, 44 assets**, from website `618971d` (firmware clone `last-build.json`, built 2026-12-08T00:09:41Z). Main's bundle is `1f712faafdda`, 47 assets (regen `3f17752`, timestamp-only). The device has none of them — reflash outstanding. Confirm via `GET /api/comms` against the bundle actually flashed. |
| **"Integration candidate" (§0)** | "Bench the integration candidate assembled per `INTEGRATION_REGISTER.md` §4 (HIGHs PRs merged → Round 2 rebased → Round 3 integrated)." | **That candidate does not exist yet.** The Round 2 rebase has not been done, so HIGHs-merged → rebased → integrated is not a real build. **Bench on the current integration branches instead** (firmware `muse/dev-integration-2026-12-07` @ `b846e95`; website `muse/dev-studio-integration-2026-12-07` @ `618971d`) **and record exactly which branch/commit was flashed per device.** Do not cite results against a candidate that was never built. |
| **B-AUD-6 (ID collision)** | Same ID used for the Round 2 volume test (§2.3) and the handover routing test (§1). | Record both under their source-file wording (§3.2). Do not merge them into one result. |
| **B-STOMP-1 premise** (§1) | "(V0.1.0 was bench-confirmed before; re-verify on the integration candidate…)" | **Unverified premise.** No dated record, revision, or log for V0.1.0 was found anywhere searched. Treat B-STOMP-1 as a first verification (§6). |
| **B-EMG-8 wording** (§2.1) | Round 2 wording allowed clear-then-resume for a running show. | Superseded by the Round 3 rule: RESUME refused after any emergency; new START required (F-03). The checklist's own note already says this — bench to the Round 3 rule. |

**Also stale in the wider doc set (do not bench from these):** `docs/comms-ota.md:108` ("P4 GPIO25 hardwired NC") is false; `Showduino_Manual.docx` describes relay/DMX hardware and an "Auto Resume Last Show" setting that do not exist and are forbidden; `docs/emergency-node.md:46` ("no reboot may clear P4 emergency") is true only on the branch, false on main; the user manual / quick-start "run/resume after review" wording describes the pre-Round-3 rule. The unmerged branch `docs/gpio25-wiring-2026-12-08` may fix `comms-ota.md` — not verified whether it touches that file.

---

## 8. Hardware evidence register (condensed — R-01..R-09) and missing records

### 8.1 What exists — and what it does NOT validate

**No bench test has ever passed anywhere in this programme. Nothing below is a signed pass, and none of it validates the current integration branches or main** (no revision/commit recorded for any of it).

| # | What | When | Result | Validates current branches? |
|---|---|---|---|---|
| R-01 | First combined audio/visual playback | 29 Oct 2026 | Achieved (owner-reported milestone). "Some teething issues remain." | **No.** Milestone only; no cue-by-cue record, no revision, no repeat. |
| R-02 | Audio Node NeoPixels + P4 NeoPixels visible output (individual checks) | 27 Oct 2026 | Pass (owner confirmed in chat) — physical visual-output passes. | **No.** Individual checks only; explicitly do not infer combined normal/emergency acceptance from these. |
| R-03 | Audible dinosaur playback, "Both outputs selected" | ~27 Oct 2026 | Heard, but **audio stuttering still an open issue**; MP3 playback not yet passed. | **No.** Evidences an open audio defect, not a pass. |
| R-04 | 22-second full-node production (audio + pixels + lamp + MOSFET) | 2 Nov 2026 (owner report) | Owner-reported running. **NOT signed:** no LOAD → START → COMPLETE log, no timing/node-output record, no repeat; exact flashed hashes not recorded. | **No.** Single owner-reported run on an unrecorded build. |
| R-05 | Emergency clearance (after 31 Oct failure) | 2 Nov 2026 (owner report) | Owner reports clearance **fixed in the local flashed copy**. No revision, no log, no signed re-test. | **No.** Supersedes R-06 as the latest observation, not as acceptance. The 2 Nov "fix" (unknown local build) and the Dec F-02/F-03 code (unflashed branch) are different things — do not merge them. |
| R-06 | Emergency clearance + Director responsiveness during show / Cue Library testing | 31 Oct 2026 | **FAIL / BLOCKED (safety gate).** Emergency clearance failures + intermittent unresponsive Director. Instruction: do not mark Emergency/clear PASS, do not run with live hazardous loads, do not treat Director reset as an Emergency clear; isolated low-power outputs only after investigation. | **No** — and it is the only signed-style safety verdict in the record, and it is a fail. It must not be silently erased by the 2 Nov owner report. |
| R-07 | Audio Node bench fixes (firmware 0.4.4): Director layout/theme, SD inventory (nested WAVs, 63-char paths), GPIO5 status vs GPIO22 strip, emergency white on both outputs | Undated; firmware 0.4.4 named | **A bench acceptance list, not a result.** Steps 1–5 are instructions; **no ticked results in the doc.** | **No.** Criteria exist; no evidence they were run/passed. |
| R-08 | `test.wav` 4.000 s (stereo, 44,100 Hz, 16-bit); `bench_sync.wav` 4.000 s (mono, 16,000 Hz, 16-bit) | 4 Dec 2026 (Round 3 audio inventory) | Measured (Python `wave` + `ffprobe`), not bench playback. First-audio-test window corrected 22,000 → 4,000 ms. | **Partially reusable:** file lengths are facts about the repo files; they do **not** prove the files are on the Audio Node SD. |
| R-09 | Physical acceptance 1.0.0-rc.1 | 11 Sep 2026 | Found **no attached Showduino hardware** on the validation host. Every physical item BLOCKED / NOT RUN. | **No.** A null result, recorded honestly. |

**The correct sentence is:** "Showduino was hardware-tested in Oct–Nov 2026 on unrecorded local builds, with one safety-gate failure and owner-reported (unsigned) fixes; none of that evidence transfers to the current integration branches, which have never been compiled, flashed, or bench-tested."

### 8.2 Records that are missing — each is a bench item, not a code item

| Missing record | Why it matters | Bench item |
|---|---|---|
| Any signed LOAD → START → COMPLETE run of any production, with P4 `FW:` stamp + git commit per device | Repeatability is unproven; R-01/R-04 are single owner-reported runs | B-0-3, B-REP-1/2/3/7 |
| Any repeated performance (same show twice back-to-back, 3× with interruptions) | Stale LOOP audio / held pixels / latched MOSFET state across runs is unproven (M09, H05/H07) | B-REP-1, B-REP-7 |
| Audio/visual synchronisation measurement (cue timing vs audio; Emergency line 200 ms after Audio line) | 200 ms stagger asserted, never measured | B-CUE-5, B-AUD-3, B-REP-5 |
| Mid-show emergency assert → safe outputs → physical release → authorised clear → no-auto-resume, logged | The core safety acceptance; R-06 failed it, R-05 claims a fix with no log | B-EMG-3/4/8, B-EMG-LATCH-1–6 |
| Emergency latch surviving P4 reboot / power cycle (F-02) | The headline Round 3 safety feature; host-tested only | B-EMG-4, B-EMG-LATCH-1/2/3 |
| Cut-wire / continuity behaviour on the installed momentary wiring | The fail-safe gap (§2.1); needs the reworded commissioning check, not B-EMG-6 as written | Reworded B-EMG-6 (D-8), B-EMG-NO-2 (answered) |
| Node commissioning records (Pixel Node ID/name/count, MOSFET GPIO verification, Lamp, Emergency Node GPIO4) | Pixel checklist all unticked; MOSFET pin map "SOFTWARE DEFINED / HARDWARE UNVERIFIED", `SHOWDUINO_MOSFET_GPIO_VERIFIED` must stay 0; identifier NeoPixels unverified | Physical-test-checklist Pixel/MOSFET sections; B-LGT-8 (M29) |
| Audio Node SD-card contents: `test.wav`, `system-test.wav`, `bench_sync.wav` presence on the node SD | Repo presence ≠ SD presence (`test.wav`/`bench_sync.wav` "not confirmed on the Audio Node SD"; `system-test.wav` missing from the repo entirely) | B-AUD-1, B-REP-5 |
| 11 Time Machine Audio Node files + `machine.wav` / `whales.wav` (P4 ambience) | **M21 BLOCKED** — none in the repo; durations unverified; blocks B-REP-5/6 and any Time Machine verification | B-REP-5/6, M21 |
| MP3 loop-gap listen; WAV loop-restart gap listen | SUS-03 confirmed real (MP3 decoder restart, no gap silence queued); SUS-08 WAV gap unverified; WAV-only authoring stands until MP3 is physically verified | B-AUD-3/5/8 |
| Corrupt/truncated WAV behaviour on the Audio Node | No corrupt-file guard found in the code lines read; behaviour unrecorded | B-AUD-4 |
| STOMP V0.1.0 bench record (date, revision, log) | No record found; the claim rests on a single parenthetical | B-STOMP-1 |
| S3 Studio reflash confirmation (`GET /api/comms` `webuiBuild`) | Device still runs an old bundle; current bundle is `2b4c04cc9e3c` (44 assets, from website `618971d`); main's bundle is `1f712faafdda` (47 assets) | B-S3-1/2/3 |
| Comms OTA refusal during show/emergency (entry gate) | Now testable (refresh §4 correction); never bench-run | B-OTA-1 |
| Director 10× boot, Audio Node power-cycle 10×, Lamp join stability, Comms STA/channel behaviour | Radio/power-cycle blockers in the physical-test-checklist; all unticked; "Audio power-on vs Director remains a BLOCKER for tagging 1.0.0 until the 10× test passes" | Physical-test-checklist radio section |
| MOSFET output drop during Director-only reconnect (reported 2 Nov) | Needs targeted retest, incl. PR #58 paired P4/MOSFET fix for held outputs | Physical-test-checklist header; B-REP-4 / B-M08-1 |

**What is genuinely new verification vs re-verification:** everything in Phases 1–5 is new verification against the current branches — the historical record validates nothing current, so nothing in this plan is a re-verification of a passed test. The only partial exceptions are the *facts* (not passes) that carry forward: R-08 file lengths (repo files only), R-02 individual pixel lines lighting (does not transfer to the current build), and R-04/R-05 as the latest observations (not acceptance). Treat every bench item as NOT YET RUN until it is run on the recorded candidate and logged.

---

## 9. Node commissioning records required

Commissioning is a precondition for the phases that use each node. Record each item below in the bench log **before** the node's tests run; an uncommissioned node cannot produce a pass.

### 9.1 Pixel Node (C3)
- Flash identical C3 firmware; boot dark / NOT INITIALISED.
- Commission ID + name; record the assigned **node ID, name, and pixel count** per node.
- Segments persist across reboot; two-node independence (commissioning one does not disturb the other).
- 10× power-cycle join stability.
- **All unticked — NEEDS HARDWARE TEST.** (Physical-test-checklist Pixel section; B-LGT-8 for the M29 1–9 count rule.)

### 9.2 MOSFET Node
- Software pin map (OUT1–4 = GPIO 16/17/26/27; LED GPIO23) is **"SOFTWARE DEFINED / HARDWARE UNVERIFIED"** — `SHOWDUINO_MOSFET_GPIO_VERIFIED` must stay 0 until physical verification. Record the **GPIO map as unverified** until each output is metered.
- Verify per output: OFF at idle; glitch measurement on power-up; 25/50/75/100% + pulse/fade; active + reset → OFF; active + authority loss → OFF; emergency → OFF; clear → remains OFF.
- Identifier NeoPixels on the MOSFET node's **own GPIO25** (four WS2812, violet chase → dim status) — a different GPIO25 from the P4's; all 17 sub-checks unticked.
- **All unticked.**

### 9.3 Lamp Node
- C3 (7 × WS2812) and S3 variants exist in code; record which variant is fitted per lamp.
- Flame timing bench-check outstanding (SUS-12-adjacent); first-lamp-cue IGNITE (B-LGT-13) unrun.
- Record lamp join stability and the flame behaviour observed at IGNITE / UNSTABLE / FLARE / EXTINGUISH.

### 9.4 Emergency Node (C3)
- Firmware 0.3.2 (reconnect behaviour: discovery/heartbeat, assert frames to broadcast while Comms link stale, no reboot / latch clear / automatic rearm; OLED SEARCHING / LINK LOST; `STATUS radio=0` on stale link).
- **GPIO4 physical verification pending** — press the fitted button, confirm assert + local latch + Emergency White; confirm the node re-asserts on reconnect while still pressed and never clears the P4 latch.
- Hardware reconnection unverified: interrupt Comms, observe SEARCHING / LINK LOST, restore Comms, check LINK OK plus P4/Director online state; repeat with a latched node.

### 9.5 Audio Node
- Firmware 0.4.4 acceptance list exists (R-07) with **no recorded results** — run it as acceptance, don't cite it as passed: upload, check boot reports, SELECT ASSET paging, GPIO5 status-pixel test, emergency white + clear + reboot count preservation.
- **SD contents — record exactly what is on the node SD:** presence/absence of `test.wav`, `system-test.wav`, `bench_sync.wav` (repo presence ≠ SD presence; `system-test.wav` is missing from the repo entirely). SD inventory behaviour (nested WAVs, 63-char paths) is a fix description, not a passed test.
- M21: the 11 Time Machine Audio Node files + `machine.wav` / `whales.wav` are missing from the repo — record their absence; do not fabricate files or durations.

### 9.6 Snapshot the bench baseline first (register step 0)
Before Phase 0: board profiles, firmware checksums, rollback images and SD backups for all 8 targets (Director, P4, S3 Comms, Audio, Pixel, MOSFET, Lamp, Emergency). If a flash goes wrong, the rollback is the recovery — record where the rollback images live.

---

## 10. Stop rules

1. **No live-output performance until the emergency phase (Phase 1) is bench-verified.** Every B-EMG item (incl. reworded B-EMG-6 once D-8 is adopted), B-EMG-LATCH-1–6, B-EMG-LIGHT-1, and B-EMG-STORE-1 must pass, on the recorded candidate, with log entries. A single FAIL stops the phase; fix, reflash, re-run from Phase 0.
2. **No public performance until the full gate passes.** All B-EMG passing + B-CUE-2/4 + B-AUD-1 + B-REP-5/6 + S3 reflashed and confirmed (B-S3-1) + M21 audio files in hand with measured lengths (handover checklist §4 release gate). The gate is not close; it cannot be waived by a code review.
3. **Software testing is not safety certification.** Host tests (firmware 138 + 536 PASS re-run 2026-12-09; website 7/7 carried from Session 2) prove code behaviour under harnesses, not safety on hardware. Showduino's software emergency handling is distinct from independent, appropriately rated hardware safety systems; venue use needs a site-specific risk assessment and physical acceptance.
4. **Do not downgrade any safety acceptance criterion to make a test pass.** B-EMG-6's rewording is legitimate only because the criterion is false for the installed wiring, and the rewording must state the residual risk in plain words. The same applies to every other item: a test that cannot pass as written is a finding, not a wording problem, unless the criterion itself is factually wrong.
5. **A test with no log entry is not a pass.** Owner reports in chat, milestones, and "it worked when I tried it" do not count. If it is not in the bench log with the build recorded, it did not happen.
6. **Flashing main does not give the Round 3 safety behaviour.** Main (`3f17752`) still runs RAM-only latch and RESUME-after-emergency. Any bench result obtained on main must be labelled as such and must not be cited as evidence for F-02/F-03.
7. **Isolated low-power outputs only until the safety gate passes.** Do not run with live hazardous loads while any Phase 1 item is outstanding (per the R-06 instruction, still in force). Do not treat a Director reset as an Emergency clear.

---

## 11. Flashing sequence to reach bench

Record per-device firmware versions **before and after** every flash. If a device cannot report its version, record that fact — an unrecorded version is a gap, not an assumption.

1. **Record the "before" state.** For each of the 8 targets, record the currently flashed version: P4 `FW:` reply, Director version display, Comms `GET /api/comms` (`webuiBuild`, `assetCount`), and each node's boot/version report. Snapshot the baseline first (§9.6: board profiles, checksums, rollback images, SD backups).
2. **Comms S3** — flash the Comms firmware from the recorded branch/commit; confirm it boots and bridges.
3. **P4 Stage Engine** — flash from the recorded branch/commit; record the `FW:` build stamp (it carries the compile-time build stamp, e.g. `FW:<version> built <date> <time>`).
4. **Director S3** — flash from the recorded branch/commit; confirm the Director boots, joins, and shows the expected version.
5. **Nodes, Emergency first** — flash the Emergency Node **first among the nodes so the safety line is live before outputs are energised**, then Audio, Pixel, MOSFET, Lamp (in that order). Confirm each node joins and reports its version before moving to the next.
6. **S3 Studio bundle last** — flash bundle `2b4c04cc9e3c` (44 assets, from website `618971d`); confirm via `GET /api/comms` that `webuiBuild` matches the flashed bundle.
7. **Full version audit before any show is loaded.** Collect the `FW:` reply per device + `GET /api/comms` output, and record git commit + `FW:` stamp per device in the bench log. Only then load a production (Phase 0, B-0-2).
8. **If any flash fails or a version does not match the intended build:** stop, record the failure, restore from the rollback image if needed, and do not proceed to bench on a mixed-version rig. A mixed-version result is not attributable to the candidate.

**What is flashed, in one line:** firmware `muse/dev-integration-2026-12-07` @ `b846e95` + website `muse/dev-studio-integration-2026-12-07` @ `618971d` + S3 bundle `2b4c04cc9e3c` — unless a later decision (Round 2 rebase, latch authority D-7, Time Machine export D-2) changes the candidate, in which case record the new branch/commit/bundle and re-run from Phase 0.

---

## 12. Decisions this plan is waiting on (Toby)

| # | Decision | Effect on this plan |
|---|---|---|
| D-8 | B-EMG-6 rewording: cut-wire test becomes a continuity/commissioning check | Phase 1 cannot complete as written without it — B-EMG-6 cannot pass by design on the momentary wiring. |
| D-7 (latch authority) | F-02/F-03 (dev-integration) vs record-based latch (`chatgpt/release-integration-20261208`) vs WS1 NC version (reject) | Determines which latch implementation is flashed and bench-tested. |
| D-9 / D-10 | S3 reflash + bench in phase order (bundle `2b4c04cc9e3c`; emergency first) | Entry criterion 3 (§0.1); Phase 5. |
| D-1 | Cue cap: 512 or 2048? | A 513–2048-cue production passes the Director and is refused by the P4. Time Machine (392) is under both. Affects B-CUE-1 interpretation for large productions. |
| D-2 | Time Machine export route: slim `toShdo` vs persist-via-compact / RAM-only | Canonical export 55,816 B vs 49,152 B persist limit; plain-compact 45,920 B is the persistable route. Affects B-0-2/B-0-3 and Phase 4 for Time Machine. |
| D-3 (M21) | Supply the 11 real Time Machine audio files (+ `machine.wav` / `whales.wav`) | Blocks B-REP-5/6 and any Time Machine verification. Nothing fabricated. |
| D-7 (refresh) | Confirm the standing 23:48 GMT 7 Dec git/test approval still covers re-running host suites, or give fresh plain-words approval | Website host suites (7/7) are carried, not re-established, until re-run. |
| D-4 | Extend git/test approval to the Round 3 trees, or direct WS4/WS5 to be rebased into approved scope first | WS4/WS5 completion; affects the cue-policy / validator coverage behind Phases 2–4. |

---

*End of plan. Bench order is fixed: smoke → emergency → cue/audio/lighting → repeatability → integrated show → S3/Studio + OTA. Emergency first, always. A test with no log entry is not a pass.*

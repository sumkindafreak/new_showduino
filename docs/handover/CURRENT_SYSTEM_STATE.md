# Showduino — Current system state

> **10 December 2026 evidence update:** This document retains its historical 7–8 December snapshot and item-level findings. The three firmware build failures are superseded by verified passing CI; firmware PR #101 is merged and ten USB packages exist. See [verified build and bench readiness](BUILD_AND_BENCH_READINESS_2026-12-10.md) for exact commits, package provenance, current Studio status and remaining gates. Do not infer physical acceptance or closure of all audit items.

**Date:** 2026-12-07 (evening, ~23:10 GMT) · **Prepared by:** handover-documentation subagent, coordinator session `bff84f5f`, for Toby Brandon
**Status:** Handover documentation only. No firmware changes, no merges, no force-pushes, no deletes. Nothing in this file is bench-verified unless it says so.
**Evidence rule used throughout this handover set:** every claim carries its evidence (SHA, PR, file:line, or `UNKNOWN`). Code written is never presented as verified. Anything not recovered is marked `UNKNOWN`.

## 1. Repositories

| Repo | Role | Main HEAD (verified live 2026-12-07 ~23:10 GMT) | Branches |
|---|---|---|---|
| `sumkindafreak/new_showduino` | Firmware (P4 Stage Engine, Director, Comms, nodes, protocol, tools) | `c0c2ddff` — "Regenerate S3 Studio WebUI bundle", 7 Dec 2026 | 112 |
| `sumkindafreak/showduino.com` | Website + Studio web app | `06820c8f` — merge PR #100, 3 Dec 2026 | 90 |

Firmware lives in `new_showduino`; the Studio web app lives in `showduino.com`. Do not confuse the two. The S3 Studio overlay (`web/studio-v4-overlay/`) is embedded from the website repo into the firmware repo at bundle-regeneration time.

**No `handover/muse-december-2026` branch exists in either repo** (verified 2026-12-07). This handover is published on branch `muse/dev-handover-2026-12-07` in `new_showduino` only (see `DEVELOPMENT_HANDOVER.md`).

## 2. Release status

- **Release:** `new_showduino` v1.0.0-rc.1 (prerelease, 14 Sep 2026). Baseline for all further work: **1.0.0-rc.1**.
- **Verdict: NOT READY for a live show.** No bench test has ever passed (see `BENCH_TEST_CHECKLIST.md`; the existing `BENCH_CHECKLIST.md` in the review workspace is entirely unticked).
- **Target:** February 2027 (day/scope not established). The May 2027 public production (The Last Broadcast, The Bush Hotel) depends on this work — see `RELEASE_READINESS.md`.

## 3. What is in main — and what is not

### 3.1 In firmware main `c0c2ddff` (verified by reading a fresh clone, 2026-12-07)

- MOSFET fail-safe C02 present: `MosfetOutputEngine.cpp:120,125` (`AllOff("CONTROL_LOST")`, `AllOff("FRESH_GRANT")`).
- P4 emergency path present: GPIO25 momentary active-LOW (`BoardConfig.h:142-165`, `SHOWDUINO_ESTOP_ASSERTED_LEVEL LOW`); press latches, release never clears; emergency pixels before audio (`ShowduinoStageEngineP4.ino:431-432`); all-node emergency fan-out (`.ino:422-430`); two-stage Director clear (`EmergencyInput.h`); START/LOAD/PAUSE/RESUME refused while emergency active; STOP always works.
- Director ESP-NOW transport in main is a **single send with no retry** (`EspNowTransport.h:96-150`); the bounded-retry fix lives only on PR #97's branch.
- Indexed timeline transfer present with session IDs, per-cue hash chain, duplicate re-ACK, count+hash completion (`protocol/showduino_timeline_transfer.h`; `ShowduinoStageEngineP4.ino:918-990`).
- `handleTlBegin` refuses while RUNNING/PAUSED/EMERGENCY_STOP (M05 fixed in main); `handleLoadName` resets outputs (M07/H05 partly addressed in main).
- **Absent from main:** NVS emergency-latch persistence (F-02); emergency-invalidates-performance / RESUME-refused rule (F-03 — main still allows resume from `SHOW_STATE_EMERGENCY_STOP`, `ShowRuntimeOwner.h:419-445,506-525`); M08 node reconciliation (zero hits for `RECONCILE`); Round 2 headers `protocol/showduino_cue_dedup.h`, `protocol/showduino_cue_policy.h`, `protocol/showduino_show_clock.h`; STOMP (zero `stomp` hits anywhere in firmware/protocol/docs/tools); FastLED as default (`ShowduinoLedStrip.h:9-11` — legacy NeoPixel remains the default; only Director ambient pixels and the S3 Lamp engine opt in to FastLED).
- GPIO25 is **momentary active-LOW in main**, not the normally-closed loop decided in Round 3 WS1 (see F-01 in `KNOWN_ISSUES.md`). The NC-loop change is local-only.

### 3.2 In website main `06820c8f` (verified by reading a fresh clone, 2026-12-07)

- Studio core present: `js/studio-package.js` (`toShdo`/`fromShdo`/`validateShdo`), `js/studio-deploy.js` (`compileShdoForStage`, `TIMELINE_MAX_CUES = 512`, 63-char command limit), `js/studio-firmware-limits.js` (48 KiB file limit), `js/studio-projects.js` (5 MB import cap).
- **Absent from main:** lamp compiler (H09 — no `lamp` case; `lighting` → `lantern-node` only); ambience compiler (H10 — no `compileAmbience`; ambience audio fails `compileAudio`'s route check); `js/showduino-cue-policy.js`, `js/studio-validator.js`, `tools/shdo-validator/`; the #101 test files (`studio-lamp-authoring`, `studio-pixel-line`, `studio-ram-deploy-supplied-productions`, etc.).
- Known stale values on main: `CUES_PER_CLIP` mosfet 3 (firmware max is 2, L12); test bound `cmd.length <= 100` (firmware limit is 63, M14).
- Validate/deploy mismatch on main: `validateShdo` accepts `lamp`/`lighting`/`fx`/`log`/`test` clips, but `compileShdoForStage` rejects them.

## 4. Open pull requests (all open drafts, all authored by `sumkindafreak`)

### Firmware — `new_showduino`

| PR | Branch | Head | Contents | CI (verified live 2026-12-07) |
|---|---|---|---|---|
| #97 | `muse/audit-highs-firmware` | `125f9ad9` | 48 files; HIGHs firmware fixes (C01 retry, C02, C03, H02, H06, H12, H13, H18, H19, H24, C07, …) | 17 check runs, **16 success, 1 failure — `host-checks`** (failed 4 Dec 2026; harness choked parsing C++ retry syntax as JS). **Unstable — do not merge until green.** Lacks the 3 updated workflow files (403-blocked, see §5). PR body now carries the Round 3 correction that the H20 fix is NOT in the PR as pushed (verified live 2026-12-04). |
| #98 | `chatgpt/muse-director-retry-tests-20261207` | `89048351` | Test-only, 1 file, 1 commit: `tools/director-tests/test_timeline_delivery.cjs` (+11/−8) — repairs the Node-VM harness so #97's retry assertions can run | `host-checks` **SUCCESS** (run 47802265683, 2026-12-07 10:39). Must land into #97's branch, not main. |
| #99 | `chatgpt/pre-muse-integration-register-20261207` | `49a2e2c1` | Docs-only, 1 file, 1 commit: `docs/handover/PRE_MUSE_INTEGRATION_REGISTER_2026-12-07.md` (45 lines) | No check runs (docs-only). See `INTEGRATION_REGISTER.md` §1.4 for verified corrections (e.g. "browser CI pending" for #103 is now stale — browser passed 2026-12-07 13:06:54Z; "49 commits ahead" unverified-but-plausible; "seven workflows passed" does not match the current 17 check runs). |

### Website — `showduino.com`

| PR | Branch | Head | Contents | CI (verified live 2026-12-07) |
|---|---|---|---|---|
| #101 | `muse/audit-highs-website` | `03c060de` | 15 files; HIGHs Studio fixes + 3 new test files + 4 new `.shdo` fixtures | **8/8 success.** The 3 new tests are NOT wired into CI (that is what #102 does). |
| #102 | `chatgpt/muse-studio-regression-suite-20261207` | `7c561149` | Test-only, 1 file, 1 commit: `tests/studio-firmware-upload-policy.test.cjs` (+16) — wires 3 existing suites (lamp, pixel-line, supplied-productions) into the existing `validate-studio` job | **4/4 success** incl. `validate-studio` (run 47825517889). Must land into #101's branch, not main. Per-suite log lines confirming all three suites executed were **not re-read** — `UNKNOWN`, do not rely on it. |
| #103 | `chatgpt/explicit-p4-ambience-binding-20261207` | `b76c9624` | 2 files, 2 commits: `js/studio-package.js` (+4/−1), `tests/studio-shdo-v2.test.cjs` (+16) — explicit `p4-ambience` route + blank nodeId now derives binding `nodeId: 'p4-ambience'` | **8/8 success** incl. `validate-studio`, `browser`, `static-smoke`, `rls`, `community-api`. Assertion conflict: its `compileShdoForStage(implicitNodeDoc).ok === false` assertion is true on the HIGHs base but contradicts Round 2 behaviour (ambience compiles for RAM deploy there) — keep `ok === false` on this branch; flip at the Round 2 rebase. |

**Do NOT merge individually:** firmware #93, #94, #95, #87, #88, #90 (already in main via PR #96, merged 2026-12-03 — heads `0078ac26`, `d9646c77`, `6b71a07c` found in main history); website #99 (46 behind main, unverified) and #96 (215 behind). No merges to main without Toby's approval, in any case.

## 5. Workflow / CI gap (blocking compile proof)

- **3 of 4 manual workflow files still missing on GitHub main** (verified live 2026-12-07): `p4-stage-engine-build.yml` (H20 fix — dead ESP-IDF build with paths `stage-engine/esp32-p4/**` that never existed; main still has the dead 48-line version, blob `58aeee1c`), `embed-s3-studio.yml` (C07 drift check; main still 110-line version, blob `3b3a7fc0`, no drift check), `shdo-host-tests.yml` (main still 50-line version, blob `5f2884a5`, single-file trigger, stale pin `f8f9b925`).
- The 4th file, website `studio-validate.yml`, is **functionally covered by PR #102** once #102 merges (same 3 suites, existing job) — do NOT also apply the manual file (suites would run twice); the manual copy is also stale vs the Round 2 version.
- **The GitHub App cannot push workflow files (403, missing `workflows` permission, known since 2026-12-02).** One feature request already filed — do not re-file. Ready copies + instructions are in the local workspace at `~/workspace/showduino-review/round3/manual-workflow-files/` (`INSTRUCTIONS.md` + 4 files). Until the 3 firmware files land, there is **no CI proof that the P4 sketch compiles** on any integration branch.
- Alternative for H20 (not the same file): PR #92 proposes deleting the dead P4 workflow and relying on `active-arduino-builds.yml`, which already compiles the P4. Coordinator decision required; not decided here.
- Process note: website PR #97 was merged 2026-12-02 with 4 failing checks (`community-api`, `validate-studio`, `static-smoke`, `browser`). The #101/#102/#103 sequence must not repeat that — CI green before any branch is marked ready for review.

## 6. Round 3 state (local only — never pushed, never merged)

| Workstream | Branch / head | Reported outcome (worker-reported, NOT independently verified) |
|---|---|---|
| WS1 emergency | `muse/round3-emergency-firmware` @ `cdd4c1a` (base `dd53caa`) | COMPLETED (claimed): persistent NVS latch, NC loop, RESUME-refused rule, 682 PASS host suite (53 new latch checks). No bench. |
| WS2 H24 | `muse/round3-h24-firmware` @ `299d007` (base `dd53caa`) | COMPLETED (claimed): pause freeze, lamp phase continuity, MOSFET show-clock, 600 PASS. Audio resume code-verified only. Also fixed a real bug: duplicate `pixelEngineEmergency()` definitions made the C3 Pixel Node sketch uncompilable on the Round 2 branch. No bench. |
| WS3 M08 | `muse/round3-m08-firmware` @ `ef1cbf2` (base `dd53caa`) | PARTIAL: host handshake + 167-check suite (600 PASS claimed); **node-side replies uncompiled** (no Arduino toolchain); no bench. The `round2/integration-firmware` worktree is DIRTY (M08 files deleted there) — the committed branch `ef1cbf2` is the safe reference. |
| WS4 cue policy | website `muse/round3-policy-website` @ `e132350` (no new commits) | CANCELLED incomplete — no report. Partial uncommitted work only: `js/showduino-cue-policy.js` (+104/−8). |
| WS5 validator | website `muse/round3-validator-website` @ `e132350` (no new commits) | CANCELLED incomplete — no report. Partial uncommitted work only: 19 modified + 7 new files; validator NOT integrated into the six Studio paths. |
| WS6 Studio | website `muse/round3-studio-website` @ `0e707b4`; firmware `muse/round3-studio-firmware` @ `39186eb` | COMPLETED (claimed): overlay 4→1 file (`js/audio_browser.js`), bundle build `7b7a9c1e5512` (52 assets), 48/48 website + 599 firmware PASS claimed. New finding: Time Machine Studio Export file 69,403 B exceeds the 48 KiB persist limit; plain-compact file 45,920 B fits. |
| WS7 docs/GitHub | — | Docs audit: 16 contradictions/gaps (3 HIGH, 8 MEDIUM, 5 LOW) — findings only, no repo docs edited. No `ROUND3_REPORT.md`, no release candidate manifest, no February release gate. Tracker and bench checklist NOT updated by Round 3. |

Round 2 integration branches (local only): firmware `dd53caa`, website `e132350`. Main is behind `dd53caa` on cue policy/dedup/show-clock. The S3 device has **neither** bundle: Round 2 `caf96e6b4016` nor WS6 `7b7a9c1e5512` — reflash outstanding.

## 7. Inviolable rules (do not weaken)

- Emergency latch persists across reboots/power cycles; healthy loop does NOT auto-clear; clearing needs healthy loop + two-stage Director confirmation; any emergency invalidates the performance; RESUME refused after emergency; new START required; emergency lighting independent of playback/audio files; emergency signage never decorative.
- **FastLED is mandatory** for addressable LEDs going forward (decision; not yet in force in main — see §3.1).
- **WAV-only production authoring** until MP3 is physically verified (SUS-03 MP3 loop gap confirmed real, unfixed).
- **M21 BLOCKED** on Toby's real Time Machine audio files — never fabricate them.
- No merges to main without Toby's approval. No force-pushes, no deletes.

## 8. What this document does not claim

- No bench test has passed anywhere; nothing here is hardware-verified.
- Fix markers spot-checked on later local branches (see `AUDIT_TRACKER.md` §0) are not item-by-item verification.
- "49 commits ahead" for PR #97 (PR #99's claim) is unverified-but-plausible (list tools cap at 30 results); "6 behind" is verified.
- PR #102's claim that CI logs confirm all three suites executed was not re-verified (log lines not re-read).

## Sources

- `~/workspace/showduino-review/AUDIT_RECONCILIATION_2026-12-07.md`
- `~/workspace/showduino-review/INTEGRATION_REGISTER_WORKING.md`
- `~/workspace/showduino-dev/IMPLEMENTATION_FIRMWARE_2026-12-07.md` (fresh clone, main `c0c2ddff`)
- `~/workspace/showduino-dev/IMPLEMENTATION_STUDIO_2026-12-07.md` (fresh clone, main `06820c8f`)
- Live GitHub reads via the GitHub connector, 2026-12-07 ~23:00–23:10 GMT (PRs, check runs, workflow blobs on main).

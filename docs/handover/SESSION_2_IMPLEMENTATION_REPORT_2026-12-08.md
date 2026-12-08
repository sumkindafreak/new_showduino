# Showduino — Session 2 implementation report (follow-on coordinator)

**Date:** 2026-12-07 23:49 – 2026-12-08 00:11 GMT · **Coordinator session:** `1939bceb`
**Authority:** Toby's plain-words approval, 23:48 GMT 7 Dec 2026 — run git and node-test/build actions on the cloned Showduino repos in `~/workspace/showduino-dev/` (new_showduino and showduino.com), understanding that processing that content can run code from the repository (git hooks, test scripts). Scope: LOCAL clones only.
**Target:** February 2027 release. **Verdict: NOT READY for a live show** (unchanged).

## 0. Execution-risk notices during this session

Three notices were raised (one on the coordinator's read of `IMPLEMENTATION_STUDIO_2026-12-07.md`, one on the firmware worker's read, one on the `git fetch` in F-04). Work proceeded under Toby's 23:48 approval, which covers exactly this scope. No git commands were run outside `~/workspace/showduino-dev/`. One scope consequence: the WS4/WS5 worker declined to run test suites in the Round 3 trees (`~/workspace/showduino-review/round3/`), which are OUTSIDE the approved scope — running those needs an extended approval covering the Round 3 trees, or the work rebased into approved scope first.

## 1. What was applied

### Firmware — branch `muse/dev-integration-2026-12-07` (local only, never pushed)
Base main `c0c2ddff`. 7 commits ahead, tree clean. HEAD `b846e95`.

| Commit | Step | Contents |
|---|---|---|
| `568d65f` | F-01 (adapted) | GPIO25 pinned as momentary NO push button in `BoardConfig.h` (comment: installed wiring confirmed by Toby 2026-12-07; do NOT change to NC loop without rewiring + bench gate). WS1's NC-loop flip and NC wording NOT applied anywhere. |
| `6714f86` | F-02 | Persistent NVS emergency latch (WS1 port: `protocol/showduino_emergency_latch.h`, `src/EmergencyLatchStore.h/.cpp`, doc). Adapted to momentary input (latch store/helper are polarity-parameterised; wording adapted: released HIGH = healthy, pressed LOW = asserts). Restore at boot, set on every `triggerEmergency()`, clear only in `applyEmergencyClear()` after two-stage Director confirmation. |
| `1d07a86` | F-03 | Emergency invalidates performance; RESUME refused (WS1 port): `emergencyInvalidatedPerformance` + accessor, set on ESTOP interrupting RUNNING/PAUSED, refuse RESUME until fresh START/STOP; `onEmergencyCleared()` target is safe IDLE (or SHOW_LOADED). Plus M09 `tlLoadFailed`/`tlLoadFailReason`/`tlLoadCueRejected`, `nodeLossAbortCount` + `kNodeLossEstopAfterAborts = 3`, `decorativeReportedMask`. One misapplied edit during this step (landed in `failActiveShow()` instead of `handleStop()`) was reverted and applied correctly. |
| `29426f0` | F-04 | Director ESP-NOW bounded retry from PR #97 + #98 harness repair (`EspNowTransport.h` retry loop, `test_timeline_delivery.cjs`). |
| — | WS1 remainder | No commit: nothing portable; `pause-resume-protocol.md` absent from main, rest is NC-loop wording. |
| `b0e1ec8` | WS2 (H24) | Pause/resume **engine layer**: audio-node pixel freeze, lamp flame-phase continuity (C3+S3), MOSFET show-clock re-anchor. Node protocol wiring BLOCKED on the Round 2 rebase (main has no `showduino_show_clock.h`, no `SHOW:PAUSE` handling, no `PIXEL:SHOW` broadcasts). |
| `f15414f` | WS3 (M08) | **Spec doc only** — `docs/node-reconciliation-protocol.md`. Code BLOCKED on the Round 2 rebase (see §3). |
| `b846e95` | WS6 | Overlay convergence (4 files → 1 `js/audio_browser.js`), AUD-M29 pixel counts, first-audio-test duration fix, S3 bundle **regenerated, never merged**: build `2b4c04cc9e3c` from website `618971d`, 44 assets (was 47). Verified by gunzipping `/studio/js/api.js` (byte-identical to overlay, `AUDIO:NODE:` present) and `/studio/js/audio_browser.js`. |

### Website — branch `muse/dev-studio-integration-2026-12-07` (local only, never pushed)
Base main `06820c8f`. HEAD `618971dc9549a96ef008f979befc40064ab15ac8`, tree clean.

| Commit | Step | Contents |
|---|---|---|
| `be16c9d` | Merge #101 | Clean merge, no conflicts. 15 files, +4469/−33 (HIGHs Studio fixes; incl. `compileLamp`). |
| `cea668e` | Merge #102 | Clean merge. 1 file, `tests/studio-firmware-upload-policy.test.cjs` +16 (wires the 3 regression suites). |
| `e70ebd5` | Merge #103 | Clean merge, no conflict. `js/studio-package.js` +4/−1 (explicit `p4-ambience` binding), `tests/studio-shdo-v2.test.cjs` +16. `ok === false` assertion NOT flipped (true on this base; flip deferred to Round 2 rebase). |
| `582914c` | Small safe fixes | M14: `tests/studio-shdo-v2.test.cjs:92` `<= 100` → `<= 63`. L12: `js/studio-firmware-limits.js:44` mosfet `CUES_PER_CLIP` 3 → 2. |
| `618971d` | Export oversize guard | `exportCurrentProject`: a `fileBytes` problem now throws `sizeProblem.detail` instead of warning-and-downloading. Plus new test `tests/studio-export-oversize-guard.test.cjs`. Manual `studio-validate.yml` NOT applied (verified: `git diff main...HEAD -- .github/workflows/` empty). |

Local git identity used for these commits (local-repo-only): `Muse Showduino Dev <muse-dev@showduino.local>` — no global config touched. The guard test initially hung (autosave `setInterval` keeps node alive); fixed with `process.exit(0)` at the end of the test file.

## 2. Test results (exact commands, independently re-run by the coordinator)

### Firmware (from `~/workspace/showduino-dev/new_showduino`, branch `muse/dev-integration-2026-12-07`)
- `bash tools/director-tests/run_tests.sh` → **exit 0, ALL PASS** (138 PASS lines). Re-run by coordinator: exit 0.
- `bash tools/production-tests/run_tests.sh` → **exit 0, 536 PASS lines**, zero FAIL lines. Progression: 371 (F-01) → 424 (F-02, incl. latch suite 53 passed/0 failed) → 527 (F-03, F-04) → 528 (WS2, incl. new pixel-engine pause test) → 528 (WS3) → 536 (WS6, +8 boot-count checks). Re-run by coordinator: exit 0, 536 PASS lines, latch suite 53 passed/0 failed.
- `node tools/director-tests/test_timeline_delivery.cjs` (F-04) → exit 0: "Passed: 177-cue delivery, bounded SDK retries, callback failures/timeouts, busy serialization, uptime wrap and verified-show run gates".
- `bash tools/lamp-node-tests/run_pause_tests.sh` (WS2) → exit 0: S3 legacy + S3 FastLED + C3 all PASS.
- `python3 tools/mosfet-recovery-tests/run_tests.py` (WS2) → exit 0. `python3 tools/lamp-node-tests/run_backend_tests.py` → exit 0, identical reference/legacy/FastLED traces (sha256 `34ec076e…`). `tools/mosfet-node-tests/test_mosfet_node.cpp` compiled + run manually → exit 0, ALL TESTS PASSED.
- **One failure during the work, recorded not hidden:** the first WS6 suite run failed to compile (`test_shdo.cpp:106: 'showduino_pixel_boot_count' was not declared`) — the port had missed the `showduino_pixel_defaults.h` include. Fixed with the one-line include; re-run green (536 PASS).

### Website (from `~/workspace/showduino-dev/showduino.com`, branch `muse/dev-studio-integration-2026-12-07`)
All 7 commands **PASS (exit 0)** at every step (after #101, #102, #103, small fixes, final run @ `618971d`). Full log: `~/workspace/showduino-dev/studio-integration-test-log-2026-12-07.txt`.
- `node tests/studio-firmware-upload-policy.test.cjs` — PASS; after #102 it visibly runs the 3 regression suites inline (lamp, pixel-line, supplied-productions). Re-run by coordinator: exit 0.
- `node tests/studio-shdo-v2.test.cjs` — PASS ("SHDO v2 round trip passed: 2 devices, 2 clips, 13 P4 commands."). Re-run by coordinator: exit 0.
- `node tests/studio-firmware-limits.test.cjs` — PASS ("…matches the firmware compiler on 24 exported shows.")
- `node tests/studio-lamp-authoring.test.cjs` — PASS.
- `node tests/studio-pixel-line.test.cjs` — PASS.
- `node tests/studio-ram-deploy-supplied-productions.test.cjs` — PASS (3-of-4 deployable; "time-machine still fails only on its 5 ambience clips").
- `node tests/studio-export-oversize-guard.test.cjs` — PASS (new): "Time Machine canonical export: 55816 B (limit 49152 B)" → refused, no download; "first-audio-test canonical export: 3757 B" → downloads, valid JSON, fits.

**Not run / not claimed:** no firmware sketch compile anywhere (no Arduino/ESP-IDF/PlatformIO toolchain in this VM); no CI run (branches are local-only, never pushed); no bench/hardware verification anywhere.

## 3. What remains blocked and why

1. **WS3/M08 code — BLOCKED on the Round 2 rebase.** `showduino_node_reconcile.h` includes three Round 2 headers absent from main (`showduino_cue_dedup.h`, `showduino_cue_policy.h`, `showduino_show_runtime.h`); the four P4 link wirings need Round 2 show-clock routing; the five node-side snapshot replies are entangled with Round 2 dedup + show-clock and report `SHOWMS` from `sShowClock.now()`. Porting the dependencies would be doing the rebase plus WS4 cue policy — out of scope. The 167-check suite cannot compile on main. Node-side replies also uncompiled (no Arduino toolchain).
2. **WS2 node protocol wiring — BLOCKED on the Round 2 rebase.** Engines ported and callable, but unwired (no `SHOW:PAUSE` handling in any node, no `PIXEL:SHOW` broadcasts in the P4).
3. **WS4 (cue policy) — NOT feasible to complete this session.** The firmware mirror DOES exist in the ws-policy tree (correction to the handover: `protocol/showduino_cue_policy.h` with the carried-class section, plus C++ test §5–§6 incl. emergency-signage-never-decorative). Still outstanding: end-to-end carried-class path untraced (ShdoCue → compiler stamp → Director `CLS:` emit/refuse → P4 `handleTlCue` strip + `effectiveClass` dispatch); no JS test assertions for the new functions; port onto the Round 2 base per Register step 8; M30, SUS-03, SUS-12, Round 2 regressions untouched. Test runs in the Round 3 trees need extended approval (outside Toby's 23:48 scope).
4. **WS5 (validator) — NOT feasible to complete this session.** Website half is designed and written but never run as a set (integration test: 13-row matrix + 5 supplied productions). **S3 half is NOT built — new finding:** `tools/embed-webui/embed_webui.py` has no `.cjs` entry in its `MIME` map (validator would embed as `application/octet-stream`, contradicting the bridge comment), and `last-build.json` is still the Round 2 bundle `caf96e6b4016` with no validator files listed. Needs: `.cjs` → `text/javascript` MIME fix, bundle regen from the integrated tree, bundle-content check. Test runs in the Round 3 trees need extended approval.
5. **M21 — BLOCKED.** Toby's 11 real Time Machine audio files still missing; nothing fabricated. Also blocks bench B-REP-5/B-REP-6.
6. **No firmware sketch compiles** — no Arduino/ESP-IDF/PlatformIO toolchain in this VM. Nothing is claimed compiled or bench-tested.
7. **3 firmware workflow files still missing** from GitHub main (H20 P4 build, C07 drift check, host-tests trigger/pin). GitHub App 403 (missing `workflows` permission). No CI proof the P4 sketch compiles. Manual install via github.com remains the only route; do not retry Toby's saved GitHub login.
8. **C-1 cue cap — CONFIRMED MISMATCH (new):** `protocol/showduino_shdo.h:33` sets `SHOWDUINO_SHDO_MAX_CUES` to **512**, while `protocol/showduino_timeline_transfer.h:12` caps the Director transfer at **2048**. A 513–2048-cue production passes the Director check and is refused by the P4 compiler. Time Machine (392 cues) is under both. Needs a coordinator decision on the authoritative cap.
9. **Time Machine export decision still open:** slim `toShdo` (omit display-only duplicated action fields, keep `cueClass`) vs accept persist-via-compact / RAM-only. The guard now refuses oversize exports (55,816 B on this base vs 49,152 B limit; 69,403 B was the Round 2-base figure). Plain-compact file (45,920 B) remains the verified persistable route.
10. **S3 reflash outstanding (B-S3-1):** reflash with bundle `2b4c04cc9e3c`; confirm via `GET /api/comms` (`webuiBuild = 2b4c04cc9e3c`).

## 4. Updated 77-item status

Counts as of 2026-12-08 00:11 (full table in `handover-docs/AUDIT_TRACKER.md`):
**0 VERIFIED FIXED · 8 FIXED—AWAITING HARDWARE VERIFICATION (C01, C02, H09, H10, H23, M14, M29, L12) · 4 PARTIALLY FIXED (C07, H21, H24, M09) · 64 UNRESOLVED · 1 BLOCKED (M21) · 0 SUPERSEDED.**
(Previously, vs the stale clone: 0 / 0 / 0 / 76 / 1 / 0.) All 8 fixed and 4 partial items are fixed **on the local integration branches with passing host tests** — not on main and not bench-verified. No bench test has passed anywhere.

## 5. Remaining conflicts

- **Round 2 rebase is now the single biggest remaining step** (register step 5): unlocks WS3/M08 code, WS2 protocol wiring, WS4/WS5, `compileAmbience`, 4-of-4 RAM-deploy, and the #103 assertion flip (`ok === false` → `ok === true` with the H10/H21 comment — NOT flipped yet, correctly, as it is true on this base).
- **GitHub PRs unchanged:** #97/#98/#99 (firmware) and #101/#102/#103 (website) remain open drafts. The local branches contain main + the merged content; the GitHub merges (incl. marking drafts ready for review and CI green) still need doing, and no merge into main without Toby.
- **Duplicate wiring avoided:** manual `studio-validate.yml` NOT applied (#102's wiring is the single mechanism; verified empty workflow diff).
- **Two WS6 premises failed on re-verification:** (1) `js/api.js` was KEPT, not deleted — the website clone still ships the old client with no `/api/system` / `AUDIO:NODE:` transport, so the overlay copy is the S3's only working Studio audio transport (M03 still open; the Round 3 website branch @ `041d20f` carrying AUD-M03 is not in this workspace). (2) AUD-M29 was NOT already fixed on main — main's `showduino_pixel_boot_count` still floored explicit counts below 10; the fix itself was ported.
- **FastLED not enforced in main** (NeoPixel default); no migration done this session. **OTA unsafe as shipped** (uncalled allow-stub, no show/emergency gate, unauthenticated `setInsecure()` manifest fetch) — untouched. **STOMP:** no code written. **SUS-01:** still open, needs bench log B-CUE-1.
- **New findings for the record:** (a) cut wire on GPIO25 floats HIGH = healthy, so it does NOT fail safe — commissioning item; (b) `docs/comms-ota.md` on main still says "P4 GPIO25 hardwired NC" — contradicts the confirmed momentary wiring, doc fix outstanding; (c) F-06 done — main has only ONE `pixelEngineEmergency()` (`ShowduinoPixelEngine.cpp:555`), no duplicate; (d) Time Machine canonical export is 55,816 B on this base, not 69,403 B (the larger figure was the Round 2 base with `cueClass` enrichment) — either way it exceeds 49,152 B.

## 6. Exact next steps

**For Toby (founder):**
1. Decide the C-1 cue cap: is 512 or 2048 authoritative? (Affects any production over 512 cues.)
2. Decide the Time Machine export route: slim `toShdo` vs persist-via-compact / RAM-only.
3. Supply the 11 real Time Machine audio files for M21 (nothing fabricated).
4. Reflash the S3 with bundle `2b4c04cc9e3c` and confirm via `GET /api/comms`; then bench in phase order (emergency verification before any live-output performance).
5. Decide whether to extend the git/test approval to the Round 3 trees (`~/workspace/showduino-review/round3/`) so WS4/WS5 test suites can run there — or direct that WS4/WS5 be rebased into approved scope first.
6. Review the two local integration branches and the GitHub PRs (#97/#98/#99, #101/#102/#103); no merges into main without his approval.
7. Install the 3 manual firmware workflow files via github.com (or take the PR #92 decision for the P4 build file). Do not retry the saved GitHub login.

**For ChatGPT (via GitHub — read the handover docs on draft PR #100, plus this report):**
1. Do the Round 2 rebase (register step 5) onto the new mains on the local integration branches: resolve validator CI pins to `main`, regenerate the S3 bundle (never merge `WebAssets.generated.h`), flip #103's `ok === false` assertion to Round 2 ambience behaviour with the H10/H21 comment, confirm #102's RAM-deploy test asserts 4-of-4.
2. Port WS3/M08 code and WS2 node protocol wiring on the rebased tree; compile the M08 node-side replies with a real Arduino toolchain (not available in this VM).
3. Complete WS4 (trace the end-to-end carried-class path, add JS test assertions, M30/SUS-03/SUS-12/regressions) and WS5 (run the integration test as a set; fix the `.cjs` MIME in `embed_webui.py`; regen the bundle and verify `last-build.json` lists the validator files) on the Round 2 base.
4. Do not merge #93/#94/#95 individually; do not apply the manual `studio-validate.yml`; do not merge website PR #97-style with failing checks; do not flip the #103 assertion before the rebase.
5. Produce the bench log B-CUE-1 for SUS-01 rather than further code reading.

## 7. Working files (all in workspace)

- This report: `~/workspace/showduino-dev/SESSION_2_IMPLEMENTATION_REPORT_2026-12-08.md`
- Firmware branch: `~/workspace/showduino-dev/new_showduino`, `muse/dev-integration-2026-12-07`, HEAD `b846e95`
- Website branch: `~/workspace/showduino-dev/showduino.com`, `muse/dev-studio-integration-2026-12-07`, HEAD `618971d`
- Website test log: `~/workspace/showduino-dev/studio-integration-test-log-2026-12-07.txt`
- Updated handover docs (local copies only, not pushed): `~/workspace/showduino-dev/handover-docs/AUDIT_TRACKER.md`, `~/workspace/showduino-dev/handover-docs/NEXT_ACTIONS.md`

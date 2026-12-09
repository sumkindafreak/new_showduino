# ChatGPT–Muse Reconciliation — Showduino Final Cross-Repository Audit

**Date:** 2026-12-09 · **Audit only — no merge, push, delete, or change on GitHub; no tests or compiles run.**
**Brief:** Toby's final cross-repository audit brief, 9 Dec 2026; target February 2027.
**Primary source:** `~/workspace/showduino-dev/final-audit-2026-12-09/working/chatgpt-branches.md` (read in full, ~600 lines; reconciler subagent, parent session `01a25a76`, fresh-clone `git log`/`diff`/`show`/`grep`/`merge-base` inspection).
**Muse-side sources:** `~/workspace/showduino-dev/SESSION_2_IMPLEMENTATION_REPORT_2026-12-08.md`; `~/workspace/showduino-dev/handover-docs/AUDIT_TRACKER.md` (refresh 2026-12-09 10:54 GMT: 0 VERIFIED FIXED / 8 FIXED—AWAITING HARDWARE VERIFICATION / 6 PARTIALLY FIXED / 62 UNRESOLVED / 1 BLOCKED (M21) / 0 SUPERSEDED).

## 0. Canonical baselines — do not contradict

| Repo | Main | Muse branch | ChatGPT branch | Docs branch |
|---|---|---|---|---|
| Firmware `sumkindafreak/new_showduino` | `3f17752` | `muse/dev-integration-2026-12-07` HEAD `b846e95` (7 commits) | `chatgpt/release-integration-20261208` HEAD `c487d22` (59 ahead / 1 behind main) | `docs/gpio25-wiring-2026-12-08` HEAD `bd7fe04` (2 ahead / 0 behind main) |
| Website `sumkindafreak/showduino.com` | `06820c8` | `muse/dev-studio-integration-2026-12-07` HEAD `618971d` | `chatgpt/release-integration-20261208` HEAD `a3801d1f` (20 ahead / 0 behind main) | — |

- **Muse firmware `b846e95` (7 commits):** F-01 GPIO25 momentary pinning (`568d65f`); F-02 NVS latch (`6714f86`); F-03 invalidation / RESUME refusal + M09 recording (`1d07a86`); F-04 Director retry (`29426f0`); WS2 engine layer (`b0e1ec8`); WS3 spec (`f15414f`); WS6 bundle `2b4c04cc9e3c` (`b846e95`).
- **Muse website `618971d`:** #101 + #102 + #103 merged locally (`be16c9d` / `cea668e` / `e70ebd5`); M14/L12 (`582914c`); export oversize guard (`618971d`).
- **Host tests:** firmware director **138 PASS** / production **536 PASS**, re-run 2026-12-09 on `b846e95`; website **7/7 carried from Session 2 — NOT re-run**.
- **ChatGPT firmware `c487d22`:** merge `59fb9bb` brings #97 HIGHs + #98 onto current main (base `855b2226`, the PR #100 handover merge), then 9 new commits (`e5219bc` → `c487d22`, 8 Dec 08:04–13:40). The 1 behind main is main's `3f17752` timestamp-only bundle regen.
- **ChatGPT website `a3801d1f`:** merge `befdf3d` integrates HIGHs + #102 + #103, then one new commit `a3801d1` (8 Dec 12:01).
- **Docs branch `bd7fe04`:** docs-only, **MERGE-READY** — fixes `docs/comms-ota.md:108` "P4 GPIO25 hardwired NC" to momentary NO (see §1.9).
- **No firmware has ever been compiled; no bench test has ever passed; no CI run exists on either `release-integration` HEAD.**
- **PR #98 / #99 page text shows "Merged" but bodies say Draft / "no merge" and head branches still exist — treat as NOT merged; needs authed `gh` to settle. `gh` is NOT authenticated in this VM.**
- All `chatgpt/*` commits are authored under Toby Brandon's GitHub account (`84815613+sumkindafreak@users.noreply.github.com`).

---

## 1. What ChatGPT completed that was absent from the previous Muse audits

Numbered findings, strongest first. "Absent" means no Muse audit report, tracker row, or register entry described it — not merely that it was unmerged.

### 1.1 A complete, current-main integration of the #97 HIGHs firmware branch (+ #98)

Firmware `chatgpt/release-integration-20261208`, merge `59fb9bb` (8 Dec 08:03, parents `855b222` + `8904835` — the #98 head): "Integrate published firmware audit and Director retry harness on current main". Diff vs main: **59 files, +1,979/−5,183** (the large deletions are the C07 converged-overlay file removals). This is the first branch anywhere that holds the #97 fixes on top of post-PR-#100 main. Muse's audits knew #97's *content* from GitHub but had no integration candidate for it; the tracker therefore (correctly) still listed C01/H02/H06/H12/H13/H18/H19/H24 as UNRESOLVED. This branch changes the *integration* picture, not the bench-verification picture — still 0 verified fixed.

Contents of the #97 layer (commit subjects verified from the branch log + diff vs main):

- **C01** — Director bounded ESP-NOW retry (`EspNowTransport.h`, `2f24c7b`, `2f7a280`, `eaf0a02`), per-cue pixel delivery receipts (`942efbc`, `387d603`, `62a0022`, `9a6b726`, `fed9891`, `3ee99e4`), pixel receipt tests, timeline-transfer tests (H18), node-loss ESTOP threshold (`971d56e`).
- **H02** — deploy-time audio validation (`aad673c`).
- **H06** — per-clip `STOP:<file>` / `AMBIENCE:STOP` (`558db6b`, `5628656`, `5ef3d0a` + audio-node tests).
- **H12** — firmware refuses fade/pan/rate (`f13cc28`, `635afe9`).
- **H19** — atomic `PLAY:<file>:VOL=<n>` (`252db65`, `2c5d3fe`, `50dbce6` + parity fixtures/tests).
- **H24 (#97 half)** — pause freeze IO/pixels (`42c496b`, `e829652`, `eed8b2`, `fbf16f6`, `1648d1d`), StartAt latched-state reconstruction (`bb01505`, `6d2224f`, `4d15282`). This is P4-local pause freeze + StartAt — **not** Muse WS2's engine layer (audio-node pixel freeze, lamp flame-phase continuity, MOSFET show-clock re-anchor), whose files are absent here.
- **C07** — overlay convergence: 9 overlay files deleted, `overlay-differences.md` updated, drift-check tool added (`tools/embed-webui/check_overlay_drift.py`, 125 lines, `30ac612`). **But the drift check is NOT wired into any workflow on this branch** (`git grep check_overlay_drift` hits only the tool itself, the overlay doc, and the handover register) — so C07's CI half is still missing here, exactly as on main.

### 1.2 The H13 firmware half actually exists on a branch

`9879da6` "widen upload envelope allow-list", `b93e774` "P4 WebApiHandler widened allow-list", `726e106` command allow-list, `27b29c2` upload-envelope policy. Verified in source on the branch: **`protocol/showduino_web_timeline_upload_policy.h:49-53` admits `PIXEL:`, `AUDIO:NODE:`, `MOSFET:NODE:`, `ESTOP:NODE:PIXEL:`, `LAMP:NODE:`** (plus `INTERNAL:LOG:` / `TEST:` per the header comment at `:15-19`). The tracker says "firmware half still open" — true on Muse's branch, **false on ChatGPT's firmware branch**. If this branch is the integration vehicle, H13 can move to FIXED—AWAITING HARDWARE VERIFICATION (website half + firmware half, host tests + bench outstanding), not merely PARTIALLY FIXED. Whether the widened policy is correct/complete still needs host-test + bench evidence.

### 1.3 An independent NVS latch implementation — with a different fail-safe policy

`f9330a7` "Persist P4 emergency latch in NVS and restore before accepting show commands": `.ino` (+114 lines), new `protocol/showduino_emergency_latch_record.h` (14 lines), `run_tests.sh`, `test_emergency_latch_record.cpp`. NVS latch persist/restore in the `.ino` directly (`Preferences` namespace `sd-estop`, key `state`), with boot-deferral of emergency application (`sBootComplete`, `sEmergencyApplied`, `sLatchPersisted`, retry). Clear path now returns bool, refuses clear if NVS persist of CLEAR fails or the button is active (checked twice).

The policy difference is the point — see conflict C-1 (§2): `showduinoEmergencyRecordRequiresLatch` returns true for anything except an explicit CLEAR record `0xa5`, i.e. **erased / absent / unknown NVS boots LATCHED**. Muse's F-02 does the opposite on first boot / corrupt record (not latched, storeFault set). Both cannot land.

### 1.4 Independent emergency abort / RESUME refusal — same rule, different mechanism

`e5219bc` "Abort interrupted performance on emergency and reject resume after clear" (`ShowRuntimeOwner.h`, `test_timeline_runtime.cpp`) + `da380d9` (test-only, `test_scene_recovery.cpp`, 3 lines): `onEmergencyStop()` now does `timeline.Stop()` + `rt.aborted = 1` (was pause-and-preserve); `handleResume()` refuses unless state is PAUSED **and** timeline is Paused; `onEmergencyCleared()` targets IDLE/SHOW_LOADED, never PAUSED. After clear, state is `SHOW_LOADED`; `handleResume()` returns false — "only a deliberate fresh scene start is allowed". Muse F-03 reaches the same rule via the `emergencyInvalidatedPerformance` flag. The *rule* is now corroborated by two independent implementations; the *mechanism* must still be chosen (conflict C-2, §2).

### 1.5 Remote OTA apply disabled for the bench candidate

`bcc1c2f` "Disable unfinished Comms remote OTA apply for USB-only bench candidate" (`CommsOta.cpp`, `CommsGateway.cpp`, `BENCH_CANDIDATE_BUILD.md`): `kOtaApplyEnabled = false`; `commsOtaRequestApply()` and `commsOtaRunNetJob()` refuse with **`OTA_DISABLED_BENCH_USB_ONLY`** before maintenance/network; `otaCapable` reported false. Explicitly a bench-candidate mitigation, not a fix: "Do not enable remote apply until manifest authenticity, TLS peer verification and operator authorisation are implemented and tested together." This *supersedes* the refresh's B-OTA-1 framing for this candidate (OTA is off, not merely gated). The Muse audits recorded OTA as "unsafe, uncalled stub + entry gate" and B-OTA-1 as a test expected to fail.

### 1.6 Reproducible USB bench packaging — script + workflow, never executed

- `e002a44` "Add reproducible build-only bench packaging and hash manifest": new `tools/release/build_bench_candidate.py` (133 lines) + new `docs/BENCH_CANDIDATE_BUILD.md`. Script compiles a pinned candidate (arduino-cli core 3.3.12, pinned libs incl. FastLED 3.10.8, Adafruit NeoPixel 1.15.5), SHA-256 manifest, never uploads/erases. **Its own doc states plainly the script "has not yet been executed against an Arduino toolchain in this review" — no binaries exist from it.**
- `0340694` pins embedded Studio source in bench packaging: pins `STUDIO_COMMIT = "a3801d1f13a1bf9caa1690b6b6fc865aad0336f7"` (the website `release-integration` HEAD); regenerates the S3 bundle outside the working tree; raises if the generated Studio commit does not match the pin.
- `5a66412` "Build downloadable USB bench packages for every integration target": new `.github/workflows/bench-firmware-packages.yml` (57 lines) — **10 targets** (p4, director, director-fastled, comms, audio, pixel, emergency, mosfet, lamp-s3, lamp-c3), arduino-cli 1.1.1, uploads package + manifest + `last-build.json` + regenerated header, 14-day retention. **Gated to PRs from exactly `chatgpt/release-integration-20261208`** (`github.head_ref == 'chatgpt/release-integration-20261208'`), so it only ever runs for this branch's PR. **No run evidence is visible without `gh`.**
- `b68a729` retains compiled node binaries for bench-only USB flashing: `remaining-active-node-builds.yml` (+4/−1) — CI now uploads `*.bin`, `*.elf`, `flash_args` as artifacts (was "build and partition evidence only").

New capability, absent from all Muse work. Caveat, stated in its own docs: never executed; no binaries, no CI run evidence. It is a plan + code, not a proven build.

### 1.7 Bench checklist corrected for the confirmed NO wiring and the USB-only candidate

`c487d22` "Correct bench checklist for actual NO wiring, USB-only build and persisted SHDO path" (`docs/handover/BENCH_TEST_CHECKLIST.md`, 20 lines): B-EMG-NC-2 → **B-EMG-NO-2** (NO momentary, wire break undetectable — matches the refresh's D-8 rewording, done here in code-adjacent docs); B-EMG-6 becomes a documented limitation, not a fail-safe test; B-OTA-1 becomes "remote apply refused with `OTA_DISABLED_BENCH_USB_ONLY`". Two errors in the same commit — see §4.2 and §4.3.

### 1.8 UTF-8 wire-byte command limits + CR/LF/NUL rejection in Studio

Website commit `a3801d1` (8 Dec 12:01, the only new ChatGPT website code since Session 2; diff 4 files, +46/−29), "Align Studio wire-byte and SHDO limits; refuse oversize P4 preparation":

- **UTF-8 wire-byte counting (new, correct, absent from Muse's branch).** `js/studio-deploy.js` gains `wireBytes()` (`TextEncoder`) and uses it wherever the P4's 63-byte command limit is enforced: `addCommand()` now rejects on UTF-8 **bytes**, not JS UTF-16 code units, and `uploadEnvelopeAllowed()` likewise. New tests: 63 ASCII bytes pass, 28×`é`+`x` (= 63 UTF-8 bytes) passes, 29×`é` (= 58 chars but 64 bytes) is refused. Muse's branch still counts characters — a non-ASCII command of ≤63 chars but >63 bytes would pass Studio and be refused/truncated by the P4. A genuine, small, correct fix.
- **CR/LF/NUL rejection (new).** `addCommand()` and `uploadEnvelopeAllowed()` now refuse `\r`, `\n`, `\x00` anywhere in a command (tests added for terminal newline and NUL). Muse's branch only checks `\r\n` in the envelope path.
- **Cue-cap wording:** `studio-firmware-limits.js` messages now distinguish "authored clips" / "SHDO compilation accepts up to" from "indexed timeline transport capacity" — a correct clarification of the C-1 512-vs-2048 distinction, but it does **not** resolve C-1 (no cap value changed).

### 1.9 Independent oversize refusal + L12 fix (website)

Also in `a3801d1`:

- **Oversize-P4-preparation refusal** — new implementation, narrower than Muse's: `assertP4ExportSize(shdo)` throws the `fileBytes` problem detail, called in the deploy path when the browser does not allow direct local send. Tests assert it throws `/Persist to SD accepts up to/` for a 49,152 B metadata blob and does not throw for `{}`. Comparison: Muse's `618971d` throws inside `exportCurrentProject()` in `js/studio-projects.js`, i.e. on every export path. ChatGPT's guard lives in `js/studio-deploy.js` and is reached only on the deploy path's non-direct-send branch; `js/studio-projects.js` on this branch is **unchanged vs main** — the old warn-and-download compact fallback (`:571`) is still there. The two guards are complementary in coverage, not identical (conflict C-5, §2).
- **L12 fixed independently (duplicate of Muse's fix).** `CUES_PER_CLIP` mosfet 3 → 2 (`js/studio-firmware-limits.js:44`, comment "MOSFET emits an initial command plus at most one end OFF/fade; never three") + a new limits test asserting 4 estimated cues for 2 MOSFET clips. Same fix Muse made in `582914c`, different commit, same value (conflict C-6, §2).

### 1.10 The GPIO25 docs fix

Branch `docs/gpio25-wiring-2026-12-08`, HEAD `bd7fe04`, base `3f17752` (= main), 2 ahead / 0 behind, docs-only, 2 files, +3/−1:

- `7bd35f0` (8 Dec 22:53): `docs/comms-ota.md:108` — "P4 GPIO25 hardwired NC remains independent of Comms." → "P4 GPIO25 uses the installed normally-open momentary button to ground (active LOW, internal pull-up), confirmed by the owner on 7 December 2026. It remains independent of Comms. An open or cut wire reads HIGH and does not assert Emergency; this is not a fail-safe safety loop. Use independent safety isolation and verify continuity before commissioning." + link to `handover/NEXT_ACTIONS.md` §13. This is exactly the fix the tracker and the refresh flagged as outstanding.
- `bd7fe04` (8 Dec 22:54): `docs/manual/SHOWDUINO_USER_MANUAL.md` — adds an "8 December 2026 status note" with the same NO/active-LOW wording, the cut-wire limitation, and a caution that "Candidate-only changes (including persistent Emergency latch and remote pause work) are not established operating behaviour on main" (true and worth keeping).
- Merge readiness: **ready** (see §5). The only caveat: the `NEXT_ACTIONS.md` anchor it links to should be verified to exist on main (it was merged in PR #100, so it should — spot-check at merge time, not a blocker).

### 1.11 The three-"orphan" correction

Prior audits listed three ChatGPT branches as "orphan / never inspected / unmerged as far as main's log shows". All three are ancestors of main; the branch tips are contained in main history. The error came from inspecting each branch's README in isolation instead of running `git merge-base --is-ancestor`. **Nothing to do on them; do not list as unmerged in future audits.**

| Branch | Tip | Merged into main via | Evidence |
|---|---|---|---|
| Firmware `chatgpt/status-colour-c3-recovery` | `03977d35` | **PR #20**, merge `6242927` "Merge PR #20: Harmonise Showduino status colours and Emergency indication" | `merge-base(main, branch) == 03977d35`; `branch --contains 03977d35` lists main and many descendants; log shows the harmonisation commits + "Make Emergency white bypass cosmetic brightness" (`03977d3`, `ee44589`) in main's history. Content: `docs/status-colour-standard.md` (new, 64 lines), status-colour harmonisation across Director/MOSFET/Comms, Emergency-white bypass of cosmetic brightness. The refresh's "MOSFET listed as Planned" note came from reading a stale README snapshot, not the branch tip. |
| Website `chatgpt/configurable-showduino-target` | `02814463` (18 Sep 2026) | **PR #46**, merge `a667381` | Ancestor of website main; 5 commits (`fcb2c3a`–`0281446`): configurable local Showduino target, API client use, probing, setting + connection test. Already live on main. |
| Website `chatgpt/fix-build-show-controls` | `37a2f1da` (18 Sep 2026) | **PR #45**, merge `9e6e6cb` | Ancestor of website main; Build Show interaction regression fix on top of the Studio Build Show revamp. Already live on main. |

Consequence: there are no uninspected orphan ChatGPT branches left. The only unmerged ChatGPT branches in either repo are the two `release-integration` branches, `docs/gpio25-wiring-2026-12-08`, and the previously verified #98/#99/#102/#103 PR branches.

### 1.12 C05 corroboration

`preflight()` + `NODE_NOT_READY` exists on ChatGPT's firmware branch too (`ShowRuntimeOwner.h:48+`), independent of Muse's branch — strengthening the refresh's "likely FIXED—AWAITING" flag for C05. It still needs the one provenance diff + host-test re-run before reclassification: the `preflight` gate is in main's ancestry (PR #96 era), not a Session 2 invention.

### 1.13 Previously verified ChatGPT PRs — status update (for completeness)

| PR | Branch | Head | Muse audits already knew | What is new here |
|---|---|---|---|---|
| #98 (firmware) | `chatgpt/muse-director-retry-tests-20261207` | `89048351` | Test-only harness repair; host-checks green (Session 1). | Content now merged into `release-integration` (`59fb9bb`). The refresh's "page shows Merged" is still **unconfirmed** — if #98 was merged, it was into a non-main branch (main's log has no #98 merge commit), and `release-integration` is a plausible destination, but that is inference, not evidence. Needs authed `gh`. |
| #99 (firmware) | `chatgpt/pre-muse-integration-register-20261207` | `49a2e2c1` | Docs-only register; no check runs. | Nothing new. Superseded as a live document by the merged handover register (which already incorporates its corrections). Do not merge as a competing register. |
| #102 (website) | `chatgpt/muse-studio-regression-suite-20261207` | `7c561149` | 4/4 CI; wires 3 suites into `validate-studio`. | Content now merged into website `release-integration` (`befdf3d`), independently of Muse's Session 2 local merge. |
| #103 (website) | `chatgpt/explicit-p4-ambience-binding-20261207` | `b76c9624` | 8/8 CI; `p4-ambience` binding fix. | Same — also inside website `release-integration`. The `ok === false` assertion remains unflipped on both integrations, correctly. |

---

## 2. Conflicts and duplicates — full table (C-1 to C-10)

"Conflict" = same file/function changed differently, or two incompatible policies. "Duplicate" = same fix in two places (harmless if identical, needs picking one).

| # | Area | ChatGPT side | Muse side | Verdict |
|---|---|---|---|---|
| **C-1** | **Emergency-latch unknown-record policy** | `protocol/showduino_emergency_latch_record.h` (`f9330a7`): erased / absent / unknown → **boots LATCHED**; clear requires explicit CLEAR record + verified NVS write. Writes in the `.ino` (`Preferences` namespace `sd-estop`, key `state`, raw). | `protocol/showduino_emergency_latch.h` + `src/EmergencyLatchStore.h/.cpp` (F-02, `6714f86`): first boot → not latched; corrupt record → **not latched**, storeFault set (deliberate fail-visible, anti-brick). Store interface with a RAM fake for host tests. | **CONFLICT — founder decision required.** ChatGPT's policy is fail-safe (a wiped NVS can never silently clear an emergency) but bricks a fresh board into emergency until a Director clear; Muse's is fail-operational on first boot. Also different storage: the two stores use **different namespaces/keys — landing both would double-persist inconsistently**. Pick ONE latch implementation, ONE namespace, ONE unknown-record policy before any merge. |
| **C-2** | **Emergency abort / RESUME-refusal mechanism** | `ShowRuntimeOwner.h` (`e5219bc`): `onEmergencyStop` does `timeline.Stop()` + `rt.aborted = 1`; resume gated on state PAUSED **and** timeline Paused; clear → SHOW_LOADED. | `ShowRuntimeOwner.h` (F-03, `1d07a86`): `emergencyInvalidatedPerformance` flag; resume refused while flag set; `onEmergencyCleared()` → safe IDLE/SHOW_LOADED; timeline position handling differs. | **CONFLICT (same file, overlapping hunks; same rule, different mechanism).** Textual merge conflict is certain (both rewrite `handleResume`, `onEmergencyStop`, `onEmergencyCleared`). Semantic difference: ChatGPT **destroys** the paused timeline position (`Stop()`); Muse preserves the flag model. Choose one mechanism; do not merge both. Note the refresh's residual observation (Muse `handleRun()` resume-from-PAUSED path relies on `onEmergencyCleared()` forcing IDLE) does not apply the same way to ChatGPT's version, which gates on the timeline state instead. |
| **C-3** | **Bench checklist** | `docs/handover/BENCH_TEST_CHECKLIST.md` (`c487d22`): rewritten for NO wiring, USB-only, persisted-SHDO path; B-0-2/B-0-3 downgraded; B-EMG-6 as limitation. | Handover checklist on main (PR #100, as merged 8 Dec) + Muse's local Session 2 notes; refresh D-8 proposes rewording B-EMG-6 the same way. | **CONFLICT (same file, divergent edits) + content disagreement.** The NO-wiring / B-EMG-6 / OTA parts agree in direction; the B-0-2/B-0-3 downgrade ("Time Machine uses onboard ambience, so the current legacy RAM upload intentionally does not support it") **contradicts** the Round 2 4-of-4 RAM-deploy goal and the register's step-5 expectation. Do not take `c487d22` wholesale; cherry-pick the wiring/OTA/B-EMG-6 parts and decide B-0-2/B-0-3 explicitly. |
| **C-4** | **Parallel integrations (integration vehicle)** | Firmware `release-integration` = #97 + #98 on current main + 9 new commits; website `release-integration` = HIGHs + #102 + #103 on current main + `a3801d1`. | Muse `muse/dev-integration-2026-12-07` (F-01–F-04, WS2 engine, WS3 spec, WS6 bundle `2b4c04cc9e3c`) and `muse/dev-studio-integration-2026-12-07` (#101 + #102 + #103 + M14/L12/guard). | **CONFLICT (parallel integrations of overlapping work).** The two firmware branches share 12 changed files (see §2.1); the two website branches overlap on every HIGHs/#102/#103 file plus the guard area. Neither contains the other's unique work. A merge must pick one vehicle per repo and port the other's unique commits onto it — see §5. |
| **C-5** | **Oversize-export guard (website)** | `assertP4ExportSize()` in `js/studio-deploy.js`, deploy-path only, non-direct-send branch (`a3801d1`). | Throw inside `exportCurrentProject()` in `js/studio-projects.js` (`618971d`), every export path. | **DUPLICATE with different coverage.** Keep Muse's export-path guard as the primary; keep or drop ChatGPT's deploy-path assert after checking it is reachable on the merged tree. Do not present either as covering the other's path. |
| **C-6** | **L12 mosfet `CUES_PER_CLIP`** | `a3801d1`: 3 → 2 + new test (4 cues for 2 clips). | `582914c`: 3 → 2. | **DUPLICATE — identical value.** Pick either commit; no semantic conflict. |
| **C-7** | **H13 website half (comment / test assertion)** | `a3801d1` deletes the "FIRMWARE HALF STILL OPEN" comment, asserts the integrated firmware policy admits the families. | Muse branch keeps the comment (true on Muse's firmware branch). | **CONFLICT (comment/test assertion vs reality, branch-dependent).** The assertion is true only against ChatGPT's firmware branch. Resolve against the chosen firmware vehicle (§5). |
| **C-8** | **Emergency-white / status colours** | `status-colour-c3-recovery`: Emergency white bypasses cosmetic brightness. | Muse WS1/WS2 pixel work touches emergency pixels (`emergencyPixelsSetWhite()`, `showPixelsOnEmergency`) on the local branch. | **No live conflict — already in main** (§1.11, PR #20 merge `6242927`); Muse's branch is based on main, so it already contains it. Listed only to close the question. |
| **C-9** | **S3 bundle strategy** | Bench packaging regenerates the bundle at build time from pinned Studio `a3801d1`; source tree keeps main's bundle `1f712faafdda`. | Muse WS6 regenerated `WebAssets.generated.h` in-tree (bundle `2b4c04cc9e3c`, 44 assets). | **CONFLICT of approach, not of bytes.** ChatGPT's "regenerate outside the working tree, never commit the generated header" avoids the generated-file merge trap the register warns about (item 13); Muse's in-tree regen is what the S3 reflash (B-S3-1) currently points at. If ChatGPT's vehicle wins, B-S3-1 must be re-pointed at the packaging output, and the in-tree `WebAssets.generated.h` must be regenerated from the merged tree, not merged. |
| **C-10** | **M08 / WS3 shared absence** | Spec only, by reference: checklist B-M08-1 cites `docs/node-reconciliation-protocol.md` (which exists on main via PR #100) but **no M08 code**. | Spec only on Muse's branch too (`f15414f`); code blocked on Round 2 rebase on both sides. | **No conflict — shared absence.** Both sides agree M08 code is blocked; neither has it. |

### 2.1 Files changed on BOTH the Muse firmware branch and ChatGPT's firmware branch (vs main)

12 files — the certain textual-conflict set if the branches are ever merged together: `EstopPixelProtocol.cpp`, `EspNowTransport.h`, `ShowRuntimeOwner.h`, `ShowduinoStageEngineP4.ino`, `WebApiHandlerBase.h`, `test_timeline_delivery.cjs`, `run_tests.sh`, `test_scene_recovery.cpp`, `test_shdo.cpp`, `test_timeline_runtime.cpp`, `overlay-differences.md`, `studio.html`. (Note: `studio.html` appears because both branches touch the C07 overlay convergence from different bases — Muse's branch deletes overlay files via WS6, ChatGPT's via #97; the end states should be compared, not auto-merged.)

### 2.2 Website overlap (Muse branch vs ChatGPT website branch)

Every HIGHs/#102/#103 file overlaps (`studio-deploy.js`, `studio-package.js`, `studio-firmware-limits.js`, `shdo_model.js`, `showduino-pixel-authoring.js`, `showduino-pixel-constants.js`, `studio-v4.js`, all four fixture `.shdo` files, and the five test files). Divergent lines are concentrated in: `studio-deploy.js` (wire-bytes + `assertP4ExportSize` + H13 comment), `studio-firmware-limits.js` (L12 + cue-cap wording), `studio-shdo-v2.test.cjs` (M14 `<=100` vs `<=63`), and `studio-projects.js` (Muse guard vs ChatGPT untouched).

---

## 3. What ChatGPT did NOT do (still open, both repos)

- **No Round 2 rebase** on either branch: no `showduino_cue_dedup.h`, no `showduino_cue_policy.h`, no `showduino_node_reconcile.h`, no `showduino_show_clock.h` (firmware; `showduino_show_runtime.h` IS present — it is on main); no `compileAmbience` (website); RAM deploy still 3-of-4. **Neither `release-integration` branch is the Round 2 rebase.**
- **No WS4 / WS5:** no cue-policy code and no validator code anywhere in ChatGPT's work — no `js/showduino-cue-policy.js`, no `js/studio-validator.js`, no `tools/shdo-validator/`.
- **No H20 fix:** `.github/workflows/p4-stage-engine-build.yml` on the firmware branch is byte-identical to main's dead version (paths `stage-engine/esp32-p4/**`, `working-directory: stage-engine/esp32-p4`, ESP-IDF container). `embed-s3-studio.yml` still pins `f8f9b9252c911eba99a8773e02305660c5b52b33` and has no drift-check step. `shdo-host-tests.yml` trigger paths unchanged. The 3 manual workflow files are still missing. **No CI proof the P4 sketch compiles exists on this branch either.**
- **No C-1 cue-cap decision:** `protocol/showduino_shdo.h:33` `SHOWDUINO_SHDO_MAX_CUES 512` vs `protocol/showduino_timeline_transfer.h:12` `MaxCues = 2048` — mismatch unchanged on both branches.
- **No FastLED migration:** `firmware/shared-pixel/ShowduinoLedStrip.h:9-11` "Legacy remains the default", `SHOWDUINO_LED_USE_FASTLED` defaults to 0.
- **No STOMP code; no M21 audio files; no bench evidence** (0 bench passes anywhere, unchanged).
- **No M14 fix on the website branch:** `tests/studio-shdo-v2.test.cjs:92` still asserts `cmd.length <= 100` (Muse's branch has `<= 63`). Still open here.
- **No M09 recording on the firmware branch:** `tlLoadFailed` occurs on this branch only in handover docs (`AUDIT_TRACKER.md`, `KNOWN_ISSUES.md`, Session 2 report). No code. That recording exists only on Muse's branch (F-03).
- **No WS2 engine layer and no WS6 bundle on the firmware branch:** no `AudioPixelEngine`, lamp `LampEngine` pause files, no `showduino_mosfet_engine.h` / `showduino_pixel_defaults.h` changes — all Muse-only. `WebAssets.generated.h` is unchanged vs main, so the S3 bundle on this branch is still main's `1f712faafdda` (47 assets), not Muse's `2b4c04cc9e3c`. The bench packaging script regenerates it at build time instead (pinned Studio commit) — a different, arguably better approach, but never executed.
- **No GPIO25 code change** on the firmware branch (`BoardConfig.h` already momentary active-LOW on main; the branch does not touch it).
- **#103 `ok === false` assertion NOT flipped** on the website branch — `tests/studio-shdo-v2.test.cjs:143` still asserts `compileShdoForStage(implicitNodeDoc).ok === false` ("Do not widen the RAM deployment policy"). Correct on this base (no `compileAmbience`); flip only at the Round 2 rebase, as the register already records.

---

## 4. Errors and misleading claims in the ChatGPT work (do not propagate)

### 4.1 Firmware checklist cites a non-existent firmware "PR #101"

Commit `c487d22` (`docs/handover/BENCH_TEST_CHECKLIST.md`): "use the exact successful candidate commit from PR #101 (`chatgpt/release-integration-20261208`)… Download the corresponding USB bench package from the [PR checks](https://github.com/sumkindafreak/new_showduino/pull/101/checks)". **Firmware PR #101 is not established to exist** (firmware PRs in this programme are #97/#98/#99/#100); **#101 is the *website* HIGHs PR number.** The branch's PR number (if a PR exists at all) is unknown and unverifiable without `gh`. Do not cite "PR #101" for firmware, and do not download anything from that link until its existence is confirmed via authed `gh`.

### 4.2 `c487d22` downgrades B-0-2 / B-0-3 as if intentional

"Time Machine uses onboard ambience, so the current legacy RAM upload intentionally does not support it"; "Run the short acceptance production… Use the full production only after this passes". That writes off the Round 2 4-of-4 RAM-deploy goal (H21) as intentional. It may be a pragmatic bench sequencing choice, but it is presented as a property of the candidate, not as a decision. **Needs an explicit founder/coordinator decision, not silent adoption** (see also conflict C-3, §2).

### 4.3 Checklist status-line rewrite cites an unverified record

`c487d22` rewrites the checklist status line to call the handover checklist "Historical… revised for the 2026-12-08 integration candidate" and cites `docs/manual/SHOWDUINO_BENCH_RESULT_RECORD.md` for "individual earlier hardware passes". That record file's existence/content was **not verified** in this pass; do not treat the citation as evidence of recorded passes.

### 4.4 Website `a3801d1` test comment asserts the integrated firmware policy admits the families

`tests/studio-firmware-upload-policy.test.cjs`: "The integrated firmware policy admits these same families; hardware execution remains a separate bench test" — **true only against ChatGPT's firmware branch, not against main or Muse's branch.** It is a cross-repo assertion sitting in a website test file with no mechanism to verify it. Flag at merge time (conflict C-7, §2). The H13 comment block in `studio-deploy.js` ("FIRMWARE HALF STILL OPEN…") was deleted and replaced with the same claim; that deletion is likewise branch-dependent.

### 4.5 "Bench candidate" framing vs never-built reality

The bench-packaging docs are honest, but the branch's framing invites over-reading: the workflow is named "Bench firmware packages", the checklist says "use the exact successful candidate commit", yet **no build has ever succeeded and no package exists**. Until the workflow runs green on a real PR, "bench candidate" means "candidate *to be built*", not a built candidate. `BENCH_CANDIDATE_BUILD.md` itself says the script has not been executed and "Do not claim that binaries exist until a build succeeds".

### 4.6 Docs-branch status phrase (minor)

The `docs/gpio25-wiring` user-manual note is fine, but its phrase "current integrated hardware acceptance remains outstanding" is a status claim about hardware that this docs branch cannot itself verify — true per the audit record, but keep it attributed to the audit, not to the branch.

---

## 5. Per-branch merge readiness and order

**General:** no ChatGPT branch has verifiable CI on its own HEAD (no `gh`), no host-test run on its rebased tree, and no firmware compile anywhere. Nothing below is "merge to main now" except the docs branch. All merges need Toby's approval; none is authorised here.

| Order | Branch | Readiness | What must happen first |
|---|---|---|---|
| **1st** | Firmware `docs/gpio25-wiring-2026-12-08` (`bd7fe04`) | **READY — merge to main any time** | Verify the `NEXT_ACTIONS.md` anchor exists on main (expected: yes, PR #100). No tests needed (docs-only). Independent; do it first — it unblocks nothing else but closes a flagged doc error. |
| **2nd** | Website `chatgpt/release-integration-20261208` (`a3801d1f`) | **NEEDS REWORK (small)** — mergeable to a website integration branch, not to main as-is | (a) Run the website suite on its HEAD (7 commands incl. the new `a3801d1` tests) and confirm green; (b) port Muse's `582914c` (M14 `<=63`) and the `exportCurrentProject` oversize guard (`618971d`) onto it, or port `a3801d1` onto Muse's website branch — pick one vehicle (§5.1); (c) resolve the H13 comment (C-7) against the chosen firmware vehicle; (d) confirm PR state via authed `gh` (does a PR exist for this branch? what number? — the firmware checklist's "PR #101" citation is not reliable, §4.1). Website work is independent of firmware. |
| **3rd** | Firmware `chatgpt/release-integration-20261208` (`c487d22`) | **NEEDS REWORK (substantial)** — the most valuable branch and the hardest merge | (a) **Founder decision C-1 (latch policy)** — ChatGPT fail-safe-latched vs Muse fail-operational (§2); pick one latch implementation + namespace before touching `ShowRuntimeOwner.h` / `.ino`; (b) **pick one RESUME-refusal mechanism** (C-2); (c) port Muse's F-02/F-03 (or their equivalents), M09 recording, WS2 engine layer, WS6 bundle decision (C-9) onto it, OR port ChatGPT's 9 commits onto Muse's branch — pick one vehicle (§5.1); (d) run director (138) + production (536) host suites on the merged tree and confirm counts; (e) run the bench-packaging script once against a real Arduino toolchain and confirm a manifest + binaries (its own docs say this has never happened); (f) confirm PR state via authed `gh`; (g) H20 workflow files still missing — decide PR #92 vs manual install separately (unchanged). Do not merge to main until (a)–(d) are done. |
| — | `chatgpt/status-colour-c3-recovery`, `chatgpt/configurable-showduino-target`, `chatgpt/fix-build-show-controls` | **NOTHING TO DO — already in main** | None. Do not open PRs for them; do not list them as unmerged in future audits. |
| Per vehicle | #98 / #102 / #103 branches | **Superseded as merge vehicles** by the two `release-integration` branches (which contain their content on current bases) | If the `release-integration` branches are the vehicles, #98/#102/#103 should be closed as superseded once the integrations land (verify via authed `gh` that #98/#99's "Merged" page text is or isn't real first). If the Muse branches are the vehicles instead, #98 → #97's branch and #102/#103 → #101's branch per the register still stands. |
| — | #99 branch | **Do not merge** as a competing register | The reconciled register is already on main (PR #100). |

### 5.1 Recommended vehicle choice (for the parent/coordinator to decide with Toby)

- **Website: ChatGPT's `release-integration` is the better vehicle.** It is based on current main (0 behind), contains HIGHs + #102 + #103, and adds the wire-byte fix and L12. **Port Muse's two small commits onto it: `582914c` (M14 `<=63` — L12 is already there, so really just M14) and `618971d` (oversize guard).** One evening's work, then test.
- **Firmware: no clean winner — decide on the latch question first.** ChatGPT's branch has the better base (current main, #97 integrated, H13 firmware half, OTA disable, bench packaging) and is the only branch that can produce a bench candidate end-to-end. Muse's branch has the better emergency implementation (store interface, host-tested latch suite 53/0, M09 recording, WS2 engine layer, WS6 bundle). The merge is really: **take ChatGPT's branch as the base, port F-02/F-03 (adapted to the chosen latch policy), M09 recording, WS2 engine layer and the WS6 bundle decision onto it, then re-run host tests.** That is a real integration task, not a fast-forward.
- **Do not merge either `release-integration` branch into main until its PR exists and its checks are green** — the bench-packaging workflow only runs on a PR from that branch, so the PR is the mechanism by which the candidate gets built.

---

## 6. Audit-item impact — what would move if the ChatGPT branches landed (with tests re-run)

Assessment only — **no reclassification is made here**; reclassification needs host-test re-runs and (for FIXED—AWAITING) bench proof, per the tracker's rules. "Moves" means the code would then exist on an integration branch based on current main.

| Item | On Muse branch | On ChatGPT `release-integration` | If ChatGPT branch lands (with tests re-run) |
|---|---|---|---|
| C01 | FIXED—AWAITING (F-04 retry + indexed transfer) | Retry + receipts + transfer tests present via #97 layer | Stays FIXED—AWAITING; evidence base changes (rebased tree) |
| C05 | Likely FIXED—AWAITING (pending provenance diff) | `preflight()` + `NODE_NOT_READY` present | Corroborated; same pending step |
| C07 | PARTIALLY FIXED (bundle regen, reflash outstanding) | Overlay convergence + drift tool present; drift check **unwired**; bundle still main's | Would need the drift-check workflow wiring + a bundle decision (C-9) before it matches Muse's partial |
| H02, H06, H12, H19 | UNRESOLVED | Code present via #97 layer | Would move to **FIXED—AWAITING** (host tests + bench outstanding) — **4 HIGHs move at once** |
| H13 | PARTIALLY FIXED (website half only) | **Both halves present** (website widened + firmware policy widened) | Would move to **FIXED—AWAITING** (host tests + bench outstanding) |
| H18 | UNRESOLVED | Timeline-transfer tests present via #97 | Would move to **FIXED—AWAITING** (tests only — bench still needed) |
| H19 | (see H02 row) | Atomic `PLAY:<file>:VOL=<n>` present | Would move to **FIXED—AWAITING** |
| H20 | UNRESOLVED | **Still dead** (workflow unchanged) | No move |
| H21 | PARTIALLY FIXED (3-of-4) | 3-of-4 (no `compileAmbience`) | No move |
| H24 | PARTIALLY FIXED (WS2 engine layer, wiring blocked) | #97 P4-local pause freeze + StartAt reconstruction; **no** WS2 engine layer | Partial in a different place; the two partials are complementary, not interchangeable |
| H09, H10, H23, M14, M29, L12 | FIXED—AWAITING (website branch) | H09/H10/H23 present; **M14 still open** (`<=100`); M29 not present on website branch; L12 fixed by `a3801d1` | M14 would regress if the website branch replaced Muse's without porting `582914c`; L12 would hold either way |
| M09 | PARTIALLY FIXED (load-failure recording) | **Recording absent** | Would regress to UNRESOLVED (dedup still Round 2) if ChatGPT's firmware branch replaced Muse's without porting F-03's recording |
| M08, WS4, WS5, C03, C04, C06 | UNRESOLVED | Still absent | No move on either side |
| M21 | BLOCKED | Still blocked (no audio files) | No move |
| SUS-06 / GPIO25 docs | Doc fix outstanding | **Fixed** by `docs/gpio25-wiring-2026-12-08` | Doc row closes when that branch merges |
| OTA (G-OTA-2 / B-OTA-1) | Unsafe; entry gate only | **Apply disabled** for the bench candidate | B-OTA-1's expectation changes (refusal by disablement, not by gate); underlying TLS/auth/signature gaps unchanged |

**Net:** landing ChatGPT's two `release-integration` branches (with tests re-run) would move **H02, H06, H12, H13 (to full), H18, H19** toward FIXED—AWAITING and close the GPIO25 doc row — but would **lose** Muse's F-02/F-03 latch + invalidation, M09 recording, WS2 engine layer, WS6 bundle, M14, and the oversize guard unless those are ported first. **Neither branch alone is the integration candidate.**

### 6.1 What would REGRESS if Muse's work were not ported

- **F-02 / F-03 latch + invalidation** — ChatGPT has its own latch/abort, but with a different unknown-record policy (C-1) and a different mechanism (C-2); Muse's host-tested store-interface implementation (latch suite 53/0) and `emergencyInvalidatedPerformance` model would be lost, not merely duplicated.
- **M09 recording** (`tlLoadFailed` / `tlLoadFailReason` / `tlLoadCueRejected`) — absent from ChatGPT's firmware branch entirely; M09 would regress PARTIALLY FIXED → UNRESOLVED.
- **WS2 engine layer** — audio-node pixel freeze, lamp flame-phase continuity, MOSFET show-clock re-anchor; absent from ChatGPT's branch; H24 would lose its engine-layer partial.
- **WS6 bundle** (`2b4c04cc9e3c`, 44 assets) — ChatGPT's branch keeps main's `1f712faafdda` (47 assets); the S3 reflash target (B-S3-1) would need re-pointing at packaging output (C-9).
- **M14** (`<=63`) — still `<=100` on ChatGPT's website branch; would regress FIXED—AWAITING → UNRESOLVED.
- **Oversize guard (export path)** — Muse's `exportCurrentProject` throw covers every export path; ChatGPT's deploy-path assert does not (C-5). Time Machine canonical export (55,816 B vs 49,152 B limit) would again fall through to warn-and-download on the export path.

---

## 7. Method, limits, and open verifications

- All findings come from `git log`, `git diff --stat`, `git diff`, `git show`, `git grep` and `git merge-base` / `--is-ancestor` on the local clones (`~/workspace/showduino-dev/new_showduino`, main `3f17752`; `~/workspace/showduino-dev/showduino.com`, main `06820c8`), plus reading the actual files on the branches. Commit messages were never taken at face value.
- `gh` is NOT authenticated in this VM, so **no PR state, merge state, or CI check rollup could be verified via `gh`**. Where a PR number is cited it is from branch/commit content or prior reports, and is marked unverified. The 2026-12-09 refresh's "#98/#99 page shows Merged" remains **unconfirmed**.
- **No test suite was run, no firmware was compiled, no bench test was done.** Host-test counts quoted for ChatGPT branches are the ones recorded in Session 1/2 reports or in commit/PR text, not re-established here. Do not cite Session 2's 138/536 PASS figures for ChatGPT's branches — they describe the Muse branch, a different tree. The #97/#98 host-test *code* is on ChatGPT's branch, but its CI was green on the #97/#98 PR heads, not on this rebased tree.
- **Open verifications for the parent/coordinator:** (1) authed `gh` — PR existence/numbers for both `release-integration` branches, and the true #98/#99 merge state; (2) website suite run on `a3801d1f`; (3) director + production host suites re-run on any merged firmware tree; (4) one execution of `tools/release/build_bench_candidate.py` against a real Arduino toolchain; (5) founder decision C-1 (latch unknown-record policy) and the C-1 cue-cap decision (512 vs 2048) — both still open; (6) the `NEXT_ACTIONS.md` anchor linked from `docs/gpio25-wiring-2026-12-08` (spot-check at merge time).
- Nothing was merged, pushed, deleted, or force-pushed. Audit only.

## Sources

- `~/workspace/showduino-dev/final-audit-2026-12-09/working/chatgpt-branches.md` (primary source — full read)
- `~/workspace/showduino-dev/SESSION_2_IMPLEMENTATION_REPORT_2026-12-08.md`
- `~/workspace/showduino-dev/handover-docs/AUDIT_TRACKER.md` (refresh 2026-12-09 10:54 GMT)
- Merge evidence: firmware PR #20 merge `6242927`; website PR #46 merge `a667381`, PR #45 merge `9e6e6cb` — all read from main's own log, no `gh` needed.

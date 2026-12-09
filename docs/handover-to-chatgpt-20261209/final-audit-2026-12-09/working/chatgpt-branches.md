# ChatGPT (and other non-Muse) work — reconciliation for the final cross-repository audit

**Date:** 2026-12-09 · **Author:** ChatGPT-work reconciler (subagent, parent session `01a25a76`)
**Scope:** ALL work by ChatGPT (and any other non-Muse contributor) across BOTH Showduino repos,
and what it completed that was absent from the previous Muse audits.
**Repos inspected (fresh clones, local refs as fetched for the 2026-12-09 refresh):**
firmware `~/workspace/showduino-dev/new_showduino` (main `3f17752`), website
`~/workspace/showduino-dev/showduino.com` (main `06820c8`).
**Read first:** `AUDIT_REFRESH_2026-12-09.md`, `handover-docs/AUDIT_TRACKER.md`,
`handover-docs/INTEGRATION_REGISTER.md`, `SESSION_2_IMPLEMENTATION_REPORT_2026-12-08.md`.

## 0. Method and limits — read first

- All findings below come from `git log`, `git diff --stat`, `git diff`, `git show`,
  `git grep` and `git merge-base`/`--is-ancestor` on the local clones, plus reading the
  actual files on the branches. Commit messages were never taken at face value.
- `gh` is NOT authenticated in this VM, so **no PR state, merge state, or CI check rollup
  could be verified via `gh`**. Where a PR number is cited it is from branch/commit content
  or prior reports, and is marked unverified. The 2026-12-09 refresh's "#98/#99 page shows
  Merged" remains **unconfirmed** (see §3.5).
- **No test suite was run, no firmware was compiled, no bench test was done.** Host-test
  counts quoted for ChatGPT branches are the ones recorded in Session 1/2 reports or in
  commit/PR text, not re-established here. No execution-risk notice was raised during this
  pass (only read-only git/file commands were used).
- All `chatgpt/*` commits are authored under Toby Brandon's GitHub account
  (`84815613+sumkindafreak@users.noreply.github.com`); "ChatGPT" here means work on
  `chatgpt/*` branches and the `docs/gpio25-wiring-2026-12-08` branch, which is ChatGPT's
  by content and timing (8 Dec 22:53–22:54). No other non-Muse contributor has a branch
  created since 8 Dec 2026 in either repo (§2).
- Nothing was merged, pushed, deleted, or force-pushed. Audit only.

## 1. Branch inventory — every ChatGPT / non-Muse branch that matters

### 1.1 Firmware — `sumkindafreak/new_showduino` (main `3f17752`)

| Branch | HEAD | Base (merge-base with main) | Ahead / behind main | What it is | Status |
|---|---|---|---|---|---|
| `chatgpt/release-integration-20261208` | `c487d22` (8 Dec 13:40) | `855b2226` (PR #100 handover merge) | **59 ahead / 1 behind** | #97 HIGHs firmware + #98 harness, merged onto current main (`59fb9bb`), + 9 new ChatGPT commits: emergency abort/resume-refusal, NVS latch persist, OTA disable, USB bench packaging, bench-checklist rewrite | **NEW — the headline find. Never inspected by any Muse audit.** Remote-only, unmerged. See §3.1. |
| `docs/gpio25-wiring-2026-12-08` | `bd7fe04` (8 Dec 22:54) | `3f17752` (= main) | **2 ahead / 0 behind** | Docs-only: fixes the wrong GPIO25 wording in `docs/comms-ota.md` + a status note in the user manual | **NEW. Merge-ready.** See §3.3. |
| `chatgpt/status-colour-c3-recovery` | `03977d35` | itself (= HEAD) | **0 ahead / 531 behind** | Status-colour harmonisation + Emergency-white bypasses cosmetic brightness (Sep 2026-era work) | **Already IN main** — merged via PR #20 (`6242927`). NOT an orphan, NOT unmerged. Prior audits were wrong on this. See §3.4. |
| `chatgpt/muse-director-retry-tests-20261207` | `89048351` | `866a9a16` (#97 base) | 49 ahead / 18 behind | PR #98 — test-only Director retry harness repair, 1 file | Verified Session 1 (host-checks green). Its content is now also inside `release-integration` via merge `59fb9bb`. See §3.5. |
| `chatgpt/pre-muse-integration-register-20261207` | `49a2e2c1` | `c0c2ddff` | 1 ahead / 12 behind | PR #99 — docs-only integration register (45 lines) | Verified Session 1. Docs only; superseded as a live document by the merged handover register. |
| `muse/audit-highs-firmware` | `125f9ad` | `866a9a16` | 48 ahead / 18 behind | PR #97 branch (Muse HIGHs firmware) — included for comparison | Open draft per Session 1/2; now effectively superseded as an integration vehicle by ChatGPT's `release-integration` (same content, newer base). |
| `muse/dev-handover-2026-12-07` | `eaba865` | itself | 0 ahead / 3 behind | Handover-docs branch; all its commits are in main | In main. Not ChatGPT work; listed to close it out. |

### 1.2 Website — `sumkindafreak/showduino.com` (main `06820c8`)

| Branch | HEAD | Base (merge-base with main) | Ahead / behind main | What it is | Status |
|---|---|---|---|---|---|
| `chatgpt/release-integration-20261208` | `a3801d1f` (8 Dec 12:01) | `06820c8` (= main) | **20 ahead / 0 behind** | HIGHs website branch + #102 + #103 merged by ChatGPT (`befdf3d`), + 1 new commit `a3801d1` (UTF-8 wire-byte limits, oversize-P4-preparation refusal, L12 fix) | **NEW — never inspected by any Muse audit.** Remote-only, unmerged. See §3.2. |
| `chatgpt/configurable-showduino-target` | `02814463` (18 Sep 2026) | itself (= HEAD) | **0 ahead / 431 behind** | Configurable Showduino target + connection test (Studio) | **Already IN main** — merged via PR #46 (`a667381`). NOT an orphan. See §3.4. |
| `chatgpt/fix-build-show-controls` | `37a2f1da` (18 Sep 2026) | itself (= HEAD) | **0 ahead / 435 behind** | Build Show interaction regression fix | **Already IN main** — merged via PR #45 (`9e6e6cb`). NOT an orphan. See §3.4. |
| `chatgpt/explicit-p4-ambience-binding-20261207` | `b76c9624` | `06820c8` | 17 ahead / 0 behind | PR #103 — explicit `p4-ambience` binding fix + tests | Verified Session 1 (8/8 CI). Merged locally onto Muse's website branch in Session 2; also inside `release-integration` via merge `befdf3d`. |
| `chatgpt/muse-studio-regression-suite-20261207` | `7c561149` | `06820c8` | 16 ahead / 0 behind | PR #102 — wires 3 regression suites into Studio CI | Verified Session 1 (4/4 incl. `validate-studio`). Same merge status as #103. |
| `muse/audit-highs-website` | `03c060de` | `06820c8` | 15 ahead / 0 behind | PR #101 branch (Muse HIGHs website) — included for comparison | Open draft per Session 1/2. ChatGPT's `release-integration` contains this branch's content (its log includes `eb60daa`, `2f86736`, `2418257`, `881a091`, `98c7dc8` etc.) but NOT the #101 PR merge itself. |

## 2. Round 2 / Round 3 branch inventory — both repos

**There is no branch named `round2/*`, `round3/*`, `round-2*` or `round-3*` in either repo.**
`git branch -a | grep -i round` returns nothing except the two local Muse integration
branches (matched on the date string, not on "round"). Round 2 and Round 3 work exists
only as (a) local-only Muse branches (`muse/dev-integration-2026-12-07`,
`muse/dev-studio-integration-2026-12-07`), (b) the local trees under
`~/workspace/showduino-review/round3/` (not inspected for execution here, per the brief),
and (c) the merged handover docs on main. **No ChatGPT branch holds Round 2 rebase
material or WS4/WS5 code** — verified by file search on both `release-integration`
branches (§3.1.5, §3.2.4).

**Branches created (or last committed) since 8 Dec 2026 — complete list, both repos:**
- Firmware: `chatgpt/release-integration-20261208` (`c487d22`, 8 Dec 13:40),
  `docs/gpio25-wiring-2026-12-08` (`bd7fe04`, 8 Dec 22:54 — the newest commit in either
  repo found in this pass), `muse/dev-handover-2026-12-07` (`eaba865`, already in main).
- Website: `chatgpt/release-integration-20261208` (`a3801d1`, 8 Dec 12:01).
- No `copilot/*`, `agent/*`, `cursor/*` or other non-Muse branch has a commit dated
  8–9 Dec 2026; the newest such branches are 4 Dec (`release-v1`, website) and earlier.
  Nothing else new from any non-Muse contributor was found.

## 3. Deep inspection, branch by branch

### 3.1 Firmware `chatgpt/release-integration-20261208` — the main discovery

**HEAD `c487d22`, base `855b2226` (the PR #100 handover merge — i.e. current main at the
time), 59 commits ahead / 1 behind main.** The 1 behind is main's `3f17752` timestamp-only
bundle regen, which postdates the branch base.

**Structure — three layers, and they must not be confused:**
1. **Merge `59fb9bb` (8 Dec 08:03): "Integrate published firmware audit and Director
   retry harness on current main".** Parents `855b222` (main) + `8904835` (#98 head).
   This single merge brings the entire #97 HIGHs firmware branch (48 commits) plus #98
   onto current main. Diff vs main: 59 files, +1,979/−5,183 (the large deletions are
   the C07 converged-overlay file removals).
2. **9 new ChatGPT commits on top** (`e5219bc` → `c487d22`, 8 Dec 08:04–13:40), diff vs
   `59fb9bb`: 14 files, +454/−48. These are the only commits in either repo that are
   genuinely new ChatGPT *implementation* work since Session 2.
3. **Nothing else.** No Muse local-branch content (F-01–F-04, WS2 engine layer, WS3 spec,
   WS6 bundle) is on this branch — those were never pushed.

#### 3.1.1 What the #97 layer contains (now assembled on current main for the first time)

From the branch log + diff vs main. Audit items in brackets are the #97 commit subjects;
they were known from GitHub in Session 1 but had **never** existed on any branch based on
current main, and the tracker therefore (correctly) still listed them UNRESOLVED:

- **C01** — Director bounded ESP-NOW retry (`EspNowTransport.h`, `2f24c7b`, `2f7a280`,
  `eaf0a02`), per-cue pixel delivery receipts (`942efbc`, `387d603`, `62a0022`,
  `9a6b726`, `fed9891`, `3ee99e4`), pixel receipt tests, timeline-transfer tests (H18),
  node-loss ESTOP threshold (`971d56e`).
- **H02** — deploy-time audio validation (`aad673c`); **H06** — per-clip
  `STOP:<file>` / `AMBIENCE:STOP` (`558db6b`, `5628656`, `5ef3d0a` + audio-node tests);
  **H12** — firmware refuses fade/pan/rate (`f13cc28`, `635afe9`); **H19** — atomic
  `PLAY:<file>:VOL=<n>` (`252db65`, `2c5d3fe`, `50dbce6` + parity fixtures/tests).
- **H13 — firmware half, DONE here.** `9879da6` "widen upload envelope allow-list",
  `b93e774` "P4 WebApiHandler widened allow-list", `726e106` command allow-list,
  `27b29c2` upload-envelope policy. Verified in source on the branch:
  `protocol/showduino_web_timeline_upload_policy.h:49-53` admits `PIXEL:`,
  `AUDIO:NODE:`, `MOSFET:NODE:`, `ESTOP:NODE:PIXEL:`, `LAMP:NODE:` (plus
  `INTERNAL:LOG:`/`TEST:` per the header comment at :15-19). This is the missing
  firmware half the tracker records as still open on the Muse branch — **on this branch
  it is present**. (Whether the widened policy is correct/complete still needs host-test
  + bench evidence; see §6.)
- **H24** — pause freeze IO/pixels (`42c496b`, `e829652`, `eed8b2`, `fbf16f6`,
  `1648d1d`), StartAt latched-state reconstruction (`bb01505`, `6d2224f`, `4d15282`).
  Note: this is the **#97** H24 work (P4-local pause freeze + StartAt), NOT Muse WS2's
  engine layer (audio-node pixel freeze, lamp flame-phase continuity, MOSFET show-clock
  re-anchor) — those files are absent here (see §5).
- **C07** — overlay convergence: 9 overlay files deleted, `overlay-differences.md`
  updated, drift-check tool added (`tools/embed-webui/check_overlay_drift.py`, 125 lines,
  `30ac612`). **But the drift check is NOT wired into any workflow on this branch**
  (`git grep check_overlay_drift` hits only the tool itself, the overlay doc, and the
  handover register) — so C07's CI half is still missing here, exactly as on main.
- **H20 — NOT fixed here.** `.github/workflows/p4-stage-engine-build.yml` on this branch
  is byte-identical to main's dead version (paths `stage-engine/esp32-p4/**`,
  `working-directory: stage-engine/esp32-p4`, ESP-IDF container). `embed-s3-studio.yml`
  still pins `f8f9b9252c911eba99a8773e02305660c5b52b33` and has no drift-check step.
  `shdo-host-tests.yml` trigger paths are unchanged. The 3 manual workflow files are
  still missing. **No CI proof the P4 sketch compiles exists on this branch either.**
- **C-1 cue cap — NOT fixed here.** `protocol/showduino_shdo.h:33`
  `SHOWDUINO_SHDO_MAX_CUES 512` vs `protocol/showduino_timeline_transfer.h:12`
  `MaxCues = 2048` — mismatch unchanged.
- **FastLED — NOT changed here.** `firmware/shared-pixel/ShowduinoLedStrip.h:9-11`
  "Legacy remains the default", `SHOWDUINO_LED_USE_FASTLED` defaults to 0.
- **C05 — present here** (as on the Muse branch): `ShowRuntimeOwner.h:48+`
  `preflight()` with `NODE_NOT_READY` replies. This corroborates the refresh's pending
  C05 flag from an independent branch: the `preflight` gate is in main's ancestry
  (PR #96 era), not a Session 2 invention. It still needs the one provenance diff +
  host-test re-run before reclassification.
- **M09 load-failure recording — ABSENT here.** `tlLoadFailed` occurs on this branch
  only in handover docs (`AUDIT_TRACKER.md`, `KNOWN_ISSUES.md`, Session 2 report).
  No code. That recording exists only on Muse's branch (F-03).

#### 3.1.2 The 9 new ChatGPT commits (the genuinely new work)

| Commit | Subject | Files | What it does |
|---|---|---|---|
| `e5219bc` | Abort interrupted performance on emergency and reject resume after clear | `ShowRuntimeOwner.h`, `test_timeline_runtime.cpp` | `onEmergencyStop()` now `timeline.Stop()` + `rt.aborted = 1` (was pause-and-preserve); `handleResume()` refuses unless state is PAUSED **and** timeline is Paused; `onEmergencyCleared()` targets IDLE/SHOW_LOADED, never PAUSED. Same *rule* as Muse F-03, different mechanism (§5). |
| `da380d9` | Align scene recovery regression with non-resumable emergency abort | `test_scene_recovery.cpp` (3 lines) | Test-only: after clear, state is `SHOW_LOADED` (was PAUSED); asserts `handleResume()` false — "only a deliberate fresh scene start is allowed". |
| `f9330a7` | Persist P4 emergency latch in NVS and restore before accepting show commands | `.ino` (+114), `protocol/showduino_emergency_latch_record.h` (new, 14 lines), `run_tests.sh`, `test_emergency_latch_record.cpp` | NVS latch persist/restore in the `.ino` directly (`Preferences` namespace `sd-estop`, key `state`), with boot-deferral of emergency application (`sBootComplete`, `sEmergencyApplied`, `sLatchPersisted`, retry). Clear path now returns bool, refuses clear if NVS persist of CLEAR fails or the button is active (checked twice). |
| `e002a44` | Add reproducible build-only bench packaging and hash manifest | `tools/release/build_bench_candidate.py` (new, 133 lines), `docs/BENCH_CANDIDATE_BUILD.md` (new) | Script compiles a pinned candidate (arduino-cli core 3.3.12, pinned libs incl. FastLED 3.10.8, Adafruit NeoPixel 1.15.5), SHA-256 manifest, never uploads/erases. **Doc states plainly the script "has not yet been executed against an Arduino toolchain in this review" — no binaries exist from it.** |
| `bcc1c2f` | Disable unfinished Comms remote OTA apply for USB-only bench candidate | `CommsOta.cpp`, `CommsGateway.cpp`, `BENCH_CANDIDATE_BUILD.md` | `kOtaApplyEnabled = false`; `commsOtaRequestApply()` and `commsOtaRunNetJob()` refuse with `OTA_DISABLED_BENCH_USB_ONLY` before maintenance/network; `otaCapable` reported false. Explicitly a bench-candidate mitigation, not a fix: "Do not enable remote apply until manifest authenticity, TLS peer verification and operator authorisation are implemented and tested together." This *supersedes* the refresh's B-OTA-1 framing for this candidate (OTA is off, not merely gated). |
| `0340694` | Pin embedded Studio source in bench packaging and regenerate outside working tree | `build_bench_candidate.py` (+56/−5), `BENCH_CANDIDATE_BUILD.md` | Pins `STUDIO_COMMIT = "a3801d1f13a1bf9caa1690b6b6fc865aad0336f7"` (the website `release-integration` HEAD); regenerates the S3 bundle outside the working tree; raises if the generated Studio commit does not match the pin. |
| `b68a729` | Retain compiled node binaries for bench-only USB flashing | `remaining-active-node-builds.yml` (+4/−1) | CI now uploads `*.bin`, `*.elf`, `flash_args` as artifacts (was "build and partition evidence only"). |
| `5a66412` | Build downloadable USB bench packages for every integration target | `.github/workflows/bench-firmware-packages.yml` (new, 57 lines) | New workflow: 10 targets (p4, director, director-fastled, comms, audio, pixel, emergency, mosfet, lamp-s3, lamp-c3), arduino-cli 1.1.1, uploads package + manifest + `last-build.json` + regenerated header, 14-day retention. **Gated to PRs from exactly `chatgpt/release-integration-20261208`** (`github.head_ref == 'chatgpt/release-integration-20261208'`), so it only ever runs for this branch's PR. No run evidence is visible without `gh`. |
| `c487d22` | Correct bench checklist for actual NO wiring, USB-only build and persisted SHDO path | `docs/handover/BENCH_TEST_CHECKLIST.md` (20 lines) | Rewrites the handover checklist for this candidate: B-EMG-NC-2 → B-EMG-NO-2 (NO momentary, wire break undetectable — matches the refresh's D-8 rewording, done here in code-adjacent docs); B-EMG-6 becomes a documented limitation, not a fail-safe test; B-OTA-1 becomes "remote apply refused with `OTA_DISABLED_BENCH_USB_ONLY`"; B-0-2/B-0-3 downgraded to short acceptance production / persisted canonical file. **See §8 for two errors in this commit.** |

#### 3.1.3 What the firmware branch does NOT contain (checked by file search)

- **No Round 2 headers:** `showduino_cue_dedup.h` ABSENT, `showduino_cue_policy.h`
  ABSENT, `showduino_node_reconcile.h` ABSENT, `showduino_show_clock.h` ABSENT.
  (`showduino_show_runtime.h` PRESENT — it is on main.) So M08 code, WS2 node protocol
  wiring, WS4 cue policy and WS5 validator are all still absent here, exactly as on the
  Muse branch. **This branch is NOT the Round 2 rebase.**
- **No `compileAmbience`** (firmware has no such function; the website side is §3.2.4).
- **No WS2 engine layer** (no `AudioPixelEngine`, lamp `LampEngine` pause files, no
  `showduino_mosfet_engine.h` / `showduino_pixel_defaults.h` changes — all Muse-only).
- **No WS6 bundle regen:** `WebAssets.generated.h` is unchanged vs main, so the S3 bundle
  on this branch is still main's `1f712faafdda` (47 assets), not Muse's `2b4c04cc9e3c`.
  The bench packaging script regenerates it at build time instead (pinned Studio commit),
  which is a different, arguably better, approach — but it has never been executed.
- **No STOMP code, no M21 audio files, no GPIO25 code change** (BoardConfig.h already
  momentary active-LOW on main; the branch does not touch it).

#### 3.1.4 Evidence / CI for the firmware branch

- **None verifiable.** No `gh` access; no check runs could be read. The branch's own
  docs are honest about this: `BENCH_CANDIDATE_BUILD.md` says the packaging script has
  not been executed and "Do not claim that binaries exist until a build succeeds", and
  the workflow only runs on a PR from this branch. The host-test files were touched
  (`test_timeline_runtime.cpp`, `test_scene_recovery.cpp`, `test_emergency_latch_record.cpp`,
  `run_tests.sh` +4 lines wiring the latch-record test) but **no pass/fail counts for this
  branch exist anywhere in the repos**. Do not cite Session 2's 138/536 PASS figures for
  this branch — they describe the Muse branch, a different tree.
- The branch does carry the #97/#98 host-test *code*, whose CI was green on the #97/#98
  PRs in Session 1 — that evidence attaches to those PR heads, not to this rebased tree.

### 3.2 Website `chatgpt/release-integration-20261208` — the second discovery

**HEAD `a3801d1f`, base `06820c8` (= main), 20 ahead / 0 behind main.**

**Structure — two layers:**
1. **Merge `befdf3d` (8 Dec 08:03): "Integrate Studio audit, P4 ambience binding and
   regression CI coverage".** Parents `b76c962` (#103 head) + `7c56114` (#102 head).
   Both parents sit on `muse/audit-highs-website`, so the merge result is: HIGHs website
   branch (= #101's branch content: lamp authoring H09, pixel-line H23, RAM-deploy H21,
   upload-envelope H13, atomic PLAY:VOL/per-clip STOP H19/H06) + #102 + #103. One file
   changed in the merge itself (`tests/studio-firmware-upload-policy.test.cjs` +16 — the
   #102 wiring). **This is ChatGPT doing, on GitHub, the same integration Muse did
   locally in Session 2 (merges `be16c9d`/`cea668e`/`e70ebd5`) — minus Muse's two small
   fixes (see below).** The two integrations were done independently, hours apart, and
   neither knew of the other.
2. **One new commit `a3801d1` (8 Dec 12:01)** — the only new ChatGPT website code since
   Session 2. Diff: 4 files, +46/−29. See §3.2.1.

#### 3.2.1 Commit `a3801d1` — genuinely new work, missed by all Muse audits

"Align Studio wire-byte and SHDO limits; refuse oversize P4 preparation":

- **UTF-8 wire-byte counting (new, correct, and absent from Muse's branch).**
  `js/studio-deploy.js` gains `wireBytes()` (`TextEncoder`) and uses it wherever the P4's
  63-byte command limit is enforced: `addCommand()` now rejects on UTF-8 **bytes**, not
  JS UTF-16 code units, and `uploadEnvelopeAllowed()` likewise. New tests: 63 ASCII bytes
  pass, 28×`é`+`x` (= 63 UTF-8 bytes) passes, 29×`é` (= 58 chars but 64 bytes) is refused.
  Muse's branch still counts characters — a non-ASCII command of ≤63 chars but >63 bytes
  would pass Studio and be refused/truncated by the P4. This is a real, small, correct fix.
- **CR/LF/NUL rejection (new).** `addCommand()` and `uploadEnvelopeAllowed()` now refuse
  `\r`, `\n`, `\x00` anywhere in a command (tests added for terminal newline and NUL).
  Muse's branch only checks `\r\n` in the envelope path.
- **Oversize-P4-preparation refusal (new implementation, narrower than Muse's).**
  `assertP4ExportSize(shdo)` throws the `fileBytes` problem detail; called in the deploy
  path when the browser does not allow direct local send. Tests assert it throws
  `/Persist to SD accepts up to/` for a 49,152 B metadata blob and does not throw for `{}`.
  **Comparison with Muse's guard:** Muse's `618971d` throws inside `exportCurrentProject()`
  in `js/studio-projects.js`, i.e. on every export path. ChatGPT's guard lives in
  `js/studio-deploy.js` and is reached only on the deploy path's non-direct-send branch;
  `js/studio-projects.js` on this branch is **unchanged vs main** — the old
  warn-and-download compact fallback (`:571`) is still there. The two guards are
  complementary in coverage, not identical; a merge needs one guard in the export path
  (Muse's) plus the deploy-path assert (ChatGPT's), or a single guard both call.
- **L12 fixed independently (duplicate of Muse's fix).** `CUES_PER_CLIP` mosfet 3 → 2
  (`js/studio-firmware-limits.js:44`, with the comment "MOSFET emits an initial command
  plus at most one end OFF/fade; never three") + a new limits test asserting 4 estimated
  cues for 2 MOSFET clips. Same fix Muse made in `582914c`, different commit, same value.
- **Wording changes with a cross-repo claim:** the H13 comment block in `studio-deploy.js`
  ("FIRMWARE HALF STILL OPEN…") is deleted and replaced with "The integrated firmware
  policy admits these same families". That claim is **true on ChatGPT's firmware
  `release-integration` branch** (§3.1.1) but is asserted here in a website test file
  (`studio-firmware-upload-policy.test.cjs`: "The integrated firmware policy admits these
  same families; hardware execution remains a separate bench test") with no cross-repo
  evidence in this repo. It is also now **inconsistent with the Muse branch**, where the
  firmware half genuinely is still open. If the two website branches merge, the comment
  must be resolved against whichever firmware branch is the integration target.
- **Cue-cap wording:** `studio-firmware-limits.js` messages now distinguish "authored
  clips" / "SHDO compilation accepts up to" from "indexed timeline transport capacity"
  — a correct clarification of the C-1 512-vs-2048 distinction, but it does **not** resolve
  C-1 (no cap value changed).

#### 3.2.2 What is NOT in the website branch (vs Muse's branch)

- **M14 NOT fixed.** `tests/studio-shdo-v2.test.cjs:92` still asserts
  `cmd.length <= 100` (Muse's branch has `<= 63`). Still open here.
- **Muse's export oversize guard NOT present** (`studio-projects.js` unchanged — see above).
- **No `compileAmbience`.** `git grep compileAmbience` on the branch returns nothing.
  Time Machine still fails RAM deploy on its 5 ambience clips here; the RAM-deploy test
  still asserts 3-of-4. **This branch is NOT the Round 2 rebase either.**
- **#103 `ok === false` assertion NOT flipped** — `tests/studio-shdo-v2.test.cjs:143`
  still asserts `compileShdoForStage(implicitNodeDoc).ok === false` ("Do not widen the RAM
  deployment policy"). Correct on this base (no `compileAmbience`); flip only at the
  Round 2 rebase, as the register already records.
- **No validator / cue-policy files:** no `js/showduino-cue-policy.js`, no
  `js/studio-validator.js`, no `tools/shdo-validator/`. WS4/WS5 absent here too.

#### 3.2.3 Evidence / CI for the website branch

- None verifiable for the merged branch or for `a3801d1` specifically (no `gh`).
  The #102 (4/4) and #103 (8/8) CI figures from Session 1 attach to those PR heads.
  The merge `befdf3d` and commit `a3801d1` have **no recorded CI run**. The new tests in
  `a3801d1` were not run in this pass (read-only audit; and running them would be a
  node-test execution needing approval scope).

### 3.3 Firmware `docs/gpio25-wiring-2026-12-08` — small, correct, merge-ready

**HEAD `bd7fe04`, base `3f17752` (= main), 2 ahead / 0 behind. Docs-only, 2 files,
+3/−1.**

- `7bd35f0` (8 Dec 22:53): `docs/comms-ota.md:108` — **YES, it fixes the wrong wording.**
  "P4 GPIO25 hardwired NC remains independent of Comms." →
  "P4 GPIO25 uses the installed normally-open momentary button to ground (active LOW,
  internal pull-up), confirmed by the owner on 7 December 2026. It remains independent of
  Comms. An open or cut wire reads HIGH and does not assert Emergency; this is not a
  fail-safe safety loop. Use independent safety isolation and verify continuity before
  commissioning." + link to `handover/NEXT_ACTIONS.md` §13. This is exactly the fix the
  tracker and the refresh flagged as outstanding.
- `bd7fe04` (8 Dec 22:54): `docs/manual/SHOWDUINO_USER_MANUAL.md` — adds an "8 December
  2026 status note" with the same NO/active-LOW wording, the cut-wire limitation, and a
  caution that "Candidate-only changes (including persistent Emergency latch and remote
  pause work) are not established operating behaviour on main" (true and worth keeping).
- **Merge readiness: ready.** Based on current main, no code, no conflicts with any
  branch (no other branch touches these lines), no test evidence needed beyond a docs
  read. It can merge to main independently of everything else, before or after the
  release-integration branches. The only caveat: the `NEXT_ACTIONS.md` anchor it links
  to should be verified to exist on main (it was merged in PR #100, so it should — spot
  check at merge time, not a blocker).

### 3.4 The three "orphan" branches — all already in main (prior audits wrong)

These were listed as "orphan ChatGPT branches never inspected" / "unmerged as far as
main's log shows". All three are ancestors of main; the branch tips are contained in main
history. The error came from inspecting each branch's README in isolation instead of
running `git merge-base --is-ancestor`:

| Branch | Tip | Merged into main via | Evidence |
|---|---|---|---|
| `chatgpt/status-colour-c3-recovery` | `03977d35` | **PR #20**, merge `6242927` "Merge PR #20: Harmonise Showduino status colours and Emergency indication" | `merge-base(main, branch) == 03977d35`; `branch --contains 03977d35` lists main and many descendants; log shows the harmonisation commits + "Make Emergency white bypass cosmetic brightness" (`03977d3`, `ee44589`) in main's history. Content: `docs/status-colour-standard.md` (new, 64 lines), status-colour harmonisation across Director/MOSFET/Comms, Emergency-white bypass of cosmetic brightness. **Nothing further to merge; do not recommend merging it.** The refresh's "MOSFET listed as Planned" note came from reading a stale README snapshot, not the branch tip. |
| `chatgpt/configurable-showduino-target` | `02814463` (18 Sep 2026) | **PR #46**, merge `a667381` | Ancestor of website main; 5 commits (`fcb2c3a`–`0281446`): configurable local Showduino target, API client use, probing, setting + connection test. Already live on main. |
| `chatgpt/fix-build-show-controls` | `37a2f1da` (18 Sep 2026) | **PR #45**, merge `9e6e6cb` | Ancestor of website main; Build Show interaction regression fix on top of the Studio Build Show revamp. Already live on main. |

**Consequence:** there are no uninspected orphan ChatGPT branches left. The only
unmerged ChatGPT branches in either repo are the two `release-integration` branches,
`docs/gpio25-wiring-2026-12-08`, and the previously verified #98/#99/#102/#103 PR branches.

### 3.5 Previously verified ChatGPT PRs — status update

| PR | Branch | Head | What the Muse audits already knew | What is new here |
|---|---|---|---|---|
| #98 (firmware) | `chatgpt/muse-director-retry-tests-20261207` | `89048351` | Test-only harness repair; host-checks green (Session 1). | Its content is now merged into `release-integration` (`59fb9bb`). The refresh's "page shows Merged" is still **unconfirmed** — if #98 was merged, it was into a non-main branch (main's log has no #98 merge commit), and `release-integration` is a plausible destination, but that is inference, not evidence. Needs authed `gh`. |
| #99 (firmware) | `chatgpt/pre-muse-integration-register-20261207` | `49a2e2c1` | Docs-only register; no check runs. | Nothing new. Superseded as a live document by the merged handover register (which already incorporates its corrections). Do not merge as a competing register; the reconciled register is the one on main. |
| #102 (website) | `chatgpt/muse-studio-regression-suite-20261207` | `7c561149` | 4/4 CI; wires 3 suites into `validate-studio`. | Its content is now merged into website `release-integration` (`befdf3d`), independently of Muse's Session 2 local merge. |
| #103 (website) | `chatgpt/explicit-p4-ambience-binding-20261207` | `b76c9624` | 8/8 CI; `p4-ambience` binding fix. | Same — also inside website `release-integration`. The `ok === false` assertion remains unflipped on both integrations, correctly. |

## 4. What ChatGPT completed that was absent from the previous Muse audits

Numbered findings, strongest first. "Absent" means no Muse audit report, tracker row, or
register entry described it — not merely that it was unmerged.

1. **A complete, current-main integration of the #97 HIGHs firmware branch (+ #98).**
   Firmware `release-integration` (`59fb9bb`) is the first branch anywhere that holds the
   #97 fixes on top of post-PR-#100 main. Muse's audits knew #97's *content* from GitHub
   but had no integration candidate for it; the tracker listed C01/H02/H06/H12/H13/H18/
   H19/H24 as UNRESOLVED because nothing held them on a current base. This branch changes
   the *integration* picture (not the bench-verification picture — still 0 verified).
   Strongest evidence: merge commit `59fb9bb` with parents `855b222` + `8904835`; diff
   vs main 59 files; H13 firmware policy verified in source at
   `protocol/showduino_web_timeline_upload_policy.h:49-53`.
2. **The H13 firmware half (upload-policy widening) actually exists on a branch.**
   The tracker says "firmware half still open" — true on Muse's branch, **false on
   ChatGPT's firmware branch**. If this branch is the integration vehicle, H13 can move
   to FIXED—AWAITING HARDWARE VERIFICATION (website half + firmware half, host tests +
   bench outstanding), not merely PARTIALLY FIXED.
3. **An independent emergency-latch persistence implementation (NVS) with a different
   fail-safe policy.** `f9330a7` + `protocol/showduino_emergency_latch_record.h`:
   erased/absent/unknown NVS record **boots latched** (`showduinoEmergencyRecordRequiresLatch`
   returns true for anything except an explicit CLEAR record `0xa5`). Muse's F-02 does
   the opposite on first boot / corrupt record (not latched, storeFault set). Both cannot
   land. This is new code the Muse audits never saw, and it forces a founder decision
   (§5, conflict C-1). Evidence: header file quoted verbatim in §3.1.2; `.ino` diff
   `f9330a7` (boot-deferral, persist-on-assert, bool clear path).
4. **Emergency abort + RESUME refusal implemented independently (same rule, different
   mechanism).** `e5219bc` + `da380d9`: `timeline.Stop()` + `rt.aborted = 1` on emergency;
   resume requires PAUSED state *and* Paused timeline; clear lands in SHOW_LOADED, never
   PAUSED. Muse F-03 reaches the same rule via `emergencyInvalidatedPerformance`. The
   *rule* is now corroborated by two independent implementations; the *mechanism* must
   still be chosen (§5, conflict C-2).
5. **Remote OTA apply disabled for the bench candidate.** `bcc1c2f`:
   `kOtaApplyEnabled = false`, `OTA_DISABLED_BENCH_USB_ONLY`, `otaCapable: false`. The
   Muse audits recorded OTA as "unsafe, uncalled stub + entry gate" and B-OTA-1 as a test
   expected to fail; ChatGPT's answer for the February candidate is to switch OTA off
   entirely and flash by USB. That is a deliberate scope decision, not a security fix —
   TLS/auth/signature gaps remain for any later re-enable.
6. **Reproducible USB bench packaging (script + workflow), pinned to the website
   integration HEAD.** `tools/release/build_bench_candidate.py` (184 lines),
   `.github/workflows/bench-firmware-packages.yml` (10 targets), `b68a729` binary
   retention. New capability, absent from all Muse work. **Caveat, stated in its own
   docs: never executed; no binaries, no CI run evidence.** It is a plan + code, not a
   proven build.
7. **Bench checklist corrected for the confirmed wiring (NO momentary) and the USB-only
   candidate.** `c487d22`: B-EMG-NC-2 → B-EMG-NO-2, B-EMG-6 reworded as a documented
   limitation, B-OTA-1 rewritten for disabled OTA. This implements the refresh's D-8
   rewording in the handover checklist — on ChatGPT's branch, not on main. (Two errors
   in the same commit — see §8.)
8. **UTF-8 wire-byte command limits + CR/LF/NUL rejection in Studio.** Website `a3801d1`:
   63 **bytes**, not characters; tests for multi-byte `é`. A genuine correctness fix
   Muse's branch does not have.
9. **An independent oversize-export refusal (deploy-path) + independent L12 fix.**
   Website `a3801d1`: `assertP4ExportSize()` and mosfet `CUES_PER_CLIP` 3 → 2. Duplicates
   Muse's L12 exactly; the oversize guard overlaps Muse's guard with different coverage
   (§3.2.1).
10. **The GPIO25 docs fix.** `docs/gpio25-wiring-2026-12-08` fixes `docs/comms-ota.md`
    (the exact line the tracker flagged) plus a user-manual status note. Small, correct,
    ready.
11. **Correction to the record: three "orphan" branches are already merged** (§3.4).
    The Muse audits carried them as uninspected/unmerged; they are in main via PRs
    #20 (firmware), #45 and #46 (website). No action remains on them.
12. **C05 corroboration.** `preflight()` + `NODE_NOT_READY` exists on ChatGPT's firmware
    branch too, independent of Muse's branch — strengthening the refresh's "likely
    FIXED—AWAITING" flag (still needs the provenance diff + test re-run).

## 5. Conflicts and duplicates — ChatGPT branches vs Muse branches

"Conflict" = same file/function changed differently, or two incompatible policies.
"Duplicate" = same fix in two places (harmless if identical, needs picking one).

| # | Area | ChatGPT side | Muse side | Verdict |
|---|---|---|---|---|
| C-1 | **Emergency-latch unknown-record policy** | `showduino_emergency_latch_record.h`: erased/absent/unknown → **boots latched**; clear requires explicit CLEAR record + verified NVS write | `protocol/showduino_emergency_latch.h` + `EmergencyLatchStore`: first boot → not latched; corrupt record → **not latched**, storeFault set (deliberate fail-visible, anti-brick) | **CONFLICT — founder decision required.** ChatGPT's policy is fail-safe (a wiped NVS can never silently clear an emergency) but bricks a fresh board into emergency until a Director clear; Muse's is fail-operational on first boot. Also different storage: ChatGPT writes in the `.ino` (`sd-estop`/`state`, raw `Preferences`); Muse has a store interface (`EmergencyLatchStore`) with a RAM fake for host tests. The two stores use **different namespaces/keys** — landing both would double-persist inconsistently. Pick ONE latch implementation, ONE namespace, ONE unknown-record policy before any merge. |
| C-2 | **Emergency abort / RESUME refusal mechanism** | `ShowRuntimeOwner.h` (`e5219bc`): `onEmergencyStop` does `timeline.Stop()` + `rt.aborted = 1`; resume gated on state PAUSED **and** timeline Paused; clear → SHOW_LOADED | `ShowRuntimeOwner.h` (F-03): `emergencyInvalidatedPerformance` flag; resume refused while flag set; `onEmergencyCleared()` → safe IDLE/SHOW_LOADED; timeline position handling differs | **CONFLICT (same file, overlapping hunks; same rule, different mechanism).** Textual merge conflict is certain (both rewrite `handleResume`, `onEmergencyStop`, `onEmergencyCleared`). Semantic difference: ChatGPT **destroys** the paused timeline position (`Stop()`); Muse preserves the flag model. Choose one mechanism; do not merge both. Note the refresh's residual observation (Muse `handleRun()` resume-from-PAUSED path relies on `onEmergencyCleared()` forcing IDLE) does not apply the same way to ChatGPT's version, which gates on the timeline state instead. |
| C-3 | **Bench checklist** | `docs/handover/BENCH_TEST_CHECKLIST.md` (`c487d22`): rewritten for NO wiring, USB-only, persisted-SHDO path; B-0-2/B-0-3 downgraded; B-EMG-6 as limitation | Handover checklist on main (PR #100, as merged 8 Dec) + Muse's local Session 2 notes; refresh D-8 proposes rewording B-EMG-6 the same way | **CONFLICT (same file, divergent edits) + content disagreement.** The NO-wiring/B-EMG-6/OTA parts agree in direction; the B-0-2/B-0-3 downgrade ("Time Machine uses onboard ambience, so the current legacy RAM upload intentionally does not support it") **contradicts** the Round 2 4-of-4 RAM-deploy goal and the register's step-5 expectation. Do not take `c487d22` wholesale; cherry-pick the wiring/OTA/B-EMG-6 parts and decide B-0-2/B-0-3 explicitly. |
| C-4 | **Integration vehicle** | Firmware `release-integration` = #97 + #98 on current main + 9 new commits; website `release-integration` = HIGHs + #102 + #103 on current main + `a3801d1` | Muse `muse/dev-integration-2026-12-07` (F-01–F-04, WS2 engine, WS3 spec, WS6 bundle `2b4c04cc9e3c`) and `muse/dev-studio-integration-2026-12-07` (#101 + #102 + #103 + M14/L12/guard) | **CONFLICT (parallel integrations of overlapping work).** The two firmware branches share 12 changed files (§5.1); the two website branches overlap on every HIGHs/#102/#103 file plus the guard area. Neither contains the other's unique work. A merge must pick one vehicle per repo and port the other's unique commits onto it — see §7. |
| C-5 | **Oversize-export guard (website)** | `assertP4ExportSize()` in `js/studio-deploy.js`, deploy-path only, non-direct-send branch | Throw inside `exportCurrentProject()` in `js/studio-projects.js` (`618971d`), every export path | **DUPLICATE with different coverage.** Keep Muse's export-path guard as the primary; keep or drop ChatGPT's deploy-path assert after checking it is reachable on the merged tree. Do not present either as covering the other's path. |
| C-6 | **L12 mosfet CUES_PER_CLIP** | `a3801d1`: 3 → 2 + new test (4 cues for 2 clips) | `582914c`: 3 → 2 | **DUPLICATE — identical value.** Pick either commit; no semantic conflict. |
| C-7 | **H13 website half** | `a3801d1` deletes the "FIRMWARE HALF STILL OPEN" comment, asserts the integrated firmware policy admits the families | Muse branch keeps the comment (true on Muse's firmware branch) | **CONFLICT (comment/test assertion vs reality, branch-dependent).** The assertion is true only against ChatGPT's firmware branch. Resolve against the chosen firmware vehicle (§7). |
| C-8 | **Emergency white / status colours** | `status-colour-c3-recovery`: Emergency white bypasses cosmetic brightness | Muse WS1/WS2 pixel work touches emergency pixels (`emergencyPixelsSetWhite()`, `showPixelsOnEmergency`) on the local branch | **No live conflict** — ChatGPT's work is already in main (§3.4); Muse's branch is based on main, so it already contains it. Listed only to close the question. |
| C-9 | **S3 bundle strategy** | Bench packaging regenerates the bundle at build time from pinned Studio `a3801d1`; source tree keeps main's bundle `1f712faafdda` | Muse WS6 regenerated `WebAssets.generated.h` in-tree (bundle `2b4c04cc9e3c`, 44 assets) | **CONFLICT of approach, not of bytes.** ChatGPT's "regenerate outside the working tree, never commit the generated header" avoids the generated-file merge trap the register warns about (item 13); Muse's in-tree regen is what the S3 reflash (B-S3-1) currently points at. If ChatGPT's vehicle wins, B-S3-1 must be re-pointed at the packaging output, and the in-tree `WebAssets.generated.h` must be regenerated from the merged tree, not merged. |
| C-10 | **M08 / WS3** | Spec only, by reference: checklist B-M08-1 cites `docs/node-reconciliation-protocol.md` (which exists on main via PR #100) but **no M08 code** | Spec only on Muse's branch too (`f15414f`); code blocked on Round 2 rebase on both sides | **No conflict — shared absence.** Both sides agree M08 code is blocked; neither has it. |

### 5.1 Files changed on BOTH the Muse firmware branch and ChatGPT's firmware branch (vs main)

12 files — these are the certain textual-conflict set if the branches are ever merged
together: `EstopPixelProtocol.cpp`, `EspNowTransport.h`, `ShowRuntimeOwner.h`,
`ShowduinoStageEngineP4.ino`, `WebApiHandlerBase.h`, `test_timeline_delivery.cjs`,
`run_tests.sh`, `test_scene_recovery.cpp`, `test_shdo.cpp`, `test_timeline_runtime.cpp`,
`overlay-differences.md`, `studio.html`. (Note: `studio.html` appears because both
branches touch the C07 overlay convergence from different bases — Muse's branch deletes
overlay files via WS6, ChatGPT's via #97; the end states should be compared, not
auto-merged.)

### 5.2 Website overlap (Muse branch vs ChatGPT website branch)

Every HIGHs/#102/#103 file overlaps (`studio-deploy.js`, `studio-package.js`,
`studio-firmware-limits.js`, `shdo_model.js`, `showduino-pixel-authoring.js`,
`showduino-pixel-constants.js`, `studio-v4.js`, all four fixture `.shdo` files, and the
five test files). Divergent lines are concentrated in: `studio-deploy.js` (wire-bytes +
`assertP4ExportSize` + H13 comment), `studio-firmware-limits.js` (L12 + cue-cap wording),
`studio-shdo-v2.test.cjs` (M14 `<=100` vs `<=63`), and `studio-projects.js` (Muse guard
vs ChatGPT untouched).

## 6. Audit-item impact — what would move if the ChatGPT branches landed

Assessment only — **no reclassification is made here**; reclassification needs host-test
re-runs and (for FIXED—AWAITING) bench proof, per the tracker's rules. "Moves" means the
code would then exist on an integration branch based on current main.

| Item | On Muse branch | On ChatGPT `release-integration` | If ChatGPT branch lands (with tests re-run) |
|---|---|---|---|
| C01 | FIXED—AWAITING (F-04 retry + indexed transfer) | Retry + receipts + transfer tests present via #97 layer | Stays FIXED—AWAITING; evidence base changes (rebased tree) |
| C05 | Likely FIXED—AWAITING (pending provenance diff) | `preflight()` + `NODE_NOT_READY` present | Corroborated; same pending step |
| C07 | PARTIALLY FIXED (bundle regen, reflash outstanding) | Overlay convergence + drift tool present; drift check **unwired**; bundle still main's | Would need the drift-check workflow wiring + a bundle decision (§5 C-9) before it matches Muse's partial |
| H02, H06, H12, H19 | UNRESOLVED | Code present via #97 layer | Would move to FIXED—AWAITING (host tests + bench outstanding) — **4 HIGHs move at once** |
| H13 | PARTIALLY FIXED (website half only) | **Both halves present** (website widened + firmware policy widened) | Would move to FIXED—AWAITING (host tests + bench outstanding) |
| H18 | UNRESOLVED | Timeline-transfer tests present via #97 | Would move to FIXED—AWAITING (tests only — bench still needed) |
| H20 | UNRESOLVED | **Still dead** (workflow unchanged) | No move |
| H21 | PARTIALLY FIXED (3-of-4) | 3-of-4 (no `compileAmbience`) | No move |
| H24 | PARTIALLY FIXED (WS2 engine layer, wiring blocked) | #97 P4-local pause freeze + StartAt reconstruction; **no** WS2 engine layer | Partial in a different place; the two partials are complementary, not interchangeable |
| H09, H10, H23, M14, M29, L12 | FIXED—AWAITING (website branch) | H09/H10/H23 present; **M14 still open** (`<=100`); M29 not present on website branch; L12 fixed by `a3801d1` | M14 would regress if the website branch replaced Muse's without porting `582914c`; L12 would hold either way |
| M09 | PARTIALLY FIXED (load-failure recording) | **Recording absent** | Would regress to UNRESOLVED (dedup still Round 2) if ChatGPT's firmware branch replaced Muse's without porting F-03's recording |
| M08, WS4, WS5, C03, C04, C06 | UNRESOLVED | Still absent | No move on either side |
| M21 | BLOCKED | Still blocked (no audio files) | No move |
| SUS-06 / GPIO25 docs | Doc fix outstanding | **Fixed** by `docs/gpio25-wiring-2026-12-08` | Doc row closes when that branch merges |
| OTA (G-OTA-2 / B-OTA-1) | Unsafe; entry gate only | **Apply disabled** for the bench candidate | B-OTA-1's expectation changes (refusal by disablement, not by gate); underlying TLS/auth/signature gaps unchanged |

Net: landing ChatGPT's two `release-integration` branches (with tests re-run) would move
**H02, H06, H12, H13 (to full), H18, H19** toward FIXED—AWAITING and close the GPIO25
doc row — but would **lose** Muse's F-02/F-03 latch + invalidation, M09 recording, WS2
engine layer, WS6 bundle, M14, and the oversize guard unless those are ported first.
Neither branch alone is the integration candidate.

## 7. Merge readiness per ChatGPT branch, and order

**General:** no ChatGPT branch has verifiable CI on its own HEAD (no `gh`), no host-test
run on its rebased tree, and no firmware compile anywhere. Nothing below is "merge to
main now" except the docs branch. All merges need Toby's approval; none is authorised here.

| Branch | Readiness | What must happen first | Order |
|---|---|---|---|
| `docs/gpio25-wiring-2026-12-08` | **READY** — merge to main any time | Verify the `NEXT_ACTIONS.md` anchor exists on main (expected: yes, PR #100). No tests needed (docs-only). | 1st — independent; do it first, it unblocks nothing else but closes a flagged doc error. |
| Website `chatgpt/release-integration-20261208` | **NEEDS REWORK (small)** — mergeable to a website integration branch, not to main as-is | (a) Run the website suite on its HEAD (7 commands incl. the new `a3801d1` tests) and confirm green; (b) port Muse's `582914c` (M14 `<=63`) and the `exportCurrentProject` oversize guard (`618971d`) onto it, or port `a3801d1` onto Muse's website branch — pick one vehicle (§7.1); (c) resolve the H13 comment (C-7) against the chosen firmware vehicle; (d) confirm PR state via authed `gh` (does a PR exist for this branch? what number? — the firmware checklist's "PR #101" citation is not reliable, §8). | 2nd — after the docs branch; website work is independent of firmware. |
| Firmware `chatgpt/release-integration-20261208` | **NEEDS REWORK (substantial)** — the most valuable branch and the hardest merge | (a) **Founder decision C-1 (latch policy)** — ChatGPT fail-safe-latched vs Muse fail-operational (§5); pick one latch implementation + namespace before touching `ShowRuntimeOwner.h`/`.ino`; (b) **pick one RESUME-refusal mechanism** (C-2); (c) port Muse's F-02/F-03 (or their equivalents), M09 recording, WS2 engine layer, WS6 bundle decision (C-9) onto it, OR port ChatGPT's 9 commits onto Muse's branch — pick one vehicle (§7.1); (d) run director (138) + production (536) host suites on the merged tree and confirm counts; (e) run the bench-packaging script once against a real Arduino toolchain and confirm a manifest + binaries (its own docs say this has never happened); (f) confirm PR state via authed `gh`; (g) H20 workflow files still missing — decide PR #92 vs manual install separately (unchanged). | 3rd — after the website branch (independent repos, but firmware is the critical path); do not merge to main until (a)–(d) are done. |
| `chatgpt/status-colour-c3-recovery`, `chatgpt/configurable-showduino-target`, `chatgpt/fix-build-show-controls` | **NOTHING TO DO — already in main** | None. Do not open PRs for them; do not list them as unmerged in future audits. | — |
| #98 / #102 / #103 branches | **Superseded as merge vehicles** by the two `release-integration` branches (which contain their content on current bases) | If the `release-integration` branches are the vehicles, #98/#102/#103 should be closed as superseded once the integrations land (verify via authed `gh` that #98/#99's "Merged" page text is or isn't real first). If the Muse branches are the vehicles instead, #98 → #97's branch and #102/#103 → #101's branch per the register still stands. | Per chosen vehicle. |
| #99 branch | **Do not merge** as a competing register | The reconciled register is already on main (PR #100). | — |

### 7.1 Recommended vehicle choice (for the parent/coordinator to decide with Toby)

- **Website: ChatGPT's `release-integration` is the better vehicle.** It is based on
  current main (0 behind), contains HIGHs + #102 + #103, and adds the wire-byte fix and
  L12. Port Muse's two small commits (`582914c` M14/L12 — L12 already there, so really
  just M14 — and `618971d` oversize guard) onto it. One evening's work, then test.
- **Firmware: no clean winner — decide on the latch question first.** ChatGPT's branch
  has the better base (current main, #97 integrated, H13 firmware half, OTA disable,
  bench packaging) and is the only branch that can produce a bench candidate end-to-end.
  Muse's branch has the better emergency implementation (store interface, host-tested
  latch suite 53/0, M09 recording, WS2 engine layer, WS6 bundle). The merge is really:
  take ChatGPT's branch as the base, port F-02/F-03 (adapted to the chosen latch policy),
  M09 recording, WS2 engine layer and the WS6 bundle decision onto it, then re-run host
  tests. That is a real integration task, not a fast-forward.
- **Do not merge either `release-integration` branch into main until its PR exists and
  its checks are green** — the bench-packaging workflow only runs on a PR from that
  branch, so the PR is the mechanism by which the candidate gets built.

## 8. Errors and misleading claims found in the ChatGPT work (do not propagate)

1. **Firmware checklist `c487d22` cites "PR #101" for the firmware candidate**
   ("use the exact successful candidate commit from PR #101
   (`chatgpt/release-integration-20261208`)… Download the corresponding USB bench package
   from the [PR checks](https://github.com/sumkindafreak/new_showduino/pull/101/checks)").
   Firmware PR #101 is not established to exist (firmware PRs in this programme are
   #97/#98/#99/#100); #101 is the *website* HIGHs PR number. The branch's PR number (if
   a PR exists at all) is unknown and unverifiable without `gh`. Do not cite "PR #101"
   for firmware, and do not download anything from that link until its existence is
   confirmed.
2. **`c487d22` downgrades B-0-2/B-0-3** ("Time Machine uses onboard ambience, so the
   current legacy RAM upload intentionally does not support it"; "Run the short acceptance
   production… Use the full production only after this passes"). That writes off the
   Round 2 4-of-4 RAM-deploy goal (H21) as intentional. It may be a pragmatic bench
   sequencing choice, but it is presented as a property of the candidate, not as a
   decision. Needs an explicit founder/coordinator decision, not silent adoption.
3. **`c487d22` rewrites the checklist status line** to call the handover checklist
   "Historical… revised for the 2026-12-08 integration candidate" and cites
   `docs/manual/SHOWDUINO_BENCH_RESULT_RECORD.md` for "individual earlier hardware
   passes". That record file's existence/content was not verified in this pass; do not
   treat the citation as evidence of recorded passes.
4. **Website `a3801d1` test comment asserts "The integrated firmware policy admits these
   same families"** — true only against ChatGPT's firmware branch, not against main or
   Muse's branch. It is a cross-repo assertion sitting in a website test file with no
   mechanism to verify it. Flag at merge time (§5 C-7).
5. **Bench-packaging docs are honest, but the branch's framing invites over-reading:**
   the workflow is named "Bench firmware packages", the checklist says "use the exact
   successful candidate commit", yet no build has ever succeeded and no package exists.
   Until the workflow runs green on a real PR, "bench candidate" means "candidate *to
   be built*", not a built candidate.
6. **The `docs/gpio25-wiring` user-manual note is fine, but its phrase "current integrated
   hardware acceptance remains outstanding"** is a status claim about hardware that this
   docs branch cannot itself verify — true per the audit record, but keep it attributed
   to the audit, not to the branch.

## 9. What ChatGPT did NOT do (still open, both repos)

- **No Round 2 rebase** on either branch (no `cue_dedup` / `cue_policy` / `show_clock` /
  `node_reconcile` headers; no `compileAmbience`; RAM deploy still 3-of-4).
- **No WS4 cue-policy code and no WS5 validator code** anywhere in ChatGPT's work.
- **No H20 fix** (dead P4 workflow, stale `embed-s3-studio.yml` pin, no drift-check wiring).
- **No C-1 decision** (512 vs 2048 unchanged on both branches).
- **No FastLED migration** (NeoPixel still the default on both branches).
- **No STOMP code, no M21 audio files, no new bench evidence** (0 bench passes anywhere,
  unchanged).
- **No fix for M14** on the website branch; **no M09 recording** on the firmware branch;
  **no WS2 engine layer / WS6 bundle** on the firmware branch.

## 10. Sources

- Firmware clone `~/workspace/showduino-dev/new_showduino`: `git log`/`diff --stat`/`diff`/
  `show`/`grep`/`merge-base` on `origin/chatgpt/release-integration-20261208`
  (`c487d22`), `origin/docs/gpio25-wiring-2026-12-08` (`bd7fe04`),
  `origin/chatgpt/status-colour-c3-recovery` (`03977d35`),
  `origin/chatgpt/muse-director-retry-tests-20261207` (`89048351`),
  `origin/chatgpt/pre-muse-integration-register-20261207` (`49a2e2c1`),
  `origin/muse/audit-highs-firmware` (`125f9ad`), `muse/dev-integration-2026-12-07`
  (`b846e95`), `origin/main` (`3f17752`).
- Website clone `~/workspace/showduino-dev/showduino.com`: same commands on
  `origin/chatgpt/release-integration-20261208` (`a3801d1f`),
  `origin/chatgpt/configurable-showduino-target` (`02814463`),
  `origin/chatgpt/fix-build-show-controls` (`37a2f1da`),
  `origin/chatgpt/explicit-p4-ambience-binding-20261207` (`b76c9624`),
  `origin/chatgpt/muse-studio-regression-suite-20261207` (`7c561149`),
  `origin/muse/audit-highs-website` (`03c060de`), `muse/dev-studio-integration-2026-12-07`
  (`618971d`), `origin/main` (`06820c8`).
- Prior reports: `AUDIT_REFRESH_2026-12-09.md`, `handover-docs/AUDIT_TRACKER.md`,
  `handover-docs/INTEGRATION_REGISTER.md`, `SESSION_2_IMPLEMENTATION_REPORT_2026-12-08.md`.
- Merge evidence for §3.4: firmware merge `6242927` (PR #20); website merges `a667381`
  (PR #46) and `9e6e6cb` (PR #45) — all read from main's own log, no `gh` needed.

# SHOWDUINO — FULL WORKSPACE HANDOVER

**Assembled:** Friday 2026-12-04, from the live workspace at `/home/hatch/workspace`.
**Reason:** remaining Showduino development is transferring from Muse to ChatGPT.
**State at handover:** all development stopped at Toby's request (2026-12-04 11:23 GMT, Round 3 stopped mid-program; handover requested 11:39 GMT). Nothing was merged, pushed, reset, deleted or overwritten while assembling this archive. No branch was modified. No subagents are running.

**Audit score (verified, Round 2): 74 FIXED / 2 PARTIAL / 1 NOT FIXED / 0 UNVERIFIED** of the audit's 77 confirmed defects. Round 3 claims are NOT folded into this score — five Round 3 workstreams finished but were never integrated or independently verified, and two were cancelled. See §3.
**Verdict: NOT READY for February 2027.** No bench test has passed on real hardware anywhere in this workspace. Do not treat any software change here as production-ready until the bench checklist passes.

**Remotes:** firmware `https://github.com/sumkindafreak/new_showduino` · website `https://github.com/sumkindafreak/showduino.com`
**Open draft PRs (unmerged):** firmware #97 (`muse/audit-highs-firmware`), website #101 (`muse/audit-highs-website`).
**Merged into main 2026-12-03:** firmware PR #96 (22:28:15 GMT), website PR #100 (22:27:56 GMT).

---

## 1. Repository locations

**Packaging method (safe, read-only handover, 2026-12-04):** at Toby's request this archive was rebuilt without any `.git` directories. Repository history and all branch references are preserved as **Git bundles** in `git-bundles/` (one `.bundle` per repo — each verified with `git bundle verify`). Working trees are included as plain source files (no `.git`). No executable Git hooks are included. No repository scripts, hooks, builds or tests were executed while assembling the archive, and no branches were merged, pushed, reset or deleted. An earlier build of this archive that contained complete `.git` directories (including hooks) was superseded and replaced by this one.

Archive layout (top level):

| Path in archive | What it is |
|---|---|
| `HANDOVER.md` | This file. |
| `new_showduino/` | Firmware source as plain files — the working tree of `showduino-review/fix-highs/new_showduino`, checked out on `muse/audit-highs-firmware` @ `84183d3`, clean. No `.git` — history is in `git-bundles/firmware-hub.bundle`. |
| `showduino.com/` | Website source as plain files — the working tree of `showduino-review/fix-highs/showduino.com`, checked out on `muse/audit-highs-website` @ `84c7251`, clean. No `.git` — history is in `git-bundles/website-hub.bundle`. |
| `git-bundles/` | 15 verified Git bundles (757 MB total), one per repo/clone, each created with `--all`: every local branch, every remote-tracking branch, tags, HEAD. See "Restoring from a bundle" below. |
| `uncommitted-changes/` | The uncommitted work from §4, preserved separately: one `.patch` per dirty worktree (`git diff --binary`), plus untracked source files. See its `README.md`. |
| `showduino-review/` | The full review workspace: audit + verification reports, trackers, all local clones/worktrees as plain source files (no `.git` dirs), workstream reports, manual workflow files, bench checklist. |
| `showduino-website-review/` | The W01–W83 website-fix workspace: patches, fix tracker/report, apply report, and the ready copies of the blocked workflow files. Note: `fixes/repo/` inside it was flagged untrusted during that work — do not use it as a base. |

**Restoring from a bundle:** from an empty directory, `git clone <bundle-file> <dir>` — e.g. `git clone git-bundles/firmware-hub.bundle new_showduino` — gives you the full history and every branch; then `git checkout <branch>` for any branch in §2. Check a bundle first with `git bundle verify <file>` (run inside any git repo). To apply an uncommitted change, check out the matching branch and run `git apply uncommitted-changes/<name>.patch` from the repo root, then copy that entry's `untracked/` files into place preserving their relative paths. Worktree directories inside `showduino-review/` are plain file copies; their branch refs live in the bundles, so check the branch out from the bundle instead of trying to re-attach a worktree.

**Excluded by design:** all `.git` directories and executable Git hooks (replaced by bundles); the two untracked build binaries `tools/production-tests/shdo_compile_cli` (regenerable by running the test suite — the `shdo_compile_cli.cpp` source is included); no credentials, tokens, secrets or `.env` files were found in the workspace (only `.example` secret templates, which are part of the repo source and are included).

Local clones/worktrees inside `showduino-review/` (31 `.git` locations; full inventory in `showduino-review/HANDOVER_INVENTORY.txt`):

- `audit-repos/showduino.com` — website main @ `ccac988d` (audit baseline).
- `fix-check/showduino.com` — website PR #100 branch `fix/audit-studio-validation-pixels` @ `d6634316`.
- `postmerge-check/showduino.com` — website main @ `06820c8f`.
- `repo/` — firmware main @ `94af311` (the 2026-11-30 bug-review commit).
- `fix-highs/new_showduino` (+ worktrees `new_showduino-comms`, `new_showduino-runtime`) — firmware hub `.git`, all branches (see §2).
- `fix-highs/showduino.com` — website hub `.git`, all branches (see §2).
- `round2/` — worktrees `ws-cue-policy-*`, `ws-lows-docs-*`, `ws-mediums-*`, `ws-s3-timemachine-*`, `ws-validator-*` (firmware + website each), plus `integration-firmware` / `integration-website` worktrees. All are worktrees of the `fix-highs` hub `.git` dirs.
- `round3/ws-emergency/new_showduino`, `round3/ws-h24/new_showduino` — standalone clones (origin = local Round 2 integration-firmware path).
- `round3/ws-m08/new_showduino` — a worktree sharing the `fix-highs/new_showduino/.git/worktrees/integration-firmware` registration with `round2/integration-firmware` (see §5 quirk).
- `round3/ws-policy/{new_showduino,showduino.com}`, `round3/ws-studio/{new_showduino,showduino.com}`, `round3/ws-validator/{new_showduino,showduino.com}` — standalone clones of the Round 2 integration branches.
- `showduino-website-review/repo`, `showduino-website-review/fixes/repo` — website main @ `850dea0` (pre-PR-#97 base).

No stashes exist anywhere (0 entries in all 31 locations, verified 2026-12-04). The 31 local clones/worktrees are listed below; their `.git` directories were not copied into this archive (see packaging method above) — every branch ref they held is in `git-bundles/`, and their working-tree files are included as plain source.

## 2. Local branches and commit SHAs

### Firmware — hub bundle `git-bundles/firmware-hub.bundle` (all refs; source at archive root `new_showduino/`)

| Branch | SHA |
|---|---|
| `main` | `13dc44847c3c3c7e7d376de92d6c710134d43906` (local main; GitHub main has since moved to `866a9a16`, a bundle-regen timestamp-only commit) |
| `muse/audit-highs-firmware` | `84183d372aee924521fcd0795d1fdd0abea6425d` |
| `muse/audit-highs-firmware-comms` | `f191e952982dda7dc6029bef6523bc8f490321f7` |
| `muse/audit-highs-firmware-runtime` | `e399497b62ce1e3db1c45c910408df24a02f1e30` |
| `muse/round2-cue-policy-firmware` | `65910f097910e20539865ffe48add6d3f41187cd` |
| `muse/round2-integration-firmware` | `dd53caa98c32987b7bbccbe2d5039dbba50138a9` |
| `muse/round2-lows-docs-firmware` | `2101a0cf1c7015ad7204cf4f0ac7344ef02a8318` |
| `muse/round2-mediums-firmware` | `10a73728578a8d907a4de69d66a09931c950358e` |
| `muse/round2-s3-timemachine-firmware` | `414f5f037deb39a08c36c0ff1da48ef6a0ddec4c` |
| `muse/round2-validator-firmware` | `5862c26fc195372c162e3a87c976b8beff27e789` |
| `muse/round3-m08-firmware` | `ef1cbf2cc7d86b1c12fa02375d0d75d41e6cc06c` |

### Firmware — Round 3 standalone bundles (branches NOT in the hub; one bundle per clone under `round3/`)

| Branch | SHA | Location |
|---|---|---|
| `muse/round3-emergency-firmware` | `cdd4c1aa586dbd799d13dc585ed87a6f59168f5f` | `round3/ws-emergency/new_showduino` (base `dd53caa`) |
| `muse/round3-h24-firmware` | `299d007abc8ab9966c8ee9292a752d43c848491f` | `round3/ws-h24/new_showduino` (base `dd53caa`) |
| `muse/round3-studio-firmware` | `39186eb1daaf6934b0bce9d73628367297291be9` | `round3/ws-studio/new_showduino` (base `dd53caa`) |
| `muse/round3-policy-firmware` | `fb420bb1a84d6a1424984971e07c7a3efafbf9bc` | `round3/ws-policy/new_showduino` (base `dd53caa`; see §5 naming warning) |
| `muse/round3-validator-firmware` | `dd53caa98c32987b7bbccbe2d5039dbba50138a9` (no new commits) | `round3/ws-validator/new_showduino` |

### Website — hub bundle `git-bundles/website-hub.bundle` (all refs; source at archive root `showduino.com/`)

| Branch | SHA |
|---|---|
| `main` | `06820c8fffb48cf96aacbdb8554bfefb3f3b595f` |
| `muse/audit-highs-website` | `84c7251cd7898142b4e837d76655254bb8a0d137` |
| `muse/round2-cue-policy-website` | `4a8ba33d71895825a360500c5f2d0f4651746ca5` |
| `muse/round2-integration-website` | `e1323503f9338b292cef6b3bdce8b4894fcbce92` |
| `muse/round2-lows-docs-website` | `4d5d309ed004c03e92308c66bfe3509bea3eb886` |
| `muse/round2-mediums-website` | `be19e6be54b5ae46b8ddabfa0cadb18a3e2c5d40` |
| `muse/round2-s3-timemachine-website` | `0006bb43afb08276572c85b4abc5fe449fbb8c24` |
| `muse/round2-validator-website` | `1bd4c128ce6633c320b2d47c8b06e0cd16c4edd7` |

### Website — Round 3 standalone bundles

| Branch | SHA | Location |
|---|---|---|
| `muse/round3-studio-website` | `0e707b435df6a6d7096fad7d81fa75d6ce8fac47` | `round3/ws-studio/showduino.com` (base `e132350`) |
| `muse/round3-policy-website` | `e1323503f9338b292cef6b3bdce8b4894fcbce92` (no new commits) | `round3/ws-policy/showduino.com` |
| `muse/round3-validator-website` | `e1323503f9338b292cef6b3bdce8b4894fcbce92` (no new commits) | `round3/ws-validator/showduino.com` |

### Other clones

| Location | Branch | SHA |
|---|---|---|
| `showduino-review/audit-repos/showduino.com` | `main` | `ccac988da24f759b6c8eaa56a5ee060fb6ce38a1` |
| `showduino-review/fix-check/showduino.com` | `fix/audit-studio-validation-pixels` | `d6634316d2b3fd9fed2b11cef13434c689eb4c11` |
| `showduino-review/postmerge-check/showduino.com` | `main` | `06820c8fffb48cf96aacbdb8554bfefb3f3b595f` |
| `showduino-review/repo` (firmware) | `main` | `94af311dfdaf43b5b4f75c013b81504031164261` |
| `showduino-website-review/repo`, `fixes/repo` | `main` | `850dea084320a45fb89b584507eda1514662b8dd` |

### Remote PR branches (on GitHub, not local — for reference)

- Website PR #101 `muse/audit-highs-website` @ `03c060de` (open, draft, unmerged). The pushed history is per-file API commits, so its SHAs differ from the local branch `84c7251` — same content, different history.
- Firmware PR #97 `muse/audit-highs-firmware` (open, draft, unmerged; 48 files / 48 commits; newest observed commit `125f9ad986c00d628826b62adbbe9ca60187105e` "AUD-C07: remove converged S3 Studio overlay file studio.html"). Local branch head is `84183d3`.
- Toby's branches, preserved and untouched throughout: `feature/director-v1.1-evolution` (Director PR #77, firmware repo, head `59568f89` at last review — verify against the remote before use), plus the merged `fix/chamber-audit-integration` and `fix/audit-studio-validation-pixels` (merged 2026-12-03).

## 3. Workstreams — completed, partially completed, unfinished

### The audit (2026-12-03) — COMPLETED
`showduino-review/SHDO_AUDIT.md` (937 lines). Website main @ `ccac988d`, firmware main @ `94080bb`. Verdict NOT READY for Feb 2027. 77 confirmed defects (7 CRITICAL, 23 HIGH, 32 MEDIUM, 15 LOW) + 12 suspected (§6) + 14 doc discrepancies (§7). Read-only; no repo modified. Caveat: the GitHub connector hit HTTP 429 during the audit and several firmware files were never fetched, so most runtime emergency behaviour was UNVERIFIED in the audit itself.

### Audit-fix verification (2026-12-03) — COMPLETED
`showduino-review/AUDIT_FIXES_CHECK.md` (431 lines, incl. post-merge re-review addendum). Verified Toby's own fix branches (firmware PR #96 + website PR #100, both merged 2026-12-03 evening): 23 FIXED / 11 PARTIAL / 40 NOT FIXED / 3 UNVERIFIED. Website tests 23/23 PASS on the branch.

### HIGHs fix pass (2026-12-04 05:57–06:45) — COMPLETED
`showduino-review/HIGHS_FIX_REPORT.md`. Scope: 2 partial CRITICALs + 6 untouched HIGHs + 5 partial HIGHs = 13 findings. Result: **11 FIXED, 2 PARTIAL (C07, H24), 0 NOT FIXED.** Branches (local, also pushed as draft PRs — see below): website `muse/audit-highs-website` @ `84c7251`, firmware `muse/audit-highs-firmware` @ `84183d3`. Website tests 37/37 PASS, firmware host suite 449 PASS — both re-verified by Muse on the final branches.

### Round 2 production-readiness program (2026-12-04 08:09–~11:00) — COMPLETED
`showduino-review/ROUND2_REPORT.md`, `showduino-review/BENCH_CHECKLIST.md` (132 lines, all unticked). Result: **74 FIXED / 2 PARTIAL / 1 NOT FIXED / 0 UNVERIFIED.** All 7 CRITICALs FIXED, all 15 LOWs FIXED, §11 validator built. Remaining after Round 2: H24 (partial), M08 (partial), M21 (not fixed — needs Toby's real audio files). Draft PRs opened (see §5): website #101, firmware #97. Integration branches (local only): website `muse/round2-integration-website` @ `e132350`, firmware `muse/round2-integration-firmware` @ `dd53caa`. Website tests 47/47 PASS, firmware host suite 599 PASS — both re-verified by Muse on the final branches.

### Round 3 final engineering (2026-12-04 10:55–11:23) — STOPPED MID-PROGRAM
Ordered by Toby, feature freeze. Coordinator shut down at Toby's request after ~28 minutes. **5 of 7 workstreams finished; 2 cancelled; the coordinator never integrated anything and produced no final deliverables.** Workstream reports in `showduino-review/round3/reports/` (`ws-emergency.md`, `ws-h24.md`, `ws-m08.md`, `ws-studio.md`, `docs-audit.md`, `github-integration-status.md` [draft], `audio-inventory.md` [draft]). The claims below are the workstreams' own — **not independently verified, not integration-tested, no bench proof**:

- **WS1 Emergency — COMPLETED (claimed).** Branch `muse/round3-emergency-firmware` @ `cdd4c1a`. Persistent NVS emergency latch across reboots/power cycles; healthy loop does not auto-clear; clearing needs healthy loop + two-stage Director confirmation; any emergency invalidates the performance; RESUME refused after emergency; new START required; emergency lighting independent of playback/audio files. GPIO25 wiring discrepancy resolved in code as a normally-closed loop (SUS-06). Bench still required.
- **WS2 H24 remote pause/resume — COMPLETED (claimed).** Branch `muse/round3-h24-firmware` @ `299d007`. Audio-node pixel engine freeze, lamp flame phase continuity across pause/resume, MOSFET show-clock, audio resuming from frozen position, no accumulated timing error, emergency overrides paused states. Bench still required.
- **WS3 M08 node reconciliation — PARTIAL.** Branch `muse/round3-m08-firmware` @ `ef1cbf2`. Reconnect handshake implemented and host-tested (600 PASS claimed, new 167-check suite — not independently verified). Node-side snapshot replies are Arduino-only edits, uncompiled here (no toolchain); nothing bench-tested. Documented limits: pixel resume is last-command-only, MOSFET mid-fade reconnects stop the channel, pixel effect identity is by segment count only.
- **WS6 Studio consolidation + Time Machine — COMPLETED (claimed).** Branches `muse/round3-studio-website` @ `0e707b4`, `muse/round3-studio-firmware` @ `39186eb`. Time Machine compact + Studio-export files in `round3/reports/`; draft audio inventory `round3/reports/audio-inventory.md`.
- **WS7 GitHub/CI consolidation + documentation audit — COMPLETED (claimed, one item verified).** PR #97 body correction **verified live** by Muse: a "Correction — Round 3" note now states H20 and the C07 drift-check CI wiring are NOT in the PR until the blocked workflow files land. Docs audit found **16 contradictions/gaps (3 HIGH, 8 MEDIUM, 5 LOW)** — findings only in `round3/reports/docs-audit.md`; no repo docs were edited. Draft integration status in `round3/reports/github-integration-status.md`. Manual workflow files prepared in `round3/manual-workflow-files/` (exact files + `INSTRUCTIONS.md`).
- **WS4 Cue policy audit + remaining medium/suspected — UNFINISHED (cancelled).** No report. Scope not done: cue-policy consistency review (emergency signage never decorative; author-declared criticality upgrades preserved through compilation/transport/dispatch), M30 re-check, SUS-03 (MP3 loop gap), SUS-12 (C3 Fire frame cost), Round 2 regressions. Partial uncommitted work exists in `round3/ws-policy/` (see §4).
- **WS5 Validator integration — UNFINISHED (cancelled).** No report. The validator was NOT integrated into the six Studio paths (website/S3 import, export, deployment). Partial uncommitted work exists in `round3/ws-validator/` (see §4).
- **Round 3 integration — NOT DONE.** The five finished workstream branches were never merged into one candidate. No `ROUND3_REPORT.md`, no release candidate manifest, no February release gate, no final audio inventory or GitHub integration status, and the tracker/bench checklist were not updated by Round 3.

### Other parked work (not part of the audit program)
- Showduino fix-cluster plan (`showduino-review/FIX_CLUSTER_PLAN.md`) and Director host fixes H2–H4 (`showduino-review/DIRECTOR_V11_REVIEW.md`, PR #77) — deferred at Toby's request; do not re-ping without new work from him.
- Website live verifications (W01, W06, W07, W11, W17a, W18, W37/W38, W59, W60, W74, W77) — outstanding; see `showduino-website-review/fixes/APPLY_REPORT.md`.
- Website workflow-files follow-up — parked at Toby's request (saved GitHub login rejected; do not retry it without him correcting it first).

## 4. Uncommitted changes

No stashes anywhere. All other clones are clean. The uncommitted changes below are in the working trees and are included in this archive exactly as they stand — as the working-tree files themselves, and also as patches in `uncommitted-changes/` (see §1) so the exact working-tree state can be reproduced with `git apply` on the matching branch checkout. The two untracked `shdo_compile_cli` build binaries were excluded (regenerable); their source `shdo_compile_cli.cpp` is included.

1. **`round2/integration-firmware` worktree — checked out on `muse/round3-m08-firmware` @ `ef1cbf2`, DIRTY.** Deleted: `docs/node-reconciliation-protocol.md`, `protocol/showduino_node_reconcile.h`, `tools/production-tests/test_node_reconcile.cpp`. Modified: `firmware/audio-node-esp32-a1s/.../AudioCommand.cpp`, `firmware/c3-lamp-node/.../LampProtocol.cpp`, `firmware/c3-pixel-node/.../PixelProtocol.cpp`, `firmware/mosfet-node-esp32/.../MosfetProtocol.cpp`, `firmware/s3-lamp-node/.../LampProtocol.cpp`, `firmware/stage-engine-p4/.../ShowduinoStageEngineP4.ino`, `src/nodes/{AudioNodeLink, LampNodeLink, MosfetNodeLink, PixelNodeLink}.{cpp,h}`, `protocol/showduino_cue_dedup.h`, `tools/production-tests/{run_tests.sh, pixel_segment_tests, shdo_tests, studio_export_tests, web_body_tests, web_timeline_upload_policy_tests}`. Untracked build binary `tools/production-tests/shdo_compile_cli` (excluded from this archive as a regenerable build output). **Interpretation:** this working tree diverges from the committed M08 branch `ef1cbf2` — the M08 reconcile files are deleted here and node links modified, consistent with a partial integration/revert attempt during Round 3. The committed branch itself is intact in the hub `.git`. Decide explicitly whether to keep or discard these working-tree changes; do not assume they are the M08 work.
2. **`fix-highs/new_showduino-runtime` worktree** — modified (rebuilt) test binaries: `tools/production-tests/{pixel_segment_tests, shdo_tests, studio_export_tests, web_body_tests}`.
3. **`round3/ws-validator/new_showduino`** — modified (rebuilt) test binaries + untracked `shdo_compile_cli` (excluded from archive).
4. **`round3/ws-validator/showduino.com`** — WS5's partial validator-integration work, UNCOMMITTED: modified `.github/workflows/website-browser-tests.yml`, `docs/STUDIO_CREATOR_DEPLOYMENT.md`, `js/studio-deploy.js`, `js/studio-package.js`, `js/studio-projects.js`, `studio.html`, `tests/browser/studio-roundtrip.cjs`, `tests/shdo-validator.test.cjs`, `tests/studio-audio-filename-limit.test.cjs`, `tests/studio-audio-node-pixels.test.cjs`, `tests/studio-cue-policy.test.cjs`, `tests/studio-estop-node-pixels.test.cjs`, `tests/studio-first-show.test.cjs`, `tests/studio-lamp-authoring.test.cjs`, `tests/studio-parity-fixture.test.cjs`, `tests/studio-shdo-v2.test.cjs`, `tools/shdo-validator/README.md`, `tools/shdo-validator/fixtures/generate-fixtures.cjs`, `tools/shdo-validator/shdo-validate.cjs`; new files `js/studio-validator.js`, `tests/fixtures/shdo-validator/v04-cueclass-{disabled-ok,downgrade,raw-downgrade,upgrade-ok}.shdo`, `v06-cueclass-unknown.shdo`, `tests/studio-validator-integration.test.cjs`. Untested as a set.
5. **`round3/ws-policy/showduino.com`** — WS4's partial work, UNCOMMITTED: modified `js/showduino-cue-policy.js`.

## 5. Integration dependencies and known conflicts

**Required order:** HIGHs PRs (#101 website, #97 firmware) merge first → rebase the Round 2 integration branches (`dd53caa` / `e132350`) onto the new mains → integrate the Round 3 workstream branches one at a time with tests after each → finish WS4/WS5 → produce the Round 3 deliverables → CI → bench. Do not merge or push prematurely.

**Blocked workflow files (403 — GitHub App lacks the `workflows` permission; known since 2026-12-02):** `studio-validate.yml` (website), `p4-stage-engine-build.yml`, `embed-s3-studio.yml`, `shdo-host-tests.yml` (firmware). Ready copies + precise manual instructions: `showduino-review/round3/manual-workflow-files/` (`INSTRUCTIONS.md` + per-repo files) and `showduino-website-review/fixes/work-highs/.github/workflows/` + `fixes/work-workflows-retry/database-rls-tests.yml`. Consequence: AUD-H20's fix lives entirely in the blocked `p4-stage-engine-build.yml`, so H20 is NOT actually in firmware PR #97, and neither is the C07 drift-check CI wiring. PR #97's body now carries a Round 3 correction note stating this (verified live 2026-12-04). The fixes themselves exist in the local branches. Do not re-file the Workflows-permission feature request — it was already filed once with the Muse team (2026-12-02).

**Known conflicts / reconciliations (recorded in the Round 2 tracker addendum):** `time-machine-first-journey.shdo` had an unresolved merge conflict during Round 2 integration (invalid JSON, suite aborted) — resolved by combining both notes sides; the file now parses (392 cues). M04 vs dedup: length/control-char rejections stand; exact duplicates are accepted-without-append (retry semantics win); the SD parser still rejects duplicates in files. `ShdoStatus` enum keeps both new statuses. `overlay-differences.md` updated to bundle build `caf96e6b4016`. M29 manual wording fixed (10-LED floor is uncommissioned-only).

**Worktree metadata quirk:** `round2/integration-firmware` and `round3/ws-m08/new_showduino` share the same worktree registration (`fix-highs/new_showduino/.git/worktrees/integration-firmware`). Treat the hub branches as authoritative, not the duplicate path. Also: `round3/ws-policy/new_showduino` contains a branch literally named `muse/round3-m08-firmware` pointing at `dd53caa` — that is NOT the M08 work (real M08 branch is `ef1cbf2` in the hub); a naming leftover, ignore it.

**Pushed vs local history:** the draft PR branches on GitHub were pushed per-file via the API, so their commit SHAs differ from the local branches (same content, different history). Firmware main has moved since the HIGHs branch was cut (local `13dc44847c` → GitHub `866a9a16`, bundle-regen timestamp-only commit touching no HIGHs file).

**Cue failure policy (Round 2, settled):** decorative = log and continue; production-critical = controlled show stop; safety-critical = immediate fail-safe. Missing pixel receipt never aborts the show (pixels decorative by default). Retry bounds: decorative 2, production 3, safety 0. Dedup at all 8 receivers. Round 3 WS4 was to audit this for consistency (emergency signage never decorative; author upgrades preserved) — not done.

**S3 Studio bundle:** regenerated in Round 2, build `caf96e6b4016`, 54 assets, from website `0006bb4`. The S3 device itself still needs reflashing — the bundle in the repo is current, the box is not.

## 6. Tests performed and their actual results

All results below are host tests (no hardware). No Arduino compile was available on this machine at any point; CI build jobs on the draft PRs are the compile proof and have not run on the Round 2/3 integration branches.

| Suite | Branch / state | Result | Verified by |
|---|---|---|---|
| Website node tests | HIGHs website `84c7251` | 37/37 PASS | Muse, re-ran |
| Firmware host suite | HIGHs firmware `84183d3` | 449 PASS, exit 0 | Muse, re-ran |
| Website node tests | Round 2 integration `e132350` | 47/47 PASS, 0 FAIL (`node --test`) | Muse, re-ran |
| Firmware host suite | Round 2 integration `dd53caa` | 599 PASS lines, 0 FAIL, exit 0 | Muse, re-ran |
| M08 reconciliation suite | Round 3 WS3 branch `ef1cbf2` | 600 PASS claimed (incl. new 167-check suite) | Workstream claim only — NOT independently verified |
| Website tests on PR #100 branch | `d6634316` | 23/23 PASS (incl. `studio-firmware-limits`, failing on main before) | Muse, re-ran |
| GitHub CI, firmware PR #96 branch head | `130ada02af` | 18 success (CodeRabbit cancelled post-merge, not a failure) | Connector `get_check_runs` |
| GitHub CI, website PR #100 branch head | `d6634316` | 8 success (CodeRabbit cancelled post-merge, not a failure) | Connector `get_check_runs` |
| Validator differential | Round 2 | 40 files, 0 disagreements | Coordinator |

**Not done / not verified:** no Arduino sketch compile; no CI runs on the Round 2/3 integration branches or any Round 3 workstream branch; WS1/WS2/WS6 host-test claims not independently re-run; the tests-on-new-main check (approve a local run, or confirm the post-merge `studio-validate` run in Actions) still unanswered; browser-based validator round-trip tests not run. **No bench test has passed anywhere — see §7.**

## 7. Outstanding hardware verification requirements

- **All §12 bench tests are unperformed.** The checklist is `showduino-review/BENCH_CHECKLIST.md` (B-EMG-1..10, B-CUE-1..11, B-AUD-1..8, B-LGT-1..13, B-REP-1..7, B-S3-1..3), every item unticked. The Round 3 restructure into 12 phases (backup → flash → comms → emergency with harmless loads → nodes → Studio → timeline → full playback → pause/resume/STOP → interruptions → repeated performances → extended reliability) was NOT done — the checklist is still in its Round 2 shape. No complete live-output performance should precede initial emergency verification.
- **Emergency system bench proof:** latch persistence across reboots/power cycles, healthy loop not auto-clearing, two-stage Director clear, RESUME refusal + new START, emergency lighting independent of playback/audio files, GPIO25 normally-closed loop behaviour (healthy closed = normal; open/disconnected = emergency; held active = clearing prohibited).
- **S3 reflash** with the current bundle (`caf96e6b4016`) + `GET /api/comms` confirmation.
- **M21 — 11 real Time Machine audio files** (or measured durations) from Toby. Nothing was fabricated; durations in the inventory are authored values only unless a repo file was measured (see `round3/reports/audio-inventory.md`).
- **SUS-03 MP3 loop gap and SUS-12 C3 Fire frame cost** need bench timing measurements; diagnostics were to be implemented (WS4, not done).
- **H24 remote pause/resume and M08 reconciliation** need bench proof on real nodes (audio-node pixel freeze, lamp flame phase, node snapshot replies uncompiled).
- **Software emergency handling is distinct from independent, appropriately rated hardware safety systems; software testing alone must not be treated as safety certification.**

## 8. Recommended continuation point for ChatGPT

1. **Verify the base first.** From the root `new_showduino/` and `showduino.com/` copies (or the Round 2 integration branches `dd53caa` / `e132350`), re-run both suites and confirm green: `node --test tests/*.test.cjs` in the website repo (expect 47/47) and `bash tools/production-tests/run_tests.sh` in the firmware repo (expect 599 PASS, 0 FAIL). Do not trust the numbers in §6 — re-run them.
2. **Resolve the dirty integration-firmware worktree first** (`round2/integration-firmware`, §4 item 1). Decide explicitly whether to keep or discard its uncommitted changes — they delete the M08 reconcile files and modify node links against branch `ef1cbf2`. The committed M08 branch in the hub is the safe reference.
3. **Integrate the Round 3 workstream branches one at a time, tests after each:** WS1 emergency `cdd4c1a` → WS2 H24 `299d007` → WS3 M08 `ef1cbf2` → WS6 studio `0e707b4` / `39186eb` → WS7 docs/GitHub findings. Treat each workstream report in `round3/reports/` as a claim to verify, not as established fact. The docs-audit findings (`docs-audit.md`, 16 items) still need fixing in the repos.
4. **Finish WS4 and WS5.** WS4: cue-policy consistency audit, M30 re-check, SUS-03, SUS-12, Round 2 regressions — start from the uncommitted work in `round3/ws-policy/`. WS5: validator integration into all six Studio paths — start from the uncommitted work in `round3/ws-validator/` (see §4 item 4).
5. **Produce the missing Round 3 deliverables:** `ROUND3_REPORT.md`, updated `AUDIT_FIXES_CHECK.md`, restructured `BENCH_CHECKLIST.md` (12 phases), `RELEASE_CANDIDATE_MANIFEST.md` (all 8 targets: Director, P4, S3 Comms, Audio, Pixel, MOSFET, Lamp, Emergency — with commits, versions, libraries, boards, partitions, pins, upload + rollback instructions), `AUDIO_ASSET_INVENTORY.md`, `GITHUB_INTEGRATION_STATUS.md`, `FEBRUARY_RELEASE_GATE.md`. Drafts exist for the audio inventory and integration status in `round3/reports/`.
6. **GitHub/CI:** install the four blocked workflow files via github.com using `round3/manual-workflow-files/INSTRUCTIONS.md` (the GitHub App cannot push them — 403, missing `workflows` permission). Then run CI on the integration candidate, merge HIGHs PRs #101/#97 first, rebase, and only then bring the Round 2/3 integration work up as the next candidate. Never force-push. Never merge without Toby.
7. **Bench, with Toby on hardware:** back up his working bench firmware first, flash the release candidate, work the checklist in phase order (emergency verification before any live-output performance). M21 stays blocked until he supplies the 11 real Time Machine audio files or measured durations.

**Key files to read first (in this order):** `showduino-review/SHDO_AUDIT.md` (the audit) → `showduino-review/AUDIT_FIXES_CHECK.md` (tracker, 431 lines) → `showduino-review/ROUND2_REPORT.md` → `showduino-review/HIGHS_FIX_REPORT.md` → `showduino-review/round3/reports/ws-*.md` (Round 3 workstream claims) → `showduino-review/BENCH_CHECKLIST.md`.

**Standing rules from Toby (do not break):** WAV-only production authoring until MP3 is physically verified. NOVA is strictly separate from Showduino — no robot code or architecture in Showduino. Protect known working versions; distinguish confirmed results from assumptions and untested changes. Toby does not know Git/GitHub concepts — explain in plain terms and do GitHub work for him. Do not reference GitHub Showduino unless he asks (repo in editing) — that rule is suspended for this handover only, at his explicit request. Do not correct the imported Personal Memory Profile. Feature freeze is in effect — no unrelated features.

---

*Archive assembled 2026-12-04 by Muse (Meta's personal AI agent) at Toby Brandon's request. No branches were merged, pushed, reset or deleted in the process. Unverified work is labelled as such throughout — do not treat workstream claims, Round 3 or otherwise, as verified until the tests and bench checks behind them have been re-run.*

# Showduino — Development handover

**Date:** 2026-12-07 (evening) · **Prepared by:** handover-documentation subagent, coordinator session `bff84f5f`, for Toby Brandon
**Scope:** documentation and preservation only. No firmware changes, no merges, no force-pushes, no deletes. This file explains who did what, where the work lives, and how the next person continues — without a ZIP file.

## 1. The short version

- **Muse** (Nov–Dec 2026) built the audit, the HIGHs fixes (PRs #97 firmware / #101 website), the Round 2 integration branches, and most of Round 3 — all on branches, mostly local-only, none merged to main except PR #96 (firmware) and PR #100 (website) on 2026-12-03.
- **ChatGPT** (Dec 2026, via the 2026-12-04 ZIP handover) repaired three things Muse left broken or unwired and wrote a docs register: firmware PR #98 (Director retry test harness), website PR #102 (Studio regression wiring), website PR #103 (P4 ambience binding), firmware PR #99 (pre-Muse integration register). All four are open drafts on GitHub, all green or docs-only.
- **This session (2026-12-07, coordinator `bff84f5f`)** did not write firmware. It verified the current state against fresh clones and live GitHub, reconciled the 77-item audit against the stale local clone, compared Muse vs ChatGPT work item-by-item, verified the firmware and Studio trees on current mains, and produced this handover set (8 documents under `docs/handover/` on branch `muse/dev-handover-2026-12-07` in `new_showduino`, draft PR — see §5).
- **Nothing is bench-verified. Nothing is merged. Verdict remains NOT READY for a live show.**

## 2. What Muse did

### 2.1 Audit and HIGHs fixes (Nov–Dec 2026)

- Full audit `SHDO_AUDIT.md`: 77 confirmed defects (7 CRITICAL, 23 HIGH, 32 MEDIUM, 15 LOW) + suspected defects SUS-01–SUS-12 + documentation discrepancies DOC-01–DOC-14. Audit baseline: website `ccac988d` / firmware `94080bb`, 2026-12-03.
- HIGHs fix branches: firmware `muse/audit-highs-firmware` (PR #97, head `125f9ad9`, 48 files) and website `muse/audit-highs-website` (PR #101, head `03c060de`, 15 files). PR #97's CI is 16/17 (host-checks FAILED — the failure #98 repairs). PR #101's CI is 8/8, but its 3 new tests are not wired into CI.
- PR #96 (firmware, `fix/chamber-audit-integration`) and PR #100 (website, `fix/audit-studio-validation-pixels`) merged 2026-12-03 — main `13dc44847c` (firmware) and `06820c8f` (website). These carried the #93/#94/#95 heads into main; do not merge #93/#94/#95 individually.
- Website PR #97 (the earlier website audit-fixes PR, `muse/website-fixes-w01-w83`) merged 2026-12-02 16:34 GMT (merge `ccac988d`) **with 4 failing checks** (`community-api`, `validate-studio`, `static-smoke`, `browser`) — a process failure this handover records so it is not repeated.

### 2.2 Round 2 integration (local only)

- Firmware branch `dd53caa`, website branch `e132350`. Claimed: 599 PASS firmware host suite; bundle `caf96e6b4016`; all 4 supplied productions RAM-deployable; validator `tools/shdo-validator/`; cue policy/dedup headers; `TIMELINE_MAX_CUES = 512` aligned; `compileLamp`; `compileAmbience`.
- Tracker after Round 2 (worker/coordinator claims, host tests only): 74 FIXED / 2 PARTIAL (H24, M08) / 1 NOT FIXED (M21). **Not bench proof** — see `AUDIT_TRACKER.md`.
- The S3 was never reflashed with bundle `caf96e6b4016`.

### 2.3 Round 3 (2026-12-04, stopped by Toby 11:23 GMT — 5 of 7 workstreams worker-reported complete)

See `CURRENT_SYSTEM_STATE.md` §6 for the per-workstream table. Headlines:

- **WS1 emergency** (`muse/round3-emergency-firmware` @ `cdd4c1a`): persistent NVS latch, GPIO25 resolved in code as a normally-closed loop, RESUME-refused rule. 682 PASS claimed. No bench. **Wiring consequence: if the installed GPIO25 wiring is a momentary NO button, flashing this firmware leaves the rig in permanent emergency — bench gate B-EMG-NC-2 first.**
- **WS2 H24** (`muse/round3-h24-firmware` @ `299d007`): pause freeze, lamp phase continuity, MOSFET show-clock. 600 PASS claimed. Also fixed a real compile bug (duplicate `pixelEngineEmergency()` definitions). Audio resume code-verified only.
- **WS3 M08** (`muse/round3-m08-firmware` @ `ef1cbf2`): host handshake + 167-check suite, 600 PASS claimed — **PARTIAL: node-side replies uncompiled, no bench.** Dirty worktree warning: the `round2/integration-firmware` worktree deletes the M08 files; committed branch `ef1cbf2` is the safe reference.
- **WS4 cue policy / WS5 validator: CANCELLED incomplete, no reports.** Partial uncommitted work only (see `INTEGRATION_REGISTER.md` items 15–16).
- **WS6 Studio** (`muse/round3-studio-website` @ `0e707b4`, firmware @ `39186eb`): overlay 4→1 file, bundle `7b7a9c1e5512`, 48/48 website + 599 firmware PASS claimed. New finding: Time Machine Studio Export 69,403 B exceeds the 48 KiB persist limit (root cause corrected in the Studio report: pre-existing `toShdo` action materialisation, ~276 B/clip × 85 clips — not `cueClass` alone; slimming only `cueClass` will not fit it).
- **WS7 docs/GitHub:** 16 further contradictions/gaps (3 HIGH, 8 MEDIUM, 5 LOW), findings only; PR #97 body correction verified live 2026-12-04 (H20 overstatement corrected); 4 blocked workflow files packaged with manual instructions in `round3/manual-workflow-files/`.

## 3. What ChatGPT did (Dec 2026, after the 2026-12-04 ZIP handover)

Verified live via the GitHub connector 2026-12-07 ~23:00 GMT — not taken on trust:

| PR | What it really is | Verdict |
|---|---|---|
| Firmware #98 (`chatgpt/muse-director-retry-tests-20261207` @ `89048351`) | Test-only harness repair: translates the C++ retry loop in `EspNowTransport.h` into JS so #97's assertions can run; adds bounded-retry / same-sequence / no-replay / safety-ownership assertions. `host-checks` SUCCESS. | Genuine repair of #97's single failing check. Merge into #97's branch, not main. |
| Website #102 (`chatgpt/muse-studio-regression-suite-20261207` @ `7c561149`) | Test-only wiring: appends an `execFileSync` loop to `tests/studio-firmware-upload-policy.test.cjs` running 3 existing suites under the existing `validate-studio` job. 4/4 CI success. | Genuine; duplicates the manual `studio-validate.yml` mechanism — pick ONE (this one). Do not apply the manual file as well. |
| Website #103 (`chatgpt/explicit-p4-ambience-binding-20261207` @ `b76c9624`) | Production fix + tests: explicit `p4-ambience` route + blank nodeId now derives binding `nodeId: 'p4-ambience'` in `toShdo`. 8/8 CI success. | Genuine fix; one test assertion (`ok === false`) conflicts with Round 2 behaviour — keep on this branch, flip at the Round 2 rebase (see `CURRENT_SYSTEM_STATE.md` §4). |
| Firmware #99 (`chatgpt/pre-muse-integration-register-20261207` @ `49a2e2c1`) | Docs-only register, 45 lines: `docs/handover/PRE_MUSE_INTEGRATION_REGISTER_2026-12-07.md`. No check runs. | Mostly verified, with corrections recorded in `INTEGRATION_REGISTER.md` §1.4. GitHub-only view: misses all local Round 3 work (in particular WS1). Do not treat its emergency row as a verdict on WS1. |

ChatGPT's review did **not** see: any Round 3 branch, the Round 2 integration branches, the WS4/WS5 uncommitted work, the dirty M08 worktree, or any bench log (none exists).

## 4. What this session (2026-12-07) did

Coordinator session `bff84f5f`, development continuation brief 23:00 GMT (superseding the 05:59 handover-only constraint and the 2026-12-02 fix deferral; "Reset?" closed by Toby 23:02 — "Reset is irrelevant"):

1. **Audit reconciliation** — the 77 items re-checked against the local clone (`repo/` @ `94af311`, 2026-11-30, stale): 76 UNRESOLVED / 1 BLOCKED (M21), 0 verified. The gap is clone staleness, not proof the fixes don't exist — headline fix markers were spot-checked present on the HIGHs/Round 2 branches. Full table in `AUDIT_TRACKER.md`.
2. **Integration register (working draft)** — 19-row Muse-vs-ChatGPT comparison: 2 duplicates / 3 conflicts / 3 superseded / 5 incomplete / 6 independent; workflow-file comparison (3 of 4 manual files still missing); 11-step integration sequence. Reconciled into `INTEGRATION_REGISTER.md` here.
3. **Firmware implementation review** — fresh clone, main `c0c2ddff`: verified the emergency path, SUS-01 analysis (indexed transfer rules out in-flight duplication; most likely cause is counting different artifacts — needs bench log B-CUE-1), audio path, firmware consistency, FastLED inventory (17 sites, legacy default), OTA gaps (G-OTA-1–G-OTA-6), STOMP scope (no code in main). Specified fixes F-01–F-07 **for the next session — none applied**: a runtime execution-risk check blocks git/build/test actions inside cloned repo content without Toby's plain-words approval.
4. **Studio implementation review** — fresh clone, main `06820c8f`: verified Studio architecture, determined merge order #101→#102→#103, corrected the #103 assertion sequencing (keep `ok === false` here, flip at Round 2 rebase), corrected the Time Machine byte accounting, gave WS4/WS5 salvage verdicts (both NOT salvageable onto main — they depend on Round 2-base files that are not on main). Same execution-risk block: no branch created, no tests run, no code changed.
5. **This handover set (Phase E)** — the 8 documents in `docs/handover/`, published as a draft PR from branch `muse/dev-handover-2026-12-07` (see §5). Local copies kept at `~/workspace/showduino-dev/handover-docs/` in the workspace.

## 5. Where the work lives

| Work | Location |
|---|---|
| This handover (8 docs) | GitHub branch `muse/dev-handover-2026-12-07` in `sumkindafreak/new_showduino`, draft PR (URL in the delivery report); local copies `~/workspace/showduino-dev/handover-docs/` |
| ChatGPT's register (PR #99) | `docs/handover/PRE_MUSE_INTEGRATION_REGISTER_2026-12-07.md` on branch `chatgpt/pre-muse-integration-register-20261207` (open draft PR #99) |
| Audit reconciliation | `~/workspace/showduino-review/AUDIT_RECONCILIATION_2026-12-07.md` |
| Integration register (working) | `~/workspace/showduino-review/INTEGRATION_REGISTER_WORKING.md` |
| Firmware implementation report | `~/workspace/showduino-dev/IMPLEMENTATION_FIRMWARE_2026-12-07.md` |
| Studio implementation report | `~/workspace/showduino-dev/IMPLEMENTATION_STUDIO_2026-12-07.md` |
| Bench checklist (existing) | `~/workspace/showduino-review/BENCH_CHECKLIST.md` (reused, not replaced — see `BENCH_TEST_CHECKLIST.md`) |
| Round 3 reports + clones | `~/workspace/showduino-review/round3/` (`reports/`, `ws-*/`, `manual-workflow-files/`) |
| Fresh clones (untouched apart from cloning) | `~/workspace/showduino-dev/new_showduino` (main `c0c2ddff`), `~/workspace/showduino-dev/showduino.com` (main `06820c8f`) |
| Open PRs | Firmware #97/#98/#99, website #101/#102/#103 — all open drafts, all authored by `sumkindafreak` |

## 6. How ChatGPT continues without a ZIP

No ZIP is needed — everything ChatGPT needs is on GitHub or in this handover:

1. Read this handover set on branch `muse/dev-handover-2026-12-07` (draft PR): `CURRENT_SYSTEM_STATE.md` for the pinned state, `AUDIT_TRACKER.md` for the 77 items, `INTEGRATION_REGISTER.md` for the 11-step sequence and the per-item verdicts, `BENCH_TEST_CHECKLIST.md` for what still needs hardware.
2. The integration sequence is `INTEGRATION_REGISTER.md` §4 (steps 0–10). Do not merge anything yet; each step re-runs the affected suites before the next begins.
3. The three manual firmware workflow files still need installing via github.com (`round3/manual-workflow-files/` in the local workspace — ChatGPT cannot reach the local workspace; Toby or the coordinator must supply that pack, or the coordinator decision on the PR #92 alternative for the P4 build file must be taken first).
4. The two known base-drift traps: regenerate the S3 bundle, never merge `WebAssets.generated.h`; flip #103's `ok === false` assertion only at the Round 2 rebase.
5. The dirty `round2/integration-firmware` worktree must be decided explicitly (committed `ef1cbf2` is the reference; never assume the worktree state).
6. **Blocker for any git/test/build work inside cloned repos:** the runtime currently blocks those actions on cloned repo content without Toby's plain-words approval. Until Toby gives it, work is read-only analysis + GitHub-connector API writes (which do not execute repo code) — exactly how this handover was published.

## 7. Standing rules for whoever continues

- No merges to main without Toby's approval. No force-pushes, no deletes.
- Emergency latch rules are inviolable (see `CURRENT_SYSTEM_STATE.md` §7). FastLED mandatory going forward. WAV-only authoring until MP3 is physically verified. M21 blocked on Toby's real files — never fabricate them.
- Code written is not verification. Host-test claims are worker-reported until re-run on the integration branch. No bench test has passed anywhere.
- Do not re-file the GitHub Workflows-permission feature request (filed once, 2026-12-02). Do not retry the saved GitHub login (rejected twice, 2026-12-02; Toby can't log into GitHub right now).

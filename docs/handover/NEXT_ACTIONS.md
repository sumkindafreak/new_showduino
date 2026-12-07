# Showduino — Next actions

**Date:** 2026-12-07 · **Prepared by:** handover-documentation subagent, coordinator session `bff84f5f`
**Status:** Handover documentation. No merges, no force-pushes, no deletes. Nothing here authorises work beyond what Toby approves.

## 1. For Toby — decisions and approvals needed

### 1.1 Plain-words approval to run git / tests / builds on cloned repos (BLOCKER)

**What is blocked:** immediately after the fresh clones succeeded (`~/workspace/showduino-dev/new_showduino` at main `c0c2ddff`; `~/workspace/showduino-dev/showduino.com` at main `06820c8f`), the runtime raised an execution-risk check on the cloned repo content. Until Toby explicitly approves going ahead, no agent may: run git commands (even status/diff/log), build, test, check out, extract, apply, install, import, load or source the cloned content, open it in an editor, copy/move its files into home/config/PATH/tools, or point settings at it. Plain file viewing that runs nothing is permitted — that is how the 2026-12-07 reviews were done, and why fixes F-01–F-07 and the Studio small safe fixes were **specified, not applied**, and no test suite was run.

**Plain-words approval Toby needs to give (in his own words is fine, but it must cover this):**

> "Yes, go ahead with running git and node-test / build actions on the cloned Showduino repos in ~/workspace/showduino-dev/ (new_showduino and showduino.com), understanding that processing that content can run code from the repository (git hooks, test scripts)."

Until that approval is given, the next session can only do read-only analysis plus GitHub-connector API writes (create_branch / push-files / create_pull_request — which do not execute repo code, and which is how this handover was published).

**Once approved, the next session should:** create the integration branch(es), apply F-01–F-04 one commit at a time (see `KNOWN_ISSUES.md` §§1, 7 and the firmware implementation report §2), re-run `tools/director-tests/run_tests.sh` and `tools/production-tests/run_tests.sh` after each, then port WS2, WS3 (node-side compile needs a real Arduino toolchain — `arduino-cli`/`idf.py`/`platformio` are NOT installed in this VM), then WS6 firmware (regenerate the bundle, never merge it). Record exact commands + pass/fail. Do not push, merge to main, force-push, or delete anything. Do not retry the saved GitHub login.

### 1.2 The 11 real Time Machine audio files (M21 — BLOCKED)

Toby to supply the 11 real Time Machine Audio Node files (or their measured lengths), plus `machine.wav` / `whales.wav`. Nothing will be fabricated. This blocks bench B-REP-5/B-REP-6 and bench verification of Time Machine. The draft audio inventory (`round3/reports/audio-inventory.md`) measures only `test.wav` (4.000 s) and `bench_sync.wav` (4.000 s) from repo copies; all other durations there are authored values only.

### 1.3 GPIO25 wiring — confirm before any WS1 flash (B-EMG-NC-2)

Confirm (continuity test) whether the installed GPIO25 wiring is a normally-closed loop to GND. If it is a momentary NO button, it must be replaced with an NC loop first — WS1 firmware + NO button = permanent emergency. Pin stays GPIO25.

### 1.4 Time Machine export decision

Slim `toShdo` (omit the display-only duplicated action fields — `label`/`value`/`notes`/`target`/`delayMs` where they duplicate clip-level data — while keeping `cueClass`) vs accept persist-via-compact / RAM-only, plus the export-refuses-oversize guard. This is a format change to every Studio export; coordinator/Toby decision. (Slimming only `cueClass` will NOT fit the file — see `KNOWN_ISSUES.md` §3.)

### 1.5 Founder decisions still outstanding (Echo Immersive Sprint 1, Draft 0.1)

D-01 (Showduino route — how it gets finished and verified), D-02 (trading structure), D-03 (which Bush Hotel — the Clydach Vale/Blaenclydach venue; current independent operator and the person who can agree hire are unknown; the verbal agreement is not written), D-04 (ticket price / break-even vs subsidy — realistic scenario 16 nights × 90 guests × £15 = £21,600 against lean costs £34,760 loses ~£13,160; break-even ~153 guests/night at £15 or £24.14 ticket). Also: the trade mark check (Toby running it from his phone — results not yet reported back) and the Ui12 Default show export for a custom rig file. These are outside the firmware scope but they gate the May 2027 opening that the February milestone serves.

### 1.6 Workflow-file 403 block — Toby's part

The GitHub App cannot push workflow files (403, missing `workflows` permission, known since 2026-12-02; one feature request already filed — **do not re-file**). The 3 firmware workflow files (`p4-stage-engine-build.yml`, `embed-s3-studio.yml`, `shdo-host-tests.yml`) can only be installed by a human on github.com, using the pack at `~/workspace/showduino-review/round3/manual-workflow-files/` (`INSTRUCTIONS.md` + 4 files). The saved GitHub login must not be retried (rejected twice, 2026-12-02; Toby can't log into GitHub right now). Alternative for the P4 file only: PR #92 proposes deleting the dead workflow and relying on `active-arduino-builds.yml` — coordinator decision required; not decided here.

## 2. For ChatGPT (continuing without a ZIP)

1. Read this handover set on branch `muse/dev-handover-2026-12-07` (draft PR in `new_showduino`): `CURRENT_SYSTEM_STATE.md` for pinned state, `AUDIT_TRACKER.md` for the 77 items, `INTEGRATION_REGISTER.md` for the 11-step sequence, `BENCH_TEST_CHECKLIST.md` for hardware, `RELEASE_READINESS.md` for the verdict, `KNOWN_ISSUES.md` for the fix specifications.
2. Follow `INTEGRATION_REGISTER.md` §4 (steps 0–10) in order. Do not merge anything yet; re-run the affected suites after each step.
3. Merge #98 into #97's branch and #102 + #103 into #101's branch (both green, both test/production fixes verified in §1.1–§1.3 of the register). Do not apply the manual `studio-validate.yml` (duplicate wiring — #102 covers it).
4. Remember the two base-drift traps: regenerate the S3 bundle, never merge `WebAssets.generated.h`; flip #103's `ok === false` assertion only at the Round 2 rebase (it is true on the HIGHs branch — flipping it earlier turns the suite red).
5. Decide the dirty `round2/integration-firmware` worktree explicitly (committed `ef1cbf2` is the reference).
6. Do not treat PR #99's register as a verdict on WS1 (GitHub-only view; WS1 is local-only). Reconcile the two registers into one at step 9.
7. The manual workflow pack lives in the local workspace (`round3/manual-workflow-files/`) — ChatGPT cannot reach it; Toby or the coordinator must supply it, or the PR #92 decision must be taken first.

## 3. For the coordinator / next Muse session

1. **Get Toby's §1.1 approval first.** Then create the working branch and apply F-01–F-04 (WS1 + Director retry from #97 with #98's harness repair), one commit per fix, re-running `tools/director-tests` and `tools/production-tests` after each. Record exact commands + pass/fail.
2. **Verify the handover branch and draft PR** created by this task (URLs in the delivery report); confirm all 8 files landed under `docs/handover/` and that no workflow files were included.
3. **Re-verify the 74 recorded-FIXED items item-by-item** on the real integration candidate once it exists (HIGHs merged → Round 2 rebased → Round 3 integrated) — the stale-clone reconciliation in `AUDIT_TRACKER.md` is not that verification. Re-check the two non-reproducing sub-claims (H11(a); L06/L15/M19/M20/M24/L10 details).
4. **Resolve the follow-ups flagged in the firmware review:** C-1 (cue-cap 2048 vs 512 — confirm main's `showduino_shdo.h` value, decide the single enforced cap); C-2 (full 9-component pin audit — only GPIO25 checked); C-3 (per-component firmware version reporting / `FW:` stamp — not re-verified on main); C-4 (Round 2 headers absent from main — resolve via the register sequence, not ad-hoc copying); F-06 check (does main have the duplicate `pixelEngineEmergency()`?); the Comms traffic-suppression question (§1.1 of the firmware report).
5. **Resolve the Studio follow-ups:** M14/L12 constants (apply + verify by test run); lamp + ambience compilers (H09/H10 — #101 scope, then Round 2 `compileAmbience` at rebase); WS4 + WS5 completion on the Round 2 base (register step 8); M28, M12 (not re-verified), MOSFET compile parity H11/M30, save/autosave failure paths.
6. **Bench:** B-EMG-NC-2 first, then the checklist in phase order — emergency verification before any live-output performance. No bench test has passed anywhere; nothing is waived by code review.
7. **Do not** re-file the Workflows feature request; do not retry the saved GitHub login; do not merge anything to main without Toby; do not force-push or delete; do not merge `WebAssets.generated.h` (regenerate it).

## 4. Exact next steps (checklist)

- [ ] Toby gives the §1.1 plain-words approval (or declines — then work stays read-only + API writes).
- [ ] Toby (or an agent with browser access) installs the 3 manual firmware workflow files via github.com, or the coordinator records the PR #92 decision.
- [ ] #98 merged into #97's branch; #97 CI re-run to 17/17.
- [ ] #102 + #103 merged into #101's branch; #101 CI green; 3 new tests confirmed wired via #102.
- [ ] HIGHs PRs #97 (firmware) then #101 (website) merged into main — only after the above are green, drafts marked ready for review, and Toby approves.
- [ ] Round 2 branches rebased onto the new mains (bundle regenerated; #103 assertion flipped; #102 RAM-deploy test asserts 4-of-4).
- [ ] Round 3 firmware integrated one branch at a time (WS1 → WS2 → WS3 → WS6), suites after each; WS1 bench-gated by B-EMG-NC-2.
- [ ] WS6 website integrated; WS4/WS5 finished or formally deferred; two registers reconciled into one.
- [ ] Release candidate assembled (manifest for all 8 targets, 12-phase bench checklist, final audio inventory).
- [ ] Bench in phase order; M21 files in hand; S3 reflashed and confirmed (B-S3-1).
- [ ] February release gate recorded by Toby — only then does the verdict in `RELEASE_READINESS.md` change.

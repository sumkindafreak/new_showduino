# Showduino production-readiness program — Round 2 report

**Worked:** Friday 2026-12-04, 08:09–~11:00 GMT · **Ordered by Toby** ("Showduino always!")
**Audit:** `~/workspace/showduino-review/SHDO_AUDIT.md` (77 confirmed defects)
**Previous state:** HIGHs pass, 2026-12-04 06:45 GMT — 34 FIXED / 6 PARTIAL / 34 NOT FIXED / 3 UNVERIFIED
**Method:** local clones only for the round-2 work; five workstreams (cue policy, S3/Time Machine, MEDIUMs, LOWs/docs, validator) merged locally into two integration branches and re-verified by the coordinator. Nothing merged to main, nothing deployed, no hardware available — **no bench test is claimed as passed anywhere in this report.**

## Headline counts

**Whole audit after Round 2: 74 FIXED / 2 PARTIAL / 1 NOT FIXED / 0 UNVERIFIED** (was 34 / 6 / 34 / 3).

| Severity | Before | After |
|---|---|---|
| CRITICAL (7) | 6 FIXED, 1 PARTIAL (C07) | **7/7 FIXED** |
| HIGH (23) | 22 FIXED, 1 PARTIAL (H24) | **22 FIXED, 1 PARTIAL (H24)** — H10 deploy half and H21 now fully fixed |
| MEDIUM (32) | 4 FIXED, 3 PARTIAL, 3 UNVERIFIED, 22 NOT FIXED | **30 FIXED, 1 PARTIAL (M08), 1 NOT FIXED (M21)** |
| LOW (15) | 2 FIXED, 1 PARTIAL (L01), 12 NOT FIXED | **15/15 FIXED** |
| §6 suspected (12) | 0 examined | 2 fixed/resolved, 1 confirmed fact, 2 confirmed-not-fixed, 7 ruled out |
| §7 docs (14) | 0 addressed | 11 fixed, 2 already fixed, 1 verified not a finding |
| §11 validator | Not built | **Built** |

**Remaining open items:** H24 (remote pause remainder), M08 (reconnect resync handshake), M21 (11 real Time Machine audio files), SUS-03 (MP3 loop gap), SUS-12 (C3 Fire frame cost, needs bench timing). Everything else in the audit's confirmed 77 is fixed in code. **Verdict unchanged: NOT READY for February 2027 — no bench proof on real hardware yet, and no live audience show until the bench checklist passes.**

## The 10 items

### 1. Draft PRs for the HIGHs branches — DONE (open, draft, unmerged)

- **Website HIGHs PR #101** — https://github.com/sumkindafreak/showduino.com/pull/101 — branch `muse/audit-highs-website` @ `03c060de`, base main @ `06820c8f`, 15 files / 15 commits. **Blocked:** `.github/workflows/studio-validate.yml` — 403, the GitHub App lacks the `workflows` permission (same gap as 2026-12-02). Not retried. Fallback: Toby pushes it via github.com/browser. Consequence: the new tests are not wired into CI on this branch until that file lands.
- **Firmware HIGHs PR #97** — https://github.com/sumkindafreak/new_showduino/pull/97 — branch `muse/audit-highs-firmware`, base main @ `866a9a16`, 48 changed files / 48 commits. **Blocked (3 files, same 403):** `.github/workflows/p4-stage-engine-build.yml`, `.github/workflows/embed-s3-studio.yml`, `.github/workflows/shdo-host-tests.yml`. Not retried. **Caveat: the PR body overstates two items until the workflow files land — AUD-H20's fix lives ENTIRELY in the blocked `p4-stage-engine-build.yml`, so H20 is not actually in this PR; likewise the C07 drift-check CI wiring.** A follow-up comment on PR #97 noting this is proposed — it needs a decision (another approval card).
- Push mechanics: `push_files` (bulk snapshot) is blocked — 403 on the git trees API. `git push` is not available on this machine (no credentials). Fallback used: per-file `create_or_update_file` via `/tmp/push_one.py` (blob SHAs from local git). Each write surfaced an approval card to Toby, as expected. Firmware main moved since the HIGHs branch was cut (now `866a9a16`, "Regenerate S3 Studio WebUI bundle") — verified it only bumps the `buildUtc` timestamp, touches none of the HIGHs files.

### 2. Preserve Toby's working bench firmware and Director branch — DONE

No existing branch modified, rebased, or force-pushed — including `feature/director-v1.1-evolution` (Director PR #77) and all his branches. All new work on fresh branches off current mains. No force-pushes anywhere.

### 3. Cue failure policy — FIXED

Classification (decorative / production-critical / safety-critical) in code + docs + Studio + `.shdo` authoring. Report: `round2/reports/cue-policy.md`.
- Firmware `protocol/showduino_cue_policy.h` (215 lines: `CueClass`, `classifyCommand`, `classifyClipType`, `maxRetries`, `decideFailure`, `countsTowardNodeLossEstop`, `declarationAllowed`); Studio mirror `js/showduino-cue-policy.js`; specs `docs/cue-failure-policy.md` in both repos.
- Behaviour: decorative → log and continue; production-critical → controlled show stop; safety-critical → fail-safe immediately. Pixel cues are decorative by default, so **a missing pixel receipt never aborts the show — this settles the HIGHs open question** (should a missing pixel receipt abort like audio? No).
- `.shdo` `cueClass` declaration: author may declare it; upgrades allowed, safety defaults may never be downgraded (→ `SHDO_SAFETY_WEAKENED`); unknown name → `SHDO_UNSUPPORTED_ACTION`. Compiled cues carry no class field — the P4 re-derives the class from the command at dispatch, so hand-built timelines cannot smuggle a safety cue in as decorative.
- Node-loss ESTOP reconciled with the 3-abort rule: safety node loss escalates immediately (no 3-count); production loss aborts and counts toward the streak; decorative loss never counts, never aborts. Preflight: decorative not-ready logs and the show still starts; production/safety refuse the start.
- Retry bounds: decorative 2 retries (3 attempts), production-critical 3 retries (4 attempts), safety-critical 0 — fail-safe instead of retrying, because a retry could re-energise an output just switched off. Pacing 500 ms.

### 4. Retry deduplication — FIXED

Lost ACKs cannot repeat cue execution. Report: `round2/reports/cue-policy.md`.
- Shared primitive `protocol/showduino_cue_dedup.h` (150 lines): 32-entry ring of (seq, command fingerprint) — repeat = Duplicate (re-send ACK, do not execute), same seq with a different command or older than the window = Stale (never execute). Seq 0 = local/manual, always executes. ESTOP/EMERGENCY commands are never deduplicated (P4 resends them every reconciliation tick).
- Dedup at all 8 receivers: P4 timeline transfer (`Session::duplicate` re-sends the ACK without re-staging), P4 `AddMemoryCue` (identical staged cue dropped), Director retry path (verified — retries the identical frame, up to 3 attempts, 1 s ACK wait; P4 session dedup covers it), C3 Pixel Node, Audio Node pixel line, ESTOP pixel line, MOSFET, Lamp.
- Host tests prove a retried cue executes once (`test_cue_policy.cpp`, `test_timeline_runtime.cpp` — duplicate staged cue not appended).

### 5. Remote-node pause/resume — PARTIAL (H24 stays PARTIAL)

Show-clock synchronisation + remote freeze + emergency lockout. Report: `round2/reports/cue-policy.md`.
- P4 is the show-clock authority: `SHOW:CLOCK:<showMs>` at `SHOW:START` (0), then every 5 s while RUNNING; `SHOW:PAUSE` / `SHOW:RESUME` carry the frozen show time. Nodes freeze on pause and resume from the frozen time — not wall-clock.
- Pause freezes remote pixel, audio, MOSFET and lamp engines; resume restarts them from the frozen point. Emergency lockout: pause/resume commands are ignored/rejected during ESTOP / emergency lockout; an ESTOP that interrupts a pause latches RESUME off until a fresh show.
- **Remaining gaps (why PARTIAL):** the audio-node pixel engine freeze is incomplete (clock recorded, not paused) and the lamp flame phase jumps on resume. Both need node-side work + bench.
- Bonus fix: the C3 lamp node now handles IGNITE/EXTINGUISH (it previously silently dropped them — the first lamp cue of a show did nothing).

### 6. S3 Studio four-file consolidation — FIXED (C07)

Report: `round2/reports/s3-timemachine.md`.
- Overlay converged as far as it can go: 4 files, 4 allow-listed divergences, documented per-file in `web/studio-v4-overlay/overlay-differences.md` (`js/api.js` and `js/audio_browser.js` differ only in S3-only audio transport hunks; `js/studio-live-layers.js` and `js/studio-responsive-editor.js` have no website equivalent and are dormant — embedded but not loaded by the converged `studio.html`). Drift check green.
- Bundle regenerated (build `caf96e6b4016`, 51 authoring / 54 total assets, in commit `414f5f0`, verified byte-identical `studio-deploy.js` in the bundle) from website branch `muse/round2-s3-timemachine-website` @ `0006bb4`.
- **The device still needs reflashing by Toby** — a regenerated bundle is not a flashed device. After reflash, confirm via `GET /api/comms` (`webuiBuild` = `caf96e6b4016`).
- SUS-11 (bundle staleness) is resolved by this regen on the repo side.

### 7. Time Machine ambience deploy blocker — FIXED (H21 fully, H10 deploy half)

Report: `round2/reports/s3-timemachine.md`.
- The 5 p4-ambience clips no longer block RAM deploy: Studio compiles ambience (`compileAmbience()`), both firmware envelopes admit `AMBIENCE:`. Time Machine compiles to 392 commands matching the firmware compiler. **All 4 supplied productions are now RAM-deployable via Studio.**
- Note: the checked-in Time Machine file is 50,978 bytes, over the 48 KiB persist limit (V01) — Studio re-export compacts it to 32,258 bytes and fits. The validator flags the checked-in file; see §11 below.

### 8. All outstanding audit findings — systematically, in severity order

**MEDIUMs (report: `round2/reports/mediums.md`) — 26 FIXED, 1 PARTIAL (M08), 1 NOT FIXED (M21). Overall MEDIUMs now 30 FIXED / 1 PARTIAL / 1 NOT FIXED / 0 UNVERIFIED.**
- FIXED: M02, M03, M04, M06, M09, M10, M11, M12, M13, M14, M15, M16, M18, M19, M20, M22, M23, M24, M27, M28, M29, M30, M31, M32, M33, M34. Highlights: M23 Time Machine gains 9 scenes with sceneId/cueId on all 85 clips; M31 independent fade time (`PIXEL:SEGMENT:<id>:FADE:<ms>`); M28/M29 pixel ranges and commissioned counts 1–9 (M29: the 10-pixel floor is for *uncommissioned* lines only — house rule in `AGENTS.md` updated, `docs/manual/` wording fixed on the integration branch); M30 refuses over-long MOSFET pulses; M33 live global brightness surfaced in Studio; M34 lamp `SPD=`/`INT=`/`RAND=` emitted by both compilers.
- PARTIAL: M08 — P4 polls STATUS immediately on node reconnect and warns loudly on stale PLAYING/LOOPING; the full snapshot/resync handshake still needs node protocol work.
- NOT FIXED: M21 — the 11 real Time Machine audio files are not in the repo; nothing faked. Needs Toby.
- Notes: M24 pixel-engine emergency-white rendering has NO host test — bench-only. M30 recorded a separate silent truncation (`shdoClampU32` fallback 500 for out-of-range pulseMs) for the next pass.

**LOWs + §6 + §7 (report: `round2/reports/lows-docs.md`) — LOWs 15/15 FIXED.**
- L01: content fingerprint in `TL:END` / `LOAD:OK` — `ACK:SHOW:TL:END:<n>:<8-hex FNV-1a>` (firmware `ShowRuntimeOwner.h` via `sceneFingerprint()`; Studio `timelineFingerprint()` cross-checked: two-cue vector `4b3427b9` identical to firmware).
- SUS-01–12: 1 FIXED (SUS-09 build stamp — P4 `FW:` reply now carries `__DATE__`/`__TIME__`), 7 RULED OUT, 1 confirmed fact (SUS-04, the 48 KB limit is real), 3 confirmed-not-fixed-here (SUS-03 MP3 loop gap, SUS-11 bundle stale — superseded by the C07 regen in this round, SUS-12 Fire render cost unmeasured). SUS-02 open design question for Toby: should a latched emergency persist across a P4 reboot, or clear when the loop is healthy at boot?
- DOC-01–14: 11 fixed, 2 already fixed, DOC-09 verified not a finding. Includes the §5 build-identity gap: new "Which Studio build is this?" section in `overlay-differences.md`.

**§11 standalone .shdo validator (report: `round2/reports/validator.md`) — BUILT.**
- One canonical implementation in the website repo (`tools/shdo-validator/`: `shdo-validate.cjs` V01–V23, `cli.cjs`, `generate-limits.mjs` + `limits.json` with `--check` drift detection), 77 rule fixtures + `tests/shdo-validator.test.cjs`, README + Studio docs note. Firmware repo carries only the differential harness (no second implementation).
- Differential test: 40 files, 0 disagreements. CI wired in both repos (pins currently point at branch heads — must move to `main` on merge).
- Audit corrections caught by the differential process (validator follows firmware): pulse clips with `durationMs > 0` do emit a trailing OFF (Time Machine is 392 cues, not the audit's 402); `TYPE_MAX` is the compiled cue's buffer, not the clip type buffer; `pixelCount` only read inside `binding`; the refused case is 17 *auto* clips.
- Follow-ups: Studio integration (Export/Deploy/Import), S3-overlay vendoring, §11.4 Playwright round-trip test (needs a browser), Time Machine V01 (checked-in file 50,978 bytes; Studio re-export compacts to 32,258 and fits).

### 9. Docs, protocol specs, tracker — DONE alongside every fix

- Protocol specs written: `docs/cue-failure-policy.md` (both repos — cue classes, retry bounds, dedup, show clock, pause/resume, emergency lockout), pause/resume protocol, `.shdo` `cueClass` declaration, S3 build-identity section, M29 pixel-default rule.
- Tracker: `~/workspace/showduino-review/AUDIT_FIXES_CHECK.md` gained a Round-2 addendum (per-finding verdicts, new totals 74/2/1/0, integration reconciliations, what still needs Toby). Earlier checks untouched.
- Integration reconciliations recorded in the addendum: (1) M04 vs dedup — length/control-char rejections stand, exact duplicates accepted-without-append (retry semantics win; SD parser still rejects duplicates in files); (2) Time Machine notes combined; (3) `ShdoStatus` enum keeps both `SHDO_TOO_MANY_DEVICES` and `SHDO_PULSE_TRUNCATED`; (4) `overlay-differences.md` stale-bundle paragraphs updated to build `caf96e6b4016`; (5) M29 manual wording; (6) accidentally committed test binaries restored to base.

### 10. Bench checklist — DONE

`~/workspace/showduino-review/BENCH_CHECKLIST.md` — comprehensive physical checklist: smoke tests, B-EMG-1..10 (incl. ESTOP-interrupted pause, safety fail-safe, emergency-white), B-CUE-1..11 (incl. injected ESP-NOW interruption, duplicate delivery, pixel-receipt-continue, audio-failure stop), B-AUD-1..8, B-LGT-1..13, B-REP-1..7, B-S3-1..3, plus the open design questions to settle on the bench. Every item states what to do, what to observe, and the pass criterion. **Nothing in it is marked passed.**

## Branches

| Repo | Branch | Base | Head | Contents |
|---|---|---|---|---|
| website | `muse/round2-integration-website` | `84c7251` (HIGHs) | `e132350` | s3-timemachine, cue-policy, mediums, lows-docs, validator merged; M13 AMBIENCE reconciliation; validator expectations updated for M23 scene growth (Time Machine fixture 73,809 pretty / 45,923 compact) |
| firmware | `muse/round2-integration-firmware` | `84183d3` (HIGHs) | `dd53caa` | s3-timemachine, cue-policy, mediums, lows-docs, validator merged; M04/dedup reconciliation; M29 manual wording; test binaries restored |

Both local only. Round-2 branches stay local until the HIGHs PRs merge; then rebase onto new main. **Do not push round-2 branches yet.**

## Test results per group (coordinator re-ran each)

| Group | Website | Firmware host suite |
|---|---|---|
| HIGHs branches (baseline) | 37/37 PASS | 449 PASS |
| Cue policy (items 3–5) | 38 test files, all pass | 495 PASS, 0 FAIL |
| S3 / Time Machine (items 6–7) | all pass | 456 PASS, 0 FAIL |
| MEDIUMs | 44 test files, all pass | 515 PASS, 0 FAIL |
| LOWs / docs | all pass | 480 PASS, 0 FAIL |
| Validator | all pass | 449 PASS, 0 FAIL (+ differential 40 files, 0 disagreements) |
| **Integration (final)** | **47 test files, 47 PASS, 0 FAIL** | **599 PASS lines, exit 0** (incl. differential 40 files, 0 disagreements) |

No Arduino compile was available on this machine; CI build jobs on the draft PRs are the compile proof (not yet run on the round-2 branches — they are local only). No hardware; no bench test claimed passed.

## Design decisions made (and flagged for Toby)

1. **Missing pixel receipt never aborts the show** (settles the HIGHs open question). Pixels are decorative; foreground audio still aborts.
2. **Retry bounds:** decorative 2, production-critical 3, safety-critical 0 (fail-safe instead). Pacing 500 ms.
3. **Failure actions:** decorative → Continue (log); production → ControlledStop; safety → FailSafe immediately.
4. **Node-loss ESTOP:** safety loss escalates immediately; production loss aborts and counts toward the 3-abort streak; decorative loss never counts.
5. **`.shdo` `cueClass`:** upgrades allowed, safety downgrade refused (`SHDO_SAFETY_WEAKENED`); class re-derived at dispatch, never trusted from the file.
6. **Dedup rule:** non-zero seq on every retriable cue; 32-entry ring; repeat re-sends ACK without executing; stale never executes; ESTOP never deduplicated.
7. **Show clock:** P4 authority; `SHOW:CLOCK` every 5 s while RUNNING; pause/resume carry frozen show time.
8. **ESTOP-interrupted pause:** RESUME stays refused after the clear until a fresh show.
9. **Studio does not retry the `SHOW:TL:*` upload** — that legacy path has no receiver-side dedup; retries live at the cue layer.
10. **C3 lamp IGNITE starts the carbide flame** (was silently dropped).
11. **M04/dedup reconciliation:** RAM-path duplicates accepted-without-append; SD parser still rejects them in files.
12. **M29 house rule:** 10-pixel floor is for uncommissioned lines only; commissioned 1–9 honoured.
13. **SUS-02 (open, for Toby):** should a latched emergency persist across a P4 reboot, or clear when the loop is healthy at boot?
14. **Dormant overlay files + S3 mobile colour (open, for Toby):** keep or delete `studio-live-layers.js` / `studio-responsive-editor.js`?
15. **M08 follow-up (open, for Toby):** full snapshot/resync handshake, or is the loud reconnect warning enough?
16. **Lamp phase jump + audio-pixel freeze (open):** known H24 partials — do they block the February show?

## What still needs Toby

- **Bench tests** — `BENCH_CHECKLIST.md`. All §12 tests, none passed. Most urgent: B-EMG-1/2/3/6, B-CUE-2/4, B-AUD-1, B-REP-5/6.
- **Reflash the S3** with bundle `caf96e6b4016`, then confirm via `GET /api/comms`.
- **The 11 real Time Machine audio files** (or confirmed lengths) — M21 / B-REP-5/6.
- **The design decisions in §5 above** (items 13–16 in particular).
- **Workflow files** via github.com/browser (4 files blocked by the missing `workflows` permission) + the proposed PR #97 body-correction comment.
- **Tests on new main** (from the post-merge re-review, still unanswered): approve running the website node tests on a local main clone, or confirm the post-merge `studio-validate` run in Actions.
- **Bench the H24 remainder** (audio-pixel freeze, lamp phase jump) and the M08 resync question.

## Plain-language summary for Toby

The big push is done, and on paper the system is nearly there: 74 of the 77 problems the audit found are now fixed in the code, and none are left unverified. The safety-critical seven are all fixed, every LOW is fixed, and the only confirmed problem still standing is the Time Machine audio timings — because the 11 real sound files aren't in the code, so nobody can check the timings against them yet. Two things are half-done: pausing still doesn't fully freeze the sound box's pixels or the lamp flame, and a sound box that reboots mid-show gets flagged loudly but isn't automatically brought back in line.

What that doesn't mean: it's not ready for a live show yet. Nothing here has run on real hardware — every bench test still has to be done by you on the bench, starting with the safety ones, and the little Studio box on the S3 still needs reflashing with the rebuilt bundle before it actually has any of this. Two draft requests are open for you to look at (the website one and the firmware one) — neither is merged, and three small automation files couldn't go in with them because of a permissions gap, so those need your browser. The full to-do list for the bench is in the checklist, and the one thing only you can supply is those 11 Time Machine sound files.

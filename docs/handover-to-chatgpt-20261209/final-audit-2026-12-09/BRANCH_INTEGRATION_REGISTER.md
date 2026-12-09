# Showduino — Branch integration register

**Date:** 2026-12-09 · **Audit:** Final cross-repository reconciliation & release-readiness audit (Toby's brief, 9 Dec 2026, target Feb 2027)
**Repos:** firmware `sumkindafreak/new_showduino` · website/Studio `sumkindafreak/showduino.com`
**Rule of this register:** a branch is listed as merge-ready only on evidence (base, diff, test/CI evidence). Nothing here is merged, pushed or deleted by this audit. `gh` is NOT authenticated in this VM — PR merge state and CI rollups could not be confirmed via `gh`; PR status below rests on public PR pages (fetched 2026-12-09) and `git ls-remote`.

## 0. Headline

| Fact | Firmware | Website |
|---|---|---|
| Main HEAD | `3f17752` (8 Dec 18:21, timestamp-only bundle regen) | `06820c8` (PR #100 merge) |
| Remote heads | 115 | 128 |
| Branches merge-ready as they stand | **1** — `docs/gpio25-wiring-2026-12-08` (docs-only) | **0** |
| Local integration branch | `muse/dev-integration-2026-12-07` @ `b846e95` (local only, never pushed) | `muse/dev-studio-integration-2026-12-07` @ `618971d` (local only, never pushed) |
| ChatGPT integration branch | `chatgpt/release-integration-20261208` @ `c487d22` | `chatgpt/release-integration-20261208` @ `a3801d1f` |
| Round 2/3 branches on GitHub | **None** — Round 2/3 work exists only in local `~/workspace/showduino-review/round3/` trees | **None** |

**The single most important fact in this register:** there are now **two parallel integrations in each repo** (one Muse, one ChatGPT), neither containing the other's unique work. No branch is the integration candidate as it stands. The merge sequence in §5 picks one vehicle per repo and ports the other's unique commits onto it.

## 1. Firmware repo — `sumkindafreak/new_showduino`

### 1.1 Branches that matter

| Branch | HEAD | Base / merge-base | vs main | Contents / unique functionality | Conflicts / duplicates | Merge readiness |
|---|---|---|---|---|---|---|
| `main` | `3f17752` | — | — | Handover docs merged (PR #100, `855b2226`, 8 Dec 06:04) + 1 timestamp-only bundle regen. No Session 2 fix commits. | — | — (live branch) |
| `muse/dev-integration-2026-12-07` (LOCAL only) | `b846e95` | `c0c2ddff` | +7 / −12 | F-01 GPIO25 momentary pinning; F-02 NVS latch; F-03 invalidation + RESUME refusal + M09 load-failure recording; F-04 Director retry; WS2 engine layer; WS3 spec doc; WS6 overlay convergence + M29 + bundle `2b4c04cc9e3c`. Host-tested: director 138 PASS, production 536 PASS, **re-run 2026-12-09, exit 0**. | Does NOT contain the PR #100 handover docs (12 behind main). Parallel latch work on `chatgpt/release-integration-20261208` conflicts (different implementation). | **Not merge-ready as-is:** needs rebase onto current main, then review. |
| `chatgpt/release-integration-20261208` | `c487d22` | `855b2226` | +59 / −1 | Merge `59fb9bb` brings #97 HIGHs + #98 onto current main, then 9 new commits: emergency abort + RESUME refusal (`e5219bc`), independent NVS latch persist (`f9330a7`), remote OTA apply disabled for USB-only bench candidate (`bcc1c2f`, `OTA_DISABLED_BENCH_USB_ONLY`), reproducible USB bench packaging (`tools/release/build_bench_candidate.py`, 10-target workflow `bench-firmware-packages.yml`), bench-checklist rewrite (`c487d22`). H13 firmware half present (`protocol/showduino_web_timeline_upload_policy.h:49-53`). | **Duplicate/conflicting latch implementation** vs F-02/F-03 (record-based vs `showduino_emergency_latch.h` + `EmergencyLatchStore`). **No** `showduino_cue_dedup.h` / `cue_policy.h` / `show_clock.h` / `node_reconcile.h` — this is NOT a Round 2 rebase despite the name. No `emergencyInvalidatedPerformance` symbol. No M09 recording, no WS2 engine layer, no WS6 bundle regen (bundle still main's `1f712faafdda`). | **Not merge-ready:** unreviewed, 59 commits, latch conflict; needs a founder decision on latch policy + porting of Muse's unique work + host-test re-run. 1 behind main (`3f17752`). |
| `docs/gpio25-wiring-2026-12-08` | `bd7fe04` | `3f17752` | +2 / −0 | Docs-only. Fixes `docs/comms-ota.md:108` ("P4 GPIO25 hardwired NC" → momentary NO button, active LOW, pull-up; cut wire reads HIGH, not fail-safe) + a status note in `docs/manual/SHOWDUINO_USER_MANUAL.md`. **Verified by diff.** | None. Based on current main. | **MERGE-READY.** Docs-only, clean, based on current main. Recommend merging first; it removes a safety-critical documentation error. |
| `chatgpt/status-colour-c3-recovery` | `03977d35` | itself | +0 / −531 | Status-colour harmonisation + Emergency-white bypasses cosmetic brightness (Sep 2026-era work). | Superseded by main in every respect; nothing in it is newer than main. | **Do not merge. Already IN main** via PR #20 (merge `6242927`). Prior audits were wrong on this. Delete only with Toby's approval. |
| `muse/audit-highs-firmware` (PR #97 head) | `125f9ad` | `866a9a1` | +48 / −18 | HIGHs fixes: C01 Director retry + pixel receipts, C07 overlay 12→4, H02 audio inventory validation, H06 per-clip STOP, H12 fade/pan/rate refusal, H13 firmware upload policy, H18 timeline transfer tests, H19 atomic `PLAY::VOL`, H24 P4-local pause freeze + StartAt reconstruction. Host suite claimed 449 PASS on the branch (Session 1 record; NOT re-run here). | Overlaps F-04 (Director retry — F-04 was ported FROM this branch) and WS6 (overlay convergence — dev-integration converged 4→1, this branch 12→4; reconcile, don't stack blindly). | Not merge-ready: draft PR, base 18 behind main, host-checks FAILED 2026-12-04 with no evidence of a rerun; 3 workflow files missing (403). Needs rebase + CI re-run. **Superseded as a merge vehicle** by `chatgpt/release-integration-20261208` (same content on a current base). |
| `muse/dev-handover-2026-12-07` | `eaba8652` | itself | +0 / −3 | Session 2 handover sync (tracker, next actions, session 2 report). | None — fully merged. | **Already merged** (content in main via `855b2226`). No action. |
| `chatgpt/pre-muse-integration-register-20261207` (PR #99 head) | `49a2e2c` | `c0c2ddff` | +1 / −12 | Docs-only integration register + release gates. | None (docs). | Mergeable in principle, but PR #99 status unconfirmed (see §3); docs partially stale (predates Session 2). **Do not merge as a competing register** — the reconciled register is already on main (PR #100). |
| `chatgpt/muse-director-retry-tests-20261207` (PR #98 head) | `8904835` | `866a9a1` | +49 / −18 | Test-only: Director retry harness repair. Shares base with #97; content already ported into dev-integration via F-04 (`29426f0`) and inside `release-integration` via merge `59fb9bb`. | **Duplicate of F-04's test content** (ported, not merged). | Do not merge separately. PR #98 status unconfirmed (see §3). |
| `feature/performer-input-node` (PR #83, STOMP prototype) | `3be19a6` | `0ad300e` | +4 / −113 | Isolated C3 performer-input prototype: `firmware/c3-performer-input-node/` (README, BoardConfig, 381-line `.ino`), 1–3 buttons (pins 4/7/3, proposed/unverified), OLED, ESP-NOW bench receiver. | None with release code (isolated directory). Pins B/C + RGB are "new, unverified assignments" per its own BoardConfig. | Not merge-ready for release: 113 behind main, prototype only, no host-test/CI evidence, no emergency lockout / replay protection / WebUI / persistent settings (V0.2.0 scope unimplemented). Keep isolated; do not let it gate February. |
| `fix/emergency-persistent-latch` | `31f160c` | `a8b3cb8` | +28 / −455 | Earlier latch work (28 commits, incl. CI evidence + acceptance doc). Very stale base (455 behind). | **Superseded** by F-02 (dev-integration) and by `chatgpt/release-integration-20261208`'s record-based latch — three parallel latch implementations now exist. | Do not merge. Superseded; needs a latch-authority decision. |
| `muse/audit-highs-firmware-comms` | `f191e95` | (Round 3 clone) | — | H02 deploy-time audio validation (Comms side). Local-only ref in Round 3 clones. | Sub-branch of the #97 work; fold into the #97 rebase, not separately. | Not merge-ready alone. |
| `muse/audit-highs-firmware-runtime` | `e399497` | (Round 3 clone) | — | C07 overlay 12→4 + drift check (runtime side). Local-only ref. | Sub-branch of #97/C07 work; overlaps WS6 convergence. | Not merge-ready alone. |

### 1.2 The `fix/*` branches — mostly already merged (new finding)

31 `fix/*` heads on origin. **27 are fully merged into main** (merge-base = branch HEAD, i.e. +0 ahead): `fix/audio-a1s-stutter-buffering`, `fix/audio-status-gpio5`, `fix/audit-active-cue-failure`, `fix/audit-audio-compiler`, `fix/audit-audio-execution-session`, `fix/audit-indexed-timeline-transfer`, `fix/audit-mosfet-safety`, `fix/audit-p4-readiness-shutdown`, `fix/audit-production-fixtures`, `fix/audit-production-persistence`, `fix/audit-shdo-required-safety`, `fix/audit-studio-convergence`, `fix/audit-upload-retry`, `fix/automatic-10-pixel-show-lines-20261024`, `fix/chamber-audit-integration`, `fix/director-emergency-clear-recovery`, `fix/director-live-status-feedback-20261120`, `fix/director-timeline-delivery`, `fix/dual-pixel-bench-production`, `fix/emergency-node-reconnect`, `fix/live-playback-refresh`, `fix/mosfet-reconnect-hold-20261102`, `fix/phase3-s3-overlay-pixel-parity`, `fix/phase3-shdo-studio-export-compat`, `fix/w005-shdo-action-value-parser`, `fix/w005-shdo-command-truncation`. These are historical, not outstanding work — which is why main already contains the C03/C05/H01/H03/H07 fixes (see `AUDIT_TRACKER_RECONCILED.md`).

4 have unmerged commits: `fix/audit-build-coverage` (+2/−103, docs: P4 build authority), `fix/embed-studio-refresh-main` (+1/−756), `fix/emergency-persistent-latch` (+28/−455, superseded — see above), `fix/webui-live-emergency-clear-copy-76` (+3/−143, live-page emergency text). None is release-blocking on its own; all need rebase before any merge.

### 1.3 Other firmware branches (summary)

- `integration/fastled-foundation-20261102` (`9e9600c`, +0/−265, merged-ancestor state — its opt-in FastLED strip backend is in main), `integration/director-fastled-optin-20261102` (`a54851d`), `integration/s3-lamp-fastled-optin-20261102` (`e722723`): FastLED opt-in foundations, already in main's ancestry in substance; the backend exists behind the opt-in macro.
- `feature/pixel-engine-2-fastled-foundation` (`d298fad`, +7/−468): FastLED failed-allocation handling + Director scale8 isolation. Unmerged, stale; needs rebase if wanted.
- `feature/audio-a1s-mp3` (`e8ea73f`, +0/−411): MP3 emergency/stop sample handling. Old.
- `feat/emergency-status-pixels` (`e0ed931`, +10/−474): two-pixel fault alternating pattern. Unmerged.
- `feat/phase3-pixel-segment-policy` (`667e806`, +0/−317): merged PR #66.
- `plugin-bus-v1` (`ff8eea9`, +4/−803), `release/showduino-v1.0-reconciled-20261118` (`7d511a2`, +0/−150), `cursor/*` (8 branches, all deeply behind main, 252–823 commits — stale Cursor work), `copilot/*`, `agent/*`, `docs/*` (~30 historical docs branches): no release relevance; not individually assessed beyond HEAD/subject. No Round 2 or Round 3 branch exists on origin at all.

### 1.4 Round 2 / Round 3 firmware branches (local clones only — NOT on GitHub origin)

SHAs from `~/workspace/showduino-review/round3/` clones. These branches were never pushed; `git ls-remote` on origin returns none of them.

| Branch | HEAD | Contents | Status |
|---|---|---|---|
| `muse/round2-integration-firmware` | `dd53caa` | Round 2 integration. **HAS** `protocol/showduino_cue_dedup.h`, `showduino_cue_policy.h`, `showduino_show_clock.h`. No `node_reconcile.h`, no `emergency_latch.h`. Has `SHDO_TOO_MANY_DEVICES`, `SHDO_PULSE_TRUNCATED`, `tools/shdo-validator/`. | **The rebase target.** Uncompiled, un-host-tested in this VM, ~934 commits of history, far diverged from current main. |
| `muse/round2-cue-policy-firmware` | `65910f0` | Cue policy + dedup + show-clock headers; cue-failure-policy + pause-resume-protocol specs. | Source for WS4. Uncompiled. |
| `muse/round2-mediums-firmware` | `10a7372` | Mediums fixes incl. M34 (lamp `SPD=`/`INT=`/`RAND=` emitted when non-default — verified in source at `showduino_shdo.h:1164-1166`). No dedup/policy/show-clock headers. | Uncompiled. |
| `muse/round2-lows-docs-firmware` | `2101a0c` | DOC fixes + S3 build identity. No new protocol headers. | Docs only. |
| `muse/round2-s3-timemachine-firmware` | `414f5f0` | C07 + H10 deploy half + H21: overlay convergence, bundle regen, RAM-deploy Time Machine. | Uncompiled; superseded in part by WS6 bundle. |
| `muse/round2-validator-firmware` | `5862c26` | Validator website pin move. | Website-side pin; firmware side is the validator CLI. |
| `muse/round3-emergency-firmware` | `cdd4c1a` | WS1: persistent latch + **NC-loop change** (`SHOWDUINO_ESTOP_ASSERTED_LEVEL HIGH`, BoardConfig.h:170-171) + performance invalidation. HAS dedup/policy/show-clock/latch headers (Round 2 base). | **DO NOT APPLY as-is:** the NC-loop flip contradicts the confirmed momentary NO wiring — flashing it would sit the rig in permanent emergency. F-01/F-02/F-03 are the adapted ports of this work. |
| `muse/round3-h24-firmware` | `299d007` | WS2 full: remote-node pause/resume incl. protocol wiring. HAS dedup/policy/show-clock. | Source for WS2 wiring. Uncompiled. |
| `muse/round3-m08-firmware` | `ef1cbf2` | WS3: `protocol/showduino_node_reconcile.h` + `tools/production-tests/test_node_reconcile.cpp` (167-check suite) + 4 P4 link wirings + 5 node-side snapshot replies. HAS all four Round 2 headers. | Source for M08 code. Node-side replies uncompiled. |
| `muse/round3-policy-firmware` | `fb420bb` | WS4: carried cue class (emergency signage never decorative; author upgrades preserved), MOSFET refusal, MP3 loop gap, Fire cost. `showduino_cue_policy.h` verified (classes Decorative/Safety-Critical, retry counts by class). | Source for WS4. Uncompiled; end-to-end carried-class path untraced. |
| `muse/round3-studio-firmware` | `39186eb` | WS6: production fixes, first-audio-test window, all-nodes bench doc. HAS dedup/policy/show-clock. | Largely ported as WS6 on dev-integration. |
| `muse/round3-validator-firmware` | `dd53caa` | Same HEAD as Round 2 integration (validator workstream branched from it). | See Round 2 integration. |

## 2. Website repo — `sumkindafreak/showduino.com`

### 2.1 Remote branches — `git ls-remote --heads`, 2026-12-09

**128 remote branches.** **No `round2/*` and no `round3/*` branch exists on the GitHub remote.** The Round 2 integration base (`round2/integration-website` @ `e132350`) and the Round 3 workstream trees exist **only** as local directory copies under `~/workspace/showduino-review/round3/`.

| Branch | Remote HEAD | Purpose / evidence | Merge readiness |
|---|---|---|---|
| `main` | `06820c8` | Merge PR #100 (`fix/audit-studio-validation-pixels`). Unchanged since 8 Dec. | — (live branch) |
| `muse/dev-studio-integration-2026-12-07` | **not on remote** (local only) | Session 2 integration branch. HEAD `618971d`. `.git/logs/HEAD`: cloned from main `06820c8`, merges `be16c9d` (#101), `cea668e` (#102), `e70ebd5` (#103), commits `582914c` (M14/L12), `618971d` (oversize guard). 23 ahead of main per refresh. | **Closest to ready, not ready.** Local merges clean, Session 2 host tests 7/7 (carried, not re-run). Never pushed, no CI run on GitHub, tests not re-run today, needs Toby approval + a PR. Do not merge the local branch directly; the GitHub sequence is #101 → #102 → #103 → main, then re-apply the two local fix commits. |
| `muse/audit-highs-website` | `03c060de` | PR #101 head. HIGHs Studio fixes (H09/H13/H21/H23/H06/H19). | Draft, open (§3). Not mergeable as-is: new tests not wired into CI; needs the manual `studio-validate.yml` or #102's wiring + green CI + Toby approval. |
| `chatgpt/muse-studio-regression-suite-20261207` | `7c561149` | PR #102 head. Test-only: wires 3 regression suites into the upload-policy test. | Open draft (§3). Mergeable **into #101's branch only**, after #101. Test-only, no production code. |
| `chatgpt/explicit-p4-ambience-binding-20261207` | `b76c9624` | PR #103 head. Explicit `p4-ambience` binding + round-trip tests. | Open (inferred, §3). Production fix needed; `ok === false` assertion must NOT be flipped until the Round 2 rebase. |
| `chatgpt/release-integration-20261208` | `a3801d1f` | **New since Session 2.** Merge `befdf3d` integrates HIGHs + #102 + #103 (the same integration Muse did locally in Session 2, independently), + commit `a3801d1` (UTF-8 wire-byte counting for the 63-byte P4 command limit, CR/LF/NUL rejection, deploy-path oversize refusal, independent L12 fix). 20 ahead / 0 behind main. | **Unknown-to-ready pending small rework:** run the website suite on its HEAD and confirm green; port Muse's `582914c` (M14 `<=63`) and the `exportCurrentProject` oversize guard onto it (or port `a3801d1` onto Muse's branch — pick one vehicle); resolve the H13 comment against the chosen firmware vehicle; confirm PR state via authed `gh`. **This is the better website vehicle** (based on current main, 0 behind). |
| `muse/website-fixes-w01-w83` | `6c0cdd84` | PR #97 head. W01–W83 website fixes; **merged 2 Dec** (`ccac988d`). Tip unchanged since. | **Superseded.** Branch is stale history; do not re-merge. Its 4 workflow files are a separate story (§4). |
| `fix/audit-studio-validation-pixels` | `d663431` | PR #100 head. **Merged** — main HEAD `06820c8` is its merge commit. | Merged. Done. |
| `fix/audit-studio-compiler` | `2fc965db` | Website PR #99 per IMPLEMENTATION_STUDIO §2 (46 behind main at the time). Must not be merged; reconcile deltas against #101 only. | **Do not merge.** Stale. |
| `chatgpt/configurable-showduino-target` | `02814463` | Older ChatGPT branch. | **Already IN main** via PR #46 (merge `a667381`). NOT an orphan. Nothing to do. |
| `chatgpt/fix-build-show-controls` | `37a2f1da` | Older ChatGPT branch. | **Already IN main** via PR #45 (merge `9e6e6cb`). NOT an orphan. Nothing to do. |
| `develop` | `2be299a3` | Long-lived `develop` (= `feature/mobile-timeline-overhaul` SHA). Predates the audit; not the integration line. | Stale / superseded by main. |
| `release-v1` | `fbc77c7a` | Old release branch. | Stale. |
| All other branches (~110) | — | `agent/*`, `copilot/*` (15), `feature/*` (~25), `fix/*` (~20), `w001–w005/*`, `repair/*`, `docs/*`, `studio/*`, `hauntsync-*`, `launch/*`, `media/*`, `site/*`, `tmp-do-not-use`, `congenial-broccoli`, `sumkindafreak-patch-1`, etc. All pre-December work, none referenced by any current PR, audit item, or workstream report. | Not individually assessed (no `git log/diff` permitted). No evidence any of them carries audit-fix code; the fix code lives on the #101/#102/#103 branches, the local integration branch, and the Round 2/3 local trees — not on these. Treat as stale unless a future pass diffs one specifically. |

### 2.2 Duplicates, conflicts, superseded work (website)

- **#101 vs `fix/audit-studio-compiler` (#99) vs `fix/audit-studio-validation-pixels` (#100, merged):** #100 is on main. #99 is stale and must not be merged. #101 is the live HIGHs line; no duplicate HIGHs implementation exists elsewhere on GitHub.
- **#102 vs manual `studio-validate.yml`:** duplicate wiring. #102's mechanism is the single wiring; the manual file must not be applied.
- **`chatgpt/release-integration-20261208` vs the integration branch:** overlaps on every HIGHs/#102/#103 file plus the guard area. Divergent lines concentrated in: `studio-deploy.js` (wire-bytes + `assertP4ExportSize` + H13 comment), `studio-firmware-limits.js` (L12 + cue-cap wording), `studio-shdo-v2.test.cjs` (M14 `<=100` vs `<=63`), `studio-projects.js` (Muse guard vs ChatGPT untouched). Resolve by picking one vehicle (§5).
- **Round 2 base vs integration branch:** the Round 2 website tree (`e132350`, with `tools/shdo-validator/`, `js/showduino-cue-policy.js`, `compileAmbience`, cue-class stamping) exists only locally in `round3/`. The integration branch is a **different base** (main + #101/#102/#103) and does **not** contain any Round 2 code. The Round 2 rebase is still the single biggest remaining step.
- **WS6 overlay convergence vs Round 3 `ws-studio` tree:** the ws-studio tree converged more overlay files against its Round 2 base, but those deletions were **not** ported to this tree. Correction: Session 2's "4 files → 1" is overstated — the tree went from 13 overlay files to 10.

## 3. PR status with evidence

`gh` unauthenticated; no `gh` check was possible. Evidence is public PR pages (fetched 2026-12-09) + `git ls-remote refs/pull/*`.

### Firmware

| PR | Page shows | Evidence | Conclusion |
|---|---|---|---|
| #97 AUD HIGHs (firmware) | **Draft**, "Do not merge" | Body: local branch head `84183d3`, base main @ `13dc448` (stale). Round 3 correction in body: H20 workflow + C07 drift-check CI wiring NOT in this PR (3 workflow files 403-blocked). Host-checks FAILED 2026-12-04, no rerun evidence. `refs/pull/97/head` = `125f9ad`. `refs/pull/97/merge` ref exists (`96d4a4e`) — GitHub's automatic mergeability-test ref, not a merge. No merge commit in main's log. Head branch still present. | **Open draft, NOT merged.** |
| #98 Director retry harness (test-only) | Page text shows **"Merged"** AND body says **Draft, "No firmware changes, no workflow changes, no merge. Parent PR #97 remains blocked"** | Body: "Targets Muse's firmware branch, not main." `refs/pull/98/head` = `8904835` (branch still present). No merge commit in main's log — and a merge into the #97 branch would not show in main's log anyway. `refs/pull/98/merge` ref exists (`f32f735`) — again the automatic test ref. | **NOT proven merged. Treat as NOT merged.** The page's "Merged" word is contradicted by the PR's own body and by the head branch still existing. Needs authed `gh pr view 98` (state, mergedAt, base) to settle. Do NOT record it as merged. |
| #99 Integration register / release gates (docs) | Page text shows **"Merged"** AND body says **Draft**, "Documentation-only… Draft for handover reconciliation" | Same pattern as #98. `refs/pull/99/head` = `49a2e2c` (branch still present). No merge commit in main's log. `refs/pull/99/merge` ref exists (`bb2716e`). | **NOT proven merged. Treat as NOT merged.** Same caveat as #98; needs authed `gh`. |
| #100 Handover docs | **Merged 2026-12-08 06:04** (merge `855b2226`) | Verified live on GitHub. 9 handover docs under `docs/handover/` now on main. | **Merged. Done.** Documentation only; no firmware changed. |

### Website

| PR | Status (evidence) | Head branch / SHA | CI (carried, not re-verified) |
|---|---|---|---|
| #101 — AUD HIGHs (website) | **OPEN DRAFT, unmerged.** PR page fetched 2026-12-09 11:03 UTC: "Draft — audit HIGHs fixes, website half. Base main @ 06820c8". Body: "Do not merge." `ls-remote`: branch still present at `03c060de`; main unchanged at `06820c8`. Body is stale on its head SHA ("local branch head 84c7251" vs remote `03c060de`). | `muse/audit-highs-website` @ `03c060de` | Body claims 8/8 CI success and "37/37 PASS on the branch (34 pre-existing + 3 new)" as a **local** run. The 3 new tests are **NOT wired into CI on this PR** (updated `studio-validate.yml` could not be pushed, 403). Not re-verified. |
| #102 — Test-only: run all Muse deployment regressions in Studio Validate | **OPEN, unmerged.** PR page fetched 2026-12-09 11:03 UTC: search index status "open"; body: "Parent #101 remains draft and unmerged. CI and firmware/bench parity are still required". Cloudflare Pages preview deploys succeeded 2026-12-07. `ls-remote`: branch still present at `7c561149`. | `chatgpt/muse-studio-regression-suite-20261207` @ `7c561149` | Body/register claim 4/4 incl. `validate-studio` (carried). Not re-verified. |
| #103 — Explicit P4 ambience binding | **OPEN (inferred), unmerged — PR page not fetched.** No #103 page surfaced in search; `gh` unauthenticated. Evidence against merge: `ls-remote` branch still present at `b76c9624`; main unchanged at `06820c8`; #101 (its base) is still draft/unmerged, and #103 targets #101's branch, so it cannot be on main. | `chatgpt/explicit-p4-ambience-binding-20261207` @ `b76c9624` | Register claim 8/8 CI (carried). Not re-verified. |
| #97 (website) W01–W83 fixes | **Merged 2026-12-02 16:34** (merge `ccac988d`, base `850dea0`). Distinct from firmware PR #97. | `muse/website-fixes-w01-w83` @ `6c0cdd84` | Criticals landed (W01 age gate, W02 panel scripts, W03 Timeline, W04 host); 5 tests passed; live check clean. Not in the merge: 4 workflow files (permission-blocked), W78, W70 Turnstile held, W59 HSTS preload held, W50 invalid. |
| #100 (website) Studio validation pixels | **Merged** — main HEAD `06820c8` is its merge commit. | `fix/audit-studio-validation-pixels` @ `d663431` | Merged. Done. |

**Dependency that still bites:** #102's three new tests exist only on #101's branch, so they run nowhere on main until #101 lands; on #101 itself they are not wired into CI until either the manual `studio-validate.yml` lands (blocked — and it would duplicate #102's wiring) or #102 merges into #101's branch. The Session 2 local merge is the only place all three suites run together, and only as a local `node` run.

**#103 assertion:** `tests/studio-shdo-v2.test.cjs` on the integration branch still asserts `ShowduinoDeploy.compileShdoForStage(implicitNodeDoc).ok === false` ("Do not widen the RAM deployment policy") — **re-verified in source**. Correctly NOT flipped: on this base there is no `compileAmbience`, so the assertion is true. Flip only at the Round 2 rebase, with the H10/H21 comment.

## 4. Workflow files / CI state

### Firmware workflows

- `.github/workflows/p4-stage-engine-build.yml` on main is **still dead** (paths `stage-engine/esp32-p4/**`, working directory `stage-engine/esp32-p4`, `idf.py build` — none exists; tree is `firmware/stage-engine-p4/**`, Arduino sketch, no CMakeLists). The P4 *is* built by `active-arduino-builds.yml` ("Compile active P4", arduino-cli, CI-pinned FQBN), so CI compile coverage exists via a different job. Manual replacement workflow exists in `round3/manual-workflow-files/new_showduino/.github/workflows/p4-stage-engine-build.yml` — still not installed (403-blocked). Decide PR #92 (delete the dead file) vs manual install.
- `embed-s3-studio.yml` still pins `f8f9b9252c911eba99a8773e02305660c5b52b33` and has no drift-check step (on main and on ChatGPT's branch — the drift-check tool exists but is wired into no workflow).
- `shdo-host-tests.yml` trigger paths unchanged. The 3 manual workflow files are still missing from main.
- **CI truth:** no CI run has ever executed against either integration branch (local-only, never pushed). PR #97 was merged 2 Dec (website) with 4 failing checks (`community-api`, `validate-studio`, `static-smoke`, `browser`) — carried from the register, not re-verified. #101's claimed 8/8, #102's 4/4 and #103's 8/8 are **carried claims on their heads**, not re-verified. The #101/#102/#103 sequence must not repeat the merge-with-failing-checks pattern.

### Website workflows

- `.github/workflows/` on the branch (= main's versions): `database-rls-tests.yml`, `studio-validate.yml`, `website-browser-tests.yml`, `website-production-smoke.yml`, `website-static-smoke.yml`.
- `studio-validate.yml` — `validate-studio` job: `node --check` on ~30 JS files, then the Studio test suites incl. the W001 upload-policy step. **Missing:** the 3 new HIGHs tests are NOT wired (file on the branch is still main's version); no V01–V23 validator steps; no Node 22 / Python 3.12 pins (W20); no W64 parity CI step; no M29 pixel-count step; no L05 import-deploy-limit step; no `tools/shdo-validator/**` trigger paths; no W78 CI edit (still asserts `css/studio-mobile-v4.css` exists).
- `website-production-smoke.yml` — read-only production probe (strict mode, CSP report scan via Playwright, legacy Firestore exposure check, CDN supply-chain check), Node 22. This is the W06/W07/W49 content — **it is present on main**, so those workflow edits did land after PR #97 (arrival route unverified). **Missing:** no `pull_request` trigger (W82 not in it).
- `website-static-smoke.yml` — PR-triggered static smoke (`check-website`, account/security tests), Node 22. **Missing:** no `csp-inline-hashes.mjs --check` step (W08 not in it).
- `database-rls-tests.yml` — RLS owner-isolation + `community-api` jobs (PostgREST 12.2.3, checksum-pinned), Node 22. No coverage echo step visible (W83f part not confirmed present).
- **The 4 blocked files — corrected picture.** The APPLY_REPORT's "4 files 403-blocked" were the *website* workflow edits. Three of those files **do** now exist on main with most of their edited content — the 403 block was evidently resolved for them by a later merge, though the arrival route is unverified. What is **still** missing from main is the *content*: the HIGHs-version `studio-validate.yml` (252-line manual file in `round3/manual-workflow-files/showduino.com/.github/workflows/`, **still not applied**) and the W08/W82/W83f/W20/W64/W78 step-level gaps above. Separately, the Round 3 manual pack's *other* three files are the **firmware** workflows (`p4-stage-engine-build.yml` = H20, `embed-s3-studio.yml` = C07 drift check, `shdo-host-tests.yml`) for `new_showduino` PR #97. The pack's `new_showduino/` folder reads **empty** in this workspace copy, so the ready copies' location should be re-confirmed before anyone relies on the pack.

## 5. Recommended integration sequence (exact)

Do not merge, push or change anything on GitHub until Toby approves each step. This is the sequence; the effort and gates are in `REMAINING_DEVELOPMENT_TASKS.md` and `SHOWDUINO_V1_RELEASE_GATES.md`.

1. **Merge `docs/gpio25-wiring-2026-12-08` to main (firmware).** Docs-only, merge-ready, based on current main. Closes the safety-critical `docs/comms-ota.md:108` error. Verify the `NEXT_ACTIONS.md` anchor exists on main at merge time (expected: yes, PR #100).
2. **Settle PR #98/#99 status via authed `gh`** (`gh pr view 98 --json state,mergedAt,baseRefName`, same for 99). Do not record either as merged until `gh` confirms. If they were merged into a non-main branch, record the destination; if open, close as superseded once the integrations land.
3. **Toby decisions (blocking):** latch policy (ChatGPT boots latched on unknown NVS vs Muse F-02 boots unlatched — C-1 in `CHATGPT_MUSE_RECONCILIATION.md`); RESUME-refusal mechanism (C-2); cue cap 512 vs 2048 (D-1); Time Machine export route (D-2); B-0-2/B-0-3 downgrade (C-3); B-EMG-6 rewording (D-8).
4. **Choose one vehicle per repo and port the other's unique work onto it:**
   - **Website: ChatGPT's `release-integration` is the better vehicle** (based on current main, 0 behind; contains HIGHs + #102 + #103 + wire-byte fix + L12). Port Muse's `582914c` (M14 `<=63`) and the `exportCurrentProject` oversize guard (`618971d`) onto it. Resolve the H13 comment against the chosen firmware vehicle.
   - **Firmware: ChatGPT's `release-integration` as the base** (current main, #97 integrated, H13 firmware half, OTA disable, bench packaging) **+ port Muse's F-02/F-03 (adapted to the chosen latch policy), M09 recording, WS2 engine layer and the WS6 bundle decision onto it.** That is a real integration task, not a fast-forward. Do NOT merge both latch implementations.
5. **Round 2 rebase onto the chosen vehicle:** bring in `showduino_cue_dedup.h`, `showduino_cue_policy.h`, `showduino_show_clock.h` (from `muse/round2-integration-firmware` @ `dd53caa`), `showduino_node_reconcile.h` (from `muse/round3-m08-firmware` @ `ef1cbf2`), `compileAmbience`, WS4 cue policy, WS5 validator, M30/M34/L02 fixes, H02/H06/H12/H19 (already in the #97 layer if the ChatGPT vehicle is chosen). **Reject the WS1 NC-loop change** (`muse/round3-emergency-firmware` @ `cdd4c1a`) — take F-01, not the WS1 BoardConfig change. Flip the #103 `ok === false` assertion only at this point.
6. **Host-test re-runs on the merged tree** (firmware: `bash tools/director-tests/run_tests.sh`, `bash tools/production-tests/run_tests.sh`; website: the 7 commands in `FINAL_HARDWARE_TEST_PLAN.md` §0 / website-studio §6). Fix failures; do not proceed with red suites.
7. **Compile all 9 targets** with the exact commands in `FIRMWARE_BUILD_READINESS.md`. Fix compile errors; record commit, FQBN, core/lib versions, binary hash per target.
8. **Build the bench candidate:** run `tools/release/build_bench_candidate.py` (or WS6 bundle regen) → USB bench packages; S3 reflash with bundle `2b4c04cc9e3c` (or the regenerated equivalent); confirm via `GET /api/comms`.
9. **Bench in phase order** per `FINAL_HARDWARE_TEST_PLAN.md` (Phase 0 smoke → Phase 1 emergency → Phase 2 cue/audio/lighting → Phase 3 repeatability → Phase 4 integrated show → Phase 5 S3/Studio + OTA). No live-output performance until the emergency phase is bench-verified.
10. **Merge to main in sequence only after green checks + Toby's approval at each step:** website #101 → #102 → #103 (or the single chosen vehicle PR), then firmware integration PR. Close #97/#98/#102/#103 as superseded as appropriate once the integrations land. **Do not merge either `release-integration` branch into main until its PR exists and its checks are green** — the bench-packaging workflow only runs on a PR from that branch, so the PR is the mechanism by which the candidate gets built.

## 6. Files changed on BOTH the Muse firmware branch and ChatGPT's firmware branch (certain textual-conflict set)

12 files — these will conflict textually if the branches are ever merged together: `EstopPixelProtocol.cpp`, `EspNowTransport.h`, `ShowRuntimeOwner.h`, `ShowduinoStageEngineP4.ino`, `WebApiHandlerBase.h`, `test_timeline_delivery.cjs`, `run_tests.sh`, `test_scene_recovery.cpp`, `test_shdo.cpp`, `test_timeline_runtime.cpp`, `overlay-differences.md`, `studio.html`. (`studio.html` appears because both branches touch the C07 overlay convergence from different bases — Muse's branch deletes overlay files via WS6, ChatGPT's via #97; the end states should be compared, not auto-merged.)

**Website overlap (Muse branch vs ChatGPT website branch):** every HIGHs/#102/#103 file overlaps (`studio-deploy.js`, `studio-package.js`, `studio-firmware-limits.js`, `shdo_model.js`, `showduino-pixel-authoring.js`, `showduino-pixel-constants.js`, `studio-v4.js`, all four fixture `.shdo` files, and the five test files). Divergent lines are concentrated in: `studio-deploy.js` (wire-bytes + `assertP4ExportSize` + H13 comment), `studio-firmware-limits.js` (L12 + cue-cap wording), `studio-shdo-v2.test.cjs` (M14 `<=100` vs `<=63`), and `studio-projects.js` (Muse guard vs ChatGPT untouched).

## 7. Sources

- `~/workspace/showduino-dev/new_showduino` (main `3f17752`, local branch `b846e95`; `git ls-remote`, `git log/diff/grep/show` as cited inline in the working files)
- `~/workspace/showduino-dev/showduino.com` (main `06820c8`, local branch `618971d`)
- `~/workspace/showduino-dev/final-audit-2026-12-09/working/firmware.md` (§1–§2, §8–§10)
- `~/workspace/showduino-dev/final-audit-2026-12-09/working/website-studio.md` (§1–§2, §4.9–§4.10)
- `~/workspace/showduino-dev/final-audit-2026-12-09/working/chatgpt-branches.md` (§1–§3, §5, §7)
- Public GitHub PR pages for #97/#98/#99/#101/#102 (fetched 2026-12-09); #103 not fetched (page did not surface; status inferred from `ls-remote` + #102 body)
- `~/workspace/showduino-dev/AUDIT_REFRESH_2026-12-09.md`, `~/workspace/showduino-dev/handover-docs/AUDIT_TRACKER.md`, `~/workspace/showduino-dev/handover-docs/INTEGRATION_REGISTER.md`

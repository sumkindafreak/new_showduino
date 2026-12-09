# Showduino — Final cross-repository audit: FIRMWARE half

**Date:** 2026-12-09 · **Auditor:** firmware auditor (parent session `01a25a76`)
**Scope:** firmware repo ONLY — `sumkindafreak/new_showduino`, clone `~/workspace/showduino-dev/new_showduino`
**Baseline:** main `3f17752` (8 Dec 2026, timestamp-only bundle regen). Local integration branch `muse/dev-integration-2026-12-07` HEAD `b846e95` (7 commits, base `c0c2ddff`).
**Verdict: NOT READY for a live show. 0 VERIFIED FIXED. No firmware sketch has ever been compiled anywhere in this programme (no toolchain in this VM).**

## 0. Method and limits — read first

- Branch inventory from `git branch -a` + `git ls-remote --heads origin` (115 remote heads) + the Round 2/3 trees in `~/workspace/showduino-review/round3/` (read-only; no execution there). Round 2/3 branches exist **only** in those local clones — they are **not** on GitHub origin.
- `gh` is NOT authenticated in this VM. PR status is from public PR pages (fetched 2026-12-09) + `git ls-remote refs/pull/*/head|merge` only.
- **Host tests WERE re-run today under this brief's authorisation** (Toby's brief authorises host-test re-runs on the clones in `~/workspace/showduino-dev/` only): director 138 PASS, production 536 PASS, both exit 0 (see §7). No other suite was re-run today; Session 2 results for other suites are carried and marked as such.
- No merges, pushes, deletes, or force-pushes. No firmware modified. Working tree was already dirty with 4 Session 2 test binaries; re-running the suites rebuilt them (same 4 files).
- **Key methodological point:** the integration branch is exactly main `c0c2ddff` + 7 commits (F-01, F-02, F-03, F-04, WS2 engine layer, WS3 spec, WS6). Anything not in main `c0c2ddff` and not in those 7 commits is definitionally NOT on the integration branch. That is how the long tail below was triaged.
- **Big correction vs the 2026-12-09 refresh:** several items the tracker still called UNRESOLVED are in fact fixed **on main itself** (C03, C05, H01, H03, H07 — see §3). The tracker's evidence was taken from the stale 30 Nov clone (`94af311`); main has moved on since. Likewise 27 of 31 `fix/*` branches are fully merged into main (see §1.3).

## 1. Branch inventory

### 1.1 Headline counts

| Source | Count |
|---|---|
| Remote heads on origin (`git ls-remote --heads`) | **115** |
| Local branches in the clone | 2 (`main`, `muse/dev-integration-2026-12-07`) |
| `main` HEAD | `3f17752` "Regenerate S3 Studio WebUI bundle", 8 Dec 18:21 UTC |
| Round 2 / Round 3 branches (local clones only, NOT on origin) | 14 (see §1.4) |
| Branches merge-ready as they stand | **1** (`docs/gpio25-wiring-2026-12-08`, docs-only) |

Remote-head breakdown by prefix (from `ls-remote`): `docs/*` ~30, `fix/*` 31, `feature/*` 15, `integration/*` 10, `cursor/*` 8, `chatgpt/*` 4, `muse/*` 2 (`muse/audit-highs-firmware`, `muse/dev-handover-2026-12-07`), `copilot/*` 2, `agent/*` 2, `feat/*` 4, plus `main`, `plugin-bus-v1`, `release/showduino-v1.0-reconciled-20261118`, `reconcile/current-build-2026-09-09`, `preserve/director-user-baseline`, `repair/s3-webui-rate-limit-2026-11-26`, `s3-system-console-2026-09-08`, `showduino-v1-original-show`, `studio-ux-pass-1`, `webui-rescue-2026-08-24`, `build/github-integration-20261007`, `finishline-ambience-director-2026-10-08`.

### 1.2 Detailed table — branches that matter

| Branch | HEAD | Base / merge-base | vs main | Contents / unique functionality | Conflicts / duplicates | Merge readiness |
|---|---|---|---|---|---|---|
| `main` (origin) | `3f17752` | — | — | Handover docs merged (PR #100, `855b2226`, 8 Dec 06:04) + 1 timestamp-only bundle regen. No Session 2 fix commits. | — | — |
| `muse/dev-integration-2026-12-07` (LOCAL only, never pushed) | `b846e95` | `c0c2ddff` | +7 / −12 | F-01 GPIO25 momentary pinning; F-02 NVS latch; F-03 invalidation + RESUME refusal + M09 load-failure recording; F-04 Director retry; WS2 engine layer; WS3 spec doc; WS6 overlay convergence + M29 + bundle `2b4c04cc9e3c`. The integration candidate. | Does NOT contain the PR #100 handover docs (12 behind main). Parallel latch work on `chatgpt/release-integration-20261208` (different implementation — see below) would conflict. | **Not merge-ready as-is:** needs rebase onto current main (12 behind), then review. Host-tested (see §7). |
| `chatgpt/release-integration-20261208` | `c487d22` | `855b2226` | +59 / −1 | #97 HIGHs content + #98 harness + NVS latch via a *different* mechanism (`protocol/showduino_emergency_latch_record.h`, commits `f9330a7`, `e5219bc`, `da380d9`) + bench packaging (`tools/release/build_bench_candidate.py`, 184 lines, USB-only bench candidate, disables unfinished Comms remote OTA apply) + overlay deletions (59 files, +1979/−5183, mostly deleted overlay CSS/JS). | **Duplicate/conflicting latch implementation** vs F-02/F-03 (record-based vs `showduino_emergency_latch.h` + `EmergencyLatchStore`). **No** `showduino_cue_dedup.h` / `cue_policy.h` / `show_clock.h` / `node_reconcile.h` — this is NOT a Round 2 rebase despite the name. No `emergencyInvalidatedPerformance` symbol. | Not merge-ready: unreviewed, 59 commits, conflicts with the dev-integration branch on the latch; needs a decision on which latch implementation is authoritative. 1 behind main (`3f17752`). |
| `docs/gpio25-wiring-2026-12-08` | `bd7fe04` | `3f17752` | +2 / −0 | Docs-only. Fixes `docs/comms-ota.md:108` ("P4 GPIO25 hardwired NC" → momentary NO button, active LOW, pull-up; cut wire reads HIGH, not fail-safe) + a status note in `docs/manual/SHOWDUINO_USER_MANUAL.md`. **Verified by diff** — this is the fix the refresh left unverified. | None. Based on current main. | **MERGE-READY.** Docs-only, clean, based on current main. Recommend merging first; it removes a safety-critical documentation error. |
| `chatgpt/status-colour-c3-recovery` | `03977d35` | `03977d35` (own root-ish base; merge-base with main is itself) | +0 / −531 | Very old snapshot (531 behind main). "Make Emergency white bypass cosmetic brightness" + status-colour harmonisation docs. MOSFET listed as "Planned; not a completed production node" in its README — stale. | Superseded by main in every respect; nothing in it is newer than main. | **Do not merge.** Superseded / stale. Delete only with Toby's approval (audit rule: no deletes without approval). |
| `muse/audit-highs-firmware` (PR #97 head) | `125f9ad` | `866a9a1` | +48 / −18 | HIGHs fixes: C01 Director retry + pixel receipts, C07 overlay 12→4, H02 audio inventory validation, H06 per-clip STOP, H12 fade/pan/rate refusal, H13 firmware upload policy, H18 timeline transfer tests, H19 atomic `PLAY::VOL`, H24 P4-local pause freeze + StartAt reconstruction. Host suite claimed 449 PASS on the branch (Session 1 record; NOT re-run here). | Overlaps F-04 (Director retry — F-04 was ported FROM this branch, so no conflict in content, but a merge would duplicate the retry code) and WS6 (overlay convergence — dev-integration converged 4→1, this branch 12→4; the two convergences must be reconciled, not stacked blindly). | Not merge-ready: draft PR, base 18 behind main, host-checks FAILED 2026-12-04 with no evidence of a rerun; 3 workflow files missing (403). Needs rebase + CI re-run. |
| `muse/dev-handover-2026-12-07` | `eaba8652` | `eaba8652` | +0 / −3 | Session 2 handover sync (tracker, next actions, session 2 report). | None — fully merged. | **Already merged** (content is in main via `855b2226`). No action. |
| `chatgpt/pre-muse-integration-register-20261207` (PR #99 head) | `49a2e2c` | `c0c2ddff` | +1 / −12 | Docs-only integration register + release gates. | None (docs). | Mergeable in principle, but PR #99 status is unconfirmed (see §2); docs partially stale (predates Session 2). Review before merging. |
| `chatgpt/muse-director-retry-tests-20261207` (PR #98 head) | `8904835` | `866a9a1` | +49 / −18 | Test-only: Director retry harness repair (Node VM translation of the C++ retry loop, retry counters). Shares base with #97; its content is already ported into dev-integration via F-04 (`29426f0`). | **Duplicate of F-04's test content** (ported, not merged). | Do not merge separately — content already on the integration branch. PR #98 status unconfirmed (see §2). |
| `feature/performer-input-node` (PR #83, STOMP prototype) | `3be19a6` | `0ad300e` | +4 / −113 | Isolated C3 performer-input prototype: `firmware/c3-performer-input-node/` (README, BoardConfig, 381-line `.ino`), 1–3 buttons (pins 4/7/3, proposed/unverified), OLED, ESP-NOW bench receiver. 4 real commits on top of an old bundle-regen base. | None with release code (isolated directory). Pins B/C + RGB are "new, unverified assignments" per its own BoardConfig. | Not merge-ready for release: 113 behind main, prototype only, no host-test/CI evidence found, no emergency lockout / replay protection / WebUI / persistent settings (V0.2.0 scope unimplemented). Keep isolated; do not let it gate February. |
| `fix/emergency-persistent-latch` | `31f160c` | `a8b3cb8` | +28 / −455 | Earlier latch work (28 commits, incl. CI evidence + acceptance doc). Very stale base (455 behind). | **Superseded** by F-02 (dev-integration) and by `chatgpt/release-integration-20261208`'s record-based latch — three parallel latch implementations now exist. | Do not merge. Superseded; needs a latch-authority decision. |
| `muse/audit-highs-firmware-comms` | `f191e95` | (Round 3 clone) | — | H02 deploy-time audio validation (Comms side). Local-only ref in Round 3 clones. | Sub-branch of the #97 work; fold into the #97 rebase, not separately. | Not merge-ready alone. |
| `muse/audit-highs-firmware-runtime` | `e399497` | (Round 3 clone) | — | C07 overlay 12→4 + drift check (runtime side). Local-only ref. | Sub-branch of #97/C07 work; overlaps WS6 convergence. | Not merge-ready alone. |

### 1.3 The `fix/*` branches — mostly already merged (new finding)

31 `fix/*` heads on origin. **27 are fully merged into main** (merge-base = branch HEAD, i.e. +0 ahead): `fix/audio-a1s-stutter-buffering`, `fix/audio-status-gpio5`, `fix/audit-active-cue-failure`, `fix/audit-audio-compiler`, `fix/audit-audio-execution-session`, `fix/audit-indexed-timeline-transfer`, `fix/audit-mosfet-safety`, `fix/audit-p4-readiness-shutdown`, `fix/audit-production-fixtures`, `fix/audit-production-persistence`, `fix/audit-shdo-required-safety`, `fix/audit-studio-convergence`, `fix/audit-upload-retry`, `fix/automatic-10-pixel-show-lines-20261024`, `fix/chamber-audit-integration`, `fix/director-emergency-clear-recovery`, `fix/director-live-status-feedback-20261120`, `fix/director-timeline-delivery`, `fix/dual-pixel-bench-production`, `fix/emergency-node-reconnect`, `fix/live-playback-refresh`, `fix/mosfet-reconnect-hold-20261102`, `fix/phase3-s3-overlay-pixel-parity`, `fix/phase3-shdo-studio-export-compat`, `fix/w005-shdo-action-value-parser`, `fix/w005-shdo-command-truncation`. These are historical, not outstanding work — which is why main already contains C03/C05/H01/H03/H07 fixes (see §3).

4 have unmerged commits: `fix/audit-build-coverage` (+2/−103, docs: P4 build authority), `fix/embed-studio-refresh-main` (+1/−756), `fix/emergency-persistent-latch` (+28/−455, superseded — see above), `fix/webui-live-emergency-clear-copy-76` (+3/−143, Live-page emergency text). None is release-blocking on its own; all need rebase before any merge.

### 1.4 Round 2 / Round 3 branches (local clones only — NOT on GitHub origin)

SHAs from `~/workspace/showduino-review/round3/ws-validator/new_showduino` (and the per-workstream clones). These branches were never pushed; `git ls-remote` on origin returns none of them.

| Branch | HEAD | Contents | Status |
|---|---|---|---|
| `muse/round2-integration-firmware` | `dd53caa` | Round 2 integration. **HAS** `protocol/showduino_cue_dedup.h`, `showduino_cue_policy.h`, `showduino_show_clock.h`. No `node_reconcile.h`, no `emergency_latch.h`. Has `SHDO_TOO_MANY_DEVICES`, `SHDO_PULSE_TRUNCATED`, `tools/shdo-validator/`. | The rebase target. Uncompiled, un-host-tested in this VM, ~934 commits of history, far diverged from current main. |
| `muse/round2-cue-policy-firmware` | `65910f0` | Cue policy + dedup + show-clock headers; cue-failure-policy + pause-resume-protocol specs. | Source for WS4. Uncompiled. |
| `muse/round2-mediums-firmware` | `10a7372` | Mediums fixes incl. M34 (lamp `SPD=`/`INT=`/`RAND=` emitted when non-default — verified in source at `showduino_shdo.h:1164-1166`). No dedup/policy/show-clock headers. | Uncompiled. |
| `muse/round2-lows-docs-firmware` | `2101a0c` | DOC fixes + S3 build identity. No new protocol headers. | Docs only. |
| `muse/round2-s3-timemachine-firmware` | `414f5f0` | C07 + H10 deploy half + H21: overlay convergence, bundle regen, RAM-deploy Time Machine. | Uncompiled; superseded in part by WS6 bundle. |
| `muse/round2-validator-firmware` | `5862c26` | Validator website pin move. | Website-side pin; firmware side is the validator CLI. |
| `muse/round3-emergency-firmware` | `cdd4c1a` | WS1: persistent latch + **NC-loop change** (`SHOWDUINO_ESTOP_ASSERTED_LEVEL HIGH`, BoardConfig.h:170-171) + performance invalidation. HAS dedup/policy/show-clock/latch headers (Round 2 base). | **DO NOT APPLY as-is:** the NC-loop flip contradicts the confirmed momentary NO wiring — flashing it would sit the rig in permanent emergency. F-01/F-02/F-03 are the adapted ports of this work. |
| `muse/round3-h24-firmware` | `299d007` | WS2 full: remote-node pause/resume incl. protocol wiring. HAS dedup/policy/show-clock. | Source for WS2 wiring. Uncompiled (no Arduino toolchain here either). |
| `muse/round3-m08-firmware` | `ef1cbf2` | WS3: `protocol/showduino_node_reconcile.h` + `tools/production-tests/test_node_reconcile.cpp` (167-check suite) + 4 P4 link wirings + 5 node-side snapshot replies. HAS all four Round 2 headers. | Source for M08 code. Node-side replies uncompiled. |
| `muse/round3-policy-firmware` | `fb420bb` | WS4: carried cue class (emergency signage never decorative; author upgrades preserved), MOSFET refusal, MP3 loop gap, Fire cost. `showduino_cue_policy.h` verified (classes Decorative/Safety-Critical, retry counts by class). | Source for WS4. Uncompiled; end-to-end carried-class path untraced. |
| `muse/round3-studio-firmware` | `39186eb` | WS6: production fixes, first-audio-test window, all-nodes bench doc. HAS dedup/policy/show-clock. | Largely ported as WS6 on dev-integration. |
| `muse/round3-validator-firmware` | `dd53caa` | Same HEAD as Round 2 integration (validator workstream branched from it). | See Round 2 integration. |

### 1.5 Other branches (summary)

- `integration/fastled-foundation-20261102` (`9e9600c`, +0/−265, merged-ancestor state — its opt-in FastLED strip backend is in main), `integration/director-fastled-optin-20261102` (`a54851d`), `integration/s3-lamp-fastled-optin-20261102` (`e722723`): FastLED opt-in foundations, already in main's ancestry in substance; the backend exists behind the opt-in macro (see §5).
- `feature/pixel-engine-2-fastled-foundation` (`d298fad`, +7/−468): FastLED failed-allocation handling + Director scale8 isolation. Unmerged, stale; needs rebase if wanted.
- `feature/audio-a1s-mp3` (`e8ea73f`, +0/−411): MP3 emergency/stop sample handling. Old.
- `feat/emergency-status-pixels` (`e0ed931`, +10/−474): two-pixel fault alternating pattern. Unmerged.
- `feat/phase3-pixel-segment-policy` (`667e806`, +0/−317): merged PR #66.
- `plugin-bus-v1` (`ff8eea9`, +4/−803), `release/showduino-v1.0-reconciled-20261118` (`7d511a2`, +0/−150), `cursor/*` (8 branches, all deeply behind main, 252–823 commits — stale Cursor work), `copilot/*`, `agent/*`, `docs/*` (~30 historical docs branches): no release relevance; not individually assessed beyond HEAD/subject. No Round 2 or Round 3 branch exists on origin at all.

## 2. PRs #97 / #98 / #99 — status with evidence

`gh` unauthenticated; no `gh` check was possible. Evidence is public PR pages (fetched 2026-12-09, crawled 10:52 UTC) + `git ls-remote refs/pull/*`.

| PR | Page shows | Evidence | Conclusion |
|---|---|---|---|
| #97 AUD HIGHs (firmware) | **Draft**, "Do not merge" | Body: local branch head `84183d3`, base main @ `13dc448` (stale; main has since moved). Round 3 correction in body: H20 workflow + C07 drift-check CI wiring NOT in this PR (3 workflow files 403-blocked). Host-checks FAILED 2026-12-04, no rerun evidence. `refs/pull/97/head` = `125f9ad` (branch moved on since the body was written). `refs/pull/97/merge` ref exists (`96d4a4e`) — that is GitHub's automatic mergeability-test ref, not a merge. No merge commit in main's log. Head branch `muse/audit-highs-firmware` still present on origin. | **Open draft, NOT merged.** Unconfirmed only in the sense that `gh` could not be run; every available signal says open. |
| #98 Director retry harness (test-only) | Page text shows **"Merged"** (line 53) AND body says **Draft, "No firmware changes, no workflow changes, no merge. Parent PR #97 remains blocked"** | Body: "Targets Muse's firmware branch, not main." `refs/pull/98/head` = `8904835` (branch still present). No merge commit in main's log — and a merge into the #97 branch would not show in main's log anyway, so main's log cannot settle it. `refs/pull/98/merge` ref exists (`f32f735`) — again the automatic test ref. | **NOT proven merged. Treat as NOT merged.** The page's "Merged" word is contradicted by the PR's own body ("no merge", Draft) and by the head branch still existing. Needs an authed `gh pr view 98` (state, mergedAt, base) to settle. Do NOT record it as merged. |
| #99 Integration register / release gates (docs) | Page text shows **"Merged"** (line 59) AND body says **Draft**, "Documentation-only… Draft for handover reconciliation" | Same pattern as #98. `refs/pull/99/head` = `49a2e2c` (branch still present). No merge commit in main's log; a merge into a non-main branch would not show there. `refs/pull/99/merge` ref exists (`bb2716e`). | **NOT proven merged. Treat as NOT merged.** Same caveat as #98; needs authed `gh`. |

Note for the parent: the "Merged" rendering on the #98/#99 fetched pages is most plausibly a crawl/rendering artefact of the `refs/pull/*/merge` test ref or page template; it is not corroborated by any branch deletion, main-log entry, or the PR bodies. Do not let it change any plan until `gh` confirms.

## 3. 77-item reconciliation — firmware side (new classifications)

Website-only items excluded from this table (counted by the website half): C04 (validator), H09, H10, H23, M14, L12, M24. **Firmware-side set = 70 items.**

Counts (firmware side only):

| Classification | CRITICAL | HIGH | MEDIUM | LOW | Total |
|---|---|---|---|---|---|
| VERIFIED FIXED (hardware confirmed) | 0 | 0 | 0 | 0 | **0** |
| IMPLEMENTED — firmware compilation confirmed | 0 | 0 | 0 | 0 | **0** |
| IMPLEMENTED — host tests passed | 4 | 4 | 3 | 0 | **11** |
| IMPLEMENTED — awaiting compilation | 0 | 4 | 2 | 1 | **7** |
| PARTIALLY IMPLEMENTED | 2 | 6 | 3 | 1 | **12** |
| UNRESOLVED — coding required | 0 | 6 | 20 | 12 | **38** |
| BLOCKED — external dependency | 0 | 0 | 1 (M21) | 0 | **1** |
| SUPERSEDED | 0 | 0 | 0 | 0 | **0** |
| DUPLICATE | 0 | 0 | 0 | 0 | **0** |
| OPTIONAL — not required for initial release | 0 | 0 | 1 (M06) | 0 | **1** |
| **Total** | **6** | **20** | **30** | **14** | **70** |

"Host tests passed" means: code is on main and/or the integration branch AND the covering host suite passed — director 138 PASS / production 536 PASS **re-run today, 2026-12-09, exit 0** on branch `b846e95`, except C02 (MOSFET suites) and M05 (timeline tests) where the covering suite result is carried from Session 2's independent re-run (marked †). "Awaiting compilation" means code exists on a named unmerged branch but no firmware sketch compile and no host run on the integrated tree exists. Nothing is "compilation confirmed": no Arduino/ESP-IDF/PlatformIO toolchain exists in this VM and no CI compile of these branches has been run (branches are local-only / draft).

### 3.1 CRITICAL (6 firmware-side; C04 is website-only)

| ID | Classification | Evidence |
|---|---|---|
| C01 Cue path end-to-end | IMPLEMENTED — host tests passed | F-04 (`29426f0`, dev-integration): Director ESP-NOW bounded retry (3 attempts, safety bypass preserved). Indexed transfer with session IDs, hash chain, duplicate re-ACK in main (`protocol/showduino_timeline_transfer.h`). Director suite re-run today: 138 PASS incl. `test_timeline_delivery.cjs` (177-cue delivery). Bench proof still missing (SUS-01 open). |
| C02 MOSFET fail-safe | IMPLEMENTED — host tests passed † | In main `c0c2ddff`: `MosfetOutputEngine.cpp:120,125` `AllOff("CONTROL_LOST")` / `AllOff("FRESH_GRANT")`. † Host evidence carried from Session 2 (`tools/mosfet-recovery-tests/run_tests.py` exit 0; `test_mosfet_node.cpp` ALL TESTS PASSED) — not re-run today. Bench proof outstanding. |
| C03 MOSFET `state:false` | IMPLEMENTED — host tests passed — **CORRECTED from UNRESOLVED** | **In main, not just a branch:** `protocol/showduino_shdo.h:308-309` `bool state; bool haveState;`, `:513` parse sets `haveState`, `:879` `if (clip.params.haveState && !clip.params.state)` — MOSFET `state:false` is honoured. Present on HEAD `b846e95` (verified by `git show` this pass). Production suite (536 PASS, re-run today) exercises the compiler. The tracker's UNRESOLVED rested on the stale `94af311` clone. |
| C05 `SHOW:START` node-presence gate | IMPLEMENTED — host tests passed — **CORRECTED from UNRESOLVED** | **In main:** `ShowRuntimeOwner.h:36` `preflight()`, `:44,182` `NODE_NOT_READY` replies, `:347,392,433` START paths gated. Provenance confirmed: commit `ccb9276` ("wire P4 node readiness…") **is an ancestor of origin/main** (verified `git merge-base --is-ancestor`). `showCueNodeReady()` (`.ino:739-775`) checks Comms link + per-family online/initialised/owned state. Production suite re-run today: 536 PASS. Bench proof outstanding. |
| C06 Pixel segment allocation | PARTIALLY IMPLEMENTED | Firmware `shdoAllocatePixelSlot()` is time-aware (reuse when free, `DURATION:0` reset); Studio allocator is static per-device — the firmware half is done, Studio parity + the limits test are the website half. No code change on the firmware side in this programme. |
| C07 S3 Studio stale/diverged | PARTIALLY IMPLEMENTED | Bundle regenerated on dev-integration (`b846e95`, build `2b4c04cc9e3c`, 44 assets, overlay converged to 1 file). Device reflash outstanding (B-S3-1); main's bundle is still `1f712faafdda` (47 assets). |

### 3.2 HIGH (20 firmware-side; H09/H10/H23 website-only)

| ID | Classification | Evidence |
|---|---|---|
| H01 Deploy persist atomicity | IMPLEMENTED — host tests passed — **CORRECTED from UNRESOLVED** | **In main:** `ProductionStore.cpp:328-334` staging + `.previous` design comment; `:392-415` writes manifest/timeline to `.staging`, then `rename(live, previous)` — rename-into-place with backup. Present on HEAD. Production-store tests passed in today's 536-PASS run. Tracker's UNRESOLVED cited the stale clone's direct `writeText()` path. |
| H02 Deploy-time audio validation | IMPLEMENTED — awaiting compilation | On `muse/audit-highs-firmware` (PR #97 body) + sub-branch `muse/audit-highs-firmware-comms` @ `f191e95` ("AUD-H02: deploy-time audio validation against node inventory"). No inventory check found in the P4 `.ino` on HEAD (grep `inventory` → only `ESTOP:STATUS` line). Needs the #97 rebase. |
| H03 Interrupted cue delivery | IMPLEMENTED — host tests passed — **CORRECTED from UNRESOLVED** | **In main:** commit `a7c1a3c` ("abort active show on lost required-node readiness without auto resume") is an ancestor of main (verified). Runtime escalates: `nodeLossAbortCount` + `kNodeLossEstopAfterAborts = 3` → ESTOP (`ShowRuntimeOwner.h:63-68,90-93,222`). Production suite re-run today: 536 PASS. |
| H04 STOP / completion stops remote nodes | PARTIALLY IMPLEMENTED | `showResetOutputs()` (`.ino:813-830`) dispatches `AUDIO:NODE:STOP`, `AUDIO:NODE:PIXEL:BLACKOUT`, `LAMP:NODE:EXTINGUISH`, per-node `PIXEL:NODE:<id>:BLACKOUT`, MOSFET all-off — and it is in main (3 hits). But the code's own comment: "Remote shutdown is dispatched best-effort until AUD-C01 adds delivery ACKs" — delivery receipts exist only on the #97 branch. Fan-out yes, acknowledged delivery no. |
| H05 Output reset on START / LOAD | IMPLEMENTED — host tests passed — **CORRECTED from UNRESOLVED** | `resetOutputs()` call sites on HEAD: `SHOW_LOAD` (:309), `TIMELINE_LOAD` (:380), `SHOW_START` (:474), `SHOW_STOP` (:620), plus `SHOW_FINISHED`, `PRODUCTION_UNLOAD`, `CUE_DELIVERY_FAILED`, `SCENE_RESTART`. In main: 13 `resetOutputs` hits in `ShowRuntimeOwner.h` (verified). Caveat: `showResetOutputs()` returns early while `emergencyLocked` (deliberate — never overwrite the emergency white-pixel override). |
| H06 Clip-end STOP global | IMPLEMENTED — awaiting compilation | HEAD still emits bare `AUDIO:NODE:STOP` (`showduino_shdo.h`, `shdoCompileAudio`); per-clip `STOP:<file>` / `AMBIENCE:STOP:` is on `muse/audit-highs-firmware` (PR #97 body). Needs the #97 rebase. |
| H07 Safety block optional | IMPLEMENTED — host tests passed — **CORRECTED from UNRESOLVED** | **In main:** `showduino_shdo.h:1371-1372` `if (!seenSafety \|\| !seenProductionCannotDisable) return fail(SHDO_SAFETY_WEAKENED, "explicit safety policy is required")`, plus the weaken-check block below it. Present on HEAD. Production suite re-run today: 536 PASS. |
| H08 MP3 accepted by firmware | UNRESOLVED — coding required | MP3 decoder still present (`AudioMp3Playback.cpp`, `AudioGeneratorMP3`); SUS-03 loop gap confirmed real, unfixed. Standing decision: WAV-only authoring until MP3 is physically verified. |
| H11 MOSFET compile divergence | UNRESOLVED — coding required | `shdoClampU32` still returns the fallback, not the bound (`showduino_shdo.h:346-349`, re-verified on HEAD). Trailing MOSFET OFF *is* emitted for pulse clips with `durationMs>0` on HEAD, so sub-claim H11(a) still does not reproduce. Studio-vs-firmware clamp divergence stands. |
| H12 Audio fades/pan/rate dropped | IMPLEMENTED — awaiting compilation | No fade/pan/rate handling in `shdoCompileAudio` on HEAD (grep: none; the `fadeInMs`/`fadeOutMs` fields in `ShdoParams` are MOSFET-only). Refusal behaviour is on `muse/audit-highs-firmware` (PR #97 body). Needs the #97 rebase. |
| H13 Upload policy blocks MOSFET + ESTOP-pixel | PARTIALLY IMPLEMENTED | Firmware half still open: `protocol/showduino_web_timeline_upload_policy.h:35-40` on HEAD allows only `PIXEL:` and `AUDIO:NODE:`. The widening (MOSFET/ESTOP-pixel/lamp/log) exists only on `muse/audit-highs-firmware` (PR #97 body) and the website half is done on the website branch. |
| H14 Cue cap 2048 vs 512 | UNRESOLVED — coding required | **Mismatch re-confirmed on HEAD:** `protocol/showduino_shdo.h:33` `SHOWDUINO_SHDO_MAX_CUES 512` vs `protocol/showduino_timeline_transfer.h:12` `MaxCues = 2048`. Needs Toby's decision (C-1). Time Machine (392) is under both. |
| H15 All-nodes file has no `action` blocks | UNRESOLVED — coding required | `examples/productions/all-nodes-bench-test.shdo`: 0 `"action"` occurrences (tracker evidence; file unchanged on HEAD). Studio `compileAudio`/`compilePixel` read only `action.params`. Production-file fix, not a firmware-code fix. |
| H16 All-nodes lamp sequence mistimed | UNRESOLVED — coding required | IGNITE @15000, UNSTABLE @16000 (lost: flame needs ~16820 ms), FLARE @17000 marginal. Production-file fix. |
| H17 Time Machine "scene recovery" | UNRESOLVED — coding required | 11 `recovery` clips compile to `INTERNAL:LOG:` only (`showduino_shdo.h:1422-1433`). No recovery mechanism in firmware. (Release-integration `da380d9` aligns a scene-recovery *regression test* with non-resumable emergency abort — it does not create scene recovery.) |
| H18 Timeline upload failures | PARTIALLY IMPLEMENTED | Transport retry (F-04) + indexed application-layer retry on the integration branch; Director still waits 2 s for count-only `ACK:SHOW:TL:END` on the legacy path, and there is no Studio/deploy client retry. |
| H19 Audio manual vs timeline divergence | IMPLEMENTED — awaiting compilation | HEAD still emits separate `VOLUME` then `PLAY` (no `PLAY::VOL` anywhere in `showduino_shdo.h` on HEAD). Atomic `PLAY::VOL` (63-char fallback) is on `muse/audit-highs-firmware` (PR #97 body). Needs the #97 rebase. |
| H20 Dead P4 build workflow | PARTIALLY IMPLEMENTED | `.github/workflows/p4-stage-engine-build.yml` on main is **still dead**: paths `stage-engine/esp32-p4/**`, working directory `stage-engine/esp32-p4`, `idf.py build` — none of which exists (tree is `firmware/stage-engine-p4/**`, Arduino sketch, no CMakeLists). BUT the P4 *is* built by `active-arduino-builds.yml` ("Compile active P4", arduino-cli, FQBN in §6), so CI compile coverage exists via a different job. The manual replacement workflow exists in `round3/manual-workflow-files/new_showduino/.github/workflows/p4-stage-engine-build.yml` (arduino-cli, same FQBN/core) — still not installed (403-blocked). |
| H21 No supplied production RAM-deployable | PARTIALLY IMPLEMENTED | Website branch: 3-of-4 deployable; Time Machine fails only on its 5 ambience clips — no `compileAmbience` anywhere on HEAD (grep: zero hits). 4-of-4 awaits the Round 2 rebase. |
| H24 Pause does not pause effects | PARTIALLY IMPLEMENTED | Engine layer ported on dev-integration (`b0e1ec8`): audio-node pixel freeze, lamp flame-phase continuity (C3+S3), MOSFET show-clock re-anchor; host evidence: new `test_pixel_engine_pause` in today's 536-PASS run, lamp pause tests passed in Session 2 (carried). **Wiring blocked on the Round 2 rebase:** no `showduino_show_clock.h` on HEAD, no `SHOW:PAUSE` handling in any *show* node (the Emergency Node only rejects `PIXEL:SHOW:PAUSE` on its safety line), no `PIXEL:SHOW` broadcasts from the P4 (`handlePause()` freezes the timeline only). |

### 3.3 MEDIUM (30 firmware-side; M14/M24 website-only)

| ID | Classification | Evidence |
|---|---|---|
| M01 Volume >100 → 100 | UNRESOLVED — coding required | `shdoClampU32` returns fallback (`showduino_shdo.h:346-349`, re-verified); audio volume clamp fallback 100. Recorded Round 2 refusal not verified on any branch in this pass. |
| M02 Ambience subdirectories rejected | UNRESOLVED — coding required | Charset loop still excludes `/` (`showduino_ambience_command.h:22-26`, re-verified on HEAD); one bad clip still fails the whole production. |
| M03 `/audio/play` on S3 unverified | UNRESOLVED — coding required | S3-side existence still unverified; `js/api.js` kept as the S3's only working Studio audio transport (Session 2 finding, unchanged). |
| M04 RAM vs SD validation differs | UNRESOLVED — coding required | `AddMemoryCue()` checks only load-active / non-empty / capacity; no dedup (needs `showduino_cue_dedup.h`, Round 2 only). |
| M05 `SHOW:TL:BEGIN` while running | IMPLEMENTED — host tests passed † | `handleTlBegin` refuses while RUNNING/PAUSED/EMERGENCY_STOP (in main `c0c2ddff`, Session 1 verification; `ShowRuntimeOwner.h` on HEAD). † Covered by production timeline tests (536 PASS today) — per-item isolation not re-run. |
| M06 `snprintf` unchecked in `AudioNodeLink.route()` | OPTIONAL — not required for initial release | Still unchecked (`AudioNodeLink.cpp:238-242`), but buffer is 180 B and the longest possible line is ~112 B — truncation not reachable in practice. No fix proposed; residual risk negligible. |
| M07 Stale outputs cross productions | IMPLEMENTED — host tests passed | `resetOutputs("SHOW_LOAD")` on LOAD (`ShowRuntimeOwner.h:309`) + `PRODUCTION_UNLOAD` (:412); in main (13 `resetOutputs` hits). Same evidence as H05. |
| M08 No state snapshot / resync | PARTIALLY IMPLEMENTED | Spec only on dev-integration (`docs/node-reconciliation-protocol.md`, `f15414f`). **Code exists on `muse/round3-m08-firmware` @ `ef1cbf2`** (`protocol/showduino_node_reconcile.h`, 4 P4 link wirings, 5 node-side snapshot replies, 167-check suite) — uncompiled, on a Round 2 base. **Blocker narrowed (confirmed):** `showduino_show_runtime.h` IS present in the tree; the missing headers are only `showduino_cue_dedup.h` + `showduino_cue_policy.h`, plus show-clock routing. |
| M09 Stale/duplicate cues | PARTIALLY IMPLEMENTED | Load-failure recording on dev-integration (`1d07a86`: `tlLoadFailed` / `tlLoadFailReason` / `tlLoadCueRejected`) — covered by today's 536-PASS run. Duplicate-acceptance itself needs the Round 2 dedup header (absent from main and HEAD). |
| M10 Firmware more lenient than Studio | UNRESOLVED — coding required | `nodeAddressing`/`compatibility`/`tracks`/`scenes`/`markers`/`assets`/`config` ignored in `shdoCompile()`; no `project.id` charset check. Follows H07 (now fixed) only in part. |
| M11 Pixel effects accept any token | UNRESOLVED — coding required | `shdoEffectToken()` canonicalises any token (unknown passed through, empty → `SOLID`); no allow-list on HEAD. |
| M12 Pixel parameter defaults differ | UNRESOLVED — coding required | Firmware intensity 100 / randomness 0 vs Studio 80 / 70. No change on HEAD. |
| M13 `clip.command` firmware-only | UNRESOLVED — coding required | Firmware accepts raw commands; Studio never emits `clip.command`. |
| M15 `line`/`groupSize`/etc. no runtime effect | UNRESOLVED — coding required | No handling in `shdoParseParams`/`shdoCompilePixel` on HEAD. Follows H23 (website half done). |
| M16 Version `"2.0.0"` → revision 2 | UNRESOLVED — coding required | `strtoul` parse unchanged (`showduino_shdo.h:1164`). |
| M17 S3 Studio lacks P4 limits/audio checks | PARTIALLY IMPLEMENTED | Regenerated bundle `last-build.json` (build `2b4c04cc9e3c`, from website `618971d`) lists `studio-firmware-limits.js`, `studio-audio-check.js`, `showduino-pixel-constants.js` as embedded assets (re-verified). Bundle unmerged; S3 reflash outstanding. |
| M18 No track numbers; filename ≤47 chars | UNRESOLVED — coding required | No track concept; 63-char command cap (`SHDO_COMMAND_TOO_LONG`). |
| M19 Audio-dual estop clip names contradict colours | UNRESOLVED — coding required | Production-file naming issue; no code change. |
| M20 Audio-dual `.txt` deploy instruction misleading | UNRESOLVED — coding required | Doc-file issue; no code change. |
| M21 Time Machine audio durations | BLOCKED — external dependency | 11 real files still missing from Toby; only `test.wav` / `bench_sync.wav` (4.000 s each) exist in the repo. Nothing fabricated. Blocks B-REP-5/6 and Time Machine verification. |
| M22 Parity fixture undeployable | UNRESOLVED — coding required | Fixture has `devices: []`, audio clip has no `targetDeviceId` → `SHDO_MISSING_DEVICE`. Fixture/test fix, not firmware runtime. |
| M23 Time Machine has no scenes | UNRESOLVED — coding required | `"scenes": []`, 0 clips with `sceneId`/`cueId`. Production-file issue. |
| M27 Speed range mismatch | UNRESOLVED — coding required | Firmware `constrain(speed, 1, 100)` (`ShowduinoPixelEngine.cpp:99`, re-verified) vs Studio 1–1000. |
| M28 Range validation gap, undeclared region | UNRESOLVED — coding required | Range error only when `device->pixelCount > 0`; undeclared/offline region skips the check (`showduino_shdo.h:750`). |
| M29 `PIXEL:COUNT:1–9` → 10 | IMPLEMENTED — host tests passed | WS6 fix on dev-integration (`b846e95`): `showduino_pixel_boot_count` honours explicit counts <10; +8 host checks, all in today's 536-PASS run. Bench proof outstanding. |
| M30 MOSFET `pulseMs` > clip truncated | IMPLEMENTED — awaiting compilation | Fix exists on `muse/round2-integration-firmware` @ `dd53caa`: `SHDO_PULSE_TRUNCATED` status (verified in source, `showduino_shdo.h:67,1043`). Uncompiled, unmerged. |
| M31 `FADE_IN`/`FADE_OUT` conflate fade/duration | UNRESOLVED — coding required | `ShowduinoPixelEngine.cpp:131,138` use `seg.durationMs` as fade duration; no independent fade-time parameter. |
| M32 Concurrent effects last-wins silently | UNRESOLVED — coding required | `showduino_pixel_node.h:429`: "Overlap is allowed. Later slot IDs win. No reject." No conflict detection. |
| M33 Pixel global brightness persistent | UNRESOLVED — coding required | `sGlobalBrightness = 255` (`ShowduinoPixelEngine.cpp:15`); Studio authors only per-segment brightness. |
| M34 Lamp `SPD=`/`INT=`/`RAND=` never emitted | IMPLEMENTED — awaiting compilation | Fix exists on `muse/round2-mediums-firmware` @ `10a7372` (verified in source: `showduino_shdo.h:1164-1166` emits `:SPD=`/`:INT=`/`:RAND=` when non-default). Uncompiled, unmerged. |

### 3.4 LOW (14 firmware-side; L12 website-only)

| ID | Classification | Evidence |
|---|---|---|
| L01 TL/LOAD replies certify count, never content | PARTIALLY IMPLEMENTED | Legacy `ACK:SHOW:TL:END:<n>` is still count-only. But the indexed transfer path in main carries the hash chain (`Session::complete()` requires count AND hash match) and the Director no longer drives the legacy path — so the content-bearing path exists, the legacy reply does not. Round 2's FNV-1a fingerprint for the legacy ACK was not re-verified in this pass. |
| L02 `>32 devices` mislabelled error | IMPLEMENTED — awaiting compilation | Fix exists on `muse/round2-integration-firmware` @ `dd53caa`: `SHDO_TOO_MANY_DEVICES` enum + string (verified in source, `showduino_shdo.h:65,101`). HEAD still returns `fail(SHDO_TOO_MANY_CUES, "too many devices")` (`:1311`). Uncompiled, unmerged. |
| L03 Pixel slot falls back to device 0 | UNRESOLVED — coding required | `if (di >= deviceCount) di = 0;` before `shdoAllocatePixelSlot` (unchanged on HEAD). |
| L04 Lamp invalid `nodeId` → broadcast | UNRESOLVED — coding required | `shdoCompileLamp` degrades to bare `LAMP:NODE:` broadcast instead of error (unchanged on HEAD). |
| L05 Studio import 5 MB vs P4 48 KB | UNRESOLVED — coding required | P4 limit confirmed: `SHOWDUINO_SHDO_MAX_BYTES (48u * 1024u)` (`showduino_deploy.h:26`). Studio import cap is the website half. |
| L06 JSON escape handling | UNRESOLVED — coding required | Audit code trace stands; not re-traced line-by-line in this pass. |
| L07 `shdoCompile` requires C++ | UNRESOLVED — coding required | `#else` branch returns `fail(SHDO_INVALID_JSON, "SHDO compiler requires C++")` (unchanged on HEAD). |
| L08 Filename/volume/STOP quirks | UNRESOLVED — coding required | `AMBIENCE:VOLUME:` / `AUDIO:NODE:VOLUME:` emitted unconditionally; `STOP` only if `durationMs > 0` (unchanged on HEAD). |
| L09 Stale metadata notes | UNRESOLVED — coding required | Time Machine / all-nodes notes still wrong in the production files. |
| L10 Recovery-lamp brightness changes | UNRESOLVED — coding required | Recovery clips present; brightness deltas unverified numerically in this pass. |
| L11 All Time Machine pixel clips `count`+`length` 10 | UNRESOLVED — coding required | 24 clips carry both; firmware prefers `count`, Studio prefers `length` — equal today, divergent on edit. |
| L13 Invalid `secondary` colour → `#101820` | UNRESOLVED — coding required | Firmware fallback 16,24,32 in `shdoCompilePixel` (unchanged on HEAD). |
| L14 Expired pixel segments count "active" | UNRESOLVED — coding required | `pixelEngineActiveSegments()` counts `configured && count`, not `active` (unchanged on HEAD). |
| L15 `PIXEL:SOLID` overwrites segment 0 | UNRESOLVED — coding required | `ShowduinoPixelEngine.cpp:127,735,745` (unchanged on HEAD). |

### 3.5 Suspected defects (not part of the 77) — firmware-relevant

- **SUS-01 (336-vs-346):** still open. Indexed path (session IDs, hash chain, duplicate re-ACK) makes in-flight duplication implausible; most likely cause remains counting different artefacts (Director parsed-timeline cues vs P4 received compiled commands; 1 pixel clip → 11 compiled commands = exactly +10). Settlement needs bench log B-CUE-1. No code change proposed.
- **SUS-02 (emergency behaviour):** Round 3 rule implemented on dev-integration (F-02/F-03, host-tested today) and independently on `chatgpt/release-integration-20261208` (different implementation). Bench B-EMG-1/2/3 still required. The Round 2 "clear-then-resume" rule is superseded.
- **SUS-03 (MP3 loop gap):** confirmed real, NOT FIXED. WAV-only stands.
- **SUS-04 (48 KB limit):** confirmed fact, not a defect.
- **SUS-05/07/08/10:** ruled out per Round 2; not re-verified here.
- **SUS-06 (GPIO25 NC vs momentary):** RESOLVED by Toby 2026-12-07 23:47 — momentary NO push button, active-LOW. WS1's NC-loop change is **superseded and must not be applied** (it lives on in `muse/round3-emergency-firmware` @ `cdd4c1a` — a trap for any future rebase; the rebase must take F-01, not the WS1 BoardConfig change). New safety note stands: cut wire floats HIGH = healthy, does NOT fail safe — B-EMG-6 as written cannot pass and needs rewording into a continuity/commissioning check. Docs fix now exists on `docs/gpio25-wiring-2026-12-08` (merge-ready, §1.2).
- **SUS-09:** P4 `FW:` reply carries build stamp per Round 2; no bench log exists yet.
- **SUS-11:** resolved repo-side by bundle regen; device reflash outstanding.
- **SUS-12 (C3 pixel frame cost at 512 px, Fire):** confirmed mechanism, NOT FIXED; needs bench timing B-LGT-9. WS4 (`muse/round3-policy-firmware` @ `fb420bb`) contains a Fire-cost treatment — uncompiled, unverified.

## 4. Mandatory investigations

### 4.1 Round 2 rebase — what exactly is missing/blocking

The rebase is: take `muse/round2-integration-firmware` @ `dd53caa` (934 commits of history, Round 2 base) and replay/merge it onto current main (`3f17752`), resolving:

1. **Missing protocol headers on main/HEAD (verified absent):** `protocol/showduino_cue_dedup.h`, `protocol/showduino_cue_policy.h`, `protocol/showduino_show_clock.h`. Present on `dd53caa`, on `muse/round2-cue-policy-firmware` @ `65910f0`, and on all Round 3 firmware branches. `showduino_show_runtime.h` is **present** (correction stands) and `showduino_node_reconcile.h` exists only on `muse/round3-m08-firmware` @ `ef1cbf2`.
2. **Diverged implementations that must be chosen, not stacked:** the emergency latch (three versions: F-02/F-03 on dev-integration, record-based on release-integration, WS1 NC version on round3-emergency — the last must be rejected); overlay convergence (12→4 on #97 vs 4→1 on dev-integration); the #103 `ok === false` assertion flip (website side, flip only at rebase).
3. **Uncompiled code:** everything on the Round 2/3 branches is uncompiled (no toolchain here) and un-host-tested on an integrated tree. The rebase must be followed by: host suites, then a real Arduino compile of all 9 targets (§6), then bench.
4. **CI pins:** validator website pin, workflow files (H20/C07/host-tests — see §4.6).
5. **What the rebase unlocks:** WS3/M08 code, WS2 node protocol wiring, WS4 cue policy completion, WS5 validator completion, `compileAmbience`, 4-of-4 RAM deploy, #103 assertion flip, M30/M34/L02 fixes, H02/H06/H12/H19 fixes.

### 4.2 WS2 remote node pause/resume wiring state

- **Engines (done, host-tested):** audio-node pixel freeze, lamp flame-phase continuity (C3+S3), MOSFET show-clock re-anchor (`b0e1ec8`). `test_pixel_engine_pause` passes in today's 536-PASS run; lamp pause tests passed in Session 2 (carried).
- **Wiring (absent):** `handlePause()` (`ShowRuntimeOwner.h:528-541`) freezes the timeline only — no `SHOW:PAUSE` fan-out, no `PIXEL:SHOW` broadcasts from the P4. Grep on HEAD: `SHOW:PAUSE` appears only as Director→P4 commands, in the C3 SuperMini bridge, and in the Emergency Node's rejection-only handler (`EstopPixelProtocol.cpp:93-94`, `PIXEL:SHOW:PAUSE:REJECTED:SAFETY_LINE`); no show node handles pause/resume. Zero hits for `showduino_show_clock` anywhere on HEAD.
- **Consequence:** B-AUD-2 (audio resumes from frozen position), B-LGT-1/12 (pause lighting/lamp) would fail/partial today. The full wiring lives on `muse/round3-h24-firmware` @ `299d007` (Round 2 base) and needs the rebase.

### 4.3 WS3 node reconciliation (M08)

- Spec only on dev-integration (`docs/node-reconciliation-protocol.md`, `f15414f`).
- Code on `muse/round3-m08-firmware` @ `ef1cbf2`: `protocol/showduino_node_reconcile.h` (995 lines), 4 P4 link wirings, 5 node-side snapshot replies, `tools/production-tests/test_node_reconcile.cpp` (642 lines, 167-check suite). Node-side replies are **uncompiled** (no Arduino toolchain). Known limits per WS3 report: pixel resume is last-command-only, MOSFET mid-fade reconnect stops the channel, pixel effect identity is by segment count only.
- Blocker narrowed and re-confirmed: only `showduino_cue_dedup.h` + `showduino_cue_policy.h` are missing, plus show-clock routing.

### 4.4 Cue ack / retries / dedup

- Director→P4: indexed transfer (session IDs, per-cue index/time/hash chain, duplicate re-ACK, 10 s idle timeout, explicit abort) in main; legacy uploads rejected while an indexed session is active.
- Ad-hoc commands: F-04 bounded ESP-NOW retry (3 attempts, same packet/sequence on SDK retry, callback failure NOT retried, `EMERGENCY:*` bypass of stuck callback) on dev-integration; host-tested today (138 PASS).
- Pixel delivery receipts (`PIXEL:ACCEPTED:`, 2 s timeout → `PIXEL:EXEC:UNVERIFIED`): **#97 branch only**, not on the integration branch.
- Dedup: no `showduino_cue_dedup.h` on HEAD/main — dedup beyond the indexed transfer's immediate-previous-cue window does not exist. `Session::duplicate()` recognises only a re-send of the immediately previous cue (sufficient for stop-and-wait; any future pipelining needs a wider window).

### 4.5 Timeline transfer integrity; 336-vs-346 (SUS-01)

- Integrity: `Session::complete()` requires count AND hash match; out-of-sequence → `ERR:SHOW:TL:INDEXED_SEQUENCE`; integrity failure → `ERR:SHOW:TL:INDEXED_INTEGRITY`; re-sent END after commit just re-ACKs; load rejected while emergency/maintenance. Session IDs from `esp_random()`; a repeated ID across reboots is theoretically possible but `sameBegin` also requires same name + count.
- SUS-01: no new evidence; settlement still needs bench log B-CUE-1 (Director `sent` + show-file hash, P4 ACK count+hash, SD hashes both sides). Do not compare an authored `.shdo` cue count against a compiled-command count.

### 4.6 Failed deployment recovery; cue-cap mismatch; output reset; repeat performance; node discovery

- **Failed deployment recovery:** `ProductionStore` on main/HEAD stages to `.staging`, verifies readback, then renames live→`.previous` and staging→live; a power failure between the two renames leaves the previous complete generation. Commit `5d6ccd1` (`fix/audit-production-persistence`, merged) covers failed-rename/reboot-recovery/complete-generation selection. H01 is therefore fixed in code; bench proof (power-cut test) still outstanding.
- **Cue-cap mismatch (C-1):** confirmed on HEAD — 512 vs 2048 (§3.2 H14). Needs Toby's decision; no code change made.
- **Output reset:** `resetOutputs()` wired to LOAD / TIMELINE_LOAD / START / STOP / FINISHED / UNLOAD (§3.2 H05); `showResetOutputs()` dispatches remote shutdown best-effort (§3.2 H04). It deliberately does nothing while `emergencyLocked` (emergency white-pixel override must never be overwritten).
- **Repeat performance reliability:** no bench evidence exists (B-REP-1–7 unrun). Code-level: `handleRun` clears `emergencyInvalidatedPerformance` on fresh START; `handleStop` clears it on a normal STOP; a STOP during emergency keeps the invalidation so the clear lands in IDLE. M09 load-failure recording prevents a failed load leaving the previous production silently startable. Duplicate-cue contamination still needs the Round 2 dedup header.
- **Node discovery / readiness:** `showCueNodeReady()` (`.ino:739-775`) checks Comms link + per-family state (Audio online + execution-ready; Pixel online + initialised + not EMERGENCY; MOSFET online + owned + not emergency; Lamp online + not EMERGENCY; ESTOP-pixel online + pixelReady + not latched/input-open). `preflight()` gates START/RESUME/STARTAT with `SHOW:START:REJECTED:NODE_NOT_READY`. There is no separate background discovery sweep in the P4 — readiness is evaluated per cue at preflight from the link-status tables the nodes populate via heartbeats/reports. Comms tracks `sEmergencyActive` and forwards `EMERGENCY:STOP`/`EMERGENCY:CLEAR`.

### 4.7 Emergency latch — code-level findings (dev-integration HEAD `b846e95`)

- **Persistence:** `protocol/showduino_emergency_latch.h` + `src/EmergencyLatchStore.h/.cpp` — NVS namespace `"emergency"`, magic + `latched` byte; corrupt magic / `latched > 1` → load error; first boot (no magic) → unlatched. Restore at boot (`ShowduinoStageEngineP4.ino:1940`) before show commands are accepted; set on every `triggerEmergency()`; cleared only in `applyEmergencyClear()` after two-stage Director confirmation. Host suite: `tools/production-tests/test_emergency_latch.cpp`, **53 passed / 0 failed, re-run today** inside the 536-PASS production run.
- **Wiring:** `BoardConfig.h:142-165` — momentary NO push button, GPIO25, `INPUT_PULLUP`, asserted LOW, 30 ms debounce; pinned comment forbids changing to NC. A cut wire floats HIGH = healthy (does NOT fail safe) — commissioning item, not software-detectable on this pin.
- **Clearing:** two-stage Director clear API (`emergencyInputBeginDirectorClear` / `Confirm` / `Cancel`, pending-clear validity); clear refuses an asserted (pressed) input; healthy loop does NOT auto-clear; release never clears; button never clears.
- **Restart prevention:** `emergencyInvalidatedPerformance` (`ShowRuntimeOwner.h:81-82`), set when ESTOP interrupts a RUNNING or PAUSED performance (`onEmergencyStop`, :661); `handleResume()` refuses while it is set (`REJECTED:SHOW:EMERGENCY_INVALIDATED`, :562-567) and also refuses `estopInterruptedPause` and active emergency; `onEmergencyCleared()` targets safe IDLE (or SHOW_LOADED when nothing was playing) — never PAUSED (:671-700). `handleRun` (fresh START) and a normal `handleStop` clear the flag; a STOP taken *during* the emergency keeps it so the clear still lands in IDLE.
- **Residual observations (not defects):** (1) `handleResume()` still contains a dead empty block — `if (rt.state == SHOW_STATE_EMERGENCY_STOP) { /* Operator resume… */ }` with no body; harmless because the invalidation check below it refuses first, but it should be removed at the next touch (it invites misreading). The 2026-12-09 refresh's note that the resume path "does not consult the invalidation flag" is **wrong for `handleResume()`** — the flag IS consulted before the state check; (2) `handleRun`'s START path clears the flag only on a fresh start, which is the intended semantics.
- **Competing implementation:** `chatgpt/release-integration-20261208` implements latch persistence + resume refusal via `showduino_emergency_latch_record.h` (commits `f9330a7`, `e5219bc`, `da380d9`) with **no** `emergencyInvalidatedPerformance` symbol. One latch implementation must be chosen at integration; do not merge both.
- **Fan-out:** on emergency the P4 sets emergency pixels white before any audio attempt, stops show audio/ambience, and fans out to Audio, Lamp, Pixel, MOSFET and Emergency nodes; Comms forwards `EMERGENCY:STOP`/`EMERGENCY:CLEAR` and tracks `sEmergencyActive`. Whether Comms suppresses non-emergency traffic while emergency is active was **not** traced in this pass (open check, carried from Session 1).

### 4.8 OTA

- **Comms apply-path gate — CONFIRMED present (Session 1 was wrong on this):** `CommsOta.cpp:300-303` `commsOtaRequestApply()` calls `showduino_comms_ota_reject_reason()` with `protocolBridgeShowRunning()`, `protocolBridgeEmergencyActive()`, maintenance-observed and P4-alive, and refuses before any download; `:339,382` the download loop aborts mid-stream on emergency. Bench item B-OTA-1 can run against this gate.
- **Still open:** (a) `showduino_update_apply_allowed()` (`showduino_update_manager.h:304-308`) is still a stub — ignores both args, returns 0 — with **no firmware caller** (only the two test files reference it); (b) TLS unverified — `client.setInsecure()` (`CommsOta.cpp:345`, re-verified on HEAD); (c) no manifest authentication (no Authorization/Bearer handling); (d) no signed manifest (SHA-256 only, and the manifest itself arrives over the same unverified channel). **OTA remains unsafe on untrusted networks; do not present the entry gate as a full fix.**
- **New:** `chatgpt/release-integration-20261208` commit `bcc1c2f` ("Disable unfinished Comms remote OTA apply for USB-only bench candidate") disables the remote apply for its bench candidate — a third OTA posture (gate vs disable vs stub) that integration must reconcile.
- **Scope:** OTA exists for Comms only in the files read. No OTA implementation was found for Director, P4, or the nodes (not exhaustively searched — open, do not assume).

## 5. FastLED migration inventory (HEAD `b846e95`)

**Status: FastLED is NOT enforced.** `firmware/shared-pixel/ShowduinoLedStrip.h:9-11`: "Legacy remains the default", `SHOWDUINO_LED_USE_FASTLED` defaults to 0. The FastLED backend exists behind the opt-in macro; the header still `#include`s `<Adafruit_NeoPixel.h>` unconditionally.

Every remaining legacy (non-FastLED) addressable-LED site in the firmware tree, file by file (`Adafruit_NeoPixel` grep hits on HEAD):

| # | File | Hits | Notes / migration readiness |
|---|---|---|---|
| 1 | `firmware/c3-lamp-node/ShowduinoC3LampNode/src/LampEffects.cpp` | 26 | Largest site; every effect fn takes `Adafruit_NeoPixel &`. Migrate first (per Session 1 plan); flame timing must be bench-checked (SUS-12-adjacent). |
| 2 | `firmware/c3-lamp-node/ShowduinoC3LampNode/src/LampEffects.h` | 2 | Signature header for #1. |
| 3 | `firmware/c3-lamp-node/ShowduinoC3LampNode/src/LampEngine.cpp` | 1 | `static Adafruit_NeoPixel sStrip(...)`. |
| 4 | `firmware/c3-lamp-node/ShowduinoC3LampNode/src/LampEngine.h` | 1 | Include. |
| 5 | `firmware/c3-lamp-node/ShowduinoC3LampNode/BoardConfig.h` | 1 | Include. |
| 6 | `firmware/audio-node-esp32-a1s/ShowduinoAudioNode/src/AudioPixelEngine.cpp` | 3 | Also has FastLED refs (dual-backend) — check before touching. |
| 7 | `firmware/audio-node-esp32-a1s/ShowduinoAudioNode/src/AudioPixelFrame.h` | 3 | Also has FastLED refs (dual-backend). |
| 8 | `firmware/audio-node-esp32-a1s/ShowduinoAudioNode/src/AudioStatusPixel.cpp` | 2 | 1-px status indicator (GPIO5) — fixed fitted indicator, not a show line; keep working. |
| 9 | `firmware/c3-pixel-node/ShowduinoC3PixelNode/BoardConfig.h` | 1 | Include. (Check `PixelProtocol.cpp` backend include before touching — not verified in this pass.) |
| 10 | `firmware/director-esp32-8048s050/ShowduinoDirector8048S050/DirectorAmbientPixels.cpp` | 2 | Also has FastLED refs; has `#define SHOWDUINO_LED_USE_FASTLED 1` (per Session 1 — not re-verified line-by-line on HEAD). |
| 11 | `firmware/mosfet-node-esp32/ShowduinoMosfetNode/src/MosfetIdentifierPixels.cpp` | 3 | Identifier pixels. |
| 12 | `firmware/s3-lamp-node/ShowduinoS3LampNode/src/LampEngine.cpp` | 2 | Has `#define SHOWDUINO_LED_USE_FASTLED 1` (per Session 1 — not re-verified on HEAD). |
| 13 | `firmware/shared-pixel/ShowduinoLedStrip.h` | 4 | Dual-backend shim; default is NeoPixel. Flip the default only after steps below. |
| 14 | `firmware/shared-pixel/ShowduinoPixelEngine.cpp` | 3 | Core engine; Session 2 confirmed only ONE `pixelEngineEmergency()` definition on main (F-06 duplicate was a Round 2-branch issue, not main). |
| 15 | `firmware/executor-mega/showduino_mega_v1/showduino_mega_v1.ino` | 12 | Legacy AVR Mega sketch — out of scope for FastLED migration (no mandate established for it). |
| 16 | `firmware/controller-cyd/README.md`, `firmware/mosfet-node-esp32/README.md` | 1 each | Docs mentions only. |
| 17 | `tools/audio-output-tests/*`, `tools/led-backend-tests/stubs/Adafruit_NeoPixel.h`, `tools/lamp-node-tests/test_c3_lamp_pause.cpp` | — | Test stubs / test code — leave alone. |

FastLED references on HEAD exist in only 6 firmware files: `AudioPixelEngine.cpp`, `AudioPixelFrame.h`, `DirectorAmbientPixels.cpp`, `ShowduinoDirectorS3.ino`, `ShowduinoLedStrip.h`, plus `sue-esp32s3-node/README.md` (docs).

**Migration readiness:** staged, per component, each with a compile + bench check — (1) C3 Lamp first (#1–5, biggest site); (2) C3 Pixel Node (#9) + MOSFET identifier pixels (#11); (3) Audio Node show/status pixels (#6–8); (4) **do not touch** emergency pixels (`EmergencyPixels.cpp` / `emergencyPixelsSetWhite()`) without a dedicated validation pass — safety-critical, backend not confirmed in this pass (RMT per the register); (5) Executor Mega stays on NeoPixel. **Do NOT flip the `ShowduinoLedStrip.h` default to 1** while C3 Lamp / C3 Pixel / Audio Node still include Adafruit_NeoPixel directly — they would silently stay on NeoPixel while `ShowduinoLedStrip` users move to FastLED. No migration was performed in this audit (audit only).

## 6. Build readiness per target

**Plain statement: no firmware sketch can be compiled in this VM.** `which arduino-cli idf.py platformio` returns nothing; only `g++`, `node`, `python3` are present. No firmware sketch has ever been compiled anywhere in this programme. Host-test C++ compilation (g++) is test-harness compilation, NOT ESP32 firmware compilation — do not treat the 138/536 PASS counts as compile evidence for any sketch. All FQBNs / library pins below come from the CI workflows on main (`.github/workflows/active-arduino-builds.yml`, `remaining-active-node-builds.yml`, `s3-lamp-backend-checks.yml`, `fastled-backend-checks.yml`); they are the exact commands CI uses and the ones to run locally once a toolchain exists.

Common toolchain setup (from `active-arduino-builds.yml`, arduino-cli 1.1.1):

```sh
arduino-cli config init
arduino-cli config add board_manager.additional_urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli core update-index
arduino-cli core install esp32:esp32@3.3.12
arduino-cli lib update-index
# libraries per target below; LVGL targets also need:
#   cp <sketch>/lv_conf.h "$(arduino-cli config get directories.user)/libraries/lv_conf.h"
```

Compile pattern (all targets): `arduino-cli compile --jobs 2 --fqbn '<FQBN>' --warnings default --build-property "compiler.cpp.extra_flags=-I$PWD/protocol -I<sketch>" --build-property "compiler.c.extra_flags=-I$PWD/protocol -I<sketch>" <sketch>` (run from the repo root; `<sketch>` is the sketch directory).

| Target | Sketch | Board / FQBN (CI-pinned) | Key library dependencies | Exact local compile command (once arduino-cli is installed) | Status |
|---|---|---|---|---|---|
| P4 Stage Engine | `firmware/stage-engine-p4/ShowduinoStageEngineP4` | `esp32:esp32:esp32p4:PSRAM=enabled,FlashSize=16M,ChipVariant=postv3` | esp32 core 3.3.12; (no extra libs in the CI matrix — uses in-tree `protocol/` + sketch sources) | `arduino-cli compile --jobs 2 --fqbn 'esp32:esp32:esp32p4:PSRAM=enabled,FlashSize=16M,ChipVariant=postv3' --warnings default --build-property "compiler.cpp.extra_flags=-I$PWD/protocol -Ifirmware/stage-engine-p4/ShowduinoStageEngineP4" --build-property "compiler.c.extra_flags=-I$PWD/protocol -Ifirmware/stage-engine-p4/ShowduinoStageEngineP4" firmware/stage-engine-p4/ShowduinoStageEngineP4` | **NOT compiled.** Note: `.github/workflows/p4-stage-engine-build.yml` is dead (IDF paths); the live P4 job is `active-arduino-builds.yml`. |
| Director S3 (8048S050) | `firmware/director-esp32-8048s050/ShowduinoDirector8048S050` | `esp32:esp32:esp32s3:USBMode=default,CDCOnBoot=default,FlashSize=16M,PSRAM=opi,PartitionScheme=app3M_fat9M_16MB` | esp32 core 3.3.12; LVGL (matrix `libraries`, `lv_conf.h` copied into the library dir); FastLED (ambient pixels opt-in) | Same pattern with the S3 FQBN above + LVGL lib install + `lv_conf.h` copy. | **NOT compiled.** |
| Comms S3 | `firmware/s3-comms-controller/ShowduinoS3CommsController` | `esp32:esp32:esp32s3:USBMode=hwcdc,CDCOnBoot=cdc,FlashSize=8M,PSRAM=opi,PartitionScheme=default_8MB` | esp32 core 3.3.12; Adafruit NeoPixel 1.15.5, Adafruit BusIO 1.17.4, Adafruit GFX 1.13.0, Adafruit SSD1306 2.5.17 (per `remaining-active-node-builds.yml`) | Same pattern with the Comms FQBN above. | **NOT compiled.** |
| Audio Node (A1S) | `firmware/audio-node-esp32-a1s/ShowduinoAudioNode` | `esp32:esp32:esp32:PSRAM=disabled,FlashSize=4M,PartitionScheme=min_spiffs,FlashMode=dio,FlashFreq=40` | esp32 core 3.3.12; ESP8266Audio 2.4.1, Adafruit NeoPixel 1.15.5, FastLED 3.10.8 (FastLED-frame job only), Adafruit BusIO/GFX/SSD1306 as above | Same pattern with the Audio FQBN above. | **NOT compiled.** MP3 decoder present; WAV-only authoring stands. |
| Pixel Node (C3) | `firmware/c3-pixel-node/ShowduinoC3PixelNode` | `esp32:esp32:esp32c3:CDCOnBoot=cdc,FlashSize=4M` | esp32 core 3.3.12; Adafruit NeoPixel 1.15.5 | Same pattern with the C3 FQBN above. | **NOT compiled.** |
| MOSFET Node (ESP32) | `firmware/mosfet-node-esp32/ShowduinoMosfetNode` | `esp32:esp32:esp32:PSRAM=disabled,FlashSize=4M,PartitionScheme=min_spiffs,FlashMode=dio` | esp32 core 3.3.12; Adafruit NeoPixel 1.15.5 (identifier pixels) | Same pattern with the MOSFET FQBN above. | **NOT compiled.** |
| Lamp Node — S3 | `firmware/s3-lamp-node/ShowduinoS3LampNode` | `esp32:esp32:esp32s3:USBMode=default,CDCOnBoot=default,FlashSize=8M,PSRAM=disabled` | esp32 core 3.3.12; FastLED backend selected by `-DSHOWDUINO_LAMP_USE_FASTLED=<0\|1>` (`s3-lamp-backend-checks.yml`) | `arduino-cli compile --jobs 2 --fqbn 'esp32:esp32:esp32s3:USBMode=default,CDCOnBoot=default,FlashSize=8M,PSRAM=disabled' --build-property "compiler.cpp.extra_flags=-I$PWD/protocol -Ifirmware/s3-lamp-node/ShowduinoS3LampNode -DSHOWDUINO_LAMP_USE_FASTLED=1" firmware/s3-lamp-node/ShowduinoS3LampNode` | **NOT compiled.** |
| Lamp Node — C3 | `firmware/c3-lamp-node/ShowduinoC3LampNode` | **No CI FQBN found** (no C3-lamp job in the workflows read; `fastled-backend-checks.yml` probes ESP32/ESP32-S3 only) | esp32 core 3.3.12; Adafruit NeoPixel 1.15.5 (26-hit `LampEffects.cpp` — the biggest legacy site) | By analogy with the other C3 nodes: `arduino-cli compile --fqbn 'esp32:esp32:esp32c3:CDCOnBoot=cdc,FlashSize=4M' … firmware/c3-lamp-node/ShowduinoC3LampNode` — **FQBN unverified; confirm against the node's own docs/CI before relying on it.** | **NOT compiled; target not pinned in CI.** |
| Emergency Node (C3) | `firmware/c3-emergency-node/ShowduinoC3EmergencyNode` | `esp32:esp32:esp32c3:CDCOnBoot=cdc,FlashSize=4M` | esp32 core 3.3.12 | Same pattern with the C3 FQBN above. | **NOT compiled.** |
| STOMP (performer input, C3 prototype — not a release target) | `firmware/c3-performer-input-node/ShowduinoPerformerInput` (only on `feature/performer-input-node`, NOT on main or the integration branch) | No CI job; BoardConfig proposes C3 pins 4/7/3, OLED SDA 5/SCL 6, RGB 10 — "new, unverified assignments" | esp32 core 3.3.12 (presumed); ESP-NOW; SSD1306 (presumed) | No verified command exists. By analogy: C3 FQBN as above — **unverified, prototype only.** | **NOT compiled; no code on any integration branch.** V0.2.0 scope (Start/Next/Stop, FastLED 60/255, persistent settings, WebUI, OLED, acks, emergency lockout, replay protection) is unimplemented anywhere. |

Other sketches in the tree (not release targets, listed for completeness): `firmware/c3-supermini-espnow-bridge/`, `firmware/controller-cyd/` (×2), `firmware/director-s3/`, `firmware/espnow-bridge/`, `firmware/executor-mega/` (AVR, NeoPixel), `firmware/p4-c6-espnow-bridge/` (×2), `firmware/p4-led-proof/`, `firmware/relay-node-esp32/`, `firmware/touch-probe-8048/`, `firmware/director-esp32-8048s050/ShowduinoSdTouchTest/`. None compiled here.

## 7. Host test results (re-run today, 2026-12-09)

Authorised by this brief; run on the clone in `~/workspace/showduino-dev/new_showduino`, branch `muse/dev-integration-2026-12-07` HEAD `b846e95` (working tree dirty only with the 4 Session 2 test binaries, which the re-runs rebuilt).

| Suite | Command | Result |
|---|---|---|
| Director tests | `bash tools/director-tests/run_tests.sh` | **exit 0, 138 PASS, 0 FAIL** — matches Session 2 exactly. |
| Production tests | `bash tools/production-tests/run_tests.sh` | **exit 0, 536 PASS lines, 0 failures** — matches Session 2 exactly. (29 `grep -i fail` hits are all pass-descriptions: "53 passed, 0 failed", "0 failed", "failed persist" in test names.) Includes the emergency-latch suite (53 passed / 0 failed) and the 8 M29 boot-count checks. Full log: `/tmp/prod-tests.log` (ephemeral; re-runnable with the command above). |

**Not re-run today (carried from Session 2, 2026-12-08 00:11, independently re-run then):** `tools/lamp-node-tests/run_pause_tests.sh` (exit 0), `python3 tools/mosfet-recovery-tests/run_tests.py` (exit 0), `python3 tools/lamp-node-tests/run_backend_tests.py` (exit 0), `tools/mosfet-node-tests/test_mosfet_node.cpp` (ALL TESTS PASSED), `node tools/director-tests/test_timeline_delivery.cjs` (exit 0, 177-cue delivery). These support C02/H24/M05 classifications marked † above.

**Not run / not claimed:** no firmware sketch compile (no toolchain); no CI run (branches local-only/draft); no bench/hardware verification anywhere.

## 8. Top firmware blockers (in order)

1. **Round 2 rebase not done.** Unlocks WS3/M08 code, WS2 wiring, WS4/WS5, `compileAmbience`, 4-of-4 RAM deploy, M30/M34/L02, H02/H06/H12/H19. Until it happens, the largest group of open items cannot move. It must also resolve the three-way latch choice and the overlay-convergence overlap, and must reject the WS1 NC-loop change.
2. **Nothing compiled, nothing flashed.** No toolchain in this VM; no sketch compiled from any branch; the S3 still runs the old Studio bundle; main contains none of the Session 2 fixes. Bench testing cannot start until compile + flash happens on Toby's side.
3. **38 unresolved (firmware side) + 12 partially implemented; WS4/WS5 have zero code on any integration branch** (code exists only on Round 2-base branches). H20's P4 workflow file is still dead on main (though `active-arduino-builds.yml` does cover the P4 compile).
4. **M21 blocked.** The 11 real Time Machine audio files are still missing from Toby. Nothing fabricated.
5. **GitHub state unverified and unmerged, plus C-1 unmade.** PR #98/#99 "Merged" page text is contradicted by their own bodies and must be settled by authed `gh`; `chatgpt/release-integration-20261208` (59 commits, parallel latch) is unreviewed; the C-1 cue-cap decision (512 vs 2048) is still unmade.
6. **OTA still unsafe on untrusted networks** (unverified TLS, no manifest auth, no signed manifest, shared apply-stub uncalled) despite the Comms entry gate working. Do not use live until fixed; the release-integration branch's "disable remote OTA apply" is a third posture to reconcile.
7. **FastLED not enforced** (default still NeoPixel; 17 legacy sites; C3 Lamp alone is 26 hits) and the C3 Lamp target has no pinned CI FQBN.

## 9. Decisions still needed from Toby (firmware side)

- **D-1 (C-1):** cue cap 512 or 2048?
- **D-2:** Time Machine export route (slim `toShdo` vs persist-via-compact / RAM-only).
- **D-3 (M21):** supply the 11 real Time Machine audio files.
- **D-4:** extend git/test approval to the Round 3 trees, or direct WS4/WS5 to be rebased into approved scope first.
- **D-5:** GitHub merges — first settle #98/#99 status via authed `gh`; approve the sequence only after green checks and drafts ready. **New:** merge `docs/gpio25-wiring-2026-12-08` first (docs-only, merge-ready, removes a safety-critical doc error).
- **D-6:** PR #92 decision (delete the dead P4 build workflow) or manual install of the 3 workflow files via github.com. Do not retry the saved GitHub login.
- **D-7:** latch authority — F-02/F-03 (dev-integration) vs record-based latch (`chatgpt/release-integration-20261208`) vs the superseded WS1 NC version (reject). Review `chatgpt/release-integration-20261208` (merge, ignore, or fold into the Round 2 rebase?).
- **D-8:** B-EMG-6 rewording (cut-wire test cannot pass as written on momentary wiring — becomes a continuity/commissioning check).
- **D-9:** S3 reflash + bench in phase order (bundle `2b4c04cc9e3c`; emergency verification before any live-output performance).

## 10. Sources

- `~/workspace/showduino-dev/new_showduino` (main `3f17752`, local branch `b846e95`; `git ls-remote`, `git log/diff/grep/show` as cited inline).
- `~/workspace/showduino-dev/AUDIT_REFRESH_2026-12-09.md`, `~/workspace/showduino-dev/handover-docs/AUDIT_TRACKER.md`, `~/workspace/showduino-dev/SESSION_2_IMPLEMENTATION_REPORT_2026-12-08.md`, `~/workspace/showduino-dev/IMPLEMENTATION_FIRMWARE_2026-12-07.md`.
- Round 3 trees (read-only): `~/workspace/showduino-review/round3/ws-*/new_showduino`, `~/workspace/showduino-review/round3/manual-workflow-files/`, `~/workspace/showduino-review/round3/reports/`.
- Public GitHub PR pages for #97/#98/#99 (fetched 2026-12-09; #98/#99 "Merged" text treated as unconfirmed — see §2).
- Host-test logs: `/tmp/prod-tests.log` (ephemeral; re-run with the commands in §7).

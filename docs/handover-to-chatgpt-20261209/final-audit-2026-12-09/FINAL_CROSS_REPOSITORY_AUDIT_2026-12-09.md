HANDOVER ADDENDUM — 9 Dec 2026: the audit's statement that 'no firmware has ever been compiled anywhere in this programme' is SUPERSEDED by verified GitHub CI evidence: firmware PR #101 (open draft, head 8faac6b3c, 27 check-runs all success), Actions run 48072663279 (Bench firmware packages, 2026-12-08, success, 10/10 jobs — 9 targets + FastLED Director — 10 artifacts with SHA-256 digests), commit 8faac6b3c (merge with main, 512-cue V1 limit proposal, regression tests, GPIO25 doc correction). CI compilation is not bench verification: no evidence in this handover shows firmware flashed to hardware or passing a physical test.

---

# Showduino — Final cross-repository audit 2026-12-09

**Date:** 2026-12-09 · **Brief:** Toby Brandon (creator of Showduino), formal brief dated 9 Dec 2026, target release February 2027, priority Critical
**Auditor:** coordinator, parent session `01a25a76` · **Working files:** `~/workspace/showduino-dev/final-audit-2026-12-09/working/` (firmware, website/Studio, ChatGPT branches, emergency/hardware/docs)
**Repos:** firmware `sumkindafreak/new_showduino` (main `3f17752`) · website/Studio `sumkindafreak/showduino.com` (main `06820c8`)
**Baseline:** 1.0.0-rc.1, bench commissioning, not a certified production release.

**Audit only. Nothing was merged, pushed, deleted or force-pushed. No firmware was overwritten. No new features were introduced. No hardware assumptions were changed.**

---

## Executive summary

**Showduino is NOT READY to transition from software development to structured hardware testing as it stands today — but it is one integration decision and one first compile away from being ready to start.**

The software is further along than the morning refresh (2026-12-09 10:54) reported, because that refresh's tracker evidence rested on a stale 30 Nov clone. This audit verified against main itself that **C03, C05, H01, H03, H07 — plus H05 and M07 — are fixed on main**, not merely on a branch. Under the brief's new 10-way classifications the 77 items stand at: **0 VERIFIED FIXED · 0 compilation-confirmed · 17 IMPLEMENTED — host tests passed · 7 IMPLEMENTED — awaiting compilation · 19 PARTIALLY IMPLEMENTED · 32 UNRESOLVED — coding required · 1 BLOCKED (M21) · 0 SUPERSEDED · 0 DUPLICATE · 1 OPTIONAL (M06)**.

The headline discovery of this audit is that **ChatGPT built two complete integration branches on 8 Dec that no Muse audit had ever inspected** — `chatgpt/release-integration-20261208` in both repos. The firmware branch (`c487d22`) is the first branch anywhere holding the #97 HIGHs fixes on current main, including the **H13 firmware half** (upload-policy widening) that the tracker records as still open, plus an independent NVS emergency latch, an independent RESUME-refusal implementation, remote-OTA disablement for the bench candidate, and reproducible USB bench packaging. The website branch (`a3801d1f`) independently performed the same #101/#102/#103 integration Muse did locally in Session 2, and adds a genuine correctness fix Muse's branch lacks (UTF-8 **wire-byte** counting for the 63-byte P4 command limit).

That discovery changes the integration picture, not the verification picture: **no firmware sketch has ever been compiled anywhere in this programme, and no bench test has ever passed anywhere.** There are now two parallel integrations in each repo, neither containing the other's unique work, and two conflicting emergency-latch implementations that cannot both land. The single most important next step is a founder decision on the latch (and the integration vehicle), followed by a first compile. After that, structured bench testing can begin — emergency first.

**The ultimate question — is Showduino ready to transition from software development to structured hardware testing? — answer: CONDITIONAL.** The transition can begin as soon as (a) the latch/vehicle decision is made, (b) a candidate is compiled and flashed, and (c) the S3 is reflashed. The bench plan, phase order and corrected checklist exist. Today there is literally no firmware binary to flash, so bench testing cannot start today.

---

## 1. Headline counts (new classifications, 77 items)

| Classification | CRITICAL | HIGH | MEDIUM | LOW | Total |
|---|---:|---:|---:|---:|---:|
| VERIFIED FIXED (hardware confirmed) | 0 | 0 | 0 | 0 | **0** |
| IMPLEMENTED — firmware compilation confirmed | 0 | 0 | 0 | 0 | **0** |
| IMPLEMENTED — host tests passed | 4 | 8 | 4 | 1 | **17** |
| IMPLEMENTED — awaiting compilation | 0 | 4 | 2 | 1 | **7** |
| PARTIALLY IMPLEMENTED | 2 | 6 | 9 | 2 | **19** |
| UNRESOLVED — coding required | 1 | 5 | 15 | 11 | **32** |
| BLOCKED — external dependency | 0 | 0 | 1 (M21) | 0 | **1** |
| SUPERSEDED | 0 | 0 | 0 | 0 | **0** |
| DUPLICATE | 0 | 0 | 0 | 0 | **0** |
| OPTIONAL — not required for initial release | 0 | 0 | 1 (M06) | 0 | **1** |
| **Total** | **7** | **23** | **32** | **15** | **77** |

**What the counts mean in plain words:**
- **Fully implemented (17):** code exists and host tests pass. These need **no further development** — only hardware verification. They are: C01, C02, C03, C05, H01, H03, H05, H07, H09, H10, H15, H23, M05, M07, M14, M29, L12.
- **Awaiting hardware verification:** all 17 above, plus the 7 "awaiting compilation" items once they compile and their host tests pass, plus the completed halves of the 19 partially implemented items. **Nothing is hardware-verified today.** The correct sentence for the whole programme is: "Showduino was hardware-tested in Oct–Nov 2026 on unrecorded local builds, with one safety-gate failure and owner-reported (unsigned) fixes; none of that evidence transfers to the current integration branches, which have never been compiled, flashed, or bench-tested."
- **Genuine outstanding coding tasks: 51 items** (32 unresolved + 19 partially implemented). Of those, the P0/P1 subset for V1 is in `REMAINING_DEVELOPMENT_TASKS.md` (§2–§3); the rest is P2/P3.
- **External dependencies (1 + decisions):** M21 is blocked on Toby supplying 11 real Time Machine audio files. In addition, 13 founder decisions are outstanding (D-1–D-13, listed in §8), of which the latch decision, the cue-cap decision and the Time Machine export decision gate the most work.

**What changed vs the morning refresh (0 / 8 / 6 / 62 / 1 / 0):** the refresh's evidence came from the stale 30 Nov clone (`94af311`). Verified against main itself: C03 (`haveState` in `showduino_shdo.h:308-309,513,879`), C05 (`preflight()` + `NODE_NOT_READY`, commit `ccb9276` an ancestor of main), H01 (staging + rename-into-place with `.previous`, `ProductionStore.cpp:392-415`), H03 (node-loss abort → ESTOP, commit `a7c1a3c` an ancestor of main), H07 (mandatory safety block, `showduino_shdo.h:1371-1372`), H05 and M07 (`resetOutputs` call sites, 13 hits on main) are **fixed on main**. Likewise 27 of 31 `fix/*` branches are fully merged into main — they are history, not outstanding work. The ChatGPT branches were inspected for the first time and change **no** classification yet (no host-test run on their rebased trees, no compile, no bench proof) — but if they land with tests re-run, H02, H06, H12, H13 (to full), H18 and H19 would move to IMPLEMENTED — host tests passed and the GPIO25 doc row would close.

---

## 2. The eight verdicts

| # | Question | Answer | What prevents YES |
|---|---|---|---|
| 1 | Is the core architecture complete? | **CONDITIONAL** | The architecture is complete **as a design** — Director / Comms / P4 / nodes / Studio / SHDO v2 / protocols are defined and largely implemented, and the specs exist for the missing pieces (M08 node reconciliation, WS4 cue policy, WS5 validator, pause-resume protocol). But four subsystems have **no code on any integration branch**: node reconciliation (M08), cue policy (WS4), the validator (WS5), and `compileAmbience`. Architecture becomes YES when the Round 2 rebase lands those subsystems on the chosen vehicle (P1-1 in `REMAINING_DEVELOPMENT_TASKS.md`). |
| 2 | Is core software development complete? | **NO** | 32 items unresolved + 19 partially implemented = 51 items needing development. WS4/WS5 have zero code on any integration branch. The Round 2 rebase — the single biggest remaining step — has not been done. The two integration vehicles have not been unified. No sketch has ever been compiled. |
| 3 | Is the code ready for compilation? | **CONDITIONAL** | The code is in a state where compilation **can be attempted now**: all 9 targets have CI-pinned FQBNs and exact `arduino-cli compile` commands (see `FIRMWARE_BUILD_READINESS.md`), and the bench-packaging script pins core 3.3.12 and libraries. But **no compilation has ever succeeded** — not in this VM (no toolchain), not in CI on these branches (local-only/draft), not anywhere in the programme. Readiness is unproven until the first compile run. The C3 Lamp target has no CI-pinned FQBN (by-analogy command only, unverified) and the Round 2/3 code is uncompiled. |
| 4 | Is the firmware ready for flashing? | **NO** | Nothing has been compiled, so no binaries exist. Two competing integration vehicles and an undecided latch policy mean there is not even agreement on **which** firmware to flash. The S3 still runs an old Studio bundle. Flashing becomes possible only after G1–G4 (`SHOWDUINO_V1_RELEASE_GATES.md`). |
| 5 | Is the system ready for controlled bench testing? | **CONDITIONAL** | Bench testing can begin as soon as a candidate is compiled and flashed: the bench plan, phase order (emergency first) and corrected checklist exist, and the entry criteria are written down (`FINAL_HARDWARE_TEST_PLAN.md` §1). Today it cannot start — there is no binary to flash, the latch decision is open, and the website host suites were not re-run in this audit. |
| 6 | Is the system ready for a complete integrated show test? | **NO** | Requires bench phases 0–3 passing first (smoke, emergency, cue/audio/lighting, repeatability), plus M21 files and the Time Machine export decision, plus the H13 firmware half on the chosen vehicle, plus `compileAmbience` for 4-of-4 RAM deploy. None of those is done. |
| 7 | Is the system ready for a public performance? | **NO** | Unambiguously no. No bench test has ever passed; the emergency phase is unverified; main still runs the old emergency rules; the 31 Oct 2026 safety-gate FAIL has no signed re-test; software emergency handling is not safety certification. No live-output performance until the emergency phase is bench-verified. |
| 8 | Is the February 2027 release target achievable based on current evidence? | **CONDITIONAL** | Achievable **if** Toby's decisions (especially latch, vehicle, cue cap, Time Machine export) arrive within days, the Round 2 rebase goes through without a structural surprise, first-compile errors are ordinary, and Toby can give 2–3 bench sessions per week. Estimate: **19–31 focused development days + 8–12 bench days, elapsed 6–8 weeks from a standing start** (see §9). Every week of decision delay pushes the date by a week. If decisions slip into January, or the rebase uncovers a redesign, February becomes unlikely. |

---

## 3. Repository reconciliation (summary)

**Firmware** — main `3f17752` (8 Dec 18:21, timestamp-only bundle regen). 115 remote heads. Local integration branch `muse/dev-integration-2026-12-07` @ `b846e95` (7 commits, base `c0c2ddff`, 12 behind main). ChatGPT `release-integration-20261208` @ `c487d22` (59 ahead / 1 behind main). `docs/gpio25-wiring-2026-12-08` @ `bd7fe04` — **the only merge-ready branch in either repo** (docs-only, based on current main). 27 of 31 `fix/*` branches fully merged into main; 4 unmerged (none release-blocking alone). PR #97 open draft (host-checks FAILED 2026-12-04, no rerun); PR #98/#99 page text shows "Merged" but bodies say Draft/"no merge" and head branches still exist — **treat as NOT merged** until authed `gh` confirms. PR #100 merged 8 Dec 06:04 (merge `855b2226`, docs only). **No Round 2/3 branch exists on GitHub** — Round 2/3 work lives only in local `~/workspace/showduino-review/round3/` trees (14 branches).

**Website** — main `06820c8` (PR #100 merge). 128 remote heads. Local integration branch `muse/dev-studio-integration-2026-12-07` @ `618971d` (23 ahead of main, local only, never pushed). ChatGPT `release-integration-20261208` @ `a3801d1f` (20 ahead / 0 behind main). PR #101 open draft, #102 open, #103 open (inferred). Website PR #97 (W01–W83) merged 2 Dec (`ccac988d`); website PR #100 merged (main HEAD). **No `round2/*` or `round3/*` branch exists on the remote.**

**Three "orphan" branches are already in main — prior audits were wrong:** firmware `chatgpt/status-colour-c3-recovery` via PR #20 (merge `6242927`); website `chatgpt/configurable-showduino-target` via PR #46 (merge `a667381`); website `chatgpt/fix-build-show-controls` via PR #45 (merge `9e6e6cb`). Nothing to do on them; do not list them as unmerged in future audits.

**Merge-ready branches:** exactly one — `docs/gpio25-wiring-2026-12-08` (firmware, docs-only). **Conflicting branches:** the two `release-integration` branches vs the two Muse `dev-integration` branches (parallel integrations; 12 firmware files are the certain textual-conflict set — see `BRANCH_INTEGRATION_REGISTER.md` §6). **Superseded as merge vehicles:** #97/#98/#102/#103 heads (their content is inside the `release-integration` branches on current bases); `muse/audit-highs-firmware` and `muse/audit-highs-website` as vehicles (content superseded by the `release-integration` branches); `fix/emergency-persistent-latch` (three parallel latch implementations now exist — pick one); `muse/website-fixes-w01-w83` (merged 2 Dec, stale history).

Full inventory, PR evidence, workflow/CI state and the exact integration sequence are in `BRANCH_INTEGRATION_REGISTER.md`.

---

## 4. What ChatGPT completed that the Muse audits missed

The most important new evidence in this audit. Full detail in `CHATGPT_MUSE_RECONCILIATION.md`.

1. **A complete, current-main integration of the #97 HIGHs firmware branch (+ #98).** Merge `59fb9bb` is the first branch anywhere holding the #97 fixes on top of post-PR-#100 main. The tracker listed C01/H02/H06/H12/H13/H18/H19/H24 as UNRESOLVED because nothing held them on a current base.
2. **The H13 firmware half actually exists on a branch.** `protocol/showduino_web_timeline_upload_policy.h:49-53` on ChatGPT's firmware branch admits `PIXEL:`, `AUDIO:NODE:`, `MOSFET:NODE:`, `ESTOP:NODE:PIXEL:`, `LAMP:NODE:`. The tracker says "firmware half still open" — true on Muse's branch, **false on ChatGPT's**.
3. **An independent NVS emergency-latch implementation** (`f9330a7` + `showduino_emergency_latch_record.h`) with a different fail-safe policy: erased/absent/unknown NVS **boots latched**. Muse's F-02 does the opposite (boots unlatched, storeFault set). Both cannot land — founder decision required (conflict C-1).
4. **Independent emergency abort + RESUME refusal** (`e5219bc` + `da380d9`): `timeline.Stop()` + `rt.aborted = 1`; resume requires PAUSED state *and* Paused timeline. Same rule as Muse F-03, different mechanism (conflict C-2). The *rule* is now corroborated by two independent implementations.
5. **Remote OTA apply disabled for the bench candidate** (`bcc1c2f`: `kOtaApplyEnabled = false`, `OTA_DISABLED_BENCH_USB_ONLY`, `otaCapable: false`). A deliberate scope decision, not a security fix — TLS/auth/signature gaps remain for any later re-enable.
6. **Reproducible USB bench packaging** (`tools/release/build_bench_candidate.py`, 184 lines; `.github/workflows/bench-firmware-packages.yml`, 10 targets; binary retention). **Caveat, stated in its own docs: never executed; no binaries, no CI run evidence.** A plan + code, not a proven build.
7. **Bench checklist corrected for the confirmed wiring** (`c487d22`): B-EMG-NC-2 → B-EMG-NO-2, B-EMG-6 reworded as a documented limitation, B-OTA-1 rewritten for disabled OTA. (Two errors in the same commit — see §7: it cites a non-existent firmware "PR #101" and downgrades B-0-2/B-0-3 as if intentional.)
8. **UTF-8 wire-byte command limits + CR/LF/NUL rejection in Studio** (website `a3801d1`): 63 **bytes**, not characters; tests for multi-byte `é`. A genuine correctness fix Muse's branch does not have — a non-ASCII command of ≤63 chars but >63 bytes would pass Muse's Studio and be refused/truncated by the P4.
9. **Independent oversize-export refusal (deploy-path) + independent L12 fix** (website `a3801d1`). Duplicates Muse's L12 exactly; the oversize guard overlaps Muse's guard with different coverage (deploy-path only vs every export path).
10. **The GPIO25 docs fix** (`docs/gpio25-wiring-2026-12-08`) — the exact line the tracker flagged, plus a user-manual status note. Small, correct, ready.
11. **Correction to the record:** the three "orphan" branches are already merged (§3).
12. **C05 corroboration:** `preflight()` + `NODE_NOT_READY` exists on ChatGPT's firmware branch too — strengthening the "likely FIXED—AWAITING" flag (still needs the provenance diff + test re-run).

**What ChatGPT did NOT do:** no Round 2 rebase (no `cue_dedup`/`cue_policy`/`show_clock`/`node_reconcile` headers, no `compileAmbience`, RAM deploy still 3-of-4); no WS4/WS5; no H20 fix (P4 workflow still dead, `embed-s3-studio.yml` still pins `f8f9b925`, drift-check tool exists but is wired into no workflow); no C-1 cue-cap decision; no FastLED migration; no STOMP, no M21, no bench evidence; no M14 fix on the website branch; no M09 recording, WS2 engine layer or WS6 bundle on the firmware branch.

**If the ChatGPT branches landed with tests re-run**, H02, H06, H12, H13 (to full), H18 and H19 would move to IMPLEMENTED — host tests passed and the GPIO25 doc row would close — but Muse's F-02/F-03 latch + invalidation, M09 recording, WS2 engine layer, WS6 bundle, M14 and the oversize guard would **regress** unless ported first. **Neither branch alone is the integration candidate.**

---

## 5. Emergency system (highest priority)

**Verdict: NOT SAFE TO RELY ON YET, but the design on the integration branch is sound in code.**

**Genuinely safe in code (host-tested only, branch `b846e95` only):** momentary-NO GPIO25 handling (`BoardConfig.h:142-165`, pinned comment, 30 ms debounce); NVS persistent latch F-02 (namespace `emergency`, magic `0x4553544F`, restore at boot before show commands are accepted; latch suite 53/0 inside the 536-PASS production run, re-run 2026-12-09); performance invalidation + RESUME refused F-03 (`emergencyInvalidatedPerformance`, `REJECTED:SHOW:EMERGENCY_INVALIDATED`); two-stage Director clear refusing while the button is held; all-node fan-out (emergency pixels set white before any audio attempt); emergency-white lighting independent of playback/audio files. All of this exists **only on the local integration branch** — not on main, never compiled, never flashed, never bench-tested.

**What is NOT safe / does not exist:**
1. **No fail-safe broken-wire detection on P4 GPIO25.** A cut wire floats HIGH (pull-up) = healthy. This is a property of the confirmed momentary normally-open wiring, not a bug fixable in software on this pin. There is no broken-wire detection anywhere in code; a continuity check at commissioning is the only mitigation, and it is not a runtime safety function. **B-EMG-6 as written cannot pass by design** and must be reworded (Toby D-8) into a continuity/commissioning check stating the residual risk.
2. **Main (`3f17752`) still runs the old emergency rules:** RAM-only latch (lost on reboot); RESUME after emergency still possible (`ShowRuntimeOwner.h:419-445,506-525` on main). Anyone flashing main today gets neither F-02 nor F-03.
3. **No bench proof at all.** Zero bench tests have passed anywhere in this programme.
4. **Software emergency handling is not safety certification** and is not a substitute for independent, appropriately rated hardware safety systems. Venue use needs a site-specific risk assessment and physical acceptance.

**Residual gaps (small, safety-relevant):** `handleRun()`'s resume-from-PAUSED path does not consult the invalidation flag directly (relies on `onEmergencyCleared()` forcing IDLE — pin with a host test); the Director does not surface the `EMERGENCY_INVALIDATED` refusal reason; no verified Comms suppression of non-emergency traffic during emergency (`ProtocolBridge.cpp:320-453` — `onDirectorCommand()` forwards Director commands to the P4 UART unconditionally in the lines read); NVS store-fault is console/STATUS-only (surface it on the Director). A corrupt NVS record fails open to RAM-only behaviour with a `store-fault` flag — reported, not hidden, but an operator who misses it will believe the latch persisted when it did not (bench item B-EMG-STORE-1).

**Remote emergency nodes:** C3 nodes (GPIO4, momentary NO, `INPUT_PULLUP`) assert the global latch and may never clear it; local latch + re-assert on reconnect is documented (`docs/emergency-node-reconnect.md`, firmware 0.3.2) but **hardware reconnection is unverified**. Node-loss escalation to ESTOP after 3 aborts (`kNodeLossEstopAfterAborts = 3`) is a judgement call for Toby (D-13). M08 (no snapshot/resync on reconnect) is spec-only on the branch; cues fired during an outage are gone and a still-LOOPING track is only flagged, not corrected.

**Safe output states (code-verified, bench outstanding):** MOSFET all OFF immediately, no restore without a fresh command, reboot starts OFF; Audio Node show playback stops; P4 ambience stops; P4 show pixels all white ignoring saved brightness; P4 signage GPIO24 all white (RMT); lamp emergency state via fan-out; pixel nodes entire line bright white; Emergency Node pixels Emergency White first after assert; Director timeline upload + show run refused while emergency-locked.

**Corrective measures (priority order):** (1) Toby decisions D-8 (B-EMG-6), D-10 (S3 reflash + bench in phase order, emergency first), D-7 (host-test approval), D-9 (review the docs + release-integration branches); (2) fix the three safety-wrong documents first (`docs/comms-ota.md:108`, `Showduino_Manual.docx`, bench checklist B-EMG-NC-2/B-EMG-6/B-OTA-1/B-S3-1); (3) fix the branch-dependent emergency docs (D-J/D-K/D-L); (4) close the small code gaps (P0-9); (5) commissioning controls for the cut-wire gap (press-test + continuity/connector inspection in the bench log for every run); (6) bench in phase order once compile + flash is possible; (7) produce the missing provenance (dated STOMP V0.1.0 record or B-STOMP-1 as first verification; C05 `git diff`; B-CUE-1 bench log; the 11 M21 files).

---

## 6. Hardware verification evidence

**Real history exists, but it validates NOTHING current.** Full register in `FINAL_HARDWARE_TEST_PLAN.md` §5.

| # | Record | When | Result | Validates current branches? |
|---|---|---|---|---|
| R-01 | First combined audio/visual playback | 29 Oct 2026 | Achieved (owner-reported milestone). "Some teething issues remain." | **No.** Milestone only; no cue-by-cue record, no revision, no repeat. |
| R-02 | Audio Node + P4 NeoPixels visible output (individual checks) | 27 Oct 2026 | Pass (owner confirmed) — physical visual-output passes, not simulation | **No.** Individual checks only. |
| R-03 | Audible dinosaur playback, "Both outputs selected" | ~27 Oct 2026 | Heard, but **audio stuttering still an open issue**; MP3 hardware playback not yet passed | **No.** Evidences an open audio defect, not a pass. |
| R-04 | 22-second full-node production (all-nodes bench test) | 2 Nov 2026 | Owner-reported running. **NOT signed:** no LOAD → START → COMPLETE log, no timing/node-output record, no repeat | **No.** Single owner-reported run on an unrecorded build. |
| R-05 | Emergency clearance (after 31 Oct failure) | 2 Nov 2026 | Owner reports clearance **fixed in the local flashed copy**. No revision, no log, no signed re-test. | **No.** Supersedes the 31 Oct failure as the latest observation, not as acceptance. |
| R-06 | Emergency clearance + Director responsiveness during show / Cue Library testing | 31 Oct 2026 | **FAIL / BLOCKED (safety gate).** Emergency clearance failures + intermittent unresponsive Director. "Do not mark Emergency/clear PASS, do not run with live hazardous loads." | **No** — and it is the only signed-style safety verdict in the record, and it is a fail. It must not be silently erased by the 2 Nov owner report. |
| R-07 | Audio Node bench fixes (firmware 0.4.4) acceptance list | Undated | **A bench acceptance list, not a result.** Steps 1–5 are instructions; no ticked results. | **No.** |
| R-08 | `test.wav` / `bench_sync.wav` measured 4.000 s each | 4 Dec 2026 | Measured (Python `wave` + `ffprobe`), not bench playback. | **Partially reusable** (file lengths are facts about repo files); does **not** prove the files are on the Audio Node SD. |
| R-09 | Physical acceptance 1.0.0-rc.1 | 11 Sep 2026 | Found **no attached Showduino hardware** on the validation host. Every physical item BLOCKED / NOT RUN. | **No.** A null result, recorded honestly. |

**Missing records (each is a bench item, not a code item):** any signed LOAD → START → COMPLETE run; any repeated performance; any A/V sync measurement; any mid-show emergency/clear/no-resume log; latch-survives-reboot test; node commissioning records (MOSFET GPIO map "SOFTWARE DEFINED / HARDWARE UNVERIFIED"); Audio Node SD contents; the 11 M21 files; MP3/WAV loop-gap listens; S3 reflash confirmation; OTA refusal bench run; Director 10× boot / Audio Node power-cycle 10× / Lamp join stability; MOSFET output drop during Director-only reconnect (reported 2 Nov).

**STOMP V0.1.0 — provenance failure (correction to the brief):** the brief presented V0.1.0 bench verification as established fact. A repo-wide search finds **no dated bench record, no revision, no log, and no code** for any STOMP version. The only source is a parenthetical in the bench checklist itself ("V0.1.0 was bench-confirmed before"). **Treat V0.1.0 as unverified until B-STOMP-1 runs as a first verification.** V0.2.0 (Start/Next/Stop, acks, emergency lockout, replay protection, FastLED 60/255, WebUI, OLED, persistent settings) has **no code in main** and none written in Session 2 — **OPTIONAL, out of V1**.

---

## 7. Documentation consistency

The worst errors are safety-relevant and still live on main. Full list (D-A–D-X) in the working file `working/emergency-hardware-docs.md` §3.2.

| # | Location | What it says (wrong / stale) | Severity |
|---|---|---|---|
| D-A | `new_showduino/docs/comms-ota.md:108` (main + branch) | "P4 GPIO25 hardwired NC remains independent of Comms." Installed wiring is momentary NO; a cut wire floats HIGH = healthy — the exact opposite of NC fail-safe. | **HIGH — safety** (fix exists: `docs/gpio25-wiring-2026-12-08`, merge-ready) |
| D-B | Website repo root `Showduino_Manual.docx` (v0.1, 2025-04-11) | Relay prop triggering, DMX add-on (512-ch universe), "Auto Resume Last Show" setting. Compiler refuses relay/DMX outright; safety contract forbids auto-resume; no such setting exists. | **HIGH — safety** (remove from repo root or move to `archive/` labelled superseded 2025 FX-Controller concept) |
| D-C | Handover `BENCH_TEST_CHECKLIST.md` §1 B-EMG-NC-2 | "Confirm the GPIO25 wiring is a normally-closed loop … If it is a momentary NO button, replace it first." The gate as printed would demand replacing correct wiring. | **HIGH — safety (checklist)** |
| D-D | Handover `BENCH_TEST_CHECKLIST.md` §2.1 B-EMG-6 + §1 note | "Cut the C3 emergency button wire. Cut wire treated as asserted (fail-safe)." Cannot pass as written on momentary wiring. | **HIGH — safety (checklist)** |
| D-E | Handover `BENCH_TEST_CHECKLIST.md` §1 B-OTA-1 | "No in-code block exists today … this test is expected to FAIL." The Comms apply-path gate **does** exist (verified 9 Dec). | MEDIUM |
| D-F | Handover `BENCH_TEST_CHECKLIST.md` §0 + §2.6 B-S3-1 | S3 bundle `caf96e6b4016` (Round 2) / WS6 `7b7a9c1e5512` (52 assets). Current bundle is `2b4c04cc9e3c`, **44 assets**, from website `618971d`; main's bundle is `1f712faafdda`, 47 assets. | MEDIUM |
| D-G–D-I | `README.md:120`, `docs/documentation-review-2026-10-07.md:28`, `docs/v1-feature-matrix.md:37` | NC wording misattributed to the wireless C3 Emergency Nodes (GPIO4, momentary NO, `INPUT_PULLUP`). | MEDIUM |
| D-J | `docs/emergency-node.md:46` | "No Emergency Node packet, WebUI, button-release, **or reboot** may clear P4 emergency." **False on main** (RAM latch; reboot with healthy loop clears it). True on the integration branch only. | MEDIUM (branch-conditional wording needed) |
| D-K | `docs/manual/SHOWDUINO_USER_MANUAL.md:163,187` + `SHOWDUINO_QUICK_START.md:68-72` | "Run/resume after review" after emergency. Round 3 rule: **RESUME refused; new START required.** | MEDIUM |
| D-L | `docs/manual/SHOWDUINO_MANUAL_GAPS.md:29` (GAP-004) | "Emergency across power loss — OPEN POLICY / SAFETY GAP." Policy **decided** Round 3 (latched across reboots/power cycles); implementation on branch, bench outstanding. | MEDIUM |
| D-M | `docs/pixel-default-policy.md:3` + user manual §87 | "Explicit show-line requests below 10 are normalised to 10." M29 rule: 10 is the default for *missing/zero/invalid* counts only; explicit 1–maximum is honoured. | MEDIUM |
| D-N | `docs/audio-node.md:143,267,310` | "MP3 / Ogg / FLAC are PLANNED" / "No MP3 framework." Audio Node decodes MP3 today (`AudioMp3Playback.cpp`); MP3 is **experimental, not bench-verified**, with a known loop gap (SUS-03). Ogg/FLAC remain unimplemented. | MEDIUM |
| D-O–D-X | `docs/command-protocol.md:213`, `docs/studio/cue-system.md`, `docs/STUDIO_CREATOR_DEPLOYMENT.md`, `docs/studio/production-format.md`, `docs/studio/deployment.md`, `docs/STUDIO_AUDIO_INTEGRATION.md`, imported Personal Memory Profile line 37, `docs/emergency-latch-persistence.md` §3, production-file notes | Pixel cues "future work" (they exist); relay/dmx in the "v1 authoring set" (refused outright); ambience RAM-deploy doc stale after Round 2; no `cueClass`/limits in the format doc; `deployment.md` §2–8 describes a `deploy.json`/`manifest.sha256`/rollback model that **does not exist** in either repo; profile line 37 says GPIO25 NC (**do NOT edit the profile** — Toby's instruction 2026-12-02; fix is the bench continuity test + Toby deciding what to do with the line). | MEDIUM–LOW |

**Also checked and found current:** pixel line counts (`PIXEL_LINE_MAX` 1 everywhere); GPIO24 signage (10-pixel fixed sign groups, up to 100 px); MP3 authoring position in website docs (WAV-only, experimental firmware MP3); `.shdo` clip types in `docs/STUDIO_V4_FEATURES.md`; pause/resume spec vs Round 2 show-clock implementation; cue policy doc vs code; S3 overlay-differences doc current for its bundle. **Gap in coverage: no troubleshooting guide exists in either repo.**

**Authoritative source of truth per subsystem** (full table in the working file): P4 GPIO25 wiring — `BoardConfig.h:142-165` (pinned comment, Toby 2026-12-07); emergency latch rules — `docs/emergency-latch-persistence.md` (branch) + `protocol/showduino_emergency_latch.h` + `ShowRuntimeOwner.h:81-82,661,683`; C3 Emergency Node — `docs/emergency-node.md` + C3 `BoardConfig.h` (GPIO4); show runtime state machine — `ShowRuntimeOwner.h` (branch; main's copy is the old state machine); MOSFET fail-safe — `MosfetOutputEngine.cpp:120,125` + `MosfetNodeState.cpp:61`; pixel defaults — `protocol/showduino_pixel_defaults.h` + firmware-repo `AGENTS.md`; LED backend policy — `ShowduinoLedStrip.h:9-11` (**actual** policy today: legacy NeoPixel default — "FastLED mandatory" is a decision, not the implemented state); audio routing — `round3/reports/audio-inventory.md` + `shdoCompileAudio`; cue caps — `showduino_deploy.h:26` (48 KiB) + `showduino_shdo.h:33` (512) **in conflict with** `showduino_timeline_transfer.h:12` (2048); S3 bundle identity — `tools/embed-webui/last-build.json` (current: `2b4c04cc9e3c`, 44 assets, from website `618971d`); bench acceptance — handover `BENCH_TEST_CHECKLIST.md` **as corrected by D-C/D-D/D-E/D-F**.

**Corrections to prior records found in this audit:** (1) Session 2's "overlay 4 files → 1" is overstated — **10 overlay files remain; 13 → 10**. (2) `last-build.json` `authoringStudio.ref` says `"main"` while the commit is `618971d` (the integration branch) — trust the commit. (3) PR #101 body is stale on its head SHA (`84c7251` vs remote `03c060de`). (4) Oversize-guard test header cites the 69,403 B Round 2 figure; the test measures 55,816 B. (5) Manual workflow pack partly stale/incomplete — `INSTRUCTIONS.md` still cites Round 2 bundle `caf96e6b4016`; its `new_showduino/` folder reads empty in this workspace copy. (6) "4 workflow files 403-blocked" needs updating for the website repo — three of the four files now exist on main with most edited content; only the HIGHs `studio-validate.yml` content and the W08/W82/W83f/W20/W64/W78 steps are still missing. (7) STOMP V0.1.0 "bench-verified" has no provenance (§6). (8) The firmware checklist on ChatGPT's branch cites a non-existent firmware "PR #101" and downgrades B-0-2/B-0-3 as if intentional — do not propagate either claim.

---

## 8. Decisions still needed from Toby

| # | Decision | Blocks |
|---|---|---|
| D-1 | **Cue cap 512 or 2048?** Recommendation: 512 for V1 (P4 + Studio agree; Director is the outlier). | H14, any production >512 cues |
| D-2 | **Time Machine export route** (slim `toShdo` vs persist-via-compact / RAM-only). Canonical 55,816 B vs 49,152 B; plain-compact 45,920 B fits. | Time Machine verification |
| D-3 | **Supply the 11 real Time Machine audio files** (M21). | B-REP-5/6, Time Machine verification |
| D-4 | **Extend git/test approval to the Round 3 trees**, or direct WS4/WS5 to be rebased into approved scope first. | WS4, WS5, M08 test runs |
| D-5 | **GitHub merge sequence** — settle #98/#99 via authed `gh` first; merge `docs/gpio25-wiring-2026-12-08` first. | All merges |
| D-6 | **PR #92** (delete the dead P4 build workflow) or manual install of the 3 workflow files. Do not retry the saved GitHub login. | H20, C07 CI half |
| D-7 | **Latch authority** (ChatGPT boots latched on unknown NVS vs Muse F-02 boots unlatched) + RESUME-refusal mechanism. | Any bench candidate; any merge |
| D-8 | **B-EMG-6 rewording** (continuity/commissioning check stating the residual risk). | Emergency bench phase |
| D-9 | **S3 reflash + bench in phase order** (bundle `2b4c04cc9e3c`; emergency first). | Bench start |
| D-10 | **Review `chatgpt/release-integration-20261208`** (both repos) — merge, ignore, or fold into the Round 2 rebase? Recommended: use as the integration vehicle (see §10). | Integration sequence |
| D-11 | **Confirm the standing 23:48 GMT 7 Dec approval** still covers re-running the host suites, or give fresh plain-words approval (website suites were NOT re-run in this audit). | Website test re-run |
| D-12 | **B-0-2/B-0-3 downgrade** (ChatGPT `c487d22`) — explicit decision, not silent adoption. | H21, bench acceptance scope |
| D-13 | **Node-loss ESTOP threshold (3 aborts)** — confirm or change. | Bench B-EMG-9 vs 3-abort tension |

---

## 9. Compilation status for every firmware target

**Plain statement: no firmware sketch can be compiled in this VM, and no firmware sketch has ever been compiled anywhere in this programme.** `which arduino-cli idf.py platformio` returns nothing; only `g++`, `node`, `python3` are present. Host-test C++ compilation (g++) is test-harness compilation, NOT ESP32 firmware compilation — do not treat the 138/536 PASS counts as compile evidence for any sketch. All FQBNs / library pins below come from the CI workflows on main; they are the exact commands CI uses and the ones to run locally once a toolchain exists. Full detail, including the exact local compile command per target, is in `FIRMWARE_BUILD_READINESS.md`.

| Target | Sketch | Board / FQBN (CI-pinned) | Status |
|---|---|---|---|
| P4 Stage Engine | `firmware/stage-engine-p4/ShowduinoStageEngineP4` | `esp32:esp32:esp32p4:PSRAM=enabled,FlashSize=16M,ChipVariant=postv3` | **NOT compiled.** `.github/workflows/p4-stage-engine-build.yml` is dead (IDF paths); the live P4 job is `active-arduino-builds.yml`. |
| Director S3 (8048S050) | `firmware/director-esp32-8048s050/ShowduinoDirector8048S050` | `esp32:esp32:esp32s3:USBMode=default,CDCOnBoot=default,FlashSize=16M,PSRAM=opi,PartitionScheme=app3M_fat9M_16MB` | **NOT compiled.** LVGL + `lv_conf.h` copy needed. |
| Comms S3 | `firmware/s3-comms-controller/ShowduinoS3CommsController` | `esp32:esp32:esp32s3:USBMode=hwcdc,CDCOnBoot=cdc,FlashSize=8M,PSRAM=opi,PartitionScheme=default_8MB` | **NOT compiled.** |
| Audio Node (A1S) | `firmware/audio-node-esp32-a1s/ShowduinoAudioNode` | `esp32:esp32:esp32:PSRAM=disabled,FlashSize=4M,PartitionScheme=min_spiffs,FlashMode=dio,FlashFreq=40` | **NOT compiled.** MP3 decoder present; WAV-only authoring stands. |
| Pixel Node (C3) | `firmware/c3-pixel-node/ShowduinoC3PixelNode` | `esp32:esp32:esp32c3:CDCOnBoot=cdc,FlashSize=4M` | **NOT compiled.** |
| MOSFET Node (ESP32) | `firmware/mosfet-node-esp32/ShowduinoMosfetNode` | `esp32:esp32:esp32:PSRAM=disabled,FlashSize=4M,PartitionScheme=min_spiffs,FlashMode=dio` | **NOT compiled.** |
| Lamp Node — S3 | `firmware/s3-lamp-node/ShowduinoS3LampNode` | `esp32:esp32:esp32s3:USBMode=default,CDCOnBoot=default,FlashSize=8M,PSRAM=disabled` | **NOT compiled.** FastLED backend via `-DSHOWDUINO_LAMP_USE_FASTLED=<0\|1>`. |
| Lamp Node — C3 | `firmware/c3-lamp-node/ShowduinoC3LampNode` | **No CI FQBN found** (no C3-lamp job in the workflows read) | **NOT compiled; target not pinned in CI.** By-analogy FQBN (`esp32:esp32:esp32c3:CDCOnBoot=cdc,FlashSize=4M`) is **unverified** — confirm against the node's own docs/CI before relying on it. Biggest legacy LED site (26 hits in `LampEffects.cpp`). |
| Emergency Node (C3) | `firmware/c3-emergency-node/ShowduinoC3EmergencyNode` | `esp32:esp32:esp32c3:CDCOnBoot=cdc,FlashSize=4M` | **NOT compiled.** |
| STOMP (performer input, C3 prototype — not a release target) | `firmware/c3-performer-input-node/ShowduinoPerformerInput` (only on `feature/performer-input-node`, NOT on main or the integration branch) | No CI job; BoardConfig proposes C3 pins 4/7/3, OLED SDA 5/SCL 6, RGB 10 — "new, unverified assignments" | **NOT compiled; no code on any integration branch.** V0.2.0 scope unimplemented anywhere. |

**Host-test results (re-run 2026-12-09 under this brief's authorisation, firmware branch `b846e95`):** director `bash tools/director-tests/run_tests.sh` — **exit 0, 138 PASS, 0 FAIL**; production `bash tools/production-tests/run_tests.sh` — **exit 0, 536 PASS lines, 0 failures** (incl. emergency-latch suite 53/0 and 8 M29 boot-count checks). **Website tests NOT re-run** — carried Session 2 results (7/7 commands exit 0 at `618971d`, 2026-12-07 23:54 UTC, node v24.22.1): upload-policy, SHDO v2 round trip, firmware-limits, lamp-authoring, pixel-line, RAM-deploy supplied productions (3-of-4; Time Machine fails only on its 5 ambience clips), export oversize guard (Time Machine canonical 55,816 B refused; first-audio-test 3,757 B downloads). The tree is unchanged since that run, so the carried results still describe that exact tree — but they are **carried, not re-established**.

**FastLED migration:** FastLED is NOT enforced. `ShowduinoLedStrip.h:9-11`: "Legacy remains the default", `SHOWDUINO_LED_USE_FASTLED` defaults to 0. 17 legacy sites on HEAD (16 files reference `Adafruit_NeoPixel`). Staged plan: (1) C3 Lamp first (biggest site; flame timing bench-check); (2) C3 Pixel + MOSFET identifiers; (3) Audio Node show/status pixels; (4) **do not touch** emergency pixels without a dedicated validation pass; (5) Executor Mega stays on NeoPixel. **Do NOT flip the default** while C3 Lamp / C3 Pixel / Audio Node still include Adafruit_NeoPixel directly.

---

## 10. Recommended integration sequence (exact)

Do not merge, push or change anything on GitHub until Toby approves each step. Full rationale in `BRANCH_INTEGRATION_REGISTER.md` §5.

1. **Merge `docs/gpio25-wiring-2026-12-08` to main (firmware).** Docs-only, merge-ready, based on current main. Closes the safety-critical `docs/comms-ota.md:108` error.
2. **Settle PR #98/#99 status via authed `gh`** (`gh pr view 98 --json state,mergedAt,baseRefName`, same for 99). Do not record either as merged until `gh` confirms.
3. **Toby decisions (blocking):** latch policy (C-1), RESUME mechanism (C-2), cue cap (D-1), Time Machine export (D-2), B-0-2/B-0-3 downgrade (C-3), B-EMG-6 rewording (D-8).
4. **Choose one vehicle per repo and port the other's unique work onto it:**
   - **Website: ChatGPT's `release-integration` is the better vehicle** (based on current main, 0 behind; HIGHs + #102 + #103 + wire-byte fix + L12). Port Muse's `582914c` (M14 `<=63`) and the `exportCurrentProject` oversize guard onto it. Resolve the H13 comment against the chosen firmware vehicle.
   - **Firmware: ChatGPT's `release-integration` as the base** (current main, #97 integrated, H13 firmware half, OTA disable, bench packaging) **+ port Muse's F-02/F-03 (adapted to the chosen latch policy), M09 recording, WS2 engine layer and the WS6 bundle decision onto it.** A real integration task, not a fast-forward. Do NOT merge both latch implementations.
5. **Round 2 rebase onto the chosen vehicle:** `showduino_cue_dedup.h`, `showduino_cue_policy.h`, `showduino_show_clock.h` (from `muse/round2-integration-firmware` @ `dd53caa`), `showduino_node_reconcile.h` (from `muse/round3-m08-firmware` @ `ef1cbf2`), `compileAmbience`, WS4, WS5, M30/M34/L02. **Reject the WS1 NC-loop change.** Flip the #103 `ok === false` assertion only at this point.
6. **Host-test re-runs on the merged tree** (firmware director/production; website 7 commands). Fix failures; do not proceed with red suites.
7. **Compile all 9 targets** with the exact commands in `FIRMWARE_BUILD_READINESS.md`. Fix compile errors; record commit, FQBN, core/lib versions, binary hash per target.
8. **Build the bench candidate:** run `tools/release/build_bench_candidate.py` (or WS6 bundle regen) → USB bench packages; S3 reflash with bundle `2b4c04cc9e3c` (or the regenerated equivalent); confirm via `GET /api/comms`.
9. **Bench in phase order** per `FINAL_HARDWARE_TEST_PLAN.md` (Phase 0 smoke → Phase 1 emergency → Phase 2 cue/audio/lighting → Phase 3 repeatability → Phase 4 integrated show → Phase 5 S3/Studio + OTA). No live-output performance until the emergency phase is bench-verified.
10. **Merge to main in sequence only after green checks + Toby's approval at each step.** Close #97/#98/#102/#103 as superseded as appropriate once the integrations land. **Do not merge either `release-integration` branch into main until its PR exists and its checks are green** — the bench-packaging workflow only runs on a PR from that branch.

---

## 11. Recommended flashing sequence (exact)

Record per-device firmware versions before and after every step. Flash only the chosen integration candidate (never main). A test with no log entry is not a pass.

1. **Comms S3 first** — so the transport bridge is known-good before anything else talks through it. Record the `FW:`/version reply.
2. **P4 Stage Engine second** — the authoritative engine and the emergency latch. Record the `FW:` build stamp.
3. **Director S3 third.** Record the version.
4. **Nodes, Emergency first** — so the safety line is live before any output node is energised: Emergency Node (C3), then Audio Node (A1S), Pixel Node (C3), MOSFET Node, Lamp Node. Record the version per node.
5. **S3 Studio bundle last** — flash bundle `2b4c04cc9e3c` (or the regenerated equivalent from the merged tree); confirm via `GET /api/comms` (`webuiBuild` must match the bundle actually flashed).
6. **Full version audit before any show is loaded:** `FW:` reply per device + `GET /api/comms`, all recorded in the bench log with the git commit per device. If any device reports an unexpected version, stop — do not load a show.
7. **Then bench in phase order** (Phase 0 smoke first). Emergency verification before any live-output performance.

---

## 12. Estimated remaining development effort (with assumptions)

| Block | Development (focused days) | Bench / Toby time |
|---|---|---|
| Decisions D-1–D-13 (Toby) | — | 0.5–1 day elapsed (prompt answers assumed) |
| Integration vehicle choice + porting | 3–5 | — |
| Round 2 rebase | 3–5 | — |
| WS2 wiring | 1–2 | — |
| WS3/M08 code | 2–3 | — |
| WS4 cue policy, V1 scope | 2–3 | — |
| WS5 validator, V1 scope | 2–3 | — |
| compileAmbience + 4-of-4 | 1–2 | — |
| First compile of all 9 targets + fixes | 2–4 | — |
| S3 reflash, docs, workflows, small gaps | 3–4 | — |
| **Development subtotal** | **19–31 focused days** | — |
| Bench phases 0–4 incl. emergency, repeatability, integrated show, re-tests | — | **8–12 days** of bench sessions (elapsed 2–3 weeks around Toby's availability) |
| **Total** | **19–31 dev days + 8–12 bench days** | **Elapsed 6–8 weeks from a standing start** |

**Assumptions:** (a) Toby's decisions arrive within days, not weeks — every week of decision delay pushes the date by a week; (b) the ChatGPT vehicle is chosen (if the Muse vehicle is chosen instead, add 2–3 days to re-apply the #97 layer and H13 firmware half); (c) the Round 2 rebase does not uncover a structural incompatibility requiring a redesign (if it does, add 1–2 weeks); (d) first-compile errors are ordinary (missing includes, FQBN issues) not architectural; (e) Toby can give 2–3 bench sessions per week; (f) M21 files arrive promptly — if they do not, Time Machine verification slips but V1 can still ship verified against the other three supplied productions; (g) no new features are added during this period. **Not included:** P2/P3 work, STOMP V0.2.0, FastLED migration beyond steps 1–2, Echo Immersive production work, or any public-performance preparation (venue risk assessment, site-specific safety sign-off).

---

## 13. Recommended scope for Showduino V1

**V1 is a reliable system capable of deploying, running, stopping, resetting and repeatedly performing a complete authored show.** Full scope and gates in `SHOWDUINO_V1_RELEASE_GATES.md`.

**In scope:** deploy (persist to SD + RAM timeline), run, stop, reset, repeat a complete authored show — verified against at least the three supplied productions that RAM-deploy today, and Time Machine once M21 lands and the export decision is made; WAV-only authoring; 512-cue cap (pending D-1); emergency system as on the chosen branch (momentary-NO GPIO25, NVS persistent latch, two-stage Director clear, RESUME refused, new START required, emergency lighting independent of playback/audio); Studio authoring + deploy + persist, embedded Studio WebUI on the S3; P4 ambience vs Audio Node foreground SFX routing; WS4 at V1 minimum scope (carried class: emergency signage never decorative; author upgrades preserved); WS5 at V1 minimum scope (deploy-path validation V01–V07); OTA remote apply **disabled** for V1 (USB-only flashing); FastLED staged migration started (C3 Lamp first), default NOT flipped.

**Out of scope (do not let these delay V1):** STOMP V0.2.0 (no code anywhere); 2048-cue support (pending D-1; post-V1); MP3 playback verification (WAV-only stands); full six-path WS5 integration (beyond the deploy-path floor); FastLED default flip and full migration; Ogg/FLAC, track numbers, DMX/relay (refused by design), Executor Mega; M06 (OPTIONAL).

**V1 is declared only when gates G1–G10 (`SHOWDUINO_V1_RELEASE_GATES.md`) are all met, each with its named evidence.** No gate may be skipped. G5 (emergency) must pass before any live-output performance.

---

## 14. P0 list (safety / functional blockers)

1. **Latch authority undecided** (D-7) — two conflicting implementations; three exist in total (F-02/F-03, ChatGPT record-based, superseded WS1 NC). Nothing merges or benches until one is chosen.
2. **Nothing compiled, nothing flashed** — no toolchain in this VM; no sketch ever compiled anywhere; no binaries exist.
3. **Cut wire does not fail safe** (GPIO25 momentary NO) — residual risk; commissioning controls + B-EMG-6 rewording required; no live-output performance until the emergency phase is bench-verified.
4. **Main still runs the old emergency rules** (RAM latch, RESUME possible) — must not flash main for any show.
5. **OTA unsafe on untrusted networks** (unverified TLS, no manifest auth, no signed manifest) — remote apply disabled for the bench candidate.
6. **M21 blocked** (11 real Time Machine audio files missing) — blocks Time Machine verification.
7. **H13 firmware half** on the Muse vehicle (RAM deploy of MOSFET/ESTOP/lamp shows refused) — resolved by the vehicle choice.
8. **Cue-cap decision** (512 vs 2048) unmade.
9. **WS1 NC-loop code must never be applied** (trap in `muse/round3-emergency-firmware` @ `cdd4c1a` — flashing it would sit the rig in permanent emergency).
10. **No bench evidence at all; 31 Oct 2026 safety-gate FAIL unresolved by signed re-test.**
11. **STOMP V0.1.0 provenance missing** — treat as unverified; B-STOMP-1 is a first verification.
12. **FastLED not enforced** (default still NeoPixel; 17 legacy sites) — P1, staged, not a bench blocker; do not bulk-migrate.

---

## 15. Deliverables in this audit

| # | File | Contents |
|---|---|---|
| 1 | `FINAL_CROSS_REPOSITORY_AUDIT_2026-12-09.md` | This report — executive summary, counts, verdicts, sequences, effort, V1 scope. |
| 2 | `AUDIT_TRACKER_RECONCILED.md` | The 77 items under the new 10-way classifications, each with evidence. |
| 3 | `BRANCH_INTEGRATION_REGISTER.md` | Branch inventory (both repos), PR status, workflow/CI state, conflicts, integration sequence. |
| 4 | `FIRMWARE_BUILD_READINESS.md` | Per-target compile status, toolchain setup, exact commands, blockers. |
| 5 | `REMAINING_DEVELOPMENT_TASKS.md` | P0–P3 task list, decisions, FastLED staged plan, effort estimate. |
| 6 | `FINAL_HARDWARE_TEST_PLAN.md` | Phased bench plan, corrected checklist items, hardware evidence register, flashing sequence. |
| 7 | `SHOWDUINO_V1_RELEASE_GATES.md` | V1 scope, gates G1–G10, what must never be claimed, gate order. |
| 8 | `CHATGPT_MUSE_RECONCILIATION.md` | What ChatGPT completed that Muse missed, conflicts C-1–C-10, vehicle choice, errors found. |

Working papers (auditor notes, not deliverables): `working/firmware.md`, `working/website-studio.md`, `working/chatgpt-branches.md`, `working/emergency-hardware-docs.md`.

## 16. Sources

- `~/workspace/showduino-dev/final-audit-2026-12-09/working/` (four auditor working files)
- `~/workspace/showduino-dev/AUDIT_REFRESH_2026-12-09.md` (morning refresh, incl. §1 limits)
- `~/workspace/showduino-dev/handover-docs/AUDIT_TRACKER.md`, `NEXT_ACTIONS.md`, `BENCH_TEST_CHECKLIST.md`, `INTEGRATION_REGISTER.md`, `RELEASE_READINESS.md`, `SESSION_2_IMPLEMENTATION_REPORT_2026-12-08.md`
- `~/workspace/showduino-dev/IMPLEMENTATION_FIRMWARE_2026-12-07.md`, `IMPLEMENTATION_STUDIO_2026-12-07.md`
- `~/workspace/showduino-review/AUDIT_RECONCILIATION_2026-12-07.md`, `SHDO_AUDIT.md`, `HANDOVER.md`, `BENCH_CHECKLIST.md`, `ROUND2_REPORT.md`, `HIGHS_FIX_REPORT.md`
- `~/workspace/showduino-review/round3/reports/docs-audit.md`, `audio-inventory.md`, `ws-emergency.md`, `ws-h24.md`
- `~/workspace/showduino-website-review/fixes/APPLY_REPORT.md`
- Clones `~/workspace/showduino-dev/new_showduino` (main `3f17752`, branch `b846e95`) and `~/workspace/showduino-dev/showduino.com` (main `06820c8`, branch `618971d`); public GitHub PR pages fetched 2026-12-09; `git ls-remote` (both repos, 2026-12-09)
- Host-test re-run 2026-12-09 (firmware, branch `b846e95`): director 138 PASS, production 536 PASS, exit 0. Website suites carried from Session 2 (7/7, 2026-12-07 23:54 UTC) — NOT re-run.

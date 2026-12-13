# Showduino — Release readiness (February 2027)

> **10 December 2026 evidence update:** This document retains its historical 7–8 December snapshot and item-level findings. The three firmware build failures are superseded by verified passing CI; firmware PR #101 is merged and ten USB packages exist. See [verified build and bench readiness](BUILD_AND_BENCH_READINESS_2026-12-10.md) for exact commits, package provenance, current Studio status and remaining gates. Do not infer physical acceptance or closure of all audit items.

**Date:** 2026-12-07 · **Prepared by:** handover-documentation subagent, coordinator session `bff84f5f`
**Assessment basis:** evidence only — the audit reconciliation, the integration register, and the firmware/Studio implementation reviews of 2026-12-07. Code written is not verification. Host-test claims are worker-reported until re-run on the integration branch. No bench test has passed anywhere.
**Verdict: NOT READY for a live show, and NOT READY for February 2027 as things stand.** What must change is listed in §4.

## 1. What is verified (evidence-backed)

- **Current mains identified and read:** firmware main `c0c2ddff` (7 Dec 2026), website main `06820c8f` (3 Dec 2026) — verified live via the GitHub connector and by reading fresh clones.
- **Open PRs and their CI state verified live:** firmware #97 (16/17 — `host-checks` FAILED), #98 (green), #99 (docs-only); website #101 (8/8), #102 (4/4), #103 (8/8). All open drafts, all authored by `sumkindafreak`.
- **Emergency path present in main** (read, not bench): GPIO25 input, press-latches/release-never-clears, two-stage Director clear, emergency pixels before audio, all-node fan-out, START/LOAD/PAUSE/RESUME refused while emergency active, STOP always works. MOSFET fail-safe C02 in main.
- **Indexed timeline transfer in main** (read, not bench): session IDs, hash chain, duplicate re-ACK, count+hash completion — makes in-flight duplication an implausible explanation for SUS-01.
- **M05 fixed in main** (read): `handleTlBegin` refuses while RUNNING/PAUSED/EMERGENCY_STOP; `handleLoadName` resets outputs.
- **ChatGPT's four PRs verified as genuine** (not taken on trust): #98 repairs #97's one failing check; #102 wires the 3 Studio suites into existing CI; #103 fixes a real binding gap (verified against website main); #99's register mostly checks out, with corrections recorded.
- **Studio architecture verified on website main:** core modules present; the #103 gap and the `ok === false` assertion sequencing determined from the code; the Time Machine byte accounting corrected (pre-existing `toShdo` materialisation, not `cueClass` alone).
- **Fix markers spot-checked on later local branches** (not item-by-item verification): `FRESH_GRANT`, `NODE_NOT_READY`, `resetOutputs`, `haveState`, mandatory-safety check, `showduino_cue_dedup.h`, bundle `caf96e6b4016`, `TIMELINE_MAX_CUES = 512`, `compileLamp`, `tools/shdo-validator/`.

## 2. What is NOT verified (the gap)

- **0 of 77 audit items VERIFIED FIXED** against the checked clone (`repo/` @ `94af311`, stale 2026-11-30): 76 UNRESOLVED / 1 BLOCKED (M21). The gap is clone staleness, but the consequence is the same: no item has been verified on the integration candidate, because the candidate does not exist yet as a single branch.
- **74 items recorded FIXED after Round 2 rest on branch claims + host tests only** — on branches that have never been merged, rebased onto current main, or bench-tested. The spot checks in §1 are not item-by-item verification.
- **No bench test has ever passed.** Every B-EMG, B-CUE, B-AUD, B-LGT, B-REP and B-S3 item is NOT YET RUN. The existing bench checklist is entirely unticked.
- **PR #97 is not green** (16/17; `host-checks` FAILED 4 Dec). PR #101's 3 new tests are not wired into CI until #102 lands.
- **No CI proof the P4 sketch compiles** on any integration branch: the 3 firmware workflow files are still missing from main (403-blocked), and the P4 build workflow on main is dead (wrong paths).
- **Round 3 is unintegrated:** 5 workstreams on separate local branches, WS4/WS5 cancelled incomplete, no `ROUND3_REPORT.md`, no release candidate manifest, no February release gate, tracker and bench checklist NOT updated by Round 3.
- **WS3 M08 node-side replies uncompiled** (no Arduino toolchain in the VM); WS2 audio resume code-verified only; WS1 latch/NC-loop code-only, no bench.
- **S3 device has neither bundle** (`caf96e6b4016` Round 2 nor `7b7a9c1e5512` WS6) — reflash outstanding.
- **M21 blocked** on Toby's 11 real Time Machine audio files (or measured lengths). Nothing fabricated; durations in the draft audio inventory are authored values only, except `test.wav` (4.000 s) and `bench_sync.wav` (4.000 s) measured from repo copies.
- **WS7 docs audit:** 16 contradictions/gaps (3 HIGH, 8 MEDIUM, 5 LOW) — findings only, no repo docs edited.
- **"49 commits ahead" (PR #99)** unverified-but-plausible; PR #102's "log confirms all three suites executed" not re-verified; PR #97's true file/commit totals not established (30-result pagination cap).

## 3. Blockers (each must be resolved before a February release can be declared)

| # | Blocker | Evidence | Owner / next step |
|---|---|---|---|
| B1 | **Emergency latch rules not in force in main** — F-02 (no NVS persistence) and F-03 (RESUME still possible after emergency) are inviolable-rule breaches in main `c0c2ddff`; F-01 (NC loop) is local-only. | `ShowduinoStageEngineP4.ino:98`; `ShowRuntimeOwner.h:419-445,506-525`; `BoardConfig.h:142-165` | Port WS1 verbatim per the integration sequence (step 6, WS1 first); bench B-EMG-NC-2 **before any WS1 flash**, then B-EMG-1/2/3. |
| B2 | **No bench proof anywhere** — all bench items NOT YET RUN; no bench log exists for SUS-01. | `BENCH_TEST_CHECKLIST.md`; audit reconciliation §0 | Assemble the candidate (register steps 0–10), then bench in phase order — emergency verification before any live-output performance. |
| B3 | **Integration not done** — HIGHs PRs unmerged, Round 2 un-rebased, Round 3 unintegrated, WS4/WS5 unfinished, two registers unreconciled. | `INTEGRATION_REGISTER.md` §§2, 4 | Follow the 11-step sequence; do not merge anything yet; each step re-runs the affected suites. |
| B4 | **CI / compile proof missing** — 3 firmware workflow files missing (403); PR #97 not green; no P4 compile proof on any integration branch. | Workflow blobs on main (`58aeee1c`, `3b3a7fc0`, `5f2884a5`); #97 check runs 16/17 | Install the 3 manual workflow files via github.com (register step 1) or take the PR #92 alternative decision; merge #98 into #97's branch; re-run to 17/17. |
| B5 | **M21 blocked** — 11 real Time Machine audio files (or measured lengths) missing; blocks B-REP-5/B-REP-6 and bench verification of Time Machine. | `AUDIT_TRACKER.md` M21; `round3/reports/audio-inventory.md` | Toby supplies the files or measured lengths. Nothing fabricated. |
| B6 | **Time Machine export exceeds the persist limit** — Studio Export file 69,403 B vs 48 KiB limit; plain-compact 45,920 B fits, but the Export-button path is the one users hit. | `KNOWN_ISSUES.md` §3; Studio review §5 | Coordinator/Toby decision: slim `toShdo` (omit display-only duplicated action fields; keep `cueClass`) vs persist-via-compact / RAM-only, plus the export-refuses-oversize guard. |
| B7 | **S3 not reflashed** — device has neither bundle. | `CURRENT_SYSTEM_STATE.md` §6 | Reflash + confirm via `GET /api/comms` (B-S3-1). |
| B8 | **M08 incomplete** — node-side replies uncompiled; no bench reconnect test. | WS3 report; `KNOWN_ISSUES.md` §7 | Compile node-side code with a real Arduino toolchain; bench B-M08-1. Do not claim M08 fixed before then. |
| B9 | **WS4/WS5 unfinished** — cue-policy consistency and validator integration into all six Studio paths. No reports; partial uncommitted work only. | `INTEGRATION_REGISTER.md` items 15–16 | Finish them (register step 8) or take an explicit founder/coordinator decision to defer them, recorded. |
| B10 | **OTA unsafe for live use** — apply-gate is a stub, updates not blocked during shows/emergencies in code, no auth, TLS unverified (`setInsecure`), no signed manifest. | `KNOWN_ISSUES.md` §5 (G-OTA-1–G-OTA-6) | Wire the gate into `CommsOta` (refuse + log); pin fingerprint / proper CA verification before any OTA over untrusted networks. Do not use Comms OTA live until fixed (B-OTA-1). |
| B11 | **FastLED not in force** — legacy NeoPixel is still the default; 17 Adafruit sites in main. | `ShowduinoLedStrip.h:9-11`; inventory in `KNOWN_ISSUES.md` §4 | Staged per-component migration with compile + bench checks; do not flip the default while C3 Lamp / C3 Pixel / Audio Node still include Adafruit directly. |
| B12 | **SUS-01 unsettled** — 336-vs-346, no bench log. | `AUDIT_TRACKER.md` SUS-01 | Bench log B-CUE-1 (Director `sent` + show-file hash, P4 ACK count+hash, SD hashes). |

## 4. What must change (in order)

1. **Toby's plain-words approval** to run git/test/build actions inside cloned repo content (currently blocked by a runtime execution-risk check) — see `NEXT_ACTIONS.md`. Without it, work stays read-only analysis + GitHub-connector API writes.
2. **Install the 3 manual firmware workflow files** via github.com (or the PR #92 decision) — register step 1. This is the precondition for compile proof.
3. **Merge #98 → #97 and #102 + #103 → #101; get #97 to 17/17 and #101's suites wired** — register steps 2–3.
4. **Merge the HIGHs PRs into main** (only after steps 1–3 are green; both drafts marked ready for review first) — register step 4.
5. **Rebase Round 2 onto the new mains** — regenerate the bundle (never merge `WebAssets.generated.h`); flip #103's `ok === false` assertion only now; confirm #102's RAM-deploy test asserts 4-of-4 — register step 5.
6. **Integrate Round 3 firmware one branch at a time, suites after each: WS1 → WS2 → WS3 → WS6 firmware** — register step 6. WS1 preserved verbatim; bench-gate B-EMG-NC-2 before flashing WS1.
7. **Integrate WS6 website; finish WS4/WS5 or record a deferral; reconcile the two registers into one** — register steps 7–9.
8. **Assemble the release candidate** (manifest for all 8 targets, restructured 12-phase bench checklist, final audio inventory) — register step 10.
9. **Bench in phase order** — emergency verification before any live-output performance; M21 files in hand; S3 reflashed and confirmed. Only then can a February readiness verdict change.
10. **STOMP V0.2.0 stays out of the release candidate** until host-tested and bench-tested on its own; it must not gate February readiness. STOMP V0.1.0 to be re-verified on the bench (B-STOMP-1).

## 5. What "ready" would look like

- One integration candidate branch, CI green (including the P4 build and the drift check), all host suites re-run and passing on that branch.
- All 77 audit items re-verified item-by-item on that branch (not on the stale clone), with bench evidence for the safety-critical ones.
- Every B-EMG test passed and logged; B-CUE-2/4, B-AUD-1, B-REP-5/6 passed; S3 reflashed and confirmed; M21 files in hand with measured lengths.
- A release candidate manifest for all 8 targets, and a February release gate recorded by Toby.
- Until then: **NOT READY. No live audience show.**

## 6. Risks if the February date slips

The May 2027 public production (The Last Broadcast, The Bush Hotel, provisional opening) depends on Showduino being finished and verified; the venue agreement is verbal only, written arrangements outstanding, and the current independent operator is unknown. Showduino is the top risk (R-01) in the Echo Immersive Sprint 1 workspace. A February slip compresses the prove-the-experience phase (Phase 2, 2027) directly. That is a founder decision (D-01 Showduino route, D-03 venue, D-04 ticket price / break-even), not a technical call — see `NEXT_ACTIONS.md`.

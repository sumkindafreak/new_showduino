# Showduino — V1 release gates

**Date:** 2026-12-09 · **Audit:** Final cross-repository reconciliation & release-readiness audit (Toby's brief, 9 Dec 2026, target Feb 2027)
**Baseline:** 1.0.0-rc.1, bench commissioning, not a certified production release.
**Purpose:** the exact conditions under which Showduino V1 may be declared ready — and what must never be claimed before they are met.

## 0. V1 scope (recommended)

**V1 is a reliable system capable of deploying, running, stopping, resetting and repeatedly performing a complete authored show.** Nothing more, nothing less.

**In scope for V1:**
- Deploy (persist to SD + RAM timeline), run, stop, reset, repeat a complete authored show — verified against at least the three supplied productions that RAM-deploy today (first-audio-test, all-nodes, audio-dual-pixel-bench) and, once M21 lands and the export decision is made, Time Machine.
- WAV-only production authoring (until MP3 is physically verified).
- 512-cue cap (pending D-1; recommendation: adopt 512 for V1).
- Emergency system as implemented on the chosen integration branch: momentary-NO GPIO25, NVS persistent latch, two-stage Director clear, RESUME refused after emergency, new START required, emergency lighting independent of playback/audio.
- Studio authoring + deploy + persist, embedded Studio WebUI on the S3 (reflashed bundle), P4 ambience vs Audio Node foreground SFX routing.
- WS4 cue policy at V1 minimum scope: carried class (emergency signage never decorative; author upgrades preserved) enforced at compile/deploy.
- WS5 validator at V1 minimum scope: deploy-path validation (V01–V07) on website + S3.
- OTA remote apply **disabled** for V1 (USB-only flashing); entry gate retained as defence in depth.
- FastLED staged migration started (C3 Lamp first); the NeoPixel default is NOT flipped for V1.

**Out of scope for V1 (do not let these delay it):**
- STOMP V0.2.0 (no code anywhere; prototype only on PR #83). STOMP V0.1.0 is unverified until B-STOMP-1 runs; if STOMP is used in any show, B-STOMP-1 must pass first.
- 2048-cue support (pending D-1; post-V1).
- MP3 playback verification (WAV-only stands; bench B-AUD-3/5 is P2).
- Full six-path WS5 validator integration (beyond the deploy-path floor).
- FastLED default flip and full migration (staged; emergency pixels untouched without a dedicated validation pass).
- Ogg/FLAC, track numbers, DMX/relay (refused by design), Executor Mega.
- M06 (`snprintf` — OPTIONAL, residual risk negligible).

## 1. Release gates — all must pass

| Gate | Criterion (exact) | Evidence required | Status today |
|---|---|---|---|
| **G1 — Integration vehicle chosen** | One firmware vehicle and one website vehicle chosen by Toby; the other's unique work ported onto it; latch authority decided (D-7); no branch contains two latch implementations. | Written decision (D-7, D-10) + merged tree HEAD recorded. | **OPEN** — two parallel integrations per repo; latch conflict C-1/C-2 undecided. |
| **G2 — Host tests green on the merged tree** | Firmware: `bash tools/director-tests/run_tests.sh` (138 PASS) and `bash tools/production-tests/run_tests.sh` (536 PASS), exit 0. Website: all 7 Studio commands exit 0 (see `FINAL_HARDWARE_TEST_PLAN.md` §0). No carried results accepted. | Test logs with commit, date, exit codes. | **OPEN** — firmware suites re-run 2026-12-09 on `b846e95` (138/536 PASS); website suites NOT re-run (carried Session 2); no run on any merged tree. |
| **G3 — Every target compiles** | All 9 targets compile with arduino-cli (esp32 core 3.3.12) using the exact commands in `FIRMWARE_BUILD_READINESS.md`; C3 Lamp FQBN confirmed against the node's own docs/CI. Binary hash recorded per target per commit. | Compile logs + binary hashes. | **OPEN** — no sketch has ever been compiled anywhere; no toolchain in this VM. |
| **G4 — Bench candidate built** | USB bench packages built (via `tools/release/build_bench_candidate.py` or the WS6 route) with SHA-256 manifest; S3 bundle regenerated from the merged tree; S3 reflashed and confirmed via `GET /api/comms` (`webuiBuild`). | Manifest + `GET /api/comms` output. | **OPEN** — bundle `2b4c04cc9e3c` generated, unmerged; device runs an older bundle; packaging script never executed. |
| **G5 — Emergency phase bench-verified** | All B-EMG passing (incl. reworded B-EMG-6 and B-EMG-NO-2), B-EMG-LATCH-1–6, B-EMG-LIGHT-1, B-EMG-STORE-1. Cut-wire residual risk recorded, not hidden. | Signed bench log entries with `FW:` stamp + commit per device. | **OPEN** — zero bench tests passed anywhere; 31 Oct 2026 safety-gate FAIL has no signed re-test. |
| **G6 — Cue/audio/lighting bench-verified** | B-CUE-1 (336-vs-346 settled by log, not code), B-CUE-2/4, B-AUD-1 (Audio Node SD contents confirmed), B-LGT-8 (M29 counts 1–9 honoured), B-LGT-9 (SUS-12 timing). | Signed bench log entries. | **OPEN** |
| **G7 — Repeatability bench-verified** | Same show run twice back-to-back and 3× with interruptions (B-REP-1/2/3/7); no stale LOOP audio, held pixels or latched MOSFET state across runs; M09 dedup behaviour observed. | Signed bench log entries. | **OPEN** — no production has a logged second run. |
| **G8 — Integrated show test passed** | A complete LOAD → START → COMPLETE run of a supplied production on the integrated candidate, with per-device `FW:` stamps, cue-by-cue record, and A/V sync observation (B-CUE-5, B-AUD-3). Time Machine only after M21 + export decision (D-2/D-3); B-REP-5/6. | Signed bench log entries. | **OPEN** |
| **G9 — Documentation corrected** | `docs/gpio25-wiring-2026-12-08` merged; `Showduino_Manual.docx` removed/archived; bench checklist corrected (B-EMG-NC-2, B-EMG-6, B-OTA-1, B-S3-1); branch-dependent emergency docs marked with branch/main status. | Merged docs + checklist diff. | **OPEN** — docs branch exists, unmerged; manual still at website root; checklist still stale in three safety places. |
| **G10 — GitHub state clean** | PR #98/#99 status settled via authed `gh`; integration PRs exist with green checks; merges done only with Toby's approval at each step; no merge with failing checks (do not repeat the 2 Dec pattern). | `gh` output + PR check rollups. | **OPEN** — #98/#99 "Merged" page text unconfirmed; #101/#102/#103 open drafts; no PR exists for either `release-integration` branch. |

**V1 is declared only when G1–G10 are all met.** A gate is met only by the evidence in its "Evidence required" column. Host-test counts, compile logs and bench entries must name the commit and the device; a test with no log entry is not a pass.

## 2. What must NEVER be claimed before the gates pass

- Never claim Showduino is "bench-verified", "hardware-verified", or "ready for a live show" — 0 items are VERIFIED FIXED; no bench test has ever passed.
- Never present host-test compilation (g++/node) as ESP32 firmware compilation. The 138/536 PASS counts are test-harness results, not firmware compile evidence.
- Never claim STOMP V0.1.0 is bench-verified — no dated record, revision or log exists; B-STOMP-1 is a first verification.
- Never claim the 31 Oct 2026 emergency failure is "fixed" — the 2 Nov owner report supersedes it as the latest observation, not as acceptance; F-02/F-03 (Dec 2026) are unflashed code, a different thing from the 2 Nov fix.
- Never claim the cut wire fails safe — on the confirmed momentary-NO wiring it floats HIGH = healthy. The B-EMG-6 rewording is legitimate only because the criterion itself is false for the installed wiring; the rewording must state the residual risk.
- Never claim OTA is safe — the Comms entry gate works, but TLS is unverified, there is no manifest authentication and no signed manifest. Remote apply stays disabled for V1.
- Never claim "PR #98/#99 merged" — page text says "Merged", bodies say Draft/"no merge", head branches still exist. Treat as NOT merged until authed `gh` confirms.
- Never cite firmware "PR #101" — that number is the website HIGHs PR; the firmware `release-integration` branch's PR number (if one exists) is unknown.
- Never claim the Round 2 rebase is done, WS4/WS5 are complete, or `compileAmbience` exists — none of them is true on any integration branch.
- Never downgrade or rewrite a safety acceptance criterion merely to make a test pass.
- Software emergency handling is not safety certification and does not replace independent, appropriately rated hardware safety systems or a site-specific risk assessment.

## 3. Gate order (dependencies)

```
G1 (vehicle + latch decision)
 └─► G2 (host tests on merged tree) ──► G3 (compile all targets)
      └─► G4 (bench candidate + S3 reflash)
           └─► G5 (emergency bench) ──► G6 (cue/audio/lighting bench)
                └─► G7 (repeatability) ──► G8 (integrated show)
G9 (docs) runs in parallel from G1; must complete before G8.
G10 (GitHub clean) runs in parallel; merges only after G2/G3 green + Toby approval.
```

No gate may be skipped. G5 (emergency) must pass before any live-output performance, including bench performances with hazardous loads — isolated low-power outputs only until G5 passes.

## 4. V1 release checklist (to be ticked only with evidence)

- [ ] G1 — vehicle + latch decision recorded (D-7, D-10)
- [ ] G2 — host suites green on merged tree (firmware 138/536; website 7/7)
- [ ] G3 — all 9 targets compile; binary hashes recorded
- [ ] G4 — bench candidate built; S3 reflashed; `GET /api/comms` confirms `webuiBuild`
- [ ] G5 — emergency bench phase passed (B-EMG, B-EMG-LATCH, B-EMG-LIGHT-1, B-EMG-STORE-1, reworded B-EMG-6)
- [ ] G6 — cue/audio/lighting bench passed (B-CUE-1/2/4, B-AUD-1, B-LGT-8/9)
- [ ] G7 — repeatability bench passed (B-REP-1/2/3/7)
- [ ] G8 — integrated show test passed (LOAD → START → COMPLETE, signed log)
- [ ] G9 — docs corrected (GPIO25 fix merged; manual archived; checklist corrected)
- [ ] G10 — GitHub clean (#98/#99 settled; integration PRs green; merges approved)
- [ ] M21 in hand OR Time Machine explicitly deferred from V1 verification (other three productions verified instead)
- [ ] D-1 cue cap decided and implemented (recommendation: 512 for V1)
- [ ] D-2 Time Machine export route decided (or Time Machine deferred from V1)
- [ ] OTA remote apply disabled on the bench candidate (`OTA_DISABLED_BENCH_USB_ONLY` or equivalent)
- [ ] No live-output public performance is scheduled before G5–G8 pass

## 5. What happens after V1

- **V1.1 (next):** FastLED staged migration steps 1–2 (C3 Lamp, C3 Pixel + MOSFET identifiers); full six-path WS5 validator integration; P2 items in `REMAINING_DEVELOPMENT_TASKS.md` §4.
- **Later:** 2048-cue support (if D-1 goes that way), STOMP V0.2.0 (host-tested and bench-tested on its own), MP3 verification, FastLED default flip + emergency-pixel validation pass, full OTA security (TLS verification, manifest auth, signed manifest) before any re-enable of remote apply.
- **Never:** tag v1.0.0 from the 11 Sep 2026 physical-acceptance record (it explicitly says "Do not tag v1.0.0 from this record" and found no attached hardware).

## 6. Sources

- `AUDIT_TRACKER_RECONCILED.md` (77-item reconciled classifications)
- `BRANCH_INTEGRATION_REGISTER.md` (§5 integration sequence)
- `FIRMWARE_BUILD_READINESS.md` (compile gates)
- `FINAL_HARDWARE_TEST_PLAN.md` (bench gates)
- `CHATGPT_MUSE_RECONCILIATION.md` (vehicle choice, latch conflicts)
- `~/workspace/showduino-dev/handover-docs/RELEASE_READINESS.md`, `INTEGRATION_REGISTER.md`
- `~/workspace/showduino-dev/AUDIT_REFRESH_2026-12-09.md` (§6 release gate)

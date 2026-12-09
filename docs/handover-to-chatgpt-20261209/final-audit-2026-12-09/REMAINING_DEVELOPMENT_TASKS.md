# Showduino — Remaining development tasks

**Date:** 2026-12-09 · **Audit:** Final cross-repository reconciliation & release-readiness audit (Toby's brief, 9 Dec 2026, target Feb 2027)
**Basis:** `AUDIT_TRACKER_RECONCILED.md` (77 items: 0 verified fixed · 0 compilation-confirmed · 17 host-tests-passed · 7 awaiting compilation · 19 partially implemented · 32 unresolved — coding required · 1 blocked (M21) · 0 superseded · 0 duplicate · 1 optional (M06)).
**Scope rule:** the initial objective is a reliable system capable of deploying, running, stopping, resetting and repeatedly performing a complete authored show. Do not let optional features delay V1. STOMP V0.2.0 is out of V1. FastLED migration is staged, not bulk.

## 0. How to read this list

- **P0** — safety/functional blocker. Nothing ships, benches live, or goes public while a P0 is open.
- **P1** — required for initial release, before Feb 2027.
- **P2** — improvement; do after V1 gates pass, or if it falls out of the rebase for free.
- **P3** — future development; explicitly out of V1.
- Effort figures are **focused working days** for one developer (Muse + Toby's bench time separately), assuming Toby's decisions in §1 arrive promptly. They are estimates with the assumptions in §6, not commitments.

## 1. Decisions needed from Toby (blocking — nothing below P0/P1 can finish without these)

| # | Decision | Items | What is needed | Blocks |
|---|---|---|---|---|
| D-1 | **Cue cap: 512 or 2048?** | H14 | `showduino_shdo.h:33` says 512 (P4 + Studio agree); `showduino_timeline_transfer.h:12` says 2048 (Director). Recommendation: **adopt 512 for V1** (two implementations agree; Director cap lowered to 512) and revisit 2048 post-V1. A 513–2048-cue production passes the Director today and is refused by the P4. | H14, any production >512 cues |
| D-2 | **Time Machine export route** | M21, H21 | Canonical export 55,816 B vs 49,152 B persist limit; plain-compact 45,920 B fits. Slim `toShdo` (bulk is ~276 B/clip × 85 clips of action materialisation, not `cueClass`) vs persist-via-compact / RAM-only. | Time Machine verification |
| D-3 | **Supply the 11 real Time Machine audio files** (M21) | M21 | 11 Audio Node files + `machine.wav` / `whales.wav`, or measured lengths. Nothing fabricated. | B-REP-5/6, any Time Machine verification |
| D-4 | **Extend git/test approval to the Round 3 trees**, or direct WS4/WS5 to be rebased into approved scope first | WS4, WS5, M08 | WS4/WS5 suites live only in `~/workspace/showduino-review/round3/` (read-only under current approval). | WS4, WS5, M08 test runs |
| D-5 | **GitHub merge sequence** | All | Settle #98/#99 status via authed `gh` first; approve the sequence in `BRANCH_INTEGRATION_REGISTER.md` §5 only after green checks and drafts ready. **New:** merge `docs/gpio25-wiring-2026-12-08` first (docs-only, merge-ready). | All merges |
| D-6 | **PR #92 decision** (delete the dead P4 build workflow) or manual install of the 3 workflow files via github.com | H20 | Do not retry the saved GitHub login (rejected twice). | H20, C07 CI half |
| D-7 | **Latch authority** — F-02/F-03 (dev-integration) vs record-based latch (`chatgpt/release-integration-20261208`) vs superseded WS1 NC version (reject) | SUS-02, C-1/C-2 | ChatGPT boots **latched** on erased/absent/unknown NVS; Muse F-02 boots **unlatched** with storeFault set. Different namespaces/keys — landing both would double-persist inconsistently. Pick ONE latch implementation, ONE namespace, ONE unknown-record policy before touching `ShowRuntimeOwner.h`/`.ino`. Also pick ONE RESUME-refusal mechanism (ChatGPT `timeline.Stop()` + `rt.aborted=1` vs Muse `emergencyInvalidatedPerformance`). | Any bench candidate; any merge |
| D-8 | **B-EMG-6 rewording** | B-EMG-6 | Cut-wire test cannot pass as written on momentary wiring — becomes a continuity/commissioning check stating the residual risk (cut wire floats HIGH = healthy, does NOT fail safe). | Emergency bench phase |
| D-9 | **S3 reflash + bench in phase order** | C07, M17 | Bundle `2b4c04cc9e3c`; emergency verification before any live-output performance. | Bench start |
| D-10 | **Review `chatgpt/release-integration-20261208`** (both repos) | All | Merge, ignore, or fold into the Round 2 rebase? Recommended: use as the integration vehicle per `BRANCH_INTEGRATION_REGISTER.md` §5 (website: yes, with small rework; firmware: yes as base, with substantial rework). | Integration sequence |
| D-11 | **Confirm the standing 23:48 GMT 7 Dec approval** still covers re-running the host suites, or give fresh plain-words approval | All | Website suites were NOT re-run in this audit (execution-risk notice); firmware suites WERE re-run 2026-12-09 under the brief's authorisation. | Website test re-run |
| D-12 | **B-0-2/B-0-3 downgrade** (ChatGPT `c487d22`) | H21 | "Time Machine uses onboard ambience, so the current legacy RAM upload intentionally does not support it" — writes off the Round 2 4-of-4 RAM-deploy goal as intentional. Needs an explicit decision, not silent adoption. | H21, bench acceptance scope |
| D-13 | **Node-loss ESTOP threshold (3 aborts)** | H03 | `kNodeLossEstopAfterAborts = 3` is a judgement call; confirm or change. | Bench B-EMG-9 vs 3-abort tension |

## 2. P0 — safety / functional blockers

| # | Task | Items / evidence | Effort |
|---|---|---|---|
| P0-1 | **Decide the latch authority and land ONE latch implementation** (D-7). Port the chosen implementation onto the chosen integration vehicle; delete/reject the other two (WS1 NC version must never be applied — `muse/round3-emergency-firmware` @ `cdd4c1a` contains the NC-loop flip). | SUS-02; `ShowRuntimeOwner.h`, `protocol/showduino_emergency_latch.h` vs `showduino_emergency_latch_record.h` | 1–2 days |
| P0-2 | **Compile every target and produce flashable binaries.** No toolchain exists in this VM; no sketch has ever been compiled anywhere. Install arduino-cli 1.1.1 + esp32 core 3.3.12 (commands in `FIRMWARE_BUILD_READINESS.md`), compile all 9 targets, fix compile errors, record binary hashes. Until this is done there is literally nothing to flash and bench cannot start. | All; `FIRMWARE_BUILD_READINESS.md` | 2–4 days (incl. fixing first-compile errors) |
| P0-3 | **Cut-wire fail-safe gap — commissioning controls + B-EMG-6 rewording** (D-8). Momentary NO + pull-up: a cut wire floats HIGH = healthy, silent failure, no software detection on this pin. Mitigation until/unless an NC-loop rewire: pre-show E-stop press-test + continuity/connector inspection recorded in the bench log for every run; add a Director pre-show self-test prompt ("press E-stop, confirm latch, clear"). Do NOT present the reworded check as fail-safe proof. Medium term (post-V1 decision): rewire GPIO25 as a genuine NC loop with WS1 firmware — the only route to fail-safe open-circuit behaviour on this pin. | SUS-06; `BoardConfig.h:142-165`; B-EMG-6, B-EMG-NC-2 | 0.5 day (docs + checklist) + per-run discipline |
| P0-4 | **Do not flash main for any show.** Main (`3f17752`) still runs the old emergency rules (RAM-only latch, RESUME after emergency still possible). Nothing fixed is on main in either repo. Bench only on the chosen integration candidate, with the commit recorded per device. | SUS-02; `ShowRuntimeOwner.h:419-445,506-525` on main | 0 (discipline) |
| P0-5 | **OTA: disable remote apply for the bench candidate; do not use live OTA on untrusted networks.** The Comms apply-path entry gate works (`CommsOta.cpp:300-303`, `commsOtaRequestApply()` refuses while a show runs or emergency is active; download loop aborts mid-stream on emergency) — but TLS is unverified (`client.setInsecure()`, `CommsOta.cpp:345`), no manifest authentication, no signed manifest, shared stub `showduino_update_apply_allowed()` uncalled. ChatGPT's `bcc1c2f` (`kOtaApplyEnabled = false`, `OTA_DISABLED_BENCH_USB_ONLY`) is the bench-candidate answer; full TLS/auth/signature is post-V1 work. | H20-adjacent; `CommsOta.cpp`, `showduino_update_manager.h:304-308` | 0.5 day (adopt the disable on the chosen vehicle) |
| P0-6 | **H13 firmware half on the chosen vehicle.** On the Muse vehicle the firmware upload policy still refuses everything but `PIXEL:`/`AUDIO:NODE:` — a real RAM deploy of a MOSFET/ESTOP/lamp/log show fails at the S3/P4 even though Studio's pre-flight passes it. Resolved by choosing ChatGPT's firmware branch as the vehicle (policy widened at `protocol/showduino_web_timeline_upload_policy.h:49-53`) or by porting the #97 widening. | H13 | Included in vehicle choice (§5 step 4) |
| P0-7 | **Cue-cap decision** (D-1). Until decided, no production over 512 cues may be authored as shippable; the Director must not promise what the P4 refuses. | H14 | 0 (decision) + 0.5 day to implement |
| P0-8 | **Emergency phase bench verification before ANY live-output performance.** All B-EMG passing (incl. reworded B-EMG-6) + B-CUE-2/4 + B-AUD-1 + B-REP-5/6 + S3 reflashed + M21 in hand. No exceptions. See `FINAL_HARDWARE_TEST_PLAN.md`. | SUS-02, SUS-06 | Bench time (Toby) — see §6 |
| P0-9 | **Close the small emergency code gaps:** `handleRun()` PAUSED-resume path vs the invalidation flag (explicit check or pinning host test); Director surfacing of `REJECTED:SHOW:EMERGENCY_INVALIDATED`; targeted read (or implementation) of Comms non-emergency traffic suppression during emergency; surface NVS `store-fault` on the Director (not only console/STATUS). | SUS-02; `ShowRuntimeOwner.h`, `ProtocolBridge.cpp:320-453` | 1 day |
| P0-10 | **STOMP V0.1.0 provenance:** treat as UNVERIFIED until B-STOMP-1 runs as a first verification. No dated record, revision or log exists anywhere searched; the only source is a parenthetical in the bench checklist itself. If STOMP is used in any show, B-STOMP-1 must pass first. (V0.2.0 is out of V1 — see P3.) | STOMP V0.1.0 | Bench time (Toby) |

## 3. P1 — required for initial release, before Feb 2027

| # | Task | Items / evidence | Effort |
|---|---|---|---|
| P1-1 | **Round 2 rebase** onto the chosen vehicle: bring in `showduino_cue_dedup.h`, `showduino_cue_policy.h`, `showduino_show_clock.h` (from `muse/round2-integration-firmware` @ `dd53caa`), `showduino_node_reconcile.h` (from `muse/round3-m08-firmware` @ `ef1cbf2`), `compileAmbience`, M30/M34/L02 fixes, H02/H06/H12/H19 (already in the #97 layer if the ChatGPT vehicle is chosen). **Reject the WS1 NC-loop change.** Flip the #103 `ok === false` assertion only at this point. Then host suites + compile all targets. | C06, H02, H06, H12, H19, H21, M08, M30, M34, L02, WS2/WS3/WS4/WS5 | 3–5 days (largest single task; 934 commits of history, far diverged from current main) |
| P1-2 | **WS2 node protocol wiring** (pause/resume): engine layer exists (`b0e1ec8`: audio-node pixel freeze, lamp flame-phase continuity, MOSFET show-clock re-anchor); wire `SHOW:PAUSE` fan-out, `PIXEL:SHOW` broadcasts, show-clock routing from `muse/round3-h24-firmware` @ `299d007`. | H24 | 1–2 days (after P1-1) |
| P1-3 | **WS3 / M08 code:** port `protocol/showduino_node_reconcile.h` (995 lines), 4 P4 link wirings, 5 node-side snapshot replies, 167-check suite from `muse/round3-m08-firmware` @ `ef1cbf2`. Node-side replies uncompiled — compile them. Known limits: pixel resume is last-command-only, MOSFET mid-fade reconnect stops the channel, pixel effect identity by segment count only. | M08 | 2–3 days (after P1-1) |
| P1-4 | **WS4 cue policy (minimum V1 scope):** carried class (emergency signage never decorative; author upgrades preserved), MOSFET refusal, end-to-end path ShdoCue → compiler stamp → Director `CLS:` emit/refuse → P4 `handleTlCue` strip + `effectiveClass` dispatch. Code exists in `round3/ws-policy/` (firmware mirror `protocol/showduino_cue_policy.h` + `js/showduino-cue-policy.js`); new functions (`classCode`, `effectiveClass`, `classMarker`, `stripClassMarker`) have NO test assertions — add them. End-to-end path untraced — trace it. | C04-adjacent, H07-adjacent, M30/SUS-03/SUS-12 | 2–3 days (after P1-1) |
| P1-5 | **WS5 validator (minimum V1 scope):** integrate the validator into the deploy path (website + S3) at least for V01–V07; add the `.cjs` → `text/javascript` MIME entry to `tools/embed-webui/embed_webui.py`; run `tests/studio-validator-integration.test.cjs` (589 lines, 13-row matrix) as a set for the first time. Full six-path integration (website import/export/deploy + S3 import/export/deploy) is the stretch goal; deploy-path validation is the V1 floor. | C04, L05 | 2–3 days (after P1-1) |
| P1-6 | **compileAmbience + 4-of-4 RAM deploy:** port `compileAmbience()` from the Round 2 base; Time Machine must RAM-deploy (5 ambience clips currently fail). | H21, H10 | 1–2 days (after P1-1) |
| P1-7 | **Website vehicle completion:** port Muse's `582914c` (M14 `<=63`) and the `exportCurrentProject` oversize guard onto ChatGPT's website `release-integration` (or port `a3801d1` onto Muse's branch — pick one vehicle); run the 7 website test commands on its HEAD and confirm green. | M14, L05-adjacent, H13 | 0.5–1 day |
| P1-8 | **S3 reflash + confirm:** flash bundle `2b4c04cc9e3c` (44 assets, from website `618971d`) or the regenerated equivalent from the merged tree; confirm via `GET /api/comms` (`webuiBuild`). | C07, M17 | 0.5 day + bench time |
| P1-9 | **Documentation fixes (safety-wrong first):** merge `docs/gpio25-wiring-2026-12-08`; remove/archive `Showduino_Manual.docx` (relay/DMX + "Auto Resume Last Show"); correct the handover bench checklist (B-EMG-NC-2, B-EMG-6, B-OTA-1, B-S3-1); fix branch-dependent emergency docs (`emergency-node.md:46`, USER_MANUAL/QUICK_START run/resume wording, MANUAL_GAPS GAP-004) with branch/main status until F-02/F-03 are merged, flashed and bench-passed; fix `docs/pixel-default-policy.md:3` (M29 rule), `docs/audio-node.md` (MP3 experimental, not planned), `docs/command-protocol.md:213` (pixel cues exist), `docs/studio/cue-system.md` (relay/dmx refused). | DOC, D-A–D-L | 1 day |
| P1-10 | **Workflow files (H20/C07/host-tests):** decide PR #92 vs manual install (D-6); wire the C07 drift-check tool (`tools/embed-webui/check_overlay_drift.py`) into a workflow; ensure `studio-validate.yml` on main carries the HIGHs tests (either #102's wiring or the manual file — not both). | H20, C07 | 0.5–1 day |
| P1-11 | **M21 + Time Machine export decision** (D-2, D-3). Supply files or measured lengths; decide slim-`toShdo` vs persist-via-compact / RAM-only. Until then Time Machine cannot be verified. | M21, H21 | 0 (Toby) + 1 day to implement the chosen route |
| P1-12 | **C05 provenance diff** (one `git diff` confirming `preflight()`/`NODE_NOT_READY` came from main `c0c2ddff` via commit `ccb9276`) + host-test re-run on the merged tree. | C05 | 0.5 day |
| P1-13 | **B-AUD-6 ID collision renumbering** (flagged in the audit record; the collision needs a renumber, not a code change). | B-AUD-6 | 0.5 day |
| P1-14 | **Bench phases 0–4** per `FINAL_HARDWARE_TEST_PLAN.md` (smoke → emergency → cue/audio/lighting → repeatability → integrated show). Emergency first; no live-output performance until the emergency phase passes. | All | Bench time (Toby) — see §6 |

## 4. P2 — improvements (after V1 gates pass, or free with the rebase)

| # | Task | Items |
|---|---|---|
| P2-1 | H11 clamp parity (firmware `shdoClampU32` fallback vs Studio capping clamp); H11(a) re-check against the rebase. | H11 |
| P2-2 | M01 firmware half (volume >100 refusal); M11 firmware allow-list for pixel effects; M12 Studio model defaults (80/70) alignment; M15 `groupSize`/`markerOffset`/`segmentMode` runtime effect; M27 inspector speed range (1–1000 → 1–100); M18 track numbers (design decision first). | M01, M11, M12, M15, M27, M18 |
| P2-3 | M02 ambience subdirectories (allow `/` in the charset loop + per-clip failure instead of whole-deploy failure); M04 RAM/SD validation parity (dedup in `AddMemoryCue`); M10 `project.id` charset check + ignored-field warnings; M13 `clip.command` Studio support; M16 version parsing (`"2.0.0"` → revision). | M02, M04, M10, M13, M16 |
| P2-4 | M28 range validation when region undeclared/offline (both sides); M31 independent fade-time parameter; M32 conflict detection for concurrent effects; M33 global brightness surface in Studio. | M28, M31, M32, M33 |
| P2-5 | L-series: L01 legacy ACK content hash (FNV-1a); L03 device-0 fallback → error; L04 firmware lamp nodeId error (not silent broadcast); L05 import cap 5 MB → 48 KB (or V01 import warning); L06 JSON escapes; L07 C++ requirement; L08 volume/STOP quirks; L09/L10/L11 production-file metadata; L13 secondary-colour fallback warning; L14 expired-segment status; L15 `PIXEL:SOLID` segment-0 behaviour. | L01, L03–L11, L13–L15 |
| P2-6 | H08 MP3 picker/format acceptance (WAV-only authoring stands; MP3 playback verification is bench B-AUD-3/5); H16 all-nodes lamp retiming; H17 Time Machine recovery metadata removal or real recovery; M19/M20/M22/M23/M24 production-file and test fixes. | H08, H16, H17, M19, M20, M22, M23, M24 |
| P2-7 | FastLED staged migration (see §5); website held items W06 (Cloudflare dashboard confirmation), W59 (HSTS preload — subdomain-HTTPS inventory first), W70 (Turnstile), W78 (CSS delete + CI edit together-or-neither). | FastLED, W06/W59/W70/W78 |
| P2-8 | SUS-01 bench log B-CUE-1 (Director `sent` + hashes, same artifacts both sides); SUS-12 bench timing B-LGT-9 (C3 pixel frame cost at 512 px, Fire). | SUS-01, SUS-12 |

## 5. FastLED migration (staged — do NOT bulk-migrate, do NOT flip the default yet)

`firmware/shared-pixel/ShowduinoLedStrip.h:9-11`: "Legacy remains the default", `SHOWDUINO_LED_USE_FASTLED` defaults to 0. The FastLED backend exists behind the opt-in macro; the header still `#include`s `<Adafruit_NeoPixel.h>` unconditionally. 17 legacy sites on HEAD `b846e95` (16 files reference `Adafruit_NeoPixel` under `firmware/` + `protocol/`).

| Step | Sites | Notes |
|---|---|---|
| 1 — C3 Lamp first | `LampEffects.cpp` (26 hits — largest site), `LampEffects.h`, `LampEngine.cpp/h`, `BoardConfig.h` | Every effect fn takes `Adafruit_NeoPixel &`. Flame timing must be bench-checked (SUS-12-adjacent). |
| 2 — C3 Pixel + MOSFET identifiers | `c3-pixel-node/BoardConfig.h`, `MosfetIdentifierPixels.cpp` (3 hits) | Check `PixelProtocol.cpp` backend include before touching (not verified in this pass). |
| 3 — Audio Node show/status pixels | `AudioPixelEngine.cpp`, `AudioPixelFrame.h` (dual-backend — check before touching), `AudioStatusPixel.cpp` (GPIO5 1-px status indicator — fixed fitted indicator, keep working) | — |
| 4 — Director ambient + S3 Lamp | `DirectorAmbientPixels.cpp` (already `#define SHOWDUINO_LED_USE_FASTLED 1`), `s3-lamp-node/LampEngine.cpp` (already opt-in) | Verify the opt-in defines on HEAD; converge. |
| **Do NOT touch** | `EmergencyPixels.cpp` / `emergencyPixelsSetWhite()` | Safety-critical, RMT-driven; dedicated validation pass only. |
| **Do NOT flip** | `ShowduinoLedStrip.h` default to 1 | Not while C3 Lamp / C3 Pixel / Audio Node still include Adafruit_NeoPixel directly — they would silently stay on NeoPixel while `ShowduinoLedStrip` users move to FastLED. |
| Out of scope | `firmware/executor-mega/showduino_mega_v1.ino` (12 hits, legacy AVR Mega) | No mandate established for it. |

Each step: compile + bench check per component. "NeoPixel" as a *hardware* term (WS2812 LEDs) in READMEs/pin tables is not a library violation; the finding is about the Adafruit_NeoPixel library includes and types in code, and the shim default.

## 6. P3 — future development (explicitly out of V1)

- **STOMP V0.2.0** (Start/Next/Stop, FastLED 60/255, persistent settings, local WebUI, OLED, configurable assignments, 1/2/3 switches, command ACKs, emergency lockout, replay protection): **no code anywhere**; prototype only on `feature/performer-input-node` (PR #83, 113 behind main). Keep out of the release candidate until host-tested and bench-tested on its own; must not gate February readiness.
- M06 (`snprintf` unchecked — residual risk negligible; OPTIONAL).
- Executor Mega, relay/DMX (refused by design), `feat/emergency-status-pixels` (two-pixel fault pattern), `feature/pixel-engine-2-fastled-foundation` (needs rebase if wanted), `feature/audio-a1s-mp3` (old).
- Full six-path WS5 validator integration (beyond the V1 deploy-path floor), 2048-cue support (pending D-1), Ogg/FLAC, track numbers (pending design), DMX universe.

## 7. Effort estimate (with assumptions)

| Block | Development (focused days) | Bench / Toby time |
|---|---|---|
| Decisions D-1–D-13 (Toby) | — | 0.5–1 day elapsed (prompt answers assumed) |
| Integration vehicle choice + porting (P0-1, P0-6, P1-7) | 3–5 | — |
| Round 2 rebase (P1-1) | 3–5 | — |
| WS2 wiring (P1-2) | 1–2 | — |
| WS3/M08 code (P1-3) | 2–3 | — |
| WS4 cue policy, V1 scope (P1-4) | 2–3 | — |
| WS5 validator, V1 scope (P1-5) | 2–3 | — |
| compileAmbience + 4-of-4 (P1-6) | 1–2 | — |
| First compile of all 9 targets + fixes (P0-2) | 2–4 | — |
| S3 reflash, docs, workflows, small gaps (P0-3, P0-5, P0-9, P1-8–P1-13) | 3–4 | — |
| **Development subtotal** | **19–31 focused days** | — |
| Bench phases 0–4 (P1-14) incl. emergency phase, repeatability, integrated show, re-tests | — | **8–12 days** of bench sessions (elapsed 2–3 weeks around Toby's availability) |
| **Total** | **19–31 dev days + 8–12 bench days** | **Elapsed 6–8 weeks from a standing start** |

**Assumptions:** (a) Toby's decisions D-1–D-13 arrive within days, not weeks — every week of decision delay pushes the date by a week; (b) the ChatGPT vehicle is chosen (if the Muse vehicle is chosen instead, add 2–3 days to re-apply the #97 layer and H13 firmware half); (c) the Round 2 rebase does not uncover a structural incompatibility requiring a redesign (if it does, add 1–2 weeks); (d) first-compile errors are ordinary (missing includes, FQBN issues) not architectural; (e) Toby can give 2–3 bench sessions per week; (f) M21 files arrive promptly — if they do not, Time Machine verification slips but V1 can still ship verified against the other three supplied productions; (g) no new features are added during this period.

**What the estimate does NOT include:** P2/P3 work, STOMP V0.2.0, FastLED migration beyond step 1–2, Echo Immersive production work, or any public-performance preparation (venue risk assessment, site-specific safety sign-off).

## 8. Sources

- `AUDIT_TRACKER_RECONCILED.md` (77-item reconciled classifications)
- `~/workspace/showduino-dev/final-audit-2026-12-09/working/firmware.md` (§3–§10)
- `~/workspace/showduino-dev/final-audit-2026-12-09/working/website-studio.md` (§3–§8)
- `~/workspace/showduino-dev/final-audit-2026-12-09/working/chatgpt-branches.md` (§5–§9)
- `~/workspace/showduino-dev/final-audit-2026-12-09/working/emergency-hardware-docs.md` (§4–§6)
- `~/workspace/showduino-dev/AUDIT_REFRESH_2026-12-09.md` (§8 decisions), `~/workspace/showduino-dev/handover-docs/NEXT_ACTIONS.md`

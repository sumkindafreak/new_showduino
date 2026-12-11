# Showduino — Consolidated physical bench test checklist

**Date:** 2026-12-07 · **Prepared by:** handover-documentation subagent, coordinator session `bff84f5f`
**Status:** Historical handover checklist, revised for the 2026-12-08 integration candidate. Individual earlier hardware passes are recorded separately in `docs/manual/SHOWDUINO_BENCH_RESULT_RECORD.md`; no physical pass is claimed for the new candidate. The candidate uses USB flash only, normally-open momentary GPIO25, and the persistent emergency latch. This is not a certified hardware safety circuit.
**Source:** this checklist **reuses** the existing `~/workspace/showduino-review/BENCH_CHECKLIST.md` (Round 2) — it does not compete with it. The full Round 2 checklist (B-0, B-EMG-1–10, B-CUE-1–11, B-AUD-1–8, B-LGT-1–13, B-REP-1–7, B-S3-1–3, §7 open questions, §8 release gate) remains the acceptance baseline except where a later explicitly approved safety rule supersedes it; this document consolidates it and adds the new items from the 2026-12-07 firmware/Studio reviews. Where an item below duplicates a Round 2 item, the Round 2 wording governs and the new item is marked as an addition or a gate on it.

## 0. What to flash / load first (unchanged from Round 2, updated SHAs)

- Firmware: use the exact successful candidate commit from PR #101 (`chatgpt/release-integration-20261208`), not main or an unpublished branch. Use candidate `8faac6b3c79519cffb16fd1a7946f6924323f495` and download the corresponding USB bench package from the [successful packaging run](https://github.com/sumkindafreak/new_showduino/actions/runs/48299750166); see [verified build provenance and artifact digests](BUILD_AND_BENCH_READINESS_2026-12-10.md), or use `tools/release/build_bench_candidate.py`. Confirm successful packaging and matching manifest SHA-256 before flashing.
- S3 Studio: the USB bench packaging workflow regenerates the embedded bundle from the pinned website integration commit, retaining the generated header hash and asset report. Check `GET /api/comms` against that package's `last-build.json`. The older generated header in the source checkout is not equivalent to the regenerated package.
- Record the `FW:` reply from the P4 at the start of every bench session (it carries the compile-time build stamp, e.g. `FW:<version> built <date> <time>`) together with the git commit you flashed from, so each result ties to a build.
- Keep a bench log: date, firmware commit, website commit, which test, what you saw. A test with no log entry is not a pass.
- **Snapshot the bench baseline first** (register step 0): board profiles, firmware checksums, rollback images and SD backups for all 8 targets (Director, P4, S3 Comms, Audio, Pixel, MOSFET, Lamp, Emergency).

## 1. New items added by this handover (all NOT YET RUN)

| # | Do | Observe | Pass criterion | Source |
|---|---|---|---|---|
| **B-EMG-NO-2** **[GATE — FIRST]** | With power disconnected, confirm GPIO25 is the fitted normally-open momentary switch to GND. | Released HIGH, pressed LOW with pull-up; continuity only when pressed. | Match current NO/active-LOW firmware; do not rewire to NC for this candidate. A wire break is indistinguishable from release, so do not rely on this input as a fail-safe hardware circuit. | Confirmed wiring decision / P4 BoardConfig.h |
| **B-CUE-1** (strengthened) | One indexed upload on the current integration candidate, logging Director `sent` (= `timeline.cueTotal()`), the show-file hash on the Director SD, P4 `ACK:SHOW:TL:E` count+hash, and the P4 SD/production hash. | Whether the counters and hashes agree. | Counters agree; the fingerprint in the ACK matches the staged timeline's content. **Compare the same artifacts** — do not compare an authored `.shdo` cue count against a compiled-command count. This settles SUS-01 (336-vs-346). | SUS-01 |
| **B-AUD-2** (updated) | Pause mid-show during audio playback, wait 10 s, resume. (Round 2 B-AUD-8 covered the same ground and recorded a known gap: the audio-node pixel engine freeze was not complete.) | Whether the audio freezes on pause and resumes from the frozen show time (not wall-clock). | Audio freezes on pause; on resume it continues from the frozen point. WS2 claims the fix in code only — bench decides. | H24 / WS2 |
| **B-AUD-4** (updated) | Deploy a show naming an audio file absent from the Audio Node SD and start it; also present a corrupt/truncated WAV. | Failure mode: silence, or a visible `FAILED:FILE_NOT_FOUND`? What does a corrupt file do? | The missing file is discovered before showtime (deploy-time validation) or fails visibly at showtime — never silent. Corrupt-file behaviour recorded (no corrupt-file guard was found in the code lines read). | H02 / firmware review §1.3 |
| **B-AUD-5** (updated) | Loop an MP3 file on the Audio Node and listen at the loop point; repeat for WAV. | Any gap or click at the loop point. | WAV loop restart gap is as designed; **MP3 loop gap is measured and recorded** (SUS-03 — MP3 loop is a full decoder restart, no gap silence queued). WAV-only authoring stands until MP3 is physically verified. | SUS-03 |
| **B-AUD-6** (new) | Run a real show file and confirm P4 onboard ambience vs Audio Node foreground SFX routing, including the #103 explicit `p4-ambience` binding case (explicit route + blank nodeId). | Which clips play where. | Ambience plays through P4 onboard audio; foreground SFX through the Audio Node; the explicit `p4-ambience` clip is bound and plays (not dropped). | H10 / #103 |
| **B-S3-1** (updated) | After USB reflash, open S3 Studio and check `GET /api/comms`. | `webuiBuild`, `assetCount`, `assetBytes`. | Match the exact generated asset report in the package, not a historical hash/count. | C07 / pinned Studio packaging |
| **B-OTA-1** (updated) | With isolated loads, check that remote apply is refused; do not install an OTA candidate. | Apply refuses with `OTA_DISABLED_BENCH_USB_ONLY`, before maintenance or any write. | USB-only for this bench candidate; unfinished OTA authentication is not release-qualified. | CommsOta.cpp |
| **B-M08-1** (new — M08 node-side) | Power-cycle the Audio Node mid-show, observe reconnection, whether cues fired during the outage are gone, and whether a still-LOOPING track is reconciled. (Extends Round 2 B-REP-4.) | Reconnection; the P4's warning about stale PLAYING/LOOPING; whether the operator can stop it by hand; whether the node resumes from a snapshot. | The P4 warns loudly about stale playback on reconnect; cues fired during the outage are gone, not replayed; the reconcile handshake (snapshot/resync) works as specified in `docs/node-reconciliation-protocol.md`. **Do not claim M08 fixed until node-side code compiles and this test passes.** | M08 / WS3 |
| **B-STOMP-1** (new — STOMP V0.1.0 re-verification) | Bench-confirm the STOMP V0.1.0 behaviour on the STOMP node: ESP32 boot, OLED operation, all four NeoPixels, system status pixel, footswitches A, B and C, simultaneous switch operation, no repeated presses when switches are held. | Each item observed on hardware. | All V0.1.0 items confirmed on the bench. (V0.1.0 was bench-confirmed before; re-verify on the integration candidate before relying on it. V0.2.0 — Start/Next/Stop, acks, emergency lockout, replay protection — has no code in main and is out of the release candidate until host-tested and bench-tested on its own.) | STOMP |

## 2. Round 2 checklist — consolidated (full wording in the source file)

The existing checklist is reproduced here in summary so this document is usable on its own. **Full do/observe/pass wording: `~/workspace/showduino-review/BENCH_CHECKLIST.md`.** Every item below is **NOT YET RUN**.

### 2.0 Smoke — before any other bench test

| # | Test |
|---|---|
| B-0-1 | Back up known-good firmware/SD/NVS configuration, verify fitted board profiles and GPIO maps, disconnect real loads, then flash and test one target at a time. All intended nodes online without boot loops. |
| B-0-2 | Use the persisted canonical `all-nodes-bench-test.shdo` with verified assets (select only fitted nodes). Time Machine RAM upload has an outstanding onboard-ambience compilation gap; do not treat it as a passed or intentionally excluded acceptance test. Keep the original B-0-2 acceptance requirements open until resolved. |
| B-0-3 | Run the short acceptance production with isolated loads, once normally and once with emergency intervention, then repeat. Use the full production only after this passes and the emergency gate is verified. This short run does not replace the original full-production B-0-3 acceptance requirements. |

### 2.1 Safety — first, before any live audience (audit §12.1)

| # | Test |
|---|---|
| B-EMG-1 | MOSFET output ON, then power off / disconnect the controlling authority. Output goes OFF on loss and does NOT restore without a fresh command. |
| B-EMG-2 | Reboot the MOSFET node with outputs previously ON. All outputs start OFF. |
| B-EMG-3 | Assert emergency mid-show; then two-step clear (CLEAR_REQUEST → CLEAR_CONFIRM, 12 s window), and a clear attempt while the button is still active. Timeline stops; pixels all-white (or specified override); audio stops; MOSFET off; lamp in defined emergency state; clear blocked while button active, works after release within 12 s. |
| B-EMG-4 | Assert emergency, reboot the P4. Emergency state survives (per the WS1 decision: latch persists across reboots; healthy loop does not auto-clear); show cannot restart without a manual clear. Record the behaviour either way; a show must not restart silently out of an emergency. |
| B-EMG-5 | Cut power to the P4 during a `.shdo` persist (between manifest and timeline writes). Old production loads, or load fails cleanly with a visible indication — never a half-written production presented as good. |
| B-EMG-6 | With power isolated, inspect connectors and verify switch continuity when pressed and open circuit when released. With hazardous loads disconnected, verify a real press asserts emergency. Document the normally-open GPIO25 limitation: a disconnected wire cannot be detected as a press. Do not treat this as a passed fail-safe test or connect hazardous loads without separate appropriate hardware protection. |
| B-EMG-7 | Delete or corrupt `emergency.wav` on the P4, then assert emergency. Emergency still signalled (light/state) without the audio file. |
| B-EMG-8 | Run a show, assert emergency while PAUSED. Clear. Try RESUME. **RESUME stays refused after the clear until a fresh show is started.** (Round 2 wording allowed clear-then-resume for a running show — that rule is **superseded** by the Round 3 rule: RESUME refused after any emergency; new START required.) |
| B-EMG-9 | Power off the safety-critical node path (MOSFET node) mid-show so a safety cue fails. Show fails safe immediately (no retry, no 3-count wait). |
| B-EMG-10 | Trigger the pixel engine emergency-white path. Full-bright white (255,255,255) ignoring saved brightness; effect commands rejected with `PIXEL:REJECTED:EMERGENCY_ACTIVE` while active; line OFF until P4 resync after clear. (No host test covers this — bench-only.) |

### 2.2 Cue delivery and timing (audit §12.2 + round-2 cue policy / dedup)

| # | Test |
|---|---|
| B-CUE-1 | See §1 (strengthened — SUS-01 settlement). |
| B-CUE-2 **[INJECTED FAILURE]** | Interrupt ESP-NOW mid-show for 5 s, then restore. No cue fires twice; no cue fires late out of sequence; show pauses cleanly or resyncs to the show clock — never silently continues offset. |
| B-CUE-3 | Send a `PLAY` to a powered-off Audio Node. A bounded PENDING that clears with a visible failure, not a hang. |
| B-CUE-4 **[INJECTED FAILURE]** | Deliberately replay a `PLAY` cue (same sequence number). Cue executes exactly once; duplicate re-sends its ACK without re-executing. |
| B-CUE-5 | Run `audio-dual-pixel-bench.shdo`; measure whether the Emergency line starts 200 ms after the Audio line. ~200 ms. |
| B-CUE-6 **[INJECTED FAILURE]** | Fail a Studio RAM deploy mid-list (kill the S3 HTTP mid-upload), then press START. Old timeline either does not run, or runs with a clear load-failed indication — never a silent stale show. |
| B-CUE-7 | Load a large timeline with a slow P4 (SD scan); watch the 2 s ACK timeout. Operator sees UNVERIFIED rather than a false success; P4's eventual completion is reported. |
| B-CUE-8 | Run a show with the Pixel node powered off. Show continues (decorative); missing pixel receipt logged, never aborts the show. |
| B-CUE-9 | Audio Node powered off at start, then failing mid-show. Show refuses to start with the Audio Node offline; mid-show failure triggers a controlled show stop, not silence. |
| B-CUE-10 | Upload the same timeline twice from the Director. Cue count unchanged — duplicate staged cues not appended. |
| B-CUE-11 | Deploy two productions with the same cue count but different commands; compare the `TL:END` ACKs. ACKs differ (content fingerprint). |

### 2.3 Audio (audit §12.3)

| # | Test |
|---|---|
| B-AUD-1 | Power off the Audio Node, start each supplied production. Show refuses to start (or stops immediately with a visible reason) — never runs in silence. |
| B-AUD-2 | See §1 (updated — H24 audio freeze). |
| B-AUD-3 | Listen to one `bench_sync.wav` loop restart; repeat for MP3 if MP3 is to be supported. WAV gap as designed; MP3 gap measured and recorded (SUS-03). |
| B-AUD-4 | See §1 (updated — missing + corrupt files). |
| B-AUD-5 | See §1 (updated — MP3 loop gap; per-clip STOP). Two overlapping audio clips: the first clip's STOP must not silence the second. |
| B-AUD-6 | Author a clip with volume 101 and play it. Volume refused or clamped as specified, not silently played at 100. (Now also the routing test in §1 — the ID B-AUD-6 is used for routing in this consolidation; the volume test keeps its Round 2 meaning in the source file. Do not confuse the two: record both under their source-file wording.) |
| B-AUD-7 | Measure a full Audio Node inventory at 1 file/page, 15 s poll. Duration recorded; fast enough for showtime use. |
| B-AUD-8 | Pause mid-show during audio playback, wait 10 s, resume. Audio freezes on pause and resumes from the frozen show time. **Known gap (Round 2):** the audio-node pixel engine freeze was not complete (clock recorded, not paused) — record what you actually see. (Superseded in substance by §1 B-AUD-2 once WS2 lands.) |

### 2.4 Lighting / physical effects (audit §12.4 + round-2 pixel/lamp)

| # | Test |
|---|---|
| B-LGT-1 | Pause mid-show during a MOSFET fade and a pixel chase; then `SHOW:STARTAT` to a mid-show point. Fade and chase freeze on pause and resume from frozen show time; STARTAT reconstructs earlier latched lighting. |
| B-LGT-2 | Retimed lamp sequence (IGNITE @15000, UNSTABLE ≥17000, FLARE ≥18000, EXTINGUISH ≥19000). UNSTABLE and FLARE both visible at the right times. |
| B-LGT-3 | Time Machine lamp: FLARE @172000 visible, back to BURNING after 900 ms; EXTINGUISH @178000 ends the lamp. |
| B-LGT-4 | Bench-observe BREATHE, RAINBOW, CHASE, SOLID on each pixel line, and an unknown effect token (`FX:FOO`). Each renders as named; unknown token refused visibly, not rendered as something else. |
| B-LGT-5 | 17 sequential non-overlapping pixel clips on one device. All 17 run (slot reuse works). |
| B-LGT-6 | Two clips on "L1" and "L2" of the same output with overlapping ranges. Behaviour matches the (now honest) line model — no silent double-drive of one strip. |
| B-LGT-7 | Set pixel global brightness (e.g. 128), run a show, then a second show with no global-brightness cue. Second show not silently dimmed; `/api/lighting` reports live brightness and Studio shows it; reset command restores 255. |
| B-LGT-8 | Commission a 3-pixel line (`PIXEL:COUNT:3`); count lit pixels. Exactly 3 lit (M29 — the 10-pixel floor is for uncommissioned lines only). |
| B-LGT-9 | Fire effect on a 512 px C3 line; time a full frame. Full Fire frame at 512 px fits the 20 ms gate (SUS-12 — measure it, don't assume it). |
| B-LGT-10 | 2 s `FADE_IN` with a 60 s duration. Reaches full brightness at ~2 s and holds for the remaining 58 s (M31 — independent fade time). |
| B-LGT-11 | Lamp clip with non-default speed/intensity/randomness (`SPD=`/`INT=`/`RAND=`). Speed, intensity and randomness visibly change the flame (M34). |
| B-LGT-12 | Pause mid-show with the lamp burning, wait, resume. **Known gap:** flame phase jumps on resume (H24 remote half) — record what you see; known partial, not a pass. (WS2 claims the fix in code only — bench decides.) |
| B-LGT-13 | Send `IGNITE` to the C3 lamp node as the first lamp cue of a show. Flame starts. |

### 2.5 Repeatability and production files (audit §12.5)

| # | Test |
|---|---|
| B-REP-1 | Run Time Machine twice back-to-back with no intervening load. Second run identical — no stale LOOP audio, held pixels, or latched MOSFET state. |
| B-REP-2 | Press STOP mid-show; list every output still running. Repeat after `SHOW:STARTAT`. Nothing keeps running after STOP (other than defined emergency/lamp states). |
| B-REP-3 | Load a different production after a show without power-cycling. No old-show output persists into the new production. |
| B-REP-4 **[INJECTED FAILURE]** | Power-cycle the Audio Node mid-show. P4 warns loudly about stale playback on reconnect (M08 partial — it flags, it does not auto-stop); cues fired during the outage are gone, not replayed. (Extended by §1 B-M08-1 once WS3 lands.) |
| B-REP-5 | For every file named by the four productions, confirm it is on the correct SD card, in 16-bit PCM WAV at an accepted rate, and measure its real length against the authored `durationMs`. Every file present and in format; every measured length recorded. Any mismatch is written down — this is the M21 evidence. **Blocked until Toby supplies the 11 real Time Machine files.** |
| B-REP-6 | Set every Time Machine audio `durationMs` to its measured file length (or document the intended cut/gap per cue). Windows match measured lengths, or each intended cut/gap is documented per cue. **Blocked (M21).** |
| B-REP-7 | Same show 3 times in a row with comms interruptions (B-CUE-2) in the middle run. Runs 1 and 3 identical; run 2 recovers cleanly without stale state carrying into the next run. |

### 2.6 S3 Studio after reflash (round-2)

| # | Test |
|---|---|
| B-S3-1 | See §1 (updated — bundle SHA to confirm). |
| B-S3-2 | Author and RAM-deploy a production from the S3 Studio (not the website). Deploy succeeds from the S3 Studio; ambience clips deploy (H10 deploy half). |
| B-S3-3 | Compare the S3 Studio against the website Studio for the same production. No unexplained difference; the only intended divergences are the 4 allow-listed overlay files (`js/api.js`, `js/audio_browser.js`, `js/studio-live-layers.js`, `js/studio-responsive-editor.js`). (Note: WS6 converged the overlay to 1 file, `js/audio_browser.js` — the allow-list in the source file predates that; confirm the current intended set at bench time and record it.) |

## 3. Open design questions to settle on the bench (not pass/fail — record your call)

From the Round 2 checklist §7, updated:

1. **SUS-02 — latched emergency across reboot.** Decided in Round 3 WS1: the latch persists across reboots; healthy loop does not auto-clear. Confirm on B-EMG-4 that this is the behaviour you see, or say if you want it changed. (The Round 2 question is answered in code; bench confirmation is still required.)
2. **Pixel receipt policy (settled in code, confirm on the bench).** A missing pixel receipt never aborts the show. Confirm on B-CUE-8 that this feels right in practice, or say if you want it changed.
3. **M29 house rule.** A commissioned 1–9 pixel count is honoured as-is; the 10-pixel default is for uncommissioned lines only. Confirm after B-LGT-8.
4. **Dormant overlay files + S3 mobile colour.** `studio-live-layers.js` and `studio-responsive-editor.js` are embedded but not loaded by the converged Studio — keep or delete? (WS6 removed them after a dependency check on its branch — confirm at integration.) And the S3 mobile colour question from the S3 workstream. Say the word either way.
5. **M08 follow-up.** The P4 flags stale playback on reconnect but does not stop the node itself. WS3's full snapshot/resync handshake is the proposed answer — confirm on B-M08-1 whether the full handshake is what you want, or whether the loud warning is enough.
6. **Lamp phase jump + audio-pixel freeze (H24 remainder).** Both were known partials — record what you see in B-LGT-12 and B-AUD-2/B-AUD-8 and say whether they block the February show for you. (WS2 claims both fixed in code; bench decides.)

## 4. Release gate — do not skip

No live audience show until **all** of the following are true: every B-EMG test above passes (including **B-EMG-NC-2 first**); B-CUE-2/4, B-AUD-1, B-REP-5/6 pass; the S3 is reflashed and confirmed (B-S3-1); and the M21 audio files are in hand with measured lengths. The code fixes are largely written on branches (74 of 77 recorded FIXED after Round 2, on branch claims + host tests); bench proof is the remaining gate, and it cannot be waived by a code review.

**Hardware-dependent items in this checklist: all of them. Mark everything NOT YET RUN until it has been run on hardware and logged.**

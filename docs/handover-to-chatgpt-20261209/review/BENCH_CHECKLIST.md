# Showduino physical bench-testing checklist — Round 2

**For Toby to run on hardware. Nothing in this checklist has been passed, run, or verified by Muse — no hardware was available. Do not tick anything off until you have actually done it on the bench and seen the pass criterion with your own eyes.**

**What to flash / load first**
- Firmware: the round-2 integration branch `muse/round2-integration-firmware` (firmware repo). Nothing round-2 is on main yet — the HIGHs draft PRs (#97 firmware, #101 website) are unmerged, and the round-2 branches are local only. Bench on the integration branches, not on main.
- S3 Studio: reflash the S3 with the regenerated bundle (build `caf96e6b4016`, from website branch `muse/round2-s3-timemachine-website` @ `0006bb4`). A regenerated bundle is not a flashed device. After flashing, check `GET /api/comms` and confirm `webuiBuild` is `caf96e6b4016`.
- Record the `FW:` reply from the P4 at the start of every bench session (it now carries the compile-time build stamp, e.g. `FW:<version> built <date> <time>`) together with the git commit you flashed from, so each result ties to a build.
- Keep a bench log: date, firmware commit, website commit, which test, what you saw. A test with no log entry is not a pass.

**How to read this list:** each item states what to do, what to observe, and the pass criterion. Tests are grouped by the audit's §12 sections, then by the round-2 additions. Safety first (B-EMG) before any live-audience-shaped run. Injected communication failures are marked **[INJECTED FAILURE]**.

---

## 0. Smoke — do this before any other bench test

| # | Do | Observe | Pass criterion |
|---|---|---|---|
| B-0-1 | Flash the integration firmware to every node (P4, S3 Comms, Director, Audio, Pixel C3, MOSFET, Lamp, Emergency). Power the whole rig. | Every node announces, the Director shows the show list, `/api/system` lists all nodes online. | All intended nodes online; no node stuck in a boot loop. |
| B-0-2 | Load `time-machine-first-journey.shdo` via Studio RAM deploy. | Deploy succeeds; all 4 supplied productions deploy the same way. | All 4 supplied productions RAM-deployable; Time Machine deploys with its 5 ambience clips. |
| B-0-3 | Run Time Machine once end to end, no interruptions. | Audio, pixels, lamp, MOSFET all fire on their cues; the show finishes cleanly. | One clean full run with no failed cues and no stray outputs left on afterwards. |

---

## 1. Safety — do these first, before any live audience (audit §12.1)

| # | Do | Observe | Pass criterion |
|---|---|---|---|
| B-EMG-1 | Start a show with a MOSFET output ON (steady level), then power off / disconnect the controlling authority (Director/Comms). Observe the output. Then restore authority. | Whether the output goes OFF on loss, and whether it comes back on its own when authority returns. | Output goes OFF on authority loss and does NOT restore without a fresh command. |
| B-EMG-2 | With MOSFET outputs previously ON, reboot the MOSFET node. Observe outputs on boot. | Outputs at the moment the node comes back up. | All outputs start OFF. |
| B-EMG-3 | Assert emergency mid-show (audio playing, pixels lit, lamp burning, MOSFET on). Observe: timeline stops, pixels, audio, MOSFET, lamp. Then attempt the two-step clear (CLEAR_REQUEST → CLEAR_CONFIRM, 12 s window), and attempt a clear while the button is still active. | Timeline state; pixel colour; audio; MOSFET; lamp; whether the clear succeeds only after the button is released and inside the window. | Timeline stops; pixels go all-white (or the specified override); audio stops; MOSFET off; lamp in its defined emergency state; clear is blocked while the button is active and works after release within 12 s. |
| B-EMG-4 | Assert emergency, reboot the P4, observe whether emergency state survives and whether the show can be restarted without a manual clear. | Emergency state after reboot; whether START is refused until a manual clear. | Behaviour matches the decision you make on the SUS-02 question (see §7 below) — record which behaviour you saw either way; a show must not restart silently out of an emergency. |
| B-EMG-5 | Cut power to the P4 during a `.shdo` persist (between manifest and timeline writes). On reboot, observe what loads. | Whether the production loads, loads the old version, or fails cleanly with an indication. | The old production loads, or the load fails cleanly with a visible indication — never a half-written production presented as good. |
| B-EMG-6 | Cut the C3 emergency button wire. Observe what the system does. Check the P4 GPIO25 wiring against the pin map (momentary active-LOW, GPIO25 to GND, INPUT_PULLUP — SUS-06). | Whether the system treats the cut as asserted, clear, or fault. | Cut wire is treated as asserted (fail-safe), and the physical button is confirmed wired momentary active-LOW. |
| B-EMG-7 | Delete or corrupt `emergency.wav` on the P4, then assert emergency. | Whether the emergency is still signalled (light/state) without the sound. | Emergency is still signalled without the audio file. |
| B-EMG-8 **[round 2]** | Run a show, then assert emergency while it is PAUSED. Clear the emergency. Try RESUME. | Whether RESUME is refused after an ESTOP-interrupted pause. | RESUME stays refused after the clear until a fresh show is started. (A running show that ESTOP pauses keeps normal clear-then-resume recovery — check that too.) |
| B-EMG-9 **[round 2]** | During a show, power off the safety-critical node path (MOSFET node) so a safety cue fails. | Whether the show fails safe immediately (no retry, no 3-count wait). | Safety failure invokes the fail-safe immediately. |
| B-EMG-10 **[round 2]** | Trigger the pixel engine emergency-white path: assert emergency while pixels are running an effect. | Pixel colour and brightness during emergency; whether effect commands are rejected with `PIXEL:REJECTED:EMERGENCY_ACTIVE` while active; whether the line stays OFF until the P4 resyncs on clear. | Full-bright white (255,255,255) ignoring saved brightness; effect commands rejected while active; line OFF until P4 resync after clear. (No host test covers this — bench-only.) |

---

## 2. Cue delivery and timing (audit §12.2 + round-2 cue policy / dedup)

| # | Do | Observe | Pass criterion |
|---|---|---|---|
| B-CUE-1 | One Director upload attempt, recording Director `sent`, P4 `ACK:SHOW:TL:END:<n>:<hash>`, Comms `sTxCount`/`sRxCount`, and SHA-256 of `timeline.json` on both SD cards, with the firmware commit on each device. | Whether the counters and hashes agree. | Counters agree; the fingerprint in the ACK matches the staged timeline's content (same count, different content gives a different ACK — L01). |
| B-CUE-2 **[INJECTED FAILURE]** | Interrupt ESP-NOW (shield, or power off a node) mid-show for 5 s, then restore. | Which cues were lost; whether the show pauses, resyncs, or continues offset; whether any cue fires late or twice. | No cue fires twice; no cue fires late out of sequence; the show either pauses cleanly or resyncs to the show clock — it does not silently continue offset. |
| B-CUE-3 | Send a `PLAY` to a powered-off Audio Node. | How long the P4 reports `PENDING` and what clears it. | A bounded PENDING that clears with a visible failure, not a hang. |
| B-CUE-4 **[round 2]** | Deliberately replay a `PLAY` cue (or a whole `SHOW:TL:C` line) — e.g. resend the same cue with the same sequence number. | Whether the node executes it once or restarts it. | The cue executes exactly once; the duplicate re-sends its ACK without re-executing. |
| B-CUE-5 | Run `audio-dual-pixel-bench.shdo` and measure whether the Emergency line actually starts 200 ms after the Audio line (22 commands in ~200 ms over the UART-flushed path). | Timing of the two lines. | Emergency line starts ~200 ms after the Audio line. |
| B-CUE-6 **[INJECTED FAILURE]** | Fail a Studio RAM deploy mid-list (kill the S3 HTTP mid-upload), then press START. | Whether the old timeline runs, and whether there is any on-device indication the load failed. | The old timeline either does not run, or runs with a clear load-failed indication — never a silent stale show presented as the new one. |
| B-CUE-7 | Load a large timeline from the Director with a slow P4 (SD scan) and watch the 2 s ACK timeout. | Whether the upload is reported UNVERIFIED while the P4 later completes. | The operator sees UNVERIFIED rather than a false success; the P4's eventual completion is reported, not hidden. |
| B-CUE-8 **[round 2]** | Run a show with the Pixel node powered off, so pixel cues fail. | Whether the show continues (decorative) and the failure is logged. | Show continues; the missing pixel receipt is logged, never aborts the show. |
| B-CUE-9 **[round 2]** | Run a show with the Audio Node powered off at start (see also B-AUD-1), then with the Audio Node failing mid-show. | Whether the show refuses to start / stops in a controlled way (production-critical), with a visible reason. | Show refuses to start with the Audio Node offline; a mid-show audio failure triggers a controlled show stop, not silence. |
| B-CUE-10 **[round 2]** | Upload the same timeline twice from the Director (replay the whole `SHOW:TL:C` sequence). | Cue count after the second upload. | Cue count is unchanged — the duplicate staged cues are not appended. |
| B-CUE-11 **[round 2]** | Deploy a production, then deploy a second production with the same cue count but different commands. Compare the `TL:END` ACKs. | The two ACKs. | The ACKs differ (content fingerprint), proving the ACK certifies content, not just count. |

---

## 3. Audio (audit §12.3)

| # | Do | Observe | Pass criterion |
|---|---|---|---|
| B-AUD-1 | Power off the Audio Node, start each supplied production. | Whether the show starts, runs in silence, warns, or stops. | The show refuses to start (or stops immediately with a visible reason) — it does not run in silence. |
| B-AUD-2 | Play `bench_sync.wav` manually (node WebUI/USB), then via a timeline cue, and compare. Then start a track manually and let a timeline `PLAY` fire while it is playing. | Manual vs timeline sound; whether the timeline PLAY pre-empts or is refused. | Manual and timeline playback match; the manual-vs-timeline interaction behaves as specified (no silent pre-emption, no double-play). |
| B-AUD-3 | Play `audio-dual-pixel-bench.shdo` and listen to one `bench_sync.wav` loop restart; repeat for an MP3 loop if MP3 is to be supported. | Any gap or click at the loop point. | WAV loop restart gap is as designed (silence queued for the repeat gap); MP3 loop gap is measured and recorded (SUS-03 — MP3 loop is a full decoder restart, no gap silence queued). |
| B-AUD-4 | Deploy a show naming an audio file absent from the Audio Node SD and start it. | Failure mode: silence, or a visible `FAILED:FILE_NOT_FOUND`? | The missing file is discovered before showtime (deploy-time validation) or fails visibly at showtime — never silent. |
| B-AUD-5 | Two audio clips overlapping in time. | Whether the first clip's STOP silences the second. | The second clip is not silenced by the first clip's STOP (per-clip STOP). |
| B-AUD-6 | Author a clip with volume 101 and play it. | Played volume. | Volume is refused or clamped as specified, not silently played at 100. |
| B-AUD-7 | Measure how long a full Audio Node inventory takes at 1 file/page, 15 s poll. | Inventory duration. | Recorded; fast enough for showtime use (note the actual time). |
| B-AUD-8 **[round 2]** | Pause mid-show during audio playback, wait 10 s, resume. | Whether the audio freezes on pause and resumes from the frozen show time (not wall-clock). | Audio freezes on pause; on resume it continues from the frozen point. **Known gap:** the audio-node pixel engine freeze is not complete (clock recorded, not paused) — record what you actually see. |

---

## 4. Lighting / physical effects (audit §12.4 + round-2 pixel/lamp)

| # | Do | Observe | Pass criterion |
|---|---|---|---|
| B-LGT-1 | Pause mid-show during a MOSFET fade and a pixel chase; observe whether they complete/move while paused. Then `SHOW:STARTAT` to a mid-show scene point and observe whether earlier latched lighting is present or absent. | MOSFET level and pixel chase while paused; latched state after STARTAT. | MOSFET fade and pixel chase freeze on pause and resume from the frozen show time; STARTAT reconstructs earlier latched lighting. |
| B-LGT-2 | Run the retimed lamp sequence (IGNITE @15000, UNSTABLE ≥17000, FLARE ≥18000, EXTINGUISH ≥19000). | Whether UNSTABLE and FLARE are visible. | Both visible at the right times. |
| B-LGT-3 | Time Machine lamp: confirm FLARE @172000 is visible and returns to BURNING after 900 ms, and EXTINGUISH @178000 ends the lamp. | Lamp state at those times. | FLARE visible, back to BURNING after ~900 ms, lamp out after EXTINGUISH. |
| B-LGT-4 | Bench-observe BREATHE, RAINBOW, CHASE and SOLID on each pixel line, and an unknown effect token (`FX:FOO`). | What each line actually does; what the unknown token does. | Each effect renders as named; the unknown token is refused visibly, not rendered as something else. |
| B-LGT-5 | Run 17 sequential non-overlapping pixel clips on one device. | Whether the firmware reuses slots. | All 17 run (slot reuse works). |
| B-LGT-6 | Author two clips on "L1" and "L2" of the same output with overlapping ranges. | Whether they land on the same physical strip. | Behaviour matches the (now honest) line model — no silent double-drive of one strip. |
| B-LGT-7 | Set a pixel global brightness (e.g. 128), run a show, then run a second show with no global-brightness cue. | Whether the second show is dimmed; what `/api/lighting` reports; whether Studio shows the brightness. | Second show is not silently dimmed; `/api/lighting` reports the live brightness and Studio shows it; the reset command restores 255. |
| B-LGT-8 | Commission a 3-pixel line (`PIXEL:COUNT:3`) and count the lit pixels. | Lit pixel count. | Exactly 3 pixels lit (M29 — the 10-pixel floor is for uncommissioned lines only). |
| B-LGT-9 | Run a Fire effect on a 512 px C3 line and time a full frame. | Frame time. | A full Fire frame at 512 px fits the 20 ms gate (SUS-12 — the render cost on top of wire time is the unknown; measure it, don't assume it). |
| B-LGT-10 **[round 2]** | Run a 2 s `FADE_IN` with a 60 s duration. | Brightness over time. | Reaches full brightness at ~2 s and holds for the remaining 58 s (M31 — independent fade time). |
| B-LGT-11 **[round 2]** | Run a lamp clip with non-default speed/intensity/randomness (`SPD=`/`INT=`/`RAND=`). | Whether the effect visibly changes. | Speed, intensity and randomness visibly change the flame (M34). |
| B-LGT-12 **[round 2]** | Pause mid-show with the lamp burning, wait, resume. | Lamp flame phase on resume. | **Known gap:** the flame phase jumps on resume (H24 remote half) — record what you see; this is a known partial, not a pass. |
| B-LGT-13 **[round 2]** | Send `IGNITE` to the C3 lamp node as the first lamp cue of a show. | Whether the carbide flame starts. | Flame starts (C3 lamp node now handles IGNITE/EXTINGUISH). |

---

## 5. Repeatability and production files (audit §12.5)

| # | Do | Observe | Pass criterion |
|---|---|---|---|
| B-REP-1 | Run `time-machine-first-journey.shdo` twice back-to-back with no intervening load. | Whether the second run is identical. | Second run identical — no stale LOOP audio, held pixels, or latched MOSFET state. |
| B-REP-2 | Press STOP mid-show and list every output still running (Audio Node track, Lamp, remote pixels). Repeat after `SHOW:STARTAT`. | Stray outputs after STOP. | Nothing keeps running after STOP (other than defined emergency/lamp states). |
| B-REP-3 | Load a different production after a show without power-cycling. | Whether the old show's outputs persist into the new one. | No old-show output persists into the new production. |
| B-REP-4 **[INJECTED FAILURE]** | Power-cycle the Audio Node mid-show, observe reconnection, whether cues fired during the outage are gone, and whether a still-LOOPING track is reconciled. | Reconnection; the P4's warning about stale PLAYING/LOOPING; whether the operator can stop it by hand. | The P4 warns loudly about the stale playback on reconnect (M08 partial — it flags, it does not auto-stop); cues fired during the outage are gone, not replayed. |
| B-REP-5 | For every file named by the four productions (`test.wav`, `system-test.wav`, `bench_sync.wav`, the 11 Time Machine files, P4 ambience files, Lamp Node WAVs), confirm it is on the correct SD card, in 16-bit PCM WAV at an accepted rate, and measure its real length against the authored `durationMs`. | File presence, format, measured length vs authored window. | Every file present and in format; every measured length recorded. Any mismatch is written down — this is the M21 evidence. |
| B-REP-6 | Set every Time Machine audio `durationMs` to its measured file length (or document the intended cut/gap per cue). | Authored windows vs measured lengths. | Windows match measured lengths, or each intended cut/gap is documented per cue. |
| B-REP-7 **[round 2]** | Run the same show 3 times in a row with comms interruptions (B-CUE-2) in the middle run. | Whether runs 1 and 3 are identical and run 2 recovers cleanly. | Repeated performances are identical; an interrupted run recovers without stale state carrying into the next run. |

---

## 6. S3 Studio after reflash (round-2)

| # | Do | Observe | Pass criterion |
|---|---|---|---|
| B-S3-1 | After reflash, open the S3 Studio and check `GET /api/comms`. | `webuiBuild`, `assetCount`, `assetBytes`. | `webuiBuild` is `caf96e6b4016`, 54 assets — the regenerated bundle, not the old one. |
| B-S3-2 | Author and RAM-deploy a production from the S3 Studio (not the website). | Deploy result; Time Machine ambience clips. | Deploy succeeds from the S3 Studio; ambience clips deploy (H10 deploy half). |
| B-S3-3 | Compare the S3 Studio against the website Studio for the same production. | Any difference in authoring/deploy behaviour. | No unexplained difference; the only intended divergences are the 4 allow-listed overlay files (`js/api.js`, `js/audio_browser.js`, `js/studio-live-layers.js`, `js/studio-responsive-editor.js`). |

---

## 7. Open design questions to settle on the bench (not pass/fail — record your call)

1. **SUS-02 — latched emergency across reboot.** A P4 reboot currently clears the latched emergency if the loop is healthy at boot; the physical loop re-asserts if still open. Do you want the latch to persist across reboots, or clear when the loop is healthy? Record your decision after B-EMG-4.
2. **Pixel receipt policy (settled in code, confirm on the bench).** A missing pixel receipt never aborts the show. Confirm on B-CUE-8 that this feels right in practice, or say if you want it changed.
3. **M29 house rule.** A commissioned 1–9 pixel count is honoured as-is; the 10-pixel default is for uncommissioned lines only. Confirm after B-LGT-8.
4. **Dormant overlay files + S3 mobile colour.** `studio-live-layers.js` and `studio-responsive-editor.js` are embedded but not loaded by the converged Studio — keep or delete? And the S3 mobile colour question from the s3 workstream. Say the word either way.
5. **M08 follow-up.** The P4 flags stale playback on reconnect but does not stop the node itself. Do you want the full snapshot/resync handshake (P4 stops or re-syncs the node), or is the loud warning enough?
6. **Lamp phase jump + audio-pixel freeze (H24 remainder).** Both are known partials — record what you see in B-LGT-12 and B-AUD-8 and say whether they block the February show for you.

---

## 8. Release gate — do not skip

No live audience show until **all** of the following are true: every B-EMG test above passes; B-CUE-2/4, B-AUD-1, B-REP-5/6 pass; the S3 is reflashed and confirmed (B-S3-1); and the M21 audio files are in hand with measured lengths. The code fixes are essentially complete on paper (74 of 77 confirmed audit defects fixed); bench proof is the remaining gate, and it cannot be waived by a code review.

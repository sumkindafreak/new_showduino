# Showduino — Fix cluster plan: cue path + safety (F01, F08, F15, F02, F03)

Prepared 2026-12-01, from `~/workspace/showduino-review/BUG_REVIEW.md` (review of `main` @ `94af311`, 2026-11-30).
Local clone verified 2026-12-01: all files below exist at that commit; nothing modified, nothing pushed.
GitHub access to `sumkindafreak/new_showduino` is still unverified — work would be local patches from this clone until Toby selects the repo on GitHub.

## Why this cluster

This is the cluster recommended in the 2026-12-01 morning message: F01–F05 plus F08 and F15,
then bench-test before F06–F31. F01/F08/F15 share one root cause (fire-and-forget cue path);
F02/F03 are the two safety findings in the same first five. F04/F05 (P4 audio task, Audio Node
ring buffer) are the stutter root causes and are the next cluster, not this one.

## 1. Cue path — F01 + F08 + F15 (do together)

**F01 — No ACK, retry, or sequence checking on the cue path (Critical)**
- `firmware/s3-comms-controller/ShowduinoS3CommsController/src/EspNowTransport.cpp` — `esp_now_send()` result only; no `esp_now_register_send_cb` anywhere on this path (verified by grep 2026-12-01; the Director *does* have one at `firmware/director-esp32-8048s050/ShowduinoDirector8048S050/EspNowTransport.h:51` — copy that pattern).
- `firmware/stage-engine-p4/ShowduinoStageEngineP4/src/nodes/AudioNodeLink.cpp` — returns `PENDING` immediately, stores `pendingSeq` but never matches it against inbound `lastSeq`.
- `firmware/audio-node-esp32-a1s/ShowduinoAudioNode/src/EspNowNodeTransport.cpp` + `src/AudioCommand.cpp:440-480` — queues with no seq tracking; `sActiveSeq` is write-only for echo.
- Change: register ESP-NOW send callback; ACK-with-timeout-and-retry at the P4 `AudioNodeLink` layer (retry `PENDING` after 250–500 ms, max 3 attempts, then report `AUDIO:FAILED:COMMS_TIMEOUT` to the Director). Track `lastSeenSeq` per peer/direction at the S3 and P4, drop `seq <= lastSeen` (wrap-aware), log drops; never emit sequence 0 for real commands.

**F08 — `pending` never times out (High)**
- Same file: `AudioNodeLink.cpp` — `pending` is cleared only by STARTED/COMPLETED/FAILED/PAUSED/IDLE/VOLUME/EMERGENCY reports or offline (8 s). `AUDIO:ACCEPTED:` sets `pending=true`; a lost STARTED/COMPLETED leaves it stuck.
- Change: store `pendingSinceMs` when setting `pending`; in `audioNodeLinkLoop()`, if `pending` > 1000 ms with no report, re-request `AUDIO:NODE:STATUS` (or re-send once), then after a second timeout clear `pending` and publish `lastLife=TIMEOUT`.

**F15 — No ESP-NOW sequence dedup on the Audio Node (Medium)**
- `firmware/audio-node-esp32-a1s/ShowduinoAudioNode/src/EspNowNodeTransport.cpp:39-61,177-205` + `src/AudioCommand.cpp:440-480` — FIFO queues, no seq tracking.
- Change: track last-seen sequence per sender, drop `seq <= lastSeq` (wrap-aware) for idempotent commands, and/or make PLAY idempotent when the same asset+seq is already playing.

## 2. Safety — F02 + F03 (do with the cue path, bench-test together)

**F02 — MOSFET fail-safe is inverted (Critical)**
- `firmware/mosfet-node-esp32/ShowduinoMosfetNode/src/MosfetOutputEngine.cpp:25,87,153-186` — `mosfetOutputEnginePauseForControlLoss()` converts PULSE/FADE to HOLD; `ResumeOnGrant()` restores persisted levels via `sRestoreMask` (set from NVS at `Begin():87`); `src/MosfetRecoveryStore.cpp` persists levels across reboot.
- Change: `PauseForControlLoss()` → `AllOff()`; delete the restore/resume path (or gate it behind an explicit, separately-approved resume policy and update the README/protocol header). Do not ship the node until fixed and bench-tested.

**F03 — Emergency can be silent (Critical)**
- P4: `firmware/stage-engine-p4/ShowduinoStageEngineP4/src/StageAudio.cpp:1040-1082` — `stageAudioInspectWav()` flags a silent WAV (`dataNonZero==false`) but still returns `true`/`valid=true`; `:273,308` — `scanAssets()` then marks it valid and loops it. `:930-955` — `stageAudioStartEmergency()` sets `sSafetyEmergency=true` even on failure.
- Audio Node: `firmware/audio-node-esp32-a1s/ShowduinoAudioNode/src/AudioCommand.cpp:252-286` — on missing/corrupt `show_machine/emergency.wav` it mutes and still sets `ST_EMERGENCY`; no tone fallback, no distinct `FAILED`.
- C3 Emergency: `firmware/c3-emergency-node/ShowduinoC3EmergencyNode/src/EmergencyInput.cpp` + `BoardConfig.h` — NO pushbutton to GND on GPIO4, `INPUT_PULLUP`, GPIO4 physically unverified (`SHOWDUINO_EMERGENCY_NODE_GPIO_VERIFIED=0`); no wire-break supervision.
- Change: reject silent WAVs (`engineSupported=false` when `!dataNonZero`; reject in `scanAssets()` when `info.error[0]` is set); runtime silence watchdog + generated fallback tone on the P4; on the Audio Node, synthesise a fallback tone and/or report `AUDIO:FAILED:<seq>:FILE_NOT_FOUND/UNSUPPORTED`; on the C3, use a normally-closed loop (or second sense line) with open-circuit detection, surface `FAULT`, and bench-verify GPIO4 before marking it verified.

## 3. Bench checks for this cluster (must pass before a live show)

From BUG_REVIEW §7, tailored to this cluster:
1. **Cue loss:** drop ESP-NOW frames (shield / distance) — confirm PLAY/STOP are retried and reported, not silently lost; confirm a duplicate PLAY does not restart the cue and a stale PLAY after STOP does not resurrect it.
2. **Pending timeout:** lose the STARTED/COMPLETED frame — confirm the Director leaves `PENDING` within ~2 s and shows `TIMEOUT`, not `PENDING` forever.
3. **MOSFET:** with a channel ON, remove authority (stop the P4 keepalive) — confirm it goes OFF and stays OFF across reboot.
4. **Emergency silence:** delete/corrupt `emergency.wav` on the P4 and on the Audio Node — confirm the failure is audible/visible, not silent; cut the C3 Emergency button wire and confirm a fault (after F03).
5. **WAV stutter under load** (for the next cluster, F04/F05): 512 px + web + deploy, with `SD_READ_MAX_US` / `I2S_WRITE_MAX_US` logged.

## 4. What is still Toby's call

One word: **"go with this cluster"** (F01+F08+F15+F02+F03, then bench-test), or **"keep going through F06–F31"** instead of stopping to bench-test. F01–F05 are already the first five findings in report order, so either way the work starts identically. And: has `new_showduino` been selected on GitHub yet? If not, this starts as local patches from the clone — nothing can be pushed until access is verified.

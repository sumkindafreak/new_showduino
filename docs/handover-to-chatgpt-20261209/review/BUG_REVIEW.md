# Showduino — Bug Review: Node System & WAV/MP3 Playback

- **Repo:** https://github.com/sumkindafreak/new_showduino
- **Branch / commit reviewed:** `main` @ `94af311dfdaf43b5b4f75c013b81504031164261`
- **Date reviewed:** 2026-11-30
- **Scope:** Node system, with particular attention to smooth playback of WAV and MP3 files.
- **Method:** Read-only static code review. Repo cloned read-only to `~/workspace/showduino-review/repo`; no files modified, nothing built, run, or pushed. Findings cite code actually read. Where a sub-review gave an approximate line (`≈`), that is noted. No hardware bench test was performed — anything marked *unverified / needs bench* is a static finding, not a proven runtime failure.
- **User correction applied:** "mo3" read as **MP3**.

---

## Executive summary

**Short answer: smooth WAV playback is achievable on the Audio Node, and MP3 playback is real there too — but neither is yet reliable enough to trust in a live show without the fixes below, and MP3 does not exist at all on the P4 or Lamp Node.**

What is genuinely good:

- The Audio Node is a competent single-track PCM player. WAV parsing is strict, short I2S writes are retried at the correct offset, mono is expanded safely, and there is honest serial diagnostics (`SD_READ_MAX_US`, `I2S_WRITE_MAX_US`, short-write and underrun counters).
- MP3 is **not** missing. The Audio Node decodes MP3 via ESP8266Audio 2.4.1 (`AudioGeneratorMP3`, libmad-based) through a purpose-built `AudioOutput` subclass. That is real adapter code, not a stub.
- The safety architecture is well thought through on paper: the P4 is authoritative, emergency is assert-only on wireless nodes, clearing never auto-resumes, and emergency pre-emption / queue-discard logic exists in several places.

What undermines smooth playback, in order:

1. **The cue path is fire-and-forget.** ESP-NOW sends have no send callback, no ACK, no retry, and sequence numbers are logged but never checked for duplicates, gaps, or ordering — at the S3, at the P4 `AudioNodeLink`, and at the Audio Node. A lost PLAY is silence with the P4 showing `PENDING` forever; a replayed PLAY after a STOP restarts audio. This is the single biggest live-show risk.
2. **No jitter margin in the audio paths.** The Audio Node has a single 4 KiB staging block, no ring/double buffer, SD at a fixed 4 MHz, and SD-read + blocking I2S-write serialised under one mutex. The P4 has no audio task at all — `pumpPlayback()` runs once per `loop()`, one 2 KiB chunk per iteration, so any slow `loop()` (asset scan, UART flush, deploy, web) starves the ~30 ms DMA ring.
3. **Emergency can be silent.** A silent (all-zero) `emergency.wav` is accepted as valid on the P4 and looped forever; the Audio Node's emergency asset failing leaves it latched in EMERGENCY in silence with no fallback tone; and the C3 Emergency Node's NO pushbutton input has no wire-break supervision, so a cut wire reads "released" forever.
4. **The MOSFET Node does the opposite of its documented fail-safe.** On authority loss it *holds* outputs and on grant/reboot it *restores* persisted levels — the protocol header and README say fail-safe is always all-OFF and never restore.
5. **MP3 is experimental and unpinned.** The decoder is an external Arduino Library Manager dependency declared only in prose (`README.md`); there is no `platformio.ini`/`library.json` lock, no real MP3 decode test (mocks only), no MP3 files in the repo, and the bench record says "MP3 hardware playback is not yet passed". Position is reported in compressed bytes, not milliseconds. The P4 advertises MP3 fields that are hard-coded `false`, and its `PATH_EMERGENCY_MP3` constants are never used.

**Bottom line:** do not run a show on MP3 (or on WAV at 512-pixel / heavy-load conditions) until F01–F05 are fixed and the bench checks in §4 are passed. WAV on the Audio Node at 44.1/48 kHz 16-bit PCM, with the recommended CBR MP3 settings, is the closest-to-ready path — after the ring-buffer / I2S-retry work.

---

## 1. WAV vs MP3 — explicit answer

### 1.1 WAV support

| Component | WAV support | Formats accepted | Evidence |
|---|---|---|---|
| **Audio Node (ESP32-A1S / ES8388)** | Yes — native PCM player | PCM format 1 only; **16-bit only**; mono/stereo; rates **8000 / 16000 / 22050 / 32000 / 44100 / 48000** | `protocol/showduino_audio_node.h:681-692` `showduino_audio_wav_pcm_ok()`; `firmware/audio-node-esp32-a1s/ShowduinoAudioNode/src/AudioPlayback.cpp:57-92` `parseWav()` |
| **P4 Stage Engine — system audio (ES8311)** | Yes — WAV only | PCM format 1 only (incl. `0xFFFE` extensible wrapping PCM); **16-bit only**; mono/stereo; rates **32000 / 44100 / 48000 only** | `firmware/stage-engine-p4/ShowduinoStageEngineP4/src/StageAudio.cpp:348-430` `parseWav()` |
| **P4 — ambience (PCM5102A)** | Yes — WAV only, looser | PCM format 1, 16-bit, mono/stereo, **any non-zero rate** (no whitelist) | `firmware/stage-engine-p4/ShowduinoStageEngineP4/src/StageAmbience.cpp` `wavOpen()` |
| **S3 Lamp Node (Adafruit Audio FX)** | Yes — WAV only, board decodes | Files `flick.wav`, `fire_ign.wav`, `flameloo.wav`, `emergency.wav` (8.3 FAT names). **No sample-rate / bit-depth / channel constraint is stated anywhere in the repo** | `firmware/s3-lamp-node/ShowduinoS3LampNode/src/LampAudio.cpp:10,227-228,299`; `protocol/showduino_carbide_lamp.h:132-146` |
| **C3 Pixel / Emergency / MOSFET** | N/A | No audio playback | — |

Consequences:

- An 8/16/22.05 kHz WAV that is valid on the Audio Node is **invalid on P4 system audio**. A 11025/12000/24000 Hz WAV is rejected on the Audio Node but accepted as an MP3 sample rate (see F12).
- 8-bit, 24/32-bit, float, ADPCM, and MP3-in-WAV (format 85) are rejected everywhere. There is no resampling anywhere — the I2S rate follows the file.
- Only two WAV fixtures exist in the repo: `test_assets/test.wav` (stereo, 16-bit, 44.1 kHz, 4 s) and `examples/productions/assets/bench_sync.wav` (mono, 16-bit, 16 kHz, 4 s). **No `.mp3` file exists anywhere in the repo.**

### 1.2 MP3 support

**MP3 is genuinely decoded on the Audio Node — it is not a stub, and it is not missing. It is experimental, unpinned, and hardware-unvalidated.**

- Decoder: **ESP8266Audio 2.4.1** — `AudioGeneratorMP3` (libmad-based) + `AudioFileSourceSD`, in `firmware/audio-node-esp32-a1s/ShowduinoAudioNode/src/AudioMp3Playback.cpp:5-7,11-15`. Custom `AudioOutput` subclass `ShowduinoMp3Output` buffers decoded PCM into a 4096-byte staging buffer (`sPcm[2048]` int16) and flushes via blocking `I2S.write()` (`:147-184`). One service call is bounded to 1024 frames (`beginService()`, `:130`), so it cannot hold the playback mutex for a whole track.
- Dispatch is by extension only, case-insensitive (`protocol/showduino_audio_node.h:202-213` `showduino_audio_has_mp3_ext()`; `AudioPlayback.cpp:176` routes `.mp3` → `audioMp3Start()`, everything else → WAV). No magic/header sniffing — a WAV renamed `.mp3` is only rejected when `decoder->begin()` fails.
- Accepted MP3 rates: **8000, 11025, 12000, 16000, 22050, 24000, 32000, 44100, 48000**; channels 1–2 (`AudioMp3Playback.cpp:30-58`). Mid-stream rate change flushes PCM and restarts I2S (`:40-46`). README recommends starting with **CBR 128 kbps, 44.1 kHz, stereo** and testing 128/192/320 kbps CBR+VBR, mono/stereo, 44.1/48 kHz (`firmware/audio-node-esp32-a1s/README.md:121-122,153-160`).
- **No MP3 decoder code is vendored in the repo.** No `platformio.ini` anywhere; the only `sketch.yaml` is the P4's (no libraries listed); the only `library.properties` is the protocol library (no dependencies). ESP8266Audio is an external install (`README.md:101-110`; CI installs it in `.github/workflows/remaining-active-node-builds.yml:62`). A different version may not compile or may change libmad behaviour.
- **No MP3 anywhere else:** P4 has no MP3 decoder — `StageAudioStatus.mp3Present/mp3Path` (`StageAudio.h:53,66`) are only ever set to `false`/`""` (`StageAudio.cpp:236-237`), and `PATH_EMERGENCY_MP3` / `PATH_EMERGENCY_MP3_ROOT` (`BoardConfig.h:138-139`) are defined but never referenced in P4 audio code. The P4 *does* accept MP3 *paths* for forwarding to the node (`showduino_audio_resolve_asset_path()`), so MP3 content passes deploy/path validation and then can never play on the P4 speaker. The Lamp Node is WAV-only (its tests explicitly reject `.mp3` filenames). Studio's file picker accepts `.ogg,.flac` (`web/studio-v4-overlay/js/audio_browser.js:205`) which no firmware supports.
- **No real MP3 test exists.** `tools/audio-node-tests/test_mp3_adapter.cjs` compiles the real `AudioMp3Playback.cpp` with **mocked** decoder/I2S; `test_codec_playback.cjs` mocks `audioMp3Start/Service/Stop`. The docs themselves say the mocks are "not a real libmad decode or a physical continuity/response-time test" (`docs/audio-mp3-local-alignment-2026-10-27.md:53-54`), and the bench record says "MP3 hardware playback is not yet passed" (`docs/manual/SHOWDUINO_BENCH_RESULT_RECORD.md:15`). The Audio Node README says MP3 is "experimental until actual playback and Emergency interruption pass the bench" and "Avoid using MP3 as the emergency sound until validated" (`README.md:91-96,155-157`).
- **Docs contradict each other:** `docs/audio-node.md:143,267,310` says MP3 is "PLANNED" / "No MP3 framework" / "deliberately not implemented" — that doc describes `main` 0.4.3, not the in-tree 0.5.0-mp3-rc2 firmware. Root `README.md:69` describes the Audio Node as "SD-based WAV attraction audio" and omits MP3. Treat the firmware + its README as authoritative, and the older docs as stale.

### 1.3 What would be needed for reliable MP3 playback

1. **Pin the dependency:** add a `platformio.ini` / `library.json` / Arduino-CLI lock pinning ESP8266Audio 2.4.1 (and the ESP32 core version), so a clean checkout reproduces the exact decoder.
2. **Bench-validate on hardware, and record it:** CBR 128/192/320 kbps, VBR, mono/stereo, 44.1/48 kHz, plus MP3 emergency interruption and STOP latency. Until then keep MP3 out of the emergency asset and out of safety-critical cues.
3. **Fix the MP3-specific code findings below:** F09 (I2S-write-0 kills the track), F13 (early-EOF misclassification in the last 4 KiB, no MP3 loop gap), F14 (position in compressed bytes, not ms — add a bitrate-based elapsed estimate or document it on the wire), and the shared B1/F08 ring-buffer work.
4. **Decide P4 MP3 explicitly:** either implement it (out of scope here) or delete the dead `mp3Present`/`mp3Path`/`PATH_EMERGENCY_MP3*` fields and reject `.mp3` for P4-local paths with a clear log, so MP3 can never silently fail on the P4 speaker.
5. **Fix the picker:** remove `.ogg,.flac` from `audio_browser.js` (or implement those decoders — not recommended).

---

## 2. Node system map

| Node | Firmware dir | Main files | Receives cues via | Reports / fail-safe |
|---|---|---|---|---|
| **Audio Node** (ESP32-A1S / ES8388) | `firmware/audio-node-esp32-a1s/ShowduinoAudioNode/` | `ShowduinoAudioNode.ino`, `src/AudioPlayback.cpp`, `src/AudioMp3Playback.cpp`, `src/AudioCodec.cpp`, `src/AudioStorage.cpp`, `src/AudioCommand.cpp`, `src/EspNowNodeTransport.cpp`, `src/AudioPixelEngine.cpp` | ESP-NOW `AUDIO` packet from Comms S3 (116 B `ShowduinoNodePacket`); also USB serial, SoftAP WebUI | `ANNOUNCE` every 2.5–3 s; `AUDIO:ACCEPTED/STARTED/COMPLETED/FAILED`; ownership-grant keepalive 8 s → fail-safe stop/mute + IDLE on loss; emergency latched, retrigger-guarded |
| **P4 Show Engine** (ESP32-P4, authoritative) | `firmware/stage-engine-p4/ShowduinoStageEngineP4/` | `ShowduinoStageEngineP4.ino`, `src/StageAudio.cpp`, `src/StageAmbience.cpp`, `src/nodes/AudioNodeLink.cpp`, `TimelineEngine.h`, `src/ProductionDeploy.cpp` | Director → S3 ESP-NOW → S3 UART 115200 8N1 → P4; Studio via S3 web tunnel | Publishes state to Director (change-only + forced republish every 3 s); `AUDIO:NODE:PENDING` on valid cue, outcome async |
| **Comms Engine** (ESP32-S3) | `firmware/s3-comms-controller/ShowduinoS3CommsController/` | `ShowduinoS3CommsController.ino`, `src/CommsUart.cpp`, `src/ProtocolBridge.cpp`, `src/EspNowTransport.cpp` | Director ESP-NOW (`ShowduinoDeskPacket`, 108 B); P4 UART; node ESP-NOW | Routes `ROUTE:AUDIO:/LAMP:/PIXEL:/EMERGENCY:/MOSFET:`; presence "lost" after 8 s without a frame; emergency fanout on edge only, `sequence=0` |
| **Director** (ESP32-S3 touchscreen) | `firmware/director-s3/ShowduinoDirectorS3/` | (not the focus of this review) | Operator UI → ESP-NOW to Comms | HELLO triggers P4 BOOT sound |
| **S3 Lamp Node** | `firmware/s3-lamp-node/ShowduinoS3LampNode/` | `ShowduinoS3LampNode.ino`, `src/LampEngine.cpp`, `src/LampAudio.cpp`, `src/LampProtocol.cpp`, `src/EspNowLampTransport.cpp` | ESP-NOW `LAMP` packet; USB; WebUI | `ANNOUNCE` 1.5 s searching / 2 s show; `STATUS:/SENSORS:` on change (≤1.5 s); grant keepalive 8 s → extinguish + `LAMP:FAILED:COMMS_TIMEOUT`; emergency = white Jewel + `emergency.wav` loop, no resume on clear |
| **C3 Lamp Node** | `firmware/c3-lamp-node/ShowduinoC3LampNode/` | `ShowduinoC3LampNode.ino`, `src/LampEngine.cpp`, `src/LampEffects.cpp`, `src/LampProtocol.cpp` | ESP-NOW `LAMP` packet | **SUPERSEDED — README: do not treat as live target; production is S3.** Same fail-safe shape as S3, older API, no carbide machine / blow / sensors / audio |
| **C3 Pixel Node** | `firmware/c3-pixel-node/ShowduinoC3PixelNode/` + `firmware/shared-pixel/` | `ShowduinoC3PixelNode.ino`, `src/PixelProtocol.cpp`, `shared-pixel/ShowduinoPixelEngine.cpp`, `ShowduinoLedStrip.h` | ESP-NOW `PIXEL` packet; USB; WebUI | `ANNOUNCE` with ID/name/count/segments; grant → blackout; authority loss → blackout; emergency → whole line bright white (250 ms refresh), clear → black, no auto-resume; `PIXEL:LOCATE` 4 s |
| **C3 Emergency Node** | `firmware/c3-emergency-node/ShowduinoC3EmergencyNode/` | `ShowduinoC3EmergencyNode.ino`, `src/EmergencyInput.cpp`, `src/EmergencyProtocol.cpp`, `src/EspNowEmergencyTransport.cpp`, `src/EstopPixelEngine.cpp` | Local NO pushbutton GPIO4 → GND; ESP-NOW `EMERGENCY` packet; USB; WebUI | Assert-only: burst of 6 @ 250 ms, then heartbeat every 2 s; button release / reboot / WebUI / any clear token never clears P4; P4 clear only *observed* (`GLOBAL:OBSERVED`), re-asserts if button still pressed |
| **MOSFET Node** | `firmware/mosfet-node-esp32/ShowduinoMosfetNode/` | `ShowduinoMosfetNode.ino`, `src/MosfetOutputEngine.cpp`, `src/MosfetProtocol.cpp`, `src/MosfetRecoveryStore.cpp` | ESP-NOW `MOSFET` packet; USB; WebUI | `ANNOUNCE` every 5 s; 4 channels LEDC PWM 1000 Hz / 8-bit. **Claimed** fail-safe "always all-OFF, never restore" — **code does the opposite** (F02) |
| **Relay Node** | `firmware/relay-node-esp32/ShowduinoRelayNodeEsp32/` | Single file `ShowduinoRelayNodeEsp32.ino` (321 lines) | ESP-NOW, custom 116-byte struct (no shared validator) | **LEGACY / SUPERSEDED — MOSFET replaces it; do not develop.** No comms-loss fail-safe; relays hold last state indefinitely |
| **Shared helpers** | `firmware/shared-node/` | `NodeConfig.cpp/.h`, `NodeSoftAp.cpp/.h` | NVS config + SoftAP `192.168.5.1` (password `showduino`, max 2 clients, captive DNS) | Used by Lamp/Pixel/Emergency/MOSFET |

**Cue flow (verified):** Director → ESP-NOW (`ShowduinoDeskPacket`, 108 B, `command[96]`, `uint16` sequence) → Comms S3 → UART 115200 8N1, newline-framed printable ASCII, no checksum/length/sequence (S3 RX buffer 32768, `LINE_MAX=180`; P4 RX buffer 1024, `CMD_MAX=240`) → P4 → `ROUTE:<TYPE>:<seq>:<cmd>` over UART → Comms S3 → ESP-NOW (`ShowduinoNodePacket`, 116 B, `command[96]`, `uint32` sequence, **no magic field**) → node. Node replies travel the reverse path as `NODE:<type>:<command>`. Link timeout 8 s both ends; S3 ping timeout 2 s.

**Audio paths — do not conflate them:**

| Path | Owner | Output | Content |
|---|---|---|---|
| P4 system audio | `StageAudio.cpp` + `src/audio/Es8311Codec.cpp` | ES8311 → NS4150B PA → onboard speaker | System/safety sounds only: BOOT, EMERGENCY, BEEP, TONE, ERROR, ACCEPTED, COMPLETE; SHUTDOWN reserved/unplayed |
| P4 ambience | `StageAmbience.cpp` | Separate I2S → PCM5102A (WS GPIO20/BCLK 21/DOUT 22, no MCLK) | Background ambience WAVs from `/showduino/audio/ambience/`; also plays `emergency.wav` on emergency |
| Attraction / programme audio | Audio Node | Its own ES8388 codec + SD | All show audio: `AUDIO:NODE:PLAY/LOOP/STOP/PAUSE/RESUME/VOLUME/DUCK/...` |

---

## 3. Node-by-node health

| Node | Health | Headline |
|---|---|---|
| Audio Node (WAV) | **Amber** — works, fragile under load | Competent single-buffer player; no ring buffer, no DMA config, several lifecycle/reporting cracks (F08–F15) |
| Audio Node (MP3) | **Amber/Red** — real, experimental | Real libmad decode, unpinned dep, mocked tests only, bench not passed, position in bytes (F13, F14, §1.2) |
| P4 system audio | **Amber** — works, starvable | No audio task; full SD scan on every play; silent-WAV accepted; dual emergency playback (F05, F06, F07, F16) |
| P4 ambience | **Amber** | Accepts any sample rate; plays emergency.wav concurrently with system audio (F06, F17) |
| Comms S3 / UART / ESP-NOW | **Red** — fire-and-forget | No ACK/retry/send-callback/sequence checks anywhere; blocking UART flush; no checksum (F01, F18–F20) |
| S3 Lamp Node | **Amber** | Non-blocking Audio FX transport is good; file-presence check is dead code; TX queue drops silently; WebUI bypasses show lock (F21–F23) |
| C3 Lamp Node | **Grey** — superseded | Do not use as live target; LOW_FUEL timing, static beam, OLED bricks node (F24) |
| C3 Pixel Node | **Amber** | 512 px frame cost leaves no headroom; emergency flag lost on uninitialised line; COUNT 1–9 silently becomes 10 (F25–F27) |
| C3 Emergency Node | **Red (input)** / Amber (protocol) | NO input, no wire-break supervision, GPIO4 unverified; `PIXEL:EMERGENCY_CLEAR` reports success without clearing (F03, F28) |
| MOSFET Node | **Red** — fail-safe inverted | Authority loss holds / restores outputs, contradicting its own documented fail-safe (F02) |
| Relay Node | **Grey** — retired | Blocking `delay(pulseMs)` up to 60 s in the ESP-NOW callback; no comms-loss fail-safe (F29 — fix only if ever revived) |
| Shared node helpers | **Amber** | Silent NVS failure; SoftAP password `showduino` everywhere (F30) |

---

## 4. Prioritised findings

Severity: **Critical** = safety risk or silence in a live show; **High** = audible failure / desync likely; **Medium** = latent or wrong under edge conditions; **Low** = cosmetic / defence-in-depth.

### Critical

#### F01 — Critical — No ACK, retry, delivery confirmation, or sequence checking anywhere on the cue path
- **Files:** `firmware/s3-comms-controller/ShowduinoS3CommsController/src/EspNowTransport.cpp` (`esp_now_send()` result only; no `esp_now_register_send_cb` anywhere in the repo — verified by grep); `firmware/s3-comms-controller/ShowduinoS3CommsController/src/ProtocolBridge.cpp` (drops with a rate-limited log when no peer); `firmware/stage-engine-p4/ShowduinoStageEngineP4/src/nodes/AudioNodeLink.cpp` (returns `PENDING` immediately); `firmware/audio-node-esp32-a1s/ShowduinoAudioNode/src/EspNowNodeTransport.cpp` (queues, no seq tracking); `firmware/audio-node-esp32-a1s/ShowduinoAudioNode/src/AudioCommand.cpp:440-480` (no last-seq comparison; `sActiveSeq` is write-only for echo).
- **What the code does:** `esp_now_send()==ESP_OK` means "queued", not "received". Desk-packet sequence and `sentMillis` are logged then discarded (`EspNowTransport.cpp`, `sHandler(packet.command)` carries no sequence). Node sequence is passed to the bridge and only logged. `AudioNodeLink` stores `pendingSeq` but never compares it against any inbound `lastSeq` (written, never read for matching). Emergency fanout and `audioNodeLinkOnEmergency()` both use `sequence=0`.
- **Why it is a bug / impact:** A lost PLAY/STOP/VOLUME frame is indistinguishable from success at the sender. Lost PLAY = silence; lost STOP = audio keeps playing until the next keepalive/status poll (2–8 s). A duplicate PLAY restarts a cue from the top; a stale PLAY replayed after a STOP resurrects it; a delayed STOP after a later PLAY cuts audio mid-cue. The only mitigations are the 2 s keepalive STATUS poll (reveals state, not the lost cue) and the 1/s emergency reconciliation (emergency only).
- **Fix:** Register an ESP-NOW send callback; for theatrical commands implement ACK-with-timeout-and-retry at the P4 `AudioNodeLink` layer (retry `PENDING` after 250–500 ms, max 3 attempts, then report `AUDIO:FAILED:COMMS_TIMEOUT` to the Director). Track `lastSeenSeq` per peer/direction at the S3 and at the P4, drop `seq <= lastSeen` with wrap-aware comparison and log drops; never emit sequence 0 for real commands.

#### F02 — Critical — MOSFET Node: authority loss HOLDS outputs and grant/reboot RESTORES them — the opposite of its documented fail-safe
- **Files:** `firmware/mosfet-node-esp32/ShowduinoMosfetNode/src/MosfetOutputEngine.cpp:25,87,153-186` (`mosfetOutputEnginePauseForControlLoss()` converts PULSE/FADE to HOLD at the current level; `ResumeOnGrant()` restores persisted steady levels via `sRestoreMask`, set from NVS at `Begin():87`); `firmware/mosfet-node-esp32/ShowduinoMosfetNode/src/MosfetRecoveryStore.cpp` (persists steady levels across reboot).
- **What the code does:** A pulse that should have ended stays ON indefinitely until a grant returns; a power cycle re-energises outputs with no fresh command.
- **Why it is a bug / impact:** Directly contradicts `protocol/showduino_mosfet_node.h:9` and the README ("Fail-safe is ALWAYS all outputs OFF; never restore after authority loss", "ALL OFF on … ownership loss, comms loss … Recovery never restores stale ON/PWM/pulse/fade"). A load (light, motor, solenoid) can stay energised after the show loses control of the node.
- **Fix:** Change `PauseForControlLoss()` to `AllOff()`; delete the restore/resume path (or gate it behind an explicit, separately-approved "resume" policy and update the README/protocol header to match). Do not ship the node until this is fixed and bench-tested.

#### F03 — Critical — Emergency can be silent: silent WAV accepted on P4, emergency-asset failure leaves the Audio Node latched in silence, and the C3 Emergency input has no wire-break supervision
- **Files:**
  - P4: `firmware/stage-engine-p4/ShowduinoStageEngineP4/src/StageAudio.cpp:1040-1082` (`stageAudioInspectWav()` sets `error="data chunk empty or silent"` when `dataNonZero==false` but still returns `true` with `valid=true, engineSupported=true`); `:273,308` (`scanAssets()` only checks `!info.engineSupported`, so a silent `emergency.wav` is marked valid, `wavPresent=true`, and looped indefinitely). `StageAudio.cpp:930-955` (`stageAudioStartEmergency()` sets `sSafetyEmergency=true` even on failure; retry only re-attempts the WAV every 5 s, `:981-1011`).
  - Audio Node: `firmware/audio-node-esp32-a1s/ShowduinoAudioNode/src/AudioCommand.cpp:252-286` (`startEmergencyAsset()`): on missing/corrupt `show_machine/emergency.wav` it logs, mutes the codec, and still sets `ST_EMERGENCY` (`:285`); no tone/beep fallback, no retry, and no distinct `FAILED` for the emergency asset.
  - C3 Emergency: `firmware/c3-emergency-node/ShowduinoC3EmergencyNode/src/EmergencyInput.cpp` + `BoardConfig.h`: momentary **NO** pushbutton to GND on **GPIO4**, `INPUT_PULLUP`, pressed = LOW; **GPIO4 is physically UNVERIFIED** (`SHOWDUINO_EMERGENCY_NODE_GPIO_VERIFIED=0`). No periodic input-health check, no NC supervision, no fault state.
- **Why it is a bug / impact:** Emergency latch active + speaker emitting silence, while the operator sees `EMERGENCY` health and flowing I2S bytes and believes the announcement is sounding. On the C3 node a cut/disconnected button wire reads HIGH = "released" forever, so a damaged e-stop is silently dead.
- **Fix:** (P4) In `stageAudioInspectWav()`, return `false` (or set `engineSupported=false`) when `!dataNonZero`; reject in `scanAssets()` when `info.error[0]` is set; add a runtime silence watchdog during emergency playback and a generated fallback tone if the codec is up. (Audio Node) On emergency-asset failure, synthesise a fallback tone and/or report `AUDIO:FAILED:<seq>:FILE_NOT_FOUND/UNSUPPORTED` for the emergency cue; add a bench test with the asset deleted. (C3 Emergency) Use a normally-closed loop (or a second sense line) with open-circuit detection, surface `FAULT` + announce on implausible input, and bench-verify GPIO4 before marking it verified.

#### F04 — Critical — P4 audio has no task; any blocking `loop()` work starves the DMA and causes stutter
- **Files:** `firmware/stage-engine-p4/ShowduinoStageEngineP4/ShowduinoStageEngineP4.ino:1773-1811` (`loop()`, no `delay()`); `firmware/stage-engine-p4/ShowduinoStageEngineP4/src/StageAudio.cpp:587-` (`pumpPlayback()`, one buffer-fill + one `i2s_channel_write(..., timeout=0)` per `loop()` call); `:459-` (DMA `dma_desc_num=6, dma_frame_num=240, auto_clear=true` — ~5.7 KB, ~30 ms @ 48 kHz stereo). No `xTaskCreate` in P4 audio, `StageAmbience.cpp`, or the P4 `.ino` (verified by grep).
- **What the code does:** At 48 kHz stereo 16-bit (192 KB/s) a 2048-byte chunk is ~10.7 ms of audio, so `loop()` must iterate at least every ~10 ms or the DMA underruns. Timeout 0 means a full DMA returns `ESP_ERR_TIMEOUT` with `written=0` and the same bytes are retried next loop — no data loss, but no catch-up.
- **Why it is a bug / impact:** Stutter/gaps whenever `loop()` is slow: `scanAssets()` on every play (F06), `Serial1.flush()` per routed cue, deploy chunk handling, SD writes, pixel FX, web handling. Underrun is silent in logs — `pumpPlayback()` treats `ESP_ERR_TIMEOUT` as normal and retries, so gaps leave no diagnostic.
- **Fix:** Move `pumpPlayback()` into a dedicated pinned FreeRTOS task (priority above `loop()`, core 1) with a larger ring (8–16 KB file→I2S queue), or at minimum call `pumpPlayback()` in a tight inner loop until the DMA accepts a full chunk, and measure/log max `loop()` iteration time.

#### F05 — High — Audio Node: single 4 KiB staging block, no ring/double buffer; SD read and blocking I2S write serialised under one mutex
- **Files:** `firmware/audio-node-esp32-a1s/ShowduinoAudioNode/src/AudioPlayback.cpp:40,275-446` (service holds `sLock` across `SD.read()` `:379` + `I2S.write()` loop `:416-437`); `src/AudioMp3Playback.cpp:147-184` (same pattern in `flushPcm()`); `src/AudioStorage.cpp:82-88` (SD at fixed 4 MHz, `SD.begin(CS, SPI, 4000000)`, never retried at higher speed).
- **What the code does:** One service call = one `SD.read(want≤4096)` + in-place mono→stereo expansion + blocking `I2S.write()`, all while holding the playback mutex. 4096 B = 1024 stereo frames = 23.2 ms @ 44.1 kHz, 21.3 ms @ 48 kHz, 128 ms @ 8 kHz stereo; at 4 MHz SPI the read alone is ≥8 ms ideal plus FAT overhead.
- **Why it is a bug / impact:** Any SD stall (FAT seek, card latency) longer than the DMA drain time starves I2S → stutter/underrun/silence; there is nothing to absorb it. The README itself concedes the next step is "a prefilled ring buffer with independent SD-reader and I2S-writer tasks" (`README.md:178-183`).
- **Fix:** Prefilled ring buffer with independent SD-reader and I2S-writer tasks (the README's own stated next step), or at minimum double-buffer + non-blocking writes; measure genuine DMA underflow. Consider raising SD SPI speed after bench validation (do not just raise it blindly — validate the A1S SD wiring).

### High

#### F06 — High — P4 does a full SD asset scan on every single sound play (and on every emergency retry)
- **File:** `firmware/stage-engine-p4/ShowduinoStageEngineP4/src/StageAudio.cpp:771` (`playInternal()` calls `scanAssets()` unconditionally before `openSystemWav()`); also `:936` (`stageAudioStartEmergency()`), `:1001-1004` (5 s emergency retry loop), `:839` (`stageAudioBegin()`).
- **What the code does:** `scanAssets()` (`:231-`) does `exists()` + `open()` + full `parseWav()` (header + chunk walk + first-64-bytes read) for **all 8** system sounds, twice for Emergency (search dirs + fallbacks), synchronously in the command-handling path.
- **Impact:** Every BEEP/ACCEPTED/ERROR (including deploy begin/commit beeps) stalls `loop()` for multiple SD transactions; during emergency retry it does this every 5 s while the latch is active. Directly feeds F04 stutter and delays emergency-sound start.
- **Fix:** Scan once at boot and on SD remount / explicit `stageAudioRefreshAssets()`; cache resolved paths; `playInternal()` should only re-validate the single requested file (or trust the cache and fail fast on open error).

#### F07 — High — Ambience and system audio both loop `emergency.wav` concurrently, unsynchronised
- **Files:** `firmware/stage-engine-p4/ShowduinoStageEngineP4/src/StageAmbience.cpp` (`stageAmbienceOnEmergency(true)` → `play(PATH_SYSTEM_EMERGENCY_WAV, loop=true)`); `firmware/stage-engine-p4/ShowduinoStageEngineP4/src/StageAudio.cpp` (`stageAudioStartEmergency()`); both invoked from `ShowduinoStageEngineP4.ino:414-415` (`triggerEmergency()`).
- **What the code does:** Two independent file handles, two I2S channels (ES8311 + PCM5102A), same SD file, both looping, no shared clock. Ambience emergency volume is forced to 100; system volume is the user setting. On clear, ambience does **not** resume the previous soundtrack.
- **Impact:** Echo/phase-doubling of the emergency announcement (two outputs playing the same WAV out of phase), doubled SD read load during the most critical moment, and a confusing failure mode where one path works and the other is silent.
- **Fix:** Decide a single owner for the emergency announcement (recommend: system ES8311 only) and make the other path mute/stop without playing the file; or, if dual output is intentional, drive both from one shared PCM source with a common clock.

#### F08 — High — `pending` never times out; a lost cue leaves the Audio Node stuck in `PENDING` forever
- **File:** `firmware/stage-engine-p4/ShowduinoStageEngineP4/src/nodes/AudioNodeLink.cpp` (`pending` cleared only by STARTED/COMPLETED/FAILED/PAUSED/IDLE/VOLUME/EMERGENCY reports or offline; offline clears it after 8 s — the only exit). `AUDIO:ACCEPTED:` sets `pending=true`; if the subsequent STARTED/COMPLETED frame is lost, `pending` stays true and `lastLife` stays `PENDING`.
- **Impact:** The Director UI shows a cue that may or may not be playing; the operator cannot tell whether audio is playing; a second cue is still sent (no gating on `pending`), so state diverges further.
- **Fix:** Store `pendingSinceMs` when setting `pending`; in `audioNodeLinkLoop()`, if `pending` for >1000 ms with no report, re-request `AUDIO:NODE:STATUS` (or re-send the command once) and, after a second timeout, clear `pending` and publish `lastLife=TIMEOUT`.

#### F09 — High — `I2S.write()` returning 0 (or odd) kills the whole track instead of retrying
- **Files:** `firmware/audio-node-esp32-a1s/ShowduinoAudioNode/src/AudioPlayback.cpp:417-432` (WAV write loop) and `:296-308` (loop-gap write); `src/AudioMp3Playback.cpp:163-172` (`flushPcm()`).
- **What the code does:** Any `part==0` → `I2S write failed` → close file, end I2S, `FAILED`. (Short writes *are* retried correctly at `AudioPlayback.cpp:416-437`.)
- **Impact:** A transient DMA-full/timeout turns a momentary stall into silence for the rest of the cue — for both WAV and MP3.
- **Fix:** Retry with a bounded timeout/back-off on `0` returns; only fail after e.g. 50–100 ms of no progress, and count it separately from a hard I2S error.

#### F10 — High — UART disconnect / ESP-NOW loss: show continues, nothing is queued, no resync
- **Files:** `firmware/stage-engine-p4/ShowduinoStageEngineP4/ShowduinoStageEngineP4.ino:262-267` (`serviceCommsLink()` only flips `sCommsLinkUp` after 8 s); `firmware/s3-comms-controller/ShowduinoS3CommsController/src/ProtocolBridge.cpp` (P4-alive/Director-online are log-only, except `protocolBridgeEmergencyActive()` returning false when P4 is dead; drop when no Director peer).
- **What the code does:** No pause/stop on link loss, no outbound queue on either side, no snapshot/state-request handshake on reconnect. Timeline cues fired during an outage are lost permanently (`TimelineEngine.h:103-110` `StartAt()` skips earlier cues; there is no replay).
- **Impact:** Show runs deaf (Director cannot stop it) or silent (cues dropped); after reconnect the Director's view of node state is stale until the next 3 s forced republish / 2 s keepalive.
- **Fix:** On P4 link loss >8 s, pause the timeline (or at least publish `LINK_LOST` and stop firing new audio cues); add a bounded outbound queue on the S3 for the outage window; on reconnect, have the S3 request and the P4 send a full state snapshot before resuming.

#### F11 — High — SHDO audio clips are never checked for file existence, format, or location
- **Files:** `protocol/showduino_shdo.h:922-970` (`shdoCompileAudio()` audio-node branch: only `!file[0] || strstr(file,"..")`); `:≈1360-1380` (raw `command` clips bypass even that — `AUDIO:NODE:PLAY:../../x.wav` or a nonexistent file compiles fine); `firmware/stage-engine-p4/ShowduinoStageEngineP4/src/ProductionFormat.cpp` (`parseCue()`: AUDIO cues only need the `AUDIO:NODE:` prefix); `firmware/stage-engine-p4/ShowduinoStageEngineP4/src/ProductionDeploy.cpp` (`handleCommit()` persists on compile success).
- **What the code does:** No existence check against the Audio Node inventory, no `.wav`/`.mp3` check, no root check (an absolute path outside `/showduino/audio` compiles), no check that the file is in the node's inventory. The P4 path-string check happens only at cue-fire time; the node's `FILE_NOT_FOUND` arrives asynchronously or never.
- **Impact:** A production deploys, reports `Complete` (and plays the Complete sound), and every audio cue fails silently at showtime. The failure is discovered live, not at deploy.
- **Fix:** At deploy/commit time, validate each audio-node file with `showduino_audio_resolve_asset_path()` (the same validator the P4 uses at fire time) and reject the deploy on `BAD_PATH`; warn/reject when the file is not in the node's last-reported inventory (see F22 — inventory paging must be fixed first); at minimum, surface "file not verified against node inventory" in the deploy response.

#### F12 — High — MP3 dependency is unpinned and MP3 is experimental/unvalidated (see §1.2)
- **Files:** `firmware/audio-node-esp32-a1s/README.md:101-110` (ESP8266Audio 2.4.1 required only in prose, GPL-3.0 warning); no `platformio.ini`/`library.json` anywhere in the repo.
- **Impact:** A clean checkout does not declare or enforce the decoder version; a different ESP8266Audio version may not compile or may change libmad behaviour. No real MP3 decode test exists (mocks only); bench record says MP3 hardware playback is not yet passed.
- **Fix:** Pin ESP8266Audio 2.4.1 (and the ESP32 core) in a build manifest; add a hardware bench gate for MP3 before using it in a show; keep MP3 out of the emergency asset until validated.

### Medium

#### F13 — Medium — MP3 early-EOF misclassification + no MP3 loop gap; MP3 position is in compressed bytes, not ms
- **Files:** `firmware/audio-node-esp32-a1s/ShowduinoAudioNode/src/AudioPlayback.cpp:265-282` (`bad = lastError || (sDataPos+4096 < sDataBytes)` — a decode failure in the final 4096 compressed bytes is reported as clean `COMPLETED`); `sRepeatGapMs` is never consulted on the MP3 path, so MP3 loops restart immediately with no gap option (WAV loop gap exists at `AudioPlayback.cpp:306-341` but is unreachable for normal cues — only the emergency asset passes a non-zero gap, `AudioCommand.cpp:264-265`); `src/AudioMp3Playback.cpp:254-256` (`audioMp3Position()` = `AudioFileSourceSD::getPos()`, i.e. compressed bytes; `Duration()` = file size).
- **Impact:** A corrupt MP3 tail is reported as success; MP3 loops have an unmeasured gap (likely 100s of ms, full decoder restart); `AUDIO:STATUS` position/duration for MP3 are meaningless as time.
- **Fix:** Treat any decoder `!alive` with error as failure regardless of position; implement the MP3 loop gap (or explicitly document MP3-loop-has-no-gap); add a bitrate-based elapsed-time estimate for MP3, or document the units on the wire.

#### F14 — Medium — `ACCEPTED` is sent before the file is known to play; start failure then double-reports `FAILED`
- **File:** `firmware/audio-node-esp32-a1s/ShowduinoAudioNode/src/AudioCommand.cpp:200-218` (sets LOADING, sends `AUDIO:ACCEPTED`, *then* calls `audioPlaybackStart()`; on failure sends `FAILED` with a heuristic mapping `strstr(err,"FILE") ? FILE_NOT_FOUND : UNSUPPORTED` — e.g. `I2S begin failed` misreports as `UNSUPPORTED`); `AudioPlayback.cpp:170,182,199,206` (`audioPlaybackStart()` sets `sFailed=true` on every failure path) and `AudioCommand.cpp:760-768` (`audioCommandService()` then consumes that flag and sends a **second** `AUDIO:FAILED:<seq>:UNSUPPORTED`, hard-coded, losing the real reason).
- **Impact:** The Director sees ACCEPTED for a cue that never plays, then two FAILEDs with different (and wrong) reasons.
- **Fix:** Send `ACCEPTED` only after `audioPlaybackStart()` succeeds (or send no `ACCEPTED` and only `STARTED`/`FAILED`); clear/consume `sFailed` in `startAsset()`'s failure path; map failure from an enum, not `strstr`.

#### F15 — Medium — No ESP-NOW sequence deduplication on the Audio Node; duplicate/out-of-order PLAY restarts or resurrects cues
- **Files:** `firmware/audio-node-esp32-a1s/ShowduinoAudioNode/src/EspNowNodeTransport.cpp:39-61,177-205` (queues: normal 16, emergency 8, FIFO, ≤4 normal / ≤8 emergency per `loop()` pass; no seq tracking); `src/AudioCommand.cpp:440-480`. Normal-queue overflow silently drops (`sRej++`); emergency-queue overflow latches `EMERGENCY:STOP` and resets both queues — fail-safe biased, but it can also discard a queued `EMERGENCY:CLEAR`. Reports are fire-and-forget; `report()` ignores `audioEspNowSend()`'s return (`AudioCommand.cpp:56-76`).
- **Impact:** A duplicate PLAY restarts the cue from the top; a stale PLAY replayed after STOP replays it. (Same root cause as F01, node-side instance.)
- **Fix:** Track last-seen sequence per sender, drop `seq <= lastSeq` (wrap-aware) for idempotent commands, and/or make PLAY idempotent when the same asset+seq is already playing.

#### F16 — Medium — WAV rates 11025/12000/24000 Hz rejected, inconsistently with MP3; WAV parser edge cases
- **Files:** `protocol/showduino_audio_node.h:681-695` (`wav_pcm_ok` omits 11025/12000/24000) vs `src/AudioMp3Playback.cpp:31-39` (accepts them). `src/AudioPlayback.cpp:57-92` (`parseWav()`): RIFF size, `fmt` byteRate/blockAlign, `data` size vs actual file size unchecked; `fmt` size >16 seeks `sz-16` **without odd-size padding** (`:72`) — an odd-size fmt chunk misaligns the next header by 1 byte; `seek()` return values ignored; a lying `data` size (e.g. `0xFFFFFFFF`) is accepted and only fails at physical EOF; truncated files are not detected up front (`sDataBytes` is taken on trust from the header, `:84`).
- **Impact:** Common 11.025 kHz assets fail as `unsupported WAV`; malformed/truncated WAVs fail mid-stream instead of at load.
- **Fix:** Add 11025/12000/24000 to `wav_pcm_ok` (after confirming ES8388/I2S handles them) or document the asymmetry; check every `seek()` return, clamp `sDataBytes` to `f.size() - dataStart`, fix the odd-size fmt skip, reject `sDataBytes==0` at start (see also F17).

#### F17 — Medium — Empty (0-byte `data`) WAV in Loop mode spins forever, never completes
- **File:** `firmware/audio-node-esp32-a1s/ShowduinoAudioNode/src/AudioPlayback.cpp:324-360`: `remain==0` + `sLoop` + no gap → `seek(sDataStart)`, `sDataPos=0`, next tick repeats identically. State stays LOOPING, `sDone` never increments, Director waits forever. (Non-loop 0-byte file completes immediately, which is fine.)
- **Fix:** Reject `sDataBytes==0` in `parseWav()`/start, or treat zero-length loop as `FAILED`.

#### F18 — Medium — UART framing has no checksum; buffer sizes mismatch at every hop
- **Files:** S3 `LINE_MAX=180` vs P4 `CMD_MAX=240` vs ESP-NOW `command[96]`; P4 RX buffer **1024** vs S3 RX buffer **32768**; `firmware/s3-comms-controller/ShowduinoS3CommsController/src/CommsUart.cpp:71-` (over-long/non-printable lines dropped, counted only in `sDropped`, no log); `firmware/stage-engine-p4/ShowduinoStageEngineP4/ShowduinoStageEngineP4.ino:1539-1580` (`inputBuffer` cleared on overflow with only a log line).
- **Impact:** A single bit error that stays printable (e.g. `PLAY`→`PLAX`) passes the printable-ASCII check and is dispatched as an unknown command (or a valid-looking wrong command); a burst longer than the P4's 1024-byte RX buffer is silently truncated with no flow control; long `ROUTE:`/`STATE:` lines (>180 chars) from P4 are dropped by the S3 with no log.
- **Fix:** Add a per-line checksum (e.g. `*<hex-crc8>` suffix) on the S3↔P4 UART and reject mismatches with a counted/logged error; align `LINE_MAX`/`CMD_MAX`/RX buffers (recommend 256 everywhere, P4 RX buffer ≥4096); log `sDropped` transitions.

#### F19 — Medium — `Serial1.flush()` on every routed line, under a mutex held with infinite timeout
- **Files:** `firmware/s3-comms-controller/ShowduinoS3CommsController/src/CommsUart.cpp:39-70` (`commsUartLockTx()` uses `portMAX_DELAY`; `WriteLine/WriteBytes/WriteLineAndBytes` flush while holding the lock); `firmware/stage-engine-p4/ShowduinoStageEngineP4/ShowduinoStageEngineP4.ino:310-313` (`stageCommsSendLine()` flushes per line).
- **Impact:** At 115200 baud a 180-char line costs ~16 ms of blocking flush. ESP-NOW RX callbacks run on the Wi-Fi task — a callback that calls `commsUartWriteLine()` while the mutex is held blocks the Wi-Fi task until the flush completes. Emergency fanout of 5+ lines costs ~80 ms of blocking.
- **Fix:** Remove `flush()` from the hot path (rely on the UART TX FIFO + a periodic flush, or flush only after a batch); replace `portMAX_DELAY` with a bounded timeout (e.g. 50 ms) and count/lock-fail instead of blocking forever; batch the emergency fanout under a single lock hold without per-line flush.

#### F20 — Medium — `TimelineEngine` fires bursts synchronously over a flushing UART; timing drifts; P4→S3 `ROUTE:` line can be silently truncated
- **Files:** `firmware/stage-engine-p4/ShowduinoStageEngineP4/TimelineEngine.h` (`service()` dispatches all due cues in one call; `StartAt()` skips earlier cues, never replays); `firmware/stage-engine-p4/ShowduinoStageEngineP4/src/nodes/AudioNodeLink.cpp` (`route()`: `snprintf(line,180,...)` with no return-value check — truncation is currently unreachable from a valid 96-char ESP-NOW command, but reachable from long local/USB/timeline commands, P4 `CMD_MAX` 240).
- **Impact:** SHDO deliberately emits volume + play (+ stop) at the same timestamp; `service()` sends them back-to-back, each paying a UART println+flush (~1–16 ms). The timeline clock is `millis()`-anchored, so the burst's own transmission delay pushes subsequent cues late, with no catch-up and no record of how late a cue fired. A truncated `ROUTE:` line can be forwarded as a garbled command (the S3 parser's fall-through forwards the digits as part of the command).
- **Fix:** Timestamp cues at dispatch and log lateness (`firedMs - timeMs`); send the burst without per-line flush (single flush at end of `service()`); check `snprintf()`'s return in `route()` and drop + log instead of sending when truncated; in `handleP4Route()`, require the `:` after the sequence digits, otherwise drop and count the line.

#### F21 — Medium — Lamp Node: file-list check is dead code; TX queue drops silently; WebUI bypasses the show-control lock
- **Files:** `firmware/s3-lamp-node/ShowduinoS3LampNode/src/LampAudio.cpp:33,144,206,294-295` (`noteExpectedFile()` sets `sExpectedSeen` from the boot `L` reply, but nothing ever reads it; `lampAudioFileQueryStatus()` always returns the literal `"LIST"`); `:17-18,127-136,248-255` (6-deep TX queue, silent drop, no retry; `lampAudioPlay()` sets `sCurrent`/`sLastSound` *before* `enqueuePlayFile()` can fail, so the engine believes the sound is playing and will not retry); `src/LampWeb.cpp:591-720` (only `vol`/`brightness` check `showduino_lamp_web_may_control()`; `id`/`name`, blow thresholds, flame parameters, motion config and calibrations are applied while SHOW_CONTROLLED, and an ID change retitles the SoftAP mid-show; `lampEngineSetBrightness((uint8_t)v)` at `:624` casts a JSON `long` to `uint8_t` *before* clamping, so e.g. 300 → 44, −1 → 255→clamped 100).
- **Impact:** WebUI/status can never report a missing WAV before showtime; the first symptom is silence or `NoFile` mid-show. A rapid strike→ignition→loop sequence plus the 40 ms/message pump can lose the stop. A mid-show ID change breaks P4 routing.
- **Fix:** Expose `sExpectedSeen` (bitmask vs the 4 V1 files) in status/JSON and surface `NO_FILE:<fat>` persistently; return/report play failure to the engine (do not latch `sLastSound` on failure), log dropped queue entries, retry once on next tick; gate the whole config POST on `may` (except diagnostics) and clamp the `long` to range before narrowing. Note: Lamp WAV format (sample rate/bit depth/channels) is not specified anywhere in the repo — verify against the Adafruit Audio FX board datasheet before commissioning files.

#### F22 — Medium — Audio inventory is fetched one file per page, so deploy-time verification and UI are effectively blind
- **Files:** `protocol/showduino_audio_node.h:30-31` (`SHOWDUINO_AUDIO_INV_PER_PAGE 1`, `SHOWDUINO_AUDIO_INV_MAX 48`); `firmware/stage-engine-p4/ShowduinoStageEngineP4/src/nodes/AudioNodeLink.cpp:250-252` (inventory requested every 15 s, one page at a time); `publishExtra()` publishes at most 1 inventory entry.
- **Impact:** With 48 files, a full inventory takes 12 minutes at the 15 s poll rate, and the P4 only ever holds one entry. F11 cannot be fixed by "check inventory at deploy" without first fixing this; operators cannot see the node's library in any reasonable time.
- **Fix:** Raise `INV_PER_PAGE` (e.g. 16–24, within the 96-char ESP-NOW command limit — ~8–12 short filenames per frame is realistic) and fetch pages back-to-back on ANNOUNCE until `inventoryTotal` is covered, caching the full list on the P4.

#### F23 — Medium — Deploy persist is not atomic; a crash mid-commit leaves a mismatched live pair
- **File:** `firmware/stage-engine-p4/ShowduinoStageEngineP4/src/ProductionStore.cpp:326-390` (`persistRuntimeFiles()` writes staging, then live `manifest.json`, then live `timeline.json` directly); `writeText()` opens with `FILE_WRITE`, truncating the live file before writing.
- **Impact:** Power loss between the two live writes (or a short write) leaves a new manifest with an old timeline, or a truncated live file, with no backup. The next `PRODUCTION:LOAD` loads a mismatched pair (wrong cues for the named show) or fails to parse; the previous good production is unrecoverable from the device.
- **Fix:** Write both files to staging, close, then rename staging→live (or rename each file over the live one — manifest last, as the commit marker), keeping the previous live pair as `.bak` until the next successful `scan()`.

#### F24 — Medium — P4 ambience accepts any sample rate; SHDO volume out-of-range silently becomes 100; ambience subdirectories rejected
- **Files:** `firmware/stage-engine-p4/ShowduinoStageEngineP4/src/StageAmbience.cpp` (`wavOpen()`: only `!sampleRate` is rejected); `protocol/showduino_shdo.h:348-352` (`shdoClampU32()` returns `fallback` when out of range, not the clamped bound — `volume: 101` or `999` silently becomes 100); `protocol/showduino_ambience_command.h` (ambience path charset excludes `/` after the base, so `subdir/rain.wav` fails and the whole deploy is rejected with `SHDO_UNSUPPORTED_ACTION`).
- **Impact:** Wrong-speed/pitched ambience with no error; an authoring error (e.g. volume in 0–255 scale) is silently reinterpreted as full volume.
- **Fix:** Apply the same 32/44.1/48 kHz whitelist in `wavOpen()`; make `shdoClampU32()` actually clamp, or reject out-of-range volume at parse time; allow `/` in ambience paths (with `..` still rejected) or document the flat-directory restriction.

#### F25 — Medium — Pixel Node: emergency flag lost on uninitialised line; blackout flashes black during emergency; COUNT 1–9 silently becomes 10
- **Files:** `firmware/shared-pixel/ShowduinoPixelEngine.cpp:475-484` (`pixelEngineOnEmergency(true)`: if `!sReady` and `sConfiguredCount>0`, `if (!pixelEngineBegin()) return;` *before* `sEmergency=active;` — an emergency arriving on an uninitialised/failed line is dropped, no white, no latch); `:460-472` (`pixelEngineBlackout()` clears the frame and writes black even while `sEmergency` is true; white returns only on the next 250 ms refresh, so a grant/blackout during emergency produces a black flash of up to 250 ms); `:443,454,665` + `protocol/showduino_pixel_defaults.h` (`showduino_pixel_boot_count()` returns 10 for any stored value `<10` (or `>max`, or 0) — `PIXEL:COUNT:3` replies `PIXEL:COUNT:OK:10`; `pixelEngineApplyPersisted()` auto-initialises 10 px at boot, contradicting the README commissioning step "Boot: `PIXELS: 0`, `LINE: NOT INITIALISED`").
- **Impact:** Missed emergency white on a pixel line; a visible black flash during emergency; a commissioned 3-pixel line lights 10 pixels.
- **Fix:** Port the two fixes already present in the Audio Node copy (`AudioPixelEngine.cpp`): set `sEmergency` before the `Begin()` attempt, and render emergency white in `pixelEngineBlackout()` when `sEmergency`. Make `boot_count()` return the stored value when `1<=n<=max`, return 0 for uncommissioned, and only auto-init when a valid count was explicitly commissioned; reply with the count actually applied.

#### F26 — Medium — Pixel Node: 512 px frame cost leaves almost no headroom; per-pixel `random()` in the hot loop
- **Files:** `firmware/shared-pixel/ShowduinoPixelEngine.cpp:83-89,534-535` (`writeFrame()` loops `sCount` × `setPixelColor()` then `Adafruit_NeoPixel::show()` — interrupts disabled, ~15.4 ms at 512 px — inside a 20 ms frame gate, so the effective loop period is ~35 ms+ at max count, plus OLED and WebUI); `renderSegment()` (`Fire` calls `random()` 3× per pixel per frame; `Candle`/`Flicker`/`Sparkle`/`Glitch` similar — >1,500 `random()` calls per frame at 512 px).
- **Impact:** Frame rate slips well below 50 fps at 512 px and ESP-NOW RX is delayed during `show()`. (The Audio Node's RMT-based `AudioPixelOutput.cpp` avoids the interrupt blackout — the C3 shared engine should adopt it.)
- **Fix:** Use the RMT-based output already proven in `AudioPixelOutput.cpp` for the C3 line, or lower the frame rate / cap the count when latency matters; pre-compute a small noise table per frame or use a cheap xorshift per pixel.

#### F27 — Medium — Cross-node: ESP-NOW handling runs in the Wi-Fi receive callback; owner-edge flags are one-shot and racy; NVS writes on the show path
- **Files:** S3 Lamp `src/EspNowLampTransport.cpp:86`, C3 Pixel `src/EspNowPixelTransport.cpp:90` (`onRx()` calls `sHandler(...)` directly; the handler runs the full protocol, `String` allocation/splitting, `Serial` logging, NVS writes and a synchronous `esp_now_send()` reply). `protocol/showduino_node_ownership.h:122-124` (`showduino_owner_apply()` clears `lostAuthority/enteredShow/enteredStandalone` at the start of *every* call; `*ProtocolService()` does `OwnerTick(); onOwnerEdges();`, but `*ProtocolApply()` from the callback also calls `OwnerApplyEvent(KEEP/GRANT)`, which can clear a just-set `lostAuthority` before `loop()` reads it — the fail-safe extinguish/blackout then never fires and a stale flame/FX stays lit; MOSFET avoids this with a recursive mutex, Lamp/Pixel/Emergency do not). NVS writes on every Lamp IGNITE/FX/SOLID (brightness), Pixel `COUNT/BRIGHTNESS`, MOSFET every level/pulse/fade.
- **Impact:** Blocking the Wi-Fi task delays subsequent ESP-NOW RX and jitters show frames; a missed owner-edge leaves a flame or pixel effect lit after authority loss; flash writes are slow, block the caller, and wear NVS.
- **Fix:** Queue the packet (fixed ring, no `String`) and process it in `loop()`; send replies from `loop()`. Make edge latching (set-only, consumed by `loop()` under a lock/mutex) or derive fail-safe from `mode + lastGrantMs` in `loop()`. Write config only on commissioning/WebUI change, debounce/coalesce, never in the ESP-NOW callback.

#### F28 — Medium — C3 Emergency Node: `PIXEL:EMERGENCY_CLEAR` reports success without clearing; BOOT-hold spams ANNOUNCE
- **Files:** `firmware/c3-emergency-node/ShowduinoC3EmergencyNode/src/EstopPixelProtocol.cpp:111-120` (if `pixelEngineEmergency()` is true, the handler does *not* call `pixelEngineOnEmergency(false)` or blackout — it just reports `PIXEL:IDLE`; the line stays white while the caller believes it is cleared); `src/EmergencyProtocol.cpp:96-102,199,240` (`emergencyProtocolTryLocalRearm()` is called on every `loop()` while the rearm button is held >800 ms, and `machine_rearm()` returns 1 when already NORMAL, so it logs + announces several ESP-NOW frames continuously).
- **Fix:** Call `pixelEngineOnEmergency(false); pixelEngineBlackout();` in the clear handler, or reply `PIXEL:REJECTED:EMERGENCY_ACTIVE` if a pixel-only clear is not permitted. Call rearm only on the press edge, or only when `latched` is true.

#### F29 — Medium — Audio Node: PAUSE/RESUME failures are silent; fade-in race; codec failure after boot never faults the node; `showduino_audio_on_comms_timeout()` is dead code
- **Files:** `firmware/audio-node-esp32-a1s/ShowduinoAudioNode/src/AudioCommand.cpp:548-566` (if `audioPlaybackPause()/Resume()` returns false, nothing is sent — the Director cannot distinguish "paused" from "ignored"); `:206,232-235` (`startAsset()` starts playback, *then* sets volume 0 and starts the fade — the pri-4 playback task can emit the first block(s) at the old volume); `src/AudioCodec.cpp:164-188` (volume/mute return bools; callers ignore them; `sReady` is never cleared on a mid-run I²C failure, so playback continues silently at the wrong volume/mute state); `protocol/showduino_audio_node.h:655-662` (`showduino_audio_on_comms_timeout()` exists and is host-tested, but has no caller in the Audio Node firmware — comms-loss stop relies solely on ownership-grant expiry, 8 s).
- **Impact:** Silent pause/resume failures; a loud first blip on fade-in; silent wrong-volume playback after an I²C fault; a dead Director could leave audio playing if the grant path ever diverges from actual ESP-NOW RX freshness.
- **Fix:** Send `AUDIO:FAILED:<seq>:BAD_COMMAND` on the false pause/resume branch; set codec volume to 0 (or mute) *before* `audioPlaybackStart()`; on I²C failure set a codec fault, surface it in `STATUS`, and retry/mute-safe the output; call `on_comms_timeout()` from `audioCommandService()` using `audioNodeStateLastCommsMs()` + `commsTimeoutMs` (5000 ms).

#### F30 — Medium — SD removal during playback: late detection + `SD.end()` while the playback file is open; task/mutex creation unchecked
- **Files:** `firmware/audio-node-esp32-a1s/ShowduinoAudioNode/src/AudioStorage.cpp:169-196` (`audioStorageLoop()` returns early while playing/paused, so removal is only noticed on read failure or at track end); `:131-136` (`unmountCard()` calls `SD.end()` while `sFile` may still be open, and `AudioCommand.cpp:769-775` then calls `stopPlaybackClear()` → `sFile.close()` on the ended filesystem — order/behaviour unverified); `src/AudioPlayback.cpp:134-136` (`xTaskCreatePinnedToCore()` return unchecked, no task handle, no stack watermark; same for `xSemaphoreCreateMutex()` `:132-133` — creation failure is silent yet `audioPlaybackBegin()` returns `true`, so the node never services audio while reporting IDLE/PLAYING).
- **Fix:** On removal, stop playback *before* `SD.end()` (or make `unmountCard()` close the playback file first via a callback); poll card presence even during playback, or fail fast on the first short read. Check both returns, set fault state (`SHOWDUINO_AUDIO_FAIL_FAULT`) and refuse `PLAY` if the task/mutex is absent; log `uxTaskGetStackHighWaterMark()` in diagnostics.

### Low

#### F31 — Low — Assorted reporting / robustness nits (verified in code)
- **P4 audio diagnostics not surfaced to the Director:** `StageAudioStatus` (codec, I2S, SD, `wavPresent`, `lastError`, `playbackFailed`, `I2sBytesWritten`, `emergencyLoopCount`) is available locally but is not part of any periodic Director frame (`StageAudio.cpp:1103-`, `stageAudioPrintStatus()` prints to USB Serial only). A missing `emergency.wav` is only visible via USB. *Fix:* include a compact P4-audio health token in the existing periodic state publish.
- **Audio Node status has no position/duration/format/rate:** wire `STATUS:<state>:V<vol>:<rel>:<fault>` carries none of these; they exist only on serial (`POS`, `BYTES`, `underruns`, `SD_READ_MAX_US`, `I2S_WRITE_MAX_US`). `underruns` counts failed I2S writes, not hardware DMA underflows (`AudioPlayback.cpp:421`). *Fix:* add position/format/rate/underrun to the wire STATUS (and to Web `/api/status`).
- **No DMA configuration on the Audio Node:** no `dma_buf_count/len`, timeout, or `i2s_config_t` anywhere; `AudioPlayback.cpp:114` only *asserts* `I2S.write()` "blocks/yields on DMA backpressure". WAV EOF `sI2s.end()` (`:352-357`) may discard the queued tail; PAUSE lets DMA drain, so audible pause lags the command. *Fix:* pin explicit DMA settings, drain/wait for DMA empty before `end()` on EOF, and document measured pause/stop latency on the bench.
- **Lamp volume is a stub:** `LampAudio.cpp:304-310` — `lampAudioSetVolume()` ignores its argument and sets `sErr="AMP_GAIN"`; `lampAudioVolume()` always returns 0; the NVS `vol` (default 18) is never read by `LampAudio`. WebUI volume therefore does nothing. *Fix:* remove the control/storage or implement Audio FX `+`/`-` relative volume.
- **Lamp boot Jewel test blocks the flame ~900 ms:** `LampEngine.cpp:378-389,643` — 5-step × 180 ms R-G-B-W-OFF test; `lampEngineService()` returns early while it runs, so an IGNITE in that window changes state/audio only after the test ends. *Fix:* skip/abort the boot test on first theatrical command.
- **Pixel `Fire` ignores configured colours; `CustomSequence` has a dark third step; flicker floor underflow if intensity >141:** `ShowduinoPixelEngine.cpp` `renderSegment()`. *Fix:* document, or make Fire tint `seg.primary`, give step 2 a defined colour, and clamp intensity to 100 with a signed intermediate.
- **Pixel re-INIT wipes segments:** `pixelEngineBegin()` resets all 16 segments to defaults; a `PIXEL:INIT` after segments were configured silently drops them, and `Begin()` ignores the return of `sStrip->begin()` yet sets `sReady=true`. *Fix:* preserve segment state across re-init (or document that INIT resets segments) and fail `Begin()` if the strip does not start.
- **C3 Lamp (superseded):** `LampEffects.cpp:132` LOW_FUEL timing re-rolls every tick; `:264` same pattern; `headlampBeam` never moves (comment admits it); `LampEngine.cpp:124-126` `lampEngineTest()` passes out-of-range parameters (speed 0, intensity 255, silently ignored); OLED failure → `FAULT` and the node never enters SEARCHING, even though the Jewel/ESP-NOW path is healthy (`lampEngineBegin()` always returns `true`, so the fault branch is unreachable the other way). *Fix (only if revived):* draw the next interval once when toggling; advance `beamPosition`; demote OLED failure to degraded status.
- **Relay (retired):** `ShowduinoRelayNodeEsp32.ino:188,303` — `pulseRelay()` does `setRelay(ON); delay(pulseMs); setRelay(OFF);` (1–60,000 ms) from `onEspNowReceived()`; during that window no ESP-NOW RX, no status, no emergency stop is processed. Invalid channel still incurs the blocking delay. No NUL-termination check on `command` (only `len == sizeof(packet)`). *Fix (only if revived):* non-blocking pulse with a deadline in `loop()`; validate channel before any delay; use the shared validator.
- **Shared helpers:** `NodeConfig.cpp` — NVS failure is silent and unreported; callers ignore `nodeConfigBegin()`'s return, so a node can boot with default ID `LAMP-01` / default 10 px and lose its commissioned identity after a reboot without any `FAULT`. *Fix:* check the return at boot, set a node fault + announce it. SoftAP password is `showduino` everywhere (`NodeSoftAp.cpp`, each `BoardConfig.h`), SSID predictable from ID/MAC — acceptable for bench, not for a public venue. Bare (unaddressed) commands are accepted by every node of that type (Lamp/Pixel/ESTOP pixel) — require the addressed form on the show path, or at least log bare commands as ambiguous.
- **SHDO / deploy nits:** `shdoClampU32()` (F24); deploy chunking has no per-chunk index and `BEGIN` silently kills an in-progress session (`ProductionDeploy.cpp`); Studio RAM timeline treats `AUDIO:NODE:PENDING:<seq>` as success (HTTP 200) even though the node has not started (`WebApiHandler.cpp:38-100`); `extractStudioTimelineBodyCommand()` parses `"cmd"` with naive `indexOf('"')` — an escaped quote breaks extraction (code-read only, unverified at runtime).
- **Audio Node nits:** `sErr` is 40 chars (`AudioPlayback.cpp:38`, `AudioMp3Playback.cpp:16`) — longer errors are truncated; `LINE` output enables both headphone and speaker DAC pairs but the PA is only on for `SPEAKER` (`AudioCodec.cpp:171-179` — README already flags headphone mapping as needing physical verification); `sStartLatencyMs` is never sent on the wire; Web/USB/local-button commands all use sequence 0, so their COMPLETED/FAILED echoes are indistinguishable; config load uses unbounded `readString()` (`AudioStorage.cpp:122-124`); record-test interruption leaves a header with zero sizes (`AudioInput.cpp:71-88`); MCLK is GPIO0 (BOOT strapping) and SD MOSI is GPIO15 (strapping) — hardware/bring-up risk, unverified from firmware alone, do not change without the A1S schematic.
- **Version-string drift:** C3 Emergency `BoardConfig.h` says 0.3.2, README says 0.3.0; MOSFET `BoardConfig.h` says 0.1.4-rc1, README says 0.1.2. Fix by generating the version from one source.

---

## 5. Verified non-issues (checked, no bug found)

- **S3 emergency priority double-send:** `onNodeCommand()` writes the priority line immediately *and* skips the normal write — no duplicate.
- **SHDO command truncation:** `shdoFormatCommand()`/`shdoAddCue()` deliberately return empty/reject on overflow rather than truncating a filename.
- **SHDO cue ordering:** compiled cues are stable-sorted by time with volume-before-play preserved at one timestamp.
- **Deploy CRC:** COMMIT verifies length + CRC32 before compiling; a corrupt upload cannot reach the compiler.
- **P4 local-audio rejection of attraction playback:** `AUDIO:PLAY`/`AUDIO:LOCAL:PLAY`/`AUDIO:SHOW:` are explicitly rejected (`REJECTED:AUDIO:LOCAL:ATTRACTION_FORBIDDEN`).
- **ESP-NOW packet validation:** desk packets check magic/version/exact size/NUL-termination; node packets check size/NUL-termination. There is no CRC, but the structural checks are present and correct.
- **Ambience emergency lock:** operator `AMBIENCE:*` commands are rejected while `emergencyBlocked`, and `stageAmbienceStop()` cannot interrupt the emergency announcement.
- **Audio Node emergency retrigger guard:** repeats while already EMERGENCY do not restart the emergency asset (`AudioCommand.cpp:484-499`).
- **Audio Node ESP-NOW emergency overflow:** emergency-queue overflow latches `EMERGENCY:STOP` and resets both queues (fail-safe biased).
- **WAV short-write handling:** the Audio Node retries short I2S writes at the correct byte offset, preserving every sample (`AudioPlayback.cpp:416-437`).
- **Mono expansion:** reverse in-place expansion is safe (`AudioPlayback.cpp:362-374`).
- **Lamp Audio FX transport:** non-blocking by design (queued UART, 1 message/40 ms, no `delay()`/wait-for-done).
- **Audio-node pixel engine (RMT):** already contains the P-2/P-3 fixes (emergency flag set before `Begin()`; blackout renders white while emergency) — port them to the shared-pixel engine.
- **MOSFET recursive mutex:** the MOSFET engine's lock discipline is better than Lamp/Pixel/Emergency — use it as the pattern for F27.

---

## 6. Suggested fix order

1. **F01 + F08 + F15** (ACK/retry, sequence checks, pending timeout) — the cue path is currently fire-and-forget.
2. **F02** (MOSFET fail-safe inversion) — safety; do not ship the node until fixed.
3. **F03** (silent emergency, wire-break supervision) — safety.
4. **F04 + F05 + F06 + F09** (audio task / ring buffer / stop scanning on every play / I2S-write retry) — the stutter root causes.
5. **F11 + F22** (deploy-time file validation, inventory paging) — stop deploying shows that cannot sound.
6. **F07** (single emergency-audio owner), **F18** (UART checksum + aligned buffers), **F23** (atomic persist), then **F10, F13, F14, F17, F19–F21, F24–F30**.
7. **F12 + §1.3** (pin ESP8266Audio, bench MP3) before any show use of MP3.

## 7. Bench checks that must pass before a live show (not provable from code alone)

- MP3 hardware playback: CBR 128/192/320 kbps, VBR, mono/stereo, 44.1/48 kHz, plus MP3 emergency interruption and STOP latency; WAV stutter test under load (512 px + web + deploy) with `SD_READ_MAX_US` / `I2S_WRITE_MAX_US` logged.
- Emergency: delete/corrupt `emergency.wav` on P4 and on the Audio Node and confirm the failure is audible/visible, not silent; cut the C3 Emergency button wire and confirm a fault (after F03).
- Cue loss: drop ESP-NOW frames (shield / distance) and confirm PLAY/STOP are retried and reported, not silently lost (after F01).
- MOSFET: remove authority (stop the P4 keepalive) with a channel ON and confirm it goes OFF and stays OFF across reboot (after F02).
- GPIO verification: C3 Emergency GPIO4, Lamp motion GPIO15, MOSFET output pins — all flagged unverified in the repo.
- DMA / `I2S.write()` / `I2S.end()` tail behaviour on the Audio Node, and ES8388 register values against its datasheet — inside the Arduino `ESP_I2S` library / codec, not this repo.
- Adafruit Audio FX required WAV format (sample rate / bit depth / channels) — not stated in the repo; verify against the board datasheet before commissioning Lamp files.

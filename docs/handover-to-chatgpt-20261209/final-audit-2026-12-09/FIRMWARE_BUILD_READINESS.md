HANDOVER ADDENDUM — 9 Dec 2026: the audit's statement that 'no firmware has ever been compiled anywhere in this programme' is SUPERSEDED by verified GitHub CI evidence: firmware PR #101 (open draft, head 8faac6b3c, 27 check-runs all success), Actions run 48072663279 (Bench firmware packages, 2026-12-08, success, 10/10 jobs — 9 targets + FastLED Director — 10 artifacts with SHA-256 digests), commit 8faac6b3c (merge with main, 512-cue V1 limit proposal, regression tests, GPIO25 doc correction). CI compilation is not bench verification: no evidence in this handover shows firmware flashed to hardware or passing a physical test.

---

# Showduino — Firmware Build Readiness

**Final cross-repository audit · 2026-12-09 · Audit only — no merges, pushes, deletes, or changes on GitHub; no tests or compiles run for this document**

**Repos / branches in scope:** firmware repo `sumkindafreak/new_showduino`, local clone `~/workspace/showduino-dev/new_showduino`.
**Baselines:** firmware main `3f17752` (8 Dec 2026, 18:21 UTC — timestamp-only bundle regen, no code change); local integration branch `muse/dev-integration-2026-12-07` HEAD `b846e95` (7 commits on base `c0c2ddff`); ChatGPT branch `chatgpt/release-integration-20261208` HEAD `c487d22`.
**Sources:** `working/firmware.md` (§5 FastLED inventory, §6 build readiness per target, §7 host tests re-run 2026-12-09), `working/chatgpt-branches.md` §3.1.2 (ChatGPT bench packaging), `~/workspace/showduino-dev/AUDIT_REFRESH_2026-12-09.md`, `~/workspace/showduino-dev/handover-docs/AUDIT_TRACKER.md`.

---

## 1. Headline — plain language

**NO target is compilation-confirmed. Not one.**

No firmware sketch has **ever** been compiled anywhere in this programme — not on main, not on either integration branch, not in CI, not on a bench. There is no Arduino toolchain in this VM at all: no `arduino-cli`, no ESP-IDF, no PlatformIO — only `g++`, `node` and `python3` (`which arduino-cli idf.py platformio` returns nothing).

**What "ready to attempt compilation" means:** the sketch source exists, the CI workflow pins a board (FQBN) and library versions for it, and the exact `arduino-cli` command to try is written down in §3 below. That is all it means. It is a starting point, not a result.

**What "compiled" means:** `arduino-cli compile` (or the equivalent CI job) has actually run against that sketch on a named commit, exited 0, and produced a `.bin`/`.elf` whose hash and flash size were recorded. **That has happened for zero targets.** Do not let anyone upgrade "ready to attempt" into "compiled" in a meeting, a handover note, or a release gate.

**Host-test C++ compilation under `g++` is NOT ESP32 firmware compilation.** The director suite (138 PASS) and production suite (536 PASS), re-run 2026-12-09 on branch `b846e95` (see §5), compile C++ *test harnesses* on a desktop with `g++`. They prove the shared protocol/compiler logic behaves as the tests expect on a PC. They say nothing about whether any sketch compiles for an ESP32, fits in flash, links against the ESP32 Arduino core, or runs on hardware. State this plainly whenever the 138/536 figures are quoted.

**Consequence:** bench testing cannot start until a toolchain exists and the first compile in §8 succeeds. Every bench phase (emergency first, always) is gated on compile + flash. The verdict remains **NOT READY** for a live show.

---

## 2. Per-target build readiness — all targets

All commands are run from the repo root. The compile pattern (from CI) is:

```sh
arduino-cli compile --jobs 2 --fqbn '<FQBN>' --warnings default \
  --build-property "compiler.cpp.extra_flags=-I$PWD/protocol -I<sketch>" \
  --build-property "compiler.c.extra_flags=-I$PWD/protocol -I<sketch>" \
  <sketch>
```

FQBNs and library pins below come from the CI workflows on main: `.github/workflows/active-arduino-builds.yml`, `remaining-active-node-builds.yml`, `s3-lamp-backend-checks.yml`, `fastled-backend-checks.yml`. Where a workflow pins a version, it is given; where it does not, no version is invented here.

| # | Target | Sketch path | CI-pinned FQBN | Key library dependencies (CI-pinned versions where given) | Exact local compile command (once a toolchain exists) | Current status |
|---|---|---|---|---|---|---|
| 1 | **P4 Stage Engine** | `firmware/stage-engine-p4/ShowduinoStageEngineP4` | `esp32:esp32:esp32p4:PSRAM=enabled,FlashSize=16M,ChipVariant=postv3` | esp32 core 3.3.12; no extra libraries in the CI matrix — uses in-tree `protocol/` + sketch sources | `arduino-cli compile --jobs 2 --fqbn 'esp32:esp32:esp32p4:PSRAM=enabled,FlashSize=16M,ChipVariant=postv3' --warnings default --build-property "compiler.cpp.extra_flags=-I$PWD/protocol -Ifirmware/stage-engine-p4/ShowduinoStageEngineP4" --build-property "compiler.c.extra_flags=-I$PWD/protocol -Ifirmware/stage-engine-p4/ShowduinoStageEngineP4" firmware/stage-engine-p4/ShowduinoStageEngineP4` | **NOT compiled.** Blocker: no toolchain in this VM; no CI run on either integration branch (both local-only/draft). Note: `.github/workflows/p4-stage-engine-build.yml` is dead (see §5) — the live P4 job is `active-arduino-builds.yml` ("Compile active P4"). |
| 2 | **Director S3 (8048S050)** | `firmware/director-esp32-8048s050/ShowduinoDirector8048S050` | `esp32:esp32:esp32s3:USBMode=default,CDCOnBoot=default,FlashSize=16M,PSRAM=opi,PartitionScheme=app3M_fat9M_16MB` | esp32 core 3.3.12; LVGL (workflow matrix `libraries`; `lv_conf.h` copied into the library directory — see §4); FastLED (ambient pixels, opt-in) | `arduino-cli compile --jobs 2 --fqbn 'esp32:esp32:esp32s3:USBMode=default,CDCOnBoot=default,FlashSize=16M,PSRAM=opi,PartitionScheme=app3M_fat9M_16MB' --warnings default --build-property "compiler.cpp.extra_flags=-I$PWD/protocol -Ifirmware/director-esp32-8048s050/ShowduinoDirector8048S050" --build-property "compiler.c.extra_flags=-I$PWD/protocol -Ifirmware/director-esp32-8048s050/ShowduinoDirector8048S050" firmware/director-esp32-8048s050/ShowduinoDirector8048S050` | **NOT compiled.** Blocker: no toolchain; LVGL version is not pinned by a version number in the evidence read — record the installed LVGL version at first compile (see §8 checklist) and do not assume it. |
| 3 | **Comms S3** | `firmware/s3-comms-controller/ShowduinoS3CommsController` | `esp32:esp32:esp32s3:USBMode=hwcdc,CDCOnBoot=cdc,FlashSize=8M,PSRAM=opi,PartitionScheme=default_8MB` | esp32 core 3.3.12; Adafruit NeoPixel 1.15.5, Adafruit BusIO 1.17.4, Adafruit GFX 1.13.0, Adafruit SSD1306 2.5.17 (per `remaining-active-node-builds.yml`) | `arduino-cli compile --jobs 2 --fqbn 'esp32:esp32:esp32s3:USBMode=hwcdc,CDCOnBoot=cdc,FlashSize=8M,PSRAM=opi,PartitionScheme=default_8MB' --warnings default --build-property "compiler.cpp.extra_flags=-I$PWD/protocol -Ifirmware/s3-comms-controller/ShowduinoS3CommsController" --build-property "compiler.c.extra_flags=-I$PWD/protocol -Ifirmware/s3-comms-controller/ShowduinoS3CommsController" firmware/s3-comms-controller/ShowduinoS3CommsController` | **NOT compiled.** Blocker: no toolchain; no CI run on either integration branch. |
| 4 | **Audio Node (A1S)** | `firmware/audio-node-esp32-a1s/ShowduinoAudioNode` | `esp32:esp32:esp32:PSRAM=disabled,FlashSize=4M,PartitionScheme=min_spiffs,FlashMode=dio,FlashFreq=40` | esp32 core 3.3.12; ESP8266Audio 2.4.1, Adafruit NeoPixel 1.15.5, FastLED 3.10.8 (FastLED-frame job only), Adafruit BusIO / GFX / SSD1306 as for Comms above | `arduino-cli compile --jobs 2 --fqbn 'esp32:esp32:esp32:PSRAM=disabled,FlashSize=4M,PartitionScheme=min_spiffs,FlashMode=dio,FlashFreq=40' --warnings default --build-property "compiler.cpp.extra_flags=-I$PWD/protocol -Ifirmware/audio-node-esp32-a1s/ShowduinoAudioNode" --build-property "compiler.c.extra_flags=-I$PWD/protocol -Ifirmware/audio-node-esp32-a1s/ShowduinoAudioNode" firmware/audio-node-esp32-a1s/ShowduinoAudioNode` | **NOT compiled.** Blocker: no toolchain. Note: MP3 decoder (`AudioMp3Playback.cpp`, `AudioGeneratorMP3`) is present in source; WAV-only production authoring stands until MP3 is physically verified (SUS-03, loop gap confirmed real, unfixed). |
| 5 | **Pixel Node (C3)** | `firmware/c3-pixel-node/ShowduinoC3PixelNode` | `esp32:esp32:esp32c3:CDCOnBoot=cdc,FlashSize=4M` | esp32 core 3.3.12; Adafruit NeoPixel 1.15.5 | `arduino-cli compile --jobs 2 --fqbn 'esp32:esp32:esp32c3:CDCOnBoot=cdc,FlashSize=4M' --warnings default --build-property "compiler.cpp.extra_flags=-I$PWD/protocol -Ifirmware/c3-pixel-node/ShowduinoC3PixelNode" --build-property "compiler.c.extra_flags=-I$PWD/protocol -Ifirmware/c3-pixel-node/ShowduinoC3PixelNode" firmware/c3-pixel-node/ShowduinoC3PixelNode` | **NOT compiled.** Blocker: no toolchain. |
| 6 | **MOSFET Node (ESP32)** | `firmware/mosfet-node-esp32/ShowduinoMosfetNode` | `esp32:esp32:esp32:PSRAM=disabled,FlashSize=4M,PartitionScheme=min_spiffs,FlashMode=dio` | esp32 core 3.3.12; Adafruit NeoPixel 1.15.5 (identifier pixels) | `arduino-cli compile --jobs 2 --fqbn 'esp32:esp32:esp32:PSRAM=disabled,FlashSize=4M,PartitionScheme=min_spiffs,FlashMode=dio' --warnings default --build-property "compiler.cpp.extra_flags=-I$PWD/protocol -Ifirmware/mosfet-node-esp32/ShowduinoMosfetNode" --build-property "compiler.c.extra_flags=-I$PWD/protocol -Ifirmware/mosfet-node-esp32/ShowduinoMosfetNode" firmware/mosfet-node-esp32/ShowduinoMosfetNode` | **NOT compiled.** Blocker: no toolchain. |
| 7 | **Lamp Node S3** | `firmware/s3-lamp-node/ShowduinoS3LampNode` | `esp32:esp32:esp32s3:USBMode=default,CDCOnBoot=default,FlashSize=8M,PSRAM=disabled` | esp32 core 3.3.12; FastLED backend selected by `-DSHOWDUINO_LAMP_USE_FASTLED=<0\|1>` (per `s3-lamp-backend-checks.yml`) — compile **both** variants; the `=1` variant is the FastLED one | `arduino-cli compile --jobs 2 --fqbn 'esp32:esp32:esp32s3:USBMode=default,CDCOnBoot=default,FlashSize=8M,PSRAM=disabled' --warnings default --build-property "compiler.cpp.extra_flags=-I$PWD/protocol -Ifirmware/s3-lamp-node/ShowduinoS3LampNode -DSHOWDUINO_LAMP_USE_FASTLED=1" --build-property "compiler.c.extra_flags=-I$PWD/protocol -Ifirmware/s3-lamp-node/ShowduinoS3LampNode -DSHOWDUINO_LAMP_USE_FASTLED=1" firmware/s3-lamp-node/ShowduinoS3LampNode` (repeat with `-DSHOWDUINO_LAMP_USE_FASTLED=0` for the legacy variant and record both) | **NOT compiled.** Blocker: no toolchain. |
| 8 | **Lamp Node C3** | `firmware/c3-lamp-node/ShowduinoC3LampNode` | **None — unverified.** No CI-pinned FQBN: no C3-lamp job exists in the workflows read; `fastled-backend-checks.yml` probes ESP32 / ESP32-S3 only. | esp32 core 3.3.12; Adafruit NeoPixel 1.15.5 (the largest legacy site — 26 hits in `LampEffects.cpp`; see §9) | **By analogy only — do not treat as pinned:** `arduino-cli compile --jobs 2 --fqbn 'esp32:esp32:esp32c3:CDCOnBoot=cdc,FlashSize=4M' --warnings default --build-property "compiler.cpp.extra_flags=-I$PWD/protocol -Ifirmware/c3-lamp-node/ShowduinoC3LampNode" --build-property "compiler.c.extra_flags=-I$PWD/protocol -Ifirmware/c3-lamp-node/ShowduinoC3LampNode" firmware/c3-lamp-node/ShowduinoC3LampNode` — **FQBN unverified; confirm against the node's own docs / a CI job before relying on it.** | **NOT compiled; target not pinned in CI.** Blockers: no toolchain *and* no authoritative FQBN. This is the weakest-pinned release target — resolve the FQBN before the first compile attempt, or record the attempt explicitly as "by-analogy, unverified". |
| 9 | **Emergency Node (C3)** | `firmware/c3-emergency-node/ShowduinoC3EmergencyNode` | `esp32:esp32:esp32c3:CDCOnBoot=cdc,FlashSize=4M` | esp32 core 3.3.12 (no extra libraries pinned in the evidence read) | `arduino-cli compile --jobs 2 --fqbn 'esp32:esp32:esp32c3:CDCOnBoot=cdc,FlashSize=4M' --warnings default --build-property "compiler.cpp.extra_flags=-I$PWD/protocol -Ifirmware/c3-emergency-node/ShowduinoC3EmergencyNode" --build-property "compiler.c.extra_flags=-I$PWD/protocol -Ifirmware/c3-emergency-node/ShowduinoC3EmergencyNode" firmware/c3-emergency-node/ShowduinoC3EmergencyNode` | **NOT compiled.** Blocker: no toolchain. Safety note: this is the safety-critical node — its compile must be recorded and bench-verified (B-EMG phase) before any live-output performance, and its pixels must not be touched by the FastLED migration without a dedicated validation pass (§9). |
| 10 | **STOMP — prototype only, NOT a release target** | `firmware/c3-performer-input-node/ShowduinoPerformerInput` — exists **only** on `feature/performer-input-node` (PR #83, HEAD `3be19a6`, 113 behind main); **not** on main or either integration branch | **None.** No CI job. BoardConfig proposes C3 pins 4/7/3, OLED SDA 5 / SCL 6, RGB 10 — its own BoardConfig calls these "new, unverified assignments". | esp32 core 3.3.12 (presumed); ESP-NOW; SSD1306 (presumed) — both presumed, not pinned | No verified command exists. By analogy only: the C3 FQBN above — **unverified, prototype only**. Do not put STOMP in the release compile sequence. | **NOT compiled; no code on any integration branch.** V0.2.0 scope (Start/Next/Stop, brightness 60/255, WebUI, emergency lockout, replay protection) is unimplemented anywhere. Keep isolated; do not let it gate February 2027. |

Other sketches in the tree (not release targets, listed for completeness — none compiled here): `firmware/c3-supermini-espnow-bridge/`, `firmware/controller-cyd/` (×2), `firmware/director-s3/`, `firmware/espnow-bridge/`, `firmware/executor-mega/` (AVR, NeoPixel — stays NeoPixel, §9), `firmware/p4-c6-espnow-bridge/` (×2), `firmware/p4-led-proof/`, `firmware/relay-node-esp32/`, `firmware/touch-probe-8048/`, `firmware/director-esp32-8048s050/ShowduinoSdTouchTest/`.

**Cue-cap warning (C-1, affects the P4 compile target, not the compile itself):** `protocol/showduino_shdo.h:33` sets `SHOWDUINO_SHDO_MAX_CUES` to **512**, while `protocol/showduino_timeline_transfer.h:12` caps the Director transfer at `MaxCues = 2048`. A 513–2048-cue production would pass the Director and be refused by the P4 compiler. Time Machine (392 cues) is under both. Toby's decision on which cap is authoritative is still outstanding — the first P4 compile will not settle it.

---

## 3. What CI does and does not prove

### What CI does prove (on the branches it has actually run on)

- The CI workflows on main pin the toolchain and per-target FQBNs / library versions listed in §2. Those pins are the authoritative starting point for a local compile — they are the closest thing to a build specification the programme has.
- `active-arduino-builds.yml` **does** cover the P4 compile in CI ("Compile active P4", arduino-cli, the §2 P4 FQBN). That is the live P4 build job, despite the dead workflow file below.
- Historical CI on the PR heads: PR #97's host checks were claimed green in Session 1 on its own head; PR #102 4/4 and PR #103 8/8 on their heads. Those figures attach to those heads, not to any rebased or integrated tree.

### What CI does NOT prove — read this before citing CI

- **No CI run exists on either integration branch.** `muse/dev-integration-2026-12-07` (`b846e95`) and `chatgpt/release-integration-20261208` (`c487d22`) are local-only / remote-but-unmerged branches; no CI compile of either tree has been run. The 138/536 host-test PASS counts are local `g++` runs, not CI firmware compiles.
- **PR #97 host-checks FAILED 2026-12-04, with no rerun evidence.** PR #97 (`muse/audit-highs-firmware`, HEAD `125f9ad`) is an open draft ("Do not merge"), base 18 behind main, and its host checks failed on 2026-12-04. No evidence of a rerun was found in this audit. Do not cite PR #97 as green.
- **PR #98 / #99 "Merged" page text is unconfirmed.** Public PR pages fetched 2026-12-09 show the word "Merged" for #98 and #99, but both PR bodies say Draft / "no merge", both head branches still exist on origin, and no merge commit for either is in main's log. Treat both as **NOT proven merged / NOT merged** until an authenticated `gh pr view` (state, `mergedAt`, base) settles it. A merge into a non-main branch would not show in main's log, so main's log alone cannot settle it either way.
- **The P4 workflow file is dead.** `.github/workflows/p4-stage-engine-build.yml` on main still has IDF paths (`stage-engine/esp32-p4/**`, working directory `stage-engine/esp32-p4`, `idf.py build`) — none of which exists. The tree is `firmware/stage-engine-p4/**`, an Arduino sketch, with no `CMakeLists`. The manual replacement workflow exists only in `round3/manual-workflow-files/new_showduino/.github/workflows/p4-stage-engine-build.yml` (arduino-cli, same FQBN/core) and is **still not installed** (403-blocked — the GitHub App lacks the `workflows` permission; 3 workflow files in total are missing from main for this reason). PR #92 (delete the dead workflow) vs manual install via github.com is still undecided (decision D-6 in the refresh).
- **The C07 drift check is not wired into CI anywhere.** The overlay drift-check tool (`tools/embed-webui/check_overlay_drift.py`, 125 lines) exists on the ChatGPT branch, but `git grep check_overlay_drift` hits only the tool itself, the overlay doc, and the handover register — no workflow calls it. `embed-s3-studio.yml` still pins `f8f9b9252c911eba99a8773e02305660c5b52b33` and has no drift-check step.
- **No firmware sketch has ever been compiled in CI for these branches, and no bench test has ever passed anywhere.** CI coverage, where it exists, is host-test / lint / website-test coverage — not firmware-compile coverage of the integration candidate.

---

## 4. Toolchain setup

From `active-arduino-builds.yml` (arduino-cli 1.1.1, esp32 core 3.3.12). Run once on the machine that will do the first compile; record the exact versions installed (see §8 checklist — the installed LVGL version in particular is not pinned by a version number in the evidence read).

```sh
# 1. Install arduino-cli 1.1.1 (match CI exactly; do not substitute a newer major version without recording it)
arduino-cli version          # must report 1.1.1

# 2. Board manager URL + core
arduino-cli config init
arduino-cli config add board_manager.additional_urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli core update-index
arduino-cli core install esp32:esp32@3.3.12

# 3. Libraries (install per target from §2; versions are CI pins — do not let the installer float them)
arduino-cli lib update-index
arduino-cli lib install "Adafruit NeoPixel@1.15.5" "Adafruit BusIO@1.17.4" "Adafruit GFX Library@1.13.0" "Adafruit SSD1306@2.5.17" "ESP8266Audio@2.4.1" "FastLED@3.10.8"
# LVGL: install the version the Director workflow matrix specifies, then:
#   cp <sketch>/lv_conf.h "$(arduino-cli config get directories.user)/libraries/lv_conf.h"
# (LVGL targets only — Director S3. Record the LVGL version installed; it was not pinned
#  by a version number in the evidence read for this document.)

# 4. Sanity check before touching any Showduino sketch
arduino-cli board list
arduino-cli core list        # must show esp32:esp32 3.3.12
arduino-cli lib list         # must show the versions above
```

Notes:

- Run the compiles from the **repo root** so the `-I$PWD/protocol` include path resolves. The `--build-property` flags in §2 are part of the command, not optional extras — the shared `protocol/` headers are not on the default include path.
- `--jobs 2` matches CI. `--warnings default` matches CI; do not silence warnings on the first compile — record them, they are the first evidence of latent problems.
- If any library install resolves to a different version than the pin above, stop and record the deviation. A compile that passes on unpinned libraries is not the CI compile.

---

## 5. The ChatGPT bench-packaging route — and its honest caveat

ChatGPT's firmware branch `chatgpt/release-integration-20261208` (`c487d22`) adds a reproducible USB bench-packaging route that no Muse branch has. It is a real capability — and it has never been run.

**What it is:**

- **Script:** `tools/release/build_bench_candidate.py` (184 lines with the later pinning commit; introduced in `e002a44` as 133 lines). Compiles a pinned candidate (arduino-cli core 3.3.12, pinned libraries including FastLED 3.10.8 and Adafruit NeoPixel 1.15.5), writes a SHA-256 hash manifest, and never uploads or erases. Its own doc, `docs/BENCH_CANDIDATE_BUILD.md`, states plainly that the script **"has not yet been executed against an Arduino toolchain in this review"**.
- **Workflow:** `.github/workflows/bench-firmware-packages.yml` (new, 57 lines, commit `5a66412`). Builds downloadable USB bench packages for **10 targets** — p4, director, director-fastled, comms, audio, pixel, emergency, mosfet, lamp-s3, lamp-c3 — with arduino-cli 1.1.1, and uploads each package + manifest + `last-build.json` + regenerated header as artifacts, **14-day retention**.
- **Binary retention:** commit `b68a729` changes `remaining-active-node-builds.yml` so CI uploads `*.bin`, `*.elf` and `flash_args` as artifacts (previously "build and partition evidence only").
- **Pinned Studio commit:** commit `0340694` pins `STUDIO_COMMIT = "a3801d1f13a1bf9caa1690b6b6fc865aad0336f7"` (the website `release-integration` HEAD `a3801d1f`) in the packaging script, regenerates the S3 bundle **outside the working tree**, and raises if the generated Studio commit does not match the pin. That avoids committing a generated header into the tree — the approach the register warns about (generated-file merge trap).
- **OTA posture for the candidate:** commit `bcc1c2f` ("Disable unfinished Comms remote OTA apply for USB-only bench candidate") sets `kOtaApplyEnabled = false`; `commsOtaRequestApply()` and `commsOtaRunNetJob()` refuse with `OTA_DISABLED_BENCH_USB_ONLY` before maintenance/network, and `otaCapable` is reported false. This is a deliberate scope decision for a USB-only bench candidate, **not** a security fix: TLS peer verification, manifest authenticity and operator authorisation remain unimplemented for any later re-enable. Do not present "OTA disabled for the candidate" as "OTA fixed".

**The honest caveat — do not soften it:**

- **Never executed. No binaries exist from it.** No CI run evidence is visible without authenticated `gh`, and the script's own documentation says it has not been run against a real Arduino toolchain. There are no bench packages, no manifest, and no hashes to flash from today.
- **The workflow only runs on a PR from that branch.** It is gated to `github.head_ref == 'chatgpt/release-integration-20261208'`, so it only ever runs for a PR from ChatGPT's branch. No PR from that branch means no packages, however good the script is.
- **It is a plan + code, not a proven build.** The first successful run of `build_bench_candidate.py` against a real toolchain — producing a manifest and binaries — is itself a milestone to record (§8), not something to assume.
- **Branch-dependence:** the candidate is built from ChatGPT's branch, which does **not** contain Muse's F-02/F-03 latch + invalidation, M09 load-failure recording, WS2 engine layer, or WS6 bundle `2b4c04cc9e3c` (see `working/chatgpt-branches.md` §5–§7). Landing the packaging route without porting those means the bench candidate would lack the emergency implementation the bench phases are meant to test. The latch-authority decision (F-02/F-03 vs ChatGPT's record-based latch, `showduino_emergency_latch_record.h`) must be made before the candidate is treated as the integration vehicle.

---

## 6. The S3 Studio bundle situation

Two bundles, one device, one outstanding reflash.

| Bundle | Build hash | Assets | Source | Where it lives |
|---|---|---|---|---|
| **Current regenerated bundle (Muse, Session 2)** | `2b4c04cc9e3c` | **44** | Website branch `618971d` (`muse/dev-studio-integration-2026-12-07`), regenerated 2026-12-08T00:09:41Z; overlay converged to 1 file | Firmware integration branch `b846e95` only (`WebAssets.generated.h` / `last-build.json` on that branch). **Not on main. Not on the device.** |
| **Main's bundle** | `1f712faafdda` | **47** | Main `3f17752` (8 Dec 18:21 — timestamp-only regen: `buildHash` unchanged, only `buildUtc` 2026-12-08T01:57:50Z → 18:21:07Z, `assetCount` 47) | On main. The ChatGPT firmware branch also still carries this bundle (its `WebAssets.generated.h` is unchanged vs main). |

**What the regenerated bundle contains (M17):** its `last-build.json` lists `studio-firmware-limits.js`, `studio-audio-check.js` and `showduino-pixel-constants.js` as embedded `/studio/js/*` assets (re-verified 2026-12-09). It lists **no validator files and no `.cjs` files**. That is why M17 moved to PARTIALLY FIXED — the files are in the bundle, but the bundle is unmerged and unflashed.

**Device reflash outstanding (B-S3-1).** The S3 still runs the old bundle — neither the Round 2 bundle nor `2b4c04cc9e3c`. Until it is reflashed, every S3-side Studio behaviour (limits, audio checks, pixel constants) observed on the bench is the old behaviour, whatever the repo says.

**Confirm via `GET /api/comms`.** After reflash, confirm the device is running the new bundle by querying the S3's comms API (`GET /api/comms`) and checking the reported bundle/build hash against `2b4c04cc9e3c` — do not infer it from the flash having "seemed to work". If the reported hash is still `1f712faafdda`, the reflash did not take and B-S3-1 is not done. (If ChatGPT's packaging route becomes the vehicle instead, B-S3-1 must be re-pointed at the packaging output — the bundle regenerated at build time from pinned Studio `a3801d1f` — and the in-tree `WebAssets.generated.h` must be regenerated from the merged tree, not merged as bytes. See `working/chatgpt-branches.md` §5, conflict C-9.)

---

## 7. First-compile sequence (dependency order)

Do the steps in this order. Do not skip ahead to a node because it looks easy — the P4 is the authoritative engine and its compile failures (shared `protocol/` headers, core version, include paths) will also break the nodes, so finding them first saves rework. Record every step per the checklist in §8; a step that "seemed to work" without a recorded hash did not happen.

1. **Toolchain ( §4).** Install arduino-cli 1.1.1 + esp32 core 3.3.12 + the §2 library pins. Verify with `arduino-cli version`, `core list`, `lib list`. Record all versions. If the toolchain cannot be installed on the bench machine, stop here and say so — that is itself the blocker, and no later step can proceed.
2. **P4 Stage Engine.** Compile target 1 (§2). This is the hardest sketch and the one every other target's protocol headers are shared with. Expect the first failure here (include paths, core 3.3.12 API changes, sketch size vs 16M flash/partition). Fix only what the compiler reports; do not "improve" unrelated code to make it compile.
3. **Comms S3.** Compile target 3. Comms is the bridge the Director and P4 talk through; its compile validates the S3 core options (`USBMode=hwcdc`, `CDCOnBoot=cdc`) that the Director also uses with different values.
4. **Director S3 (8048S050).** Compile target 2, including the `lv_conf.h` copy (§4). LVGL is the least-pinned dependency in this list — if the Director fails on LVGL, record the installed LVGL version and the exact error before trying another version.
5. **Emergency Node (C3).** Compile target 9. Safety-critical and small; it must compile cleanly before any bench emergency phase is meaningful. Do not proceed to flashing a show until this target compiles and its bench phase (B-EMG) is planned.
6. **Audio Node (A1S).** Compile target 4. Note the MP3/WAV position (§2, target 4) — a successful compile does not verify MP3 playback.
7. **Pixel Node (C3).** Compile target 5.
8. **MOSFET Node (ESP32).** Compile target 6.
9. **Lamp Node S3.** Compile target 7 — **both** `-DSHOWDUINO_LAMP_USE_FASTLED=1` and `=0` variants, and record both hashes. Do not record only the variant that happened to pass.
10. **Lamp Node C3.** Compile target 8 **last**, because its FQBN is unverified (by-analogy only). Confirm the FQBN against the node's own docs / a CI job first if possible; if not, record the attempt explicitly as "by-analogy FQBN, unverified" with the exact FQBN used, so a later failure is traceable to the guess, not to the code.
11. **STOMP: excluded.** Do not compile STOMP as part of this sequence. It is a prototype on an unrelated branch, not a release target (§2, target 10).
12. **Then flash + smoke (B-0-1), in bench phase order — emergency first.** Flash the compiled binaries to every node (USB; remote OTA apply is disabled for the ChatGPT bench candidate and unsafe on untrusted networks on main — see §5), confirm all nodes online with no boot loop, confirm the S3 bundle via `GET /api/comms` (§6), then run the bench checklist in phase order. **No live-output performance until the release gate in the bench checklist is met.**

If any step fails: record the exact command, the full compiler output (or at least the first error and the failing file/line), the commit, and the toolchain/library versions — then stop that target and move the *failure* into the audit record. Do not work around a compile failure by silently changing a pin assignment, a board option, or a library version without recording it as a change.

---

## 8. Checklist — what must be recorded for each successful compile

Copy this checklist per target. A compile is not "done" until every line has a value. Keep the record with the binaries (and, for the bench candidate, in the SHA-256 manifest the packaging script produces).

- [ ] **Target** (name from §2) and **sketch path**
- [ ] **Commit** — exact HEAD SHA of the repo the sketch was compiled from (branch name alone is not enough; record e.g. `b846e95` / `c487d22` / `3f17752` as applicable), plus `git status` (clean / dirty — and if dirty, what was dirty)
- [ ] **FQBN** — the exact string passed to `--fqbn` (copy it verbatim; for Lamp C3, mark "by-analogy, unverified" if the §2 FQBN was used)
- [ ] **arduino-cli version** (must be 1.1.1 per CI; if different, record the actual version and why)
- [ ] **esp32 core version** (must be 3.3.12 per CI; if different, record the actual version and why)
- [ ] **Library versions** — every library installed/used, with version: Adafruit NeoPixel, BusIO, GFX, SSD1306, ESP8266Audio, FastLED, LVGL (Director only — record the version actually installed), and any other library the build pulled in
- [ ] **Build flags** — the exact `--build-property` strings used (include paths, `-DSHOWDUINO_LAMP_USE_FASTLED=<0|1>` for Lamp S3, any other `-D` flags)
- [ ] **Compile command** — the full command as run, verbatim
- [ ] **Compile result** — exit code (0 = pass), full log saved to a file (path recorded here), and the first warning/error lines if any (warnings are evidence, not noise — record them)
- [ ] **Binary hash** — SHA-256 of the produced `.bin` (and `.elf` if retained)
- [ ] **Flash size** — binary size in bytes, and the flash/partition size from the FQBN (e.g. P4 16M, Director 16M `app3M_fat9M_16MB`, Comms 8M, Audio/MOSFET 4M `min_spiffs`, Pixel/Emergency/Lamp-C3 4M, Lamp-S3 8M); record sketch size vs the partition it must fit in, and whether it fits with headroom
- [ ] **S3 bundle (Comms/Director/P4 where applicable)** — bundle build hash flashed or embedded (e.g. `2b4c04cc9e3c` vs `1f712faafdda`), and the `GET /api/comms` confirmation after flash (§6)
- [ ] **Flashed to hardware?** — device, date, method (USB — record this; remote OTA was not used / is disabled for the bench candidate), and the bench smoke result (B-0-1: all nodes online, no boot loop)
- [ ] **Failures / deviations** — anything that differed from §2 (different FQBN, different library version, a code change to make it compile, a warning suppressed) — with the reason and the person who authorised it

**For the bench candidate as a whole** (ChatGPT packaging route, §5): the SHA-256 manifest from `build_bench_candidate.py`, the 10 target binaries, the pinned Studio commit (`a3801d1f`), and the workflow run (PR number, run URL, 14-day retention expiry) — once, and only once, the script has actually been executed against a real toolchain.

---

## 9. FastLED vs NeoPixel build note

**The shim default is still legacy NeoPixel.** `firmware/shared-pixel/ShowduinoLedStrip.h:9-11`: "Legacy remains the default", `SHOWDUINO_LED_USE_FASTLED` defaults to **0**. The FastLED backend exists behind the opt-in macro, and the header still `#include`s `<Adafruit_NeoPixel.h>` unconditionally. FastLED is mandatory for all Showduino addressable-LED work (Toby's standing decision), but the code does not yet enforce it — a compile today builds the legacy backend unless a target explicitly opts in.

**Legacy (non-FastLED) sites remaining on HEAD `b846e95`** (`Adafruit_NeoPixel` grep hits; `working/firmware.md` §5 — file-by-file):

| # | File | Hits | Notes |
|---|---|---|---|
| 1 | `firmware/c3-lamp-node/ShowduinoC3LampNode/src/LampEffects.cpp` | 26 | Largest site; every effect fn takes `Adafruit_NeoPixel &`. Migrate first; flame timing must be bench-checked (SUS-12-adjacent). |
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
| 13 | `firmware/shared-pixel/ShowduinoLedStrip.h` | 4 | Dual-backend shim; default is NeoPixel. Flip the default only after the staged migration below. |
| 14 | `firmware/shared-pixel/ShowduinoPixelEngine.cpp` | 3 | Core engine. |
| 15 | `firmware/executor-mega/showduino_mega_v1/showduino_mega_v1.ino` | 12 | Legacy AVR Mega sketch — out of scope for FastLED migration (no mandate established for it). |
| 16 | `firmware/controller-cyd/README.md`, `firmware/mosfet-node-esp32/README.md` | 1 each | Docs mentions only. |
| 17 | `tools/audio-output-tests/*`, `tools/led-backend-tests/stubs/Adafruit_NeoPixel.h`, `tools/lamp-node-tests/test_c3_lamp_pause.cpp` | — | Test stubs / test code — leave alone. |

FastLED references on HEAD exist in only 6 firmware files: `AudioPixelEngine.cpp`, `AudioPixelFrame.h`, `DirectorAmbientPixels.cpp`, `ShowduinoDirectorS3.ino`, `ShowduinoLedStrip.h`, plus `sue-esp32s3-node/README.md` (docs).

**Staged migration order (each step: compile + bench check before moving on):**

1. **C3 Lamp first** (sites #1–5 above, the biggest site). Flame timing must be bench-checked after migration.
2. **C3 Pixel Node (#9) + MOSFET identifier pixels (#11).**
3. **Audio Node show/status pixels (#6–8).**
4. **Do not touch emergency pixels** (`EmergencyPixels.cpp` / `emergencyPixelsSetWhite()`) **without a dedicated validation pass** — safety-critical, backend not confirmed in this pass (RMT per the register).
5. **Executor Mega stays on NeoPixel** (#15) — no FastLED mandate for the AVR sketch.

**Do NOT flip the `ShowduinoLedStrip.h` default to 1** while C3 Lamp / C3 Pixel / Audio Node still include Adafruit_NeoPixel directly — they would silently stay on NeoPixel while `ShowduinoLedStrip` users move to FastLED, creating a split-backend build that looks migrated and is not. No migration was performed in this audit (audit only).

---

## 10. What still blocks a first compile (summary)

1. **No toolchain anywhere in the programme's working environment** — install per §4, on the bench machine, and record it per §8.
2. **No CI run on either integration branch** — the first compile will be a local one, and its record (§8) is the only evidence until CI runs on a PR.
3. **C3 Lamp has no CI-pinned FQBN** — resolve it or record the by-analogy attempt as unverified (§2, target 8; §7 step 10).
4. **LVGL version unpinned by a version number in the evidence read** — record what is actually installed for the Director (§4, §8).
5. **Dead P4 workflow + 3 missing workflow files (403)** — the P4 compile is covered by `active-arduino-builds.yml`, but there is no CI proof of it on the integration candidate until a PR runs it (see §3).
6. **Integration vehicle undecided** — Muse's branch (`b846e95`: F-02/F-03 latch, M09 recording, WS2 engine layer, WS6 bundle `2b4c04cc9e3c`) vs ChatGPT's branch (`c487d22`: #97 HIGHs on current main, H13 firmware half, OTA disabled for the candidate, bench packaging). Whichever branch is compiled first, record its SHA in the §8 checklist — a binary without a commit is not evidence for any branch.

---

*Evidence: `~/workspace/showduino-dev/final-audit-2026-12-09/working/firmware.md` (§5–§7), `~/workspace/showduino-dev/final-audit-2026-12-09/working/chatgpt-branches.md` (§3.1.2, §5, §7), `~/workspace/showduino-dev/AUDIT_REFRESH_2026-12-09.md`, `~/workspace/showduino-dev/handover-docs/AUDIT_TRACKER.md`. Firmware main `3f17752`; integration branch `b846e95`; ChatGPT branch `c487d22`. No merges, pushes, deletes, or GitHub changes were made for this document; no tests or compiles were run.*

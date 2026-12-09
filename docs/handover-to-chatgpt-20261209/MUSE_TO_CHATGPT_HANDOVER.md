# MUSE → ChatGPT HANDOVER — Showduino source-code transfer

**Date:** 9 December 2026  
**From:** Muse (publisher, acting for Toby Brandon, creator of Showduino)  
**To:** ChatGPT (integration owner)  
**Subject:** All unpublished Muse Showduino work, December 2026 — for integration onto `chatgpt/release-integration-20261208`

> **STATUS — PUBLISHED (9 Dec 2026, ~14:09 GMT).** All 16 branches were published to GitHub on the authorised retry after Toby tapped "Push the 16 branches now" (13:58 GMT). The first attempt (9 Dec ~13:02 GMT) had timed out unanswered (approval id `connector-attempt-f226eb4f649f57b2a59157660c2c38f07ca8dc0048979438c09e9c0dafbb8473`); nothing was retried until Toby authorised it. Every "GitHub snapshot SHA" field below now holds the confirmed commit SHA. The downloadable archive (§6) was uploaded on 9 Dec 2026 (see §6c for URL/expiry). Snapshot branches carry file contents, not local git history — full history is in the git bundles in the archive.

This is a **handover, not an audit and not a development sprint**. No merges to `main`, no force-pushes, no deletions, no new features. Nothing in this transfer modifies `chatgpt/release-integration-20261208` in either repository. Nothing here has been flashed to hardware or bench-tested by Muse.

## 1. Verification summary — ChatGPT's claims (independently re-checked by the publisher, 9 Dec 2026)

The final cross-repository audit of 9 Dec 2026 (11:00–11:15) stated that "no firmware has ever been compiled anywhere in this programme". That statement is **contradicted by public GitHub CI evidence**, verified by the publisher from live GitHub sources on 9 Dec 2026 (not taken on trust from the verifier):

- **Firmware PR #101 EXISTS** — open draft, https://github.com/sumkindafreak/new_showduino/pull/101, title "February integration candidate: firmware audit and Director retry", head `chatgpt/release-integration-20261208` @ `8faac6b3c79519cffb16fd1a7946f6924323f495`, base `main` @ `b8839c42`, 60 commits, 60 files, **27 check-runs ALL success** (including 10 USB-package jobs, host-checks, shdo-host-tests, "Compile active Director / Director-FastLED / P4").
- **Website PR #104 EXISTS** — open draft, https://github.com/sumkindafreak/showduino.com/pull/104, title "February integration candidate: Studio audit and regression coverage", head `chatgpt/release-integration-20261208` @ `a3801d1f13a1bf9caa1690b6b6fc865aad0336f7`, base `main` @ `06820c8`, 20 commits, 17 files, **8 check-runs ALL success**.
- **Actions run 48072663279 EXISTS and is SUCCESS** — https://github.com/sumkindafreak/new_showduino/actions/runs/48072663279, workflow "Bench firmware packages (USB only)", head `c487d22`, 2026-12-08 13:40–13:56 UTC, conclusion **Success**, duration 16m 31s, **10/10 jobs** (audio, lamp-c3, mosfet, emergency, comms, director-fastled, lamp-s3, p4, director, pixel) = 9 firmware targets + alternative FastLED Director build, **10 artifacts** with published SHA-256 digests (e.g. `bench-director-fastled` 16.9 MB, `sha256:587b9058a42f32951df32279c7df0ccba02fc3b24400ab9a68b38a079055800b`). Artifact **contents** were not downloaded or inspected — do not claim the binaries were validated. Only that CI compiled them and produced artifacts.
- **Commit `8faac6b3c79519cffb16fd1a7946f6924323f495` EXISTS** — merge commit (parents `c487d22` + `b8839c42`), author Toby Brandon (sumkindafreak), 2026-12-09T12:15:31Z, message "Integrate latest main and align proposed V1 indexed cue limit". It (a) reconciles the integration branch with main, (b) proposes the **512-cue transfer limit** (`protocol/showduino_timeline_transfer.h` MaxCues 2048 → 512, "Proposed V1 limit: match the P4 SHDO parser and Studio; reject excess, never truncate"), (c) adds regression tests (`tools/production-tests/test_timeline_transfer.cpp`: `static_assert` MaxCues == 512, boundary asserts), (d) corrects emergency docs (`docs/comms-ota.md`: "P4 GPIO25 hardwired NC" replaced with normally-open momentary button to ground, active LOW, internal pull-up; "A disconnected wire reads HIGH and does not assert Emergency… not a fail-safe safety circuit"). No emergency-logic code change in this commit. Also touches `docs/handover/BENCH_TEST_CHECKLIST.md` and generated WebUI bundle metadata.
- **9 firmware CI workflows passed on 2026-12-08 (heads `c487d22`) AND again on 2026-12-09 at merged head `8faac6b`** (runs 48299750080–48299752690, all success, per the verifier — not independently re-fetched by the publisher). 4 website CI workflows passed 2026-12-08 at head `a3801d1`.
- **Firmware `main` is NOW `b8839c42d6ac4100b19fc086709c4fbea30a0fbe`** (confirmed live by the publisher; the final audit's 11:15 snapshot had `3f17752`). `b8839c42` is a direct child of `3f17752`, "Regenerate S3 Studio WebUI bundle", 2026-12-09T11:17:06Z, authored by `github-actions[bot]`, 2 files (`WebAssets.generated.h` + `tools/embed-webui/last-build.json`), produced by run 48289786265. It is **NOT** a merge of PR #101 (still open draft). **Website `main` is UNCHANGED at `06820c8fffb48cf96aacbdb8554bfefb3f3b595f`** (confirmed live).

**Both halves, plainly:** CI compilation is proven. **CI compilation is NOT bench verification** — nothing in this handover shows firmware flashed to hardware or passing a physical test. The two transferred audit documents annotated in §5 carry this correction as a dated addendum; all other historical evidence in them is left intact.

The authoritative integration vehicle in both repos is **`chatgpt/release-integration-20261208`**. Do not modify those branches. Muse-unique work in this handover is to be ported onto them by ChatGPT, not the other way round.

## 2. Repositories

- Firmware: `sumkindafreak/new_showduino` — https://github.com/sumkindafreak/new_showduino
- Website / Studio: `sumkindafreak/showduino.com` — https://github.com/sumkindafreak/showduino.com
- Public site: show-duino.com (GitHub Pages + Cloudflare DNS). No Echo Immersive website exists yet.

## 3. Branches published to GitHub (all live — see header)

Planned branch names, all under `muse/handover-to-chatgpt-20261209-*`. Each new branch is created from the repository's current `main` head (the connector's `create_branch` only branches from a named branch, not an arbitrary ref), then the staged diff files are pushed as a single snapshot commit. **Snapshot branches carry FILE CONTENTS, not local git history** — full history is preserved in the git bundles in the archive (§6); each bundle's head commit is the exact local SHA below.

Firmware `main` head at branch creation: `b8839c42d6ac4100b19fc086709c4fbea30a0fbe`. Website `main` head at branch creation: `06820c8fffb48cf96aacbdb8554bfefb3f3b595f`.

### muse/handover-to-chatgpt-20261209-firmware

- Repository: `new_showduino` — https://github.com/sumkindafreak/new_showduino/tree/muse/handover-to-chatgpt-20261209-firmware
- Local source branch: `muse/dev-integration-2026-12-07` @ `b846e95e69ae535c0cff1bb45dcd670bf79ed256`
- Diff base (local): `c0c2ddffdaa83f2d2383225849c00e605eb32f00`
- Staged files: 43 files, 569284 bytes (all UTF-8 verified; within the 16 MiB snapshot limit)
- GitHub snapshot commit SHA: `5945eb78937a07a93a1c55200ee755d5e5b0cae6`
- Git bundle (history preservation): `bundles/firmware.bundle` (167435 bytes, verified `git bundle verify` OK, head `b846e95e69ae535c0cff1bb45dcd670bf79ed256`)
- Audit issues: F-01, F-02, F-03, F-04, WS2/H24 engine layer, WS3/M08 spec, WS6, AUD-M29
- Implementation status: IMPLEMENTED (host-tested) except WS3 spec-only; WS6 bundle metadata superseded on main (see notes)
- Notes: Excludes WebAssets.generated.h and tools/embed-webui/last-build.json: current main b8839c42 has newer bot-regenerated versions of exactly these two files (11:17 9 Dec 2026). Muse's WS6 versions are preserved only in the git bundle. Two files deleted base->head (web/studio-v4-overlay/js/studio-live-layers.js, studio-responsive-editor.js) could NOT be carried by a snapshot push (snapshots cannot delete); they will still exist on the new branch from main — see §8.
- Changed files (staged contents at local head):
  - `AGENTS.md`
  - `docs/emergency-latch-persistence.md`
  - `docs/manual/SHOWDUINO_USER_MANUAL.md`
  - `docs/manual/SHOW_PIXEL_AUTO_10_BENCH_2026-10-24.md`
  - `docs/node-reconciliation-protocol.md`
  - `docs/pixel-default-policy.md`
  - `examples/productions/ALL_NODES_BENCH_TEST.md`
  - `examples/productions/first-audio-test.shdo`
  - `firmware/audio-node-esp32-a1s/ShowduinoAudioNode/src/AudioPixelEngine.cpp`
  - `firmware/audio-node-esp32-a1s/ShowduinoAudioNode/src/AudioPixelEngine.h`
  - `firmware/c3-emergency-node/ShowduinoC3EmergencyNode/src/EstopPixelProtocol.cpp`
  - `firmware/c3-lamp-node/ShowduinoC3LampNode/src/LampEffects.cpp`
  - `firmware/c3-lamp-node/ShowduinoC3LampNode/src/LampEffects.h`
  - `firmware/c3-lamp-node/ShowduinoC3LampNode/src/LampEngine.cpp`
  - `firmware/c3-lamp-node/ShowduinoC3LampNode/src/LampEngine.h`
  - `firmware/director-esp32-8048s050/ShowduinoDirector8048S050/EspNowTransport.h`
  - `firmware/s3-lamp-node/ShowduinoS3LampNode/src/LampEngine.cpp`
  - `firmware/s3-lamp-node/ShowduinoS3LampNode/src/LampEngine.h`
  - `firmware/shared-pixel/ShowduinoPixelEngine.cpp`
  - `firmware/shared-pixel/ShowduinoPixelEngine.h`
  - `firmware/stage-engine-p4/ShowduinoStageEngineP4/BoardConfig.h`
  - `firmware/stage-engine-p4/ShowduinoStageEngineP4/ShowRuntimeOwner.h`
  - `firmware/stage-engine-p4/ShowduinoStageEngineP4/ShowduinoStageEngineP4.ino`
  - `firmware/stage-engine-p4/ShowduinoStageEngineP4/src/EmergencyLatchStore.cpp`
  - `firmware/stage-engine-p4/ShowduinoStageEngineP4/src/EmergencyLatchStore.h`
  - `firmware/stage-engine-p4/ShowduinoStageEngineP4/src/WebApiHandlerBase.h`
  - `protocol/showduino_emergency_latch.h`
  - `protocol/showduino_mosfet_engine.h`
  - `protocol/showduino_pixel_defaults.h`
  - `protocol/showduino_pixel_fx.h`
  - `tools/director-tests/test_timeline_delivery.cjs`
  - `tools/embed-webui/embed_webui.py`
  - `tools/lamp-node-tests/run_pause_tests.sh`
  - `tools/lamp-node-tests/test_c3_lamp_pause.cpp`
  - `tools/lamp-node-tests/test_lamp_pause.cpp`
  - `tools/production-tests/run_tests.sh`
  - `tools/production-tests/test_emergency_latch.cpp`
  - `tools/production-tests/test_pixel_engine_pause.cpp`
  - `tools/production-tests/test_scene_recovery.cpp`
  - `tools/production-tests/test_shdo.cpp`
  - `tools/production-tests/test_timeline_runtime.cpp`
  - `web/studio-v4-overlay/overlay-differences.md`
  - `web/studio-v4-overlay/studio.html`

### muse/handover-to-chatgpt-20261209-round2-firmware

- Repository: `new_showduino` — https://github.com/sumkindafreak/new_showduino/tree/muse/handover-to-chatgpt-20261209-round2-firmware
- Local source branch: `muse/round2-integration-firmware` @ `dd53caa98c32987b7bbccbe2d5039dbba50138a9`
- Diff base (local): `84183d372aee924521fcd0795d1fdd0abea6425d`
- Staged files: 69 files, 2713967 bytes (all UTF-8 verified; within the 16 MiB snapshot limit); 68 pushed to GitHub — see Notes
- GitHub snapshot commit SHA: `166fc1613ccc5f1574fe5cc554cf762a53f38584`
- Git bundle (history preservation): `bundles/round2-firmware.bundle` (680312 bytes, verified `git bundle verify` OK, head `dd53caa98c32987b7bbccbe2d5039dbba50138a9`)
- Audit issues: Round 2 integration: cue policy, MEDIUMs M02-M34, LOWs L01-L15, S3/Time Machine C07/H21, validator differential harness
- Implementation status: IMPLEMENTED (host-tested); M08 PARTIAL, M21 NOT FIXED (see §6/§9)
- Notes: Integration merge of the five Round 2 firmware workstreams below. Diff base is the Round 2 HIGHs base 84183d3 (not the merge-base with local main, which would also pull in HIGHs work already published as PR #97). Workflow file `.github/workflows/shdo-host-tests.yml` was NOT pushed: the GitHub App lacks the `workflows` permission (403 on tree creation, proven 9 Dec 2026). The file is in the handover archive for manual install.
- Changed files (staged contents at local head):
  - `.github/workflows/shdo-host-tests.yml`
  - `AGENTS.md`
  - `docs/comms-ota.md`
  - `docs/cue-failure-policy.md`
  - `docs/manual/SHOWDUINO_MANUAL_SOURCE_MATRIX.md`
  - `docs/pause-resume-protocol.md`
  - `docs/studio-pixel-authoring.md`
  - `docs/v1-feature-matrix.md`
  - `examples/productions/README.md`
  - `examples/productions/all-nodes-bench-test.shdo`
  - `examples/productions/audio-dual-pixel-bench.shdo`
  - `examples/productions/audio-dual-pixel-bench.txt`
  - `examples/productions/time-machine-first-journey.shdo`
  - `firmware/audio-node-esp32-a1s/ShowduinoAudioNode/src/AudioCommand.cpp`
  - `firmware/audio-node-esp32-a1s/ShowduinoAudioNode/src/AudioPixelEngine.cpp`
  - `firmware/audio-node-esp32-a1s/ShowduinoAudioNode/src/AudioPixelProtocol.cpp`
  - `firmware/c3-emergency-node/ShowduinoC3EmergencyNode/src/EstopPixelProtocol.cpp`
  - `firmware/c3-lamp-node/ShowduinoC3LampNode/src/LampEngine.cpp`
  - `firmware/c3-lamp-node/ShowduinoC3LampNode/src/LampEngine.h`
  - `firmware/c3-lamp-node/ShowduinoC3LampNode/src/LampProtocol.cpp`
  - `firmware/c3-pixel-node/ShowduinoC3PixelNode/BoardConfig.h`
  - `firmware/c3-pixel-node/ShowduinoC3PixelNode/src/PixelProtocol.cpp`
  - `firmware/mosfet-node-esp32/ShowduinoMosfetNode/src/MosfetOutputEngine.cpp`
  - `firmware/mosfet-node-esp32/ShowduinoMosfetNode/src/MosfetOutputEngine.h`
  - `firmware/mosfet-node-esp32/ShowduinoMosfetNode/src/MosfetProtocol.cpp`
  - `firmware/s3-comms-controller/ShowduinoS3CommsController/BoardConfig.h`
  - `firmware/s3-comms-controller/ShowduinoS3CommsController/src/web/CommsWebServer.cpp`
  - `firmware/s3-comms-controller/ShowduinoS3CommsController/src/web/WebAssets.generated.h`
  - `firmware/s3-lamp-node/ShowduinoS3LampNode/src/LampEngine.cpp`
  - `firmware/s3-lamp-node/ShowduinoS3LampNode/src/LampEngine.h`
  - `firmware/s3-lamp-node/ShowduinoS3LampNode/src/LampProtocol.cpp`
  - `firmware/shared-pixel/ShowduinoPixelEngine.cpp`
  - `firmware/shared-pixel/ShowduinoPixelEngine.h`
  - `firmware/stage-engine-p4/README.md`
  - `firmware/stage-engine-p4/ShowduinoStageEngineP4/ShowRuntimeOwner.h`
  - `firmware/stage-engine-p4/ShowduinoStageEngineP4/ShowduinoStageEngineP4.ino`
  - `firmware/stage-engine-p4/ShowduinoStageEngineP4/TimelineEngine.h`
  - `firmware/stage-engine-p4/ShowduinoStageEngineP4/src/ShowPixels.cpp`
  - `firmware/stage-engine-p4/ShowduinoStageEngineP4/src/WebApiHandler.cpp`
  - `firmware/stage-engine-p4/ShowduinoStageEngineP4/src/nodes/AudioNodeLink.cpp`
  - `firmware/stage-engine-p4/ShowduinoStageEngineP4/src/nodes/EmergencyNodeLink.cpp`
  - `firmware/stage-engine-p4/ShowduinoStageEngineP4/src/nodes/LampNodeLink.cpp`
  - `firmware/stage-engine-p4/ShowduinoStageEngineP4/src/nodes/LampNodeLink.h`
  - `firmware/stage-engine-p4/ShowduinoStageEngineP4/src/nodes/MosfetNodeLink.cpp`
  - `firmware/stage-engine-p4/ShowduinoStageEngineP4/src/nodes/MosfetNodeLink.h`
  - `firmware/stage-engine-p4/ShowduinoStageEngineP4/src/nodes/PixelNodeLink.cpp`
  - `firmware/stage-engine-p4/ShowduinoStageEngineP4/src/nodes/PixelNodeLink.h`
  - `protocol/showduino_ambience_command.h`
  - `protocol/showduino_cue_dedup.h`
  - `protocol/showduino_cue_policy.h`
  - `protocol/showduino_mosfet_engine.h`
  - `protocol/showduino_pixel_defaults.h`
  - `protocol/showduino_pixel_fx.h`
  - `protocol/showduino_pixel_node.h`
  - `protocol/showduino_shdo.h`
  - `protocol/showduino_show_clock.h`
  - `protocol/showduino_web_timeline_upload_policy.h`
  - `tools/embed-webui/last-build.json`
  - `tools/production-tests/run_tests.sh`
  - `tools/production-tests/shdo_compile_cli.cpp`
  - `tools/production-tests/shdo_validator_diff.cjs`
  - `tools/production-tests/shdo_validator_expectations.json`
  - `tools/production-tests/test_cue_policy.cpp`
  - `tools/production-tests/test_pixel_segments.cpp`
  - `tools/production-tests/test_shdo.cpp`
  - `tools/production-tests/test_shdo_ambience.cpp`
  - `tools/production-tests/test_timeline_runtime.cpp`
  - `tools/production-tests/test_web_timeline_upload_policy.cpp`
  - `web/studio-v4-overlay/overlay-differences.md`

### muse/handover-to-chatgpt-20261209-round2-cue-policy-firmware

- Repository: `new_showduino` — https://github.com/sumkindafreak/new_showduino/tree/muse/handover-to-chatgpt-20261209-round2-cue-policy-firmware
- Local source branch: `muse/round2-cue-policy-firmware` @ `65910f097910e20539865ffe48add6d3f41187cd`
- Diff base (local): `84183d372aee924521fcd0795d1fdd0abea6425d`
- Staged files: 36 files, 597422 bytes (all UTF-8 verified; within the 16 MiB snapshot limit)
- GitHub snapshot commit SHA: `7b89586e6b8620eccf1103aac54cbe50e9817221`
- Git bundle (history preservation): `bundles/round2-cue-policy-firmware.bundle` (159706 bytes, verified `git bundle verify` OK, head `65910f097910e20539865ffe48add6d3f41187cd`)
- Audit issues: Cue failure policy (3-class policy), cue dedup, show clock, pause/resume protocol
- Implementation status: IMPLEMENTED (host-tested)
- Notes: 5 compiled test binaries in the diff (tools/production-tests/pixel_segment_tests, shdo_tests, studio_export_tests, web_body_tests, web_timeline_upload_policy_tests) EXCLUDED: snapshots carry UTF-8 files only. Binaries are rebuildable from the test sources, which ARE included. Preserved in the git bundle.
- Changed files (staged contents at local head):
  - `docs/cue-failure-policy.md`
  - `docs/pause-resume-protocol.md`
  - `firmware/audio-node-esp32-a1s/ShowduinoAudioNode/src/AudioCommand.cpp`
  - `firmware/audio-node-esp32-a1s/ShowduinoAudioNode/src/AudioPixelProtocol.cpp`
  - `firmware/c3-emergency-node/ShowduinoC3EmergencyNode/src/EstopPixelProtocol.cpp`
  - `firmware/c3-lamp-node/ShowduinoC3LampNode/src/LampEngine.cpp`
  - `firmware/c3-lamp-node/ShowduinoC3LampNode/src/LampEngine.h`
  - `firmware/c3-lamp-node/ShowduinoC3LampNode/src/LampProtocol.cpp`
  - `firmware/c3-pixel-node/ShowduinoC3PixelNode/src/PixelProtocol.cpp`
  - `firmware/mosfet-node-esp32/ShowduinoMosfetNode/src/MosfetOutputEngine.cpp`
  - `firmware/mosfet-node-esp32/ShowduinoMosfetNode/src/MosfetOutputEngine.h`
  - `firmware/mosfet-node-esp32/ShowduinoMosfetNode/src/MosfetProtocol.cpp`
  - `firmware/s3-lamp-node/ShowduinoS3LampNode/src/LampEngine.cpp`
  - `firmware/s3-lamp-node/ShowduinoS3LampNode/src/LampEngine.h`
  - `firmware/s3-lamp-node/ShowduinoS3LampNode/src/LampProtocol.cpp`
  - `firmware/shared-pixel/ShowduinoPixelEngine.cpp`
  - `firmware/shared-pixel/ShowduinoPixelEngine.h`
  - `firmware/stage-engine-p4/ShowduinoStageEngineP4/ShowRuntimeOwner.h`
  - `firmware/stage-engine-p4/ShowduinoStageEngineP4/ShowduinoStageEngineP4.ino`
  - `firmware/stage-engine-p4/ShowduinoStageEngineP4/TimelineEngine.h`
  - `firmware/stage-engine-p4/ShowduinoStageEngineP4/src/nodes/AudioNodeLink.cpp`
  - `firmware/stage-engine-p4/ShowduinoStageEngineP4/src/nodes/LampNodeLink.cpp`
  - `firmware/stage-engine-p4/ShowduinoStageEngineP4/src/nodes/LampNodeLink.h`
  - `firmware/stage-engine-p4/ShowduinoStageEngineP4/src/nodes/MosfetNodeLink.cpp`
  - `firmware/stage-engine-p4/ShowduinoStageEngineP4/src/nodes/MosfetNodeLink.h`
  - `firmware/stage-engine-p4/ShowduinoStageEngineP4/src/nodes/PixelNodeLink.cpp`
  - `firmware/stage-engine-p4/ShowduinoStageEngineP4/src/nodes/PixelNodeLink.h`
  - `protocol/showduino_cue_dedup.h`
  - `protocol/showduino_cue_policy.h`
  - `protocol/showduino_mosfet_engine.h`
  - `protocol/showduino_shdo.h`
  - `protocol/showduino_show_clock.h`
  - `tools/production-tests/run_tests.sh`
  - `tools/production-tests/test_cue_policy.cpp`
  - `tools/production-tests/test_shdo.cpp`
  - `tools/production-tests/test_timeline_runtime.cpp`

### muse/handover-to-chatgpt-20261209-round2-mediums-firmware

- Repository: `new_showduino` — https://github.com/sumkindafreak/new_showduino/tree/muse/handover-to-chatgpt-20261209-round2-mediums-firmware
- Local source branch: `muse/round2-mediums-firmware` @ `10a73728578a8d907a4de69d66a09931c950358e`
- Diff base (local): `84183d372aee924521fcd0795d1fdd0abea6425d`
- Staged files: 25 files, 546533 bytes (all UTF-8 verified; within the 16 MiB snapshot limit)
- GitHub snapshot commit SHA: `ab0bd01e1c68524642588a660827396cccad99d7`
- Git bundle (history preservation): `bundles/round2-mediums-firmware.bundle` (40610 bytes, verified `git bundle verify` OK, head `10a73728578a8d907a4de69d66a09931c950358e`)
- Audit issues: AUD-M02-M34 (incl. M08 PARTIAL, M09, M14, M21 NOT FIXED, M23, M24, M28-M34)
- Implementation status: IMPLEMENTED except M08 PARTIAL and M21 NOT FIXED
- Changed files (staged contents at local head):
  - `AGENTS.md`
  - `examples/productions/audio-dual-pixel-bench.shdo`
  - `examples/productions/audio-dual-pixel-bench.txt`
  - `examples/productions/time-machine-first-journey.shdo`
  - `firmware/audio-node-esp32-a1s/ShowduinoAudioNode/src/AudioPixelEngine.cpp`
  - `firmware/c3-pixel-node/ShowduinoC3PixelNode/src/PixelProtocol.cpp`
  - `firmware/shared-pixel/ShowduinoPixelEngine.cpp`
  - `firmware/stage-engine-p4/ShowduinoStageEngineP4/ShowRuntimeOwner.h`
  - `firmware/stage-engine-p4/ShowduinoStageEngineP4/TimelineEngine.h`
  - `firmware/stage-engine-p4/ShowduinoStageEngineP4/src/ShowPixels.cpp`
  - `firmware/stage-engine-p4/ShowduinoStageEngineP4/src/nodes/AudioNodeLink.cpp`
  - `firmware/stage-engine-p4/ShowduinoStageEngineP4/src/nodes/EmergencyNodeLink.cpp`
  - `firmware/stage-engine-p4/ShowduinoStageEngineP4/src/nodes/LampNodeLink.cpp`
  - `firmware/stage-engine-p4/ShowduinoStageEngineP4/src/nodes/MosfetNodeLink.cpp`
  - `firmware/stage-engine-p4/ShowduinoStageEngineP4/src/nodes/PixelNodeLink.cpp`
  - `firmware/stage-engine-p4/ShowduinoStageEngineP4/src/nodes/PixelNodeLink.h`
  - `protocol/showduino_ambience_command.h`
  - `protocol/showduino_pixel_defaults.h`
  - `protocol/showduino_pixel_fx.h`
  - `protocol/showduino_pixel_node.h`
  - `protocol/showduino_shdo.h`
  - `tools/production-tests/test_pixel_segments.cpp`
  - `tools/production-tests/test_shdo.cpp`
  - `tools/production-tests/test_shdo_ambience.cpp`
  - `tools/production-tests/test_timeline_runtime.cpp`

### muse/handover-to-chatgpt-20261209-round2-lows-docs-firmware

- Repository: `new_showduino` — https://github.com/sumkindafreak/new_showduino/tree/muse/handover-to-chatgpt-20261209-round2-lows-docs-firmware
- Local source branch: `muse/round2-lows-docs-firmware` @ `2101a0cf1c7015ad7204cf4f0ac7344ef02a8318`
- Diff base (local): `84183d372aee924521fcd0795d1fdd0abea6425d`
- Staged files: 18 files, 453997 bytes (all UTF-8 verified; within the 16 MiB snapshot limit)
- GitHub snapshot commit SHA: `5f5ffd288803fdc0a745c607a784ec97595394ce`
- Git bundle (history preservation): `bundles/round2-lows-docs-firmware.bundle` (21166 bytes, verified `git bundle verify` OK, head `2101a0cf1c7015ad7204cf4f0ac7344ef02a8318`)
- Audit issues: AUD-L01-L15, SUS-06/SUS-09/SUS-10/SUS-12, DOC-03/05/07/12/13
- Implementation status: IMPLEMENTED
- Changed files (staged contents at local head):
  - `docs/comms-ota.md`
  - `docs/studio-pixel-authoring.md`
  - `docs/v1-feature-matrix.md`
  - `examples/productions/README.md`
  - `examples/productions/all-nodes-bench-test.shdo`
  - `examples/productions/time-machine-first-journey.shdo`
  - `firmware/audio-node-esp32-a1s/ShowduinoAudioNode/src/AudioPixelEngine.cpp`
  - `firmware/c3-pixel-node/ShowduinoC3PixelNode/BoardConfig.h`
  - `firmware/s3-comms-controller/ShowduinoS3CommsController/BoardConfig.h`
  - `firmware/shared-pixel/ShowduinoPixelEngine.cpp`
  - `firmware/stage-engine-p4/README.md`
  - `firmware/stage-engine-p4/ShowduinoStageEngineP4/ShowRuntimeOwner.h`
  - `firmware/stage-engine-p4/ShowduinoStageEngineP4/ShowduinoStageEngineP4.ino`
  - `firmware/stage-engine-p4/ShowduinoStageEngineP4/src/ShowPixels.cpp`
  - `protocol/showduino_shdo.h`
  - `tools/production-tests/test_shdo.cpp`
  - `tools/production-tests/test_timeline_runtime.cpp`
  - `web/studio-v4-overlay/overlay-differences.md`

### muse/handover-to-chatgpt-20261209-round2-s3-timemachine-firmware

- Repository: `new_showduino` — https://github.com/sumkindafreak/new_showduino/tree/muse/handover-to-chatgpt-20261209-round2-s3-timemachine-firmware
- Local source branch: `muse/round2-s3-timemachine-firmware` @ `414f5f037deb39a08c36c0ff1da48ef6a0ddec4c`
- Diff base (local): `84183d372aee924521fcd0795d1fdd0abea6425d`
- Staged files: 7 files, 1742919 bytes (all UTF-8 verified; within the 16 MiB snapshot limit)
- GitHub snapshot commit SHA: `263838078c1ab7c3d4c63a19f1953c8456eb5917`
- Git bundle (history preservation): `bundles/round2-s3-timemachine-firmware.bundle` (215859 bytes, verified `git bundle verify` OK, head `414f5f037deb39a08c36c0ff1da48ef6a0ddec4c`)
- Audit issues: AUD-C07, AUD-H10 (deploy half), AUD-H21
- Implementation status: IMPLEMENTED (host-tested); S3 bundle caf96e6b4016
- Notes: Includes the regenerated S3 Studio WebUI bundle (bundle hash caf96e6b4016). Conflicts with the dev-integration bundle 2b4c04cc9e3c and the Round 3 Studio bundle 7b7a9c1e5512 — see §8.
- Changed files (staged contents at local head):
  - `firmware/s3-comms-controller/ShowduinoS3CommsController/src/web/CommsWebServer.cpp`
  - `firmware/s3-comms-controller/ShowduinoS3CommsController/src/web/WebAssets.generated.h`
  - `firmware/stage-engine-p4/ShowduinoStageEngineP4/src/WebApiHandler.cpp`
  - `protocol/showduino_web_timeline_upload_policy.h`
  - `tools/embed-webui/last-build.json`
  - `tools/production-tests/test_web_timeline_upload_policy.cpp`
  - `web/studio-v4-overlay/overlay-differences.md`

### muse/handover-to-chatgpt-20261209-round2-validator-firmware

- Repository: `new_showduino` — https://github.com/sumkindafreak/new_showduino/tree/muse/handover-to-chatgpt-20261209-round2-validator-firmware
- Local source branch: `muse/round2-validator-firmware` @ `5862c26fc195372c162e3a87c976b8beff27e789`
- Diff base (local): `84183d372aee924521fcd0795d1fdd0abea6425d`
- Staged files: 5 files, 18675 bytes (all UTF-8 verified; within the 16 MiB snapshot limit); 4 pushed to GitHub — see Notes
- GitHub snapshot commit SHA: `dd459b271f78f53af694006e1eebd4b06ebe12a2`
- Git bundle (history preservation): `bundles/round2-validator-firmware.bundle` (7784 bytes, verified `git bundle verify` OK, head `5862c26fc195372c162e3a87c976b8beff27e789`)
- Audit issues: Validator differential harness (audit §11.3/§11.4), CI pin to website 1bd4c12
- Implementation status: IMPLEMENTED (host-tested)
- Notes: Small diff vs the HIGHs base: the validator tool itself lives in the website branch; this branch wires the firmware differential test into CI. Workflow file `.github/workflows/shdo-host-tests.yml` was NOT pushed: the GitHub App lacks the `workflows` permission (403 on tree creation, proven 9 Dec 2026). The file is in the handover archive for manual install.
- Changed files (staged contents at local head):
  - `.github/workflows/shdo-host-tests.yml`
  - `tools/production-tests/run_tests.sh`
  - `tools/production-tests/shdo_compile_cli.cpp`
  - `tools/production-tests/shdo_validator_diff.cjs`
  - `tools/production-tests/shdo_validator_expectations.json`

### muse/handover-to-chatgpt-20261209-round3-m08-firmware

- Repository: `new_showduino` — https://github.com/sumkindafreak/new_showduino/tree/muse/handover-to-chatgpt-20261209-round3-m08-firmware
- Local source branch: `muse/round3-m08-firmware` @ `ef1cbf2cc7d86b1c12fa02375d0d75d41e6cc06c`
- Diff base (local): `dd53caa98c32987b7bbccbe2d5039dbba50138a9`
- Staged files: 19 files, 431937 bytes (all UTF-8 verified; within the 16 MiB snapshot limit)
- GitHub snapshot commit SHA: `c3c9e76d263ff1d39dafe512f0619cb1b6f3aa8e`
- Git bundle (history preservation): `bundles/round3-m08-firmware.bundle` (55034 bytes, verified `git bundle verify` OK, head `ef1cbf2cc7d86b1c12fa02375d0d75d41e6cc06c`)
- Audit issues: M08 auto node reconciliation (Round 3 WS3)
- Implementation status: IMPLEMENTED (host: 167 host checks); node-side replies UNCOMPILED, no bench
- Notes: Diff base is the Round 2 integration head dd53caa. The only Round 3 firmware branch whose source exists as a git branch locally; all other Round 3 work exists only as snapshot trees (see §6).
- Changed files (staged contents at local head):
  - `docs/node-reconciliation-protocol.md`
  - `firmware/audio-node-esp32-a1s/ShowduinoAudioNode/src/AudioCommand.cpp`
  - `firmware/c3-lamp-node/ShowduinoC3LampNode/src/LampProtocol.cpp`
  - `firmware/c3-pixel-node/ShowduinoC3PixelNode/src/PixelProtocol.cpp`
  - `firmware/mosfet-node-esp32/ShowduinoMosfetNode/src/MosfetProtocol.cpp`
  - `firmware/s3-lamp-node/ShowduinoS3LampNode/src/LampProtocol.cpp`
  - `firmware/stage-engine-p4/ShowduinoStageEngineP4/ShowduinoStageEngineP4.ino`
  - `firmware/stage-engine-p4/ShowduinoStageEngineP4/src/nodes/AudioNodeLink.cpp`
  - `firmware/stage-engine-p4/ShowduinoStageEngineP4/src/nodes/AudioNodeLink.h`
  - `firmware/stage-engine-p4/ShowduinoStageEngineP4/src/nodes/LampNodeLink.cpp`
  - `firmware/stage-engine-p4/ShowduinoStageEngineP4/src/nodes/LampNodeLink.h`
  - `firmware/stage-engine-p4/ShowduinoStageEngineP4/src/nodes/MosfetNodeLink.cpp`
  - `firmware/stage-engine-p4/ShowduinoStageEngineP4/src/nodes/MosfetNodeLink.h`
  - `firmware/stage-engine-p4/ShowduinoStageEngineP4/src/nodes/PixelNodeLink.cpp`
  - `firmware/stage-engine-p4/ShowduinoStageEngineP4/src/nodes/PixelNodeLink.h`
  - `protocol/showduino_cue_dedup.h`
  - `protocol/showduino_node_reconcile.h`
  - `tools/production-tests/run_tests.sh`
  - `tools/production-tests/test_node_reconcile.cpp`

### muse/handover-to-chatgpt-20261209-studio

- Repository: `showduino.com` — https://github.com/sumkindafreak/showduino.com/tree/muse/handover-to-chatgpt-20261209-studio
- Local source branch: `muse/dev-studio-integration-2026-12-07` @ `618971dc9549a96ef008f979befc40064ab15ac8`
- Diff base (local): `06820c8fffb48cf96aacbdb8554bfefb3f3b595f`
- Staged files: 18 files, 348330 bytes (all UTF-8 verified; within the 16 MiB snapshot limit)
- GitHub snapshot commit SHA: `d1b2355a53bbf7f24dc31d5624a07c0ef0f6a7f9`
- Git bundle (history preservation): `bundles/studio.bundle` (34452 bytes, verified `git bundle verify` OK, head `618971dc9549a96ef008f979befc40064ab15ac8`)
- Audit issues: M14, L12, export oversize guard; local merges of PR #101/#102/#103
- Implementation status: IMPLEMENTED (host-tested: 7 commands PASS, Session 2)
- Notes: Local merges of PR #101 (website HIGHs), #102 (Studio regression suite) and #103 (explicit P4 ambience binding) are DUPLICATED work — ChatGPT already has them. Muse-unique commits: 582914c (M14/L12) and 618971d (oversize guard). Does NOT contain ChatGPT's UTF-8 wire-byte fix (on chatgpt/release-integration-20261208 @ a3801d1f).
- Changed files (staged contents at local head):
  - `js/shdo_model.js`
  - `js/showduino-pixel-authoring.js`
  - `js/showduino-pixel-constants.js`
  - `js/studio-deploy.js`
  - `js/studio-firmware-limits.js`
  - `js/studio-package.js`
  - `js/studio-projects.js`
  - `js/studio-v4.js`
  - `tests/fixtures/all-nodes-bench-test.shdo`
  - `tests/fixtures/audio-dual-pixel-bench.shdo`
  - `tests/fixtures/first-audio-test.shdo`
  - `tests/fixtures/time-machine-first-journey.shdo`
  - `tests/studio-export-oversize-guard.test.cjs`
  - `tests/studio-firmware-upload-policy.test.cjs`
  - `tests/studio-lamp-authoring.test.cjs`
  - `tests/studio-pixel-line.test.cjs`
  - `tests/studio-ram-deploy-supplied-productions.test.cjs`
  - `tests/studio-shdo-v2.test.cjs`

### muse/handover-to-chatgpt-20261209-round2-website

- Repository: `showduino.com` — https://github.com/sumkindafreak/showduino.com/tree/muse/handover-to-chatgpt-20261209-round2-website
- Local source branch: `muse/round2-integration-website` @ `e1323503f9338b292cef6b3bdce8b4894fcbce92`
- Diff base (local): `84c7251cd7898142b4e837d76655254bb8a0d137`
- Staged files: 126 files, 1262501 bytes (all UTF-8 verified; within the 16 MiB snapshot limit); 125 pushed to GitHub — see Notes
- GitHub snapshot commit SHA: `cdf68c076ea95b5792f8dbe1b2336b67d7cbfe9c`
- Git bundle (history preservation): `bundles/round2-website.bundle` (167888 bytes, verified `git bundle verify` OK, head `e1323503f9338b292cef6b3bdce8b4894fcbce92`)
- Audit issues: Round 2 integration (website): cue policy, MEDIUMs, LOWs, S3/Time Machine, validator
- Implementation status: IMPLEMENTED (host-tested)
- Notes: Integration merge of the five Round 2 website workstreams below. Diff base is the Round 2 website HIGHs base 84c7251. Workflow file `.github/workflows/studio-validate.yml` was NOT pushed: the GitHub App lacks the `workflows` permission (403 on tree creation, proven 9 Dec 2026). The file is in the handover archive for manual install.
- Changed files (staged contents at local head):
  - `.github/workflows/studio-validate.yml`
  - `docs.html`
  - `docs/STUDIO_AUDIO_INTEGRATION.md`
  - `docs/STUDIO_CREATOR_DEPLOYMENT.md`
  - `docs/STUDIO_DEVICE_TEST_CHECKLIST.md`
  - `docs/STUDIO_V4_FEATURES.md`
  - `docs/cue-failure-policy.md`
  - `js/api.js`
  - `js/panels.js`
  - `js/shdo_model.js`
  - `js/showduino-cue-policy.js`
  - `js/showduino-mosfet-authoring.js`
  - `js/showduino-pixel-authoring.js`
  - `js/studio-deploy.js`
  - `js/studio-firmware-limits.js`
  - `js/studio-package.js`
  - `js/studio-projects.js`
  - `js/studio-v4.js`
  - `studio.html`
  - `tests/fixtures/all-nodes-bench-test.shdo`
  - `tests/fixtures/audio-dual-pixel-bench.shdo`
  - `tests/fixtures/shdo-parity-canonical.shdo`
  - `tests/fixtures/shdo-smoke-deployable.shdo`
  - `tests/fixtures/shdo-validator/v00-valid-base.shdo`
  - `tests/fixtures/shdo-validator/v01-deep-nesting.shdo`
  - `tests/fixtures/shdo-validator/v01-nesting-10-ok.shdo`
  - `tests/fixtures/shdo-validator/v01-too-large.shdo`
  - `tests/fixtures/shdo-validator/v01-trailing-data.shdo`
  - `tests/fixtures/shdo-validator/v02-wrong-package-format.shdo`
  - `tests/fixtures/shdo-validator/v02-wrong-package-version.shdo`
  - `tests/fixtures/shdo-validator/v02-wrong-schema.shdo`
  - `tests/fixtures/shdo-validator/v03-bad-production-id.shdo`
  - `tests/fixtures/shdo-validator/v03-missing-project-name.shdo`
  - `tests/fixtures/shdo-validator/v03-missing-project.shdo`
  - `tests/fixtures/shdo-validator/v04-duplicate-safety.shdo`
  - `tests/fixtures/shdo-validator/v04-no-safety.shdo`
  - `tests/fixtures/shdo-validator/v04-safeoff-false.shdo`
  - `tests/fixtures/shdo-validator/v04-safety-autoresume.shdo`
  - `tests/fixtures/shdo-validator/v04-safety-ok.shdo`
  - `tests/fixtures/shdo-validator/v04-safety-pixel-override.shdo`
  - `tests/fixtures/shdo-validator/v05-obsolete-transport.shdo`
  - `tests/fixtures/shdo-validator/v05-wrong-runtime-authority.shdo`
  - `tests/fixtures/shdo-validator/v06-dmx-type.shdo`
  - `tests/fixtures/shdo-validator/v06-raw-estop-command.shdo`
  - `tests/fixtures/shdo-validator/v06-relay-type.shdo`
  - `tests/fixtures/shdo-validator/v06-trigger-type.shdo`
  - `tests/fixtures/shdo-validator/v07-missing-device.shdo`
  - `tests/fixtures/shdo-validator/v07-wrong-route.shdo`
  - `tests/fixtures/shdo-validator/v08-all-disabled.shdo`
  - `tests/fixtures/shdo-validator/v08-empty-clips.shdo`
  - `tests/fixtures/shdo-validator/v08-too-many-clips.shdo`
  - `tests/fixtures/shdo-validator/v09-ambience-bad-path.shdo`
  - `tests/fixtures/shdo-validator/v09-ambience-ok.shdo`
  - `tests/fixtures/shdo-validator/v09-audio-name-47-ok.shdo`
  - `tests/fixtures/shdo-validator/v09-audio-traversal.shdo`
  - `tests/fixtures/shdo-validator/v09-long-audio-name.shdo`
  - `tests/fixtures/shdo-validator/v10-bad-escape.shdo`
  - `tests/fixtures/shdo-validator/v10-escape-in-metadata-ok.shdo`
  - `tests/fixtures/shdo-validator/v10-fractional-start.shdo`
  - `tests/fixtures/shdo-validator/v10-key-31-ok.shdo`
  - `tests/fixtures/shdo-validator/v10-long-effect.shdo`
  - `tests/fixtures/shdo-validator/v10-long-id.shdo`
  - `tests/fixtures/shdo-validator/v10-long-key.shdo`
  - `tests/fixtures/shdo-validator/v10-long-name.shdo`
  - `tests/fixtures/shdo-validator/v10-long-type.shdo`
  - `tests/fixtures/shdo-validator/v10-negative-start.shdo`
  - `tests/fixtures/shdo-validator/v10-string-start.shdo`
  - `tests/fixtures/shdo-validator/v11-bad-lamp-node.shdo`
  - `tests/fixtures/shdo-validator/v11-bad-pixel-range.shdo`
  - `tests/fixtures/shdo-validator/v11-lamp-node-ok.shdo`
  - `tests/fixtures/shdo-validator/v11-mosfet-0.shdo`
  - `tests/fixtures/shdo-validator/v11-mosfet-9.shdo`
  - `tests/fixtures/shdo-validator/v11-pixel-range-device-level-ignored.shdo`
  - `tests/fixtures/shdo-validator/v11-pixel-range-ok.shdo`
  - `tests/fixtures/shdo-validator/v12-out5.shdo`
  - `tests/fixtures/shdo-validator/v12-pwm-mode.shdo`
  - `tests/fixtures/shdo-validator/v12-unknown-mode.shdo`
  - `tests/fixtures/shdo-validator/v13-named-segment-17-ok.shdo`
  - `tests/fixtures/shdo-validator/v13-seventeen-auto-pixel.shdo`
  - `tests/fixtures/shdo-validator/v13-seventeen-simultaneous.shdo`
  - `tests/fixtures/shdo-validator/v13-sixteen-auto-pixel-ok.shdo`
  - `tests/fixtures/shdo-validator/v14-duplicate-clip-ids.shdo`
  - `tests/fixtures/shdo-validator/v14-duplicate-device-ids.shdo`
  - `tests/fixtures/shdo-validator/v15-audio-overlap.shdo`
  - `tests/fixtures/shdo-validator/v15-audio-sequential-ok.shdo`
  - `tests/fixtures/shdo-validator/v16-held-mosfet-terminated-ok.shdo`
  - `tests/fixtures/shdo-validator/v16-held-mosfet.shdo`
  - `tests/fixtures/shdo-validator/v17-empty-type.shdo`
  - `tests/fixtures/shdo-validator/v17-no-scenes.shdo`
  - `tests/fixtures/shdo-validator/v17-unreferenced-clip.shdo`
  - `tests/fixtures/shdo-validator/v18-duration-mismatch.shdo`
  - `tests/fixtures/shdo-validator/v19-red-clamp.shdo`
  - `tests/fixtures/shdo-validator/v19-volume-100-ok.shdo`
  - `tests/fixtures/shdo-validator/v19-volume-101.shdo`
  - `tests/fixtures/shdo-validator/v20-pixel-effect-alias-ok.shdo`
  - `tests/fixtures/shdo-validator/v20-unknown-lamp-effect.shdo`
  - `tests/fixtures/shdo-validator/v20-unknown-pixel-effect.shdo`
  - `tests/fixtures/shdo-validator/v21-audio-same-ms.shdo`
  - `tests/fixtures/shdo-validator/v22-raw-pixel-ok.shdo`
  - `tests/fixtures/shdo-validator/v23-ignored-sections.shdo`
  - `tests/fixtures/time-machine-first-journey.shdo`
  - `tests/shdo-validator.test.cjs`
  - `tests/studio-api-audio.test.cjs`
  - `tests/studio-audio-filename-limit.test.cjs`
  - `tests/studio-audio-node-pixels.test.cjs`
  - `tests/studio-cue-policy.test.cjs`
  - `tests/studio-estop-node-pixels.test.cjs`
  - `tests/studio-firmware-limits.test.cjs`
  - `tests/studio-firmware-upload-policy.test.cjs`
  - `tests/studio-import-deploy-limit.test.cjs`
  - `tests/studio-lamp-authoring.test.cjs`
  - `tests/studio-mosfet-pulse.test.cjs`
  - `tests/studio-overlap-conflicts.test.cjs`
  - `tests/studio-parity-fixture.test.cjs`
  - `tests/studio-pixel-effects.test.cjs`
  - `tests/studio-pixel-global-brightness.test.cjs`
  - `tests/studio-ram-deploy-supplied-productions.test.cjs`
  - `tests/studio-shdo-v2.test.cjs`
  - `tools/check-firmware-docs.mjs`
  - `tools/shdo-validator/README.md`
  - `tools/shdo-validator/cli.cjs`
  - `tools/shdo-validator/corpus-expectations.json`
  - `tools/shdo-validator/fixtures/generate-fixtures.cjs`
  - `tools/shdo-validator/generate-limits.mjs`
  - `tools/shdo-validator/limits.json`
  - `tools/shdo-validator/shdo-validate.cjs`

### muse/handover-to-chatgpt-20261209-round2-cue-policy-website

- Repository: `showduino.com` — https://github.com/sumkindafreak/showduino.com/tree/muse/handover-to-chatgpt-20261209-round2-cue-policy-website
- Local source branch: `muse/round2-cue-policy-website` @ `4a8ba33d71895825a360500c5f2d0f4651746ca5`
- Diff base (local): `84c7251cd7898142b4e837d76655254bb8a0d137`
- Staged files: 7 files, 113601 bytes (all UTF-8 verified; within the 16 MiB snapshot limit)
- GitHub snapshot commit SHA: `d1783eed586ad4190f16163199cd48a2aad239c0`
- Git bundle (history preservation): `bundles/round2-cue-policy-website.bundle` (13911 bytes, verified `git bundle verify` OK, head `4a8ba33d71895825a360500c5f2d0f4651746ca5`)
- Audit issues: Cue failure policy (Studio-facing)
- Implementation status: IMPLEMENTED
- Changed files (staged contents at local head):
  - `docs/cue-failure-policy.md`
  - `js/shdo_model.js`
  - `js/showduino-cue-policy.js`
  - `js/studio-deploy.js`
  - `js/studio-package.js`
  - `studio.html`
  - `tests/studio-cue-policy.test.cjs`

### muse/handover-to-chatgpt-20261209-round2-mediums-website

- Repository: `showduino.com` — https://github.com/sumkindafreak/showduino.com/tree/muse/handover-to-chatgpt-20261209-round2-mediums-website
- Local source branch: `muse/round2-mediums-website` @ `be19e6be54b5ae46b8ddabfa0cadb18a3e2c5d40`
- Diff base (local): `84c7251cd7898142b4e837d76655254bb8a0d137`
- Staged files: 26 files, 450261 bytes (all UTF-8 verified; within the 16 MiB snapshot limit)
- GitHub snapshot commit SHA: `7d2bdc556fbbcb69693484f4bc107dc11a3a4568`
- Git bundle (history preservation): `bundles/round2-mediums-website.bundle` (53325 bytes, verified `git bundle verify` OK, head `be19e6be54b5ae46b8ddabfa0cadb18a3e2c5d40`)
- Audit issues: AUD-M24 (Studio half), M28, M30-M34
- Implementation status: IMPLEMENTED
- Changed files (staged contents at local head):
  - `docs/STUDIO_AUDIO_INTEGRATION.md`
  - `js/api.js`
  - `js/panels.js`
  - `js/shdo_model.js`
  - `js/showduino-mosfet-authoring.js`
  - `js/showduino-pixel-authoring.js`
  - `js/studio-deploy.js`
  - `js/studio-package.js`
  - `js/studio-v4.js`
  - `tests/fixtures/audio-dual-pixel-bench.shdo`
  - `tests/fixtures/shdo-parity-canonical.shdo`
  - `tests/fixtures/shdo-smoke-deployable.shdo`
  - `tests/fixtures/time-machine-first-journey.shdo`
  - `tests/studio-api-audio.test.cjs`
  - `tests/studio-audio-filename-limit.test.cjs`
  - `tests/studio-audio-node-pixels.test.cjs`
  - `tests/studio-estop-node-pixels.test.cjs`
  - `tests/studio-firmware-upload-policy.test.cjs`
  - `tests/studio-lamp-authoring.test.cjs`
  - `tests/studio-mosfet-pulse.test.cjs`
  - `tests/studio-overlap-conflicts.test.cjs`
  - `tests/studio-parity-fixture.test.cjs`
  - `tests/studio-pixel-effects.test.cjs`
  - `tests/studio-pixel-global-brightness.test.cjs`
  - `tests/studio-ram-deploy-supplied-productions.test.cjs`
  - `tests/studio-shdo-v2.test.cjs`

### muse/handover-to-chatgpt-20261209-round2-lows-docs-website

- Repository: `showduino.com` — https://github.com/sumkindafreak/showduino.com/tree/muse/handover-to-chatgpt-20261209-round2-lows-docs-website
- Local source branch: `muse/round2-lows-docs-website` @ `4d5d309ed004c03e92308c66bfe3509bea3eb886`
- Diff base (local): `84c7251cd7898142b4e837d76655254bb8a0d137`
- Staged files: 16 files, 226582 bytes (all UTF-8 verified; within the 16 MiB snapshot limit); 15 pushed to GitHub — see Notes
- GitHub snapshot commit SHA: `2a96ec452c47e3c9aaf230c76dd0400600fda664`
- Notes: Workflow file `.github/workflows/studio-validate.yml` was NOT pushed: the GitHub App lacks the `workflows` permission (403 on tree creation, proven 9 Dec 2026). The file is in the handover archive for manual install.
- Git bundle (history preservation): `bundles/round2-lows-docs-website.bundle` (15675 bytes, verified `git bundle verify` OK, head `4d5d309ed004c03e92308c66bfe3509bea3eb886`)
- Audit issues: AUD-L01, L04, L05, L08, L12, L13; DOC-01/02/08/10/11/14
- Implementation status: IMPLEMENTED
- Changed files (staged contents at local head):
  - `.github/workflows/studio-validate.yml`
  - `docs.html`
  - `docs/STUDIO_AUDIO_INTEGRATION.md`
  - `docs/STUDIO_CREATOR_DEPLOYMENT.md`
  - `docs/STUDIO_DEVICE_TEST_CHECKLIST.md`
  - `docs/STUDIO_V4_FEATURES.md`
  - `js/studio-deploy.js`
  - `js/studio-firmware-limits.js`
  - `js/studio-projects.js`
  - `tests/fixtures/all-nodes-bench-test.shdo`
  - `tests/fixtures/time-machine-first-journey.shdo`
  - `tests/studio-firmware-limits.test.cjs`
  - `tests/studio-import-deploy-limit.test.cjs`
  - `tests/studio-lamp-authoring.test.cjs`
  - `tests/studio-shdo-v2.test.cjs`
  - `tools/check-firmware-docs.mjs`

### muse/handover-to-chatgpt-20261209-round2-s3-timemachine-website

- Repository: `showduino.com` — https://github.com/sumkindafreak/showduino.com/tree/muse/handover-to-chatgpt-20261209-round2-s3-timemachine-website
- Local source branch: `muse/round2-s3-timemachine-website` @ `0006bb43afb08276572c85b4abc5fe449fbb8c24`
- Diff base (local): `84c7251cd7898142b4e837d76655254bb8a0d137`
- Staged files: 2 files, 43708 bytes (all UTF-8 verified; within the 16 MiB snapshot limit)
- GitHub snapshot commit SHA: `863e8e6ea4e869b6a589330914a093edca8d49be`
- Git bundle (history preservation): `bundles/round2-s3-timemachine-website.bundle` (4722 bytes, verified `git bundle verify` OK, head `0006bb43afb08276572c85b4abc5fe449fbb8c24`)
- Audit issues: AUD-H10 (deploy half), AUD-H21 (Time Machine RAM-deployable)
- Implementation status: IMPLEMENTED
- Changed files (staged contents at local head):
  - `js/studio-deploy.js`
  - `tests/studio-ram-deploy-supplied-productions.test.cjs`

### muse/handover-to-chatgpt-20261209-round2-validator-website

- Repository: `showduino.com` — https://github.com/sumkindafreak/showduino.com/tree/muse/handover-to-chatgpt-20261209-round2-validator-website
- Local source branch: `muse/round2-validator-website` @ `1bd4c128ce6633c320b2d47c8b06e0cd16c4edd7`
- Diff base (local): `84c7251cd7898142b4e837d76655254bb8a0d137`
- Staged files: 87 files, 649436 bytes (all UTF-8 verified; within the 16 MiB snapshot limit); 86 pushed to GitHub — see Notes
- GitHub snapshot commit SHA: `642131a36a6bdb6ca83084482bf1c61ce96608c8`
- Notes: Workflow file `.github/workflows/studio-validate.yml` was NOT pushed: the GitHub App lacks the `workflows` permission (403 on tree creation, proven 9 Dec 2026). The file is in the handover archive for manual install.
- Git bundle (history preservation): `bundles/round2-validator-website.bundle` (75782 bytes, verified `git bundle verify` OK, head `1bd4c128ce6633c320b2d47c8b06e0cd16c4edd7`)
- Audit issues: Standalone .shdo validator, rules V01-V23, 77 fixtures, CI wiring (audit §11)
- Implementation status: IMPLEMENTED; 40-file corpus, 0 disagreements in the differential harness
- Changed files (staged contents at local head):
  - `.github/workflows/studio-validate.yml`
  - `docs/STUDIO_CREATOR_DEPLOYMENT.md`
  - `tests/fixtures/shdo-validator/v00-valid-base.shdo`
  - `tests/fixtures/shdo-validator/v01-deep-nesting.shdo`
  - `tests/fixtures/shdo-validator/v01-nesting-10-ok.shdo`
  - `tests/fixtures/shdo-validator/v01-too-large.shdo`
  - `tests/fixtures/shdo-validator/v01-trailing-data.shdo`
  - `tests/fixtures/shdo-validator/v02-wrong-package-format.shdo`
  - `tests/fixtures/shdo-validator/v02-wrong-package-version.shdo`
  - `tests/fixtures/shdo-validator/v02-wrong-schema.shdo`
  - `tests/fixtures/shdo-validator/v03-bad-production-id.shdo`
  - `tests/fixtures/shdo-validator/v03-missing-project-name.shdo`
  - `tests/fixtures/shdo-validator/v03-missing-project.shdo`
  - `tests/fixtures/shdo-validator/v04-duplicate-safety.shdo`
  - `tests/fixtures/shdo-validator/v04-no-safety.shdo`
  - `tests/fixtures/shdo-validator/v04-safeoff-false.shdo`
  - `tests/fixtures/shdo-validator/v04-safety-autoresume.shdo`
  - `tests/fixtures/shdo-validator/v04-safety-ok.shdo`
  - `tests/fixtures/shdo-validator/v04-safety-pixel-override.shdo`
  - `tests/fixtures/shdo-validator/v05-obsolete-transport.shdo`
  - `tests/fixtures/shdo-validator/v05-wrong-runtime-authority.shdo`
  - `tests/fixtures/shdo-validator/v06-dmx-type.shdo`
  - `tests/fixtures/shdo-validator/v06-raw-estop-command.shdo`
  - `tests/fixtures/shdo-validator/v06-relay-type.shdo`
  - `tests/fixtures/shdo-validator/v06-trigger-type.shdo`
  - `tests/fixtures/shdo-validator/v07-missing-device.shdo`
  - `tests/fixtures/shdo-validator/v07-wrong-route.shdo`
  - `tests/fixtures/shdo-validator/v08-all-disabled.shdo`
  - `tests/fixtures/shdo-validator/v08-empty-clips.shdo`
  - `tests/fixtures/shdo-validator/v08-too-many-clips.shdo`
  - `tests/fixtures/shdo-validator/v09-ambience-bad-path.shdo`
  - `tests/fixtures/shdo-validator/v09-ambience-ok.shdo`
  - `tests/fixtures/shdo-validator/v09-audio-name-47-ok.shdo`
  - `tests/fixtures/shdo-validator/v09-audio-traversal.shdo`
  - `tests/fixtures/shdo-validator/v09-long-audio-name.shdo`
  - `tests/fixtures/shdo-validator/v10-bad-escape.shdo`
  - `tests/fixtures/shdo-validator/v10-escape-in-metadata-ok.shdo`
  - `tests/fixtures/shdo-validator/v10-fractional-start.shdo`
  - `tests/fixtures/shdo-validator/v10-key-31-ok.shdo`
  - `tests/fixtures/shdo-validator/v10-long-effect.shdo`
  - `tests/fixtures/shdo-validator/v10-long-id.shdo`
  - `tests/fixtures/shdo-validator/v10-long-key.shdo`
  - `tests/fixtures/shdo-validator/v10-long-name.shdo`
  - `tests/fixtures/shdo-validator/v10-long-type.shdo`
  - `tests/fixtures/shdo-validator/v10-negative-start.shdo`
  - `tests/fixtures/shdo-validator/v10-string-start.shdo`
  - `tests/fixtures/shdo-validator/v11-bad-lamp-node.shdo`
  - `tests/fixtures/shdo-validator/v11-bad-pixel-range.shdo`
  - `tests/fixtures/shdo-validator/v11-lamp-node-ok.shdo`
  - `tests/fixtures/shdo-validator/v11-mosfet-0.shdo`
  - `tests/fixtures/shdo-validator/v11-mosfet-9.shdo`
  - `tests/fixtures/shdo-validator/v11-pixel-range-device-level-ignored.shdo`
  - `tests/fixtures/shdo-validator/v11-pixel-range-ok.shdo`
  - `tests/fixtures/shdo-validator/v12-out5.shdo`
  - `tests/fixtures/shdo-validator/v12-pwm-mode.shdo`
  - `tests/fixtures/shdo-validator/v12-unknown-mode.shdo`
  - `tests/fixtures/shdo-validator/v13-named-segment-17-ok.shdo`
  - `tests/fixtures/shdo-validator/v13-seventeen-auto-pixel.shdo`
  - `tests/fixtures/shdo-validator/v13-seventeen-simultaneous.shdo`
  - `tests/fixtures/shdo-validator/v13-sixteen-auto-pixel-ok.shdo`
  - `tests/fixtures/shdo-validator/v14-duplicate-clip-ids.shdo`
  - `tests/fixtures/shdo-validator/v14-duplicate-device-ids.shdo`
  - `tests/fixtures/shdo-validator/v15-audio-overlap.shdo`
  - `tests/fixtures/shdo-validator/v15-audio-sequential-ok.shdo`
  - `tests/fixtures/shdo-validator/v16-held-mosfet-terminated-ok.shdo`
  - `tests/fixtures/shdo-validator/v16-held-mosfet.shdo`
  - `tests/fixtures/shdo-validator/v17-empty-type.shdo`
  - `tests/fixtures/shdo-validator/v17-no-scenes.shdo`
  - `tests/fixtures/shdo-validator/v17-unreferenced-clip.shdo`
  - `tests/fixtures/shdo-validator/v18-duration-mismatch.shdo`
  - `tests/fixtures/shdo-validator/v19-red-clamp.shdo`
  - `tests/fixtures/shdo-validator/v19-volume-100-ok.shdo`
  - `tests/fixtures/shdo-validator/v19-volume-101.shdo`
  - `tests/fixtures/shdo-validator/v20-pixel-effect-alias-ok.shdo`
  - `tests/fixtures/shdo-validator/v20-unknown-lamp-effect.shdo`
  - `tests/fixtures/shdo-validator/v20-unknown-pixel-effect.shdo`
  - `tests/fixtures/shdo-validator/v21-audio-same-ms.shdo`
  - `tests/fixtures/shdo-validator/v22-raw-pixel-ok.shdo`
  - `tests/fixtures/shdo-validator/v23-ignored-sections.shdo`
  - `tests/shdo-validator.test.cjs`
  - `tools/shdo-validator/README.md`
  - `tools/shdo-validator/cli.cjs`
  - `tools/shdo-validator/corpus-expectations.json`
  - `tools/shdo-validator/fixtures/generate-fixtures.cjs`
  - `tools/shdo-validator/generate-limits.mjs`
  - `tools/shdo-validator/limits.json`
  - `tools/shdo-validator/shdo-validate.cjs`

## 4. Branches NOT published (by design)

- `muse/round3-policy-website` (0 new commits on `e132350`), `muse/round3-validator-firmware`, `muse/round3-validator-website` (0 new commits) — nothing to transfer.
- `muse/audit-highs-*` (PRs #97 firmware / #101 website), `muse/website-fixes-w01-w83` (website PR #97, merged 2 Dec 2026), `handover-docs` (on `main` via merged PR #100, merge `855b2226`) — already published; verified present remotely, not re-pushed.
- `muse/round3-emergency-firmware` as-is — **REJECTED, never publish, never flash** (see §7).
- `chatgpt/release-integration-20261208` (both repos) — ChatGPT's vehicle; not modified.

## 5. Documentation branch (published)

- Target branch: `muse/handover-to-chatgpt-20261209-docs` in `sumkindafreak/new_showduino`, path `docs/handover-to-chatgpt-20261209/` (does NOT clobber existing `docs/handover/` on `main`).
- GitHub snapshot commit SHA: `384d483ef7511d1bfc1c6afc48a3e026890a0cd0` (initial docs snapshot — this manifest was then re-pushed to the same branch with the SHAs filled in; the branch head is the commit carrying this file).
- Staged: 36 files, ~1.4 MB, all UTF-8 verified (plus `MUSE_TO_CHATGPT_HANDOVER.md`, this file, to be added at push time).
- Contents:
  - `final-audit-2026-12-09/` — the 8 final-audit deliverables: `FINAL_CROSS_REPOSITORY_AUDIT_2026-12-09.md` (51,404 B), `AUDIT_TRACKER_RECONCILED.md`, `BRANCH_INTEGRATION_REGISTER.md`, `CHATGPT_MUSE_RECONCILIATION.md`, `FINAL_HARDWARE_TEST_PLAN.md`, `FIRMWARE_BUILD_READINESS.md`, `REMAINING_DEVELOPMENT_TASKS.md`, `SHOWDUINO_V1_RELEASE_GATES.md`; plus `working/` papers `chatgpt-branches.md`, `emergency-hardware-docs.md`, `firmware.md`, `website-studio.md`.
  - `AUDIT_REFRESH_2026-12-09.md`, `IMPLEMENTATION_FIRMWARE_2026-12-07.md`, `IMPLEMENTATION_STUDIO_2026-12-07.md`, `SESSION_2_IMPLEMENTATION_REPORT_2026-12-08.md`, `studio-integration-test-log-2026-12-07.txt`.
  - `review/` — `SHDO_AUDIT.md`, `AUDIT_RECONCILIATION_2026-12-07.md`, `AUDIT_FIXES_CHECK.md`, `HANDOVER.md`, `HANDOVER_INVENTORY.txt`, `HIGHS_FIX_REPORT.md`, `BENCH_CHECKLIST.md`, `ROUND2_REPORT.md`, `INTEGRATION_REGISTER_WORKING.md`, `BUG_REVIEW.md`, `DIRECTOR_V11_REVIEW.md`, `FIX_CLUSTER_PLAN.md`.
  - `website-review/` — `APPLY_REPORT.md`, `FIX_TRACKER.md`, `FIX_REPORT.md`, `LIVE_VERIFICATION.md`, `CSP_HASHES.md`, `W50_RECOMMENDATION.md`, `mediums-UPLOAD-STATUS.md`.
- **Annotation (staged copies only — local originals untouched):** a dated handover addendum was prepended to `FINAL_CROSS_REPOSITORY_AUDIT_2026-12-09.md` and `FIRMWARE_BUILD_READINESS.md`: "HANDOVER ADDENDUM — 9 Dec 2026: the audit's statement that 'no firmware has ever been compiled anywhere in this programme' is SUPERSEDED by verified GitHub CI evidence: firmware PR #101 (open draft, head 8faac6b3c, 27 check-runs all success), Actions run 48072663279 (Bench firmware packages, 2026-12-08, success, 10/10 jobs — 9 targets + FastLED Director — 10 artifacts with SHA-256 digests), commit 8faac6b3c (merge with main, 512-cue V1 limit proposal, regression tests, GPIO25 doc correction). CI compilation is not bench verification: no evidence in this handover shows firmware flashed to hardware or passing a physical test." All historical evidence in the documents is otherwise intact; annotated, not silently rewritten.

## 6. What could NOT be transferred, and where it lives instead

### 6a. Round 3 work that exists only as snapshot trees — NOT transferred as branches

The Round 3 commits for H24, policy, Studio and the emergency work do not exist as git objects in any vetted local repository (checked in `showduino-dev` and `showduino-review/fix-highs`, both repos). They exist only as full-repo snapshot trees under `~/workspace/showduino-review/round3/ws-*/`. Those trees were flagged by the runtime's execution-risk check during this handover, and the publisher did **not** run git commands inside them, extract diffs from them, or copy files out of them. They are therefore **NOT in any branch and NOT in the archive**. Transfer requires Toby's explicit confirmation to process those trees, after which the same diff-and-snapshot procedure used for §3 applies. Affected items:

- **WS2 / H24 (Round 3)** — claimed: `muse/round3-h24-firmware` @ `299d007` (1 commit on `dd53caa`): audio-pixel freeze, lamp flame continuity, MOSFET re-anchor, duplicate `pixelEngineEmergency()` fix; 600 host checks PASS. Local tree: `~/workspace/showduino-review/round3/ws-h24/`. Report: `~/workspace/showduino-review/round3/reports/ws-h24.md`.
- **WS4 / cue policy (Round 3)** — claimed: `muse/round3-policy-firmware` @ `fb420bb` (1 commit on `dd53caa`): carried cue class end-to-end, M30 refusal `SHDO_PULSE_TRUNCATED`, SUS-03 MP3 loop gap, SUS-12 Fire cost; 689 host checks PASS. Local tree: `~/workspace/showduino-review/round3/ws-policy/`. No ws-policy report exists.
- **WS6 / Studio (Round 3)** — claimed: firmware `muse/round3-studio-firmware` @ `39186eb` (2 commits: overlay 4→1 + bundle `7b7a9c1e5512`, first-audio-test window 22000→4000 ms; 599 host checks PASS) and website `muse/round3-studio-website` @ `0e707b4` (2 commits; 48/48 PASS). Local trees: `~/workspace/showduino-review/round3/ws-studio/`. Report: `~/workspace/showduino-review/round3/reports/ws-studio.md`. **PARTIAL:** Time Machine Export-button file 69,403 B still over the 48 KiB limit — open decision (plain-compact 45,920 B fits).
- **WS1 / emergency latch-only (Round 3)** — claimed cleaned branch `muse/handover-to-chatgpt-20261209-round3-emergency-latch-only` was to be built by cherry-picking `cdd4c1a` onto `dd53caa` and reverting only the NC polarity change. The source commit `cdd4c1a` exists only in the flagged snapshot tree (`~/workspace/showduino-review/round3/ws-emergency/`), so the cleaned branch could **not** be built or verified. **Do not publish the trap commit as-is under any circumstances** (see §7). Report: `~/workspace/showduino-review/round3/reports/ws-emergency.md`.
- **WS5 / validator (Round 3)** — 0 new commits on both repos; nothing to transfer (validator is Round 2 only).
- **Round 3 reports** — `~/workspace/showduino-review/round3/reports/`: `ws-emergency.md`, `ws-h24.md`, `ws-m08.md`, `ws-studio.md`, `audio-inventory.md`, `docs-audit.md`, `github-integration-status.md`. Not copied into the docs branch or the archive (same execution-risk flag). **Audio inventory / M21 BLOCKED:** 16 files missing including `machine.wav`, `whales.wav`, `system-test.wav` — nothing fabricated; M21 stays awaiting real files/durations.
- **Time Machine .shdo files** — `~/workspace/showduino-review/round3/reports/time-machine-first-journey.compact.shdo` (45,920 B, fits the 48 KiB P4 persist limit) and `time-machine-first-journey.studio-export.shdo` (69,403 B, over the limit). Not copied into the archive (same flag). The compact file's contents are the export-route decision input; the 69,403 B file is the open decision in §8.

### 6b. Workflow files — NOT transferred to GitHub (permission), archive carries the vetted subset

- The GitHub App lacks the `workflows` permission: workflow files are 403-blocked via the connector. The 4 manual workflow files under `~/workspace/showduino-review/round3/manual-workflow-files/` (`showduino.com/.github/workflows/studio-validate.yml`; `new_showduino/.github/workflows/p4-stage-engine-build.yml`, `embed-s3-studio.yml`, `shdo-host-tests.yml`) plus their `INSTRUCTIONS.md` were **not** copied (same execution-risk flag on the `round3/` tree) and were **not** attempted as a snapshot, because the attempt would require staging files out of that tree. They remain at their local paths above; install manually from there once Toby confirms processing the tree.
- The website-review workflow files **are** in the archive (see §6c): `fixes/work-highs/.github/workflows/` (`studio-validate.yml`, `website-production-smoke.yml`, `website-static-smoke.yml`, each with a `.sha` sidecar) and `fixes/work-workflows-retry/database-rls-tests.yml`. A snapshot attempt of these onto GitHub was **not** made — the App 403s workflow files (proven by the round2-firmware push in this run); install manually per the archive README. Do **not** retry a 403-rejected workflow snapshot through the connector.

### 6c. The downloadable archive

- Local staging: `~/workspace/showduino-dev/handover-publish/` — staging dirs per branch, `paths/*.paths` (NUL-delimited manifests), `bundles/*.bundle`, `docs/` (docs-branch staging).
- Archive contents (uploaded 9 Dec 2026 — see URL below): all 15 verified git bundles from §3; this manifest; the website-review workflow files from §6b; an `ARCHIVE_README.md` with install/restore instructions. **NOT included:** anything from `~/workspace/showduino-review/round3/` or `round2/` snapshot trees (§6a/§6b); no credentials; no executable git hooks.
- Archive URL / expiry: **UPLOADED** — https://muse.ai/files/1102128919643883/2321732521940451/b8yyk6e71d22nlpomcuena8o/showduino-handover-20261209.zip, expires **2026-12-11T13:55:39Z**. Muse links expire and anyone with the link can access the file. Local copy: `~/workspace/showduino-dev/handover-publish/showduino-handover-20261209.zip` (1,724,631 bytes, 25 entries, integrity-checked).)
- Restoring a bundle: `git clone <repo-url> <dir> && cd <dir> && git fetch <bundle-file> '<branch>:<branch>'` — or `git bundle unbundle <file>` to inspect; the bundle head is the exact local SHA in §3. Bundles require their base commit to be present (firmware Round 2 bundles require `84183d3`; M08 requires `dd53caa`; website Round 2 bundles require `84c7251`; dev branches require `c0c2ddf` / `06820c8`).

## 7. Emergency system — preserve every implementation for comparison; do NOT resolve

Installed wiring (Toby, 2026-12-07 23:47 GMT): **GPIO25 is a momentary push button, normally-open, momentary active-LOW.** Pin assignments must not be silently changed.

- **Muse F-02 boots UNLATCHED on unknown NVS** vs **ChatGPT boots LATCHED on unknown NVS** — conflicting implementations; founder decision required. Muse's latch: `firmware/stage-engine-p4/ShowduinoStageEngineP4/src/EmergencyLatchStore.{h,cpp}` + `protocol/showduino_emergency_latch.h` (branch §3 firmware).
- **Muse F-03 invalidation + RESUME refusal** vs **ChatGPT's independent implementation** — both preserved for comparison; do not merge the logic by hand.
- **WS1 NC-loop change REJECTED (trap commit `cdd4c1a`)** — flips GPIO25 to a normally-closed loop (`SHOWDUINO_ESTOP_ASSERTED_LEVEL` LOW→HIGH in `BoardConfig.h`, `src/EmergencyInput.{h,cpp}`, `protocol/showduino_emergency_button.h`, `protocol/showduino_emergency_latch.h`, `.ino`, `src/StageDiagnostics.cpp`, `docs/emergency-latch-persistence.md` §3, README/pinout/manual updates). Installed wiring is momentary NO — the NC change would leave the rig in **permanent emergency**. **Never apply, never flash.** The same commit also contains legitimate latch/invalidation work; only a cleaned latch-only branch (see §6a) may carry that forward.
- Clearance requirements (authorised): latched across reboots/power cycles; healthy loop does **not** auto-clear; clearing needs healthy loop + **two-stage Director confirmation**; any emergency invalidates the performance; **RESUME refused after emergency, new START required**; emergency lighting independent of playback/audio files.
- Node-loss behaviour: 3-abort ESTOP escalation (see `docs/node-reconciliation-protocol.md`, branch §3 round3-m08-firmware; M08 handshake itself is host-only, node replies uncompiled).
- Outstanding safety limitations: a **cut wire on GPIO25 floats HIGH = healthy, does NOT fail safe**; no bench proof for any emergency path; `main` still runs the old emergency rules; `docs/comms-ota.md` on `main` still says "P4 GPIO25 hardwired NC" (corrected only on ChatGPT's branch by commit `8faac6b3c` and in Muse's F-01 docs). Software emergency handling is distinct from independent, appropriately rated hardware safety systems; software testing alone is not safety certification.

## 8. Known conflicts and open decisions

- **C-1 cue cap:** 512 (`showduino_shdo.h` P4 parser / Studio) vs 2048 (`showduino_timeline_transfer.h`). Commit `8faac6b3c` proposes **512 as the V1 limit** with regression tests. Needs Toby's decision.
- **C-2 latch policy:** Muse boots unlatched vs ChatGPT boots latched on unknown NVS. Needs Toby's decision.
- **Two (three) S3 WebUI bundles conflict — do not resolve by overwriting:** dev-integration `2b4c04cc9e3c` (7 Dec) vs Round 2 S3/Time Machine `caf96e6b4016` vs Round 3 Studio `7b7a9c1e5512` (not transferred, §6a). Current `main` `b8839c42` carries a newer bot-regenerated bundle metadata pair that supersedes Muse's WS6 versions of `WebAssets.generated.h` / `tools/embed-webui/last-build.json` (excluded from the firmware snapshot, §3).
- **Time Machine export route:** canonical export 55,816 B refused vs the 49,152 B (48 KiB) limit; plain-compact 45,920 B persistable; Export-button file 69,403 B still over. Open decision.
- **S3 reflash:** which bundle to flash (`2b4c04cc9e3c` vs `caf96e6b4016` vs `7b7a9c1e5512`) — open decision.
- **Round 2 rebase:** the single biggest remaining step; WS2 protocol wiring and WS3 code were blocked on it.
- **Snapshot deletions:** the firmware snapshot cannot carry the deletion of `web/studio-v4-overlay/js/studio-live-layers.js` and `studio-responsive-editor.js` (deleted base→head); they remain on the new branch from `main`. ChatGPT to delete explicitly if the deletion is intended.
- **Compiled test binaries:** excluded from the cue-policy firmware snapshot (5 binaries, §3); rebuild from the included test sources. The 4 dirty test binaries in the dev firmware working tree were restored to HEAD before staging (`git checkout --` on the four files); nothing uncommitted was published.

## 9. Test evidence (host tests only — no Arduino compile by Muse, no bench test by Muse)

- Firmware host tests re-run 9 Dec 2026: **director 138 PASS, production 536 PASS** (incl. latch suite 53/0). Website: **7 commands PASS** (Session 2, 7 Dec 2026; website suites NOT re-run in the final audit).
- Round 2/3 host-test counts (from the inventory; not re-run by the publisher): WS2/H24 600 PASS (claimed, §6a — not transferred); M08 167 host checks; WS4/policy 689 PASS (claimed, §6a); WS6 Studio website 48/48 PASS, firmware 599 PASS (claimed, §6a); validator 40-file corpus, 0 disagreements.
- CI (GitHub, ChatGPT's branches — §1): firmware PR #101 27/27 check-runs success; website PR #104 8/8 success; run 48072663279 10/10 USB-package jobs success; 9 firmware CI workflows passed 8 Dec at `c487d22` and again 9 Dec at `8faac6b`; 4 website CI workflows passed 8 Dec at `a3801d1`.
- **No bench test passed. No firmware compiled by Muse (no toolchain in the VM). No firmware flashed to hardware anywhere in this handover.**

## 10. Muse-unique work vs duplicated work

- **Muse-UNIQUE (ChatGPT does NOT have it):** F-02/F-03 latch + invalidation, M09 recording, F-01 adapted (momentary button), F-04 Director retry, WS2 engine layer, WS6 bundle `2b4c04cc9e3c`, M14/L12 re-assertion, export oversize guard, WS3 spec, Round 2/3 trees, WS4 carried-class, WS5 validator, H24 completion, M08 handshake, all audit deliverables in §5.
- **DUPLICATED (ChatGPT already has it):** PR #101/#102/#103 merges, HIGHs fixes, bench-packaging workflow, UTF-8 wire-byte fix (on ChatGPT's website branch `a3801d1f`; **NOT** in Muse's dev-studio branch — do not treat Muse's Studio branch as containing it).

## 11. FastLED and STOMP — honest record

- **FastLED: NO FastLED migration code in Muse's December work.** A pre-existing opt-in FastLED backend exists in `ShowduinoLedStrip.h` (from 2 Nov); the default is still Adafruit NeoPixel (12 FastLED mentions vs 113 NeoPixel in the trees). The opt-in backend is **not** presented as new work. FastLED remains the required addressable LED library, with controlled migration only.
- **STOMP: NO STOMP code anywhere.** 26 "stomp" mentions are prose in docs/reports only. V0.1.0 provenance is missing (treat as unverified); V0.2.0 is unimplemented. Nothing manufactured.

## 12. Secrets check (re-checked by the publisher before staging)

- No `*.pem` / `*.key` / `.env` / credentials files, no private-key headers, no GitHub tokens, no Stripe secret keys in the trees published.
- Only credential-shaped material found: the Supabase **publishable** (public) key + project URL in `showduino.com/config/runtime-config.js` — public by design, already the live site's public config, and **not** in any diff being published (the file is unchanged by Muse's Studio branch). And a hardcoded password for a throwaway local CI Postgres service container in `database-rls-tests.yml` (localhost-only, ephemeral; JWT secrets are generated at runtime). No secret value is reproduced in this manifest.
- Never include a secret value in any report or manifest. No executable git hooks are included in any bundle or archive.

## 13. Recommended integration order (from final audit §10)

1. Merge `docs/gpio25-wiring-2026-12-08` first — **ChatGPT/Toby's call, NOT the publisher's** (GPIO25 wiring doc correction; commit `8faac6b3c` already carries the correction on the integration branch).
2. Settle #98/#99 via authenticated `gh` (Muse has no authenticated `gh`; do not run login flows).
3. Toby decisions: latch policy (C-2), cue cap (C-1, 512 proposed), Time Machine export route.
4. ChatGPT `release-integration-20261208` as the vehicle; port Muse-unique work (§10) onto it — starting with the §3 branches once published, then the §6a Round 3 items once Toby confirms processing those trees.
5. Round 2 rebase (single biggest remaining step).
6. Host-test re-runs (firmware director/production; website suites — not re-run since Session 2).
7. Compile all 9 targets (+ FastLED Director) — CI already proves this at `8faac6b`; re-run after porting.
8. Bench candidate, then bench in phase order (emergency verification before any live-output performance; 12-phase checklist).
9. Merge to `main` only after green checks + Toby approval.

## 14. Permanent requirements

- P4 remains the authoritative show engine. Preserve established hardware configs. FastLED is the required addressable LED library with controlled migration.
- Emergency clearance must never automatically resume an interrupted performance. Do not downgrade acceptance requirements. Protect known working bench firmware.
- February 2027 remains the V1 release target. WAV-only production authoring until MP3 is physically verified.
- GPIO25 installed wiring: momentary push button, normally-open, active-LOW.

## 15. Handover mechanics — what was done, and what remains

- **Done by the publisher (9 Dec 2026):** verifier's claims independently re-checked against live GitHub (PR #101, PR #104, run 48072663279, commit `8faac6b3c`, firmware `main` `b8839c42`, website `main` `06820c8`); local SHAs/paths re-verified; 4 dirty test binaries restored to HEAD; 15 code branches staged as UTF-8-verified snapshot dirs (all within limits) with NUL-delimited paths manifests; 15 git bundles created and verified (`git bundle verify` OK in each source repo); docs branch staged (36 files + this manifest) with the §5 addendum in staged copies only; secrets re-checked.
- **Done (9 Dec 2026, authorised retry):** Toby tapped "Push the 16 branches now" (13:58 GMT). All 16 branches were created from current `main` and pushed as snapshots; every confirmed GitHub commit SHA is recorded in §3/§5. This manifest was re-issued with the SHAs filled in and re-pushed to the docs branch. Every branch was verified remotely (`git ls-remote`). Five workflow files were excluded from the snapshots (GitHub App lacks the `workflows` permission — 403, proven this run); they are in the archive for manual install (§6b). What remains: (1) Toby's confirmation to process the `round3/` (and `round2/`) snapshot trees for §6a/§6b, then transfer those items the same way; (2) manual install of the 5 excluded workflow files.
- **Do not** merge, push to `main`, force-push, delete branches, close PRs, modify `chatgpt/release-integration-20261208`, overwrite existing development, or introduce new features in this handover.

# Pre-Muse integration register — 7 December 2026

Status: independent GitHub review, not a hardware acceptance or release. Target: February 2027. Keep main, working bench firmware, existing Muse branches and emergency authority unchanged.

## Pinned evidence and repair candidates

- Firmware main: `c0c2ddffdaa83f2d2383225849c00e605eb32f00`; website main: `06820c8fffb48cf96aacbdb8554bfefb3f3b595f`.
- Firmware Muse [#97](https://github.com/sumkindafreak/new_showduino/pull/97), head `125f9ad986c00d628826b62adbbe9ca60187105e`: seven original workflows passed; host check failed parsing C++ retry syntax as JS. GitHub now reports mergeable, but not merged.
- Firmware [#98](https://github.com/sumkindafreak/new_showduino/pull/98), head `8904835155be46487b2f828db543cd5c8c92dd67`: test-only fix; [host CI passed](https://github.com/sumkindafreak/new_showduino/actions/runs/47802265683). Candidate is 49 commits ahead / 6 behind the inspected firmware main; six main-side commits only modify generated WebAssets.generated.h and last-build.json. Do not replace generated bundle blindly; regenerate from approved website commit.
- Firmware comparison proves #93 runtime abort, #94 audio compiler, #95 persistent upload retry heads are ancestors of #97. #87, #88 and #90 are their stacked predecessors. Do not merge individually just because they remain open. #84, #85 and #89 are already merged to main.
- Website Muse [#101](https://github.com/sumkindafreak/showduino.com/pull/101), head `03c060de2632d1a96d9c277762bc2899854fc99f`: all four existing workflows passed, but three deployment test files were not wired into CI.
- Website [#102](https://github.com/sumkindafreak/showduino.com/pull/102), head `7c5611492f0fdc9d80e3a9663bfb37fe2698b32b`: adds existing lamp, physical pixel-line, supplied production tests to existing CI entry point; [Studio CI passed](https://github.com/sumkindafreak/showduino.com/actions/runs/47825517889), log confirms all three actually executed.
- Website [#103](https://github.com/sumkindafreak/showduino.com/pull/103), head `b76c96240088a62b03b09b40cb9111adecf49fbd`: explicit onboard P4 ambience route now derives a binding with blank external node ID; no guessed external audio route, no widened RAM allowlist. Studio Validate, static smoke and DB tests passed at review; browser CI pending.
- Website #99 is 46 commits behind main; #96 is 215 behind. #99's failed checks include missing retired preview file, stale auth test, missing test-only PostgREST secret, and mocked browser timeout. Current main contains newer test/environment code; Muse #101 incorporates parts of compiler fixes. Reconcile actual remaining deltas against #101, do not overwrite current main with old branch contents. #98 is older auth repair and also conflicts; compare current main before porting.

## System register

| Area | Evidence | Gate |
|---|---|---|
| Director / ESP-NOW | #98 host regression green, #97 builds green | Indexed 336-cue upload with duplicates/missing receipts; P4-confirmed counts; physical radio interruptions and retry ownership |
| P4 runtime | #97 includes audio validation, cue receipts, abort logic, scene/pause changes | Complete repeated productions; no resume on emergency; remote pause and shutdown acknowledgement limitations |
| Comms S3 | Main-only delta is generated WebUI; overlay drift checker on #97 | Recover workflow wiring; regenerate pinned approved Studio bundle; validate UART and ESP-NOW |
| Audio | #97 includes per-clip STOP, atomic volume/play and session changes | Coordinated P4/Audio flash; asset inventory, SD media, MP3/WAV playback, no replay; native ambience separate |
| Pixel | #102 confirms Studio single physical line and compiler tests | P4 GPIO23, node routing, timings and segment reuse, physical LED output |
| MOSFET | #84 merged; #101 Studio envelope expanded | Safe test loads only; all four outputs, hold/pulse/fade, STOP, emergency and reconnect fail-off |
| Emergency | Older clear-recovery branch is ancestor of main, not additional work | Compare owner local fix; hardwired NC loop; wireless assert only, release plus authorized clear, no auto-resume; never treat software tests as a safety certification |
| Lamp | #102 authoring verified; historical C3 and active S3 are distinct | Recover actual simplified C3 V3 firmware, validate local/group authority and fail-safe; do not flash historical C3 onto new hardware |
| STOMP | #83 is isolated old prototype, four commits ahead/101 behind main; README uses legacy NeoPixel and test receiver | Recover owner-tested FastLED v0.1.0 and v0.2.0 work; verify exact pins, OLED, four LEDs, button inputs, persistent configuration; P4 execution authorization, no replay |
| SHDO / Studio | #102 compiles three supplied productions in RAM; fourth intentionally refused due to five P4 ambience clips. #103 repairs explicit export binding | Persistent P4 deployment for ambience, actual runtime parity; reconcile four-file Director SD ZIP #96 and test browser/bench. Do not claim RAM support for ambience. |
| FastLED | Current main search shows legacy Adafruit includes in shared pixel, Audio, C3 Lamp, MOSFET, optional S3 Lamp and Director paths. Shared backend and Director/S3 Lamp switches default to legacy; Audio optional RGB frame is not transport migration. Old foundation branch 456 behind main. | FastLED mandatory for future addressable LED control (owner rule 6 Dec). Preserve working baseline, migrate individually with effects, timing, resource and Emergency parity; do not bulk merge stale foundation or change dedicated emergency output without validation. |
| OTA | docs/comms-ota.md: Comms self-OTA only; SHA-256 integrity but setInsecure TLS and no signed manifest. Other components USB only. | Publisher authentication/trusted TLS design and physical rollback/power loss tests before production OTA. No unsafe shortcuts or credential exposure. |
| Director V1.1 | Isolated evolution workspace, 25 ahead/134 behind main | Keep off critical release path; benchmark real display before integrating. |

## Integration sequence

1. Recover unpublished local/Muse changes, full 77-item audit and four missing workflow edits. Do not invent closed counts. Three firmware workflows: p4-stage-engine-build.yml, embed-s3-studio.yml, shdo-host-tests.yml; one website workflow studio-validate.yml. #102 restores the three website test executions through normal suite composition, not the original workflow edit. Avoid duplicate executions when integrating.
2. Review pinned firmware candidate and compare against untouched bench baseline; capture exact board profiles and checksums, preserve rollback images and SD backups.
3. Combine #101, #102 and #103 on isolated website integration branch; reconcile only remaining #99/#96 deltas, rerun browser/static/Studio/DB checks. Keep production accounts and deployment untouched.
4. Regenerate S3 bundle from approved website SHA; run all firmware CI, including recovered P4 workflow and overlay drift check. Do not declare green solely from partial workflow coverage.
5. Compile coordinated Director/Comms/P4/Audio builds; bench with safe loads, verify emergency separately, then complete show twice with P4 LOAD/START/COMPLETE and actual node output. No automatic resume or unexplained reset. Expand to MOSFET, Pixel, Lamp, STOMP individually.
6. Document final acceptance, known limits, version register, release artifacts and rollback. No main merge or flashing without integration and bench review.

## Outstanding evidence

Full original audit and current local/Muse release candidate are unavailable in this GitHub-only review. No claim of hardware validation, full release readiness, complete audit closure or system-wide FastLED/OTA completion. Direct local repository checkout was unavailable; review used GitHub files, comparisons and CI logs.

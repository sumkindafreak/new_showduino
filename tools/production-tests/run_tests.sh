#!/usr/bin/env bash
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
SRC_DIR="$HERE/../../firmware/stage-engine-p4/ShowduinoStageEngineP4/src"
g++ -std=c++17 -Wall -Wextra -I"$SRC_DIR" \
  -o "$HERE/production_format_tests" \
  "$HERE/test_production_format.cpp" "$SRC_DIR/ProductionFormat.cpp"
"$HERE/production_format_tests"

g++ -std=c++17 -Wall -Wextra -I"$HERE/stubs" -I"$SRC_DIR" \
  -o "$HERE/production_store_tests" \
  "$HERE/test_production_store.cpp" "$SRC_DIR/ProductionFormat.cpp" \
  "$SRC_DIR/ProductionStore.cpp"
"$HERE/production_store_tests"

g++ -std=c++17 -Wall -Wextra -I"$HERE/stubs" \
  -I"$HERE/../../firmware/stage-engine-p4/ShowduinoStageEngineP4" \
  -o "$HERE/timeline_runtime_tests" "$HERE/test_timeline_runtime.cpp"
"$HERE/timeline_runtime_tests"

g++ -std=c++17 -Wall -Wextra \
  -o "$HERE/web_timeline_upload_policy_tests" \
  "$HERE/test_web_timeline_upload_policy.cpp"
"$HERE/web_timeline_upload_policy_tests"

g++ -std=c++17 -Wall -Wextra -I"$HERE/../../protocol" \
  -o "$HERE/version_tests" "$HERE/test_version.cpp"
"$HERE/version_tests"

g++ -std=c++17 -Wall -Wextra -I"$HERE/../../protocol" \
  -o "$HERE/shdo_tests" "$HERE/test_shdo.cpp" "$SRC_DIR/ProductionFormat.cpp"
"$HERE/shdo_tests"

g++ -std=c++17 -Wall -Wextra -I"$HERE/../../protocol" \
  -o "$HERE/web_body_tests" "$HERE/test_web_body.cpp"
"$HERE/web_body_tests"

# Local checkpoint and ambience extensions must remain covered on Linux CI too.
g++ -std=c++17 -Wall -Wextra -I"$HERE/stubs" \
  -I"$HERE/../../firmware/stage-engine-p4/ShowduinoStageEngineP4" \
  -o "$HERE/scene_recovery_tests" "$HERE/test_scene_recovery.cpp"
"$HERE/scene_recovery_tests"
g++ -std=c++17 -Wall -Wextra \
  -o "$HERE/shdo_ambience_tests" "$HERE/test_shdo_ambience.cpp" "$SRC_DIR/ProductionFormat.cpp"
"$HERE/shdo_ambience_tests"
# Phase 3: genuine website Studio exports through the compiler and the P4 timeline loader.
g++ -std=c++17 -Wall -Wextra -I"$SRC_DIR" \
  -o "$HERE/studio_export_tests" \
  "$HERE/test_studio_exports.cpp" "$SRC_DIR/ProductionFormat.cpp"
"$HERE/studio_export_tests" "$HERE/fixtures/studio-phase3"

# Phase 3: pixel segment numbers must equal website Studio's live-upload compiler.
g++ -std=c++17 -Wall -Wextra \
  -o "$HERE/pixel_segment_tests" "$HERE/test_pixel_segments.cpp"
"$HERE/pixel_segment_tests" "$HERE/fixtures"

# Indexed Director-to-P4 transfer: loss, retry, integrity and staging.
g++ -std=c++17 -Wall -Wextra -I"$HERE/stubs" \
  -I"$HERE/../../firmware/stage-engine-p4/ShowduinoStageEngineP4" \
  -o "$HERE/timeline_transfer_tests" "$HERE/test_timeline_transfer.cpp"
"$HERE/timeline_transfer_tests"

# Audio execution token and monotonic sequence contract.
g++ -std=c++17 -Wall -Wextra -o "$HERE/audio_execution_tests" "$HERE/test_audio_execution.cpp"
"$HERE/audio_execution_tests"

# WS2 (AUD-H24): the real shared pixel engine on host — SHOW:PAUSE
# freezes the frame, SHOW:RESUME continues from the frozen frame,
# boundary segments re-anchor at the resume. Compiling the real engine
# here also guards the shared file against duplicate definitions.
g++ -std=c++17 -Wall -Wextra \
  -DSHOWDUINO_PIXEL_DATA_PIN=2 \
  -DSHOWDUINO_PIXEL_ORDER='(NEO_GRB+NEO_KHZ800)' \
  -DSHOWDUINO_PIXEL_DATA_RESISTOR_OHMS=330 \
  -I"$HERE/../../tools/lamp-node-tests/stubs" \
  -I"$HERE/../../tools/led-backend-tests/stubs" \
  -I"$HERE/../.." -I"$HERE/../../firmware/shared-pixel" \
  -o "$HERE/pixel_engine_pause_tests" \
  "$HERE/test_pixel_engine_pause.cpp"
"$HERE/pixel_engine_pause_tests"

# F-02 emergency latch: persistence across reboots, healthy input
# never auto-clears, input level mapping (installed momentary NO,
# asserted LOW; NC-loop parameterisation covered for reference only).
g++ -std=c++17 -Wall -Wextra -I"$HERE/../../protocol" \
  -o "$HERE/emergency_latch_tests" "$HERE/test_emergency_latch.cpp"
"$HERE/emergency_latch_tests"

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

# Round-2 cue policy: classes / retries / failure decisions, retry
# deduplication, remote show clock, MOSFET pause/resume.
g++ -std=c++17 -Wall -Wextra -I"$HERE/../../protocol" \
  -o "$HERE/cue_policy_tests" "$HERE/test_cue_policy.cpp"
"$HERE/cue_policy_tests"

# Round-3 node reconciliation (M08): snapshot parse, session timeout,
# seq epoch, per-phase audio/pixel/lamp/mosfet reconcile, expired /
# duplicate / safety / emergency rules.
g++ -std=c++17 -Wall -Wextra -I"$HERE/../../protocol" \
  -o "$HERE/node_reconcile_tests" "$HERE/test_node_reconcile.cpp"
"$HERE/node_reconcile_tests"

# Bounded snapshot framing: existing ESP-NOW packet, request, ordering and integrity.
g++ -std=c++17 -Wall -Wextra -Werror -I"$HERE/../../protocol" \
  -o "$HERE/reconcile_frame_tests" "$HERE/test_reconcile_frames.cpp"
"$HERE/reconcile_frame_tests"

# Validator differential test (audit §11.3/§11.4): the standalone .shdo
# validator (website repo, tools/shdo-validator/) must agree with the real
# P4 compiler on every corpus file — error verdicts and, for accepted files,
# exact cue counts. The diff script prints a skip note and exits 0 when no
# website checkout is available (SHDO_VALIDATOR_CLI unset and no sibling
# checkout); CI always provides one (see .github/workflows/shdo-host-tests.yml).
g++ -std=c++17 -Wall -Wextra -I"$HERE/../../protocol" \
  -o "$HERE/shdo_compile_cli" "$HERE/shdo_compile_cli.cpp"
node "$HERE/shdo_validator_diff.cjs" --expect "$HERE/shdo_validator_expectations.json"

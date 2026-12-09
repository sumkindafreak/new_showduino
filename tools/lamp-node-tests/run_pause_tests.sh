#!/usr/bin/env bash
# WS2 (AUD-H24) lamp pause/resume host tests, local runner.
# Mirrors the "Round-3 pause/resume host tests" step in
# .github/workflows/s3-lamp-backend-checks.yml (that workflow step
# still needs the manual workflow install; see the integration
# register). The S3 test runs under both LED backends.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
OUT="${TMPDIR:-/tmp}/showduino-lamp-pause-tests"
mkdir -p "$OUT"
cd "$ROOT"

g++ -std=c++17 -Wall -Wextra -DSHOWDUINO_LAMP_USE_FASTLED=0 \
  -Itools/lamp-node-tests/stubs -Itools/led-backend-tests/stubs \
  -Ifirmware/s3-lamp-node/ShowduinoS3LampNode \
  -Ifirmware/s3-lamp-node/ShowduinoS3LampNode/src \
  tools/lamp-node-tests/test_lamp_pause.cpp -o "$OUT/lamp_pause"
"$OUT/lamp_pause"

g++ -std=c++17 -Wall -Wextra -DSHOWDUINO_LAMP_USE_FASTLED=1 \
  -Itools/lamp-node-tests/stubs -Itools/led-backend-tests/stubs \
  -Ifirmware/s3-lamp-node/ShowduinoS3LampNode \
  -Ifirmware/s3-lamp-node/ShowduinoS3LampNode/src \
  tools/lamp-node-tests/test_lamp_pause.cpp -o "$OUT/lamp_pause_fastled"
"$OUT/lamp_pause_fastled"

g++ -std=c++17 -Wall -Wextra \
  -Itools/lamp-node-tests/stubs -Itools/led-backend-tests/stubs \
  -I. -Ifirmware/c3-lamp-node/ShowduinoC3LampNode/src \
  tools/lamp-node-tests/test_c3_lamp_pause.cpp -o "$OUT/c3_lamp_pause"
"$OUT/c3_lamp_pause"

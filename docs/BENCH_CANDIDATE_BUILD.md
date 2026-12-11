# Bench candidate build (not a production release)

This branch is an isolated integration candidate. Use a clean checkout of its exact commit; never overwrite the known-working bench folder. The tool compiles only, never flashes, erases NVS, changes SD contents or enables OTA.

From a clean checkout on Windows or Linux, with Python 3.11+ and Arduino CLI 1.1.1:

    python tools/release/build_bench_candidate.py --install

The output is a new sibling directory named showduino-bench-<commit>, containing per-target binaries, build options, compile logs and a SHA-256 manifest. The Comms target now regenerates its embedded Studio in a separate source snapshot using the pinned website integration commit, not website main. It records the generated header hash and asset report in the manifest. Internet access is needed for this build step unless `--studio-root` points to a local website checkout at the exact pinned commit. The tracked firmware checkout is never modified. A failure stops packaging and records FAILED. Do not flash a failed or incomplete candidate.

Default profiles mirror CI: P4, Director reference, Comms, Audio, Pixel, Emergency, MOSFET, S3 Lamp FastLED. Explicit optional targets director-fastled and lamp-c3 are available; C3 Lamp remains experimental; the 9 December USB packaging matrix compiled it successfully. Select only the fitted lamp hardware. Legacy dependencies are retained for existing reference builds, not a completed FastLED migration.

First confirm exact bench GPIO and board profiles against the current laptop firmware. The P4 uses momentary active-LOW GPIO25; a missing/invalid emergency NVS record now intentionally boots latched, so confirm the button is released and use the normal authorised clear procedure. Do not erase NVS as a way to clear an emergency. A normally-open button cannot detect wire breaks; this firmware is not a certified hardware safety circuit.

Bench sequence: isolated low-voltage loads first, test assertion and clear, power-cycle while latched, reject resume, check node fail-safe and safe output reset; only then test timeline transfer, audio, pixel effects and repeat playback. Keep the existing SD card backed up. Remote Comms OTA apply is disabled in this bench build; use wired USB flashing only. The legacy OTA implementation and pending-slot validation are retained for later security development, not enabled for installation.

The 9 December USB packaging workflow completed successfully for ten targets/variants using this candidate build process. See [verified build and bench readiness](handover/BUILD_AND_BENCH_READINESS_2026-12-10.md) for the exact commit, artifact IDs, reported archive digests and remaining verification. Package contents and hardware operation have not been independently verified in that review.

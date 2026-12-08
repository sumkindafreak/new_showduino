#!/usr/bin/env python3
"""Compile a pinned Showduino bench candidate; never upload or erase hardware."""
import argparse
import hashlib
import json
import shutil
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
CORE = "3.3.12"
INDEX = "https://espressif.github.io/arduino-esp32/package_esp32_index.json"
LIBS = [
    "lvgl@9.6.0", "GFX Library for Arduino@1.6.9", "TAMC_GT911@1.0.2",
    "Adafruit NeoPixel@1.15.5", "FastLED@3.10.8", "ESP8266Audio@2.4.1",
    "Adafruit BusIO@1.17.4", "Adafruit GFX Library@1.13.0",
    "Adafruit SSD1306@2.5.17",
]
DIRECTOR = "esp32:esp32:esp32s3:USBMode=default,CDCOnBoot=default,FlashSize=16M,PSRAM=opi,PartitionScheme=app3M_fat9M_16MB"
AUDIO = "esp32:esp32:esp32:PSRAM=disabled,FlashSize=4M,PartitionScheme=min_spiffs,FlashMode=dio,FlashFreq=40"
C3 = "esp32:esp32:esp32c3:CDCOnBoot=cdc,FlashSize=4M"
LAMP = "esp32:esp32:esp32s3:USBMode=default,CDCOnBoot=default,FlashSize=8M,PSRAM=disabled"
# These reference profiles mirror the existing CI matrix, except C3 Lamp
# (experimental, not covered by that matrix). Do not infer bench pin mappings.
TARGETS = {
    "p4": ("stage-engine-p4/ShowduinoStageEngineP4", "esp32:esp32:esp32p4:PSRAM=enabled,FlashSize=16M,ChipVariant=postv3", ""),
    "director": ("director-esp32-8048s050/ShowduinoDirector8048S050", DIRECTOR, ""),
    "director-fastled": ("director-esp32-8048s050/ShowduinoDirector8048S050", DIRECTOR, "-DSHOWDUINO_DIRECTOR_AMBIENT_USE_FASTLED=1"),
    "comms": ("s3-comms-controller/ShowduinoS3CommsController", "esp32:esp32:esp32s3:USBMode=hwcdc,CDCOnBoot=cdc,FlashSize=8M,PSRAM=opi,PartitionScheme=default_8MB", ""),
    "audio": ("audio-node-esp32-a1s/ShowduinoAudioNode", AUDIO, ""),
    "pixel": ("c3-pixel-node/ShowduinoC3PixelNode", C3, ""),
    "emergency": ("c3-emergency-node/ShowduinoC3EmergencyNode", C3, ""),
    "mosfet": ("mosfet-node-esp32/ShowduinoMosfetNode", "esp32:esp32:esp32:PSRAM=disabled,FlashSize=4M,PartitionScheme=min_spiffs,FlashMode=dio", ""),
    "lamp-s3": ("s3-lamp-node/ShowduinoS3LampNode", LAMP, "-DSHOWDUINO_LAMP_USE_FASTLED=1"),
    "lamp-c3": ("c3-lamp-node/ShowduinoC3LampNode", C3 + ",FlashMode=dio", ""),
}
DEFAULTS = ["p4", "director", "comms", "audio", "pixel", "emergency", "mosfet", "lamp-s3"]

def run(*args):
    return subprocess.check_output(args, cwd=ROOT, text=True).strip()

def execute(*args):
    subprocess.run(args, cwd=ROOT, check=True)

def sha256(path):
    return hashlib.file_digest(path.open("rb"), "sha256").hexdigest()

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--install", action="store_true", help="Install the pinned reference core and libraries")
    parser.add_argument("--targets", nargs="+", choices=list(TARGETS), default=DEFAULTS)
    parser.add_argument("--output", type=Path, help="New output directory (default: sibling of repository)")
    args = parser.parse_args()
    if len(set(args.targets)) != len(args.targets):
        parser.error("Duplicate targets")
    if not shutil.which("arduino-cli"):
        parser.error("arduino-cli is required; install Arduino CLI 1.1.1")
    if run("git", "status", "--porcelain"):
        parser.error("Use a clean checkout so the manifest identifies exactly what was compiled")
    commit = run("git", "rev-parse", "HEAD")
    out = (args.output or ROOT.parent / ("showduino-bench-" + commit[:12])).resolve()
    if out == ROOT or ROOT in out.parents:
        parser.error("Output must be outside the source repository")
    if out.exists():
        parser.error("Output already exists; use a new directory, never reuse stale binaries")
    if args.install:
        execute("arduino-cli", "core", "update-index", "--additional-urls", INDEX)
        execute("arduino-cli", "core", "install", "esp32:esp32@" + CORE, "--additional-urls", INDEX)
        execute("arduino-cli", "lib", "update-index")
        for lib in LIBS:
            execute("arduino-cli", "lib", "install", lib)
    core_list = run("arduino-cli", "core", "list")
    if not any(line.split()[:2] == ["esp32:esp32", CORE] for line in core_list.splitlines()):
        parser.error("Pinned ESP32 core missing; run with --install")
    lib_list = run("arduino-cli", "lib", "list")
    if any(name == "director" or name == "director-fastled" for name in args.targets):
        # LVGL expects lv_conf.h alongside the installed lvgl library.
        libdir = Path(run("arduino-cli", "config", "get", "directories.user")) / "libraries"
        source = ROOT / "firmware" / TARGETS["director"][0] / "lv_conf.h"
        dest = libdir / "lv_conf.h"
        if dest.exists() and dest.read_bytes() != source.read_bytes():
            parser.error("Existing lv_conf.h differs; use an isolated Arduino CLI library directory")
        if not dest.exists():
            shutil.copyfile(source, dest)
    out.mkdir(parents=True)
    manifest = {"source_commit": commit, "status": "BUILDING", "hardware_verified": False,
                "arduino_cli": run("arduino-cli", "version"), "core_list": core_list,
                "library_list": lib_list, "targets": []}
    def save():
        (out / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    save()
    for name in args.targets:
        sketch_rel, fqbn, flags = TARGETS[name]
        sketch = ROOT / "firmware" / sketch_rel
        target_dir = out / name
        build = target_dir / "build"
        target_dir.mkdir()
        extra = f'-I"{ROOT / "protocol"}" -I"{sketch}" {flags}'.strip()
        command = ["arduino-cli", "compile", "--jobs", "2", "--fqbn", fqbn,
                   "--build-property", "compiler.cpp.extra_flags=" + extra,
                   "--build-property", f'compiler.c.extra_flags=-I"{ROOT / "protocol"}" -I"{sketch}"',
                   "--build-path", str(build), str(sketch)]
        entry = {"target": name, "sketch": sketch_rel, "fqbn": fqbn, "flags": flags,
                 "status": "BUILDING", "artifacts": []}
        manifest["targets"].append(entry)
        save()
        print("Building", name, flush=True)
        with (target_dir / "compile.log").open("w", encoding="utf-8") as log:
            result = subprocess.run(command, cwd=ROOT, stdout=log, stderr=subprocess.STDOUT)
        if result.returncode:
            entry["status"] = "FAILED"
            manifest["status"] = "FAILED"
            save()
            raise SystemExit(f"{name} failed; see {target_dir / 'compile.log'}")
        files = sorted(p for p in build.iterdir() if p.is_file() and
                       (p.suffix in {".bin", ".elf"} or p.name in {"partitions.csv", "build.options.json", "flash_args"}))
        if not (build / (sketch.name + ".ino.bin")).is_file():
            entry["status"] = "FAILED"
            manifest["status"] = "FAILED"
            save()
            raise SystemExit(f"{name}: application binary missing")
        for path in files:
            entry["artifacts"].append({"path": str(path.relative_to(out)), "size": path.stat().st_size,
                                       "sha256": sha256(path)})
        entry["status"] = "COMPILED"
        save()
    manifest["status"] = "COMPILED_NOT_BENCH_VERIFIED"
    save()
    print("Build-only candidate:", out)
    print("No device was flashed. Confirm board, pins, partition and physical test plan before upload.")

if __name__ == "__main__":
    main()

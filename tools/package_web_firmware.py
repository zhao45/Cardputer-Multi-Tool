#!/usr/bin/env python3
"""Build the complete ESP32-S3 image consumed by the web installer."""

from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path
import re
import struct
import subprocess
import sys


PROJECT_ROOT = Path(__file__).resolve().parents[1]
FIRMWARE_ROOT = PROJECT_ROOT / "cardputer-multitool"
DEFAULT_BUILD_DIR = FIRMWARE_ROOT / ".pio" / "build" / "cardputer"
DEFAULT_OUTPUT = (
    PROJECT_ROOT
    / "web-installer"
    / "firmware"
    / "cardputer-multitool-full.bin"
)
MANIFEST_PATH = PROJECT_ROOT / "web-installer" / "manifest.json"
VERSION_HEADER = FIRMWARE_ROOT / "include" / "version.h"

PARTITION_ENTRY_SIZE = 32
PARTITION_MAGIC = 0x50AA
PARTITION_ENTRY = struct.Struct("<HBBII16sI")
FILESYSTEM_LABELS = {"littlefs", "spiffs"}


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(
        description="Merge the PlatformIO factory image and LittleFS for ESP Web Tools."
    )
    parser.add_argument(
        "--build-dir",
        type=Path,
        default=DEFAULT_BUILD_DIR,
        help="PlatformIO build directory",
    )
    parser.add_argument(
        "--output",
        type=Path,
        default=DEFAULT_OUTPUT,
        help="Merged firmware output path",
    )
    return parser.parse_args()


def require_file(path: Path, purpose: str) -> Path:
    path = path.resolve()
    if not path.is_file():
        raise FileNotFoundError(f"Missing {purpose}: {path}")
    return path


def firmware_version() -> str:
    source = require_file(VERSION_HEADER, "version header").read_text(
        encoding="utf-8"
    )
    match = re.search(
        r'^#define\s+CARDPUTER_MULTITOOL_VERSION\s+"([^"]+)"',
        source,
        re.MULTILINE,
    )
    if match is None:
        raise ValueError(f"Version define not found in {VERSION_HEADER}")
    return match.group(1)


def filesystem_partition(partitions_bin: Path) -> tuple[int, int, str]:
    data = require_file(partitions_bin, "partition table").read_bytes()
    for cursor in range(0, len(data), PARTITION_ENTRY_SIZE):
        chunk = data[cursor : cursor + PARTITION_ENTRY_SIZE]
        if len(chunk) < PARTITION_ENTRY_SIZE:
            break
        magic, part_type, _subtype, offset, size, raw_label, _flags = (
            PARTITION_ENTRY.unpack(chunk)
        )
        if magic == 0xFFFF:
            break
        if magic != PARTITION_MAGIC:
            raise ValueError(
                f"Invalid partition entry magic 0x{magic:04x} at table offset "
                f"0x{cursor:x}"
            )
        label = raw_label.split(b"\0", 1)[0].decode("ascii")
        if part_type == 0x01 and label.lower() in FILESYSTEM_LABELS:
            return offset, size, label
    raise ValueError("LittleFS/SPIFFS data partition not found")


def validate_manifest(output: Path, version: str) -> None:
    manifest = json.loads(
        require_file(MANIFEST_PATH, "web installer manifest").read_text(
            encoding="utf-8"
        )
    )
    if manifest.get("version") != version:
        raise ValueError(
            f"Manifest version {manifest.get('version')!r} does not match {version!r}"
        )

    builds = manifest.get("builds", [])
    if len(builds) != 1 or builds[0].get("chipFamily") != "ESP32-S3":
        raise ValueError("Manifest must contain exactly one ESP32-S3 build")

    parts = builds[0].get("parts", [])
    expected_path = output.relative_to(MANIFEST_PATH.parent).as_posix()
    if parts != [{"path": expected_path, "offset": 0}]:
        raise ValueError(
            "Manifest must point to the complete firmware image at flash offset 0"
        )


def main() -> int:
    args = parse_args()
    build_dir = args.build_dir.resolve()
    output = args.output.resolve()

    factory = require_file(build_dir / "firmware.factory.bin", "factory image")
    partitions = require_file(build_dir / "partitions.bin", "partition table")
    littlefs = require_file(build_dir / "littlefs.bin", "LittleFS image")

    factory_data = factory.read_bytes()
    littlefs_data = littlefs.read_bytes()
    if not factory_data or factory_data[0] != 0xE9:
        raise ValueError("Factory image is not a valid ESP32 image")

    fs_offset, fs_size, fs_label = filesystem_partition(partitions)
    if len(littlefs_data) > fs_size:
        raise ValueError(
            f"LittleFS image ({len(littlefs_data)} bytes) exceeds {fs_label} "
            f"partition ({fs_size} bytes)"
        )
    if len(factory_data) > fs_offset:
        raise ValueError("Factory image overlaps the filesystem partition")

    version = firmware_version()
    validate_manifest(output, version)
    output.parent.mkdir(parents=True, exist_ok=True)

    command = [
        sys.executable,
        "-m",
        "esptool",
        "--chip",
        "esp32s3",
        "merge-bin",
        "-o",
        str(output),
        "--flash-mode",
        "dio",
        "--flash-freq",
        "80m",
        "--flash-size",
        "8MB",
        "0x0",
        str(factory),
        hex(fs_offset),
        str(littlefs),
    ]
    subprocess.run(command, cwd=PROJECT_ROOT, check=True)

    merged = output.read_bytes()
    expected_size = fs_offset + len(littlefs_data)
    if len(merged) != expected_size:
        raise ValueError(
            f"Merged image size {len(merged)} does not match expected {expected_size}"
        )
    if merged[fs_offset:expected_size] != littlefs_data:
        raise ValueError("Merged image does not contain the expected LittleFS payload")

    digest = hashlib.sha256(merged).hexdigest()
    print(f"Firmware version: {version}")
    print(f"Filesystem partition: {fs_label} at 0x{fs_offset:x}, {fs_size} bytes")
    print(f"Complete image: {output}")
    print(f"Size: {len(merged)} bytes")
    print(f"SHA-256: {digest}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

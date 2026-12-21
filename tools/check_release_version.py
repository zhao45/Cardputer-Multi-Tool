#!/usr/bin/env python3
"""Require the release tag, firmware version, and web manifest to agree."""

from __future__ import annotations

import json
import os
from pathlib import Path
import re
import sys


ROOT = Path(__file__).resolve().parents[1]
VERSION_HEADER = ROOT / "cardputer-multitool" / "include" / "version.h"
MANIFEST = ROOT / "web-installer" / "manifest.json"
SEMVER_TAG = re.compile(r"^v(0|[1-9]\d*)\.(0|[1-9]\d*)\.(0|[1-9]\d*)$")
VERSION_DEFINE = re.compile(
    r'^#define\s+CARDPUTER_MULTITOOL_VERSION\s+"([^\"]+)"', re.MULTILINE
)


def validate_release(tag: str, header_text: str, manifest_text: str) -> str:
    match = SEMVER_TAG.fullmatch(tag)
    if match is None:
        raise ValueError(f"Release tag must use vMAJOR.MINOR.PATCH: {tag!r}")

    version_match = VERSION_DEFINE.search(header_text)
    if version_match is None:
        raise ValueError("Firmware version define is missing")
    version = version_match.group(1)
    if tag != f"v{version}":
        raise ValueError(f"Release tag {tag!r} does not match firmware {version!r}")

    manifest = json.loads(manifest_text)
    if manifest.get("version") != version:
        raise ValueError(
            f"Web manifest version {manifest.get('version')!r} does not match {version!r}"
        )
    return version


def main() -> int:
    tag = os.environ.get("GITHUB_REF_NAME", "")
    try:
        version = validate_release(
            tag,
            VERSION_HEADER.read_text(encoding="utf-8"),
            MANIFEST.read_text(encoding="utf-8"),
        )
    except (OSError, ValueError, json.JSONDecodeError) as error:
        print(f"Release validation failed: {error}", file=sys.stderr)
        return 1
    print(f"Validated release {version} ({tag})")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

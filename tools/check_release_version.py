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
WEB_INDEX = ROOT / "web-installer" / "index.html"
BRIDGE_INIT = (
    ROOT
    / "cardputer-multitool"
    / "windows_bridge"
    / "cardputer_bridge"
    / "__init__.py"
)
SEMVER = re.compile(r"^(0|[1-9]\d*)\.(0|[1-9]\d*)\.(0|[1-9]\d*)$")
SEMVER_TAG = re.compile(r"^v(0|[1-9]\d*)\.(0|[1-9]\d*)\.(0|[1-9]\d*)$")
VERSION_DEFINE = re.compile(
    r'^#define\s+CARDPUTER_MULTITOOL_VERSION\s+"([^\"]+)"', re.MULTILINE
)
BRIDGE_VERSION = re.compile(r'^__version__\s*=\s*"([^\"]+)"', re.MULTILINE)
HTML_VERSION = re.compile(
    r'id="firmware-version">\s*([^<\s]+)\s*</strong>'
)


def validate_release(
    tag: str | None,
    header_text: str,
    manifest_text: str,
    bridge_init_text: str | None = None,
    index_html_text: str | None = None,
) -> str:
    version_match = VERSION_DEFINE.search(header_text)
    if version_match is None:
        raise ValueError("Firmware version define is missing")
    version = version_match.group(1)
    if SEMVER.fullmatch(version) is None:
        raise ValueError(f"Firmware version must use MAJOR.MINOR.PATCH: {version!r}")

    if tag is not None:
        if SEMVER_TAG.fullmatch(tag) is None:
            raise ValueError(f"Release tag must use vMAJOR.MINOR.PATCH: {tag!r}")
        if tag != f"v{version}":
            raise ValueError(f"Release tag {tag!r} does not match firmware {version!r}")

    manifest = json.loads(manifest_text)
    if manifest.get("version") != version:
        raise ValueError(
            f"Web manifest version {manifest.get('version')!r} does not match {version!r}"
        )

    if bridge_init_text is not None:
        bridge_match = BRIDGE_VERSION.search(bridge_init_text)
        if bridge_match is None:
            raise ValueError("Windows Bridge __version__ is missing")
        if bridge_match.group(1) != version:
            raise ValueError(
                f"Windows Bridge version {bridge_match.group(1)!r} does not match {version!r}"
            )

    if index_html_text is not None:
        html_match = HTML_VERSION.search(index_html_text)
        if html_match is None:
            raise ValueError("Web installer index.html firmware-version element is missing")
        if html_match.group(1) != version:
            raise ValueError(
                f"Web installer HTML version {html_match.group(1)!r} does not match {version!r}"
            )
    return version


def main() -> int:
    ref_type = os.environ.get("GITHUB_REF_TYPE", "")
    ref_name = os.environ.get("GITHUB_REF_NAME", "")
    tag = ref_name if ref_type == "tag" else None
    try:
        version = validate_release(
            tag,
            VERSION_HEADER.read_text(encoding="utf-8"),
            MANIFEST.read_text(encoding="utf-8"),
            BRIDGE_INIT.read_text(encoding="utf-8"),
            WEB_INDEX.read_text(encoding="utf-8"),
        )
    except (OSError, ValueError, json.JSONDecodeError) as error:
        print(f"Release validation failed: {error}", file=sys.stderr)
        return 1
    target = tag or ref_name or "local"
    print(f"Validated release {version} ({target})")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

import json
from pathlib import Path
import re
import unittest

from tools.check_release_version import validate_release


ROOT = Path(__file__).resolve().parents[2]


class FirmwareContractTests(unittest.TestCase):
    def test_firmware_defaults_match_littlefs_config(self):
        config = json.loads(
            (ROOT / "cardputer-multitool" / "data" / "config.json").read_text(
                encoding="utf-8"
            )
        )
        defaults = (
            ROOT / "cardputer-multitool" / "include" / "app_config.h"
        ).read_text(encoding="utf-8")
        expected = {
            "brightness": ("display", "brightness", 128),
            "voiceSampleRate": ("voice_tnt", "sample_rate", 16000),
            "voiceMaxSeconds": ("voice_tnt", "max_record_seconds", 15),
            "voiceTimeoutSeconds": ("voice_tnt", "result_timeout_seconds", 20),
            "i2cFrequency": ("bit_pirate", "i2c_speed", 100000),
            "uartBaud": ("bit_pirate", "uart_baud", 115200),
        }
        for field, (section, key, value) in expected.items():
            with self.subTest(field=field):
                self.assertEqual(config[section][key], value)
                self.assertRegex(defaults, rf"\b{field}\s*=\s*{value}\b")

        self.assertIs(config["macro_pad"]["prefer_sd"], True)
        self.assertRegex(defaults, r"\bmacroPreferSd\s*=\s*true\b")
        self.assertEqual(config["macro_pad"]["active_profile"], "codex")
        self.assertRegex(defaults, r'\bmacroProfile\[\d+\]\s*=\s*"codex"')

    def test_protocol_message_ids_match_bridge(self):
        firmware = (
            ROOT / "cardputer-multitool" / "include" / "protocol_types.h"
        ).read_text(encoding="utf-8")
        bridge = (
            ROOT / "cardputer-multitool" / "windows_bridge" / "cardputer_bridge" / "protocol.py"
        ).read_text(encoding="utf-8")
        names = ("Hello", "AudioBegin", "AudioChunk", "AudioEnd", "Transcript", "Error")
        for name in names:
            wire_name = re.sub(r"(?<!^)(?=[A-Z])", "_", name).upper()
            with self.subTest(message=name):
                fw_value = re.search(rf"\b{name}\s*=\s*(0x[\da-fA-F]+|\d+)", firmware)
                py_value = re.search(rf"\b{wire_name}\s*=\s*(0x[\da-fA-F]+|\d+)", bridge)
                self.assertIsNotNone(fw_value)
                self.assertIsNotNone(py_value)
                self.assertEqual(int(fw_value.group(1), 0), int(py_value.group(1), 0))

    def test_release_tag_firmware_and_manifest_versions_match(self):
        header = (
            ROOT / "cardputer-multitool" / "include" / "version.h"
        ).read_text(encoding="utf-8")
        manifest = (ROOT / "web-installer" / "manifest.json").read_text(
            encoding="utf-8"
        )
        bridge_init = (
            ROOT
            / "cardputer-multitool"
            / "windows_bridge"
            / "cardputer_bridge"
            / "__init__.py"
        ).read_text(encoding="utf-8")
        index_html = (ROOT / "web-installer" / "index.html").read_text(
            encoding="utf-8"
        )
        version_match = re.search(
            r'CARDPUTER_MULTITOOL_VERSION\s+"([^\"]+)"', header
        )
        version = version_match.group(1)
        self.assertEqual(
            validate_release(f"v{version}", header, manifest, bridge_init, index_html),
            version,
        )
        self.assertEqual(
            validate_release(None, header, manifest, bridge_init, index_html),
            version,
        )

    def test_release_rejects_mismatched_tag_and_manifest(self):
        header = '#define CARDPUTER_MULTITOOL_VERSION "1.2.3"'
        manifest = json.dumps({"version": "1.2.2"})
        with self.assertRaises(ValueError):
            validate_release("v1.2.3", header, manifest)
        with self.assertRaises(ValueError):
            validate_release("v1.2.4", header, json.dumps({"version": "1.2.3"}))
        with self.assertRaises(ValueError):
            validate_release(
                "v1.2.3",
                header,
                json.dumps({"version": "1.2.3"}),
                '__version__ = "1.2.2"',
            )
        with self.assertRaises(ValueError):
            validate_release(
                "v1.2.3",
                header,
                json.dumps({"version": "1.2.3"}),
                '__version__ = "1.2.3"',
                '<strong id="firmware-version">1.2.1</strong>',
            )


if __name__ == "__main__":
    unittest.main()

from pathlib import Path
import tempfile
import unittest

from cardputer_bridge.config import BridgeConfig


class ConfigTests(unittest.TestCase):
    def test_missing_file_uses_safe_defaults(self) -> None:
        config = BridgeConfig.from_file(Path("does-not-exist.json"))
        self.assertEqual(config.serial_port, "auto")
        self.assertFalse(config.keep_audio_files)
        self.assertEqual(config.output_mode, "clipboard_paste")

    def test_unknown_fields_are_ignored(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "config.json"
            path.write_text('{"model":"base","future_option":true}', encoding="utf-8")
            config = BridgeConfig.from_file(path)
            self.assertEqual(config.model, "base")


if __name__ == "__main__":
    unittest.main()


from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[2]
FIRMWARE = ROOT / "cardputer-multitool"


class FirmwareHostCppTests(unittest.TestCase):
    def _compile_and_run(self, sources: list[Path], binary_name: str) -> None:
        compiler = shutil.which("g++") or shutil.which("clang++") or shutil.which("c++")
        if compiler is None:
            self.skipTest("A host C++ compiler is required for firmware C++ smoke tests")

        with tempfile.TemporaryDirectory() as build_dir:
            executable = Path(build_dir) / binary_name
            command = [
                compiler,
                "-std=c++17",
                f"-I{ROOT / 'tools' / 'tests' / 'fakes'}",
                f"-I{FIRMWARE / 'include'}",
                f"-I{FIRMWARE / 'src'}",
                *[str(src) for src in sources],
                "-o",
                str(executable),
            ]
            subprocess.run(command, check=True, capture_output=True, text=True)
            subprocess.run([str(executable)], check=True)

    def test_owner_release_returns_pins_to_input(self):
        self._compile_and_run(
            [
                FIRMWARE / "src" / "pin_manager.cpp",
                ROOT / "tools" / "tests" / "cpp" / "pin_manager_smoke.cpp",
            ],
            "pin_manager_smoke",
        )

    def test_firmware_voice_protocol_round_trip_and_crc(self):
        self._compile_and_run(
            [
                FIRMWARE / "src" / "protocol.cpp",
                ROOT / "tools" / "tests" / "cpp" / "protocol_smoke.cpp",
            ],
            "protocol_smoke",
        )

    def test_bit_pirate_parsers_hex_autobaud_i2c_and_flipper_ir(self):
        self._compile_and_run(
            [
                FIRMWARE / "src" / "bit_pirate_parsers.cpp",
                ROOT / "tools" / "tests" / "cpp" / "parsers_smoke.cpp",
            ],
            "parsers_smoke",
        )


if __name__ == "__main__":
    unittest.main()

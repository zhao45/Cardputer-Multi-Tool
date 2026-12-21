from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[2]
FIRMWARE = ROOT / "cardputer-multitool"


class PinManagerCppTests(unittest.TestCase):
    def test_owner_release_returns_pins_to_input(self):
        compiler = shutil.which("g++") or shutil.which("clang++") or shutil.which("c++")
        if compiler is None:
            self.skipTest("A host C++ compiler is required for the PinManager test")

        with tempfile.TemporaryDirectory() as build_dir:
            executable = Path(build_dir) / "pin_manager_smoke"
            command = [
                compiler,
                "-std=c++17",
                f"-I{ROOT / 'tools' / 'tests' / 'fakes'}",
                f"-I{FIRMWARE / 'include'}",
                f"-I{FIRMWARE / 'src'}",
                str(FIRMWARE / "src" / "pin_manager.cpp"),
                str(ROOT / "tools" / "tests" / "cpp" / "pin_manager_smoke.cpp"),
                "-o",
                str(executable),
            ]
            subprocess.run(command, check=True, capture_output=True, text=True)
            subprocess.run([str(executable)], check=True)


if __name__ == "__main__":
    unittest.main()

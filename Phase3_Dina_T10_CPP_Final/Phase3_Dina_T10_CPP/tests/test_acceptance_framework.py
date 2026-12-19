"""Standard-library unittest adapter; every case executes the actual native C++ test.

Build acceptance_tests first (make acceptance_tests or Visual Studio).
Override CAMPUSPARK_TEST_EXE with the native executable path, if needed.
Python is optional test orchestration, never an application dependency.
"""
import os
from pathlib import Path
import subprocess
import unittest

ROOT = Path(__file__).resolve().parents[1]

class Phase2AcceptanceTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        candidates = [
            ROOT / "acceptance_tests",
            ROOT / "bin/x64/Debug/AcceptanceTests.exe",
            ROOT / "bin/x64/Release/AcceptanceTests.exe",
            ROOT / "cmake-build/acceptance_tests",
        ]
        specified = os.environ.get("CAMPUSPARK_TEST_EXE")
        cls.exe = Path(specified).resolve() if specified else next(
            (p for p in candidates if p.is_file()), candidates[0])
        if not cls.exe.is_file():
            raise FileNotFoundError("Build the C++ acceptance executable first: " + str(cls.exe))

    def run_native(self, case):
        run = subprocess.run([str(self.exe), "--case", case], cwd=ROOT,
                             text=True, capture_output=True, timeout=90)
        evidence = run.stdout + run.stderr
        self.assertEqual(run.returncode, 0, evidence)
        self.assertIn("PASS " + case + " ", evidence)
        self.assertIn("TOTAL 1 passed, 0 failed", evidence)

def make_case(case):
    def run(self):
        self.run_native(case)
    return run

for number in range(1, 18):
    case = f"AT-{number:02}"
    setattr(Phase2AcceptanceTests, "test_" + case.replace("-", "_"), make_case(case))

if __name__ == "__main__":
    unittest.main(verbosity=2)

"""Compile the actual bare ABI and assert distinct diagnostic reasons (no disc)."""
import os
from pathlib import Path
import shlex
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]


class ResumeDiagnosticTest(unittest.TestCase):
    def test_guard_signature_and_absent_entry(self):
        with tempfile.TemporaryDirectory() as temp:
            binary = Path(temp) / "resume_probe"
            runtime = ROOT / "framework" / "engine" / "runtime"
            command = [
                *shlex.split(os.environ.get("CXX", "c++")), "-std=c++20",
                "-Wall", "-Wextra", "-Werror", "-I" + str(runtime / "include"),
                str(ROOT / "tests" / "msr-crash" / "resume_probe.cpp"),
                str(runtime / "src/sh4/abi_bare.cpp"), "-o", str(binary),
            ]
            subprocess.run(command, check=True)
            result = subprocess.run([str(binary)], capture_output=True, text=True, check=True)
            self.assertIn("PASS: guarded startup/nonlocal alias regression", result.stdout)
            self.assertIn("actual=0xdeadbeef(mismatch) signature=match", result.stderr)
            self.assertIn("actual=0x55667788(match) signature=mismatch", result.stderr)
            self.assertEqual(result.stderr.count(
                "resume-miss: pc=0xac010000 physical=0x0c010000 candidates=2 hidden=no"), 2)
            self.assertIn("resume-miss: pc=0xac010800 physical=0x0c010800 candidates=0",
                          result.stderr)


if __name__ == "__main__":
    unittest.main()

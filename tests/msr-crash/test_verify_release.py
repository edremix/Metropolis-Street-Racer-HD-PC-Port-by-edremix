"""ROM-free subprocess tests of the exact release verifier CLI."""
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
import zipfile

VERIFY = Path(__file__).resolve().parents[2] / "tools" / "Verify-MsrRelease.py"


class VerifyReleaseTest(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.binary = self.root / "msr-recomp.exe"
        self.binary.write_bytes(b"synthetic new executable")
        self.config = self.root / "msr.toml"
        self.config.write_bytes(b"synthetic current config")
        self.generated = self.root / "gen"
        self.generated.mkdir()
        self.write_entries("msr.functions.json", [0x0C010000, 0x0C02E1BC])
        self.write_entries("msr_reloc_8c010000.functions.json", [0x0C010000])
        self.archive = self.root / "release.zip"

    def write_entries(self, name, entries):
        data = {"functions": [{"entry": hex(entry), "end": hex(entry + 4)} for entry in entries]}
        (self.generated / name).write_text(json.dumps(data), encoding="utf-8")

    def make_archive(self, prefix="", binary=None, config=None, extra=()):
        with zipfile.ZipFile(self.archive, "w") as archive:
            archive.writestr(prefix + "msr-recomp.exe", self.binary.read_bytes() if binary is None else binary)
            if config is not False:
                archive.writestr(prefix + "game/msr.toml", self.config.read_bytes() if config is None else config)
            for name, value in extra:
                archive.writestr(name, value)

    def verify(self, message=None):
        result = subprocess.run(
            [sys.executable, str(VERIFY), "--binary", str(self.binary), "--config", str(self.config),
             "--generated", str(self.generated), "--archive", str(self.archive)],
            capture_output=True, text=True
        )
        if message is None:
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertIn("PASS:", result.stdout)
        else:
            self.assertEqual(result.returncode, 1, result.stdout)
            self.assertIn(message, result.stderr)

    def test_portable(self):
        self.make_archive()
        self.verify()

    def test_setup(self):
        self.make_archive(prefix="setup/payload/")
        self.verify()

    def test_stale_binary_even_with_current_toml(self):
        self.make_archive(binary=b"synthetic old executable")
        self.verify("executable differs")

    def test_stale_toml(self):
        self.make_archive(config=b"synthetic old config")
        self.verify("packaged TOML differs")

    def test_missing_translated_main_entry(self):
        self.make_archive()
        self.write_entries("msr.functions.json", [0x0C010000])
        self.verify("0x0c02e1bc")

    def test_missing_overlay_entry(self):
        self.make_archive()
        self.write_entries("msr_reloc_8c010000.functions.json", [0x0C010004])
        self.verify("0x0c010000")

    def test_ambiguous_binary(self):
        self.make_archive(extra=[("extra/msr-recomp.exe", b"unrelated copy")])
        self.verify("expected exactly one msr-recomp.exe")

    def test_missing_toml(self):
        self.make_archive(config=False)
        self.verify("expected exactly one matching game/msr.toml")


if __name__ == "__main__":
    unittest.main()

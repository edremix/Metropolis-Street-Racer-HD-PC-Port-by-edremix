#!/usr/bin/env python3
"""Verify MSR release archives against a freshly rebuilt local executable and translations.

The package scripts accept an arbitrary BinaryDirectory and then copy the current TOML.
A ZIP can therefore contain the right TOML/version label but a stale executable.
Compare archive members directly, without extracting or executing the archive; this
does not require or read a game disc, generated C++ units or player saves.
"""
import argparse
import hashlib
import json
from pathlib import Path, PurePosixPath
import sys
import zipfile


def digest(stream):
    h = hashlib.sha256()
    for block in iter(lambda: stream.read(1024 * 1024), b""):
        h.update(block)
    return h.hexdigest()


def file_digest(path):
    with path.open("rb") as stream:
        return digest(stream)


def require_entries(path, expected):
    data = json.loads(path.read_text(encoding="utf-8"))
    ranges = set()
    for fn in data["functions"]:
        entry, end = int(fn["entry"], 16), int(fn["end"], 16)
        if end > entry:
            ranges.add(entry)
    missing = expected.difference(ranges)
    if missing:
        formatted = ", ".join(f"0x{entry:08x}" for entry in sorted(missing))
        raise ValueError(f"{path.name}: missing translated function(s): {formatted}")


def verify_archive(path, binary_hash, config_hash):
    with zipfile.ZipFile(path) as archive:
        # Portable archives contain the EXE at the root; setup archives put it in payload.
        # Allow either and ignore a common leading ZIP folder, but reject ambiguous copies.
        binaries = [member for member in archive.infolist()
                    if not member.is_dir() and
                    PurePosixPath(member.filename.replace("\\", "/")).name.lower() == "msr-recomp.exe"]
        if len(binaries) != 1:
            raise ValueError(f"{path.name}: expected exactly one msr-recomp.exe, found {len(binaries)}")
        binary_member = binaries[0]
        parent = PurePosixPath(binary_member.filename.replace("\\", "/")).parent
        config_name = str(parent / "game" / "msr.toml").casefold()
        configs = [member for member in archive.infolist()
                   if not member.is_dir() and
                   str(PurePosixPath(member.filename.replace("\\", "/"))).casefold() == config_name]
        if len(configs) != 1:
            raise ValueError(f"{path.name}: expected exactly one matching game/msr.toml, found {len(configs)}")
        with archive.open(binary_member) as stream:
            packaged_binary = digest(stream)
        if packaged_binary != binary_hash:
            raise ValueError(f"{path.name}: executable differs from freshly rebuilt EXE "
                             f"(packaged {packaged_binary}, local {binary_hash})")
        with archive.open(configs[0]) as stream:
            packaged_config = digest(stream)
        if packaged_config != config_hash:
            raise ValueError(f"{path.name}: packaged TOML differs from local source config "
                             f"(packaged {packaged_config}, local {config_hash})")


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--binary", required=True, type=Path,
                        help="msr-recomp.exe produced by a fresh clean build")
    parser.add_argument("--generated", required=True, type=Path,
                        help="the same build's game/gen directory containing *.functions.json")
    parser.add_argument("--config", type=Path,
                        default=Path(__file__).resolve().parents[1] / "port" / "game" / "msr.toml")
    parser.add_argument("--archive", required=True, action="append", type=Path,
                        help="portable or setup ZIP (repeat to verify both)")
    args = parser.parse_args(argv)
    try:
        # The boot and main-program startup share a physical address; both need entries.
        require_entries(args.generated / "msr.functions.json", {0x0C010000, 0x0C02E1BC})
        require_entries(args.generated / "msr_reloc_8c010000.functions.json", {0x0C010000})
        binary_hash = file_digest(args.binary)
        config_hash = file_digest(args.config)
        print(f"Fresh local executable SHA-256: {binary_hash}")
        print(f"Local config SHA-256: {config_hash}")
        for path in args.archive:
            verify_archive(path, binary_hash, config_hash)
            print(f"PASS: {path.name} contains the exact local executable and TOML.")
        print("Generated translation reports contain the required startup and extra entries.")
        print("This verifies package identity, not that the local executable was correctly rebuilt "
              "or that the intro is playable. Use a clean build and an actual Start-button smoke test.")
        return 0
    except (OSError, ValueError, KeyError, TypeError, RuntimeError, zipfile.BadZipFile) as exc:
        print(f"FAIL: {exc}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())

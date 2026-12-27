# MSR HD 1.5.3

## Startup diagnostics and package verification

This release adds guarded diagnostics for startup resume lookups and a release
verifier that checks the executable and game configuration inside release ZIPs
against the exact tested build. Unknown module guards and mismatched overlay
signatures remain rejected.

The build was exercised with the supported PAL V1.009 game copy on Windows:
the intro accepted Start, gameplay continued, audio had no reported underruns,
and the runtime reported zero untranslated call targets. The observed
unmapped write at `0x8bfff1c0` is recorded as a diagnostic and did not stop the
game during this test. These results do not prove compatibility with every
machine or every startup state.

The ROM-free installer and portable package contain no game disc image or
personal save data. You must provide your own supported PAL V1.009 CHD.

## Validation

- `tests/msr-crash/test_verify_release.py`: 8 tests passed.
- `tests/msr-crash/test_resume_diagnostics.py`: passed on Windows with Clang.
- Clean Windows Release build: `msr_boot` and `msr_controller_service` passed.
- Interactive test: Start during the intro reached gameplay; 47 seconds ran
  without a crash, audio underruns, or untranslated call targets.
- Portable and no-ROM setup ZIPs are checked against the exact release EXE and
  TOML using `tools/Verify-MsrRelease.py`.

# MSR intro/startup crash: verify the build before changing translation rules

The recurring release log after pressing Start during the opening video reports
`cannot resume at 0xac010000`. The current boot and main-program configs already
seed physical PC `0x0c010000`; adding it again as an extra boot function does not
by itself prove the active module is translated. The runtime lookup normalizes
the P2 alias, and dispatches the startup translation only while its module guard
(and, for the overlay, instruction signature) matches. An incorrect guard must
not be bypassed.

The two packaging scripts accept an arbitrary build directory and copy the
current `msr.toml`, so a new release label or current TOML can coexist with an
old executable. The verifier below checks the actual bytes of the EXE and TOML.

## ROM-free component checks

Run from the checkout using Python 3 and a C++20 GCC/Clang toolchain:

```sh
python3 tests/msr-crash/test_verify_release.py
python3 tests/msr-crash/test_resume_diagnostics.py
```

The latter compiles the actual SH4 runtime ABI and uses fabricated memory and
module guard values at the same physical address. It checks a non-local return
through the uncached alias, the guarded boot/main transition, and that unknown
guards, mismatching signatures and absent entries still fail. No original game
code, ROM, generated C++ units or music is needed for either test.

## Windows build/package check (requires the owner's matching disc)

1. Use the existing development prerequisites and own matching extracted
   game data described in [BUILD.md](../BUILD.md). Keep them outside commits.
   Configure a **new** build directory, not the former v1.5.2 build directory.
   Run the release build and check the generation step completes:

   ```powershell
   cmake -S port -B build-msr-crash-fresh -A x64 -DDREAM_DEV_INTERPRETER=OFF
   cmake --build build-msr-crash-fresh --config Release --target msr_boot
   ```

2. Check both ZIPs against the exact new binary and its generation reports.
   Substitute your actual binary output and ZIP paths if the configuration
   places them differently. To check the existing v1.5.2 ZIPs, use the
   exact original build output or a separate clean checkout of v1.5.2, not
   this diagnostic branch's new EXE. A mismatch against a rebuilt original
   is not by itself proof of a stale build (link timestamps/toolchain vary).

   ```powershell
   python tools/Verify-MsrRelease.py `
     --binary build-msr-crash-fresh/game/Release/msr-recomp.exe `
     --generated build-msr-crash-fresh/game/gen `
     --archive C:/path/to/portable.zip `
     --archive C:/path/to/setup.zip
   ```

   The verifier checks exactly one `msr-recomp.exe` and adjacent
   `game/msr.toml`, streams their SHA-256, rejects a differing archive
   binary/config, and confirms that the generator reports contain startup
   entries for both modules and the additional boot target `0x0c02e1bc`.
   It does not execute the archived program. A matching hash proves the
   package contains the supplied binary, not that the supplied binary was
   cleanly compiled or that it plays correctly. Always rebuild from a clean
   directory, package that exact output, then run this check on both newly
   generated ZIPs before publishing.

3. Extract the candidate portable ZIP into a **fresh separate test folder**;
   retain its `portable.txt`, and do not run it in an existing RecompLauncher
   installation or use a live memory card. In that folder, use the actual
   packaged executable and your own matching disc. For example:

   ```powershell
   $disc = 'C:/path/to/your-own-msr.chd'
   .\msr-recomp.exe --config game/msr.toml --disc $disc --no-launcher `
     --vmu startup-test-vmu.bin --script-only --press start@240 `
     --max-frames 1200 --no-audio --report startup-test-report.txt `
     *> startup-test.log
   $LASTEXITCODE
   ```

   The runtime holds Start for eight frames; verify that this actually
   advances past the intro (a frame counter alone is not proof). Repeat in
   another fresh folder with `--window` and normal audio and manually press
   Start during the video, at original 640x480 settings, like the reported
   scenario. Confirm a responsive menu afterwards, expected sound, no
   `fault:` and zero untranslated targets, rather than only testing
   idle boot or `--stop-on-ta`. Preserve the reports locally.

4. If this still fails, inspect the new `resume-candidate:` and `resume-miss:`
   lines in the run log. Do not copy game/ROM data, saves or raw memory dumps.
   - `candidates=0`: the executable has no registered containing entry in
     the dispatch search window. Verify generated function reports and
     clean-build provenance; do not assume passing CMake proves linkage.
   - `guard@... expected=... actual=...(mismatch)`: there is a registered
     translation, but the live module discriminator does not match it.
     Inspect the GINXFER module transition and source extraction; do not
     bypass guards or blindly add a duplicate translation.
   - `signature=mismatch` with a matching guard: verify the exact loaded
     overlay and the documented local source preparation, without
     distributing the original game data or disabling signature checks.
   - If the candidate matches both guard and signature and contains the
     expected entry/label, investigate actual control flow through the
     emitted resume entry.

These are diagnostic and package-consistency checks, not a confirmed fix
for the player's original crash. The Windows intro and full local build
must still be exercised with the owner's disc before treating it as fixed.

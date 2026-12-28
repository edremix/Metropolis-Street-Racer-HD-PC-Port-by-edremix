# Developer build notes

The repository includes a framework source snapshot based on dreamcomp commit [2f7b7c333e1600ba70c506b86ae1789edf8d5447](https://github.com/cherryduck/dreamcomp/commit/2f7b7c333e1600ba70c506b86ae1789edf8d5447), plus this port's runtime/rendering changes. The libchdr source is present under `framework/engine/third_party/libchdr`. Required third-party notices are preserved. See [the source provenance review](docs/SOURCE-PROVENANCE-1.5.3.md) for the import history and the remaining audit limits.

Use the framework's [development setup guide](https://github.com/cherryduck/dreamcomp/blob/2f7b7c333e1600ba70c506b86ae1789edf8d5447/engine/docs/dev-setup.md), [port documentation](https://github.com/cherryduck/dreamcomp/blob/2f7b7c333e1600ba70c506b86ae1789edf8d5447/docs/HOOKS.md), and [engine change log](https://github.com/cherryduck/dreamcomp/blob/2f7b7c333e1600ba70c506b86ae1789edf8d5447/docs/engine-changes.md) as references. The original development environment used Visual Studio 2022 x64 build tools, CMake and Python. Install a suitable Vulkan development toolchain as described there.

The MSR project is under port/. Its default DREAMCOMP_DIR points to ../framework. Configure it with CMake only after extracting your own matching game's 1ST_READ.BIN, GINXFER.BIN and MSR.BIN under port/game/extracted/fs/. These files must never be committed. The configuration identifies the exact boot SHA-1 and translated overlay targets.

The original main-program translation uses a diagnostic instruction correction at image offset 0x13213E (guest address 0x0C14213E): little-endian instruction 0x63F3 becomes 0x63E3. Write this patched copy as MSR.sound-probe.BIN; do not alter the original MSR.BIN or disc image. The config references that copy for code generation. Runtime loads the user's CHD and does not require distribution of those extracted files.

General configure/build outline, after setting up dependencies and game data:

    cmake -S port -B build -A x64
    cmake --build build --config Release

These are developer instructions, not a verified one-command build pipeline on every machine. Preserve the generated build/code outside Git. See the framework documentation for extraction, dependency and translator details.

The release texture packs are separate from the source checkout. Their manifests, replacement PNGs and provenance accompany the no-ROM release. tools/ contains the English launcher and transparent setup script; it contains no original game executables or personal state.

Only technical code/build files and license notices are included from the framework snapshot. Agent instructions, autonomous logs, internal planning documents and owner-specific workspace notes are intentionally excluded.

## Rewind regression harness

After building the game/framework libraries, configure tests/rewind separately.
MSR_BUILD_DIR selects that existing Visual Studio build directory. The harness
links its libchdr and translator libraries and compiles the current runtime sources.
DREAM_DCDISC_FIXTURES_DIR selects synthetic disc fixtures; no game image is used by
those component tests, and no CHD fixtures are included in this repository. The
published runtime test source snapshot was exercised against the existing validated
libraries/fixtures. This is not a fresh end-to-end game rebuild on another machine.
Keep your own extracted game data, generated translation units and build outputs
outside Git. Preserve each dependency's license notices.

## Intro/startup crash regression

See [MSR startup diagnostics](docs/MSR-STARTUP-DIAGNOSTICS.md) for the ROM-free
component checks, release EXE/TOML identity verifier, and the clean-build Start-button
smoke test required before publishing a package that claims to fix the intro crash.

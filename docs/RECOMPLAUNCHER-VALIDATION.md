# RecompLauncher integration validation

Checked 2026-12-11 on Windows x64, AMD Radeon RX 7900 XT for the 1.2.0 release.
Both CHD/GDI and the final portable ZIP pass the integration suite. Catalog
submission is separate from publishing a release and has not been performed.

## Evidence

- Read the complete current ADD-SUPPORT and DEVELOPERS guides and named-input
  documentation. Repository is public, not archived, has no closed unmerged PRs
  and no contributor opt-out. Neither source nor the v1.1.0 installer ZIP contained
  an existing manifest.
- `Test-Json` (PowerShell 7, JSON Schema Draft-07) passes against both the repository
  schema and `https://recomplauncher.com/schema/recomplauncher.json` fetched that day.
- MSVC 2022 Release `msr_boot` build succeeds. Existing conversion/shadow warnings
  remain; no new compiler errors. The test binary uses the existing frontend-disabled
  MSR configuration.
- Portable archive audit passes: executable and manifest at root; only allowlisted
  executable/SDL, TOML, guide, notices and version file. No ROM, BIN/track files,
  reference texture packs, live settings, saves, `data` or `recompdata` are packaged.
- `tests/recomplauncher/Test-Integration.ps1` passes with the portable folder,
  published schema, portable ZIP and the owner's PAL V1.009 CHD and GDI. GDI was
  extracted locally from the owner's CHD with chdman, used only for testing, and
  excluded from the repository and distribution.
- Each runtime smoke run stops at 120 guest frames (about two seconds): Desktop,
  Big Picture, explicit window override, 1280x720/AF16, 3840x1080 with rewind enabled,
  repeated launches, preserved VMU bytes, a missing-disc failure and legacy launch.
  This tests integration/startup, not a new complete gameplay or rewind stress test.
- The tests use paths containing spaces and an unrelated working directory. VMU,
  settings, pipeline cache, screenshot and debug capture land under the selected
  data root; three logs are retained. A stale `DREAMCOMP_SETTINGS` environment value
  does not override the managed root. Explicit standalone paths still work.
- Managed and standalone runs end with identical guest cycles, frame count and PC.
  Old v1.1.0 and new EXEs also give the same expected missing-disc error (code 2)
  when started with literally no arguments and fresh isolated per-user directories.
- Runtime disc reader already supports CHD and GDI and validates the boot SHA-1
  against the existing PAL V1.009 config. No dump size/CRC32 was invented. The
  launcher currently reads plain ISO sectors for `check.iso9660`, not CHD, so this
  incompatible setup check is intentionally absent. Wrong-revision exit code 3
  is mapped from the existing runtime validation code, not a new revision database.
- Source audit found no game/starter self-updater or first-run downloader to disable.
  Build-time dependency fetching is separate. Background controller events are not
  enabled. The current catalog contained no exact match for this repository; the
  README therefore uses the prescribed generic launcher link, without an invented ID.
- Every manifest save/config/folder path starts with `{data}`. Native settings and
  SDL binding/cache defaults honor `RECOMPLAUNCHER_DATA`; Windows crash dumps and
  hotkey captures follow it too. No legacy location or migration copy is declared.
  There is no shipped Linux/AppImage build or `{install}/usr` layout.

## Not tested or still missing

- RecompLauncher's actual Developer-tab and controller UI flow have **not** been run.
  Tests use its manifest arguments and documented environment directly. Catalog
  ingestion and install/update/cloud-backup behavior still need a real launcher test.
- Linux, macOS, Proton and Steam Deck are untested; no new native builds are supplied.
- Different-revision error text is source-verified; no unsupported game dump was used
  to test it. No full-disc Verified Copies badge is claimed.
- Optional frontend-enabled packaging and its redistributable font allowlist are not
  build-tested. Native controller remapping exists, but controller navigation through
  the launcher's UI was not tested. Controller-specific game prompts are unchanged.
- Optional HD art packs are omitted because the old vehicle pack depends on original
  reference assets. A future reference-free pack pipeline needs separate work; do
  not add the old extracted textures to this portable ZIP.

## Remaining Recomp Standards

The local post-1.2.0 preview now implements reference-free HD packaging, host
controller-family labels, commented native settings, portable.txt mode and Original
first-start defaults. See [preview scope and limitations](PORTABLE-HD-PREVIEW.md).
The historical planning rows below describe the published 1.2.0 baseline; catalog
submission and physical-pad/platform testing remain separate work.

| Work | Size | Benefit |
| --- | --- | --- |
| Submit/claim the catalog entry for the 1.2.0 portable release | Small | Enables catalog discovery; the release can already be added as a local build |
| Reference-free distribution pipeline for optional HD vehicle art | Medium | Preserves optional HD pack functionality without shipping extracted references |
| Native Linux/macOS builds and Steam Deck/Proton tests | Large | Supports players outside Windows |
| Recomp Achievements integration and an MSR achievement set | Large | Achievements, Beaten/Mastered progress and leaderboards |
| Controller-specific prompts using `RECOMPLAUNCHER_PAD` | Medium | Matches Xbox/PlayStation/Switch face labels |
| Write every settings default with per-option comments | Small | Makes hand-edited configuration easier to understand |
| Explicit `portable.txt` support for standalone native defaults | Small | Provides a familiar opt-in portable mode outside the managed environment |
| Console-original first-run graphics preset | Small, separate decision | The existing native 2x/expanded defaults remain unchanged; 640x480 is selectable |

Use a free developer account at <https://recomplauncher.com/dev> to claim/submit the
project and review its page. Recomp Achievements: <https://github.com/elripalda/RecompAchievements>.

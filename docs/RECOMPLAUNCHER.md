# RecompLauncher support

## Play

Use the **Windows-x64 portable ZIP**, not the existing NO-ROM installer ZIP. Extract
it, then in RecompLauncher enable Settings > Developers > Developer tools, choose
**Add a build**, and select the folder containing `recomplauncher.json` and
`msr-recomp.exe`. The current [v1.5.1 release](https://github.com/edremix/Metropolis-Street-Racer-HD-PC-Port-by-edremix/releases/tag/v1.5.1) contains `MSR-HD-1.5.1-Windows-x64.zip`. The [public RecompLauncher listing](https://recomplauncher.com/game/metropolis-street-racer-hd-pc-port-by-edremix) also provides the managed installation route.

Easy Setup asks for your own **Metropolis Street Racer Europe PAL V1.009,
MK-5102250**, as a `.chd` or `.gdi`. A GDI sheet needs its companion track files
in their original relative locations. Keep the selected image available: MSR reads
it directly on every run. Nothing is copied, installed, compiled or downloaded at
setup or first start. No BIOS or keys are required.

Press Play. Resolution (including ultrawide), window mode, anisotropic filtering,
supersampling, rewind, volume and vibration are available on the game's page.
Automatic window mode follows Desktop/Big Picture. The game's own frame rate is
used; frame interpolation is disabled, matching the existing MSR graphics starter.
Hold Backspace or the right stick button to rewind when enabled. F1 opens controller
bindings. The original game's Quit option returns to the launcher.

Version **1.3.0** includes reference-free format-2 HD art in the portable package.
Choose **HD textures** in Visual preset to enable it; Original uses native
materials. The package contains no disc image, original executable extraction or
original reference-image directory. See VERSION.txt and PREVIEW.md (feature notes).

## Standalone portable use (current release 1.5.1)

Keep `portable.txt` next to the executable and run **Start-Portable.cmd**. Select
your own CHD/GDI when asked; the image stays in place. The English graphics starter
opens with the Original 640x480 / 4:3 preset for new profiles. Choose Balanced or
Quality for HD art and modern rendering. Existing profiles are preserved.
Standalone saves/settings/logs stay in `data` beside the executable and move with
that folder. RecompLauncher's data root takes priority when the same build is
launched through RecompLauncher. Native settings contain per-key comments.
Use the Windows launcher's Controllers tab for readable bindings, input recording,
device selection, dead zone and family names. Save and play applies changes. That
startup path disables the old F1 overlay; direct RecompLauncher starts retain a
compact fallback. The original game's Dreamcast-button artwork remains original.

## Data and diagnostics

The launcher supplies `RECOMPLAUNCHER_DATA` (normally `<install>/recompdata`).
When set, MSR uses this one root:

| File/folder | Purpose | Backed up |
| --- | --- | --- |
| `vmu_a1.bin` | Standard Dreamcast VMU save image | Yes |
| `settings.ini` | Readable game settings | Yes |
| `bindings.ini` | Controller bindings | Yes |
| `hud_overrides.ini` | User HUD placement | Yes |
| `pipeline_cache.bin` | Rebuildable Vulkan cache | No |
| `logs/run.log`, `run-1.log`, `run-2.log` | Current and previous two runs, stdout + stderr | No |
| `logs/crash-*.dmp` | Windows crash dumps, when generated | No |
| `mods/` | Loose disc-file replacements | No |
| `captures/` | F12 screenshots and F11 debug captures | No |

The manifest lists only the new save locations. **No previous saves or settings are
automatically copied**. Restore a backup deliberately if you want to continue a
standalone game. Without `RECOMPLAUNCHER_DATA`, all previous standalone defaults and
explicit `--settings`, `--vmu` and `--bindings` paths keep their existing behavior.
Native standalone defaults are `%APPDATA%/dreamcomp/msr` for settings/VMU and SDL's
per-user `dream-recomp` directory for bindings; the Windows graphics starter passes
its own installation-local `data` paths.

Open Logs Folder and Open Mods Folder are available in the launcher. Mods use the
existing loose replacement format described in `framework/docs/MODS.md`: paths are
relative to the disc root. No boot executable replacement is enabled by this feature.
No self-updater exists in the game or graphics starter; updates remain the launcher's
responsibility. Background SDL controller events are not enabled by this project.

Setup checks the selected format (and GDI companion tracks); the runtime verifies
the boot SHA-1 against `game/msr.toml` before playing:
`f3696894ddc82202a3aef3ac2fec1d473f7be4ff`. Wrong revisions exit with code 3 and a
clear diagnostic. No full-disc `dumps` size/CRC32 is declared: no authoritative pair
has been verified, and recompressed CHDs need not share one checksum.
An `iso9660` setup check is deliberately omitted: the launcher's current reader
checks plain sectors, not compressed CHD content, so declaring it would reject
supported CHDs. Content validation remains the game's existing check.

## Build and package

Build the port as described in [BUILD.md](../BUILD.md), then from PowerShell:

```powershell
./tools/Package-RecompLauncher.ps1 -BinaryDirectory '<build>/game/Release' `
  -OutputDirectory '<fresh output folder>' -Version '<version>'
```

The script selects the EXE, SDL3, optional redistributable frontend fonts, the game's
TOML, notices, this guide and the manifest. It never copies a whole installation,
ROM folder, texture packs, live settings or `recompdata`. The manifest and executable
are at the ZIP root. Output names include Windows-x64 and a SHA-256 sidecar. A fresh
output directory/version is required, avoiding accidental overwrite of an old release.
Attach this ZIP to the corresponding versioned GitHub release; do not rename the installer as
a portable build. Keep source archives clearly named `Source`.

Validate against the current schema downloaded from
`https://recomplauncher.com/schema/recomplauncher.json` using a Draft-07 JSON Schema
validator. `Test-Json -Path recomplauncher.json -SchemaFile <schema>` works in PowerShell
7. Test launch/data handling with `tests/recomplauncher/Test-Integration.ps1`.

Only Windows x64 is packaged. Linux, macOS, Proton and Steam Deck are untested.
There is no Linux/AppImage layout to trace; under any future Linux build the same
environment root must win over `APPDIR` and never put user data in `usr/`.
PlayStation/Switch-specific button prompts and Recomp Achievements are not integrated.

Integration standards: <https://github.com/elripalda/RecompLauncher/blob/main/docs/ADD-SUPPORT.md>.

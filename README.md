# Metropolis Street Racer HD PC-Port by edremix

An unofficial Windows HD edition of **Metropolis Street Racer (Dreamcast, PAL V1.009)** - the predecessor of the Project Gotham Racing series - built as a native static recompile using dreamcomp.

<a href="https://recomplauncher.com"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img alt="Get it on RecompLauncher" src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" height="48"></picture></a>

**RecompLauncher:** version 1.2.0 includes a portable Windows-x64 build that starts directly with your own PAL V1.009 CHD or GDI. Add its extracted folder as a local build and pick your disc in Easy Setup. Graphics settings, rewind, save backups and log/mod folder actions are integrated. See [launcher setup and portable packaging](docs/RECOMPLAUNCHER.md). The portable package omits extracted/reference texture packs; use the separate NO-ROM setup for the existing HD art packs. Catalog listing is a separate step and is not claimed by this release.

**Achievements:** [offline PAL compatibility tools](docs/PAL-ACHIEVEMENTS.md) identify the original PAL disc and observe exported MSR rules without submitting unlocks. The existing RetroAchievements set currently supports USA Rev A; online PAL achievement support is not enabled. Offline tools: Powered by RetroAchievements (retroachievements.org).

**No game ROM is included. You must supply the supported CHD during setup.** This repository and its public download exclude CHD/GDI/ISO images, extracted original executable BINs and personal save files. The HD art/reference texture packs are included in the release download.

<a href="https://www.buymeacoffee.com/edremix" target="_blank"><img src="https://cdn.buymeacoffee.com/buttons/v2/default-yellow.png" alt="Buy Me a Coffee" style="height: 60px !important;width: 217px !important;" ></a>

[![ko-fi](https://ko-fi.com/img/githubbutton_sm.svg)](https://ko-fi.com/J3J51IXR7B)

## Download and install

1. Open [Releases](https://github.com/edremix/Metropolis-Street-Racer-HD-PC-Port-by-edremix/releases) and download **MSR-HD-1.2.0-NO-ROM-Setup.zip**.
2. Extract the entire ZIP, then run **Install.cmd**.
3. Choose an installation directory and browse to your MSR PAL V1.009 CHD.
4. Setup checks the image and copies it into the installation as **rom/MSR.chd**. Your source file is not moved or changed.
5. Start **Start-MSR.cmd**, select your graphics settings, and choose **Save and play**.

Supported CHD SHA-256: 6a2fd8a386029314236a6407a674a1f886b832458d93de2b3bd62177a7217173. Other regions, revisions and differently recompressed CHDs are not accepted by this setup.

Windows 10/11 x64 and Vulkan 1.1-capable graphics drivers are required. Hardware testing used an AMD Radeon RX 7900 XT.

For RecompLauncher, download **MSR-HD-1.2.0-Windows-x64.zip** instead and follow [Easy Setup](docs/RECOMPLAUNCHER.md). Keep your own disc image available for every run. Do not select the NO-ROM setup ZIP as a launcher build.

## New in 1.2.0

RecompLauncher integration, managed saves/settings/logs, direct CHD/GDI startup, and optional offline PAL achievement diagnostics. Menu and driving state comparisons are documented, but **online achievements and Recomp Achievements are not enabled**. No game achievement is certified as PAL-compatible yet. See [release notes](docs/RELEASE-1.2.0.md).

## Rewind introduced in 1.1.0

Visible hold-to-rewind playback, HD GPU previews and a Gameplay toggle. High-resolution playback no longer copies every rewind picture to the CPU, removing the major sound/driving slowdown of early prototypes. Safe checkpoint recovery prevents the reported second-rewind abort. See [release notes](docs/RELEASE-1.1.0.md) and [rewind controls and limitations](docs/REWIND.md).

## HD edition highlights

- High resolutions and 4:3, 16:9, 21:9 and 32:9 display options, with corrected race/showroom field of view and centered HUD.
- GPU selection, optional AF16 and 4x supersampling, plus Original/Balanced/Quality/Custom presets.
- **1,093 4x vehicle texture identities across all 54 source model families**, retaining selectable native paint colors.
- **132 menu textures**, improved backgrounds, manufacturer logos, all **57 frontend manufacturer/model wordmark images**, and smoother font contours.
- **8x white/yellow plate reconstruction**, including the cleaned rear plate lettering.
- **8x initial time-setting digits** and redrawn **320x320 city clock dials** for San Francisco, London and Tokyo.
- Seven selected HD world materials, stable menu glyph positioning and the corrected Mirror interior view.
- Original PAL cheat options with a separate cheat VMU, keyboard/gamepad support, an English launcher/guides and the original-cover HD icon selected by edremix.

Read the [complete improvement overview](docs/HD-FEATURES.md) for details and limits. This is texture/rendering restoration; model polygon counts and the original lighting system are retained. FSR/DLSS are not integrated.

## Screenshots

Captured directly from this PC port with all three HD packs and AF16 enabled. PNG exports are lossless, with no added artwork or retouching.

### Super-ultrawide — 3840x1080, 32:9

![MSR HD super-ultrawide showroom](docs/screenshots/msr-hd-showroom-32x9.png)

![MSR HD super-ultrawide race](docs/screenshots/msr-hd-race-32x9.png)

### Widescreen — 1920x1080, 16:9

![MSR HD widescreen showroom](docs/screenshots/msr-hd-showroom-16x9.png)

![MSR HD widescreen race](docs/screenshots/msr-hd-race-16x9.png)

More images and capture settings: [Screenshot gallery](docs/SCREENSHOTS.md).

## Saves, cheats and controls

Back up the **data** folder before moving installations. Existing data files are preserved during setup. Cheats use **data/vmu_cheats.bin**; normal play uses **data/vmu_a1.bin**. The cheat VMU starts as a copy of the normal VMU when first enabled.

Enter: Start/Pause; arrows: menus/steering; W: accelerate; Q: brake; physical Z/X/A/S: Dreamcast A/B/X/Y (German physical Z position is labelled Y). F1 opens controller bindings. Gamepads are supported.

## Project scope

The approved release was checked through startup, menus, garage/showroom, race start, driving and targeted Mirror scenarios. The ROM-free runtime path has also been checked to the race without extracted original BINs. Full career completion, every car/track combination, multiplayer and all GPUs have not been exhaustively tested. See [validation](docs/VALIDATION.md) and [security notes](SECURITY.md).

## Source and credits

PC-port/HD edition packaging by **edremix**. Based on [cherryduck/dreamcomp](https://github.com/cherryduck/dreamcomp), baseline commit **2f7b7c333e1600ba70c506b86ae1789edf8d5447**, with local modifications. Framework source and changes are included under **framework/**; MSR-specific source/configuration is under **port/**.

Code follows the included GPL-2.0 license and third-party notices. Game names, original artwork and related assets retain their respective ownership; the code license does not grant ownership of the original game or cover art. This is an unofficial fan project, not affiliated with or endorsed by SEGA or the original developers.

Developer information: [BUILD.md](BUILD.md). Do not upload your ROM or saves in issues, pull requests or releases.

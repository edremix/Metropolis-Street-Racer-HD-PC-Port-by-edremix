# Metropolis Street Racer HD PC-Port by edremix

An unofficial Windows HD edition of **Metropolis Street Racer (Dreamcast, PAL V1.009)** - the predecessor of the Project Gotham Racing series - built as a native static recompile using dreamcomp.

<a href="https://recomplauncher.com/game/metropolis-street-racer-hd-pc-port-by-edremix"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img alt="Get it on RecompLauncher" src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" height="48"></picture></a>

**Version 1.5.1:** reduces audio dropouts and crackle during heavy rendering and
vehicle changes while retaining the 1.5.0 vehicle-loading improvements. See
[release notes](docs/RELEASE-1.5.1.md) and
[renderer details](docs/RENDERER-QUALITY-PREVIEW.md).

**Achievements:** [offline PAL compatibility tools](docs/PAL-ACHIEVEMENTS.md) identify the original PAL disc and observe exported MSR rules without submitting unlocks. The existing RetroAchievements set currently supports USA Rev A; online PAL achievement support is not enabled. Offline tools: Powered by RetroAchievements (retroachievements.org).

**No game ROM is included. Supply the supported PAL V1.009 game image; the script installer accepts the verified CHD and portable/Easy Setup accepts compatible CHD or complete GDI.** This repository and its public download exclude CHD/GDI/ISO images, extracted original executable BINs and personal save files. HD packs are included without separately extracted original reference images.

<a href="https://www.buymeacoffee.com/edremix" target="_blank"><img src="https://cdn.buymeacoffee.com/buttons/v2/default-yellow.png" alt="Buy Me a Coffee" style="height: 60px !important;width: 217px !important;" ></a>

[![ko-fi](https://ko-fi.com/img/githubbutton_sm.svg)](https://ko-fi.com/J3J51IXR7B)

## Download and install


1. Open [Releases](https://github.com/edremix/Metropolis-Street-Racer-HD-PC-Port-by-edremix/releases) and download **MSR-HD-1.5.1-NO-ROM-Setup.zip**.
2. Extract the entire 1.5.1 setup ZIP and run **Install.cmd**. A standalone EXE installer was not rebuilt for 1.5.1; the earlier 1.5.0 EXE is a historical download.
3. Choose an installation directory and browse to your MSR PAL V1.009 CHD.
4. Setup checks the image and copies it into the installation as **rom/MSR.chd**. Your source file is not moved or changed.
5. Start **Start-MSR.cmd**, select your graphics settings, and choose **Save and play**.

Supported CHD SHA-256: 6a2fd8a386029314236a6407a674a1f886b832458d93de2b3bd62177a7217173. Other regions, revisions and differently recompressed CHDs are not accepted by this setup.

Windows 10/11 x64 and Vulkan 1.1-capable graphics drivers are required. Hardware testing used an AMD Radeon RX 7900 XT.

For RecompLauncher, download **MSR-HD-1.5.1-Windows-x64.zip** instead and follow [Easy Setup](docs/RECOMPLAUNCHER.md). The portable build accepts a supported PAL V1.009 CHD or a complete GDI with its companion tracks; keep your own disc image available for every run. Do not select the NO-ROM setup ZIP as a launcher build.

## New in 1.5.1

HD vehicle PNGs are prepared in a bounded CPU cache before gameplay. Static car
textures can be selected without first decoding their native-resolution source;
GPU uploads are paced and share a 32 MiB LRU cache. This moves much of the
texture preparation out of car selection. In the earlier 4K/60 maximum-quality check, races ran smoothly with brief music interruptions during car changes. After the 1.5.1 audio-buffer adjustment, the player reported smooth music during repeated car changes and races on the tested settings. Other hardware and long-duration audio performance remain unverified. The local stress benchmarks ran muted and unthrottled, and recorded
rare long frame-time outliers. See the [release notes](docs/RELEASE-1.5.1.md).

## New in 1.4.0

Stable world-texture filtering, spatial edge smoothing and adjustable sharpening
are now available in the **Image quality** tab. The **Original**, **Balanced** and
**Quality** profiles set the effects to sensible starting values. Existing profiles
are preserved. [Release notes](docs/RELEASE-1.4.0.md) describe tests and limits. Online
RetroAchievements/Recomp Achievements and native 60/120 FPS are not enabled.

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

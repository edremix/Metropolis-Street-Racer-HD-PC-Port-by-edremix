# Changelog

## 1.5.1 - 2026-12-17

- Reduce music interruptions and crackle during car changes and heavy rendering by tuning audio queue buffering for the HD vehicle pack.
- Keep additional audio queue telemetry for diagnosing future underruns.
- Player-confirmed: music now plays smoothly after repeated car changes and during races with the chosen graphics settings.
- Retain the 1.5.0 asynchronous HD vehicle preload and renderer upload optimizations.

## 1.5.0 - 2026-12-15

- Preload the HD vehicle pack into a bounded CPU cache before gameplay, moving PNG reads and decoding out of car selection.
- Match static vehicle art before decoding native VRAM images. Upload visible HD vehicle textures gradually with a 4 MiB per-frame budget and a 32 MiB GPU LRU cache.
- Reuse paint-resampling coordinates and account for static versus colour-variant memory costs more accurately.
- Preserve the tested 4K/60 presentation, ultrawide options, renderer quality controls, rewind, controller setup, cheats and original game timing.
- Player check: 4K/60 with maximum graphics runs smoothly during races. A short background-music interruption remains while switching cars; race audio and driving were reported clean.
- Local scripted checks completed 18,000 race frames and a 12,000-frame vehicle/menu route without crashes or vehicle texture load failures. These renderer benchmarks were unthrottled and muted; their isolated long frame-time outliers do not establish that all real-time hitches are eliminated.

## 1.4.0 - 2026-12-14

- Add optional stable world-texture filtering with complete mip tails, opacity-aware replacement mips and correct filtering of odd image dimensions. Preserve HD menu sampling.
- Add optional spatial edge AA and bounded local-contrast sharpening in Vulkan presentation; bypass the separate HUD overlay.
- Add an English Image quality launcher tab and native settings/CLI options. Original keeps all effects off; Balanced and Quality enable mild enhancements.
- Add game-data-free CPU/GPU image tests. See docs/RENDERER-QUALITY-PREVIEW.md for limits and local verification scope.

## 1.3.0 - 2026-12-12

- Move Windows controller setup into a readable launcher tab with live input capture, persistent device selection, family labels and primary binding editing. Disable the old F1 overlay for Windows-launcher starts; constrain its fallback size for direct starts.
- Fix player-one selection when another physical or virtual gamepad is enumerated first.

- Bundle HD art without extracted original reference images, using vehicle format
  2 and a colour basis derived from the HD art. Legacy packs remain supported;
  some fine colour/detail values differ from their old reference-based result.
- Add controller-family host binding labels from RECOMPLAUNCHER_PAD or SDL device
  detection without changing input mappings. Original Dreamcast artwork is retained.
- Add standalone portable.txt mode, a CHD/GDI picker and English graphics starter.
  Managed launcher paths and explicit native path overrides take precedence.
- Seed fresh MSR profiles with Original 640x480 / 4:3 materials and timing, and
  write commented native settings. Existing explicitly saved choices are preserved.
- Publish updated ROM-free EXE/script installers and a portable HD package; keep the with-ROM installer local.

## 1.2.0 — 2026-12-11

- Confirm regional profile and menu/driving-state observations using copied VMUs,
  private RAM captures and 12 inspected screenshots. Add opt-in bounded numeric
  state traces. These diagnostics do not enable online achievements or certify
  any complete PAL achievement requirement.
- Publish separate ROM-free HD setup and RecompLauncher portable packages.
- Harden native process waiting and streamed log capture in the HD starter;
  release the nonmodal smoke-test UI context before waiting for native exit.

- Replace the failing Windows PowerShell credential cmdlet with a masked local
  sign-in dialog; verify real MSR rule export and inventory the original 76-rule
  set separately from service warnings. Online PAL achievements remain unverified.

- Add offline PAL achievement compatibility tools, measured CHD/GDI fingerprints,
  bounded Dreamcast RAM-rule observation and a read-only local rule exporter.
  Online RetroAchievements support remains pending PAL set validation/registration.

- Add RecompLauncher direct-disc setup, launcher graphics/audio/input settings and
  portable Windows-x64 packaging without game files or extracted reference textures.
- Under RecompLauncher, saves, settings, bindings, cache and logs now live under
  `RECOMPLAUNCHER_DATA` (`recompdata`). Existing standalone paths are unchanged;
  old data is not automatically migrated. Restore an existing backup explicitly.
- Follow Desktop/Big Picture window mode and retain the last three managed run logs.

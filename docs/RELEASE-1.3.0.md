# MSR HD 1.3.0 - HD packs, portable mode and controller setup

MSR - Metropolis Street Racer HD Dreamcast PC-Port by edremix

## Downloads

- **MSR-HD-1.3.0-NO-ROM-Setup.exe**: English Windows installer. Choose the installation
  folder and your own supported PAL V1.009 CHD. The image is checked and copied into
  the installation. Existing settings, bindings and saves are preserved.
- **MSR-HD-1.3.0-NO-ROM-Setup.zip**: transparent script-based installation alternative.
  Extract everything and run **Install.cmd**. The same supported CHD is required.
- **MSR-HD-1.3.0-Windows-x64.zip**: standalone portable and RecompLauncher package.
  For standalone use, run **Start-Portable.cmd** and select your own CHD/GDI.
  For RecompLauncher, add the extracted folder as a local build and use Easy Setup.
- **MSR-HD-1.3.0-Source.zip**: cleaned source snapshot and third-party notices.

All public packages exclude ROMs, extracted original executable BINs, original
reference-image directories, personal saves, credentials and downloaded rules.
Only ROM-free downloads are published. The with-ROM installer remains local.

## New in 1.3.0

- Bundle 1,232 HD PNGs: 1,093 vehicle identities, 132 menu replacements and seven
  world materials. Vehicle format 2 needs no separately extracted original
  reference images; native paint colours remain dynamic. Some fine colour/detail
  values differ from the legacy reference-based conversion.
- Move Windows controller setup into the launcher's **Controllers** tab: readable
  table, keyboard/gamepad rebinding, live input recording, explicit player-one
  device selection, Xbox/PlayStation/Switch names, dead zone and digital-trigger ramp.
- Fix player-one input when another physical or virtual controller is enumerated
  first. Automatic mode uses the first deliberate button press; explicit device
  selection is remembered by GUID. Hot-plug keeps the selected pad where possible.
- Disable the old F1/Select binding overlay for Windows-launcher starts, avoiding
  its oversized ultrawide layout and game-frame readback. Direct/RecompLauncher
  starts retain a compact fallback constrained by screen height as well as width.
- Add standalone portable mode: settings, cards, bindings, cache and logs stay in
  the local **data** folder and can move with the game. Managed launcher paths
  and explicit native path overrides take precedence.
- Fresh profiles start with **Original**: 640x480, 4:3 and native materials.
  Select Balanced/Quality or HD textures to enable enhancements. Existing profiles
  are preserved. Native settings.ini now includes English per-key comments.
- Retain visible rewind, ultrawide, GPU selection, filtering, supersampling, HD art
  and the original cheat options with their separate cheat save.

## Validation and limits

Release builds, virtual input recording and family-label tests, preferred-device
routing, hot-plug/disconnect, settings round-trips and archive checks pass. The
Windows setup UI detects the local Xbox Series X and Xbox 360 devices. Native and
Windows-launcher startup, custom-folder installation, upgrades preserving data,
and RecompLauncher CHD/GDI integration are checked for this release.

Physical PlayStation/Switch play has not been tested. The game's own Dreamcast
button artwork remains original. Racing still renders about 30 native FPS;
60/120 native FPS and unlocked-speed normal-tempo play are not claimed. Online
RetroAchievements and Recomp Achievements remain disabled pending PAL validation.
Windows x64 with Vulkan 1.1 is required; other platforms are not certified.

See INSTALLATION-NO-ROM.md and SETUP.md. Package SHA-256 hashes are in SHA256SUMS.txt.

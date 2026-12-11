# MSR HD 1.2.0 — RecompLauncher support

MSR - Metropolis Street Racer HD Dreamcast PC-Port by edremix

## Downloads

- **MSR-HD-1.2.0-NO-ROM-Setup.zip**: existing English graphics starter and HD
  vehicle/menu/world packs. Extract everything and run **Install.cmd**. Select an
  installation folder and your own supported PAL V1.009 CHD. Setup verifies and
  copies your image; existing data files are preserved.
- **MSR-HD-1.2.0-Windows-x64.zip**: portable RecompLauncher build. Extract and add
  the folder as a local build, then select your own PAL V1.009 CHD or GDI in Easy
  Setup. This reads the image in place and omits extracted/reference HD art packs.
- **MSR-HD-1.2.0-Source.zip**: curated source snapshot, including SDK provenance
  and third-party licenses. No disc image or generated original game binary.

All public packages exclude ROMs, extracted original executable BINs, personal
VMUs, raw RAM captures, account details and downloaded achievement rules.

## Changes

- RecompLauncher settings for resolution, ultrawide, fullscreen, filtering,
  supersampling, rewind, audio and input; direct CHD/GDI startup without a second
  graphics dialog.
- Managed settings, VMU, bindings, cache, rotating logs, captures and mod folders
  under `RECOMPLAUNCHER_DATA`. Desktop/Big Picture window-mode integration and
  save-backup declarations. Standalone defaults remain available; old data is not
  automatically migrated into the managed folder.
- Offline PAL achievement investigation: authentic disc fingerprinting, bounded
  original-rule observation, corrected local sign-in/export helper, numeric state
  traces and private opt-in RAM diagnostics. Controlled profile comparisons and
  twelve inspected screenshots establish several regional fields.
- Existing visible rewind, HD art, 16:9/21:9/32:9, graphics profiles, GPU selection
  and original cheat options are retained in the HD setup edition.
- Harden native process waiting and streamed log capture in the Windows graphics
  starter, including clean completion of its automated graphics-menu smoke test.

## Achievement status

**This is not an online achievement release.** Neither RetroAchievements unlocks
nor Recomp Achievements are enabled. The original MSR set currently supports USA
Rev A; this port uses PAL V1.009. No complete achievement requirement is certified
as PAL-compatible. Set validation, regional registration and online UI/state work
remain outstanding. The optional exporter authenticates only to download rules
locally; it does not enable game sign-in or submit unlocks. Offline tools:
Powered by RetroAchievements (<https://retroachievements.org>).

## Validation and limits

Native offline rule/scanner tests and the live observer comparison pass, including
zero invalid reads and unchanged baseline guest execution. Three separate copied-
card menu/driving runs completed; twelve screenshots were matched to stable guest-
frame trace intervals. Original-set startup observation covered 7,653 loaded-PAL
frames with zero invalid reads and no gameplay achievement hits.

The release packages are checked for allowed contents and executable hashes, then
tested with native startup, RecompLauncher integration and a custom-folder HD
installation. Windows x64 only; Linux/macOS, Proton/Steam Deck and a clean-machine
full game rebuild are not claimed. Catalog registration is separate from this
release. See [launcher setup](RECOMPLAUNCHER.md), [rewind limits](REWIND.md) and
[PAL compatibility evidence](PAL-ORIGINAL-RULES-AUDIT.md).

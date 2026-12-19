# MSR HD 1.5.1 — audio stability update

**MSR - Metropolis Street Racer HD Dreamcast PC-Port by edremix**

## What's new

- Tuned audio buffering to reduce music interruptions and crackle while changing cars and rendering HD vehicle textures.
- Preserved asynchronous vehicle texture preloading and gradual GPU uploads from 1.5.0, which reduce car-selection stalls.
- Added minimum audio queue telemetry to help diagnose future sound issues.

The player confirmed that music now plays smoothly after repeated car changes and during races with the selected graphics settings. The change does not add native 60/120 FPS simulation; the original game timing remains in place.

## Downloads

- `MSR-HD-1.5.1-NO-ROM-Setup.zip` — script-based Windows installer. Extract the archive and run `Install.cmd`.
- `MSR-HD-1.5.1-Windows-x64.zip` — portable/RecompLauncher package. Run `Start-Portable.cmd` and select your own game image.
- `MSR-HD-1.5.1-Source.zip` — matching technical source and license notices.

The public downloads contain no ROM/CHD/GDI/ISO, extracted original executable BINs, personal memory cards, private achievement rules or extracted original reference images. Only ROM-free packages are published.

This release provides the script-based installer and portable package. The standalone EXE installer was not rebuilt for this release.

## Validation and limits

The player tested repeated car changes and races after the audio-buffer adjustment and confirmed the interruptions and crackle were resolved. Automated renderer smoke checks cover startup and rendering, but do not evaluate sound. Other hardware and clean-machine installations have not been independently tested.

See [setup](SETUP.md), [installation](INSTALLATION-NO-ROM.md) and [renderer notes](RENDERER-QUALITY-PREVIEW.md). The with-ROM edition is kept local and is not included in this release.

# MSR HD 1.5.0 — vehicle texture loading improvements

**MSR - Metropolis Street Racer HD Dreamcast PC-Port by edremix**

## Downloads

- `MSR-HD-1.5.0-NO-ROM-Setup.exe` — interactive Windows installer. Choose the destination and your own supported PAL V1.009 CHD.
- `MSR-HD-1.5.0-NO-ROM-Setup.zip` — script-based installer. Extract the full archive and run `Install.cmd`.
- `MSR-HD-1.5.0-Windows-x64.zip` — portable/RecompLauncher package. Run `Start-Portable.cmd` and choose your own game image.
- `MSR-HD-1.5.0-Source.zip` — matching technical source and license notices.

The public release contains no CHD/GDI/ISO, extracted original executable BINs,
personal memory cards, private achievement rules or extracted original reference
images. Only the ROM-free packages are published.

## Vehicle-loading changes

- Preload the HD vehicle materials into a bounded CPU cache before gameplay.
- Resolve static HD replacements before decoding the matching native VRAM image.
- Upload visible static car materials gradually, limited to 4 MiB per frame and
  32 MiB total GPU residency. Least-recently-used entries are retired at safe
  frame boundaries.
- Keep native colour handling for dynamic paint variants and reuse the per-axis
  resampling map during colour conversion.

The current pack preloaded 449 vehicle materials using about 128 MiB of CPU
cache and added roughly one second to startup in the local run. A newly visible
static texture can appear at native resolution briefly while its HD upload is
prepared.

## Validation and known limits

Local renderer checks completed 18,000 race frames and a 12,000-frame vehicle/menu
route without a crash or vehicle-texture load failure. The race run had a
11.88 ms host-frame p99 and a 261.8 ms maximum outlier; the vehicle/menu run had
a 14.49 ms p99 and a 356.7 ms maximum outlier. Both used unthrottled presentation
and disabled audio, so these numbers do not promise every frame stays within a
real-time budget or evaluate sound buffering.

The player confirmed smooth 4K/60 races at maximum graphics. A brief background
music interruption remains when changing cars; the music resumes and the player
reported no race problems. This audio transition has not been measured in the
muted renderer tests.

Renderer quality options, rewind, ultrawide, controller setup, cheats, original
game timing, and the original PAL game image requirement are unchanged. FSR/DLSS
and native higher simulation frame rates are not added.

See [setup](SETUP.md), [installation](INSTALLATION-NO-ROM.md), and
[renderer notes](RENDERER-QUALITY-PREVIEW.md). The with-ROM installer is kept
locally and is not included in the public downloads.

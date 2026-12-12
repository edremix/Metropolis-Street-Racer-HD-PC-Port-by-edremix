# Portable and HD improvements - release 1.3.0

These changes are included in release 1.3.0. Older 1.2.0 downloads are unchanged.
No disc image is included.

## HD materials without original reference images

The preview includes 1,093 vehicle identities, 132 menu replacements and seven world
materials. Its vehicle format 2 ships HD restoration artwork, hashes/dimensions and
licenses only. It does not ship an `originals` directory or generate extracted
reference images at first start. Static replacements load their HD image directly;
native paint variants use a downsampled colour basis derived from the HD image in
memory and the game's currently decoded native colour values.

This changes some fine colour/detail values versus the old reference-based method;
it is not a byte-identical material conversion. A neutral-paint comparison across
all 271 dynamic identities measures 36.22 dB aggregate PSNR against the canonical
HD art, with larger differences at some individual high-contrast edges. Synthetic
tests verify that a different native paint colour survives and that no original
image file is needed. Real-car screenshots and replacement/load-failure counters
are checked separately. Legacy packs remain supported with their original method.

`tools/Prepare-ReferenceFreeHD.ps1` produces the format-2 distribution from a local
curated HD-art base. Never merely remove `originals` from a legacy pack: the format
marker and updated runtime are required. The artwork's original attribution remains.

## Controller setup in the Windows launcher

Open **Start-Portable.cmd**, then choose the **Controllers** tab. Select your
Xbox/PlayStation/Switch pad explicitly, or keep Automatic so the first button
selects player one. Device selection is remembered by SDL GUID. Identical models
may share a GUID; Automatic remains available. The list refreshes on hot-plug.

The table edits primary keyboard and gamepad bindings for all 15 Dreamcast controls.
Select a cell and use **Record input**, or choose a controller input from the
list. Release the controls before recording; Escape cancels. Keyboard key names
can also be typed directly. Xbox, PlayStation and Nintendo Switch labels are
positional and can be selected explicitly or detected automatically. Stick/trigger dead zone is
labelled **Dead zone**; **Smooth keyboard triggers** controls digital-trigger ramping.
**Restore defaults** restores primary slots; alternate/custom file entries are
preserved. **Save and play** applies changes to local `data/bindings.ini`.

A small native SDL helper reads controller state only while setup is open and
exits before the game starts. It does not read game memory or the ROM. Opening
this setup requires no game framebuffer copy and is independent of 32:9/SSAA.
When started through this Windows launcher, the old F1/Select binding overlay is
disabled. Direct/RecompLauncher executable starts retain a height-limited compact
fallback. RecompLauncher's `RECOMPLAUNCHER_PAD` hints remain supported.

The original game's Dreamcast-button artwork remains original. Physical Xbox
Series X and Xbox 360 devices were detected locally. Virtual SDL tests exercise
button recording and device selection; physical PlayStation/Switch play has not
been tested.

## Standalone portable mode

Keep `portable.txt` beside the executable and use **Start-Portable.cmd**. On the
first run choose your own PAL V1.009 CHD or GDI. A GDI needs its track files. Your
image stays where it is; only its path is remembered. The English graphics starter
then opens. Settings, cards, bindings, caches, captures and logs use the local
`data` folder. Move that whole game folder to move those files with it.

RecompLauncher still starts the executable directly and takes precedence through
`RECOMPLAUNCHER_DATA`. Explicit native `--settings`, `--vmu` and `--bindings` paths
remain overrides. Removing the marker restores normal standalone user-directory
defaults for direct executable launches; it never migrates or deletes old data.
The portable starter intentionally keeps its own graphics settings beside it.

## Original first-start preset and annotated settings

Fresh profiles use console materials, 640x480 / 4:3, ordinary filtering, no
supersampling or interpolation, and original audio clipping. MSR racing still
renders about 30 native FPS. This is a presentation preset, not cycle-perfect
console emulation. Choose HD textures in RecompLauncher or Balanced/Quality in the
standalone graphics starter to enable enhancements. Resolution and filtering remain
separate launcher choices. Existing explicitly saved settings are preserved.

Native `settings.ini` is written on the first successful run and includes per-key
English explanations. Known values have specific comments, unknown custom values
are retained with a generic explanation. The graphics starter's `graphics.json`
remains its separate UI-generated configuration; JSON itself has no comments.

Online RetroAchievements and Recomp Achievements are still disabled. Native higher
frame rates, catalog submission and new public releases are outside this preview.

### Controller selection correction (2026-12-12)
When multiple physical or virtual gamepads are present, the first deliberate gamepad button press now selects player one. Subsequent presses preserve multiplayer assignments. Hot-plug preserves the selected device while connected; disconnect allows another pad to claim player one. Controller enumeration and initialization failures are logged. Regression test with virtual pads passed, including idle-first/active-second, stable multiplayer routing, hot-plug and removal. The local machine enumerated Xbox 360 Controller before Xbox Series X Controller, consistent with the reported player-one failure. Physical Bluetooth play still needs user verification.

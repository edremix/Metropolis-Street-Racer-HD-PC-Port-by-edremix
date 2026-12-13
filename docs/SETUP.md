# MSR HD 1.4.0 — Setup and rewind

MSR - Metropolis Street Racer HD Dreamcast PC-Port by edremix

Open **Start-MSR.cmd**, select graphics settings, then **Save and play**. The
launcher supports GPU selection, 4:3/16:9/21:9/32:9, high resolutions, AF16,
optional 4× supersampling and HD world/menu/vehicle packs. Fresh profiles use Original 640x480 / 4:3, automatic GPU, native materials and
rewind disabled. Balanced/Quality enable HD enhancements; enable rewind under Gameplay. Existing
profiles are preserved; enable rewind under Gameplay when upgrading an older
profile that did not have this option.

## Rewind controls

Hold **Backspace**, or press and hold the **right stick button**, to watch recorded
game pictures backwards. Release to continue. At the oldest available picture,
the preview stops moving until release. Enable or disable this under **Gameplay**.
History is limited by time and memory, up to 15 seconds. Memory-card writes and
storage/media or controller-topology changes clear history.

Pictures stay on the GPU as full-colour images, with adaptive resolution up to
2560 pixels wide. This replaces the earlier 640-pixel preview and CPU copies that
slowed high-resolution supersampled play and audio. It is not a native 5K video.
The last preview stays visible until a complete restored game frame is ready.

Optional precise re-entry replays recorded inputs to the chosen picture. If its
verification fails, the saved checkpoint is restored instead of terminating the
game. Precise refinement then stays disabled until restarting; visible rewind
continues, with entry roughly up to a quarter second earlier. Refinement remains
experimental and cannot guarantee identical replay in every mode or input sequence.

Repeated rewinds, rewind to the oldest state, several camera perspectives,
improved sound/tempo and picture quality have been confirmed by the player.
Automated testing includes three rewinds and deliberately injected recovery.

## Other controls and data

Open the Windows launcher's **Controllers** tab before starting the game. Choose
**Xbox Series X Controller** (or your device), or use Automatic: the first deliberate
button press selects player one. Device selection is remembered by SDL GUID.
Choose Automatic/Xbox/PlayStation/Nintendo Switch button names. These are positional;
the game's original Dreamcast-button artwork is unchanged.

The table contains all primary gamepad and keyboard bindings. Select a controller
cell and choose its input, or click **Record input**, release controls and press a
button/move a stick. Select a keyboard cell to record/type a key. Escape cancels
recording. The table scrolls to the remaining controls. Dead zone and keyboard
trigger smoothing are editable. Restore defaults resets primary slots; alternate
bindings are retained. **Save and play** saves changes.

F1/Select no longer opens the old binding overlay when started through the Windows
launcher. Direct/RecompLauncher starts retain a compact fallback. Default keyboard
controls use arrows, Z/X/A/S, Return and Q/W. Alt+Enter toggles fullscreen. The launcher retains the original
cheat options and their separate cheat memory card.

Settings, bindings and memory cards are under `data`. Frame interpolation is disabled to avoid original-menu flicker. This setting
does not turn the approximately 30-FPS game into native 60 FPS.
The release is tested on the owner's game and an RX 7900 XT; performance on other
hardware and in all modes is not guaranteed. If a problem occurs, preserve
`data/logs/run.log`, `data/last-run.log` and `data/last-run-errors.log` before launching again.

Both local installers contain this setup guide. Only the ROM-free distribution
and cleaned source are published to GitHub. See `RELEASE-NOTES.md` and the source
documentation for validation details and build limitations.

## Portable and managed data

Start-Portable.cmd remembers the external disc path in data/disc-path.txt and keeps
standalone files beside the executable (portable.txt opts in). Move the whole
folder to retain them. RecompLauncher uses its managed recompdata root instead.
Existing data is never automatically moved between those two roots. Native
settings.ini includes English comments; graphics.json stores Windows-launcher
choices and remains valid JSON. Back up the entire data folder before upgrading.

## Image quality

Open **Image quality** in the launcher to toggle stable texture filtering and spatial edge smoothing, and select Off, Low or Moderate image sharpening. Original disables these options; Balanced and Quality enable mild settings. Spatial AA automatically skips images downsampled from a higher resolution. See RENDERER-QUALITY-PREVIEW.md for details.

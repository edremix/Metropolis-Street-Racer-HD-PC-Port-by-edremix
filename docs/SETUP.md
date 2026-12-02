# MSR HD 1.1.0 — Setup and rewind

MSR - Metropolis Street Racer HD Dreamcast PC-Port by edremix

Open **Start-MSR.cmd**, select graphics settings, then **Save and play**. The
launcher supports GPU selection, 4:3/16:9/21:9/32:9, high resolutions, AF16,
optional 4× supersampling and HD world/menu/vehicle packs. Defaults are 1080p,
automatic GPU, HD packs and rewind enabled, with supersampling off. Existing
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

F1 opens controller bindings. Default keyboard controls use arrows, Z/X/A/S,
Return and Q/W. Alt+Enter toggles fullscreen. The launcher retains the original
cheat options and their separate cheat memory card.

Settings, bindings and memory cards are under `data`. Original menu flicker from
automatic geometry interpolation is avoided by fixed 60 FPS game rendering.
The release is tested on the owner's game and an RX 7900 XT; performance on other
hardware and in all modes is not guaranteed. If a problem occurs, preserve
`data/last-run.log` and `data/last-run-errors.log` before launching again.

Both local installers contain this setup guide. Only the ROM-free distribution
and cleaned source are published to GitHub. See `RELEASE-NOTES.md` and the source
documentation for validation details and build limitations.

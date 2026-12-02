# Rewind in 1.1.0

Open the English graphics launcher and enable **Gameplay → Enable rewind**.
Hold **Backspace** or the **right stick button** to watch recorded pictures
backwards; release to continue. The oldest available picture remains visible
until release. History is limited by time and memory, up to 15 seconds, and resets
when storage/media or controller topology changes.

Rewind pictures stay on the GPU as full-colour images, with adaptive resolution
up to 2560 pixels wide. This avoids the synchronous CPU framebuffer copies that
made high-resolution supersampled play and audio slow in early prototypes.
The preview budget is one eighth of device-local graphics memory, clamped to
64 MiB–2 GiB; available duration and quality depend on the card and resolution.
CPU/device checkpoints use a separate 256 MiB retained-history budget, plus one
transient capture/compression job. The preview is not a native 5K video recording.

Snapshots retain modeled CPU, memory, graphics, audio, disc-command, DMA, controller
bus and clock state. Memory-card files are not rolled back. Current physical input
takes over when play resumes. The last preview remains visible until a complete
restored display target is ready, avoiding the earlier corrupted transition frame.

Precise re-entry attempts to replay recorded inputs from the nearest checkpoint
to the selected picture. If verification fails, the checkpoint is restored again
and refinement is disabled until restarting the game. Visible rewind remains
available; entry can then be roughly a quarter second earlier. Refinement is still
experimental and is not guaranteed deterministic in every mode or input sequence.

The player confirmed repeated rewinds, rewind to the oldest available state,
several camera perspectives, restored sound/tempo and improved preview quality.
Automated testing includes three consecutive rewinds, deliberate recovery on the
second and successful continued play after the third, in 32:9 with audio.

At 5120×1440 with 2× supersampling per axis, the same 30.036-second scripted
sequence took 46.29 host seconds before GPU preview and 21.18 afterward. The
longer paced route had a median 16.58 ms frame time, zero dropped audio blocks and
three underruns across a run including rewind queue resets. These measurements
are specific to the tested RX 7900 XT and do not guarantee every scene's speed.

The original menu interpolation flicker is avoided by fixed 60 FPS game rendering.
No automatic geometry interpolation is required for rewind recording.

Native regression sources are in `tests/rewind`; recorded verification results
are in `docs/rewind-tests`. See `BUILD.md` for source-build limitations.

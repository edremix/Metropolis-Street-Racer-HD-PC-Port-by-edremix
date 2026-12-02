# MSR HD PC-Port 1.1.0 — Rewind update

MSR - Metropolis Street Racer HD Dreamcast PC-Port by edremix

## Changes

- Visible reverse playback while holding Backspace or the right stick button,
  with an enable/disable switch in the English launcher's Gameplay tab.
- Bounded device checkpoints and GPU picture history, with storage/media-change
  invalidation and current-input takeover after release.
- Full-colour GPU previews up to 2560 pixels wide. Removing CPU framebuffer
  readback fixes the major high-resolution slowdown affecting driving and sound.
- Complete-frame handover after release prevents the former transient corrupted
  image. Menu interpolation flicker is disabled by the fixed 60 FPS setting.
- Safe checkpoint recovery replaces the former second-rewind verification abort.
  Optional precise refinement falls back if its state check does not match.
- Existing HD vehicle/menu/world assets, ultrawide support, graphics profiles,
  GPU selection and original cheat options are retained.

## Public downloads

Download `MSR-HD-1.1.0-NO-ROM-Setup.zip`, extract it completely and open `Install.cmd`.
Choose an installation folder and supply your own supported PAL V1.009 CHD. The
installer verifies and integrates the selected image. No ROM, extracted original
game BIN, personal save or owner-specific runtime settings are distributed here.

`MSR-HD-1.1.0-Source.zip` contains the cleaned source snapshot. English installation
and setup guides and SHA-256 checksums accompany the release. The no-ROM setup
uses the existing transparent ZIP/PowerShell format.

## Known limits

Rewind length and preview quality depend on memory. Storage/media changes clear
history. Precise replay is not deterministic in every situation; the fallback can
enter roughly a quarter second earlier. The picture history is not native 5K.
The runtime has been tested on the owner's game and RX 7900 XT; broader hardware
and game-mode coverage is still limited. Clean-machine full game builds are not
claimed as verified. See `docs/REWIND.md` and `BUILD.md` for detail.

The 1.0 release remains available. Public GitHub assets contain only the no-ROM
edition; no ROM-inclusive installer is uploaded.

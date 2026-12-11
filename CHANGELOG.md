# Changelog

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

# Installation — MSR HD 1.2.0, without ROM

MSR - Metropolis Street Racer HD Dreamcast PC-Port by edremix

Extract the entire `MSR-HD-1.2.0-NO-ROM-Setup.zip`, including its payload folder.
Open **Install.cmd**, choose an installation folder and select your own supported
MSR European PAL V1.009 CHD. The installer verifies the image and copies it into
the installation as `rom/MSR.chd`; your original file is not moved or changed.

The default installation folder is `%LOCALAPPDATA%\Programs\MSR-HD`. An existing
installation's data files are preserved. Choose another folder to keep 1.0 and
1.2 side by side. No administrator privileges are required. Setup can create an
MSR HD desktop shortcut; `Start-MSR.cmd` also opens the English graphics launcher.

Supported CHD SHA-256:
`6a2fd8a386029314236a6407a674a1f886b832458d93de2b3bd62177a7217173`.
Other regions, revisions or recompressed CHDs may fail verification. No game ROM,
extracted original executable BIN or personal save is included in this archive.

On first launch, set the original game's local time and time zone. See `SETUP.md`
for graphics, controls and rewind. The no-ROM setup uses readable PowerShell
scripts in the existing transparent ZIP format. It changes no security settings.

For RecompLauncher, use `MSR-HD-1.2.0-Windows-x64.zip` instead. Extract it and add
the folder containing `recomplauncher.json` as a local build. Its Easy Setup reads
your own supported CHD or GDI in place; keep the image and any GDI tracks available.
That smaller package excludes the optional HD/reference art packs. Online
achievements are not enabled in either package.

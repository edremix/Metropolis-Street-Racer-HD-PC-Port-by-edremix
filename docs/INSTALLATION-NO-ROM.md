# Installation - MSR HD 1.4.0, without ROM

MSR - Metropolis Street Racer HD Dreamcast PC-Port by edremix

Run **MSR-HD-1.4.0-NO-ROM-Setup.exe**, choose an installation folder and select
an MSR European PAL V1.009 CHD. Alternatively extract the complete
**MSR-HD-1.4.0-NO-ROM-Setup.zip** and run **Install.cmd**. Setup verifies and copies
your image into **rom/MSR.chd**; your source image is not moved or changed.

The default folder is %LOCALAPPDATA%\Programs\MSR-HD. You can change it on the
folder-selection page. No administrator privileges are required. Installing over
an existing MSR HD folder preserves existing data files, including saves, controller
bindings and graphics choices. Close the game before updating. You may instead
select a different folder to keep versions side by side.

Start **Start-MSR.cmd**. Fresh profiles use Original 640x480 / 4:3; select Balanced
or Quality to enable HD enhancements. Open **Controllers** to select your gamepad,
edit bindings or record a button. Click **Save and play**. On the first game launch,
set the original game's local time and time zone. See SETUP.md for rewind and data.

Supported CHD SHA-256:
6a2fd8a386029314236a6407a674a1f886b832458d93de2b3bd62177a7217173
Other regions, revisions or recompressed CHDs are not accepted by these installers.
No ROM, original executable extraction or personal save is in the public package.

For portable/RecompLauncher use **MSR-HD-1.4.0-Windows-x64.zip** instead. Extract it
and run **Start-Portable.cmd**, or add its folder as a local RecompLauncher build.
Choose your own PAL CHD/GDI; the image stays external and must remain available.
Keep GDI tracks beside the sheet in their original relative locations.
The portable package now includes the reference-free HD packs. No BIOS is required.

The EXE installer includes an uninstaller. User data and the supplied disc image
are retained when uninstalling. The script-based installer only copies files and
optionally creates a shortcut; it does not register a Windows uninstaller.

# MSR HD 1.4.0 - renderer quality options

MSR - Metropolis Street Racer HD Dreamcast PC-Port by edremix

## Downloads

- **MSR-HD-1.4.0-NO-ROM-Setup.exe**: Windows installer. Choose a folder and your
  own supported MSR European PAL V1.009 CHD. The installer checks and copies it.
- **MSR-HD-1.4.0-NO-ROM-Setup.zip**: script-based installer. Extract all files and
  run **Install.cmd**.
- **MSR-HD-1.4.0-Windows-x64.zip**: portable and RecompLauncher package. Run
  **Start-Portable.cmd** and select your own CHD/GDI for standalone use.
- **MSR-HD-1.4.0-Source.zip**: cleaned source and notices.

No public package contains a ROM, extracted original executable, personal saves,
private achievement rules, logs, or extracted original reference images.

## Renderer improvements

- **Stable texture filtering** completes missing mip levels on native repeating
  world textures and preserves authored levels. HD world and vehicle mipmaps use
  exact coverage for odd dimensions and account for transparent edges.
- **Spatial edge anti-aliasing** and **Low/Moderate sharpening** can each be
  adjusted in the Windows launcher's **Image quality** tab.
- **Balanced** and **Quality** enable the new mild settings. **Original** disables
  them. Edge smoothing skips images already being reduced from a higher resolution,
  retaining the existing menu text and supersampling resolve.
- Existing settings files retain their previous appearance until the user selects
  the new settings. The changes do not alter game simulation, audio or native frame
  rate. These are Vulkan renderer options, without ray tracing or vendor-specific
  upscaling.

## Validation and limits

The off mode produced images identical to 1.3.0 in the comparison run. Fixed-clock
game cycles and captured audio were identical with the new options enabled. Tests
on an AMD Radeon RX 7900 XT cover the real Vulkan effects and 32:9 rewind with
supersampling. A short same-route sample measured no slowdown with effects enabled;
GPU utilization and long-duration frame-time distribution were not measured.

Windows x64 and a Vulkan 1.1-capable driver are required. Supply your own supported
game image. See **INSTALLATION-NO-ROM.md**, **SETUP.md** and
**RENDERER-QUALITY-PREVIEW.md** for setup, options and verification details.

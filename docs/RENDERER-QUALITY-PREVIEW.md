# Renderer quality and vehicle-loading notes

This document covers the Vulkan image options introduced in 1.4.0 and the vehicle
texture-loading improvements in 1.5.0. The changes keep the original game
simulation, audio, input and save formats. They do not depend on Unreal Engine or
RTX Remix.

The Windows graphics launcher has an **Image quality** tab:

| Option | Effect | Tradeoff |
|---|---|---|
| Stable texture filtering | Completes native repeating-world mip chains, uses smooth mip blending and removes negative world/vehicle LOD bias. Replacement-art mip generation uses exact coverage for odd dimensions and opacity-weighted RGB. | Some distant texture detail becomes softer. Initial texture uploads do more CPU work and consume additional mip memory. |
| Spatial edge anti-aliasing | FXAA-style directional smoothing in the final game-image presentation pass. | Can soften small details; often unnecessary with supersampling. |
| Image sharpening | Low: 0.15; Moderate: 0.30. Adds local contrast with reduced strength on high-contrast edges and clamps output to the local colour range. | Stronger sharpening is not always preferable. |

The separate premultiplied HUD presentation layer bypasses both image effects.
HD menu textures retain their existing sampler and mip behaviour; they are not
forced onto the highest-resolution mip. Authored native world mips are retained,
and only their missing tail is completed. Dynamic render-target textures are not
given generated world mips.

**Original** disables all three options. **Balanced** and **Quality** enable stable
filtering, spatial AA and Low sharpening. Existing JSON files without these keys
keep the effects disabled until selected. Supersampling remains a separate choice.
Spatial AA automatically bypasses images being downsampled to the display.
Both post effects sample resolved pixels and retain the original presentation sampler, preserving
supersampling at text and geometry edges. The native racing frame rate
and game timing are unchanged.

## Vehicle texture loading (1.5.0)

When texture preloading is enabled, the vehicle pack is decoded into a bounded
CPU cache before gameplay. Static vehicle artwork can be matched before the
native VRAM texture is decoded. Visible HD images are uploaded to the GPU only
after they are requested by a rendered frame, with a 4 MiB upload budget per
frame and a 32 MiB least-recently-used cache. Dynamic paint variants retain the
native colour conversion path. This shifts PNG decoding and much of the upload
work away from the vehicle-selection screen; it does not guarantee that every
machine or car change is hitch-free.

Direct launch equivalents:

```text
--stable-filter 1 --post-aa 1 --sharpen 0.15
```

Native INI / RecompLauncher settings equivalents:

```ini
stable_filter = true
post_aa = true
sharpening = 0.15
```

CLI options override the corresponding saved settings for that run. Boolean CLI
values must be 0 or 1. Sharpening must be finite and between 0 and 0.5. All effects
default to off in the native runtime. These are Vulkan shader/sampler features;
no vendor-specific upscaler or ray tracing is used. Physical GPU verification for
this preview is on an AMD Radeon RX 7900 XT; other GPU families were not tested.

## Verification

The standalone image-quality test needs no game data:

```text
cmake --build build --config Release --target dreamcomp_image_quality_tests
build/dreamcomp/Release/dreamcomp_image_quality_tests.exe
build/dreamcomp/Release/dreamcomp_image_quality_tests.exe <fresh-output-directory>
```

Without an output directory it checks CPU mip filtering, including transparent
colours and odd final rows/columns. With a directory it opens a small Vulkan window
and reads back actual GPU output: flat-colour invariance, diagonal edge smoothing,
pixel-identical opaque HUD-overlay bypass, preservation of 2x-per-axis SSAA and
increased low-contrast detail.
It also writes the GPU fixtures as PPM files. These checks do not prove temporal
stability for every game scene or translucent HUD asset.

The local game comparison additionally uses separate copied test cards, a fixed
console clock and scripted inputs. It compares release-baseline/off screenshots,
guest execution and WAV output, then exercises the enabled effects and ultrawide
SSAA with repeated rewind. Actual results and known limitations accompany the
local preview; do not infer performance from concurrent unthrottled test runs.

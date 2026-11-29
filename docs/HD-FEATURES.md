# HD edition: improvements and changes

## Native PC rendering and display options

- Native Windows static recompile with Vulkan rendering; the delivered game build does not use the SH-4 interpreter.
- Graphics-card selection, windowed/fullscreen modes and Alt+Enter switching.
- High-resolution presets for 4:3, 16:9, 21:9 and 32:9. The available list includes 1080p, 1440p, 4K and super-ultrawide resolutions. The highest offered presets are options, not performance guarantees.
- Widescreen field-of-view corrections for the race cameras and the separate showroom camera, with a centered HUD safe area.
- Optional 16x anisotropic filtering for clearer surfaces at oblique angles.
- Optional 4x supersampling anti-aliasing: twice the width and height, then downsampling. This increases GPU workload and memory use significantly.
- Original, Balanced, Quality and Custom profiles, plus individual enhancement switches.

## Vehicle textures: the complete source fleet

- 1,093 replacement texture identities cover all 54 model families in the extracted vehicle archives: 822 static identities and 271 palette-independent VQ identities.
- Vehicle textures are four times the original width and height. This covers body surfaces, lights, wheels, windows and interior material details present in the original UV layouts.
- Native paint colors are carried into the HD body textures so changing the car color still works.
- Transparent masks and UV placement are preserved; unrecognized textures fall back to native rendering.
- The vehicle textures use a bounded demand cache instead of keeping the full fleet decoded at once.

This is texture restoration, not a new set of polygon models or a new lighting engine. Small reconstructed details may differ from the originals. All source model families have automated texture coverage; not every vehicle has been manually driven.

## Menus, manufacturer logos and model names

- 132 menu replacement textures, including smoother font atlases and improved title/background/map images.
- All 57 frontend manufacturer/model wordmark images are included, with original spelling, proportions and placement retained.
- Manufacturer logos and text contours are reconstructed at fourfold or eightfold resolution, depending on the atlas.
- The dashboard background was restored as one coherent image and split back into the original five-tile layout to avoid mismatched seams.
- Improved smooth sampling and edge handling for menu atlases.
- Menu glyph positioning was stabilized to address the jumping/jittering text reported during development. Original animated background and ghost-lettering effects remain.

## License plates

- Dynamic white front plates and yellow rear plates are reconstructed from 64x16 to 512x128.
- The actual plate lettering is retained, with smoother contours, improved plate surfaces, borders and small mounting details.
- The rear-plate correction removes source-image screw fragments and a smeared pixel row that the first HD pass had incorrectly enlarged as lettering.
- Vehicle HD controls both vehicle texture replacements and reconstructed plates.

## Initial time settings and city clocks

- The large digits on the initial Clock Settings screen are replaced at eightfold resolution.
- The shared dial used for San Francisco, London and Tokyo is redrawn from 40x40 to 320x320 with finer rings, 60 tick marks and cardinal numerals.
- Original moving hands, time-zone rules and game-clock calculations remain in control.

## World materials

Seven selected surfaces have HD replacements: two asphalt types, sidewalk slabs, brick, stone wall, a building facade atlas and street signs. These improve selected materials rather than every environment texture in the game.

## Mirror view and rendering corrections

- The Mirror cheat's interior view now retains the main scene and rear-view mirror together instead of showing only the mirror over a black screen.
- Separate rendering contexts, guest color targets and partial mirror passes are preserved correctly.
- Earlier intro/video stride and HUD/menu rendering corrections are included.

## Launcher, controls and original cheats

- English graphics/cheat launcher and English installation/setup documentation.
- World HD, Menu HD, Vehicle HD, AF16 and SSAA can be enabled independently.
- Original PAL CarCheat, Open All and cheat-menu options are exposed; their behavior and availability still follow the original game.
- Cheats use a separate VMU copy, preserving the normal save.
- Keyboard/gamepad support and configurable bindings, with F1 opening the binding interface.
- User-selected original-cover HD icon for the launcher, installer and shortcuts.

## ROM-free distribution

The public package contains no CHD/GDI/ISO image, no extracted original executable BINs and no personal VMU files. Setup asks for the supported user-supplied PAL V1.009 CHD, verifies it and copies it locally. Runtime boot data is read from that image. The package does contain the HD/replacement art and reference textures required by the enhancement system; it is not an artwork-free source-only package.

## Scope and validation

The screenshots in this repository are unretouched captures from this PC port, including 1920x1080 (16:9) and 3840x1080 (32:9). They show real menu and race rendering with AF16 and all three HD packs enabled. They are not AI-generated screenshots or emulator promotional images. PNG conversion is lossless.

Startup, menus, garage/showroom, race start, driving and targeted Mirror scenarios have been checked in development. Full career completion, every track/car combination, multiplayer and all hardware combinations have not been exhaustively tested. No FSR/DLSS, new car geometry or physically based lighting is included.

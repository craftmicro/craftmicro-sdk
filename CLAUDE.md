# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## What this is

Craft Micro SDK is a C++ library for graphical apps on microcontrollers, built on the Arduino framework (tested on Teensy 3.6 and ESP32). It is pre-alpha. It has no external dependencies, and contributions must not add any; the application supplies the display driver. It is a library only: there is no firmware target in this repo, so it is compiled through a separate PlatformIO project.

`WIP.md` is the author's log of the current work in progress. Read it before continuing unfinished work. Completed work is recorded in `CHANGELOG.md`. Frame times measured on boards (adapters, transfer buffers, DMA, a framebuffer in PSRAM) are collected in `MEASUREMENTS.md`: add new measurements there, not to `WIP.md`, and give the frames per second with every time.

## Commands

Development is on macOS. The toolchain comes from Homebrew: `brew install platformio meson ninja doxygen fontforge pillow`.

Unit tests use Catch and run on the host. All SDK sources are compiled against a minimal Arduino stand-in, `test/arduino/Arduino.h`; extend it if new code uses more of the framework.

```bash
cd test
meson setup build             # once; build/ may already exist from Windows, use another name if Meson rejects it
meson test -C build           # build and run everything
./build/craftUnitTests "Pixel stack"   # one test case, by name (after building)
```

Add new test files to `test_files` in `test/meson.build`.

The host tests do not prove that code compiles for a board (for example, the stand-in can hide a missing include), so also build firmware with PlatformIO:

```bash
pio run -d ../sdk-testing/TTGO-T-Display-S3-PIO                      # compile
pio run -d ../sdk-testing/TTGO-T-Display-S3-PIO -t upload -t monitor # flash and open serial
```

Projects in `../sdk-testing` use this checkout through `lib_deps = symlink://../../craftmicro-sdk`. Do not use `lib_extra_dirs = ../..`: PlatformIO then compiles the sibling folders as libraries. ESP32 projects that compile pin `espressif32@9.0.0` (Arduino core 3, GCC 14), the platform craftmicro-libxm needs; pin the exact version. The SDK's own source must keep compiling with the older GCC 8.4 of `espressif32@^6.10.0`, which the projects that do not compile still name. TFT_eSPI 2.5.43 does not compile for the original ESP32 on the new platform without help: the error is `'VSPI_HOST' was not declared` in `Processors/TFT_eSPI_ESP32.c`, because the newer core has only the names `SPI2_HOST` and `SPI3_HOST`. TFT_eSPI's main branch had the same error in December 2026. With `-DVSPI_HOST=SPI3_HOST -DHSPI_HOST=SPI2_HOST` in `build_flags` it compiles and links for `esp32dev` (ST7789 on SPI; not run on a board).

Of the `../sdk-testing` sketches that use the SDK, only `TTGO-T-Display-S3-PIO`, `003-sprite`, `017-audio-xm`, `018-benchmark-music`, `019-sound-effects`, `020-adaptive-music`, `021-adaptive-music-example`, `022-gc9a01-display`, `023-tile-map`, `024-world`, `025-benchmark` and `026-zx2d10-display` currently compile. `025-benchmark` runs the scene of `examples/012-benchmark` on the Teensy 3.6, the T-Display S3 and an ESP32-WROVER-B (ESP32-DevKitC V4, ILI9341 on SPI, with TFT_eSPI or LovyanGFX, with or without PSRAM); it takes the SDK folder from the environment variable `CRAFT_SDK`, so two versions of the SDK can be compared, and the WROVER-B prints at 9600 baud. `018-benchmark-music` builds `examples/013-benchmark-music` (display and music together) for the T-Display S3 on `espressif32@9.0.0`; TFT_eSPI compiles for the ESP32-S3 on that platform. The others use the display classes removed in v0.2.0, `TilemapData`, or other old APIs.

Convert images (`.png`, `.bmp`, `.jpg`), `.bdf` fonts and `.xm` music in `resources/` to C headers (requires Pillow; conversion options are encoded in the filename, e.g. `gui-controls.t-10x10.p-RGB565.png`):

```bash
python3 extras/scripts/build_resources.py
```

`docs/` is Doxygen output. Regenerate it with `cd docs && doxygen Doxyfile`; do not edit the HTML by hand.

## Architecture

Headers are in `src/<module>/` and their implementations are in `src/<module>/src/`. Includes are relative to `src/`. Applications include `CraftMicro.h`. Everything is in the `craft` namespace. Compile-time options are the `#define`s at the top of `Common.h`; set `CRAFTMICRO_BENCHMARK` to 1 to print render times to serial.

**Main loop.** The sketch creates an `App` with a `Display`, and calls `app->update()` from `loop()`. Each call updates input, messenger and stage. Tweens, a second stage update (`isRenderUpdate = true`) and `Stage::render` run only at the render rate (30 fps by default). `App` sends `Event::update_all` and `Event::update_render` through `Messenger` so that sketches can run their own code at each rate.

**Display adapter.** The application subclasses `Display` and sets `pixelFormat` (RGB565 or RGB888), `width`, `height` and `pixelScale`. It then does one of two things: it supplies a full `framebuffer`, or it implements `drawBegin`, `drawPixels565`/`drawPixels888` (a block of pixels per call) and `drawEnd`, in which case the SDK allocates a transfer buffer of `bufferPixels` pixels (at least one line; on an ESP32 from internal RAM that DMA can use, never from PSRAM). `drawBegin`/`drawEnd` are called once per dirty area, so more than once per frame. Adapters are in `extras/adapters/display` and `extras/adapters/audio` (one header per display library, audio output or audio source; not compiled with the SDK, and not on the include path unless the project adds each folder it needs). Sketches include an adapter by its file name only. `TFT_eSPI_display.h` there is the reference adapter. `LovyanGFX_display.h` is the fastest: it sets `Display::doubleBuffer` (two transfer buffers used in turn, so the pixels of one `drawPixels565` call stay unchanged until the next call returns) and `Display::swapBytes` (RGB565 stored high byte first) and sends with DMA while the stage renders the next block. `GC9A01_SPI_display.h` drives a GC9A01 with the framework's SPI library and no display library, and `ILI9341_SPI_display.h` does the same for an ILI9341 (tested on an ESP32-WROVER-B with `../sdk-testing/025-benchmark`; the two files share their structure, so a fix in one likely applies to the other). On an ESP32 the ILI9341 adapter sends with DMA by default: it then uses the ESP-IDF SPI driver (`spi_device_queue_trans`) on `SPI2_HOST` instead of the `SPI` class, sets `doubleBuffer`, and sends the last block of each area without DMA (`drawEnd` waits for it anyway); with `dma = false` it uses the `SPI` class. The GC9A01 adapter does not have this yet. Frame times of two separate ESP32 builds differ by up to about 0.5 ms (the idle time moves in steps of 128 µs, cause unknown), so compare settings inside one firmware that switches them at run time. `ST7701_RGB_display.h` drives an ST7701S on the RGB interface of an ESP32-S3 with the framework's `esp_lcd` driver (the display has no memory; the adapter sets `Display::framebuffer` to a framebuffer in PSRAM and, in `drawEnd`, writes the processor's cache of the changed rows to the PSRAM; it has code for versions 3 and 4 of the ESP32 Arduino framework, and `espressif32@9.0.0` installs version 4), tested on a ZX2D10GE01R-V4848 with `../sdk-testing/026-zx2d10-display` (upload with its `run.sh`, because the board has the same CH343 chip as the Waveshare board). `Adafruit_SPITFT_display.h` takes one of Adafruit's `Adafruit_SPITFT` drivers and sends with DMA when the Adafruit GFX library is compiled with `-DUSE_SPI_DMA`. `../sdk-testing/022-gc9a01-display` runs the benchmark scene with all four on a Waveshare ESP32-S3-LCD-1.28-B; the adapters README has the measured times. `pio run -t upload` fails on that board on this Mac (serial writes are corrupted through its CH343P chip); use the project's `upload.sh` or `run.sh`.

**Audio.** `audio/Audio.h` has two small base classes and no implementation in the SDK. An `AudioSource` produces 16-bit stereo audio in `generate(out, frames)`. An `AudioOutput` sends a source's audio to hardware: `begin(source)` starts it and it then supplies itself from a timer interrupt or a task, without calls from the sketch or from `App`. The adapters are in `extras/adapters/audio`: `Teensy3_DAC_audio.h` and `ESP32_USB_stream_audio.h` (outputs), `libxm_music.h` (a source that plays tracker music from flash with `../craftmicro-libxm`) and `libxm_sfx.h` (`XmSfx`: a source that plays sound effects from a second flash image and mixes them with the music given to its `setMusic`; the output plays the `XmSfx`, and the music can be replaced while the output runs). `generate` runs in an interrupt or another task, so a sketch must call `end()` on the output before it changes anything the source uses. The outputs default to 24000 frames per second (the sketch can pass another rate). `examples/resources/napping_on_a_cloud.h` (music) and `examples/resources/sfx.h` (sound effects, from the WAV files and `sfx.json` in `examples/resources/sfx`; the command is in that folder's `README.md`) are flash images made by craftmicro-libxm's `pack.sh` and `sfx_pack.sh` with `SAMPLE_TYPE=int8_t`; make them again if the image format or libxm's structs change, or `isValid()` returns false. `XmMusic` also has adaptive music (layers, mixes and sections described in a JSON file next to the module, which craftmicro-libxm's `pack.sh` adds to the header; `setAdaptive`, `setMix`, `setChannels`, `setSection`), a volume fade and `restart`; `XmSfx::changeMusic` fades the music out and starts other music. `../sdk-testing/020-adaptive-music` tests these with a module of plain tones: record the T-Display S3's USB audio stream and run its `analyse.py` on the recording, which prints the level of each tone over time (the expected sequence is at the top of its `src/main.cpp`). `examples/015-adaptive-music` shows adaptive music with real music: `examples/resources/neon_techno.h`, made from the module and description in `examples/resources/adaptive_music` (its README has the commands), with a picture of the sections and mixes (`AdaptiveMusicView.h`, which has no board-specific code, so it can be rendered on the host); `../sdk-testing/021-adaptive-music-example` builds it for both boards. A section change there uses `XmMusic::fadeNotes`, because a looped sample otherwise continues in channels that the new section does not use. Test them with `../sdk-testing/017-audio-xm` (music only) and `../sdk-testing/019-sound-effects` (music and effects; it builds `examples/014-sound-effects`), each with environments `teensy36` and `t-display-s3`; its ESP32 environment uses `espressif32@9.0.0`, because craftmicro-libxm needs GCC 14 or newer.

**Rendering** (`display/src/Stage.cpp`). There is no full framebuffer by default; the stage composites one line at a time and sends as many lines as fit in the transfer buffer in one call:

1. `_traverse` walks the display tree, computes global bounds, collects up to `CRAFTMICRO_DIRTY_AREAS` dirty rectangles (`_addDirty` merges close ones), clears each object's dirty flag, and builds a display list sorted by position.
2. Only the dirty rectangles are redrawn, each by `_renderArea`. Any change to an object's appearance must call `dirty()` or it will not appear. `dirty(x, y, w, h)` redraws one area of the object (in its own coordinates) instead: the object is then partly dirty, the stage adds only that area, and the children are not forced dirty but are still drawn inside the area. `addChild` dirties only the child; `removeChild` stores the areas where the removed objects were drawn in the parent (`PartialDirty::vacated`) for the next traverse.
3. For each line, active objects are drawn from bottom to top: `renderSpan` writes a run of ARGB pixels (alpha 0-255 in the top byte), then object alpha, filters (`filterSpan`) and masks are applied, and the run is blended onto the line with integer maths. An object whose `isOpaque()` is true and that has no alpha, filters or masks writes straight to the line.

Objects implement `IDrawable`: `beginRender`, `beginLine`, `renderSpan`, `endRender`. The default `renderSpan` calls the older per-pixel `calcPixel`, and the default `filterSpan` calls `filterPixel`; override the span methods for speed. A span can start at any x, so `renderSpan` must compute its data position from `rx`, not from state left by the previous call. `skipPixel` is no longer called. Masks are child objects whose `mask` property is set. `Filter`s form a linked list on the object.

Measure render changes with the host benchmark: `meson compile -C build && ./build/craftBenchmark [image folder]` in `test/`. It renders `examples/012-benchmark/BenchmarkScene.h` and reports processor time, pixels sent and display calls per frame. It cannot time the bus transfer, which is usually the slowest step on hardware.

**Object lifetime.** Display objects and filters use `MemoryPool<T>`: create them with `Type::Create(...)` and release them with `recycle()`, not `new`/`delete`. `recycle()` runs the destructor and keeps the memory, and `Create()` constructs a new object in it, so constructors and destructors must be complete; `reset()` is not used for recycling. `T` must be the class itself (`class TintFilter : public Filter, public MemoryPool<TintFilter>`).

**Image data.** There are two formats, both stored as `const` data in generated headers:

- `Pixmap` (`data/Pixmap.h`): bitmap with optional palette and tiles, drawn by `Sprite`. Pixels are stored tile by tile. Palette indexes are packed most significant bit first, using the smallest bit width that fits the palette (any width from 1 to 8), so an index can cross a byte boundary.
- `LayeredSprite` (`display/Sprite.h`): layered animation made of reusable parts.

Both are exported from Aseprite by the Lua scripts in `extras/scripts/aseprite/`. The writer (`pixmap.lua`) and reader (`data/src/Pixmap.cpp`) must be changed together. Aseprite runs its own copy of the script from its scripts folder, so copy edits in both directions.

**Tile maps.** `TileMap` (`data/TileMap.h`) is the data of a level and is not a display object. It holds three parts of `const` data: the tilesheet (a `PixmapData`), the prefab map (`PrefabMapData`, `data/Prefab.h`: prefabs, tile stacks, items and effects) and the layers (`TileMapData`, one `TileMapLayerData` per layer). A layer has a grid, placements, or both. A cell of a grid is a `uint16_t`: `0xFFFF` is empty, a value below the number of tiles in the tilesheet is that tile, and any other value is a tile stack (value minus the number of tiles), which is a list of items drawn over each other. An item (`TileItemData`) is a tile with flips, a clockwise rotation and an effect number; cells have no offsets. A prefab (`PrefabData`) is a list of items with a pixel position from its origin, which is at its left edge and on its depth line. A placement (`PlacementData`) is a prefab at any pixel position of a layer, optionally flipped horizontally and with an effect; placements are sorted by y and drawn over the grid in that order. Effects (stamp, tint, alpha) are entries of `PrefabMapData::effects`, applied in that order. Placements can be added and removed at run time (`TileMap::addPlacement`, `removePlacement`; kept in RAM). `TileMapLayer` (`display/TileMapLayer.h`) is the display object that draws the part of one layer that is inside its view (`TileMapLayer::view`); it does not scroll yet. `extras/scripts/maps/tilemap_to_h.py` writes the prefab map and the layers from a JSON description (format in that folder's `README.md`); the script, `TileMap.cpp` and the structs must be changed together. `examples/016-tile-map` (scene in `TileMapScene.h`, which has no board-specific code) draws `examples/resources/tiny_town.h` with the tilesheet `tiny_town_tiles.h`; both are made from `examples/resources/tiny_town` (its README has the commands). `../sdk-testing/023-tile-map` builds it for the T-Display S3, the Teensy 3.6 and the Waveshare ESP32-S3-LCD-1.28-B (its `-measure` environments redraw every frame and print the frame time). `World` (`display/World.h`) draws all layers of a `TileMap` and holds characters, which are any display object with a position in pixels of the tile map. One layer is the character layer: `World` keeps the characters sorted by depth line (y plus the offset given to `addCharacter`) and draws that layer with one `TileMapLayer` more than there are characters, each limited by `TileMapLayer::parts` to the placements between two neighbouring characters. It reorders, adds and removes characters without a redraw of the layers (`moveChildBefore`, `addChildBefore` and `removeChild` with `redraw = false`). It does not clip characters to its view. `examples/017-world` (scene in `WorldScene.h`) shows it with the map `examples/resources/tiny_world.h` and the character `examples/resources/hero.h`, a `LayeredSpriteData` that `extras/scripts/images/layered_sprite_to_h.py` makes from `examples/resources/hero` (its README has the command); `../sdk-testing/024-world` builds it for the same three boards. `WIP.md` lists what is not done.

**Incomplete areas.** The GUI library (`GuiApp`, `display/gui/`) is listed as not working in the changelog.

### Tilemap to Pixmap migration

`Pixmap` replaces the older `TilemapData`, and the migration is complete: nothing in the repository declares `TilemapData`. The name "tile map" now has its usual meaning (a grid of tile indexes): see `TileMap` above. `extras/scripts/images/pixmap_to_h.py` (and `pixmap_editor.py`, a window for the same conversion) writes a `craft::PixmapData` header from a PNG, BMP or JPEG, with a palette if the name of the image has the option `i-auto`; the Aseprite script `pixmap.lua` writes pixmaps with or without a palette. `gui_controls.h` and `gui_icons.h` in `examples/resources/` are Pixmaps that no code uses yet (they are for the GUI library).

## Code style

- Functions that convert, blend or do arithmetic on colors and alpha belong in `graphics/Color.h` (alpha, and types shared by all formats), `graphics/Color8888.h`, `graphics/Color565.h` and `graphics/Bitmap.h` (pixel data), as `inline` functions. Do not define them as static helpers in display or data code: look for an existing function first, and add a new one to those headers if none fits.
- Opening braces on the same line; `*` and `&` attached to the type (`MyObject* obj`).
- Doxygen comment blocks on classes and methods in headers.
- Use `float_t` (set by `CRAFTMICRO_USE_DOUBLE`), not `float`.
- Code must be portable across board families.

## Sibling directories

In the author's workspace this repo sits beside other separate git repos and unversioned folders:

- `../sdk-testing`: unversioned PlatformIO projects that build against this checkout. `TTGO-T-Display-S3-PIO` is the one used for the Pixmap work.
- `../craftmicro-examples`: public example projects, one per board. They normally pin a released SDK tag in `lib_deps`, so they do not test local changes.
- `../craftmicro-fonts`: fonts converted to PackedBDF, the SDK's font format. Run `python3 convert_fonts.py` with Homebrew's Python, which can import FontForge.
- `../craftmicro-website`: craftmicro.io, including a copy of these docs. Merging a pull request to its `main` deploys the site over FTP.

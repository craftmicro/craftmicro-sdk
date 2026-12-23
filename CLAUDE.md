# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## What this is

Craft Micro SDK is a C++ library for graphical apps on microcontrollers, built on the Arduino framework (tested on Teensy 3.6 and ESP32). It is pre-alpha. It has no external dependencies, and contributions must not add any; the application supplies the display driver. It is a library only: there is no firmware target in this repo, so it is compiled through a separate PlatformIO project.

`WIP.md` is the author's log of the current work in progress. Read it before continuing unfinished work. Completed work is recorded in `CHANGELOG.md`.

## Commands

Unit tests use Catch and run on the host. They cover only `src/utils/FixedPointMath.h`; everything that includes `Common.h` needs `Arduino.h` and cannot be compiled this way.

```bash
# Without Meson
clang++ -std=c++14 -Isrc -Itest test/main.cpp test/utils/FixedPointMath.cpp -o /tmp/craftUnitTests && /tmp/craftUnitTests

# One test case, by name ("General", "Comparison" or "Mathematics")
/tmp/craftUnitTests "Mathematics"

# With Meson (add new test files to test_files in test/meson.build)
cd test && meson setup build && meson test -C build
```

An existing `test/build` directory may be an untracked Windows build. Use a different build directory name if Meson rejects it.

Build the library on hardware with PlatformIO, from a project that references this checkout:

```bash
pio run -d ../sdk-testing/TTGO-T-Display-S3-PIO                      # compile
pio run -d ../sdk-testing/TTGO-T-Display-S3-PIO -t upload -t monitor # flash and open serial
```

The `platformio.ini` files in `../sdk-testing` contain absolute Windows paths (`D:\Projects\craftmicro\...` or `C:\Projects\craftmicro\...`) in `lib_extra_dirs` and `build_flags`. Change these to local paths before building on another machine.

Convert images (`.png`, `.bmp`, `.jpg`), `.bdf` fonts and `.xm` music in `resources/` to C headers (requires Pillow; conversion options are encoded in the filename, e.g. `gui-controls.t-10x10.p-RGB565.png`):

```bash
python3 scripts/build_resources.py
```

`docs/` is Doxygen output generated from `docs/Doxyfile`, which also contains absolute Windows paths. Do not edit the HTML by hand.

## Architecture

Headers are in `src/<module>/` and their implementations are in `src/<module>/src/`. Includes are relative to `src/`. Applications include `CraftMicro.h`. Everything is in the `craft` namespace. Compile-time options are the `#define`s at the top of `Common.h`; set `CRAFTMICRO_BENCHMARK` to 1 to print render times to serial.

**Main loop.** The sketch creates an `App` with a `Display`, and calls `app->update()` from `loop()`. Each call updates input, messenger and stage. Tweens, a second stage update (`isRenderUpdate = true`) and `Stage::render` run only at the render rate (30 fps by default). `App` sends `Event::update_all` and `Event::update_render` through `Messenger` so that sketches can run their own code at each rate.

**Display adapter.** The application subclasses `Display` and sets `pixelFormat` (RGB565 or RGB888), `width`, `height` and `pixelScale`. It then does one of two things: it supplies a full `framebuffer`, or it implements `drawBegin`, `draw565`/`draw888` and `drawEnd`, in which case the SDK allocates a line buffer. `examples/TFT_eSPI_display.h` is the reference adapter.

**Rendering** (`display/src/Stage.cpp`). There is no full framebuffer by default; the stage composites each pixel in scanline order:

1. `_traverse` walks the display tree, computes global bounds, grows a single dirty rectangle, and builds a display list sorted by position.
2. Only the dirty rectangle is redrawn. Any change to an object's appearance must call `dirty()` or it will not appear.
3. For each pixel, active objects are evaluated from top to bottom: `calcPixel` writes colour to `_rc` and alpha to `_ra`, then filters are applied, then masks. Results go to a `PixelStack`, which stops at the first fully opaque pixel and blends the stack.

Objects implement `IDrawable`: `beginRender`, `beginLine`, `calcPixel`/`skipPixel`, `endRender`. Objects that advance a data offset per pixel (such as `Sprite`) must implement `skipPixel` as well as `calcPixel`. Otherwise they lose their position when an opaque object covers them. Masks are child objects whose `mask` property is set. `Filter`s form a linked list on the object.

**Object lifetime.** Display objects and filters use `MemoryPool<T>`: create them with `Type::Create(...)` and release them with `recycle()`, not `new`/`delete`. Override `reset()` to restore defaults. Pooling is currently inactive: `Common.h` defines `CRAFTMICRO_OBJECT_REUSE`, but `MemoryPool.h` tests `MAC_OBJECT_REUSE`, so `recycle()` deletes the object.

**Image data.** There are two formats, both stored as `const` data in generated headers:

- `Pixmap` (`data/Pixmap.h`): bitmap with optional palette and tiles, drawn by `Sprite`. Pixels are stored tile by tile. Palette indexes are packed most significant bit first, using the smallest bit width that fits the palette (any width from 1 to 8, not only 1, 2, 4 and 8 as the header comment says), so an index can cross a byte boundary.
- `PlySprite` (`display/Sprite.h`): layered animation made of reusable parts.

Both are exported from Aseprite by the Lua scripts in `scripts/aseprite/`. The writer (`pixmap.lua`) and reader (`data/src/Pixmap.cpp`) must be changed together. Aseprite runs its own copy of the script from its scripts folder, so copy edits in both directions.

**Incomplete areas.** The GUI library (`GuiApp`, `display/gui/`) is listed as not working in the changelog. `Prefab` and `Map` are the beginning of tiled level support; `Map` only validates its header.

### Tilemap to Pixmap migration

`Pixmap` replaces the older `TilemapData`, which no longer exists in `src/`. These still use it: `scripts/images/tilemap_to_h.py` generates `craft::TilemapData`, and `gui_controls.h`, `gui_icons.h` and `normalmap.h` in `examples/resources/` declare it. Examples 003, 007 and 008 include `asterix.h`, `obelix.h` or `dogmatix.h`, which are not in `examples/resources/`; Pixmap versions are in `../sdk-testing/TTGO-T-Display-S3-PIO/src/`.

## Code style

- Opening braces on the same line; `*` and `&` attached to the type (`MyObject* obj`).
- Doxygen comment blocks on classes and methods in headers.
- Use `float_t` (set by `CRAFTMICRO_USE_DOUBLE`), not `float`.
- Code must be portable across board families.

## Sibling directories

In the author's workspace this repo sits beside other separate git repos and unversioned folders:

- `../sdk-testing`: unversioned PlatformIO projects that build against this checkout. `TTGO-T-Display-S3-PIO` is the one used for the Pixmap work.
- `../craftmicro-examples`: public example projects, one per board. They normally pin a released SDK tag in `lib_deps`, so they do not test local changes.
- `../craftmicro-fonts`: fonts converted to PackedBDF, the SDK's font format. `convert_fonts.py` must be run with FontForge's Python (`ffpython`).
- `../craftmicro-website`: craftmicro.io, including a copy of these docs. Merging a pull request to its `main` deploys the site over FTP.

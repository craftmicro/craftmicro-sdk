# Craft Micro SDK change log

## v0.4.0 (WIP)

- Performance improvements (39520)
  - Implemented pixel stack in render pipeline
  - Improvements to pixel draw routine
- Renderer rewritten for speed (measured with `test/benchmark`, see `examples/012-benchmark`)
  - Display adapters can send a block of pixels in one call: override `drawPixels565` or `drawPixels888`
  - Lines are collected in a transfer buffer (`Display::bufferPixels`, default 4096 pixels) and sent together
  - Objects draw a run of pixels per line (`renderSpan`) instead of one pixel per call. `calcPixel` still works
  - Filters can process a run of pixels (`filterSpan`). `filterPixel` still works
  - Alpha is blended with integers
  - Up to `CRAFTMICRO_DIRTY_AREAS` separate dirty areas are redrawn, not one area that contains all changes
  - `drawBegin` and `drawEnd` can now be called more than once per frame (once per dirty area)
  - `skipPixel` is no longer called by the renderer
- Added `RadialGradient` and `ConicalGradient` (issue 94). Both read colors from a lookup table of 256 entries (1 KB of memory per gradient)
  - `examples/006-gradient` switches between the linear, radial and conical gradients every 5 seconds
- Fixed: `Messenger::removeListener`, `removeListenersForEvent`, `removeTimer` and `removeTimersForEvent` deleted every entry they passed, continued with the deleted entry, and did not update the start of the list. A listener or timer that returned false was deleted in the same faulty way. A sketch that used any of these looped forever or used freed memory
- Changed: a listener can call any method of `Messenger` while it is being called (add and remove listeners and timers, itself included, and send messages). An entry that is removed during a message is not called again and is deleted when the message has been sent. `Messenger` and `Tween` have destructors that delete their entries
- Fixed: the callback of a finished tween could remove the tween that `Tween::update` went to next, which then used freed memory. `removeTween` during an update now marks the tween, and the update deletes it
- Fixed: `LinearGradient::Create` did not release the two default stops, so each call lost memory
- Fixed: `get888as5565` and `get888as8565` copied green into blue
- Fixed: `get565asARGB` gave 252 for full green, not 255
- Fixed: `getAccessorForBits` returned the 8-bit function for 16, 24 and 32 bits
- Fixed: the values of `PrefabTransformFlag` (now `TileTransformFlag`) were written as hexadecimal numbers and did not fit the 8 bits of `PrefabItemData::transforms`. They are now one bit each
- Fixed: after a pause longer than one frame period (for example the part of `setup()` after the `App` was created), the app rendered on every update until it had caught up, so the first frames were drawn too fast
- Changed: a `Sprite` is turned and flipped by the transform of the display object (issue 163). It is drawn turned by 90, 180 or 270 degrees with `rotation`, and flipped with `scale(-1, 1)` (horizontally) or `scale(1, -1)` (vertically), in any combination, and the transforms of its parents count. The tile turns and flips around the origin of the sprite. With any other rotation or scale the tile is drawn without them (`Sprite::isTransformSupported` then returns false)
  - Removed: the field `Sprite::transform`. Replace `sprite->transform = Transform::FlipH` with `sprite->scale(-1, 1)`, and set the origin to the centre to flip the tile in place
- Performance: a display with a `pixelScale` above 1 converts its lines to RGB565 two pixels per pass, with code of its own for the scales 2, 3 and 4 (issue 151; `convertSpan565Scaled` and `convertSpan565SwappedScaled` in `graphics/Color565.h`). A full redraw of `examples/012-benchmark` at scale 2 without the time to send takes 9.6% less time on a Teensy 4.1 and 6.8% less on an ESP32-S3 (`MEASUREMENTS.md`, "Conversion to RGB565 for a scaled display")
- Changed: `DisplayObject::transform(Matrix*)` is no longer virtual. It calculates the global matrix and then calls the new protected virtual function `_transformed()`, which sets `globalBounds`. A class that overrode `transform` now overrides `_transformed()` (`Text`, `Shape` and `Sprite` do)
  - Added `DisplayObject::transform()` (without a parameter), which returns the global matrix of the object for reading
- Changed: a `LayeredSprite` is turned and flipped by the transform of the display object, as a `Sprite` is (issue 92): `rotation` by 90, 180 or 270 degrees, `scale(-1, 1)` and `scale(1, -1)`, in any combination, with the transforms of its parents. With any other rotation or scale it is drawn without them (`LayeredSprite::isTransformSupported` then returns false)
  - Added `Matrix::snapToRightAngles`, which `Sprite` and `LayeredSprite` use to decide the orientation: it makes the values of a matrix exact if the matrix turns by a multiple of 90 degrees
  - `examples/011-layered-sprite` shows two ninjas that walk, stand and walk on, and scratch at one stop in four: one along the bottom of the display and one, turned by 270 degrees, along the right edge. Each is flipped when it turns around at the end of its path. The scene is in `NinjaScene.h`
  - `LayeredSprite` draws each of the 8 orientations with its own copy of the code for the layers, and `Matrix::snapToRightAngles` does not call `floorf`. On the T-Display S3 a `LayeredSprite` that is not turned takes 0.5% longer than before the transform was used (5.3% without this), and on the Teensy 4.1 3.5% longer (`MEASUREMENTS.md`, "After one path for each orientation")
- Changed: the origin of a `LayeredSprite` is the anchor of its active animation (`SpriteAnim::anchorX` and `anchorY`; issue 160), so `x()` and `y()` are the position of the anchor, and when the animation changes to one with another anchor, the anchor stays in place and the picture moves. An animation whose anchor is (0, 0) has its origin at the top left, as before. A sketch that sets the origin itself (`origin()`, `originX()`, `originY()`) keeps that origin when the animation changes; `anchorOrigin(true)` goes back to the anchor
  - A sprite whose data has an anchor is drawn at another place than before, unless the sketch sets the origin: `examples/resources/ninja.h` has the anchor (13, 32)
  - Removed: `anchorX` and `anchorY` of `SpritePart` and of `LayeredSpriteData`, which nothing read. Remove the two lines from each part and from the sprite in a header that was generated before, or generate it again
- Added `Math::approx(a, b, tolerance)`, which checks if two values are equal or nearly equal (they differ by less than the tolerance; the default is `Math::Tolerance`, 1/1024)
- Changed: a `Sprite` is drawn with any scale and rotation of its transform and of the transforms of its parents (issue 51), for example `scale(2, 2)`, `scale(0.5, 1.5)` or `rotation(30)`. Each pixel of the display takes the color of the one pixel of the tile that its centre is in (nearest neighbour sampling). Before, any transform other than a rotation by a multiple of 90 degrees with a scale of 1 or -1 drew the tile without the transform. Those right angles are drawn by the same code as before, in the same time; a scale without rotation takes 11% to 18% longer for each sprite, and any other transform 22% to 47% longer (`MEASUREMENTS.md`, "Sprites with any scale and rotation"). A `LayeredSprite` is still drawn at right angles only
  - Removed: `Sprite::isTransformSupported()`, because a `Sprite` now draws every transform. A sprite whose scale is 0 in either direction, or so small that one pixel of the display covers more than 16000 pixels of the tile, draws nothing
  - `examples/028-transform` shows three sprites on the inside of a circle, in a group that turns and changes its scale, while one sprite changes its own width
- Changed: the scale of a display object is applied before its rotation, so it is along the axes of the object itself: `scale(2, 1)` doubles the width of the object at every rotation. Before, the scale was applied after the rotation, along the axes of the parent, so an object with a rotation and a scale that differs in x and y was drawn skewed. `Matrix::Matrix(scaleX, scaleY, rotation, ...)` and `Matrix::apply` have the new order. A scale that is the same in x and y, and an object without rotation, are drawn as before
  - An object that is turned by 90 or 270 degrees and flipped must swap its flip: replace `scale(1, -1)` with `scale(-1, 1)` and the other way round. `examples/003-sprite` and `examples/011-layered-sprite` are changed in this way and draw the same picture as before
- Added: bilinear sampling for a `Sprite` that is scaled or turned (issue 170). It mixes the 4 pixels of the tile that are nearest to the centre of each display pixel, with premultiplied alpha, so the color of a transparent pixel does not show at an edge. `Sprite::sampling` chooses `Sampling::bilinear` (4 steps from one pixel of the tile to the next), `Sampling::bilinearFine` (256 steps, slower; the difference shows only in a tile with soft gradients that is enlarged many times) or `Sampling::nearest` (no mixing, fastest, hard pixel edges)
  - Changed: `Sampling::bilinear` is the default of a new `Sprite`. A sprite that is scaled or turned is therefore mixed and takes 2 to 3 times as long to draw as before: set `sprite->sampling(Sampling::nearest)` for pixel art that must stay sharp, or for speed. A sprite at a right angle is drawn as before
  - The tile is mixed with transparent pixels around it, never with a neighbouring tile, so its outline is smooth and its bounds are half a pixel of the tile larger on each side
  - A sprite at a right angle (a rotation by a multiple of 90 degrees with a scale of 1 or -1) is never mixed
  - With the blend mode Stamp the alpha is the mixed blue channel multiplied by the mixed alpha
  - Removed: the field `Sprite::smoothing`, which no code used
  - Added `graphics/Sampling.h` (`Sampling`), `Pixmap::getPixelsBilinear`, `Pixmap::getPixelsBilinearScaled` (a scale of 1 or more without rotation, which mixes the same two rows of the tile for a whole line), and `premultiply8888`, `unpremultiply8888`, `mix8888`, `mixQuarters8888`, `bilinear8888` and `bilinearFine8888` in `graphics/Color8888.h`
  - The loops of `Pixmap::getPixelsBilinear` for 4 steps and for 256 steps are in two functions that are not inlined (`Pixmap::_getPixelsBilinearAs`): in one function the loops for 256 steps took 3% to 8% longer on a Teensy 4.1
  - With `Sampling::bilinear` a position that is on a row or a column of pixels of the tile (one in 4 each) reads 2 pixels of the tile, or 1, not 4
  - `examples/028-transform` changes between nearest and bilinear sampling after every full turn
- Performance: `Sprite` reads RGB888 and ARGB8888 pixmaps with loops of their own for each format, not through a function pointer for every pixel. A stage of 48 RGB888 sprites is composed in 14% less time on a Teensy 4.1 and 20% less on an ESP32-S3 (`MEASUREMENTS.md`, "Bilinear sampling in 4 steps")
- Changed: `.gitignore` ignores the folder `.claude`
- Changed: a `LayeredSprite` is drawn with any scale and rotation of its transform and of the transforms of its parents, as a `Sprite` is (issue 171), with nearest neighbour sampling. Rotations by a multiple of 90 degrees with a scale of 1 or -1 are drawn by the same code as before
  - Removed: `LayeredSprite::isTransformSupported()`. A sprite whose scale is 0 in either direction, or so small that one pixel of the display covers more than 16000 pixels of the sprite, draws nothing
  - `examples/029-layered-sprite-transform` shows a ninja that walks around the inside of a circle: its parent turns while it walks, is flipped after each full circle, and changes its scale between 0.5 and 1.5
  - Changed: `Matrix::invert()` returns false, and leaves the matrix unchanged, if the matrix has no inverse. Before, it returned nothing and divided by 1 in place of a determinant of 0
  - Added `ClipRect::setPixelCentres(Rect*)`, which sets the rect to the pixels whose centres are inside a `Rect` (`set(Rect*)` truncates the corners instead)
  - Added `graphics/AffineSpan.h`: `AffineSpan`, the positions in a source picture of the pixels of an area of the display in 16.16 fixed point, and `affineClip`, which limits a run of pixels to the positions inside a range. `Sprite` and `LayeredSprite` use both
  - Added `Pixmap::getPixelsScaled` and `Pixmap::getPixelsAffine`, which read a run of pixels at positions that change by a fraction of a pixel (16.16 fixed point)
- Added tile maps: `TileMap` (`data/TileMap.h`) is the data of a level that is built from the tiles of one Pixmap, and `TileMapLayer` (`display/TileMapLayer.h`) is the display object that draws the part of one layer of it that is inside its view (`TileMapLayer::view`)
  - A tile map has one or more layers. A layer has a grid of cells, placements, or both. A cell holds one tile, or several tiles over each other, each of which can be flipped and rotated by 90, 180 or 270 degrees
  - A prefab is an object made of several tiles (a tree, a group of trees), each at any pixel position inside the prefab. A placement is a prefab at any pixel position in a layer, optionally flipped horizontally. Placements are drawn over the grid, in the order of their y position
  - Placements can be added and removed while the program runs (`TileMapLayer::addPlacement`, `removePlacement`). The changes are kept in RAM
  - An item of a cell or of a prefab, and a whole placement, can have an effect: a stamp color, a tint, an alpha, or a combination (`TileEffectData`). `Color8888.h` has `tintA8` and `stamp` for this
  - `extras/scripts/maps/tilemap_to_h.py` converts a JSON description of prefabs and of a map to a header
  - `examples/016-tile-map` draws a part of a town beside a panel. The tiles are "Tiny Town" by Kenney (CC0)
  - The draft classes that this replaces are removed or renamed: the display object `Map` is now `TileMapLayer`, `PrefabItemData` is now `TileItemData` (8 bytes, was 16), `PrefabTransformFlag` is now `TileTransformFlag`, and `TileMap::goToSection`, which had no implementation, is removed
- Added `World` (`display/World.h`): a display object that draws all layers of a `TileMap` and holds characters (any display object, positioned in pixels of the tile map). The placements of one layer and the characters are drawn in the order of their depth lines, so a character is in front of a tree when it stands lower on the screen than the base of the tree, and behind it otherwise
  - `TileMapLayer::parts` limits an object to the placements in a range of depth, with or without the grid
  - `extras/scripts/images/layered_sprite_to_h.py` makes a `LayeredSpriteData` header from tiles of an image and a JSON description of the frames
  - `examples/017-world`: a character with a sword walks in front of and behind the objects of a small level. The character is from "Roguelike Characters" by Kenney (CC0)
- Added the display adapter `ST7701_RGB_display.h` (`craft::ST7701RGBDisplay`): an ST7701S on a 16-bit RGB interface of an ESP32-S3, driven with the LCD driver of the framework and no display library. It supplies a framebuffer in PSRAM. Tested on a ZX2D10GE01R-V4848 (round 480x480)
- Added the display adapter `ILI9341_SPI_display.h` (`craft::ILI9341Display`): an ILI9341 (240x320) on SPI, driven with the framework's SPI library and no display library. Tested on an ESP32-WROVER-B
  - On an ESP32 it sends with DMA by default, with two transfer buffers and the SPI driver of the ESP32 framework. A full redraw of 320x240 at 40 MHz took 45.8 ms (21.8 fps) with DMA and 74.8 ms (13.4 fps) without (ESP32-WROVER-B)
- `GC9A01_SPI_display.h` has the same DMA code for an ESP32 and the same new constructor argument `dma` . Waveshare ESP32-S3-LCD-1.28-B at 80 MHz: a full redraw took 29.8 ms (33.6 fps) with DMA and 43.1 ms (23.2 fps) without
- Fixed: on an ESP32 with PSRAM enabled, the transfer buffers were allocated in the PSRAM, from which the SPI hardware cannot send with DMA. With the LovyanGFX adapter a full redraw of 320x240 took 71.5 ms on an ESP32-WROVER-B. The buffers now come from internal RAM, and it takes 45.6 ms
- Added dirty areas (issue #67): `DisplayObject::dirty(x, y, w, h)` redraws one area of an object, with its children inside that area, instead of the whole object
  - Changed: `addChild` redraws only the child, and `removeChild` redraws only the areas where the child and its children were drawn. Before, both redrew the parent and all its children
  - Added `DisplayObject::moveChildBefore`, and implemented `addChildBefore`, which was declared only. These, `addChild` and `removeChild` take `redraw = false` for a change that alters no pixel
  - `World` no longer redraws its whole view when characters pass each other or when a character is added or removed. `World` and `TileMapLayer` redraw only the area of a placement that is added or removed
  - Fixed: a child that was drawn outside the bounds of its parent was not erased when it was removed
  - Fixed: an object without a width or height was given an area of 2 x 2 pixels
- Added the repeats of an animation to `LayeredSprite` (issue #79). An animation plays the number of passes in `SpriteAnim::repeats` (0 = forever), and then stays on its last frame. Before, every animation looped forever
  - `isFinished()` is true when the last frame has been shown for its full duration, until `animation()` or `seek()` is called. `resume()` does not play a finished animation again
  - `repeats(count)` replaces the number in the data until the next call of `animation()`
  - Added `AnimationDirection::PingPongReverse` (last frame to first frame and back). `layered-sprite.lua` exported it with a name that did not exist. `layered_sprite_to_h.py` accepts it as `pingpong-reverse`
  - Changed: `animation()` starts the new animation at the start of its first frame and redraws the sprite. Before, it kept the time that the old frame had been shown, and a sketch had to call `dirty()`
  - Fixed: `advance` and `seek` calculated the time that is left after a frame wrongly, so a time longer than one frame ended on the wrong frame
  - Fixed: crash in `advance` and `seek` when the sprite has no active animation, and wrong frames in an animation of more than 127 frames
  - Fixed: `animation(name)` and `animationIndex(name)` also accepted a name that only starts with the name of an animation ("Standing" gave "Stand")
  - Fixed: `layered-sprite.lua` failed on a drawing without tags
  - `layered-sprite.lua` writes at most 255 repeats and prints a warning for a higher number, and `layered_sprite_to_h.py` gives an error
  - `examples/011-layered-sprite` plays the three animations of the ninja in turn, and also runs on a Teensy
- Changed: `LayeredSpriteData::paletteCount` is the number of palette entries minus 1, as in a `Pixmap`. A palette of 256 colors did not fit in its 8 bits, and the exported header did not compile. `layered-sprite.lua` and `layered_sprite_to_h.py` write the new value. In a header that was exported before, subtract 1 from `.paletteCount` or export it again: the compiler does not report the old value. The SDK does not read this field yet, so a sprite with the old value is drawn correctly
- Changed: `LayeredSprite::position(dt, advance)` is now two methods, `seek(time)` (from the start of the animation) and `advance(dt)` (from the current frame). The old name hid `DisplayObject::position(x, y)`, so `sprite->position(x, y)` set the time of the animation instead of the place of the sprite
- Changed: `PlySprite` is now `LayeredSprite`, and the names of its data lost "Ply": `LayeredSpriteData` (was `PlySpriteData`), `SpriteAnim`, `SpriteFrame`, `SpriteLayer` and `SpritePart`. The Aseprite script is now `layered-sprite.lua` and the example is `examples/011-layered-sprite`. A header that the old script exported must be exported again, or the names in it changed by hand
- `pixmap_to_h.py` can write a pixmap with a palette (`i-auto` in the name of the image), reads images that have a palette or a transparent color, and can convert one image named on the command line
- Color functions that were defined in the display and data code are now in the color headers, where sketches can use them too
  - `Color.h`: `alphaFloat` (0-255 to 0.0-1.0), `alphaMultiply` and `alphaUnion` (arithmetic on two 8-bit alphas)
  - `Color8888.h`: `blendOver888` and `blendOver8888` (an ARGB pixel over an opaque pixel, or over a pixel with alpha, with integers), `blendSpanOver888` and `blendSpanOver8888` (the same for a run of pixels), `multiplyAlpha` and `lerp888`
  - `Color565.h`: `to565Swapped`
  - Fixed: `blend8888` did not use the alpha of either color and returned an alpha of 0. It now draws the first color over the second, with the alpha of the first multiplied by the alpha argument
  - Fixed: `blend888` and `blendPrepared888` gave the color to draw over, not the color to draw, at full alpha (the opposite of their description and of `blend565a8`), and did not reach either color exactly. `PixelStack::flatten`, which passed the two colors in the other order, gives the same result as before
  - Fixed: `blend565a5`, `blend565a8` and `blendPrepared5565` gave 31/32 of the color to draw at full alpha (white over black gave `0xf7be`). Full alpha now gives the color itself
  - `alpha8bit` now rounds to the nearest value (it rounded down, so 0.999 gave 254). `IDrawable::alphaToByte` is removed: use `alpha8bit`
- Added `Display::doubleBuffer`: two transfer buffers used in turn, so that an adapter can send one block (for example with DMA) while the next is rendered. Added `Display::swapBytes`: RGB565 pixels stored with the high byte first
  - The LovyanGFX adapter uses both by default. A full redraw of a 240x240 display on SPI at 80 MHz took 28.5 ms with DMA and 37.3 ms without (ESP32-S3)
- The adapters are now in two subfolders, `extras/adapters/display` and `extras/adapters/audio`. A project that had `extras/adapters` on its include path must name the subfolders it uses instead
- Added a display adapter for Adafruit's display drivers (Adafruit GFX, `Adafruit_SPITFT`): `extras/adapters/display/Adafruit_SPITFT_display.h` (tested on the Waveshare ESP32-S3-LCD-1.28-B). It sends with DMA if the Adafruit GFX library is compiled with `USE_SPI_DMA`
- Removed the compile-time option `CRAFTMICRO_USE_DMA`, which nothing used
- Added a display adapter for the LovyanGFX library: `extras/adapters/display/LovyanGFX_display.h` (tested on the Waveshare ESP32-S3-LCD-1.28-B). `extras/adapters/README.md` compares the adapters
- Added a display adapter for GC9A01 displays on SPI that needs no display library: `extras/adapters/display/GC9A01_SPI_display.h` (tested on the Waveshare ESP32-S3-LCD-1.28-B)
- Added audio: `AudioSource` and `AudioOutput` base classes (`audio/Audio.h`), and audio adapters in `extras/adapters`
  - The audio outputs play 24000 frames per second unless the sketch passes another rate
  - `examples/013-benchmark-music` draws the benchmark scene at 30 frames per second while music plays. The music is "Napping on a Cloud" by congusbongus (CC0)
  - `Teensy3DacAudio` can use the DAC's internal 1.2 V reference (second constructor argument), which gives a line-level output and keeps supply noise from a display out of the audio
  - `XmMusic` has a volume (`volume`), can play once or repeat (`repeat`, `isFinished`), and by default sets the music's own volume back when it repeats (`resetVolumeOnRepeat`)
  - `Teensy3_DAC_audio.h`: output on the two DAC pins of a Teensy 3.5 or 3.6
  - `ESP32_USB_stream_audio.h`: sends audio over USB to a computer, for boards without audio hardware
  - `libxm_music.h`: plays XM, MOD and S3M music from flash with [craftmicro-libxm](https://github.com/craftmicro/craftmicro-libxm)
  - `libxm_sfx.h`: plays sound effects made from WAV files, mixed with music (`XmSfx`). The music can be replaced while effects play. Needs craftmicro-libxm 0.3.0 or newer
  - The images in `examples/resources` (`napping_on_a_cloud.h`, `sfx.h`) are made again for craftmicro-libxm 0.3.0, whose default options changed to use less RAM. Images made with an older version are rejected (`isValid()` is false)
  - Adaptive music in `XmMusic`: a description file next to the module names layers (channels), mixes (which layers are heard) and sections (parts of the song that repeat until the sketch asks for another). `mix`, `channelVolumes` and `section` change them while the music plays, at once or at the next row, beat, bar or pattern, with an optional fade. Needs craftmicro-libxm 0.4.0
  - `XmMusic::volume` takes an optional fade time, and `XmMusic::restart` starts the music again
  - `XmSfx::changeMusic` fades out the music that is playing and then starts other music, without waiting in the sketch
  - Changed: `XmMusic` keeps its position and its mixer when an output starts with the sample rate the music already has. Before, notes that were sounding were cut
  - `examples/014-sound-effects` plays five effects (all CC0) over the music: a loop, repeats at a rising pitch, panning that moves, a pitch that changes while the effect plays, and replacing the music
  - `examples/015-adaptive-music` goes through four sections of a song, and four mixes in one of them, and shows on the display which section and mix play
- The `scripts` folder moved to `extras/scripts`
- Display adapters are now in `extras/adapters` (not compiled with the SDK)
  - `examples/TFT_eSPI_display.h` moved there. Its class is now `craft::TFTeSPIDisplay`
  - Added `ILI9341_t3_display.h` for an ILI9341 display on a Teensy
- Removed the global type name `ILI9341_t3_font_t` (an alias of `craft::packedbdf_t`), which conflicted with the ILI9341_t3 library
- Fixed: `BumpFilter` read the wrong part of its normal map when only part of the object was redrawn
- Fixed: when the first child of the stage was a mask, no child of the stage was drawn
- Changed: `DisplayObject::mask` and `DisplayObject::alpha` are now setter and getter pairs, like `x` and `visible`. Write `object->mask(MaskType::mask)` and `object->alpha(0.5)`, not `object->mask = ...` and `object->alpha = ...`. Setting a different value redraws the object (and, for `mask`, its parent). Before, a changed alpha was not drawn until something else redrew the object, and a mask that became a normal object left part of its parent hidden
- `examples/resources/normalmap.h` converted from Tilemap to Pixmap
- Finished replacing Tilemap with Pixmap
  - `extras/scripts/images/tilemap_to_h.py` is now `pixmap_to_h.py` and writes a `craft::PixmapData` header. `tilemap_editor.py` is now `pixmap_editor.py`
  - `examples/resources/gui_controls.h` and `gui_icons.h` are now Pixmaps
  - Fixed: the image script ignored `.jpeg` files, and wrote a transparent color for RGB888 that did not compile
- Fixed: reading an RGB565 pixel as 32-bit color (`get565as8888`, used by `Pixmap`) set two bits of blue from the green value and left the two lowest bits of green at 0
- Fixed: An object set to not visible stayed on the display
- Fixed: Gradients were drawn in the wrong position when only part of the box was redrawn
- Fixed: One wrong pixel of a gradient to the right of an opaque object above it
- Fixed: An object that moved off the display caused its last area to be redrawn every frame
- Fixed: `examples/TFT_eSPI_display.h` did not compile when included before `using namespace craft`
- Fixed: `Text` never finished calculating its size when a word was wider than the text area. The word is now split
- Fixed: `Text` drew characters from memory after the end of its string when the last line was taller than the line height
- Fixed: Crash when a `Text` object was rendered before its text was set
- Fixed: `Text` kept the old line height and size after its font was changed
- Fixed: A linear gradient that starts inside its box drew the first color up to the second stop
- Fixed: A false release reading while a button was down sent `down` twice with no `up` between them
- Fixed: Examples `004-button` and `010-fonts` did not compile
- Adding missing `skipPixel` method to `Sprite`
- Created Pixmap as a generic image format
  - Replace Tilemap with Pixmap
  - Create Aseprite script to export palette and non-palette pixmaps
- Start tile maps and prefabs (for tiled level building)
  - Changed: the data class `Map` (`data/Map.h`) is now `TileMap` (`data/TileMap.h`), and the draft display object `World` (`display/World.h`) is now `Map` (`display/Map.h`)
- Fixed: Recycled objects were deleted instead of re-used (`CRAFTMICRO_OBJECT_REUSE` had no effect)
- Fixed: Pixmaps with a 256 color palette
- Fixed: Wrong colors where more than 16 objects overlap
- Fixed: RGB888 displays with a pixel scale above 1
- Fixed: Crash when creating an `App` without a display
- Fixed: Pixmap did not compile for Teensy
- Unit tests cover rendering, pixmaps and the memory pool
- **Changed (breaks sketches that include these files by path):** `App.h` and `Messenger.h` moved from `display` and `Tween.h` and `Easing.h` from `physics` to the new folder `core`, and the folder `physics` is removed. A sketch that includes `CraftMicro.h` needs no change
- **Changed:** the SDK's source tests the platform in one place, `Common.h`, which defines `CRAFTMICRO_PLATFORM_ESP32`, `CRAFTMICRO_PLATFORM_TEENSY`, `CRAFTMICRO_PLATFORM_OTHER` and what the platform has (`CRAFTMICRO_ANALOG_READ_BITS`, `CRAFTMICRO_HAS_DMA_HEAP`, `CRAFTMICRO_HAS_INPUT_PULLDOWN`, `CRAFTMICRO_HAS_INPUT_DISABLE`). A build flag can override each of the last four
- **Changed (breaks existing sketches):** getters and setters have one name without a `get` or `set` prefix
  - `App::setRenderFPS` is now `renderFPS(fps)`, and `renderFPS()` reads it
  - `XmMusic`: `volume`, `repeat`, `resetVolumeOnRepeat`, `section`, `mix`, `meter`, `adaptive`, `channelVolume`, and `channelVolumes` (was `setChannels`)
  - `XmSfx`: `volume`, `music`, `pitch`, `volumePan`. `AudioSource::setSampleRate` is now `sampleRate(rate)`
  - `TileMap::getPlacement` is now `placement`. `Sprite::getAnimationIndex` is now `animationIndex`
  - `Vector2F`: `added`, `subtracted`, `normalized`, `rotated` (were `getAdded` and so on). `IDrawable`: `calcColor`, `calcAlpha`
- **Changed (breaks existing sketches):** `Input` now takes its values from input devices, and supports analogue axes and motion (trackball, mouse) as well as buttons
  - A device is a subclass of `InputDevice`. `PinButton`, `PinAxis` and `PinJoystick` (`input/PinInput.h`) read the processor's pins
  - A sketch adds a device with `addDevice` and connects its outputs to identifiers of its own with `mapAxis`, `mapMotion` and `mapButton`
  - `axis` returns the calibrated position of an axis from -1.0 to 1.0 . A device shapes its own axes: rest position, travel, dead zone, sensitivity and direction (`calibrateCentre`, `range`, `deadZone`, `sensitivity` and `invert` of `PinAxis` and `PinJoystick`, which use the shared `AxisCalibration`). `sensitivity` is from -1.0 to 1.0: above 0 the value rises quickly near rest and flattens, below 0 it stays low for longer and rises towards the end. `motion` returns the movement that was added up since it was last cleared. `button` returns the debounced state of a button
  - `PinKey` is a button with only the actions down, click and up. The click is sent when the key goes down, and a held key repeats (`repeat(repeatPeriod, firstRepeatPeriod)`; up, down and click are sent for each repeat). A device marks such an output with `InputDevice::buttonIsKey`. `examples/020-key` makes a box jump with each click of a key
  - `PinDPad` is a joystick or direction pad made of switches (a D-pad, a digital joystick, a five-way switch). It gives the outputs of a `PinJoystick`: two axes that are at rest or at an end, and the centre switch as button 0, with the four directions also as buttons 1 to 4. A diagonal is reduced to 0.707 on both axes unless `scaleDiagonals(false)` is called. `keys(true)` makes the four direction buttons keys, with `repeat(repeatPeriod, firstRepeatPeriod)`; the centre switch stays a normal button. `examples/021-dpad` moves a box with the axes, and `examples/022-dpad-keys` moves it in steps with the events of the direction keys
  - `PinMatrix` reads a matrix of switches (a keypad or a block of buttons whose pins are rows and columns, without a ground pin) by scanning: it drives one row pin low at a time and reads the column pins, at most every 2 ms. Each switch is one button output (row x columns + column), a normal button or a key after `keys(true)`. In a matrix without diodes, three closed switches at the corners of a rectangle make the fourth read as closed; the device then leaves those four as they were (`diodes(true)` turns this off). It has no standard events. `examples/024-matrix` shows one box for each button of a matrix
  - `Input::addDevice(device, mapStandardEvents = true)` now also maps the device to the built-in input events in the usual way for its kind of control (`InputDevice::mapStandardEvents`), in place of the `mapButton`, `mapEvent` and `mapAxisEvent` calls of the sketch; pass `false` for a device whose outputs the sketch maps itself: `PinDPad` and `PinJoystick` send `input_up`, `input_down`, `input_left`, `input_right` and `input_action`, a `PinKey` sends `input_action`, and a `PinButton` sends `input_next` (click), `input_action` (double click) and `input_previous` (hold). It uses the identifiers that `Input::unusedButton` and `Input::unusedAxis` return. `Input` keeps its axes, motion inputs and buttons in linked lists, with an entry made when an identifier is first mapped, so the number of identifiers is no longer limited (any number from 0 to 254); the defines `CRAFTMICRO_INPUT_AXES`, `CRAFTMICRO_INPUT_MOTIONS` and `CRAFTMICRO_INPUT_BUTTONS` are removed. `PinJoystick::repeat` sets the repeat of its standard events. `examples/019-joystick-events`, `examples/022-dpad-keys` and the new `examples/023-button-events` (one button steps through a row of boxes) use it
  - `InputDevice::motion` returns the counts of the device's last `update` and no longer sets them back to zero, so one motion output can be mapped to more than one identifier
  - A motion output is now a movement along one line: `InputDevice::motion(output)` returns one count, and `Input::motion(id, clear)` returns the counts moved (it was a pair, x and y, in reference parameters). A rotary encoder has one motion output, and a trackball or a mouse has two (x, then y), which a sketch maps to two identifiers
  - `mapMotionEvent(motionId, moveType, event, counts = 1)` sends an event for every `counts` that a motion input moves (`MoveType::move`, `move_positive` or `move_negative`), more than once in one update if it moved that far: for example next and previous for each detent of a rotary encoder. `unmapMotionEvent` removes the mappings, and `unusedMotion` gives a free motion identifier
  - `PinEncoder` is a rotary encoder on two pins, with an optional push switch. Its motion output counts one per detent (`stepsPerDetent` 4, 2 or 1 signal changes; `invert`), and it reads the two signals in an interrupt, for at most 4 encoders (a further one, or one after `polled(true)`, is read in `update`). Its standard events are next and previous per detent, action for a click of the switch and back for a hold. `examples/025-encoder` shows it with the events, and `examples/026-encoder-motion` reads the counts with `Input::motion` to set the length of a bar
  - `mapEvent` replaces `map(pin, pinType, clickType, event)`. `mapAxisEvent` sends an event when an axis passes a threshold. The actions of an axis are a `MoveType` (`move`, `move_positive`, `move_negative`, `release`), separate from the `ClickType` of a button. `axisEventRepeat(axisId, repeatPeriod, firstRepeatPeriod)` repeats the events of an axis while it stays past the threshold; `mapAxisEvent` takes the same two periods as optional parameters. `examples/019-joystick-events` moves a box in steps with these events
  - `setActive` is now `active`
  - Removed `setMode`, `setJoyPins`, `setDPadPins` (two of them did nothing), `InputType`, `PinType` and the type `pin`
  - `examples/018-joystick`: an analogue joystick moves a box, and its switch works as the button of `examples/004-button`
- Added the audio adapter `extras/adapters/audio/Teensy4_MQS_audio.h` (`Teensy4MqsAudio`): output on the MQS pins of a Teensy 4.0 or 4.1 (10 right, 12 left), sent with DMA
- `examples/013-benchmark-music` runs on a Teensy 4.0 or 4.1 with MQS audio (display chip select on pin 9). `MUSIC_SAMPLE_RATE` sets its sample rate there
- The SDK now runs on a Teensy 4.1 (tested with `ILI9341_t3_display.h`; times in `MEASUREMENTS.md`)
- Added the input adapter `extras/adapters/input/PS2_trackball_input.h` (`PS2Trackball`): reads the movement of a trackball or mouse with a PS/2 interface, with no library. Not tested on a board yet
- Removed `PixelStack` (`display/Pixel.h`), which the renderer has not used since it draws runs of pixels
- Added vector drawings (design and state in `RASTERISER.md`)
  - `extras/scripts/vector/svg_to_h.py` converts the filled areas of an SVG file to a header with a `craft::ShapeData` (`data/ShapeData.h`): edges that do not cross, each with the fill on its left and on its right. Solid fills only. `build_resources.py` runs it for `.svg` files
  - `Rasteriser` (`graphics/Rasteriser.h`) draws a `ShapeData` one line at a time with anti-aliased lines and quadratic curves, under any matrix
  - `Shape` (`display/Shape.h`) is now the display object for a `ShapeData`: it can be moved, scaled, rotated and mirrored. The earlier `Shape` (an array of points, drawn as its bounding box) is removed
  - `examples/027-shape` turns and scales the Craft Micro icon over a background with a radial gradient
  - A fill can be a linear or a radial gradient (`ShapeGradientData`). The importer reads `<linearGradient>` and `<radialGradient>`, and the rings of a radial gradient can be ellipses. `examples/resources/craftmicro_icon.h` is the icon with its gradient background, and `examples/resources/craftmicro_background.h` is that background alone
  - The importer converts strokes to filled areas (`stroke`, `stroke-width`, `stroke-linecap`, `stroke-linejoin`, `stroke-miterlimit`, `stroke-opacity`, `paint-order`, and `<line>`). `examples/resources/craftmicro_icon_stroke.h` is the icon with its surround as a stroke
  - A `Shape` that changes is redrawn in up to 8 horizontal bands that follow its outline, not in its whole bounding box, so fewer pixels are drawn and sent (`DisplayObject::drawnAreas`, `Rasteriser::bands`). The stage renders its dirty areas in order from the top of the display down. Times in `MEASUREMENTS.md`
  - `Shape::antialias` sets when a shape is drawn with antialiasing: `Antialias::always` (the default), `Antialias::none`, or `Antialias::atRest` (not in a render in which the shape moved, and once more with antialiasing when it has stopped). Without antialiasing a render takes 22% to 35% less time to compose (`MEASUREMENTS.md`, "Quality settings of a `Shape`"). `Rasteriser::antialias` is the switch of the rasteriser
  - A curve is drawn as straight parts within 1/8 pixel of it
  - The importer takes an origin of your own choice, the point that a shape is placed by and turns about: an element named `_origin` in the drawing (the centre of its box; it is not drawn) or a point in the option (`o-120,45.5`)
- Changed: the display converts a line to RGB565 with the new functions `convertSpan565` and `convertSpan565Swapped` (`graphics/Color565.h`), which give the same values as `to565` and `to565Swapped` in less time: red and blue are converted with one multiplication, two pixels per pass. A render of the whole display takes 1.5% to 5.3% less time on a Teensy 4.1 and an ESP32-S3 built with `-O2`, and 9% to 13% less on an ESP32-S3 built with `-Os` (`MEASUREMENTS.md`, "Conversion to RGB565")
- Added `EllipticalGradient` (`display/EllipticalGradient.h`): a gradient for a `Box` whose rings are ellipses, set by a center, two radii and a rotation (`ellipse`), or by `position` and `ratio`. `examples/006-gradient` shows it as a fourth gradient
- Added `graphics/GradientTable.h`: functions that write a run of a linear or radial gradient from a table of 256 colors. A pixel gets the same color in a run that starts at any pixel
- Changed: `RadialGradient` uses the radial run of `GradientTable.h`, whose square root is an approximation (at most 0.44 entries of the table from the exact value). It is 44% faster on an ESP32-S3 and 15% slower on a Teensy 4.1 (`MEASUREMENTS.md`, "Gradients")
- Fixed: a redraw of a part of a `Shape` that started below the top of an edge could give a pixel on that edge a value 1 of 255 away from a redraw of the whole shape
- `CRAFTMICRO_BENCHMARK` can be set with a build flag
- Added the display adapter `extras/adapters/display/Null_display.h` (`NullDisplay`): it discards the pixels, to measure the time of a render without the time to send

## v0.3.0

Craft Micro SDK now supports a user-supplied framebuffer. This can be used with libraries like [GFX Library for Arduino](https://github.com/moononournation/Arduino_GFX) to drive ESP32 displays without graphics RAM, such as the ST7701S. [See an example of this in action](https://github.com/craftmicro/craftmicro-examples/tree/main/ZX2D10GE01R-V4848-PIO).

**Breaking changes**

- Changed display adapter method signatures
- Linebuffer height argument removed from display

**Changes**

- Added support for user-provided framebuffer
- Fixed: Linebuffer size other than 1 not working

**Known bugs**

- GUI library not working

## v0.2.0

Craft Micro SDK now supports a user-supplied display object, giving the user choice of display library to use. It's been tested with Bodmer's [TFT_eSPI](https://github.com/Bodmer/TFT_eSPI) (see [example](https://github.com/craftmicro/craftmicro-examples/tree/main/TTGO-T-Display-PIO)) as well as the [GFX Library for Arduino](https://github.com/moononournation/Arduino_GFX) (see [example](https://github.com/craftmicro/craftmicro-examples/tree/main/ZX2D10GE01R-V4848-PIO)).

**Changes**

- Abstracted display away from library (user now supplies interface)
- Added animated sprite format (and Aseprite script to generate them)
- Fixed text rendering

**Known bugs**

- GUI library not working
- Linebuffer size other than 1 not working

# Craft Micro SDK - current work in progress

Sometimes there are big time gaps in the development of Craft Micro, and it's
difficult to keep track of the current state of the library. This file is for
recording what's currently being worked on (before it gets moved to the
CHANGELOG).

## 25 December 2026

Public properties that change how an object is drawn but do not mark it dirty.
After changing one, the sketch must call `dirty()`, or the change is not drawn
until something else redraws the object. `mask` and `alpha` had the same fault
and are now setters (see the CHANGELOG). These remain:

- `Box::color` and the other public `color` properties of display objects
- `DisplayObject::filters`: adding, removing or replacing a filter, and
  changing a property of a filter that is already in the list

Design notes for a cache of a branch of the display tree (not started):

- Depth is assigned in traversal order, so a branch has one unbroken range of
  depths and can be replaced by one object in the display list
- A parent's `globalBounds` does not include its children. The cache needs the
  union of the bounds of the whole branch
- A dirty parent forces its children dirty, so the cache needs its own
  "out of date" flag, set by `dirty()` of any object inside the branch
- The cache must be filled by a separate render of the branch. The normal
  render mixes the branch with the objects under it, and covers only the
  dirty areas inside the display

## 25 December 2026: tile maps

`TileMap` and `Map` now work (`examples/016-tile-map`). Not done yet:

- Scrolling. `Map::view` redraws the whole Map when the view changes. A
  display with a scroll command, or a cache of the composed cells, could
  avoid that
- An item is drawn inside its own cell, with an offset of -8 to 7 pixels. A
  part of a prefab that spans several cells cannot be moved without losing the
  pixels at the edges of its cells, because the part that leaves one cell is
  not drawn in the next. A tree of two tiles that is moved up gets a gap
  between its tiles, so example 016 moves trees only 2 pixels to the side. One
  attempt drew the top tile twice in the upper cell to fill the gap; it cost
  0.06 ms per cell on the ESP32-S3 and was removed (26 December 2026), because
  the author wants to decide how this should work. A real solution needs offsets of up to a whole tile (16 or more values per axis do
  not fit in the 4 bits of `PrefabItemData::position`), or objects that are
  drawn over the map
- Stamp, Tint and Alpha share `PrefabItemData::transformData`, so an item
  cannot have a tint together with a stamp or an alpha
- `PrefabData` (the size and first tile of each prefab) is written to the
  header but nothing reads it at run time: the grid stores the prefab tiles.
  It is there for placing a prefab into a map while the program runs
- Sections of a map (the removed `TileMap::goToSection`) are not designed
- The grid is constant data. A map that the program changes needs a copy of
  the grid in RAM
- Measured on an ESP32-S3 at 240 MHz with TFT_eSPI (240x240 GC9A01 on SPI at
  80 MHz): a full redraw of example 016 (a 180x240 Map and the panel) takes
  26.6 ms. The transfer of the pixels is the largest part of that. With the
  view on two groups of tinted trees it takes 27.7 ms

## 24 December 2026

Unfinished code, found while the documentation comments were being written.
None of these causes a fault now, because nothing uses them. (Five real faults
from the same search are fixed; see the CHANGELOG.)

- `Menu::remove` (`display/gui/Menu.h`) is declared but has no implementation
- `Light::_a` is calculated by `update()` but `calc()` does not use it
- `Borders::inset`, `PlySpriteAnim::repeats` and `packedbdf_t::cap_height` are
  not read by any SDK code. `Font` checks `packedbdf_t::unicode` but returns 0
  either way
- `Style`'s `panelBackgroundColor`, `panelBorderColor` and
  `panelHighlightColor` each have two values, and only
  `panelBackgroundColor[0]` is read

## 14 May 2025

I am fixing the Aseprite lua script tha reads back pixmaps. Working through the
github project. See the one that is in progress. The lua script being worked on
is the one in Aseprite scripts folder. Once fixes are made it needs to be copied
back to the repo.

## 13 May 2025

Looks like I have been swapping out TilemapData with Pixmap, since a Tile Map
is a known 'thing' in game development and the name of the data structure was
confusing.

At this point I am testing with the following project:
D:\Projects\craftmicro\sdk-testing\TTGO-T-Display-S3-PIO

Build/upload is fine. Run is failing.
The device resets on every frame.

Comment out the sprite and render the background only.
- This works

Next look at code for Sprite and check if Pixmap data is processed correctly.
- I see that there are already serial debugs in the code to check this :)
- Needed to delay longer after setting up serial to allow monitor to start. Min 5 seconds.
- Pixmap looks correct. Output:
Sprite::set
width: 12.00
height: 19.00
tileIndex: 0
Palette length: 6
PixelFormat: 6
- Pixel format 6 is...
        // This is a 32-bit field
        //      pixelFormat[0] reserved
        //      pixelFormat[1] reserved
        //      pixelFormat[2]
        //          The size of the palette minus 1 (0-255)
        //      pixelFormat[3]
        //          The lowest 7 bits (pf & 0x7F) are the pixel color format (see PixelFormat)
        //          If the MSB is set (pf & 0x80) the pixmap is indexed and uses a palette.
        //          Grayscale pixel formats are never indexed.
- Pixel format is ARGB8888
- MSB of color format is set, so palette is used
- Palette colors are as follows:
0        0x00,0x00,0x00,0x00
FF3E2626 0xff,0x3e,0x26,0x26
FFFFFFFF 0xff,0xff,0xff,0xff
FF782626 0xff,0x78,0x26,0x26
FF96D4D4 0xff,0x96,0xd4,0xd4
FF597896 0xff,0x59,0x78,0x96
1x color left over. Oops. I see what the problem is: The size of the palette MINUS ONE
0xff,0xb4,0x26,0x26
- Added one to palette size when reading pixmap data. Now palette is:
0
FF3E2626
FFFFFFFF
FF782626
FF96D4D4
FF597896
FFB42626 0xff,0xb4,0x26,0x26

Now let's uncomment the display code again
- Still resetting every frame. Doh.

Now let's check if pixels can be accessed properly
- Load sprite and check pixel 0,0
- Reading the single pixel at 0,0 (index 0) crashes it. Let's find out why
- Accessor is correct: 1107442968 (expecting: 1107442968) get8888as8888
- Bits is INCORRECT at: 4
- And so palette accessor is also incorrect: 1107443024 (expecting: 1107443012)
- Rewrite logic to calculate bit width

Rewrite palette index accessor to use arbitrary bit width
- Removed call to find the accessor based on n^2 bits (because 3 is not in that set)
- Wrote method to grab any value from stream of data based on bit width
- IMPORTANT: Will not be fast because is sacrificing speed for compact file size

Now let's try and read pixel 0,0 again
- Still resetting every frame

Let's debug the accessor
- Looks like we are trying to access a null pointer (pixmapData)
- We never store an internal pointer to pixmapData, doh!
- Now get pixel 0,0 is working

Now let's uncomment the display code again
- Ok, now it's not resetting, but it's also not displaying anything...
- Had forgotten to set result of the palette lookup
- It's now displaying... something... vaguely dog-like

Now rendering once and checking each pixel
- Let's look at the raw data
- The LUA script is not correctly packing the pixels

Let's analyse the pixels
- There are 12x19 pixels. At 3bpp that's 684 bits. Which fits in 86 bytes
- The data generated by the script only has 27 bytes
- The packing algorithm is very flawed

Rewrite packing algorithm
- Now seems to have correct number of bytes
- Rebuild the .h file for dogmatix
- Now it's still rendering incorrectly. Sigh
- What we are after is
011000111000
111100111100
112300012100
- What we are getting is
40000001
- Updated algorithm. Now looks correct

Now let's uncomment the display code again
- Looks most correct now
- I believe teh script is generating the correct pixel data now, but reading is incorrect for pixels that cross the byte boundary
- Checking it out

Now totally working with Pixmap

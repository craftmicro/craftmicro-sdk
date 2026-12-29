# Craft Micro SDK - current work in progress

Sometimes there are big time gaps in the development of Craft Micro, and it's
difficult to keep track of the current state of the library. This file is for
recording what's currently being worked on (before it gets moved to the
CHANGELOG).

Frame times measured on boards are not kept here: they are in
`MEASUREMENTS.md`.

## 30 December 2026: vector rasteriser (design)

The design and plan for a vector rasteriser are in `RASTERISER.md`. Nothing is
implemented yet, and the design is still being discussed.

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

## 26 December 2026: dirty areas (issue #67)

A display object can ask for the redraw of one area: `dirty(x, y, w, h)`, in
the coordinates of the object. The flag `_dirty` and the area together give
three states: clean (flag false), wholly dirty (flag true, area empty) and
partly dirty (flag true, area not empty). `Stage::_traverse` adds the area of a
partly dirty object to the dirty areas of the stage and does not force its
children dirty. The children are still redrawn inside the area, because the
stage draws every object that is in a dirty area. The area is in a struct
(`DisplayObject::PartialDirty`) that is allocated at the first call, so an
object that never uses it pays 4 bytes for the pointer.

Changed with it:

- `addChild` redraws only the child, and `removeChild` redraws only the areas
  where the child and its children were drawn (kept in the same struct of the
  parent, in stage coordinates). Before, both made the parent dirty, which
  redrew every child. A removed child that was drawn outside the bounds of its
  parent was not erased before
- `addChildBefore` (now implemented) and `moveChildBefore`. `addChild`,
  `addChildBefore`, `moveChildBefore` and `removeChild` take `redraw = false`
  for a caller that knows no pixel changes
- `World` moves characters in the list of children without a redraw, and adds
  or removes a character without a redraw of the layers
- `TileMapLayer` and `World` redraw only the bounding box of a placement that
  is added or removed
- `ClipRect::set(Rect*)` made a rect of 2 x 2 pixels from a rect without a
  size, so a container without a size was in the display list

Not done yet:

- One area per object: two small areas far apart become one large area
- The areas of removed children are also merged into one rectangle per parent
- `visible(false)` and a change of alpha or filters still redraw the whole
  object
- Other objects could use an area (a `Text` whose last characters change, a
  `LayeredSprite` whose frame changes only one layer). None does yet
- Not measured on a board

## 26 December 2026: World (characters in depth order)

`World` (`display/World.h`, `examples/017-world`) draws all layers of a
`TileMap` and holds characters, which are any `DisplayObject`. One layer is
the character layer: its placements and the characters are drawn in the order
of their depth lines. Layers under it are behind the characters and layers
over it are in front (steps 2 and 3 of the plan).

How it works: `World` keeps the characters sorted by depth line. For K
characters it has K + 1 `TileMapLayer` objects for the character layer, with
one character between each two in the list of children. Before each render
it gives each of those objects a range of depth (`TileMapLayer::parts`), and
the object draws only the placements in its range. The first also draws the
grid of the layer.

Not done yet:

- Characters are not clipped to the view of the `World`. The stage has no
  clipping of children to a parent. Example 017 adds its panel after the
  `World`, so the panel covers a character that leaves the view
- Nothing is redrawn because the order changes (see the next section). The
  argument for this: the order of two objects matters only where they overlap,
  and it changes only when a character has moved, which redraws the area where
  that character was and the area where it is. `World` has no method to change
  the depth offset of a character after `addCharacter`. If one is added, it
  must call `dirty()` on the character, because the character has not moved
- Each of the K + 1 objects of the character layer covers the whole view. In
  a dirty area the stage asks each of them for every line, and all but the
  first are blended over the line, also where they have no pixels. With many
  characters this needs a way for `renderSpan` to report an empty run
- A prefab has one depth line. An object that a character can walk under or
  through (a bridge, an arch) must be split by the author: the part behind in
  the character layer, the part in front in a layer over it
- No collision: nothing stops a character from walking through a placement
- `LayeredSprite::animation(index)` does not redraw the sprite. Example 017
  calls `dirty()` after it
- `layered_sprite_to_h.py` makes a `LayeredSpriteData` from tiles of an
  image. `LayeredSprite` draws no partial alpha, so the script makes every
  pixel opaque or transparent
- Not measured on a board: the time of a frame in which the character moves

## 26 December 2026: tile map layers, prefabs as objects

The tile map format was changed so that characters can later be drawn between
the parts of a level, and so that tiles and prefabs can be at any pixel
position. Step 1 is the format, and steps 2 and 3 are `World` (see below).

Done in step 1:

- A `TileMap` has layers (`TileMapLayerData`). A layer has a grid, placements,
  or both. The cells of a grid have no offsets any more
- A prefab is a list of items with a pixel position from its origin
  (`PrefabData`, `TileItemData`). The origin is at the left edge and on the
  depth line of the prefab, which is its bottom edge unless the description
  gives `depth`
- A placement (`PlacementData`, 8 bytes) is a prefab at a pixel position, with
  an optional horizontal flip and an effect. The placements of a layer are
  sorted by y (the depth line) and are drawn in that order
- Effects (stamp, tint, alpha) are in a table (`TileEffectData`), so they can
  be combined and items that look the same share one entry
- Placements can be added and removed at run time. An added placement costs 12
  bytes of RAM. Removing a placement that is in flash memory sets one bit in a
  bit field that is allocated at the first removal
- The display object `Map` is now `TileMapLayer` and draws one layer
- The converter stores a `place` step in the cells of the grid when that draws
  the same picture, and as a placement otherwise (an offset, a flip, an effect,
  `"object": true`, or a layer with `"objects": true`)

Not done yet:

- To find the placements of a line, `TileMap::blendPlacements` searches the
  sorted list for the range of y that can reach the line (`maxAbove` and
  `maxBelow` of the prefab map), and then tests every placement in that range,
  whatever its x position. A wide map with many placements in the same rows
  needs an index by x as well
- One tall prefab makes `maxAbove` large for all prefabs, which makes that
  range larger for every line
- A position of a placement is 16 bits, so a map is at most 32767 pixels in
  each direction where it has placements
- Scrolling. `TileMapLayer::view` redraws the whole object when the view
  changes. A display with a scroll command, or a cache of the composed cells,
  could avoid that
- The `Wrap` transform (an offset that wraps around inside a cell, for a
  repeating pattern such as water) was removed with the offsets of cells. It
  can come back as an option of a tile stack if it is needed
- Sections of a map (the removed `TileMap::goToSection`) are not designed
- The grid is constant data. A map whose cells the program changes needs a
  copy of the grid in RAM
- Measured on a Teensy 3.6 with an ILI9341 (320x240): a full redraw of example
  016 (a 240x240 layer and the panel) takes 66.98 ms. The format before this
  change took 70.27 ms on the same board, with fewer moved trees. Earlier
  measurement of the old format on an ESP32-S3 at 240 MHz with TFT_eSPI
  (240x240 GC9A01 on SPI at 80 MHz): 27.5 ms. The new format is not measured
  on that board yet

## 24 December 2026

Unfinished code, found while the documentation comments were being written.
None of these causes a fault now, because nothing uses them. (Five real faults
from the same search are fixed; see the CHANGELOG.)

- `Menu::remove` (`display/gui/Menu.h`) is declared but has no implementation
- `Light::_a` is calculated by `update()` but `calc()` does not use it
- `Borders::inset`, `SpriteAnim::repeats` and `packedbdf_t::cap_height` are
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

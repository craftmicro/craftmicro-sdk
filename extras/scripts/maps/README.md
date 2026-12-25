# Generate a tile map

`tilemap_to_h.py` converts a description of prefabs and a tile map, written as
a JSON file, to a C header. The header holds the two parts of a level that are
not pictures: the prefab map (`craft::PrefabMapData`: prefabs, tile stacks and
effects) and the layers (`craft::TileMapData`). The third part, the tilesheet,
is a Pixmap that `../images/pixmap_to_h.py` makes from the same image.

```bash
python3 tilemap_to_h.py town.json            # writes town.h next to town.json
python3 tilemap_to_h.py town.json out/town.h
```

It needs Pillow (`pip install pillow`), which it uses to read the tilesheet
image: it needs the number of tiles, and which tiles have transparent pixels.

In the sketch:

```cpp
#include "display/TileMapLayer.h"
#include "town_tiles.h"   // from pixmap_to_h.py: town_tiles
#include "town.h"         // from tilemap_to_h.py: town_prefabs and town_map

craft::TileMap* tileMap = new craft::TileMap(&town_tiles, &town_prefabs, &town_map);
// One display object for each layer: layer, then position and size on the stage
craft::TileMapLayer* ground = craft::TileMapLayer::Create(tileMap, TOWN_LAYER_GROUND, 0, 0, 240, 170);
ground->view(64, 48);     // pixel of the tile map at its top-left corner
app->stage->addChild(ground);

// A placement can be added and removed while the program runs. The position is
// the left edge and the depth line (by default the bottom edge) of the prefab
uint32_t id = ground->addPlacement(TOWN_PREFAB_TREE, 100, 80);
ground->removePlacement(id);
```

`examples/016-tile-map` is a complete sketch, and
`examples/resources/tiny_town/tiny_town.json` is its description.

## The description

```json
{
    "name": "town",
    "tilesheet": { "image": "town_tiles.t-16x16.p-ARGB8888.i-auto.png", "tileSize": [16, 16] },
    "tiles": { "grass": 0, "tree_top": 4, "tree_bottom": 16 },
    "prefabs": {
        "tree": [
            ["tree_top"],
            ["tree_bottom"]
        ]
    },
    "map": {
        "size": [40, 30],
        "layers": [
            { "name": "ground", "steps": [
                { "fill": "grass" },
                { "place": "tree", "at": [[3, 4], [10, 7], [12, 7, 5, -3]] }
            ] }
        ]
    }
}
```

| Key | Content |
| --- | --- |
| `name` | The start of the names in the header (`town_prefabs`, `town_map`, `TOWN_MAP_WIDTH`). Without it, the name of the file is used |
| `tilesheet` | The image of the tilesheet (a path from the folder of the description) and the size of one tile in pixels. Tiles are numbered from 0, row by row from the top-left |
| `tiles` | Optional names for tile numbers, to make the rest of the file readable |
| `prefabs` | The prefabs: objects made of several tiles |
| `map` | The size of the map in cells, and its layers. Layer 0 is at the bottom |

The header defines `<NAME>_LAYER_<LAYER NAME>` for each layer that has a name
and `<NAME>_PREFAB_<PREFAB NAME>` for each prefab. Their values are the
numbers that `TileMapLayer::Create` and `addPlacement` need.

### Items and cells

An **item** is one tile of the tilesheet. It is written as a tile number, as a
tile name, or as an object when it is changed:

```json
{ "tile": "roof", "flipX": true, "flipY": false, "rotate": 90, "offset": [2, -30] }
```

The tile is flipped first, then rotated clockwise (`rotate` is 0, 90, 180 or
270; 90 and 270 need square tiles), then moved by `offset` (x and y in pixels,
any whole numbers). An item with an offset can be used in a prefab and in a
`place` step, and not in the other steps, because the cells of a grid have no
offsets.

Three more options are the effect of the item:

| Option | Effect |
| --- | --- |
| `"stamp": "#rrggbb"` | The shape of the tile in one color: every pixel gets this color and keeps its alpha. Use it for a shadow or a silhouette |
| `"tint": { "color": "#rrggbb", "amount": 0.4 }` | Moves the color of every pixel toward this color. The amount is from 0.0 (no change) to 1.0 (this color). The alpha of the pixels is kept |
| `"alpha": 0.5` | Multiplies the alpha of every pixel, from 0.0 (not drawn) to 1.0 (no change) |

They are applied in the order stamp, tint, alpha. `alpha` can be used with
`stamp` or with `tint`. `stamp` and `tint` cannot be used together, because
both set the color.

A **cell** is one item, a list of items that are drawn over each other (the
first is at the bottom), or `null` for an empty cell.

### Prefabs

A prefab is a list of rows of cells:

```json
"tree": [
    ["tree_top"],
    [{ "tile": "tree_bottom", "offset": [0, -2] }]
]
```

or an object with the rows and an option:

```json
"tree": { "cells": [["tree_top"], ["tree_bottom"]], "depth": 30 }
```

`depth` is the position of the depth line of the prefab, in pixels from the
top of its cells. The default is the bottom edge of the cells. The depth line
is the line where the object touches the ground. Placements are drawn in the
order of their depth lines, so an object that is lower on the screen is drawn
over one that is higher.

The cells give each item its position inside the prefab, and the offset of an
item moves it from there by any number of pixels. A `null` cell of a prefab is
left as it was when the prefab is stored in a grid.

### Layers and steps

A layer is `{ "name": "ground", "steps": [...] }`. It has a grid of cells and a
list of placements. A placement is a prefab at a pixel position; it is not
aligned to the cells. `TileMapLayer` draws the grid first and then the
placements over it.

Each layer starts empty and is built by its steps, in order. A step adds to
what a cell already holds, so a bush placed on grass is drawn over the grass.
With `"replace": true` a step replaces what the cell holds. Positions and
rectangles are in cells, and a rectangle is `[x, y, width, height]`. Parts
outside the map are ignored.

| Step | Effect |
| --- | --- |
| `{ "fill": item or prefab, "rect": [...] }` | Sets every cell of the rectangle (the whole layer without `rect`). Replaces what the cells hold. A prefab is repeated |
| `{ "place": item or prefab, "at": [[x, y], ...] }` | Places the item, or the prefab with its top-left corner, at each position |
| `{ "ninepatch": [nine items], "rect": [...] }` | Fills the rectangle from nine tiles: top-left, top, top-right, left, centre, right, bottom-left, bottom, bottom-right |
| `{ "scatter": [items], "chance": 0.1, "seed": 1, "rect": [...] }` | Places one of the items, chosen at random, in the given share of the cells. The same seed gives the same result every time |

`fill`, `ninepatch` and `scatter` always write to the cells of the grid.

A `place` step writes to the cells of the grid when that draws the same
picture, because cells are the fastest to draw and use the least flash memory.
Otherwise it adds a placement. It adds a placement when any of these is true:

- A position has a pixel offset. A position is `[column, row]` or
  `[column, row, x offset, y offset]`, with the offsets in pixels
- An item of the prefab, or the item itself, has an `offset`
- The step has `"flipX": true`, which mirrors the whole prefab inside its
  bounding box
- The step has `stamp`, `tint` or `alpha`, which is then the effect of the
  whole placement. It is applied after the effects of the items
- The step has `"object": true`
- The layer has `"objects": true`, which makes every `place` step of the layer
  add placements

Placements are always drawn over the grid of their layer, also over cells that
a later step writes.

## What the script does with the data

- An item with only transparent pixels is left out, and so is every item of a
  cell that is under an item which covers the whole cell with opaque pixels.
  They cannot be seen.
- A cell with one unchanged item is stored as the tile number. Every other
  cell is stored as the number of a tile stack (a list of items). Cells with
  the same items share one tile stack.
- A layer whose cells are all empty is stored without a grid.
- A single item that becomes a placement gets a prefab of its own. Placements
  of the same item share that prefab.
- Effects are stored in a table. Items and placements with the same effect
  share one entry. A description can have 255 different effects.
- The placements of a layer are sorted by the y position of their depth line.
  Placements with the same y keep the order of the description.
- If every cell of a layer is covered by an opaque item, the layer is marked
  as opaque. `TileMapLayer` then tells the stage that it has no transparent
  pixels, and the stage does not draw what is under it.

## Limits

- A cell of a grid cannot be moved. Anything that is not aligned to the cells
  is a placement.
- Only `flipX` mirrors a whole placement. There is no vertical flip or
  rotation of a whole prefab.
- A placement is drawn more slowly than a cell: for every line, every item of
  the prefab is tested. An item or placement with an effect costs one more
  pass over its pixels for each of stamp, tint and alpha.
- The position of a placement is a 16-bit number, so placements must be within
  32767 pixels of the top-left corner of the map.
- Each layer is drawn by its own `TileMapLayer`. Display objects that are added
  to the stage between two of them are drawn between those layers. Drawing a
  character in front of some placements of a layer and behind others is not
  possible yet.

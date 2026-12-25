# Generate a tile map

`tilemap_to_h.py` converts a description of prefabs and a tile map, written as
a JSON file, to a C header. The header holds the two parts of a level that are
not pictures: the prefabs (`craft::PrefabMapData`) and the grid
(`craft::TileMapData`). The third part, the tilesheet, is a Pixmap that
`../images/pixmap_to_h.py` makes from the same image.

```bash
python3 tilemap_to_h.py town.json            # writes town.h next to town.json
python3 tilemap_to_h.py town.json out/town.h
```

It needs Pillow (`pip install pillow`), which it uses to read the tilesheet
image: it needs the number of tiles, and which tiles have transparent pixels.

In the sketch:

```cpp
#include "display/Map.h"
#include "town_tiles.h"   // from pixmap_to_h.py: town_tiles
#include "town.h"         // from tilemap_to_h.py: town_prefabs and town_map

craft::TileMap* tileMap = new craft::TileMap(&town_tiles, &town_prefabs, &town_map);
craft::Map* map = craft::Map::Create(tileMap, 0, 0, 240, 170);  // position and size on the stage
map->view(64, 48);                                              // pixel of the tile map at its top-left corner
app->stage->addChild(map);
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
                { "place": "tree", "at": [[3, 4], [10, 7]] }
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
| `prefabs` | The prefabs, each as a list of rows of cells. A prefab is 1 to 16 cells in each direction |
| `map` | The size of the map in cells, and its layers. Layer 0 is at the bottom |

### Items and cells

An **item** is one tile of the tilesheet. It is written as a tile number, as a
tile name, or as an object when it is changed:

```json
{ "tile": "roof", "flipX": true, "flipY": false, "rotate": 90, "offset": [2, -3] }
```

The tile is flipped first, then rotated clockwise (`rotate` is 0, 90, 180 or
270; 90 and 270 need square tiles), then moved by `offset` (x and y, each from
-8 to 7 pixels). The parts that the offset moves out of the cell are not drawn.

A **cell** of a prefab is one item, a list of items that are drawn over each
other (the first is at the bottom), or `null` for a cell that the prefab leaves
as it was.

### Steps

Each layer starts empty and is built by its steps, in order. A step adds to
what a cell already holds, so a tree placed on grass is drawn over the grass.
With `"replace": true` a step replaces what the cell holds. Positions and
rectangles are in cells, and a rectangle is `[x, y, width, height]`. Parts
outside the map are ignored.

| Step | Effect |
| --- | --- |
| `{ "fill": item or prefab, "rect": [...] }` | Sets every cell of the rectangle (the whole layer without `rect`). Replaces what the cells hold. A prefab is repeated |
| `{ "place": item or prefab, "at": [[x, y], ...] }` | Places the item, or the prefab with its top-left corner, at each position |
| `{ "ninepatch": [nine items], "rect": [...] }` | Fills the rectangle from nine tiles: top-left, top, top-right, left, centre, right, bottom-left, bottom, bottom-right |
| `{ "scatter": [items], "chance": 0.1, "seed": 1, "rect": [...] }` | Places one of the items, chosen at random, in the given share of the cells. The same seed gives the same result every time |

## What the script does with the data

- An item with only transparent pixels is left out, and so is every item under
  an item that covers the whole cell with opaque pixels. They cannot be seen.
- A cell with one unchanged item is stored as the tile number. Every other
  cell is stored as the number of a prefab tile (a list of items). Cells with
  the same items share one prefab tile.
- The script fails if a cell holds more than 8 items over all layers, which is
  the most that `Map` draws.
- If every cell is covered by an opaque item, the map is marked as opaque.
  `Map` then tells the stage that it has no transparent pixels, and the stage
  does not draw what is under it.

## Limits

- `Map` draws flips, rotations and offsets. The Stamp, Alpha, Tint and Wrap
  transforms that `PrefabTransformFlag` names are reserved: the script does not
  write them and `Map` does not draw them.
- All layers of a description are drawn by one `Map`. To draw characters
  between two layers, make two descriptions and two `Map` objects.

# Tile map of the examples

The files in this folder are the source of `../tiny_town_tiles.h` and
`../tiny_town.h`, the town that `examples/016-tile-map` draws.

| File | Content |
| --- | --- |
| `tiny_town_tiles.t-16x16.p-ARGB8888.i-auto.png` | The tilesheet: 132 tiles of 16 x 16 pixels in 34 colors. It is "Tiny Town" by Kenney (kenney.nl), which is in the public domain (CC0). The image is the artist's file, unchanged except for its name |
| `tiny_town.json` | The description of the prefabs and of the map of example 016 |
| `tiny_world.json` | The description of the map of `examples/017-world`, which is converted to `../tiny_world.h`. It uses the same tilesheet. Its second layer has `"objects": true`, so every tree and building is a placement with a depth line, and a `World` can draw a character in front of or behind each |

## The map

The map is 40 x 30 cells (640 x 480 pixels) in one layer: grass with flowers,
two roads that cross in a square, ten buildings, two fenced yards, a well and
trees.

The prefabs are two trees of two tiles, two groups of four trees, a well, five
buildings of 9 to 15 tiles, and a fenced yard with an empty centre.

The converter stores each `place` step in one of two ways. A prefab or tile
that is aligned to the cells and not changed (the buildings, most single
trees) is copied into the cells of the grid. Everything else becomes a
placement, which is a prefab at a pixel position that is drawn over the grid:
the 9 groups of trees, and the 5 single trees whose position has a pixel
offset.

### The groups of trees

All the trees of a group are made from the same two tiles. Options of the
items make them differ:

- **Tint.** The tree at the back is tinted by half toward a dark green
  (`#1c4a2e`) or a brown red (`#8a2a1c`), and one or two of the front trees by
  a smaller amount.
- **Flip.** Some trees are flipped horizontally.
- **Offset.** Each tree is moved by up to 5 pixels in each direction. Both
  tiles of a tree have the same offset. A tile of a prefab can be moved by any
  number of pixels, because a prefab with moved tiles is drawn as a placement
  and not inside the cells.

One group of green trees is placed a second time with `"flipX": true` and a
tint toward yellow. These two options change the whole placement, so the same
prefab is used for both.

## Make the headers again

The commands are run from the folder of the SDK. They need Pillow
(`pip install pillow`).

```bash
python3 extras/scripts/images/pixmap_to_h.py "examples/resources/tiny_town/tiny_town_tiles.t-16x16.p-ARGB8888.i-auto.png" examples/resources/tiny_town_tiles.h
python3 extras/scripts/maps/tilemap_to_h.py examples/resources/tiny_town/tiny_town.json examples/resources/tiny_town.h
python3 extras/scripts/maps/tilemap_to_h.py examples/resources/tiny_town/tiny_world.json examples/resources/tiny_world.h
```

The options in the name of the image give 16 x 16 tiles, 32-bit colors and a
palette (`i-auto`). With the palette each pixel is an index of 6 bits, so the
132 tiles use 25.5 kB of flash. `extras/scripts/images/pixmap_to_h.py` lists
the options, and `extras/scripts/maps/README.md` describes the JSON file.

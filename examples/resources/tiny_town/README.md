# Tile map of the examples

The files in this folder are the source of `../tiny_town_tiles.h` and
`../tiny_town.h`, the town that `examples/016-tile-map` draws.

| File | Content |
| --- | --- |
| `tiny_town_tiles.t-16x16.p-ARGB8888.i-auto.png` | The tilesheet: 132 tiles of 16 x 16 pixels in 34 colors. It is "Tiny Town" by Kenney (kenney.nl), which is in the public domain (CC0). The image is the artist's file, unchanged except for its name |
| `tiny_town.json` | The description of the prefabs and of the map |

## The map

The map is 40 x 30 cells (640 x 480 pixels) in one layer: grass with flowers,
two roads that cross in a square, ten buildings, two fenced yards, a well and
trees.

The prefabs are two trees of two tiles, two groups of four trees (in which one
cell holds the bottom of one tree and the top of another), a well, five
buildings of 9 to 15 tiles, and a fenced yard with an empty centre.

### The groups of trees

All the trees of a group are made from the same two tiles. Transforms make
them differ:

- **Tint.** The tree at the back is tinted by half toward a dark green
  (`#1c4a2e`) or a brown red (`#8a2a1c`), and one or two of the front trees by
  a smaller amount.
- **Flip.** Some trees are flipped horizontally.
- **Offset to the side.** The tree at the back is moved 2 pixels to the left
  (green) or to the right (orange). Both of its tiles have the same offset.
  The outline of the trees is 2 to 3 pixels wide, so the 1 or 2 columns that
  this moves out of the cells still leave an outline.

The trees are not moved up or down. An offset moves a tile inside its own cell
only, so a tree of two tiles that is moved up gets a gap between its tiles:
the lowest rows of the upper cell become empty, and the highest rows of the
lower tile are not drawn.

## Make the headers again

The commands are run from the folder of the SDK. They need Pillow
(`pip install pillow`).

```bash
python3 extras/scripts/images/pixmap_to_h.py "examples/resources/tiny_town/tiny_town_tiles.t-16x16.p-ARGB8888.i-auto.png" examples/resources/tiny_town_tiles.h
python3 extras/scripts/maps/tilemap_to_h.py examples/resources/tiny_town/tiny_town.json examples/resources/tiny_town.h
```

The options in the name of the image give 16 x 16 tiles, 32-bit colors and a
palette (`i-auto`). With the palette each pixel is an index of 6 bits, so the
132 tiles use 25.5 kB of flash. `extras/scripts/images/pixmap_to_h.py` lists
the options, and `extras/scripts/maps/README.md` describes the JSON file.

# Character of the examples

The files in this folder are the source of `../hero.h`, the character that
`examples/017-world` moves through its level.

| File | Content |
| --- | --- |
| `hero_parts.png` | Eight tiles of 16 x 16 pixels in one row, copied from "Roguelike Characters" by Kenney (kenney.nl), which is in the public domain (CC0) |
| `hero.json` | The description of the sprite: which tiles are its parts, and the frames of its animations |

## The parts

Kenney's sheet has one tile for each piece of a character: bodies, trousers,
shoes, clothes, hair, hats, shields and weapons. Every tile is drawn so that
the pieces fit when the tiles are placed exactly over each other. The sheet
has a margin of 1 pixel between its tiles. `hero_parts.png` holds these tiles
without the margin:

| Column in `hero_parts.png` | Piece | Column, row in Kenney's sheet |
| --- | --- | --- |
| 0 | Body | 0, 0 |
| 1 | Brown trousers | 3, 1 |
| 2 | Brown shoes | 4, 1 |
| 3 | Teal tunic | 10, 0 |
| 4 | Brown hair | 19, 0 |
| 5 | Steel sword | 44, 6 |
| 6 | Round wooden shield (not used) | 33, 1 |
| 7 | Hat (not used) | 28, 0 |

The character is drawn from the first six, in that order, so the sword is on
top. To give it the shield or the hat, add the tile to `parts` in `hero.json`
and to the two poses.

## The sprite

The sprite is 16 x 18 pixels: 2 pixels higher than a tile, so that a frame can
move the pieces up. It has four animations:

| Animation | Frames |
| --- | --- |
| `Stand` | One frame with every piece at y = 2 |
| `Walk` | Two frames of 0.16 seconds: the standing frame, and one with every piece 1 pixel higher and the sword 2 pixels higher |
| `Stand_Flipped`, `Walk_Flipped` | The same, mirrored. The tiles are drawn with the sword on the left of the picture; the mirrored animations are for walking to the right |

The converter stores each piece without its transparent border (the sword is
5 x 13 pixels) and with one palette of 12 colors for all pieces. The pixels
and the palette are 517 bytes.

## Make the header again

The command is run from the folder of the SDK. It needs Pillow
(`pip install pillow`).

```bash
python3 extras/scripts/images/layered_sprite_to_h.py examples/resources/hero/hero.json examples/resources/hero.h
```

The comment at the top of the script describes the JSON file.

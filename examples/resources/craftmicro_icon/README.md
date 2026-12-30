# Vector drawing of the examples

`craftmicro-icon-flat.svg` is the source of `../craftmicro_icon_flat.h`, the
drawing that `examples/027-shape` shows: the Craft Micro icon with solid
fills, 320 x 240 pixels, exported from a vector drawing program as SVG with
transforms flattened and text as curves.

The header holds the drawing as 115 points and 69 edges (20 lines and 49
quadratic curves) with the fill on each side of every edge, in 1084 bytes of
flash. The tests of the SDK (`test/graphics/Rasteriser.cpp` and
`test/display/Shape.cpp`) use the same header.

## Make the header again

The command is run from the folder of the SDK. It needs Pillow
(`pip install pillow`).

```bash
python3 extras/scripts/vector/svg_to_h.py examples/resources/craftmicro_icon/craftmicro-icon-flat.svg examples/resources/craftmicro_icon_flat.h x-background o-centre
```

- `x-background` leaves out the rectangle that fills the whole drawing, so
  that the icon can be shown over any background. The example sets the color
  of that rectangle (`#81776c`) as the background color of the stage.
- `o-centre` puts the origin of the shape at the centre of the drawing, so
  that the position of a `Shape` is the centre of the icon and the icon turns
  about its centre.

The script also writes `examples/resources/preview.craftmicro_icon_flat.png`,
a picture of the converted drawing for checking by eye. It is not kept in the
repository: delete it.

The tests compare what the SDK draws with pictures that the script draws
from this file. After a change to the drawing or to the script, make those
pictures again:

```bash
python3 test/graphics/shape_references.py
```

`extras/scripts/vector/README.md` describes the script and its options.

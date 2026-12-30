# Vector drawings of the examples

Four drawings of the Craft Micro icon and one of the logo, 320 x 240 pixels.
All but the third were exported from a vector drawing program as SVG with
transforms flattened and text as curves.

`craftmicro-icon-flat.svg` is the source of `../craftmicro_icon_flat.h`, the
drawing that `examples/027-shape` shows: the icon with solid fills. The
header holds the drawing as 115 points and 69 edges (20 lines and 49
quadratic curves) with the fill on each side of every edge, in 1092 bytes of
flash.

`craftmicro-icon.svg` is the source of `../craftmicro_icon.h`: the same icon
on its background, a rectangle with a radial gradient of four stops whose
rings are ellipses. The header has 119 points, 73 edges and one gradient, in
1212 bytes of flash. No example shows it; the tests and the host benchmark
(`test/benchmark`, row `icongrad`) use it.

`craftmicro-background.svg` is `craftmicro-icon.svg` with every element
removed except that rectangle and its gradient. It is the source of
`../craftmicro_background.h` (4 points, 4 edges and one gradient, in 176
bytes of flash), which `examples/027-shape` draws behind the flat icon.

`craftmicro-logo.svg` is the source of `../craftmicro_logo.h`: the logo (the
words "Craft" and "micro" as curves, and a small icon) without its
background, with curves joined at a tolerance of 0.1 pixel. The header has
456 points and 254 edges (49 lines and 205 curves) in 3936 bytes of flash. No
example shows it; the host benchmark (rows `logo` and `logostill`) uses it.

`craftmicro-icon-stroke.svg` is the source of `../craftmicro_icon_stroke.h`:
the icon whose surround is one path with a stroke (width 11.8, butt caps)
and not a filled area, without its background. The script converts the
stroke to a filled area. The header has 120 points and 72 edges (21 lines and
51 curves) in 1136 bytes of flash. No example shows it; a test of `Shape`
uses it.

The tests of the SDK (`test/graphics/Rasteriser.cpp` and
`test/display/Shape.cpp`) use the headers of the three icons.

## Make the header again

The command is run from the folder of the SDK. It needs Pillow
(`pip install pillow`).

```bash
python3 extras/scripts/vector/svg_to_h.py examples/resources/craftmicro_icon/craftmicro-icon-flat.svg examples/resources/craftmicro_icon_flat.h x-background o-centre
```

```bash
python3 extras/scripts/vector/svg_to_h.py examples/resources/craftmicro_icon/craftmicro-icon.svg examples/resources/craftmicro_icon.h o-centre
```

```bash
python3 extras/scripts/vector/svg_to_h.py examples/resources/craftmicro_icon/craftmicro-background.svg examples/resources/craftmicro_background.h o-centre
```

```bash
python3 extras/scripts/vector/svg_to_h.py examples/resources/craftmicro_icon/craftmicro-logo.svg examples/resources/craftmicro_logo.h x-background o-centre j-0.1
```

```bash
python3 extras/scripts/vector/svg_to_h.py examples/resources/craftmicro_icon/craftmicro-icon-stroke.svg examples/resources/craftmicro_icon_stroke.h x-background o-centre
```

- `x-background` leaves out the rectangle that fills the whole drawing, so
  that the icon can be shown over any background. The example sets the color
  of that rectangle (`#81776c`) as the background color of the stage. The
  second and third commands keep the rectangle, because it has the gradient.
- `j-0.1` joins curves into fewer curves where the result stays within 0.1
  pixel of the drawing.
- `o-centre` puts the origin of the shape at the centre of the drawing, so
  that the position of a `Shape` is the centre of the icon and the icon turns
  about its centre.

The script also writes a picture of each converted drawing for checking by
eye (`examples/resources/preview.craftmicro_icon_flat.png` and so on). They
are not kept in the repository: delete them.

The tests compare what the SDK draws with pictures that the script draws
from the three icon files. After a change to a drawing or to the script, make
those pictures again:

```bash
python3 test/graphics/shape_references.py
```

`extras/scripts/vector/README.md` describes the script and its options.

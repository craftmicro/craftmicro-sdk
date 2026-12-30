# Convert an SVG drawing to a shape

`svg_to_h.py` converts the filled areas of an SVG drawing to a C header with a
`craft::ShapeData`: a list of edges (lines and quadratic curves) that do not
cross, each with the fill on its left and on its right. This is the data that
the vector rasteriser reads. The design of both is in `RASTERISER.md` at the
top of the SDK.

Status on 30 December 2026: the importer converts solid fills, and the display
object `craft::Shape` (`display/Shape.h`) draws the result at any position,
scale and rotation. `examples/027-shape` shows it. Gradient fills are not
converted.

```bash
python3 svg_to_h.py                          # every .svg file in the resources folder
python3 svg_to_h.py icon.svg                 # writes icon.h and preview.icon.png next to icon.svg
python3 svg_to_h.py icon.svg out/icon.h      # writes out/icon.h and out/preview.icon.png
python3 svg_to_h.py icon.svg out/icon.h s-0.5 o-centre
```

It needs Pillow (`pip install pillow`), for color names and for the preview.
`build_resources.py` runs it for the `.svg` files in `resources/`.

## What it reads

- `<path>` with all commands (lines, cubic and quadratic curves, arcs, absolute
  and relative), `<rect>` (also with rounded corners), `<circle>`, `<ellipse>`,
  `<polygon>`, `<polyline>` and `<g>`.
- `transform` on any element, nested to any depth, and the `viewBox`.
- `fill`, `fill-rule`, `fill-opacity` and `opacity`, as attributes or in
  `style`. A value on a group applies to the elements inside it. An element
  with no fill is black. `fill="none"`, `display:none` and `visibility:hidden`
  leave an element out.
- A translucent fill over other fills becomes a new solid fill with the
  combined color. A translucent fill over nothing stays translucent.

It stops with a message for anything that it cannot convert: a stroke, a
gradient or pattern fill, an embedded image, text that is not curves, a
`<style>` element, `<use>`, a clip path, a mask or a filter. An element with a
fill that cannot be converted is accepted if an option leaves it out.

When exporting from Affinity, select "Flatten transforms", "Use hex colors"
and "Text as curves", and do not rasterise anything.

## Options

Options are parts of the file name, as for images
(`logo.s-0.5.o-centre.svg`), or follow the paths on the command line.

| Option | Meaning | Default |
| --- | --- | --- |
| `s-2` | Scale. The shape is made at this multiple of the size in the drawing | 1 |
| `o-centre` | Origin, the point that the shape is placed by and rotates about: `topleft` or `centre` (the centre of the `viewBox`) | `topleft` |
| `x-background,4` | Elements to leave out, separated by commas. A number is the number of an element in paint order (the script prints the list). `background` is the first element if it is a rectangle of the size of the `viewBox` | none |
| `t-0.05` | Tolerance in pixels for replacing cubic curves and arcs by quadratic curves | 0.05 |
| `j-0.1` | Tolerance in pixels for joining curves into fewer curves. 0 joins no curves | 0 |
| `c-15` | Corner angle in degrees. Edges that meet at a larger angle are never joined | 15 |
| `m-0.125` | Minimum length of an edge in pixels. Shorter edges are removed | 0.125 |

Points are stored in units of 1/16 pixel after the scale is applied. A shape
that will be shown enlarged should be converted at a larger scale, so that the
rounding is smaller on the display.

## What it prints

```
Processing craftmicro_icon_flat_320x240 (vector)
  7 filled elements in paint order:
     1  rect     #81776c (background)
     2  path     #ffffff
     ...
  Edges: 78 after curves were converted, 90 after 12 cuts, 77 visible, 73 after joining
  Check against the drawing: largest difference of a pixel 13 of 255 at (122, 122), 0 pixels differ by more than 16
  Largest distance of an edge from the outlines of the drawing: 0.046 pixels at (123.4, 127.0)
  119 points, 73 edges (24 lines, 49 curves), 4 fills. Flash: 1140 bytes. RAM while displayed: about 2756 bytes
```

- The numbers in the list of elements are the numbers that `x-` takes.
- The check draws the result from its edges, and the drawing from its original
  outlines, and compares the two pictures. A difference of up to about 20 of
  255 in single pixels on an edge is the effect of the tolerance and of the
  rounding to 1/16 pixel. A larger difference in many pixels means a wrong
  fill.
- The distance is measured from the edges of the result to the outlines of the
  drawing. It grows with the tolerances `t-` and `j-`.
- `preview.<name>.png` is the result drawn from its edges, 16 rows per pixel
  with the exact covered length of each pixel along a row. An area where the
  edges disagree about the fill is drawn in magenta.

The header is not written if the result is not valid: the fills around a point
do not agree, or the edges disagree about the fill in more than 0.02 pixels of
area. The script prints the reason and the position.

## Limits

- Where two outlines lie closer together than about 0.1 pixel for some length
  without being the same outline, the script makes them one edge. An area
  between them that is thinner than that is lost.
- Two areas on each side of a common curve keep exactly the same edge only if
  the two curves in the drawing are closer than that distance. Curves drawn
  separately that only look the same can leave a thin area of the fill below.
- Fill colors are combined in the script. The rasteriser therefore cannot
  change the opacity of one element of the drawing later.

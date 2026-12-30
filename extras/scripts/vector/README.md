# Convert an SVG drawing to a shape

`svg_to_h.py` converts the filled areas of an SVG drawing to a C header with a
`craft::ShapeData`: a list of edges (lines and quadratic curves) that do not
cross, each with the fill on its left and on its right. This is the data that
the vector rasteriser reads. The design of both is in `RASTERISER.md` at the
top of the SDK.

Status on 30 December 2026: the importer converts solid fills and linear and
radial gradients, and the display object `craft::Shape` (`display/Shape.h`)
draws the result at any position, scale and rotation. `examples/027-shape`
shows it.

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
- A gradient fill (`fill:url(#id)` that names a `<linearGradient>` or a
  `<radialGradient>`): the stops with their color and opacity, the position,
  `gradientUnits`, `gradientTransform`, and a reference to another gradient
  (`href`). With a `gradientTransform` that scales its two axes differently,
  the rings of a radial gradient are ellipses. Before its start and after its
  end a gradient keeps the color of its first and last stop.
- A translucent solid fill over a gradient becomes a gradient with other
  stops, and so does a gradient of one opacity over solid fills.

- A stroke: `stroke` (a color or a gradient), `stroke-width`,
  `stroke-linecap` (butt, round, square), `stroke-linejoin` (miter, round,
  bevel), `stroke-miterlimit`, `stroke-opacity` and `paint-order`, and the
  element `<line>`. The script converts a stroke to a filled area: the header
  has no strokes, so the width of a stroke scales with the shape. In the list
  that the script prints, a stroke has the number of its element, and the
  option `x-` with that number leaves out the fill and the stroke. A path
  without length draws nothing, also with round or square caps.

It stops with a message for anything that it cannot convert: a dashed stroke,
a stroke that keeps its width when the drawing is scaled (`vector-effect`), a
pattern fill, an embedded image, text that is not curves, a `<style>` element,
`<use>`, a clip path, a mask or a filter. Of gradients it cannot convert: one
that repeats or reflects (`spreadMethod`), a radial gradient with a focal
point away from its centre, a translucent gradient over another gradient, and
a gradient whose stops differ in opacity where it lies over or under another
translucent fill. An element with a fill that cannot be converted is accepted
if an option leaves it out.

Each gradient takes 32 bytes of flash and 8 bytes per stop, and 1056 bytes of
RAM while the shape is displayed (a table of 256 colors).

When exporting from Affinity, select "Flatten transforms", "Use hex colors"
and "Text as curves", and do not rasterise anything.

## Options

Options are parts of the file name, as for images
(`logo.s-0.5.o-centre.svg`), or follow the paths on the command line.

| Option | Meaning | Default |
| --- | --- | --- |
| `s-2` | Scale. The shape is made at this multiple of the size in the drawing | 1 |
| `o-centre` | Origin, the point that the shape is placed by and rotates about: `topleft`, `centre` (the centre of the `viewBox`), a point such as `o-120,45.5`, or `_origin` (see "The origin") | The element `_origin` if the drawing has one, or else `topleft` |
| `x-background,4` | Elements to leave out, separated by commas. A number is the number of an element in paint order (the script prints the list). `background` is the first element if it is a rectangle of the size of the `viewBox` | none |
| `t-0.05` | Tolerance in pixels for replacing cubic curves and arcs by quadratic curves | 0.05 |
| `j-0.1` | Tolerance in pixels for joining curves into fewer curves. 0 joins no curves | 0 |
| `c-15` | Corner angle in degrees. Edges that meet at a larger angle are never joined | 15 |
| `m-0.125` | Minimum length of an edge in pixels. Shorter edges are removed | 0.125 |

`j-` reduces the memory of a drawing with many curves and changes the time to
draw it very little. For the Craft Micro logo, `j-0.1` gave 39% less flash and
21% less RAM than no joining, with no difference that can be seen; at `j-0.2`
small details start to change, and at `j-0.5` small circles lose their shape.
The tolerance is in pixels of the converted size. `RASTERISER.md` ("The
logo") has the measurements.

## The origin

The origin is the point of the drawing that becomes the position (0, 0) of the
shape. A `Shape` is placed by that point, and it turns and scales about it. A
part that turns about a joint, such as an arm about the shoulder, needs its
origin on the joint. There are two ways to give a point of your own:

- **An element named `_origin` in the drawing.** Draw a small shape, for
  example a circle, with its centre on the point, and name it `_origin` (in
  Affinity: the name of the object or of its layer). The origin is the centre
  of the box around that element, or around all shapes in it if it is a group.
  The element is not drawn and has no number in the list of elements, so its
  fill and stroke do not matter. No option is needed. The origin stays in
  place when the drawing is changed and exported again. A drawing can have
  one such element only.
- **A point in the option:** `o-120,45.5` is the point (120, 45.5) in the
  coordinates of the drawing (those of the `viewBox`, before the scale
  option).

An option `o-` in the file name or on the command line is used in place of the
element, and the script then prints a note. `o-_origin` asks for the element
and stops with an error if the drawing has none, which finds a part whose
marker was forgotten. The origin is rounded to 1/16 pixel. The script prints
where it is, in pixels from the top left of the converted drawing, and the
header has the same text in a comment.

The origin can also be changed when the program runs, with `Shape::originX`,
`originY` and `origin`.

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
  119 points, 73 edges (24 lines, 49 curves), 4 fills. Flash: 1148 bytes. RAM while displayed: about 2756 bytes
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

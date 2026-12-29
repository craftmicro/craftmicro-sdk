# Vector rasteriser: design and plan

Status on 30 December 2026: design only. Nothing in this file is implemented or
measured. The design is still being refined; open questions are at the end.

## Goal

Draw vector shapes (areas with straight and curved edges, anti-aliased) in the
SDK, with these properties:

- One scanline at a time, with no buffer per pixel, as the stage renders now.
- Curves are not converted to a stored list of line segments.
- Each edge names the fill on each of its sides (as in the SWF format of Flash),
  so that two areas that touch meet exactly, with no background showing between
  them.
- Static shapes come first: the points do not change, and the whole shape is
  moved, scaled and rotated by the matrix of its display object. An importer
  prepares their geometry on the computer, so that the microcontroller does as
  little as possible on each redraw.
- Later: areas that overlap at run time (layers) and animated points.

## Earlier work and references

- `../rasteriser-dev/Rasteriser.h` (the same file as
  `/Volumes/Data/Projects/rasteriser/Rasteriser/Rasteriser/Rasteriser.h`): an
  attempt from 2022. It converts curves to 40 segments each, sorts the segments
  by y, splits each scanline at every point's y, and fills between pairs of
  lines (left and right). Coverage at the edges is not calculated (a TODO), it
  uses floating point with epsilon comparisons, and it stops if the number of
  active lines is odd. This design keeps its structure (one scanline at a time,
  edges enter and leave at their points) and replaces the rest.
- LVGL draws each primitive with its own routine and combines per-row opacity
  masks. Masks are multiplied, so a pixel with two edges in it is approximate.
- ThorVG and FreeType sum a signed height (`cover`) and an area per pixel for
  all edges of one shape, then convert the sums to coverage. This design uses
  the same sums, kept per fill.
- Flash puts the edges of all shapes in one active list, keeps the set of fills
  that are present while it walks along a row, and draws only the highest
  opaque fill of each run. This design does the same inside one shape.
- Skia advances curved edges by forward differencing and makes one line segment
  at a time. This design does the same.

## Decisions

Each decision has its reason, so that it can be reviewed later.

1. **No separate pass per slice.** The old code splits a scanline into
   sub-bands at each point and processes each sub-band. Instead, each edge is
   clipped to the current scanline, and the height of the clipped part (0 to 1
   pixel) is the weight of that edge on the line. The summed coverage is the
   same. Reasons: with a fill on each side of every edge there are no left and
   right pairs; the inside of the shape is not walked once per sub-band; edges
   do not have to stay in x order inside a sub-band.
2. **Curves are advanced by forward differencing.** The curve is evaluated at
   equal steps of its parameter with additions only. Each step gives a short
   chord, and the active edge makes the next chord when the scanline passes the
   end of the current one. No chord is stored. The number of steps comes from
   the size of the curve on screen after the transform. Reason: solving for the
   exact crossing needs a square root per quadratic per scanline and a cubic
   solve for a cubic. The curve is still approximated by chords.
3. **Fixed point everywhere in the rasteriser.** Points in the data are
   `int16_t` in units of 1/16 pixel. Screen coordinates are 16.16. Heights and
   coverage are 0 to 256. Reason: no epsilon comparisons, and the sums of
   heights are exact.
4. **Two fills per edge.** Inside one layer, areas do not overlap and areas
   that touch share one edge. In a pixel that an edge passes through, the
   coverage of all fills (including "nothing") sums to exactly 1.
5. **Layers for overlap.** A shape is a list of layers in paint order. Edges of
   different layers can cross and their areas can overlap. The rasteriser draws
   the highest opaque fill of each run and does not read the fills below it.
6. **The data the rasteriser reads is `const`.** It can be in flash or in RAM.
   Animation is an optional copy of the point table in RAM.
7. **Static shapes: the importer resolves overlaps.** The result of cutting
   overlapping areas apart stays valid under any move, scale and rotation, so
   the importer does it once. A static shape then has one layer, no hidden
   edges and no edges of two layers on one line. Layers stay in the rasteriser
   for shapes whose areas move over each other.
8. **Nothing that depends on rotation is stored.** The split of curves at their
   top and bottom points, the direction of each piece and the order by y change
   with rotation, and shapes will be rotated. They are calculated when the
   matrix changes and kept in RAM until it changes again.
9. **The rasteriser has no display code.** It takes edges and writes runs of
   ARGB pixels. A display object owns one. Reason: the host tests can check it
   directly, and other objects can use it later.

## Data

```cpp
struct ShapePointData { int16_t x, y; };              // 1/16 pixel
struct ShapeEdgeData  { uint16_t p0, p1, control;     // indexes of points; control = 0xFFFF for a line
                        uint8_t fillLeft, fillRight; };  // sides as seen from p0 toward p1; 0 = nothing
struct ShapeFillData  { uint8_t type;                 // solid, later linear and radial gradient
                        uint8_t opaque;               // 1 if every pixel of the fill has alpha 255
                        uint16_t gradient;            // index of a gradient (not in the first version)
                        color8888 color; };
struct ShapeLayerData { uint16_t firstEdge, edgeCount; };  // later: a winding rule
struct ShapeData {
    int16_t x, y, x2, y2;              // bounds of all points, 1/16 pixel
    uint16_t maxActiveEdges;           // estimate of the most edges that one straight line crosses
    uint16_t pointCount, frameCount;   // frameCount point tables, one after another
    uint16_t edgeCount, layerCount, fillCount;
    const ShapePointData* points;
    const ShapeEdgeData* edges;        // grouped by layer
    const ShapeLayerData* layers;      // in paint order, the lowest first
    const ShapeFillData* fills;        // entry 0 is not used
};
```

- An edge is a line or a quadratic Bézier.
- Edges refer to points by index, so that moving one point moves every edge that
  uses it, and each point is transformed once.
- Rules for the data: inside one layer, edges do not cross and the edges around
  any position agree on the fill there. Between layers there is no rule.
- Data that breaks the rules gives wrong colors in the affected area. The
  rasteriser limits coverage to the range 0 to 1 and does not crash.

## Algorithm

### When the transform or a point changes

1. Transform the points to screen coordinates (16.16).
2. Split each curve at its highest or lowest point if that point is inside the
   curve, so that every piece only goes downward.
3. Orient each piece from top to bottom. The two fills swap if the direction was
   reversed, and swap again if the transform mirrors.
4. Drop horizontal lines. They have no height, and the fills above and below
   them come from the other edges.
5. Sort the pieces by their top y.
6. Calculate the bounds.

### Per scanline (`beginLine`)

1. Add the pieces whose top is on this line to the active list, and remove the
   pieces that ended.
2. Advance each active edge to the bottom of the line. Record the part inside
   this line: entry x, exit x and height. A curve can give several chords inside
   one line where it is nearly horizontal.

### Per run request (`renderSpan`)

Sort the active edges by their leftmost pixel on this line (insertion sort; the
order changes little from line to line). Walk from left to right with a table
of entries (layer, fill, height), sorted by layer with the highest first. Each
layer starts as fill 0 at full height. Passing an edge of height h moves h from
its left fill to its right fill, inside its layer.

- **Run between edges.** Read the table from the top. If the highest entry has
  the full height and its fill is opaque, write the run in that color and read
  nothing below it. If it is translucent or absent, continue downward to the
  first opaque full-height entry or to the end. For solid colors the result is
  calculated once per run.
- **Pixel with an edge in it.** Calculate the area on the right of the edge
  inside the pixel (a triangle or a trapezoid). This gives the coverage of each
  fill of that layer in the pixel. Mix the fills by coverage, then combine the
  layers from the top down: a layer with coverage c gives c of its fill and
  1 - c of what the layers below give.
- **Hidden edge.** If a full-height opaque entry of a higher layer is present,
  an edge below it only updates the table. No coverage is calculated and no
  pixel is written.

The output is straight ARGB, which `blendSpanOver888` takes. A pixel with one
fill, or with only opaque fills, needs no division. A division is needed only
where translucent fills mix.

The result of `beginLine` is not changed by `renderSpan`, so the stage can ask
for more than one run of the same line.

### Limits that the method has

- Hidden edges are still advanced on every scanline and still update the table.
  The cost is per edge per line, not per pixel.
- When edges of two different layers pass through the same pixel, each layer
  has only a coverage number, not the position of the covered part, so the two
  are treated as independent. Where edges cross, the error is small and in one
  pixel. Where edges of two layers lie on the same line for some length, it is
  visible: two areas on different layers that should meet show a thin line of
  the background, and an area exactly over another with the same outline shows
  a thin line of the lower color. Rule for the data: areas that must meet
  exactly go in one layer with a shared edge. Making this exact would need a
  bit mask of sample positions per pixel in place of area coverage, which is
  not planned.

## Importer

`extras/scripts/vector/svg_to_h.py` converts an SVG file to a header with a
`craft::ShapeData`. It is written in Python with no library other than Pillow
(for the preview image), like the other scripts. `build_resources.py` calls it
for the `.svg` files in `resources/`, with options in the file name as for
images. The script, the structs and the rasteriser must be changed together.

### State of the first three files (30 December 2026)

The first export of all three files held one JPEG image each and no vector
data. After they were exported again:

- `resources/craftmicro-icon-flat-320x240.svg`: vector data. One `<rect>` (the
  background, the size of the `viewBox`), three `<path>` elements (16 lines and
  12 cubic curves in total) and three `<circle>` elements, in four solid
  colors. The elements are inside nested `<g>` elements with `matrix`
  transforms, one of which rotates the icon by about 5.5 degrees. Colors are
  written as `rgb(129,119,108)` and `white`; an element with no fill is black.
  The fill rule (even-odd) is set once, on the root element. No element has an
  `id`.
- `resources/craftmicro-icon-320x240.svg`: the same elements. The background
  has a radial gradient with four opaque stops and a `gradientTransform`
  matrix whose two axes are not at a right angle, so its rings are ellipses.
- `resources/craftmicro-logo-320x240.svg`: vector data after a third export.
  Eleven paths, two rectangles and three circles, with 382 cubic curves and 44
  lines in total, and the same gradient background. The word "Craft" is four
  black paths that overlap where the letters join, and "micro" is four white
  paths and a rectangle. These paths set `fill-rule:nonzero` on themselves,
  while the root element sets even-odd. The icon is smaller here, and its
  outline and screen are one path.

Order of work:

1. Flat icon. It needs everything below except gradients. The white area lies
   partly under the black outline and the screen, so it tests the removal of
   hidden geometry.
2. Icon. It adds gradient fills to the importer, the data and the rasteriser.
3. Logo: the word "Craft" in a script typeface and "micro", as curves. Many
   more curves, so it tests the number of points, the simplification and the
   memory use.

### What it reads

- `<path>` with all commands (lines, cubic and quadratic curves, arcs, absolute
  and relative), `<rect>`, `<circle>`, `<ellipse>`, `<polygon>`, `<g>`.
- `transform` attributes on any element, nested to any depth, and the
  `viewBox`.
- `fill` as an attribute or in `style`, `fill-rule` (even-odd and non-zero),
  `fill-opacity` and `opacity`. A value set on a group or on the root element
  applies to the elements inside it. With no fill, an element is black.
- Colors as `#rgb`, `#rrggbb`, `rgb(r,g,b)` and the color names of SVG.
- Second file onward: `<linearGradient>` and `<radialGradient>` with their
  stops and `gradientTransform`.
- It stops with a message for anything it cannot convert: an embedded image,
  text that is not curves, a stroke, a clip path, a mask, a filter.

### Steps

1. **Read.** The result is a list of paths in paint order, each with its
   outlines, fill, fill rule and opacity, in pixels.
2. **Lines and quadratic curves only.** Each cubic curve and arc is replaced by
   one or more quadratic curves, split until the difference is below a
   tolerance (default 0.05 pixel at scale 1). The rasteriser therefore needs no
   cubic curves for imported drawings.
3. **Find every crossing.** Each pair of edges whose bounding boxes overlap is
   tested: lines by formula, curves by halving both until the boxes are smaller
   than 1/64 pixel. Edges are split at each crossing, and also where a point of
   another edge lies on them.
4. **Find the fill on each side of each piece.** For a position just left and
   just right of the piece, the script finds the highest path that contains it,
   by counting how often a ray from the position crosses the original outline
   of each path, with that path's fill rule. Holes (the inside of an "a" or
   "o") need no special handling. A translucent fill over solid fills becomes a
   new solid fill with the combined color.
5. **Remove what is not needed.** A piece with the same fill on both sides is
   removed. This removes everything hidden under an opaque area, and the edge
   between two overlapping areas of one color. Two pieces at the same position
   (two areas that touch in the drawing) become one.
6. **Simplify.** Two pieces of one original edge are joined again if the edge
   that crossed them was removed. Lines that continue in one direction are
   joined. Curves are joined within a tolerance (see "Joining curves" below).
   Edges shorter than a minimum length are removed by merging their ends.
   Points are rounded to 1/16 pixel, and equal points become one entry.
7. **Check.** At every point, the fills between neighbouring edges around the
   point must agree. The script then draws the result twice at 4 x 4 samples
   per pixel: once from the edges with their two fills (as the rasteriser
   reads them), and once from the original paths. It reports the largest
   difference and writes the first as a PNG.
8. **Write.** The header, and a line with the number of points, edges and
   fills, and the flash and RAM that the shape needs.

Step 4 finds the fills of each piece separately. If a wrong fill appears in
practice (the check in step 7 reports it), the replacement is to build the
areas from the pieces and find the fill once per area.

The PNG of step 7 is also the reference for the host tests of the rasteriser:
the test draws the same `ShapeData` and compares the pixels.

### Joining curves

This reduces the number of curves, as the Simplify command of the Flash
authoring tool did. It is optional: a tolerance of 0 turns it off. It is part
of the importer and uses no library.

It runs after the areas are cut apart (after step 5), on the edges themselves,
so each boundary between two fills is simplified once and both areas keep using
the same edges. A tool that simplifies one path at a time cannot be used: the
outlines of two areas that touch would be simplified separately, would no
longer lie on the same line, and the gaps between them would show the color
under both areas.

A chain is a row of pieces between the same two fills, joined at points that
only two edges use. Points where three or more edges meet stay fixed. For each
chain:

1. Start at a piece and try to replace it and the next piece by one quadratic
   curve (or one line) that keeps the two outer end points and the directions
   at those ends.
2. Measure the largest distance between the replacement and the original
   pieces at sampled positions.
3. If it is below the tolerance, take the next piece into the run and try
   again. If not, keep the last replacement that fitted and start a new run.
4. Do not join across a corner, where the direction changes by more than a set
   angle, so that corners stay sharp.

The check in step 7 reports the largest difference between the result and the
original drawing, so the effect of a tolerance is visible as a number and in
the PNG.

Packages that were considered and do not fit: `simplification`, `rdp`,
`visvalingamwyatt` and `shapely` reduce the points of lines made of straight
segments only. `fonttools` has `cu2qu` (a cubic curve to the fewest quadratic
curves, usable for step 2) and `qu2cu` (quadratic curves to fewer cubic
curves), but nothing that joins quadratic curves into fewer quadratic curves.
The `simplify` of `skia-pathops` removes overlaps and does not reduce curves.
Inkscape's Simplify command fits cubic curves to points and works on one path
at a time.

### Options

Scale, tolerance, simplification tolerance, corner angle, minimum edge length, the origin (top left or centre: the
point that the shape rotates about), and elements to leave out. The files have
no `id` attributes, so elements are named by their number in paint order, and
one option leaves out a first element that is a rectangle of the size of the
`viewBox` (the background).

### Gradients (second file)

A gradient is stored as its stops and a matrix of six values that converts a
position in the shape to a position in the gradient, where a radial gradient is
a circle of radius 1 at (0, 0). The matrix makes the rings ellipses when the
SVG has them so. When the matrix of the display object changes, the shape
combines the two matrices once. Along a run, the position in the gradient then
changes by a constant amount per pixel. A radial gradient needs one square root
per pixel, as the existing `RadialGradient` does. The colors come from a table
of 256 entries (1 KB of RAM per gradient), as in the existing gradients.

### Not stored

- The split of curves at their top and bottom points and the order by y
  (decision 8).
- The size of the bend of each curve: it is two subtractions on points that
  are transformed anyway.

## Animation

The edges and fills stay the same while points move. Three cases:

1. **Static.** Points are read from flash and transformed. No extra RAM.
2. **Keyframes.** The data has several point tables (`frameCount`). The shape
   interpolates between two tables and transforms the result in the same loop,
   into the transformed points. No extra RAM.
3. **Points moved by code.** The shape allocates a copy of the points in local
   coordinates (4 bytes per point) when the sketch first asks for a writable
   point, and reads from that copy afterwards.

The fill table can get the same optional copy, for animating colors.

For an animated shape, the steps under "When the transform or a point changes"
run every frame, and the shape is dirty over its old and new bounds. Moving
points can make edges of one layer cross, which breaks the rules for the data.
Keeping the points valid is the job of whoever animates them. Layers can move
over each other freely.

## Integration with the SDK

- `graphics/Rasteriser.h`: the rasteriser class.
- `data/ShapeData.h`: the structs above.
- `display/Shape.h`: the display object. It replaces the existing `Shape`, whose
  `set` is empty and which draws its whole bounding box in one color.
- `beginRender` for a dirty area that starts below the top of the shape advances
  the edges to the first line of the area without drawing.
- A run that starts right of the left side of the shape still sums the heights
  of the edges left of it.
- The stage composites a shape with other display objects as it does now. The
  removal of hidden fills applies inside one shape only.

Estimated memory: transformed points 8 bytes each, sorted pieces about 4 bytes
each, active edges about 48 bytes each. A shape of 200 edges with 16 active
needs about 3 KB. The active list holds the edges of all layers at once.

## Not in the first version

Strokes, cubic curves, image fills, a winding rule, animation, and more than one
layer from the importer.

## Plan

The importer and the rasteriser are built side by side, one SVG file at a time.

1. Importer for solid fills: all steps above, tested on the flat icon.
2. `ShapeData` and the rasteriser with lines, solid fills and layers. Host
   tests:
   - the area of a triangle against the sum of alpha;
   - a point inside a scanline;
   - two opaque fills on a shared diagonal edge give alpha 255 in every pixel;
   - an opaque layer over another layer gives the same pixels as the lower area
     cut by hand.
3. Quadratic curves: forward differencing and the split at the top or bottom
   point. Tests: the area and symmetry of a circle; the flat icon against the
   PNG of the importer.
4. The display object: transform, bounds, dirty areas. Tests: rendering in
   several dirty areas gives the same pixels as one full render; the flat icon
   rotated and scaled against a PNG that the importer draws with the same
   matrix.
5. An example with the flat icon, a scene in the host benchmark, and firmware
   builds for the T-Display S3 and a Teensy with frame times in
   `MEASUREMENTS.md`.
6. Gradient fills in the importer, the data and the rasteriser, with the
   existing `Gradient` classes where they fit. Tested on the icon.
7. The logo. Measure points, edges, memory and frame time, and choose the
   simplification tolerance.
8. Later, each separate:
   - a builder that makes shapes in code;
   - animation: points moved by code, then keyframes;
   - a winding rule for a layer with one fill;
   - strokes converted to fills, in the importer;
   - cubic curves in the rasteriser, if quadratic curves need too many points;
   - the stage skips the empty parts of a shape's bounding box.

## Open questions

- Names: `Shape`, `ShapeData`, `Rasteriser` (proposed above, not confirmed).
- More questions from the author are still to be discussed.

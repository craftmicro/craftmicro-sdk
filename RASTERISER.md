# Vector rasteriser: design and plan

Status on 30 December 2026: steps 1 to 5 of the plan are done. The importer converts solid fills (see "Importer" and
"Results of the importer"). `data/ShapeData.h` and `graphics/Rasteriser.h` draw
lines, quadratic curves, solid fills and layers (see "The rasteriser as
written"). `display/Shape.h` is the display object (see "The display object as
written"). `examples/027-shape` runs on a Teensy 4.1 and a T-Display S3 (times in
`MEASUREMENTS.md`, host benchmark in "Example and measurements"). Gradients are design only. The design is still being
refined; open questions are at the end.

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
   `int16_t` in units of 1/16 pixel. Transformed points are also `int16_t` in
   units of 1/16 pixel (decided on 30 December 2026: 4 bytes per point in
   place of 8). A transformed point must therefore be between -2048 and
   2047.9 pixels; if one is not, the shape is not drawn. The x of an active
   edge is 16.16. Heights are 0 to 256 and the area of a pixel is 0 to 65536.
   Reason: no epsilon comparisons, and the sums of heights are exact.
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
- Left and right are the sides that a person sees who stands on the display at
  `p0` and faces `p1`. The y axis of the display points down, so an edge that
  goes straight down has its left fill at larger x and its right fill at
  smaller x.
- Edges refer to points by index, so that moving one point moves every edge that
  uses it, and each point is transformed once.
- Rules for the data: inside one layer, edges do not cross and the edges around
  any position agree on the fill there. Between layers there is no rule.
- Data that breaks the rules gives wrong colors in the affected area. The
  rasteriser limits coverage to the range 0 to 1 and does not crash.

## Algorithm

### When the transform or a point changes

1. Transform the points to screen coordinates (`int16_t`, 1/16 pixel).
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
fill, or with opaque fills that cover it completely, needs no division. A
division is needed where two or more fills share a pixel that is not opaque:
translucent fills, or a corner where two fills and nothing meet.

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

## The rasteriser as written (30 December 2026)

`graphics/Rasteriser.h` follows the algorithm above. This section records what
the code does where the algorithm leaves a choice, and what was checked.

Use: `shape(data)`, optionally `transform(matrix)`, then for each line
`beginLine(y)` and one or more `renderSpan(x, count, out)`. `x()`, `y()`,
`x2()` and `y2()` give the pixels that the shape touches.

- **Pieces.** One per line that is not level, and one or two per curve: the y
  of its top end and the index of the edge (14 bits, so a shape has at most
  16383 edges), with one bit that says which end is the top and one bit for
  the second part of a curve. A curve whose highest or lowest point is between
  its ends is cut there, so that every piece only goes down the display. The
  cut point is rounded to 1/16 pixel, as every other point is, and is
  calculated again from the three points of the curve when the piece becomes
  active (it is not stored). Sorted by the top end with a Shell sort.
- **Curves.** A piece of a curve is walked as 1, 2, 4, ... 64 chords of equal
  steps of the curve's parameter. The number is the smallest that keeps every
  chord within 1/32 pixel of the curve: for n chords the largest distance is
  `|A| / (4 n^2)`, where A is `top - 2 x control + bottom`, so it depends on
  the size of the curve after the matrix. The end of each next chord is made
  by forward differencing (two additions per coordinate, with the steps kept
  multiplied by n so that rounding does not add up). The last chord ends at
  the end of the piece exactly. 1/32 pixel was chosen from a comparison with
  the importer's pictures of the flat icon: 1/8 pixel gave a largest difference
  of 31 to 34 of 255, 1/32 pixel 13 to 16, and 1/64 and 1/128 pixel 11 to 13
  with 11% and 24% more segments.
- **Active edges.** The position that the walk has reached (x as 16.16, y as
  24.8), the end of the current chord, and for a curve the steps to the next
  chord: 52 bytes. A chord that crosses more than one line calculates its
  change of x per line once (one 64-bit division) and adds it for each
  further line. A line or a chord ends at its end point exactly. An edge that
  ends inside a line is removed in `beginLine` of that line.
- **Lines in any order.** `beginLine` continues from the line before if `y` is
  the next line. For any other line it finds the edges on that line from the
  start of the sorted pieces, so a dirty area that starts inside the shape
  needs no stepping through the lines above it.
- **Segments.** `beginLine` makes one record for each straight part of an
  active edge inside the line: its smaller and larger x (24.8), its height
  (0 to 256) and its two fills. A line gives one segment, and a curve gives
  one for each chord that is in the line, which is several where the curve is
  nearly level. `renderSpan` reads only the segments, so it does not change
  the edges and can run more than once per line. In the flat icon at its own
  size the line with the most segments has 21, with 13 edges that go on below
  it. In the logo it has 70, with 26 edges.
- **The table.** One entry per fill that is present in a layer, with the
  height of the line that has that fill at the left side of the current
  pixel. A pixel with segments in it also gets an area per entry (0 to
  65536). A segment moves height and area from its fill at smaller x to its
  fill at larger x. Inside one pixel the segments are applied in any order, so
  an entry can be below 0 for a moment; after all segments of the pixel it is
  0 or more for valid data. The heights of a layer always add up to 256.
- **A segment over several pixels.** The height of the segment left of each
  pixel boundary is one 32-bit division. The height inside a pixel is the
  difference of two of those values, so the parts add up to the height of the
  segment exactly. This division per pixel on edges that are closer to level
  than to upright is a candidate for a faster method if step 5 measures it as
  slow.
- **Mixing.** Each fill gets a weight: its area, multiplied by its alpha and
  by the part of the pixel that the layers above let through. The color is
  the sum of the colors by weight. Two opaque fills on a shared edge have
  weights that add up to exactly 65536, which gives alpha 255.
- **Data that breaks the rules.** Fill and point indexes that do not exist are
  ignored, areas below 0 count as 0, and a layer cannot give more than the
  whole pixel.
- **More edges or segments than expected.** The array of active edges grows
  by 8 edges, and the arrays for segments by 8 segments, when a line needs
  it. They do not shrink.

Memory, in bytes:
`4 x points + 4 x pieces + 52 x capacity + 36 x (capacity + 8) + 8 x layers`.
The number of pieces is the number of edges plus the number of curves. The
capacity is `maxActiveEdges + 2`, at least 8. The 52 bytes are an active edge.
The 36 bytes are for one segment: the segment (16), an open segment (4) and
two table entries (16). The logo needs 70 segments in one line and the formula
gives room for 41, so its arrays grow by 32 segments (1,152 bytes) while the
first frame is drawn.

Checked on the host (`test/graphics/Rasteriser.cpp`, 14 test cases):

- the four tests of plan step 2. The sum of alpha of four triangles is within
  0.25 pixel of their area. The corner of a triangle in the middle of a pixel
  gives alpha 64, as calculated by hand.
- any part of a line gives the same pixels as the whole line, lines from the
  bottom to the top give the same pixels, and a sweep that starts inside the
  shape gives the same pixels within 1 of 255.
- a matrix that moves, mirrors, turns and scales; a point out of range.
- one drawing with straight edges only (4 polygons and a rectangle, with
  overlap, a rotation and a translucent fill, 57 edges after the importer):
  the rasteriser and the importer's preview differ by 2 of 255 at most in
  every channel of every pixel. This was a single run from a temporary
  folder and is not in the repository.
- the tests of plan step 3. Three round shapes (8 curves, 4 curves that are
  each cut or turn back, and one of 3 pixels): the sum of alpha is between
  99.5% and 100% of the exact area (the chords are inside the curves), and
  each pixel is within 2 of 255 of its mirror image in x and in y. A curve
  shared by two opaque fills gives alpha 255 in every pixel.
- the flat icon against pictures that the importer draws with the same matrix
  (`test/graphics/ShapeReferences.h`, made by
  `test/graphics/shape_references.py` with 64 rows per pixel): half size;
  0.6 size turned by 25 degrees; mirrored at 0.3 size; and stretched (0.4 by
  0.8) turned by -70 degrees at a position with a part of a pixel. The
  largest difference of a channel of a pixel is 16, 13, 13 and 12 of 255, and
  65, 15, 36 and 9 pixels differ by more than 8. The test allows 20 and 100.
  The differences come from the rounding of the points to 1/16 pixel after
  the matrix and from the chords, which the importer has neither of.

Compiled for the T-Display S3 (`espressif32@9.0.0`, and `espressif32@6.13.0`
with GCC 8.4), the Teensy 3.6 and the Teensy 4.1, and run on the Teensy 4.1.

## The display object as written (30 December 2026)

`display/Shape.h`: `Shape::Create(&data)` makes a display object that draws a
`ShapeData`. It replaces the earlier class of the same name, which drew its
bounding box in one color and which nothing used.

- **Transform.** `Shape::transform` (called by the stage before every render)
  makes the matrix of the object from its parent's matrix and its own
  position, scale and rotation, as every display object does. The position of
  the object is where the origin of the drawing is placed, and the drawing is
  scaled and turned about that point. `originX`, `originY` and `origin` choose
  another point of the drawing. A negative scale mirrors.
- **Whole pixels are kept out of the rasteriser.** The translation is rounded
  to 1/16 pixel. Its whole pixels are added to the coordinates when the shape
  is drawn, and the rasteriser gets the matrix with only the part of a pixel.
  Two effects: a move by whole pixels gives the same matrix, so the points
  are not calculated again; and the limit of 2048 pixels on the rasteriser's
  coordinates is from the position of the object, not from the corner of the
  stage. The points are calculated again when the scale, the rotation or the
  part of a pixel changes.
- **Bounds.** `globalBounds` is the box of the points after the matrix,
  control points included, so it can be a few pixels larger than the pixels
  that are drawn. A shape that cannot be drawn (no memory, or a point too far
  from the position) has empty bounds and `isValid()` is false.
- **Dirty areas.** Nothing special: the stage calls `beginLine` and
  `renderSpan` for the lines and columns of each dirty area, and the
  rasteriser starts at any line and any column.
- **Not done.** `isOpaque` is always false, so the stage blends every shape.
  The stage asks for every pixel of the bounding box (plan step 8). A change
  of rotation or scale redraws the old and the new bounding box.

Checked on the host (`test/display/Shape.cpp`, 5 test cases): the four
pictures of the importer through the stage (largest difference 13 of 255); 11
dirty areas of a turned icon, each drawn alone on a wiped display, give the
pixels of a full redraw exactly, and so do two areas in one render; a move by
whole pixels moves every pixel exactly; position, origin, alpha, scale, a
child, visibility, no drawing and recycling; positions far outside the
display, a parent that is far away, and a scale that is too large.

## Example and measurements (30 December 2026)

`examples/027-shape` shows the flat icon (without its background, origin at
its centre: `examples/resources/craftmicro_icon_flat.h`, 115 points, 69 edges)
in the middle of the stage. It turns once in 18 seconds and its scale goes
between 0.3 and 1.0 of the size that fits the stage in a cycle of 8 seconds,
so the points are calculated again in every frame. A small mirrored copy in a
corner does not change.

Host benchmark (`test/benchmark`, 320x240, RGB565, the best of 5 runs of 200
frames; processor time on the Mac, which says how the scenes compare and not
how long a board takes):

| Row | Scene | Processor time per frame | Pixels sent per frame |
|---|---|---|---|
| `animated` | `012-benchmark`, a few objects move | 48.5 µs | 4,479 |
| `full` | `012-benchmark`, every pixel | 331.0 µs | 76,800 |
| `shape` | `027-shape` as the example runs it | 92.3 µs | 17,918 |
| `shapestill` | the icon at its largest size, redrawn without a change | 153.7 µs | 36,616 |
| `shapefull` | as `shape`, and every pixel is redrawn | 224.0 µs | 76,800 |

Per pixel sent, the shape scene costs 5.2 ns in `shape` and 4.2 ns in
`shapestill`, and the benchmark scene 4.3 ns in `full` and 10.8 ns in
`animated`. So drawing the icon costs about as much per pixel of its bounding
box as the sprites, gradients and text of the benchmark scene. `shape`
calculates the points and the pieces again in every frame and `shapestill`
does not, but the two rows also differ in the size of the icon, so their
difference (about 1 ns per pixel) does not give the cost of that calculation
alone.

On boards (`MEASUREMENTS.md` has the tables): the example holds 30 frames per
second on both. Each board also ran the scene with an adapter that discards
the pixels (`extras/adapters/display/Discard_display.h`), which gives the time
to compose a frame (the rasteriser and the stage together) without the time
to send it:

| Board | Render with the display | Composing only | Composing, share of the mean render |
|---|---|---|---|
| Teensy 4.1, ILI9341 320x240 on SPI at 30 MHz | 2.1 to 22.7 ms, mean 10.8 ms | 0.8 to 3.6 ms, mean 2.1 ms | 20% |
| T-Display S3, ST7789 320x170, 8-bit parallel | 3.8 to 25.2 ms, mean 13.2 ms | 3.0 to 12.1 ms, mean 7.2 ms | 55% |

On the Teensy most of a frame is sending the pixels of the bounding box, at
its old and its new place, so the largest gain there is in sending fewer
pixels (plan step 8: the stage skips the empty parts of a shape's bounding
box). On the T-Display S3 composing is the larger part.

The two rows of the table are not the same work, because the icon has twice
the area on the 320x240 display. With the same scene at the same size on both
boards (320x170, pixels discarded), the T-Display S3 composes 5.0 times slower
than the Teensy 4.1 (7.0 ms against 1.4 ms per frame of the example), and 7.3
times slower for the scene of `examples/012-benchmark`, so the cause is not in
the rasteriser. The cause is the processor: its clock is 2.5 times lower (240
MHz against 600 MHz), and it needs 1.5 to 1.7 clock cycles per instruction
where the Teensy 4.1 needs 0.5 to 0.9. Code in flash, PSRAM, the optimisation
level, `double` arithmetic and the 64-bit divisions of `beginLine` were each
checked and are not the cause (`MEASUREMENTS.md`, "Composing compared").

Of the render of the unchanged icon on the T-Display S3 (11.1 ms for 17,202
pixels), `renderSpan` of the rasteriser is 49%, `beginLine` is 14%, and the
stage (blending onto the line and conversion to RGB565) is 37%. On the Teensy
4.1 (2.2 ms) the shares are 59%, 13% and 28%. The T-Display S3 is slower for
every kind of instruction, so no single part of the code is the cause, and a
change that needs fewer instructions per pixel makes both boards faster.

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
  and relative), `<rect>` (also with rounded corners), `<circle>`, `<ellipse>`,
  `<polygon>`, `<polyline>`, `<g>`.
- `transform` attributes on any element, nested to any depth, and the
  `viewBox`.
- `fill` as an attribute or in `style`, `fill-rule` (even-odd and non-zero),
  `fill-opacity` and `opacity`. A value set on a group or on the root element
  applies to the elements inside it. With no fill, an element is black.
- Colors as `#rgb`, `#rrggbb`, `rgb(r,g,b)` and the color names of SVG.
- Second file onward: `<linearGradient>` and `<radialGradient>` with their
  stops and `gradientTransform`.
- It stops with a message for anything it cannot convert: an embedded image,
  text that is not curves, a stroke, a clip path, a mask, a filter, a `<style>`
  element, `<use>`. An element with a gradient fill stops it only if no option
  leaves that element out, so the icon and the logo can be converted now
  without their background.

### Steps

All geometry is in units of 1/16 pixel after the scale of the options is
applied. Every point is rounded to a whole unit as soon as it is made, so the
steps work on the points that the header will hold.

1. **Read.** The result is a list of elements in paint order, each with its
   outlines, fill, fill rule and opacity.
2. **Lines and quadratic curves only.** Each cubic curve is replaced by n
   quadratic curves over equal parts of its parameter, where n is the smallest
   number for which the difference is below a tolerance (default 0.05 pixel).
   An arc is first replaced by cubic curves. The rasteriser therefore needs no
   cubic curves for imported drawings. A curve that is straight within half a
   unit becomes a line. A curve that turns by more than a right angle is cut
   at the point where it bends most, because such a curve can lie on itself.
3. **Cut at every crossing.** Each pair of pieces whose bounding boxes overlap
   is tested: two lines exactly in whole numbers, a line and a curve by the
   quadratic formula, two curves by halving both until the boxes are smaller
   than a quarter of a unit. Rounding the cut points moves the pieces a
   little, which can make new crossings, so the step repeats until no crossing
   is found (at most 40 rounds). Three rules keep this from going on without
   end where outlines are very close to each other. The distance `weld` is the
   tolerance plus one unit (1.8 units, 0.11 pixel, by default):
   - A piece is also cut where an end of another piece lies within `weld` of
     it, and the cut uses that end as its point.
   - A cut that would be within 1.5 x `weld` of an end of the piece is not
     made. The two points become one point.
   - Two pieces between the same two points, with middles within `weld`, are
     one piece. Its fills come from both. If the two came from one element in
     opposite directions, they cancel and the piece is removed.

   Two curves that leave a shared point at a small angle are cut further on
   only if one changes from one side of the other to the other side.
4. **Remove short pieces.** The ends of a piece shorter than the minimum
   length become one point, the shortest piece first.
5. **Find the fill on each side of each piece.** A ray starts at a point on
   the piece itself (the middle) and crosses all other pieces. Each piece
   holds which elements it is an outline of and in which direction, so the
   crossings give, for every element, how often its outline winds around the
   position just to one side of the piece. The count on the other side differs
   by the piece's own elements. The element's fill rule says whether a count
   is inside. The fill is the highest opaque element that the position is
   inside, with the translucent elements above it mixed in: a translucent fill
   over solid fills becomes a new solid fill with the combined color. Holes
   (the inside of an "a" or "o") need no special handling.
6. **Remove what is not needed.** A piece with the same fill on both sides is
   removed. This removes everything hidden under an opaque area, and the edge
   between two overlapping areas of one color.
7. **Simplify.** Two pieces of one original edge are joined again if the edge
   that crossed them was removed. Lines that continue in one direction are
   joined. Curves are joined within a tolerance (see "Joining curves" below).
   If a joined piece crosses another piece, that join is not made. Equal
   points become one entry of the point table.
8. **Check.** Four checks, each with a number in the report:
   - At every point, the fills between neighbouring edges around the point
     must agree.
   - No two edges of the result cross.
   - The script draws the result from its edges with their two fills, as the
     rasteriser reads them: 16 rows per pixel, with the exact covered length
     of each pixel along a row. Walking along a row, each edge must be entered
     from the fill that the row is in. An area where this fails is drawn in
     magenta, and its size is reported. The picture is written as
     `preview.<name>.png`.
   - The script draws the original elements in the same way, in paint order,
     and reports the largest difference between the two pictures. It also
     reports the largest distance of a point on the edges of the result from
     the outlines of the drawing.

   The header is not written if the fills around a point do not agree or the
   magenta area is larger than 0.02 pixel.
9. **Write.** The header, and a line with the number of points, edges and
   fills, and the flash and RAM that the shape needs.

Differences from the first design, and why:

- The fill of each side was to be sampled at a position a small distance left
  and right of the piece. The distance had no good value: a thin area needs a
  small one and rounding needs a large one. Counting from a point on the piece
  itself has no distance.
- Crossings were to be found once, with boxes of 1/64 pixel. Points are whole
  units, so a finer search has no use, and the cut has to repeat because the
  rounding moves pieces.
- The check was to use 4 x 4 samples per pixel. A sample that changes sides
  changes the pixel by 16 of 255, which hid the real differences. With exact
  lengths along 16 rows, the flat icon differs by 13 of 255 at most.

Step 5 finds the fills of each piece separately. If a wrong fill appears in
practice (the check reports it), the replacement is to build the areas from
the pieces and find the fill once per area.

The preview is also the reference for the host tests of the rasteriser: the
test draws the same `ShapeData` and compares the pixels. `render_edges` in the
script takes a matrix, for the tests of plan step 4.

### Results of the importer (30 December 2026)

Default options, on the Mac. The RAM is what `Rasteriser` allocates for the
shape as it is written now (lines only; "The rasteriser as written" has the
formula), with every curve counted as two pieces. It is calculated, not
measured.

| Drawing | Edges | Points | Flash | RAM (calculated) | Largest pixel difference | Largest distance |
| --- | --- | --- | --- | --- | --- | --- |
| Flat icon | 73 (24 lines, 49 curves) | 119 | 1140 bytes | 2756 bytes | 13 of 255 | 0.046 pixel |
| Icon, `x-background` | 69 | 115 | 1084 bytes | 2548 bytes | 13 of 255 | 0.046 pixel |
| Logo, `x-background` | 420 (58 lines, 362 curves) | 779 | 6548 bytes | 9444 bytes | 25 of 255 | 0.095 pixel |

The flat icon takes about 0.15 s and the logo about 0.35 s. The flat icon has 78
pieces after step 2, 90 after 12 cuts, 77 after step 6 and 73 after step 7.
Its preview differs from the picture that macOS makes of the SVG (`sips`) by
15 of 255 at most.

Tests that are not in the repository (they were run from a temporary folder):
18 hand-written drawings (touching areas, shared curves, the same circle three
times with different start points, both fill rules, opacity, transforms,
nested groups, areas outside the `viewBox`) and 6 that must be refused all
gave the expected result. Of 2000 random drawings (rectangles, circles,
polygons, curved outlines with loops, and pairs of areas on one curve that is
divided differently in each), none gave an invalid result, a crossing or an
unfinished cut. The largest distance was 0.31 pixel and the largest pixel
difference 79 of 255, both in single places where several points of different
outlines lie within about 0.2 pixel of each other.

Limits found:

- Outlines closer than `weld` for some length become one edge, and an area
  thinner than that between them is lost.
- Each of the three rules of step 3 can move a point by up to 1.5 x `weld`
  (0.17 pixel), and two can act on the same place.
- The time grows with the square of the number of pieces, because every pair
  is tested.

### Joining curves

This reduces the number of curves, as the Simplify command of the Flash
authoring tool did. It is optional: a tolerance of 0 turns it off. It is part
of the importer and uses no library.

It runs after the areas are cut apart (in step 7), on the edges themselves,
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

The check in step 8 reports the largest difference between the result and the
original drawing, so the effect of a tolerance is visible as a number and in
the PNG.

Packages that were considered and do not fit: `simplification`, `rdp`,
`visvalingamwyatt` and `shapely` reduce the points of lines made of straight
segments only. `fonttools` has `cu2qu` (a cubic curve to the fewest quadratic
curves, usable for step 2, which the script does itself) and `qu2cu` (quadratic curves to fewer cubic
curves), but nothing that joins quadratic curves into fewer quadratic curves.
The `simplify` of `skia-pathops` removes overlaps and does not reduce curves.
Inkscape's Simplify command fits cubic curves to points and works on one path
at a time.

### Options

Options are parts of the file name (`logo.s-0.5.o-centre.svg`) or follow the
paths on the command line: scale (`s-`), tolerance (`t-`, default 0.05 pixel),
simplification tolerance (`j-`, default 0, which joins no curves), corner angle
(`c-`, default 15 degrees), minimum edge length (`m-`, default 0.125 pixel),
the origin (`o-topleft` or `o-centre`: the point that the shape rotates about),
and elements to leave out (`x-`). The files have no `id` attributes, so
elements are named by their number in paint order, and `x-background` leaves
out a first element that is a rectangle of the size of the `viewBox`.
`extras/scripts/vector/README.md` describes them for users.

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

Memory that `Rasteriser` allocates: transformed points 4 bytes each, sorted
pieces 4 bytes each (two for most curves), 52 bytes for each edge that one
line crosses and 36 bytes for each straight part of an edge in one line (see
"The rasteriser as written"). The flat icon without its background (115
points, 69 edges, 13 active) needs about 2.5 KB. The active list holds the
edges of all layers at once.

## Not in the first version

Strokes, cubic curves, image fills, a winding rule, animation, and more than one
layer from the importer.

## Plan

The importer and the rasteriser are built side by side, one SVG file at a time.

1. Importer for solid fills: all steps above, tested on the flat icon. Done on
   30 December 2026, except that its tests are not in the repository.
2. `ShapeData` and the rasteriser with lines, solid fills and layers. Done on
   30 December 2026. Host tests:
   - the area of a triangle against the sum of alpha;
   - a point inside a scanline;
   - two opaque fills on a shared diagonal edge give alpha 255 in every pixel;
   - an opaque layer over another layer gives the same pixels as the lower area
     cut by hand.
3. Quadratic curves: forward differencing and the split at the top or bottom
   point. Done on 30 December 2026. Tests: the area and symmetry of a circle;
   the flat icon against the PNG of the importer.
4. The display object: transform, bounds, dirty areas. Done on 30 December
   2026. Tests: rendering in several dirty areas gives the same pixels as one
   full render; the flat icon rotated and scaled against a PNG that the
   importer draws with the same matrix.
5. An example with the flat icon, a scene in the host benchmark, and firmware
   builds for the T-Display S3 and a Teensy with frame times in
   `MEASUREMENTS.md`. Done on 30 December 2026: `examples/027-shape`, built
   by `../sdk-testing/040-shape`, three rows in the host benchmark, and times
   from a Teensy 4.1 and a T-Display S3 (see "Example and measurements").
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

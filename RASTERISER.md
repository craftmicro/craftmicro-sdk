# Vector rasteriser: design and plan

Status on 30 December 2026: steps 1 to 8 of the plan are done (step 7: "The logo"; step 8: the strokes, and the bands with which the stage skips the empty parts of a shape's bounding box, "Bands"; the other items of step 8 are now issues on the project board). Step 9, the investigation of quality settings, is done ("Quality settings": `Shape::antialias` chooses antialiasing always, never, or only at rest, and drawing without it saves 22% to 35% of the composing time; curves are now drawn within 1/8 pixel instead of 1/32). Step 10, a faster conversion to RGB565, is done (`convertSpan565` and `convertSpan565Swapped`; `MEASUREMENTS.md`, "Conversion to RGB565"). The importer converts solid fills,
linear and radial gradients, and strokes, which it turns into filled areas (see "Importer", "Results of the importer" and "Strokes").
`data/ShapeData.h` and `graphics/Rasteriser.h` draw lines, quadratic curves,
solid fills, gradients and layers (see "The rasteriser as written" and
"Gradients as written"). `display/Shape.h` is the display object (see "The
display object as written"). `examples/027-shape` runs on a Teensy 4.1 and a
T-Display S3 (times in `MEASUREMENTS.md`, host benchmark in "Example and
measurements"). The design is still being refined; open questions are at the
end.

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
struct ShapeFillData  { uint8_t type;                 // 0 solid, 1 linear gradient, 2 radial gradient
                        uint8_t opaque;               // 1 if every pixel of the fill has alpha 255
                        uint16_t gradient;            // index of the gradient of a gradient fill
                        color8888 color; };           // of a solid fill
struct ShapeGradientStopData { uint16_t position;     // 0 is the start of the gradient, 65535 the end
                        color8888 color; };           // ARGB, not multiplied by its alpha
struct ShapeGradientData { float_t matrix[6];         // from a position in the shape (pixels) to one in the gradient
                        const ShapeGradientStopData* stops;
                        uint16_t stopCount; };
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
    uint16_t gradientCount;
    const ShapeGradientData* gradients;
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
  chord within 1/8 pixel of the curve: for n chords the largest distance is
  `|A| / (4 n^2)`, where A is `top - 2 x control + bottom`, so it depends on
  the size of the curve after the matrix. The end of each next chord is made
  by forward differencing (two additions per coordinate, with the steps kept
  multiplied by n so that rounding does not add up). The last chord ends at
  the end of the piece exactly. The distance was 1/32 pixel until 30 December
  2026, chosen from a comparison with the importer's pictures of the flat
  icon: 1/8 pixel gave a largest difference of 31 to 34 of 255, 1/32 pixel 13
  to 16, and 1/64 and 1/128 pixel 11 to 13 with 11% and 24% more segments. It
  is now 1/8 pixel (`CHORD_DISTANCE` in `Rasteriser.cpp`), because a render of
  the logo is 3% to 6% shorter with it and the two pictures could not be told
  apart on a display ("Quality settings", "Curves").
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
  Inside an area that is redrawn, the stage asks the shape for every pixel
  of its bounding box and blends it, also where the shape is empty or opaque.
  A shape that changes is redrawn in bands that follow its outline, and no
  longer in its whole bounding box: see "Bands".

Checked on the host (`test/display/Shape.cpp`, 5 test cases): the four
pictures of the importer through the stage (largest difference 13 of 255); 11
dirty areas of a turned icon, each drawn alone on a wiped display, give the
pixels of a full redraw exactly, and so do two areas in one render; a move by
whole pixels moves every pixel exactly; position, origin, alpha, scale, a
child, visibility, no drawing and recycling; positions far outside the
display, a parent that is far away, and a scale that is too large.

## Gradients as written (30 December 2026)

Plan step 6. "Gradients (second file)" below has the design.

- **Data.** A fill of type linear or radial names a `ShapeGradientData`: its
  stops and a matrix from a position in the shape, in pixels, to a position in
  the gradient. In the gradient's own positions a linear gradient goes from
  x = 0 to x = 1, and a radial gradient is the circle of radius 1 around
  (0, 0). `shape()` returns false for a fill of an unknown type, a fill that
  names a gradient that does not exist, and a gradient without stops.
- **Table.** `shape()` calculates a table of 256 colors for each gradient from
  its stops (entry i is at position i / 255; of two stops at one position the
  later one gives the color from there on). 1024 bytes per gradient, and 32
  bytes for its place on the display.
- **Place.** `transform()` multiplies the matrix of the gradient by the
  inverse of the matrix of the shape, which gives the matrix from a pixel of
  the display to a position in the gradient. `beginLine` calculates the
  position of the centre of pixel 0 of the line. The color of a pixel is the
  color at its centre.
- **Runs.** `graphics/GradientTable.h` has the functions that write a run of
  a gradient from a table: `gradientSpanLinear` and `gradientSpanRadial`. Each
  calculates the position of pixel n from the position of pixel 0 and the
  step per pixel alone, so a pixel has the same color in a run that starts at
  any pixel. The linear run uses fixed point (one addition per pixel). The
  radial run uses floating point and one square root per pixel inside the
  circle; outside it, no root. `EllipticalGradient` and `RadialGradient` of
  the display module use `gradientSpanRadial` too.
- **The square root** is `gradientRoot`, an approximation (the bits of the
  value give an estimate of 1 / root, which one step of Newton's method
  improves) with an error of at most 0.44 entries of the table. `sqrtf` took
  128 cycles on the T-Display S3 and the approximation 41; on the Teensy 4.1
  they take the same time (34 and 32).
- **Where a gradient is drawn.** A run between edges that one fill covers is
  written by `_fillSpan`. A pixel with an edge in it, and a run where fills
  of several layers mix, take the color of the gradient at that pixel
  (`_fillColor`) and mix it as a solid color is mixed. A gradient fill that is
  not opaque gives pixels with the alpha of its table.
- **A sweep from any line.** Found with the tests of this step, and not
  specific to gradients: a sweep that started below the top of an edge
  calculated the x of the edge in one step, and a sweep from the top of the
  shape calculates it line by line, which rounds differently. About one
  pixel of an edge differed by 1 of 255 for each redraw of a part of a shape
  (97 pixels in 191 sweeps of the flat icon, with the code before this step).
  `_activate` now calculates the x as the line-by-line sweep does, and the
  pixels are identical.

Tests (`test/graphics/Rasteriser.cpp`, `test/display/Shape.cpp`): a linear
gradient across and at an angle, with the gray of every pixel checked against
its position; three stops, two stops at one position, one stop, and a
gradient much shorter than a pixel; a radial gradient with rings that are
ellipses; a gradient under a matrix that turns, scales, mirrors or flattens
the shape; a gradient with alpha, and an edge between a gradient and a color;
gradients in layers (under a translucent layer, with alpha over a color, and
opaque over hidden edges); runs of several lengths and starts give identical
pixels; data that is not valid is refused; and the icon with its gradient
against four pictures that the importer draws (`gradient_references` in
`ShapeReferences.h`). In those four, the largest difference of a channel is
within the limits of the flat icon (20, and 100 pixels above 8), and every
pixel that is inside the gradient and away from an edge differs by 1 of 255
at most.

Measured on 30 December 2026 (`MEASUREMENTS.md`, "Gradients"): at 320x170
with the pixels discarded, the icon with its gradient background takes 7.5 ms
(133.8 fps) on the Teensy 4.1 and 34.1 ms (29.3 fps) on the T-Display S3,
where the same shape with one color in place of the gradient takes 4.0 ms
(248.0 fps) and 21.5 ms (46.5 fps).

`examples/027-shape` draws its icons over a rectangle with this gradient
(`examples/resources/craftmicro_background.h`); "With the gradient
background" below has its times. Not done: a gradient is not animated and its
stops cannot be changed after `shape()`.

## Example and measurements (30 December 2026)

`examples/027-shape` shows the flat icon (without its background, origin at
its centre: `examples/resources/craftmicro_icon_flat.h`, 115 points, 69 edges)
in the middle of the stage. It turns once in 18 seconds and its scale goes
between 0.3 and 1.0 of the size that fits the stage in a cycle of 8 seconds,
so the points are calculated again in every frame. A small mirrored copy in a
corner does not change.

The numbers of this section, up to "With the gradient background", were taken
when the scene had one color behind the icons (the stage color). The scene
now has a second `Shape` behind them, a rectangle with a radial gradient.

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
the pixels (`extras/adapters/display/Null_display.h`), which gives the time
to compose a frame (the rasteriser and the stage together) without the time
to send it:

| Board | Render with the display | Composing only | Composing, share of the mean render |
|---|---|---|---|
| Teensy 4.1, ILI9341 320x240 on SPI at 30 MHz | 2.1 to 22.7 ms, mean 10.8 ms | 0.8 to 3.6 ms, mean 2.1 ms | 20% |
| T-Display S3, ST7789 320x170, 8-bit parallel | 3.8 to 25.2 ms, mean 13.2 ms | 3.0 to 12.1 ms, mean 7.2 ms | 55% |

On the Teensy most of a frame is sending the pixels of the bounding box, at
its old and its new place, so the largest gain there is in sending fewer
pixels (plan step 8: the stage skips the empty parts of a shape's bounding
box, done later that day: "Bands"). On the T-Display S3 composing is the
larger part.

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

### With the gradient background (30 December 2026)

The scene now draws the icons over `examples/resources/craftmicro_background.h`:
a `Shape` of one rectangle (4 points, 4 edges, 176 bytes of flash, about 2 KB
of RAM) whose fill is the radial gradient of the icon's drawing. It covers the
stage and does not change, so the stage draws it again only inside the areas
that the turning icon makes dirty. A partial redraw gives the same pixels as a
full redraw (the rows `shape` and `shapefull` of the host benchmark end with
the same picture).

Host benchmark, as above:

| Row | Before | With the gradient background |
|---|---|---|
| `shape` | 94.5 µs | 126.0 µs |
| `shapestill` | 158.3 µs | 220.4 µs |
| `shapefull` | 229.9 µs | 360.6 µs |

On boards (`MEASUREMENTS.md`, "With a gradient background"), means of 24
seconds of the example:

| Board | Render with the display | Composing only | Composing before |
|---|---|---|---|
| Teensy 4.1, ILI9341 320x240 | 12.5 ms (80.1 fps), longest 26.7 ms (37.4 fps) | 3.9 ms (255.3 fps), longest 7.5 ms (133.4 fps) | 2.1 ms (476.4 fps) |
| T-Display S3, ST7789 320x170 | 17.4 ms (57.3 fps), longest 34.4 ms (29.1 fps) | 11.5 ms (87.1 fps), longest 21.3 ms (47.0 fps) | 7.2 ms (138.5 fps) |

The gradient adds 1.8 ms to the mean composing time on the Teensy 4.1 and 4.3
ms on the T-Display S3: every pixel inside a dirty area now takes one color
from the gradient (one square root) and one more blend onto the line. On the
T-Display S3, 22 of 717 renders were longer than a frame period of 33.3 ms,
by 1.0 ms at most, while the icon is near its largest size, so the example no
longer holds 30 frames per second there at every moment (with the bands,
added later that day, the longest render is 29.6 ms: "Bands"). The colors of the
gradient differ by few steps of RGB565, so the rings show as bands in the
host's pictures; the SDK does not dither.

## Bands: the stage skips the empty parts of the bounds (30 December 2026)

Before this, the stage redrew a changed shape in its bounding box, at its old
and its new place. Every pixel of those boxes was composed (all objects under
and over the shape too) and sent, also in the corners that the shape does not
reach. A drawing that is turned by 45 degrees fills about half of its box.

Now a display object can give the stage smaller areas:
`DisplayObject::drawnAreas(areas, capacity, clean)`. The default gives none,
and the stage then uses the bounds as before. For an object that is dirty the
stage asks first for the areas of the last render (`clean` true), then for
the areas of the current place (`clean` false), and adds all of them to its
dirty areas. The object keeps one list: the call for the current place
replaces it.

`Shape` gives horizontal bands:

- The lines of the bounds are divided into at most 8 bands of 8 lines, or of
  the next power of two that needs no more than 8 bands. A band starts on a
  line of the stage that is a multiple of its height, not on the first line
  of the shape. The bands of the last render and of the current place then
  cover the same lines, so the stage merges each pair into one area. With
  bands counted from the top of the shape, a band of one render would overlap
  two bands of the other, the stage would merge all of them, and the result
  would be the whole box again.
- The columns of a band are from `Rasteriser::bands`: for each edge, the part
  of the line between its two ends that is inside the band, and for a curve
  the part of the triangle of its two ends and its control point. A curve is
  inside that triangle. The band is taken 1/16 pixel higher at its top and
  bottom and 3/16 pixel wider, because the rasteriser rounds the point where
  it cuts a curve.
- The stage merges two areas if that adds 128 pixels or fewer
  (`CRAFTMICRO_DIRTY_MERGE_PIXELS`), so the bands of an upright rectangle
  become one area again, and those of a small shape too.
- A shape with a filter gives no bands, because a filter can change a pixel
  that the drawing leaves empty. A shape that is hidden or removed is redrawn
  in its whole box.
- A shape gives no bands if its box has fewer than 2,048 pixels, or fewer
  than 8 pixels for each edge of the drawing (`Shape::BAND_MIN_PIXELS`,
  `BAND_PIXELS_PER_EDGE`). To make the bands takes time for every edge, and
  the bands save time for every pixel that they leave out, so for a small
  drawing the box is faster: see the table below. The two limits are between
  the sizes that were measured and were not tuned further. The limit per edge
  is the larger of the two only for a drawing of more than 256 edges.
- The fill outside the outermost edges of a line must be nothing, which is so
  in every drawing from the importer.
- A shape uses up to 8 of the stage's dirty areas (`CRAFTMICRO_DIRTY_AREAS`,
  8 by default). When there are more areas than that, the stage merges the
  two that add the fewest pixels, as before.

Two more changes were needed, because each band is a separate area:

- The rasteriser continues from the line before only if an area starts on
  the line directly after the last line that it drew. Any other area starts
  again from the first piece of the drawing. The stage now renders its dirty
  areas in order from the top of the display down (by y, then x), so the
  bands of one shape follow each other. The stage's merging leaves the areas
  in another order. The gain of the order alone was not measured.
- When the rasteriser starts below the top of the shape, it calculated the
  points of every piece above the first line before it found that the piece
  ends above that line. It now leaves those pieces out by the lowest of the
  points of their edge.

Cost: the columns of the bands are calculated once per render of a changed
shape. An edge whose points are all inside one band costs comparisons only;
any other edge is cut at the edges of each band that it reaches, with one
division per cut (a curve as the three sides of its triangle). Each area also
has the fixed cost of an area on the display (a window command, and
`drawBegin` and `drawEnd` of the adapter). The time that the rasteriser needs
for the edges of each line does not change, because the bands hold the same
lines as the box.

Bands against the box inside one firmware, without a display: the drawing
turns once in 120 renders over the gradient background on a `NullDisplay` of
320x170 pixels, at a fixed scale (1.0 is the size that fits the display) or
with the scale of the example (0.3 to 1.0). A temporary switch in
`Shape::drawnAreas` chose the box, the bands, or the bands calculated and
then not used. Mean time of a render:

| Board | Drawing and scale | Box | Bands | Pixels, box | Pixels, bands | To calculate the bands |
|---|---|---|---|---|---|---|
| T-Display S3 | Logo, 1.0 | 22,274 µs (44.9 fps) | 19,581 µs (51.1 fps) | 12,926 | 8,418 | 436 µs |
| T-Display S3 | Logo, 0.3 to 1.0 | 14,244 µs (70.2 fps) | 13,224 µs (75.6 fps) | 6,354 | 4,340 | 348 µs |
| T-Display S3 | Icon, 1.0 | 15,789 µs (63.3 fps) | 14,489 µs (69.0 fps) | 12,523 | 10,325 | 207 µs |
| T-Display S3 | Icon, 0.3 | 3,580 µs (279.3 fps) | 3,809 µs (262.5 fps) | 1,171 | 1,171 | 213 µs |
| Teensy 4.1 | Logo, 1.0 | 4,699 µs (212.8 fps) | 4,182 µs (239.1 fps) | 12,926 | 8,418 | 56 µs |
| Teensy 4.1 | Logo, 0.3 to 1.0 | 2,955 µs (338.4 fps) | 2,750 µs (363.6 fps) | 6,354 | 4,340 | 48 µs |
| Teensy 4.1 | Icon, 1.0 | 3,397 µs (294.4 fps) | 3,140 µs (318.5 fps) | 12,523 | 10,325 | 20 µs |
| Teensy 4.1 | Icon, 0.3 | 783 µs (1,277.1 fps) | 803 µs (1,245.3 fps) | 1,171 | 1,171 | 18 µs |

At scale 0.3 the icon's box has about 1,200 pixels, the stage merges the
bands into one area again, and the render is 229 µs (6%) slower on the
T-Display S3 with nothing gained. The limit of 2,048 pixels was added after
this table, so a shape of that size now gives no bands. The logo at scale 0.3
(254 edges, about 1,200 pixels) was 276 µs (4%) slower with bands before the
limit of 8 pixels per edge, and has the time of the box with it. In its first
form `Rasteriser::bands` cut every edge at every band; for the logo it then
took 661 µs on the T-Display S3 and 132 µs on the Teensy 4.1, against 305 µs
and 57 µs now (called alone, at one scale).

Host benchmark (`test/benchmark`, 320x240, the same pictures as before by
their hash):

| Row | Pixels per frame, box | Pixels per frame, bands | Areas per frame | Processor time, box | Processor time, bands |
|---|---|---|---|---|---|
| `shape` (two icons turn over the gradient) | 17,918 | 14,529 (-19%) | 4.1 | 126 µs | 114 µs (-10%) |
| `shapestill` (the same icons redrawn in place) | 36,616 | 27,648 (-24%) | 6.0 | 220 µs | 182 µs (-17%) |
| `logo` (the logo turns over the gradient) | 21,005 | 13,287 (-37%) | 5.9 | 201 µs | 182 µs (-10%) |

The processor time falls less than the pixels, because the host has no
display: the time to send, which is in proportion to the pixels, is not in
it. The times of the examples on the two boards, with a display, are in
`MEASUREMENTS.md` ("With bands"). Mean of the renders with the display, box
against bands: the logo 10.8 to 8.1 ms (92.8 to 122.8 fps) on the Teensy 4.1
and 18.9 to 16.5 ms (53.0 to 60.7 fps) on the T-Display S3; the icons of
`examples/027-shape` 12.5 to 10.9 ms (80.1 to 92.1 fps) and 17.4 to 15.9 ms
(57.3 to 62.9 fps).

Checked on the host: for the flat icon, the icon with a stroke and the logo
at 40 angles, scales and positions (some mirrored), no pixel that the
rasteriser draws is outside the bands of 8, 16, 32 or 64 lines; a square on
its corner has bands at most one pixel wider than its sides; and a shape that
turns, moves, changes size and leaves the display over 72 renders shows, after
every render, exactly the pixels of a redraw of everything, while it sends
less than 85% of the pixels of the boxes; a shape with a filter and a shape
of fewer than 2,048 pixels are redrawn in their box; and the areas of a
render reach the display in order from the top down
(`test/graphics/Rasteriser.cpp`, `test/display/Shape.cpp`).

Not done: inside a band the stage still asks the shape for every pixel and
blends it, also where the shape is empty or opaque.

## The logo (30 December 2026)

Plan step 7. `resources/craftmicro-logo-320x240.svg` is the first drawing with
many curves: the word "Craft" in a script typeface, "micro", and a small icon.
It was converted at five simplification tolerances (`j-`, "Joining curves"
below), each with its gradient background and without it (`x-background`).
A timing sketch (not in the repository) ran all ten on a Teensy 4.1 and a
T-Display S3, on a `NullDisplay` of 320x240 pixels, both built with `-O2`.

Size and error, for the logo with its background. The RAM is what the
rasteriser had allocated on the Teensy 4.1 after the logo was drawn at 24
angles (the difference of the used heap). "Pixels changed" is the number of
pixels of the importer's check whose coverage differs by more than 16 of 255
from the drawing, taken from the conversion without the background, where an
edge between black and nothing gives the largest difference.

| Tolerance | Edges | Points | Flash | RAM (measured) | Largest distance | Pixels changed |
|---|---|---|---|---|---|---|
| `j-0` (off) | 424 | 783 | 6,676 bytes | 12,328 bytes | 0.095 pixel | 12 |
| `j-0.05` | 311 | 563 | 4,892 bytes | 10,568 bytes | 0.095 pixel | 17 |
| `j-0.1` | 258 | 460 | 4,056 bytes | 9,744 bytes | 0.110 pixel | 83 |
| `j-0.2` | 216 | 379 | 3,396 bytes | 9,096 bytes | 0.203 pixel | 403 |
| `j-0.5` | 176 | 299 | 2,756 bytes | 8,168 bytes | 0.493 pixel | 1,095 |

Time, Teensy 4.1 / T-Display S3. "Transform" is `Rasteriser::transform` (the
points and the pieces), which a shape does once per frame while it turns or
changes size. "Still" is a render of the whole display with the logo and its
gradient. "Turning" is the logo without its background at 0.8 of its size,
turned by 3 degrees per render over a stage color (about 20,800 pixels per
render).

| Tolerance | Transform | Still, whole display | Turning |
|---|---|---|---|
| `j-0` (off) | 261 µs / 1,226 µs | 12,978 µs (77.1 fps) / 59,436 µs (16.8 fps) | 4,243 µs (235.7 fps) / 21,370 µs (46.8 fps) |
| `j-0.05` | 193 µs / 910 µs | 12,918 µs (77.4 fps) / 58,565 µs (17.1 fps) | 4,136 µs (241.8 fps) / 20,546 µs (48.7 fps) |
| `j-0.1` | 163 µs / 771 µs | 12,919 µs (77.4 fps) / 58,329 µs (17.1 fps) | 4,094 µs (244.3 fps) / 20,212 µs (49.5 fps) |
| `j-0.2` | 137 µs / 657 µs | 12,893 µs (77.6 fps) / 58,106 µs (17.2 fps) | 4,067 µs (245.9 fps) / 19,960 µs (50.1 fps) |
| `j-0.5` | 110 µs / 518 µs | 12,863 µs (77.7 fps) / 57,769 µs (17.3 fps) | 4,039 µs (247.6 fps) / 19,790 µs (50.5 fps) |

What the numbers say:

- The tolerance changes the time of a render very little: 0.5% to 2% for the
  still logo and 3.5% to 5.4% for the turning logo at `j-0.1`. The time of a
  render depends on the number of pixels and on the edges that one line
  crosses (32 at most at every tolerance), not on the number of edges of the
  drawing. Only the transform is in proportion to the edges.
- The gain of joining curves is in memory: at `j-0.1`, 39% less flash and 21%
  less RAM than without it.
- **Chosen tolerance: 0.1 pixel.** Its largest distance from the drawing
  (0.110 pixel) is about the same as the distance that the conversion of
  cubic curves to quadratic curves already makes without joining (0.095
  pixel, tolerance `t-0.05`), and enlarged pictures of the result show no
  difference from `j-0`. At 0.2 the distance doubles and five times as many
  pixels change, for 660 bytes less flash; at 0.5 the small circles of the
  icon lose their shape. `j-0.05` changes almost no pixel and saves about two
  thirds of what `j-0.1` saves. The tolerance is in pixels of the converted
  size, so a drawing that will be shown enlarged should be converted at that
  larger scale (`s-`). The default of the importer stays 0.
- The importer's estimate of the RAM is too low for this drawing: 8,124 bytes
  for `j-0.1`, where 9,744 were measured. After `shape()` and `transform()`
  the rasteriser had 8,184 bytes, as estimated; the arrays for the segments of
  one line then grew to 72 segments while the logo was drawn, where the
  estimate allows for about 40 (the edges that one line crosses plus 8). A curve
  that is nearly level gives several segments on one line.
- On the T-Display S3 one time did not fit: the first "turning" scene of the
  sketch took 28.9 ms where the same scene took 21.4 ms when the scenes ran
  again in the other order (the table has the second run). The cause was not
  found. The sketch makes a new `App` for each scene and does not free the
  earlier ones.

The logo at `j-0.1` without its background is
`examples/resources/craftmicro_logo.h` (456 points, 254 edges of which 205 are
curves, 3,936 bytes of flash). The host benchmark draws it over the gradient
background of `examples/027-shape` in two rows: `logo` (0.8 of its size,
turned by 3 degrees per frame: 203.9 µs for 21,005 pixels per frame) and
`logostill` (its own size, the whole display redrawn: 389.9 µs).

`../sdk-testing/041-logo` shows the same two shapes on a board, with the logo
turning and changing size as the icon of the example does (one turn in 18
seconds, 0.3 to 1.0 of the size that fits the stage). Means of 24 seconds
(`MEASUREMENTS.md`, "The logo"):

| Board | Render with the display | Composing only | Pixels per render |
|---|---|---|---|
| Teensy 4.1, ILI9341 320x240 | 10.8 ms (92.8 fps), longest 21.4 ms (46.6 fps) | 4.3 ms (230.8 fps), longest 7.4 ms (134.9 fps) | 11,981 |
| T-Display S3, ST7789 320x170 | 18.9 ms (53.0 fps), longest 32.9 ms (30.4 fps) | 14.4 ms (69.3 fps), longest 23.3 ms (42.9 fps) | 6,051 |

No render was longer than a frame period on either board, so both hold 30
frames per second; the T-Display S3 has 0.5 ms left at the longest render. On
the T-Display S3 composing is 76% of the mean render, and one pixel of a
dirty area costs 2.4 µs to compose, where the icon over the same background
costs 1.4 µs. The likely cause, which was not measured, is that the logo has
more edges on each line (up to 30, in a smaller bounding box).

## Quality settings (30 December 2026)

Plan step 9: which settings make a render shorter at run time, by how much,
and what the picture loses. The investigation tried four settings as a
prototype. Decided by the author that day ("Decided" below): `Shape` has one
setting, `Shape::antialias(Antialias)`; curves are drawn within a fixed 1/8
pixel; the settings for the curves and for the gradient are removed. All
times are in `MEASUREMENTS.md`, "Quality settings of a `Shape`". The
sections "Result" to "Small features left out" describe the prototype, whose
functions `curveTolerance`, `gradientBlock` and `antialiasAtRest` no longer
exist, and its times are with curves within 1/32 pixel.

### Result

| Setting | Composing time saved | With the display (logo, mean) | What the picture loses |
|---|---|---|---|
| No antialiasing | 22% to 29% (T-Display S3), 27% to 35% (Teensy 4.1) | 21% (T-Display S3), 15% (Teensy 4.1) | Every edge has steps of one pixel, and they move along the edge while the shape turns. Parts thinner than a pixel break up |
| Curves within 1/4 pixel (now 1/32) | 3% to 12%: 8% to 12% for the logo, 3% to 7% for the icon | Not measured alone | 108 to 153 pixels of a picture of 320x240 differ by more than 16 of 255, none by more than 64. Not visible in the host's pictures |
| Radial gradient in squares of 2x2 pixels | 2% to 7% while a shape moves over it, 18% to 19% for a redraw of the whole display | Not measured alone | The borders between the color bands of the gradient have steps of 2 pixels |
| The same in squares of 4x4 | 4% to 17%, and 40% to 43% for the whole display | Not measured | Squares of 4 pixels are visible |
| Small separate parts left out | 1% to 4% while the drawing stays readable (host) | Not measured | Whole parts disappear (a letter, the hole in a letter) |

No antialiasing is the only setting that saves a large part of the time. It
does not change the number of pixels that are sent, so the saving with a
display is smaller than the saving in composing: 15% on the Teensy 4.1,
where composing is 48% of a render of the logo, and 21% on the T-Display S3,
where it is 82% (`MEASUREMENTS.md`, "With bands").

### No antialiasing

`Rasteriser::antialias(false)`. A pixel then has the color that the shape has
at the centre of the pixel. For a line, `beginLine` takes one position from
each edge, where the edge passes the centre line of the line (`_sample`,
which moves the edge to the bottom of the line exactly as `_trace` does, so
both settings can be switched at any line). An edge is on the centre line
from its top end to, but not including, its bottom end, so two pieces that
meet on the centre line give one position if one continues the other. The
position becomes a segment over the whole height of the line on the left side
of the first pixel whose centre is at or right of it (`_step`). `renderSpan`
applies such a segment to the fill table before the pixel and calculates no
areas, so every pixel is part of a run of one fill.

What it saves, per pixel that an edge passes through: the areas (`_move`
with an area, `_compose`, which mixes the fills) and, in the stage, the blend
onto the line, because every pixel of the shape now has alpha 255 or 0. A
curve that is nearly level passes through many pixels of one line and now
costs one position for the line. The time that is left is the edges
themselves (`_nextChord`, the sort), the runs, and the stage.

Checked by the tests: a pixel is inside the shape exactly if its centre is
(polygons and a round shape), no pixel of the flat icon is a mix of fills,
the picture differs from the antialiased one only at pixels beside an edge,
any part of a line and a sweep from any line give the same pixels, and (host
program) a partial redraw ends with the picture of a full redraw.

The method has no level between the two. With supersampling (the Flash
player: 1, 4 or 16 samples per pixel) the cost follows the number of samples.
Here the cost of antialiasing is one fixed amount of work for each pixel that
an edge passes through, and a cheaper approximation of the area was not
found.

### No antialiasing only while the shape moves

`Shape::antialias(Antialias::atRest)` (in the prototype:
`antialiasAtRest(true)`). `Shape::transform` runs in every render and
already compares the matrix with the one of the last render. With the
setting, a render in which the matrix or the whole pixels of the position
changed draws without antialiasing; the first render in which nothing changed
turns antialiasing on and marks the shape dirty, so it is drawn once more.
After that the stage draws nothing until the shape moves again.

- While the shape moves, the time is that of no antialiasing (table "With the
  display", setting 3 against 2).
- The render after a stop sends every pixel of the shape again and takes the
  time of a render at full quality. It is one render in which nothing moves.
  If the longest render matters (to hold a frame rate), this setting only
  helps while the shape moves; on the T-Display S3 the render after the stop
  is the longest render of the logo in this setting (21.6 ms against 25.8 ms
  at full quality, where the longest render also redraws the old place).
- `DisplayObject::rotation` and the other setters mark an object dirty also
  if the value is the same. A sketch that sets the same rotation in every
  frame keeps a shape at rest dirty: it is then drawn with antialiasing in
  every frame, as it is without the setting.

### Curves

A curve is drawn as chords that are within 1/32 pixel of it. A larger
distance needs fewer chords: `Rasteriser::curveTolerance(units)`, in 1/32
pixel. Each chord costs a 64-bit division when it first crosses the bottom of
a line, and a segment in every line it ends in.

| Tolerance | Host: the two rows of the logo | Host: the five rows of the icon | Boards, composing: logo | Boards, composing: icon | Largest difference of a color channel (of 255), in pictures of 320x240 | Pixels that differ by more than 16 |
|---|---|---|---|---|---|---|
| 1/16 pixel | Not measured | Not measured | 95% to 96% | 97% to 99% | Not measured | Not measured |
| 1/8 pixel | 91% and 97% | 98% to 102% | 91% to 94% | 95% to 98% | 24 to 32 | 2 to 13 |
| 1/4 pixel | 88% and 96% | 96% to 101% | 88% to 92% | 93% to 97% | 52 to 64 | 108 to 153 |
| 1/2 pixel | 85% and 95% | 95% to 98% | 87% to 90% | 93% to 97% | 108 to 120 | 312 to 522 |

The times of the host vary by about 2% between runs, so the icon's rows show
no certain saving there. Most of the saving is reached at 1/4 pixel. The logo
gains the most, because more of its edges are curves. This is a small saving
for a setting. At 1/8 pixel 2 to 13 pixels of a picture differ by more than
16 of 255, so the fixed distance of 1/32 pixel is closer than it needs to
be. In the picture of the logo at its own size, 1,298 pixels differ: 1,253
of them by one step of RGB565 (4 or 8 of 255), 43 by 12 or 16, and 2 by 24.
A fixed 1/8 pixel, with no setting, would save 6% to 9% of the composing
time of the logo and 2% to 5% of the icon's on both boards. With the display
the mean render of the logo is 3.0% shorter on the Teensy 4.1 (8,365 to
8,110 µs, 119.5 to 123.3 fps) and 5.7% shorter on the T-Display S3 (16,771
to 15,814 µs, 59.6 to 63.2 fps). Not changed.

### Gradients

A radial gradient takes one square root for each pixel
(`gradientSpanRadial`). `Rasteriser::gradientBlock(shift)` gives every square
of `1 << shift` pixels the color at the centre of the square
(`gradientSpanRadialBlocks` in `graphics/GradientTable.h`; the squares start
at multiples of their size, so a partial redraw gives the same pixels). A
redraw of the whole background of the example (54,400 pixels) takes 30.2 ms
on the T-Display S3, 24.4 ms in squares of 2x2 and 18.3 ms in squares of
4x4, so about half of the time of a gradient pixel is the calculation of
its color. While a shape moves over the gradient the saving is 2% to 7% for
2x2, because only the dirty areas are redrawn.

The same time may be saved without a change of the picture: the squared
distance of the pixels of a line is a quadratic in the pixel number, which
whole-number forward differences give exactly, with two additions for each
pixel in place of four multiplications in floating point. That is an
optimisation and not a quality setting, and was not tried.

### Small features left out

The data has no outlines, only edges with a fill on each side, so the only
thing that can be left out without a wrong fill is a separate part: edges
that share no point with the rest. A part inside another part is smaller
than it, so leaving out all parts under a size keeps the fills right. The
logo has 13 parts (one of 149 edges, 12 of 4 to 23 edges), the icons 3 or 4.

Measured on the host with a copy of the logo's data without the parts whose
longer side is under a limit:

| Scale | Limit | Edges left out (of 254) | Time |
|---|---|---|---|
| 0.19 | 1 pixel | 5 | 98% to 99% |
| 0.19 | 2 pixels | 13 | 96% to 99% |
| 0.19 | 4 pixels | 56 | 83% to 88% |
| 0.30 | 2 pixels | 13 | 96% to 97% |
| 0.30 | 4 pixels | 20 | 94% to 96% |

The ranges are of four runs. The first run is left out of the first two
rows: it gave 101% and 110% there, which is variation of the host, because
fewer edges cannot take longer. At a scale of 0.63 only the smallest part (5 edges) is under 4 pixels and none is under
2, so almost nothing is left out where a render is longest. With a limit of
1 or 2 pixels the saving is 1% to 4%. With 4 pixels the letters of "micro"
disappear one by one and the hole of the "o" fills in. To do this at run time the importer would have to
sort the edges of a layer by the size of their part and store the sizes.
Not worth the change for these drawings.

### Decided (30 December 2026)

- **One setting, on `Shape`:** `Shape::antialias(Antialias)`, with
  `Antialias::always` (the default), `Antialias::none` and
  `Antialias::atRest` (no antialiasing in a render in which the drawing
  moved, and one more render with antialiasing when it has stopped). An enum
  and not two switches, because the two switches of the prototype depended
  on each other. `Rasteriser::antialias(bool)` stays as it was in the
  prototype: the rasteriser does not know whether a shape moves. A change of
  the setting marks the shape dirty only if its pixels change.
- **Curves within a fixed 1/8 pixel**, with no setting. With the display the
  mean render of the logo is 3.0% shorter on the Teensy 4.1 and 5.7% shorter
  on the T-Display S3. In the picture of the logo at its own size, 1,298
  pixels differ from the picture with 1/32 pixel, 1,253 of them by one step
  of RGB565. The tests that compare with the importer's pictures now allow a
  largest difference of 44 of 255 (measured 23 to 39; before 13 to 16), and
  the test of a round shape allows an area 1% smaller (measured 0.6%).
- **Removed:** `curveTolerance`, `gradientBlock`
  (`gradientSpanRadialBlocks`) and `antialiasAtRest`.
- **Not done:** small parts are not left out.

Times with the display after these changes (`../sdk-testing/041-logo`,
environments `teensy41-quality` and `t-display-s3-quality`, which show the
three settings in turn; the number of white squares in the corner is the
number of the setting). The logo, mean and longest of the renders that draw:

| Board | `Antialias::always` | `Antialias::none` | `Antialias::atRest` |
|---|---|---|---|
| Teensy 4.1, ILI9341 320x240 | 8,077 µs (123.8 fps), longest 14,455 µs (69.2 fps) | 7,016 µs (142.5 fps), longest 12,892 µs (77.6 fps) | 7,033 µs (142.2 fps), longest 12,893 µs (77.6 fps) |
| T-Display S3, ST7789 320x170 | 15,849 µs (63.1 fps), longest 24,514 µs (40.8 fps) | 12,940 µs (77.3 fps), longest 20,030 µs (49.9 fps) | 12,978 µs (77.1 fps), longest 20,557 µs (48.6 fps) |

Host benchmark with curves within 1/8 pixel (the pictures of the rows with a
`Shape` change): `shape` 114.6 to 110.0 µs, `shapestill` 184.7 to 179.5 µs,
`logo` 173.8 to 159.0 µs, `logostill` 397.6 to 381.4 µs.

Not done, and not decided:

- A default for all shapes in `Common.h`, for a slower processor.
- The radial gradient calculated with whole numbers ("Gradients" above).
- The setters of `DisplayObject` mark an object dirty also if the value is
  the same, which keeps a shape with `Antialias::atRest` antialiased and
  redrawn in every frame if a sketch sets the same value in every frame.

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
- `<linearGradient>` and `<radialGradient>` as a fill (`fill:url(#id)`), with
  their stops (`offset`, `stop-color`, `stop-opacity`, as attributes or in
  `style`), `gradientUnits`, `gradientTransform`, and a reference to another
  gradient (`href`) for the values that one does not set.
- `stroke` (a color or a gradient), `stroke-width`, `stroke-linecap`,
  `stroke-linejoin`, `stroke-miterlimit`, `stroke-opacity` and `paint-order`,
  and `<line>` (see "Strokes").
- It stops with a message for anything it cannot convert: an embedded image,
  text that is not curves, a dashed stroke, a stroke with
  `vector-effect: non-scaling-stroke`, a clip path, a mask, a filter, a
  `<style>` element, `<use>`, a pattern fill, a gradient with a `spreadMethod`
  other than pad, and a radial gradient whose focal point is not its centre.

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
| Flat icon | 73 (24 lines, 49 curves) | 119 | 1148 bytes | 2756 bytes | 13 of 255 | 0.046 pixel |
| Icon, `x-background` | 69 | 115 | 1092 bytes | 2548 bytes | 13 of 255 | 0.046 pixel |
| Icon with its gradient | 73 (24 lines, 49 curves) | 119 | 1212 bytes | 3812 bytes | 13 of 255 | 0.046 pixel |
| Logo, `x-background` | 420 (58 lines, 362 curves) | 779 | 6556 bytes | 9444 bytes | 25 of 255 | 0.095 pixel |
| Logo with its gradient | 424 (62 lines, 362 curves) | 783 | 6676 bytes | 10708 bytes | 16 of 255 | 0.095 pixel |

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
the origin (`o-topleft`, `o-centre` or a point such as `o-120,45.5`: the point
that the shape rotates about), and elements to leave out (`x-`). The files have
no `id` attributes, so elements are named by their number in paint order, and
`x-background` leaves out a first element that is a rectangle of the size of
the `viewBox`. One name is read: an element named `_origin` marks the origin
with the centre of its box and is not drawn (added 30 December 2026, for
sprites made of several shapes that each turn about a joint; Affinity writes
the name of an object as the `id` of a group around it).
`extras/scripts/vector/README.md` describes them for users.

### Gradients (second file)

A gradient is stored as its stops and a matrix of six values that converts a
position in the shape to a position in the gradient, where a radial gradient is
a circle of radius 1 at (0, 0). The matrix makes the rings ellipses when the
SVG has them so. When the matrix of the display object changes, the shape
combines the two matrices once. Along a run, the position in the gradient then
changes by a constant amount per pixel. A radial gradient needs one square root
per pixel. The colors come from a table of 256 entries (1 KB of RAM per
gradient), as in the existing gradients.

In the importer (written on 30 December 2026):

- The matrix of a gradient is the inverse of: the matrix of the element,
  multiplied by `gradientTransform`, multiplied by the position of the
  gradient (`cx`, `cy`, `r`, or `x1`, `y1`, `x2`, `y2`), and for
  `objectBoundingBox` units by the bounding box of the element.
- The fill of an area of the result is still one fill: the elements that
  cover the area, drawn over each other. If a gradient shows there, the result
  is a gradient with the same matrix whose stops are each mixed with what is
  over and under them. That is exact where the opacity of the stops is equal.
  The script stops with a message for the two cases where the result is not a
  gradient: a partly transparent element over a gradient whose stops differ in
  opacity (or such a gradient over other elements), and a partly transparent
  gradient over another gradient.
- A gradient whose stops all have one color becomes a solid fill.
- The preview and the reference pictures give a gradient one color per pixel,
  its color at the centre of the pixel, as the rasteriser does.
- Checked against another program: the preview of the icon with its gradient
  differs from the picture that macOS Quick Look draws of the SVG by 1 of 255
  at most in 75,800 of the 76,800 pixels; the others are at the edges of the
  icon.

### Strokes (30 December 2026)

The data and the rasteriser have no strokes. The importer makes the outline
of each stroke and adds it to the list of elements as one more filled element
with the rule "nonzero", directly after the fill of its own element (before
it, if `paint-order` puts the stroke first). The steps after reading (cut at
every crossing, find the fill on each side, remove what is hidden) then treat
it like any other element. Where a stroke lies over the fill of its own
element or over itself, only the visible edges are written.

The outline is made in the coordinates of the element, before its
`transform`, because the width of a stroke is a length in those coordinates:
a transform that scales the two axes differently makes the stroke wider along
one axis.

- **Sides.** The line at half the width from each segment. For a straight
  segment it is a line. For a curve it is n quadratic curves, one per equal
  part of the parameter, with the smallest n for which no part is further
  than half the tolerance (`t-`) from the exact line. The control point of a
  part is where the directions at its two ends meet.
- **Joins.** On the outside of a corner: a miter (if its length divided by
  the width is at most `stroke-miterlimit`, otherwise a bevel), a round join
  (an arc) or a bevel. On the inside of a corner the outline goes to the
  corner point of the path and out again. That line lies inside the stroke
  and is removed by the later steps.
- **Caps.** Butt, round or square, at both ends of a path that is not closed.
  A path that returns to its start without the command `Z` is not closed and
  has two caps there, as in SVG.
- **Outlines.** A path that is not closed gives one outline (one side, the
  cap, the other side back, the cap). A closed path gives two outlines that
  run in opposite directions, so the area inside the inner one is not filled.
- A gradient as the stroke is placed by the outline of the element, not by
  the outline of the stroke, as in SVG.

Limits:

- The width of a stroke scales with the shape. A stroke that keeps its width
  (`vector-effect: non-scaling-stroke`) and a dashed stroke stop the script.
- A path without length draws nothing. SVG draws a dot there for a round or a
  square cap.
- `stroke-linejoin` values other than miter, round and bevel stop the script.

Checked on 30 December 2026 against the pictures that macOS draws of the same
SVG files (Quick Look, at four times the size and reduced), because the
importer's own check compares the result with the outlines that the importer
made:

| Drawing | Largest difference of a pixel |
|---|---|
| `craftmicro-icon-stroke.svg` | 11 of 255 |
| `craftmicro-icon.svg`, which has no stroke, for comparison | 11 of 255 |
| A test drawing with every cap and join, closed and open paths, a tight curve, a curve that crosses itself, a transform that scales the axes differently, `stroke-opacity`, `paint-order` and a gradient stroke | 16 of 255 |
| A test drawing with sharp corners at four miter limits, repeated points and a path that turns back on itself | 13 of 255 |

The test drawings are not in the repository.

`examples/resources/craftmicro_icon_stroke.h` is the flat icon with its
surround as one stroked path (width 11.8, butt caps), without its background:

| Drawing | Points | Edges | Flash |
|---|---|---|---|
| Surround as a filled area (`craftmicro_icon_flat.h`) | 115 | 69 | 1092 bytes |
| Surround as a stroke (`craftmicro_icon_stroke.h`) | 120 | 72 | 1136 bytes |

The stroke of that drawing does not close at the lower left corner, so the
two pictures differ there.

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
   existing `Gradient` classes where they fit. Tested on the icon. Done on
   30 December 2026 (see "Gradients as written"). The gradient classes of the
   display module draw into a `Box` and stay as they are; the shared part is
   `graphics/GradientTable.h`, which the rasteriser, the new
   `EllipticalGradient` and `RadialGradient` use.
7. The logo. Measure points, edges, memory and frame time, and choose the
   simplification tolerance. Done on 30 December 2026 (see "The logo"): the
   tolerance is 0.1 pixel (`j-0.1`).
8. Later, each separate. Both items that stayed in this list are done:
   - strokes converted to fills, in the importer. Done on 30 December 2026
     (see "Strokes");
   - the stage skips the empty parts of a shape's bounding box. Done on 30
     December 2026 (see "Bands").

   Four items were in this list until 30 December 2026 and are now issues on
   the project board, https://github.com/orgs/craftmicro/projects/1. In
   "Planned": a builder that makes shapes in code (#145), and animation, first
   points moved by code and then keyframes (#146). In "Backlog": a winding
   rule for a layer with one fill (#147), which the builder and animation
   need, and cubic curves in the rasteriser, if quadratic curves need too many
   points (#148).
9. Investigate quality settings that reduce the time of a render at run time,
   as the quality setting of the Flash player did. A shape drawn at a lower
   quality has less antialiasing or none, or its smaller features are not
   drawn. Two uses:
   - the quality is lower all the time, for a slower processor;
   - the quality of a moving object is lower while it moves and is raised
     again when it is at rest.

   Done on 30 December 2026 (see "Quality settings"): `Shape::antialias`,
   and curves within a fixed 1/8 pixel.
10. Investigate a faster conversion to RGB565. `to565` takes 11 instructions
    and 16.7 cycles per pixel on the ESP32-S3, and 10 instructions and 7.1
    cycles on the Teensy 4.1 (`MEASUREMENTS.md`, "Loops").
    Done on 30 December 2026 (`MEASUREMENTS.md`, "Conversion to RGB565").
    `Display::_drawLine` now converts a line with `convertSpan565` or
    `convertSpan565Swapped` (`graphics/src/Color565.cpp`): red and blue with
    one multiply instruction, two pixels per pass of the loop. Cycles per
    pixel of the loop alone, before and after: 9.1 and 5.8 on the Teensy
    4.1, 16.6 and 13.8 on the ESP32-S3 (11 and 9 instructions); for a
    display that takes the high byte first, 9.1 and 7.6 on the Teensy 4.1,
    24.2 and 15.3 on the ESP32-S3 (16 and 10 instructions). A render of the
    whole display takes 1.5% to 5.3% less time with `-O2`, and 9% to 13%
    less with `-Os` on the ESP32-S3. A render of a moving shape sends few
    pixels and takes 0.2% to 0.9% less time. Not tried: the vector
    instructions of the ESP32-S3.

## Open questions

- Names: `Shape`, `ShapeData`, `Rasteriser` (proposed above, not confirmed).
- More questions from the author are still to be discussed.

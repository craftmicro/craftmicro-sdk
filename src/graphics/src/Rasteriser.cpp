#include "../Rasteriser.h"
#include <stdlib.h>
#include <string.h>

namespace craft {

    namespace {

        /**
         * Units of the points per pixel
         */
        const int32_t UNITS = CRAFTMICRO_SHAPE_UNITS;

        /**
         * The height of a whole line, and the width of a whole pixel
         */
        const int32_t FULL = 256;

        /**
         * The area of a whole pixel
         */
        const uint32_t FULL_COVER = 65536;

        /**
         * Flag in Piece::edge: the piece goes down the display from its end toward its start
         */
        const uint16_t REVERSED = 0x8000;

        /**
         * Flag in Piece::edge: the second part of a curve that was cut
         */
        const uint16_t SECOND = 0x4000;

        /**
         * The bits of Piece::edge that hold the index of the edge
         */
        const uint16_t EDGE_INDEX = 0x3fff;

        /**
         * The largest number of chords of one piece, as a shift: 1 << 6 is 64 chords
         */
        const uint8_t MAX_SHIFT = 6;

        /**
         * The largest distance of a chord from the curve that it stands for, in units:
         * 1/8 pixel. A larger distance needs fewer chords and shows as flat parts of a
         * curve; with a smaller one a render takes longer (RASTERISER.md, "Curves")
         */
        const uint32_t CHORD_DISTANCE = 2;

        /**
         * Segments that there is room for at first, on top of one for each edge
         */
        const uint16_t EXTRA_SEGMENTS = 8;

        /**
         * Divide and round to the nearest whole number
         * @param n The number to divide
         * @param d The number to divide by. Must be more than 0
         * @return The result
         */
        inline int32_t divideRounded(int64_t n, int32_t d) {
            return (int32_t)((n >= 0 ? n + d / 2 : n - d / 2) / d);
        }

        /**
         * Find where a curve must be cut so that each part only goes up or only goes down
         * the display: at its highest or lowest point, if that point is between its ends.
         * The y of that point is rounded to a whole unit, so that both parts have their
         * ends on whole units.
         * @param y0 Y of the start of the curve, in units
         * @param yc Y of the control point
         * @param y1 Y of the end
         * @param num (out) The parameter of the cut is num / den, with 0 < num < den
         * @param den (out) See num
         * @param cutY (out) Y of the cut, in units
         * @return false if the curve is not cut
         */
        inline bool curveCut(int32_t y0, int32_t yc, int32_t y1, int32_t& num, int32_t& den, int16_t& cutY) {
            bool above = (yc < y0 && yc < y1);
            bool below = (yc > y0 && yc > y1);
            if (!above && !below) return false;
            // y(t) is highest or lowest at t = (y0 - yc) / (y0 - 2 yc + y1), where it is
            // y0 - (y0 - yc)^2 / (y0 - 2 yc + y1)
            num = y0 - yc;
            den = y0 - 2 * yc + y1;
            if (den < 0) {
                num = -num;
                den = -den;
            }
            int32_t rise = divideRounded((int64_t)num * num, den);
            cutY = (int16_t)(above ? y0 - rise : y0 + rise);
            return true;
        }

        /**
         * Round a coordinate to a whole number of units
         * @param v The coordinate
         * @param out (out) The rounded coordinate
         * @return false if the coordinate does not fit in 16 bits
         */
        inline bool roundUnits(float_t v, int16_t& out) {
            if (!(v > -32768.5f && v < 32767.5f)) return false;
            out = (int16_t)(v < 0 ? v - 0.5f : v + 0.5f);
            return true;
        }

        /**
         * How far outside the exact outline the rasteriser can place a point, in units:
         * across (the division below rounds down, and the point where a curve is cut is
         * rounded to a whole unit)
         */
        const int32_t BAND_MARGIN_X = 3;

        /**
         * The same, up and down
         */
        const int32_t BAND_MARGIN_Y = 1;

        /**
         * Widen the columns of each band that a straight line passes through
         * @param ax X of one end, in units
         * @param ay Y of that end
         * @param bx X of the other end
         * @param by Y of the other end
         * @param top Y of the top of the first band, in units
         * @param shift The height of a band is 1 << shift units
         * @param count The number of bands
         * @param minX The smallest x of each band so far, in units
         * @param maxX The largest x of each band so far
         */
        inline void bandLine(int32_t ax, int32_t ay, int32_t bx, int32_t by, int32_t top, uint8_t shift, int32_t count, int16_t* minX, int16_t* maxX) {
            const int32_t size = (int32_t)1 << shift;
            if (ay > by) {
                int32_t t = ax; ax = bx; bx = t;
                t = ay; ay = by; by = t;
            }
            // The bands that the line reaches. Each band is taken BAND_MARGIN_Y larger at its top and bottom
            int32_t above = ay - BAND_MARGIN_Y - top - 1;
            int32_t below = by + BAND_MARGIN_Y - top;
            if (below < 0) return;
            int32_t first = above < 0 ? 0 : above >> shift;
            int32_t last = below >> shift;
            if (last >= count) last = count - 1;
            for (int32_t i = first; i <= last; i++) {
                // The part of the line inside the band
                int32_t y0 = top + i * size - BAND_MARGIN_Y;
                int32_t y1 = y0 + size + 2 * BAND_MARGIN_Y;
                int32_t x0 = ax, x1 = bx;
                if (y0 > ay || y1 < by) {
                    int32_t dx = bx - ax, dy = by - ay;
                    // The product fits in 32 bits unless the line is longer than 2048 pixels
                    bool small = (dx > -32768 && dx < 32768 && dy < 32768);
                    if (y0 > ay) x0 = ax + (small ? dx * (y0 - ay) / dy : (int32_t)((int64_t)dx * (y0 - ay) / dy));
                    if (y1 < by) x1 = ax + (small ? dx * (y1 - ay) / dy : (int32_t)((int64_t)dx * (y1 - ay) / dy));
                }
                if (x0 > x1) {
                    int32_t t = x0; x0 = x1; x1 = t;
                }
                x0 -= BAND_MARGIN_X;
                x1 += BAND_MARGIN_X;
                if (x0 < -32768) x0 = -32768;
                if (x1 > 32767) x1 = 32767;
                if (x0 < minX[i]) minX[i] = (int16_t)x0;
                if (x1 > maxX[i]) maxX[i] = (int16_t)x1;
            }
        }

    } // namespace

    Rasteriser::Rasteriser() {}

    Rasteriser::~Rasteriser() {
        _free();
    }

    void Rasteriser::_free() {
        free(_points);
        free(_pieces);
        free(_active);
        free(_segments);
        free(_open);
        free(_table);
        free(_gradients);
        free(_gradientTables);
        _gradients = nullptr;
        _gradientTables = nullptr;
        _points = nullptr;
        _pieces = nullptr;
        _active = nullptr;
        _segments = nullptr;
        _open = nullptr;
        _table = nullptr;
        _data = nullptr;
        _valid = false;
        _hasLine = false;
        _pieceCount = 0;
        _activeCount = 0;
        _segmentCount = 0;
        _tableCount = 0;
        _capacity = 0;
        _segmentCapacity = 0;
        _tableCapacity = 0;
        _x = 0;
        _y = 0;
        _x2 = -1;
        _y2 = -1;
    }

    bool Rasteriser::_reserveEdges(uint16_t edges) {
        if (edges <= _capacity) return true;
        void* p = realloc(_active, sizeof(ActiveEdge) * edges);
        if (!p) return false;
        _active = (ActiveEdge*)p;
        _capacity = edges;
        return true;
    }

    bool Rasteriser::_reserveSegments(uint16_t segments) {
        if (segments <= _segmentCapacity) return true;
        // Each array is replaced on its own. If one of them cannot grow, the ones that did
        // are larger than needed and the capacity stays as it was
        void* p = realloc(_segments, sizeof(Segment) * segments);
        if (!p) return false;
        _segments = (Segment*)p;
        p = realloc(_open, sizeof(OpenSegment) * segments);
        if (!p) return false;
        _open = (OpenSegment*)p;
        // One entry per layer, and at most two new entries for each segment of a line
        uint32_t entries = (uint32_t)_data->layerCount + 2 * (uint32_t)segments;
        if (entries > 0x7fff) return false;
        p = realloc(_table, sizeof(TableEntry) * entries);
        if (!p) return false;
        _table = (TableEntry*)p;
        _tableCapacity = (uint16_t)entries;
        _segmentCapacity = segments;
        return true;
    }

    bool Rasteriser::shape(const ShapeData* data) {
        _free();
        if (!data || !data->pointCount || !data->edgeCount || !data->layerCount) return false;
        // Two bits of a piece's edge index are flags, and a layer is stored in 8 bits
        if (data->edgeCount > EDGE_INDEX || data->layerCount > 256) return false;
        // A curve can become two pieces
        uint32_t pieces = data->edgeCount;
        for (uint16_t i = 0; i < data->edgeCount; i++) {
            if (data->edges[i].control != CRAFTMICRO_SHAPE_NO_CONTROL) pieces++;
        }
        _points = (ShapePointData*)malloc(sizeof(ShapePointData) * data->pointCount);
        _pieces = (Piece*)malloc(sizeof(Piece) * pieces);
        _data = data;
        uint32_t edges = (uint32_t)data->maxActiveEdges + 2;
        if (edges < 8) edges = 8;
        if (edges > 0x1fff) edges = 0x1fff;
        if (!_points || !_pieces || !_reserveEdges((uint16_t)edges) || !_reserveSegments((uint16_t)(edges + EXTRA_SEGMENTS))
            || !_buildGradients()) {
            _free();
            return false;
        }
        return transform(nullptr);
    }

    bool Rasteriser::_buildGradients() {
        uint16_t count = _data->gradientCount;
        // Every fill must be of a known kind, and a gradient fill must name a gradient
        for (uint16_t i = 1; i < _data->fillCount; i++) {
            const ShapeFillData& f = _data->fills[i];
            if (f.type == (uint8_t)ShapeFillType::Solid) continue;
            if (f.type != (uint8_t)ShapeFillType::Linear && f.type != (uint8_t)ShapeFillType::Radial) return false;
            if (f.gradient >= count) return false;
        }
        if (!count) return true;
        if (!_data->gradients) return false;
        _gradients = (GradientState*)calloc(count, sizeof(GradientState));
        _gradientTables = (color8888*)malloc(sizeof(color8888) * CRAFTMICRO_GRADIENT_TABLE_SIZE * count);
        if (!_gradients || !_gradientTables) return false;

        for (uint16_t g = 0; g < count; g++) {
            const ShapeGradientData& gradient = _data->gradients[g];
            const ShapeGradientStopData* stops = gradient.stops;
            if (!stops || !gradient.stopCount) return false;
            color8888* table = _gradientTables + (uint32_t)g * CRAFTMICRO_GRADIENT_TABLE_SIZE;
            uint16_t last = gradient.stopCount - 1;
            uint16_t s = 0;
            for (uint32_t i = 0; i < CRAFTMICRO_GRADIENT_TABLE_SIZE; i++) {
                // Entry i is at position i / 255, which is i * 257 of 65535
                uint32_t position = i * (65535 / (CRAFTMICRO_GRADIENT_TABLE_SIZE - 1));
                // Of two stops at one position, the later one gives the color from there on
                while (s < last && position >= stops[s + 1].position) s++;
                if (s == last || position <= stops[s].position) {
                    table[i] = stops[s].color;
                }
                else {
                    float_t t = (float_t)(position - stops[s].position) / (float_t)(stops[s + 1].position - stops[s].position);
                    table[i] = lerp8888(stops[s].color, stops[s + 1].color, t);
                }
            }
        }
        return true;
    }

    void Rasteriser::_placeGradients(const Matrix* matrix) {
        for (uint16_t g = 0; g < _data->gradientCount; g++) {
            const float_t* m = _data->gradients[g].matrix;
            GradientState& state = _gradients[g];
            // The matrix of the shape converts a position in the shape to a position on the
            // display. The gradient needs the opposite direction first: ia, ib, ic, id, itx,
            // ity convert a position on the display to a position in the shape
            float_t ia = 1, ib = 0, ic = 0, id = 1, itx = 0, ity = 0;
            if (matrix) {
                float_t det = matrix->a * matrix->d - matrix->b * matrix->c;
                // A shape without area draws nothing. Written so that a value that is not a
                // number is also caught
                if (!(det > 0 || det < 0)) {
                    state.a = state.b = state.c = state.d = state.tx = state.ty = 0;
                    continue;
                }
                ia = matrix->d / det;
                ib = -matrix->b / det;
                ic = -matrix->c / det;
                id = matrix->a / det;
                itx = -(ia * matrix->tx + ic * matrix->ty);
                ity = -(ib * matrix->tx + id * matrix->ty);
            }
            // Then the matrix of the gradient, from the shape to the gradient
            state.a = m[0] * ia + m[2] * ib;
            state.b = m[1] * ia + m[3] * ib;
            state.c = m[0] * ic + m[2] * id;
            state.d = m[1] * ic + m[3] * id;
            state.tx = m[0] * itx + m[2] * ity + m[4];
            state.ty = m[1] * itx + m[3] * ity + m[5];
        }
    }

    bool Rasteriser::transform(const Matrix* matrix) {
        _valid = false;
        _hasLine = false;
        _pieceCount = 0;
        _activeCount = 0;
        _segmentCount = 0;
        _x = 0;
        _y = 0;
        _x2 = -1;
        _y2 = -1;
        if (!_data) return false;

        const ShapePointData* points = _data->points;
        uint16_t count = _data->pointCount;
        bool mirrored = false;
        if (!matrix) {
            memcpy(_points, points, sizeof(ShapePointData) * count);
        }
        else {
            float_t a = matrix->a, b = matrix->b, c = matrix->c, d = matrix->d;
            // The points are in units and the matrix moves by pixels
            float_t tx = matrix->tx * UNITS, ty = matrix->ty * UNITS;
            for (uint16_t i = 0; i < count; i++) {
                float_t px = points[i].x, py = points[i].y;
                if (!roundUnits(a * px + c * py + tx, _points[i].x)) return false;
                if (!roundUnits(b * px + d * py + ty, _points[i].y)) return false;
            }
            mirrored = (a * d - b * c) < 0;
        }
        _placeGradients(matrix);
        _buildPieces(mirrored);
        _valid = true;
        return true;
    }

    void Rasteriser::_buildPieces(bool mirrored) {
        _mirrored = mirrored;
        _pieceCount = 0;
        uint16_t pointCount = _data->pointCount;
        const ShapeEdgeData* edges = _data->edges;
        for (uint16_t i = 0; i < _data->edgeCount; i++) {
            const ShapeEdgeData& e = edges[i];
            if (e.p0 >= pointCount || e.p1 >= pointCount) continue;
            int16_t y0 = _points[e.p0].y, y1 = _points[e.p1].y;
            int32_t num, den;
            int16_t cutY;
            if (e.control < pointCount && curveCut(y0, _points[e.control].y, y1, num, den, cutY)) {
                // Two pieces: from the start to the cut, and from the cut to the end
                if (y0 != cutY) {
                    Piece& p = _pieces[_pieceCount++];
                    p.top = y0 < cutY ? y0 : cutY;
                    p.edge = i | (y0 < cutY ? 0 : REVERSED);
                }
                if (y1 != cutY) {
                    Piece& p = _pieces[_pieceCount++];
                    p.top = cutY < y1 ? cutY : y1;
                    p.edge = i | SECOND | (cutY < y1 ? 0 : REVERSED);
                }
                continue;
            }
            // A level edge has no height. The fills above and below it come from the other edges
            if (y0 == y1) continue;
            Piece& p = _pieces[_pieceCount++];
            p.top = y0 < y1 ? y0 : y1;
            p.edge = i | (y0 < y1 ? 0 : REVERSED);
        }

        // Sort by the top end (Shell sort: no recursion, and fast if the order is nearly right)
        for (uint32_t gap = _pieceCount / 2; gap > 0; gap /= 2) {
            for (uint32_t i = gap; i < _pieceCount; i++) {
                Piece p = _pieces[i];
                uint32_t j = i;
                while (j >= gap && _pieces[j - gap].top > p.top) {
                    _pieces[j] = _pieces[j - gap];
                    j -= gap;
                }
                _pieces[j] = p;
            }
        }

        // Bounds in whole pixels. A curve is inside the three points that define it
        if (!_pieceCount) return;
        int16_t minX = _points[0].x, maxX = minX, minY = _points[0].y, maxY = minY;
        for (uint16_t i = 1; i < pointCount; i++) {
            const ShapePointData& p = _points[i];
            if (p.x < minX) minX = p.x;
            if (p.x > maxX) maxX = p.x;
            if (p.y < minY) minY = p.y;
            if (p.y > maxY) maxY = p.y;
        }
        _x = minX >> 4;
        _y = minY >> 4;
        _x2 = ((maxX + UNITS - 1) >> 4) - 1;
        _y2 = ((maxY + UNITS - 1) >> 4) - 1;
        if (_x2 < _x) _x2 = _x;
        if (_y2 < _y) _y2 = _y;
    }

    void Rasteriser::bands(int16_t y, uint8_t shift, uint8_t count, int16_t* left, int16_t* right) {
        for (uint8_t i = 0; i < count; i++) {
            left[i] = INT16_MAX;
            right[i] = INT16_MIN;
        }
        if (_valid && shift <= 10) {
            // A line is inside its two ends, and a curve is inside the triangle of its two
            // ends and its control point. The columns of a band are those of the part of
            // each line and each triangle that is inside the band
            int32_t top = (int32_t)y * UNITS;
            // The height of a band in units, as a shift
            uint8_t unitShift = shift + 4;
            uint16_t pointCount = _data->pointCount;
            const ShapeEdgeData* edges = _data->edges;
            for (uint16_t i = 0; i < _data->edgeCount; i++) {
                const ShapeEdgeData& e = edges[i];
                if (e.p0 >= pointCount || e.p1 >= pointCount) continue;
                const ShapePointData& p0 = _points[e.p0];
                const ShapePointData& p1 = _points[e.p1];
                bool curved = e.control < pointCount;
                int32_t minX = p0.x, maxX = p0.x, minY = p0.y, maxY = p0.y;
                if (p1.x < minX) minX = p1.x;
                if (p1.x > maxX) maxX = p1.x;
                if (p1.y < minY) minY = p1.y;
                if (p1.y > maxY) maxY = p1.y;
                if (curved) {
                    const ShapePointData& c = _points[e.control];
                    if (c.x < minX) minX = c.x;
                    if (c.x > maxX) maxX = c.x;
                    if (c.y < minY) minY = c.y;
                    if (c.y > maxY) maxY = c.y;
                }
                // The bands that the edge reaches, as bandLine finds them. Most edges are
                // inside one band: that band gets all of the edge
                int32_t first = (minY - BAND_MARGIN_Y - top - 1) >> unitShift;
                int32_t last = (maxY + BAND_MARGIN_Y - top) >> unitShift;
                if (last < 0 || first >= count) continue;
                if (first == last) {
                    minX -= BAND_MARGIN_X;
                    maxX += BAND_MARGIN_X;
                    if (minX < -32768) minX = -32768;
                    if (maxX > 32767) maxX = 32767;
                    if (minX < left[first]) left[first] = (int16_t)minX;
                    if (maxX > right[first]) right[first] = (int16_t)maxX;
                    continue;
                }
                bandLine(p0.x, p0.y, p1.x, p1.y, top, unitShift, count, left, right);
                if (curved) {
                    const ShapePointData& c = _points[e.control];
                    bandLine(p0.x, p0.y, c.x, c.y, top, unitShift, count, left, right);
                    bandLine(c.x, c.y, p1.x, p1.y, top, unitShift, count, left, right);
                }
            }
        }
        // From units to whole pixels, as for the bounds, and not outside the bounds
        for (uint8_t i = 0; i < count; i++) {
            if (left[i] > right[i]) {
                left[i] = 0;
                right[i] = -1;
                continue;
            }
            int32_t l = left[i] >> 4;
            int32_t r = ((right[i] + UNITS - 1) >> 4) - 1;
            if (l < _x) l = _x;
            if (r > _x2) r = _x2;
            left[i] = (int16_t)l;
            right[i] = (int16_t)r;
        }
    }

    void Rasteriser::_piecePoints(const Piece& piece, PiecePoints& points) {
        const ShapeEdgeData& e = _data->edges[piece.edge & EDGE_INDEX];
        const ShapePointData& p0 = _points[e.p0];
        const ShapePointData& p1 = _points[e.p1];
        // A unit is 4096 in 16.16 pixels
        int32_t startX = p0.x * 4096, endX = p1.x * 4096;
        int16_t startY = p0.y, endY = p1.y;
        int32_t controlX = 0;
        int16_t controlY = 0;
        points.curved = (e.control < _data->pointCount);
        if (points.curved) {
            const ShapePointData& c = _points[e.control];
            controlX = c.x * 4096;
            controlY = c.y;
            int32_t num, den;
            int16_t cutY;
            if (curveCut(p0.y, c.y, p1.y, num, den, cutY)) {
                // The two parts of a curve cut at t = num / den (de Casteljau): each part has
                // its control point on the line from an end to the control point, and they
                // meet between the two new control points. The cut is the highest or lowest
                // point, so both new control points are at its y
                int32_t control0 = startX + divideRounded((int64_t)(controlX - startX) * num, den);
                int32_t control1 = controlX + divideRounded((int64_t)(endX - controlX) * num, den);
                int32_t cutX = control0 + divideRounded((int64_t)(control1 - control0) * num, den);
                // Rounded to a whole unit, as cutY is
                cutX = ((cutX + 2048) >> 12) * 4096;
                if (piece.edge & SECOND) {
                    startX = cutX;
                    startY = cutY;
                    controlX = control1;
                }
                else {
                    endX = cutX;
                    endY = cutY;
                    controlX = control0;
                }
                controlY = cutY;
            }
        }
        if (piece.edge & REVERSED) {
            points.topX = endX;
            points.topY = endY;
            points.bottomX = startX;
            points.bottomY = startY;
        }
        else {
            points.topX = startX;
            points.topY = startY;
            points.bottomX = endX;
            points.bottomY = endY;
        }
        points.controlX = controlX;
        points.controlY = controlY;
    }

    bool Rasteriser::_nextChord(ActiveEdge& a) {
        if (!a.remaining) return false;
        a.remaining--;
        a.hasSlope = 0;
        int32_t bottom = a.bottomY * (FULL / UNITS);
        if (!a.remaining) {
            // The last chord ends at the end of the piece exactly
            a.endX = a.bottomX * 4096;
            a.endY = bottom;
            return true;
        }
        // Forward differencing: the step to the next point on the curve changes by a
        // constant from one point to the next
        int32_t half = (1 << a.shift) >> 1;
        a.endX += (a.stepX + half) >> a.shift;
        a.curveY += (a.stepY + half) >> a.shift;
        a.stepX += a.stepStepX;
        a.stepY += a.stepStepY;
        // The piece only goes down. Rounding must not make a chord go up or pass the end
        int32_t y = a.curveY >> 8;
        if (y < a.y) y = a.y;
        if (y > bottom) y = bottom;
        a.endY = y;
        return true;
    }

    void Rasteriser::_activate(const Piece& piece, int32_t lineTop) {
        uint16_t index = piece.edge & EDGE_INDEX;
        bool reversed = (piece.edge & REVERSED) != 0;
        const ShapeEdgeData& e = _data->edges[index];

        // An edge that goes down the display has its left fill at larger x. A mirrored
        // shape has the sides of every edge swapped
        uint8_t left = e.fillLeft < _data->fillCount ? e.fillLeft : 0;
        uint8_t right = e.fillRight < _data->fillCount ? e.fillRight : 0;
        if (left == right) return;
        bool leftIsAfter = (reversed == _mirrored);

        uint16_t layer = 0;
        for (; layer < _data->layerCount; layer++) {
            const ShapeLayerData& l = _data->layers[layer];
            if (index >= l.firstEdge && (uint32_t)(index - l.firstEdge) < l.edgeCount) break;
        }
        if (layer == _data->layerCount) return;

        // A sweep that starts below the top of the shape passes every piece above its
        // first line. A piece ends at or above the lowest of the points of its edge, so
        // most of those pieces are left out here, before their points are calculated
        if (piece.top * (FULL / UNITS) < lineTop) {
            int16_t lowest = _points[e.p0].y > _points[e.p1].y ? _points[e.p0].y : _points[e.p1].y;
            if (e.control < _data->pointCount && _points[e.control].y > lowest) lowest = _points[e.control].y;
            if (lowest * (FULL / UNITS) <= lineTop) return;
        }

        PiecePoints p;
        _piecePoints(piece, p);
        if (p.bottomY * (FULL / UNITS) <= lineTop) return;

        if (_activeCount == _capacity) {
            uint32_t more = (uint32_t)_capacity + 8;
            if (more > 0x1fff || !_reserveEdges((uint16_t)more)) return;
        }
        ActiveEdge& a = _active[_activeCount];
        a.before = leftIsAfter ? right : left;
        a.after = leftIsAfter ? left : right;
        a.layer = (uint8_t)layer;
        a.bottomX = (int16_t)(p.bottomX / 4096);
        a.bottomY = p.bottomY;
        a.x = p.topX;
        a.y = p.topY * (FULL / UNITS);
        a.endX = p.topX;
        a.endY = a.y;
        a.curveY = p.topY * 4096;
        a.slope = 0;
        a.hasSlope = 0;
        a.shift = 0;
        a.stepX = a.stepY = a.stepStepX = a.stepStepY = 0;
        if (p.curved) {
            // The curve is top + B t + A t^2. A chord over 1/n of the curve is at most
            // |A| / (4 n^2) from the curve
            int32_t ax = p.topX - 2 * p.controlX + p.bottomX;
            int32_t ay = (p.topY - 2 * p.controlY + p.bottomY) * 4096;
            int32_t bx = 2 * (p.controlX - p.topX);
            int32_t by = 2 * (p.controlY - p.topY) * 4096;
            // The length of A in units, near enough: the longer side plus half the shorter
            uint32_t lx = (uint32_t)(ax < 0 ? -ax : ax) >> 12, ly = (uint32_t)(ay < 0 ? -ay : ay) >> 12;
            uint32_t length = lx > ly ? lx + (ly >> 1) : ly + (lx >> 1);
            // n^2 >= length / (4 d) keeps every chord within d units of the curve
            uint8_t shift = 0;
            while (shift < MAX_SHIFT && ((4u * CHORD_DISTANCE) << (2 * shift)) < length) shift++;
            if (shift) {
                a.shift = shift;
                // Step to the first point: A / n^2 + B / n. It is kept multiplied by n, so
                // that the bits below 1/65536 pixel are not lost when the steps are added up
                a.stepX = (ax >> shift) + bx;
                a.stepY = (ay >> shift) + by;
                // Change of the step: 2 A / n^2, also multiplied by n
                a.stepStepX = ax >> (shift - 1);
                a.stepStepY = ay >> (shift - 1);
            }
        }
        a.remaining = (uint8_t)(1 << a.shift);
        _nextChord(a);

        // If the sweep did not start at the top of the piece, walk to the top of the line
        while (a.endY <= lineTop) {
            a.x = a.endX;
            a.y = a.endY;
            if (!_nextChord(a)) return;
        }
        if (a.y < lineTop) {
            // The chord starts above the line. Its x at the top of the line is calculated as
            // _trace calculates it line by line (to the bottom of the first line of the
            // chord, then a whole number of lines), so that a sweep that starts at this line
            // gives exactly the pixels of a sweep that started at the top of the shape
            int64_t slope = ((int64_t)(a.endX - a.x) * 65536) / (a.endY - a.y);
            int32_t firstBottom = ((a.y >> 8) + 1) * FULL;
            a.x += (int32_t)((slope * (firstBottom - a.y)) >> 16);
            a.slope = (int32_t)(slope >> 8);
            a.hasSlope = 1;
            a.x += ((lineTop - firstBottom) >> 8) * a.slope;
            a.y = lineTop;
        }
        _activeCount++;
    }

    void Rasteriser::_emit(const ActiveEdge& a, int32_t x0, int32_t x1, int32_t height) {
        if (height <= 0) return;
        if (_segmentCount == _segmentCapacity) {
            uint32_t more = (uint32_t)_segmentCapacity + 8;
            if (more > 0x3fff || !_reserveSegments((uint16_t)more)) return;
        }
        Segment& s = _segments[_segmentCount++];
        if (x0 <= x1) {
            s.xl = x0 >> 8;
            s.xr = x1 >> 8;
        }
        else {
            s.xl = x1 >> 8;
            s.xr = x0 >> 8;
        }
        s.height = (uint16_t)height;
        s.before = a.before;
        s.after = a.after;
        s.layer = a.layer;
    }

    bool Rasteriser::_trace(ActiveEdge& a, int32_t lineBottom) {
        for (;;) {
            if (a.endY <= lineBottom) {
                // The chord ends in this line
                _emit(a, a.x, a.endX, a.endY - a.y);
                a.x = a.endX;
                a.y = a.endY;
                if (!_nextChord(a)) return false;
                if (a.y >= lineBottom) return true;
                continue;
            }
            // The chord goes on below this line: find its x at the bottom of the line
            int32_t x;
            if (a.hasSlope) {
                x = a.x + a.slope;
            }
            else {
                // Change of x for 1/256 of a line, with 16 more bits
                int64_t slope = ((int64_t)(a.endX - a.x) * 65536) / (a.endY - a.y);
                x = a.x + (int32_t)((slope * (lineBottom - a.y)) >> 16);
                // The slope is used again only by a chord that also crosses the next line,
                // which is higher than one line, and its slope then fits in 32 bits
                a.slope = (int32_t)(slope >> 8);
                a.hasSlope = 1;
            }
            _emit(a, a.x, x, lineBottom - a.y);
            a.x = x;
            a.y = lineBottom;
            return true;
        }
    }

    void Rasteriser::_step(const ActiveEdge& a, int32_t x) {
        if (_segmentCount == _segmentCapacity) {
            uint32_t more = (uint32_t)_segmentCapacity + 8;
            if (more > 0x3fff || !_reserveSegments((uint16_t)more)) return;
        }
        // The centre of pixel n is at n + 1/2. The first pixel with its centre at or right
        // of x: n >= x - 1/2
        int32_t pixel = (int32_t)(((int64_t)x + 32767) >> 16);
        Segment& s = _segments[_segmentCount++];
        s.xl = s.xr = pixel * FULL;
        s.height = (uint16_t)FULL;
        s.before = a.before;
        s.after = a.after;
        s.layer = a.layer;
    }

    bool Rasteriser::_sample(ActiveEdge& a, int32_t lineBottom) {
        // An edge gives a position if it is on the centre line: from its top end, to but
        // not including its bottom end. Two edges that meet on the centre line then give
        // one position if one continues the other, and two or none if they turn back
        int32_t centre = lineBottom - FULL / 2;
        for (;;) {
            if (a.endY <= lineBottom) {
                // The chord ends in this line
                if (a.y <= centre && centre < a.endY) {
                    _step(a, a.x + (int32_t)(((int64_t)(a.endX - a.x) * (centre - a.y)) / (a.endY - a.y)));
                }
                a.x = a.endX;
                a.y = a.endY;
                if (!_nextChord(a)) return false;
                if (a.y >= lineBottom) return true;
                continue;
            }
            // The chord goes on below this line. Its x at the bottom of the line is
            // calculated exactly as _trace does
            int32_t x;
            if (a.hasSlope) {
                x = a.x + a.slope;
                _step(a, a.x + (a.slope >> 1));
            }
            else {
                int64_t slope = ((int64_t)(a.endX - a.x) * 65536) / (a.endY - a.y);
                x = a.x + (int32_t)((slope * (lineBottom - a.y)) >> 16);
                if (a.y <= centre) _step(a, a.x + (int32_t)((slope * (centre - a.y)) >> 16));
                a.slope = (int32_t)(slope >> 8);
                a.hasSlope = 1;
            }
            a.x = x;
            a.y = lineBottom;
            return true;
        }
    }

    void Rasteriser::beginLine(int16_t y) {
        _segmentCount = 0;
        if (!_valid || y < _y || y > _y2) {
            _hasLine = false;
            _activeCount = 0;
            return;
        }
        int32_t lineTop = (int32_t)y * FULL;
        int32_t lineBottom = lineTop + FULL;

        // The line after the one before continues with the edges that go on. Any other
        // line starts again from the first piece
        if (!_hasLine || y != _line + 1) {
            _activeCount = 0;
            _nextPiece = 0;
        }
        _line = y;
        _hasLine = true;

        // The position in each gradient of the centre of pixel 0 of this line
        for (uint16_t g = 0; g < _data->gradientCount; g++) {
            GradientState& state = _gradients[g];
            float_t cy = (float_t)y + (float_t)0.5;
            state.lineX = state.a * (float_t)0.5 + state.c * cy + state.tx;
            state.lineY = state.b * (float_t)0.5 + state.d * cy + state.ty;
        }

        int32_t lineBottomUnits = ((int32_t)y + 1) * UNITS;
        while (_nextPiece < _pieceCount && _pieces[_nextPiece].top < lineBottomUnits) {
            _activate(_pieces[_nextPiece++], lineTop);
        }

        // Keep the edges in order of x. The order changes little from line to line, so an
        // insertion sort moves few of them
        for (uint16_t i = 1; i < _activeCount; i++) {
            if (_active[i - 1].x <= _active[i].x) continue;
            ActiveEdge a = _active[i];
            uint16_t j = i;
            while (j > 0 && _active[j - 1].x > a.x) {
                _active[j] = _active[j - 1];
                j--;
            }
            _active[j] = a;
        }

        // The parts of each edge inside this line. An edge that ends here is removed
        uint16_t kept = 0;
        for (uint16_t i = 0; i < _activeCount; i++) {
            if (!(_antialias ? _trace(_active[i], lineBottom) : _sample(_active[i], lineBottom))) continue;
            if (kept != i) _active[kept] = _active[i];
            kept++;
        }
        _activeCount = kept;

        // Sort the segments by their left end
        for (uint16_t i = 1; i < _segmentCount; i++) {
            if (_segments[i - 1].xl <= _segments[i].xl) continue;
            Segment s = _segments[i];
            uint16_t j = i;
            while (j > 0 && _segments[j - 1].xl > s.xl) {
                _segments[j] = _segments[j - 1];
                j--;
            }
            _segments[j] = s;
        }
    }

    void Rasteriser::_resetTable() {
        uint16_t layers = _data->layerCount;
        for (uint16_t i = 0; i < layers; i++) {
            TableEntry& e = _table[i];
            e.layer = (uint8_t)(layers - 1 - i);
            e.fill = 0;
            e.height = (int16_t)FULL;
            e.cover = 0;
        }
        _tableCount = layers;
    }

    int16_t Rasteriser::_entry(uint8_t layer, uint8_t fill, int16_t& inserted) {
        inserted = -1;
        uint16_t i = 0;
        for (; i < _tableCount; i++) {
            const TableEntry& e = _table[i];
            if (e.layer == layer) {
                if (e.fill == fill) return (int16_t)i;
            }
            else if (e.layer < layer) break;
        }
        if (_tableCount == _tableCapacity) return -1;
        memmove(&_table[i + 1], &_table[i], sizeof(TableEntry) * (_tableCount - i));
        TableEntry& e = _table[i];
        e.layer = layer;
        e.fill = fill;
        e.height = 0;
        e.cover = 0;
        _tableCount++;
        inserted = (int16_t)i;
        return (int16_t)i;
    }

    void Rasteriser::_move(uint8_t layer, uint8_t from, uint8_t to, int16_t height, int32_t cover) {
        // The height or the area of an entry can be below 0 for a moment while the segments
        // of one pixel are added in any order. For valid data it is 0 or more after all of them
        int16_t inserted;
        int16_t f = _entry(layer, from, inserted);
        if (f < 0) return;
        int16_t t = _entry(layer, to, inserted);
        if (t < 0) return;
        if (inserted >= 0 && inserted <= f) f++;
        _table[f].height -= height;
        _table[f].cover -= cover;
        _table[t].height += height;
        _table[t].cover += cover;
    }

    void Rasteriser::_cleanTable() {
        uint16_t kept = 0;
        for (uint16_t i = 0; i < _tableCount; i++) {
            if (!_table[i].height) continue;
            if (kept != i) _table[kept] = _table[i];
            kept++;
        }
        _tableCount = kept;
    }

    uint16_t Rasteriser::_heightAt(const Segment& s, int32_t x) {
        return (uint16_t)((uint32_t)s.height * (uint32_t)(x - s.xl) / (uint32_t)(s.xr - s.xl));
    }

    int16_t Rasteriser::_runFill() {
        const ShapeFillData* fills = _data->fills;
        for (uint16_t i = 0; i < _tableCount; i++) {
            const TableEntry& e = _table[i];
            if (e.height != FULL) return -1;
            // A layer with nothing shows the layers below it
            if (!e.fill) continue;
            // An opaque fill over the whole height: the layers below it are not read
            if (fills[e.fill].opaque) return e.fill;
            // A fill that lets the layers below it through: it alone gives the color only
            // if those layers have nothing
            for (uint16_t j = i + 1; j < _tableCount; j++) {
                if (_table[j].fill) return -1;
            }
            return e.fill;
        }
        return 0;
    }

    bool Rasteriser::_tableHasGradient() {
        if (!_data->gradientCount) return false;
        const ShapeFillData* fills = _data->fills;
        for (uint16_t i = 0; i < _tableCount; i++) {
            if (_table[i].fill && fills[_table[i].fill].type != (uint8_t)ShapeFillType::Solid) return true;
        }
        return false;
    }

    color8888 Rasteriser::_fillColor(uint8_t fill, int32_t px) {
        const ShapeFillData& f = _data->fills[fill];
        if (f.type == (uint8_t)ShapeFillType::Solid) return f.color;
        const GradientState& state = _gradients[f.gradient];
        const color8888* table = _gradientTables + (uint32_t)f.gradient * CRAFTMICRO_GRADIENT_TABLE_SIZE;
        if (f.type == (uint8_t)ShapeFillType::Linear) return gradientColorLinear(table, state.lineX, state.a, px);
        return gradientColorRadial(table, state.lineX, state.lineY, state.a, state.b, px);
    }

    void Rasteriser::_fillSpan(uint8_t fill, int32_t px, int32_t count, color8888* out) {
        const ShapeFillData& f = _data->fills[fill];
        if (!fill || f.type == (uint8_t)ShapeFillType::Solid) {
            color8888 color = fill ? f.color : 0;
            while (count-- > 0) *out++ = color;
            return;
        }
        const GradientState& state = _gradients[f.gradient];
        const color8888* table = _gradientTables + (uint32_t)f.gradient * CRAFTMICRO_GRADIENT_TABLE_SIZE;
        if (f.type == (uint8_t)ShapeFillType::Linear) {
            gradientSpanLinear(table, state.lineX, state.a, px, count, out);
        }
        else {
            gradientSpanRadial(table, state.lineX, state.lineY, state.a, state.b, px, count, out);
        }
    }

    color8888 Rasteriser::_compose(int32_t px) {
        const ShapeFillData* fills = _data->fills;
        // The part of the pixel that the layers read so far let through
        uint32_t through = FULL_COVER;
        // Sums of the weights, and of each color channel multiplied by its weight
        uint32_t sumA = 0, sumR = 0, sumG = 0, sumB = 0;
        color8888 only = 0;
        uint16_t parts = 0;
        uint16_t i = 0;
        while (i < _tableCount && through) {
            uint8_t layer = _table[i].layer;
            // Data that breaks the rules can give a layer more than the whole pixel
            uint32_t room = FULL_COVER;
            uint32_t used = 0;
            for (; i < _tableCount && _table[i].layer == layer; i++) {
                const TableEntry& e = _table[i];
                if (!e.fill || e.cover <= 0) continue;
                uint32_t w = (uint32_t)e.cover;
                if (w > room) w = room;
                room -= w;
                color8888 c = (fills[e.fill].type == (uint8_t)ShapeFillType::Solid) ? fills[e.fill].color : _fillColor(e.fill, px);
                uint32_t a = alpha(c);
                if (a != 255) w = (w * a + 127) / 255;
                if (through != FULL_COVER) w = (w * through) >> 16;
                if (!w) continue;
                used += w;
                sumR += w * red(c);
                sumG += w * green(c);
                sumB += w * blue(c);
                only = c;
                parts++;
            }
            sumA += used;
            through -= used;
        }
        uint32_t a8 = (sumA * 255 + 32768) >> 16;
        // A pixel that rounds to alpha 0 is nothing, so that it has no color either
        if (!a8) return 0;
        // One fill: its color needs no mixing
        if (parts == 1) return (a8 << 24) | (only & 0xffffff);
        uint32_t r, g, b;
        if (sumA == FULL_COVER) {
            r = (sumR + 32768) >> 16;
            g = (sumG + 32768) >> 16;
            b = (sumB + 32768) >> 16;
        }
        else {
            uint32_t half = sumA >> 1;
            r = (sumR + half) / sumA;
            g = (sumG + half) / sumA;
            b = (sumB + half) / sumA;
        }
        return (a8 << 24) | (r << 16) | (g << 8) | b;
    }

    void Rasteriser::renderSpan(int16_t x, int16_t count, color8888* out) {
        if (count <= 0) return;
        if (!_segmentCount) {
            memset(out, 0, sizeof(color8888) * (size_t)count);
            return;
        }
        const ShapeFillData* fills = _data->fills;
        int32_t px = x;
        int32_t end = px + count;
        _resetTable();
        uint16_t next = 0;
        uint16_t openCount = 0;

        // Segments left of the run change the table and write no pixel
        int32_t left = px * FULL;
        while (next < _segmentCount && _segments[next].xl < left) {
            const Segment& s = _segments[next];
            if (s.xr <= left) {
                _move(s.layer, s.before, s.after, (int16_t)s.height, 0);
            }
            else {
                uint16_t done = _heightAt(s, left);
                _move(s.layer, s.before, s.after, (int16_t)done, 0);
                _open[openCount].segment = next;
                _open[openCount].done = done;
                openCount++;
            }
            next++;
        }
        _cleanTable();

        while (px < end) {
            left = px * FULL;
            int32_t right = left + FULL;
            if (!_antialias) {
                // Every segment is a change of fill on the left side of a pixel, over the
                // whole height of the line: it changes the table and no pixel is a mix
                bool changed = false;
                while (next < _segmentCount && _segments[next].xl < right) {
                    const Segment& s = _segments[next++];
                    _move(s.layer, s.before, s.after, (int16_t)s.height, 0);
                    changed = true;
                }
                if (changed) _cleanTable();
            }
            while (next < _segmentCount && _segments[next].xl < right) {
                _open[openCount].segment = next++;
                _open[openCount].done = 0;
                openCount++;
            }

            if (!openCount) {
                // No edge in this pixel: one color up to the next edge
                int32_t runEnd = end;
                if (next < _segmentCount) {
                    int32_t nextPixel = _segments[next].xl >> 8;
                    if (nextPixel < runEnd) runEnd = nextPixel;
                }
                color8888* o = out + (px - x);
                int16_t fill = _runFill();
                if (fill >= 0) {
                    _fillSpan((uint8_t)fill, px, runEnd - px, o);
                }
                else {
                    // A mix of fills. Without a gradient every pixel of the run has one color
                    for (uint16_t i = 0; i < _tableCount; i++) _table[i].cover = (int32_t)_table[i].height * FULL;
                    if (_tableHasGradient()) {
                        for (int32_t p = px; p < runEnd; p++) *o++ = _compose(p);
                    }
                    else {
                        color8888 color = _compose(px);
                        for (int32_t n = runEnd - px; n > 0; n--) *o++ = color;
                    }
                }
                px = runEnd;
                continue;
            }

            // If an opaque fill of a higher layer covers the whole pixel, the edges in it are
            // hidden: they change the table, and no area is calculated
            bool hidden = false;
            uint8_t hiddenFill = 0;
            const TableEntry& top = _table[0];
            if (top.height == FULL && top.fill && fills[top.fill].opaque) {
                hidden = true;
                hiddenFill = top.fill;
                for (uint16_t i = 0; i < openCount; i++) {
                    if (_segments[_open[i].segment].layer >= top.layer) {
                        hidden = false;
                        break;
                    }
                }
            }
            if (!hidden) {
                for (uint16_t i = 0; i < _tableCount; i++) _table[i].cover = (int32_t)_table[i].height * FULL;
            }

            uint16_t i = 0;
            while (i < openCount) {
                OpenSegment& o = _open[i];
                const Segment& s = _segments[o.segment];
                // The part of the segment inside this pixel, from x0 to x1
                int32_t x0 = s.xl > left ? s.xl : left;
                int32_t x1;
                uint16_t total;
                bool last = (s.xr <= right);
                if (last) {
                    x1 = s.xr;
                    total = s.height;
                }
                else {
                    x1 = right;
                    total = _heightAt(s, right);
                }
                int32_t height = (int32_t)total - o.done;
                // The area of the pixel right of the part: its height by its mean distance
                // from the right side of the pixel
                int32_t cover = hidden ? 0 : (height * (2 * right - x0 - x1)) >> 1;
                _move(s.layer, s.before, s.after, (int16_t)height, cover);
                if (last) {
                    _open[i] = _open[--openCount];
                }
                else {
                    o.done = total;
                    i++;
                }
            }
            out[px - x] = hidden ? _fillColor(hiddenFill, px) : _compose(px);
            _cleanTable();
            px++;
        }
    }

} // namespace craft

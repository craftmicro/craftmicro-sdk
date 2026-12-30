#pragma once

#include "Common.h"
#include "data/ShapeData.h"
#include "geom/Matrix.h"
#include "graphics/Color8888.h"

namespace craft {

    /**
     * @brief Draws a vector shape (ShapeData) one line at a time, with anti-aliased edges
     *
     * The rasteriser has no display code: it takes a shape and a matrix and writes runs
     * of ARGB pixels. The design is described in RASTERISER.md at the top of the SDK.
     *
     * Use:
     * @code
     * Rasteriser rasteriser;
     * rasteriser.shape(&myShape);
     * rasteriser.transform(&matrix);        // optional. Without it the shape is drawn at its own coordinates
     * for (int16_t y = rasteriser.y(); y <= rasteriser.y2(); y++) {
     *     rasteriser.beginLine(y);
     *     rasteriser.renderSpan(x, count, pixels);
     * }
     * @endcode
     *
     * A quadratic curve is drawn as a row of short straight lines (chords). Their
     * number comes from the size of the curve after the matrix, so that no chord is
     * further than about 1/32 pixel from the curve.
     *
     * Memory: 4 bytes per point, 4 bytes per edge (8 for a curve), and about 90 bytes
     * for every edge that one line of the display crosses.
     */
    class Rasteriser {
    public:
        /**
         * @brief Construct a rasteriser without a shape
         */
        Rasteriser();

        /**
         * @brief Free the memory of the rasteriser
         */
        ~Rasteriser();

        /**
         * @brief A rasteriser owns its memory, so it cannot be copied
         */
        Rasteriser(const Rasteriser&) = delete;

        /**
         * @brief A rasteriser owns its memory, so it cannot be assigned
         * @return Nothing: the operator is deleted
         */
        Rasteriser& operator=(const Rasteriser&) = delete;

        /**
         * @brief Set the shape to draw
         *
         * Allocates the memory for the shape and places it at its own coordinates (as
         * transform with no matrix does). The data must stay valid while the rasteriser
         * uses it.
         * @param data The shape, or nullptr for none
         * @return true if the shape can be drawn
         * @return false if there is no shape or not enough memory
         */
        bool shape(const ShapeData* data);

        /**
         * @brief The shape that is drawn
         * @return The shape, or nullptr
         */
        const ShapeData* shape() { return _data; }

        /**
         * @brief Place the shape with a matrix
         *
         * Calculates the position of every point, in units of 1/16 pixel. A position
         * must be between -2048 and 2047.9 pixels on both axes. If a point is outside
         * that range, nothing is drawn until the next call.
         * @param matrix The matrix from the coordinates of the shape (in pixels) to the
         *               coordinates that beginLine and renderSpan use. nullptr places the
         *               shape at its own coordinates
         * @return true if the shape can be drawn
         * @return false if there is no shape, or a point is out of range
         */
        bool transform(const Matrix* matrix);

        /**
         * @brief Whether the rasteriser has a shape that it can draw
         * @return false if there is no shape, there was not enough memory, or the last
         *         transform put a point out of range. Every pixel is then transparent
         */
        bool isValid() { return _valid; }

        /**
         * @brief The first column of pixels that the shape touches
         * @return The x coordinate
         */
        int16_t x() { return _x; }

        /**
         * @brief The first line of pixels that the shape touches
         * @return The y coordinate
         */
        int16_t y() { return _y; }

        /**
         * @brief The last column of pixels that the shape touches
         * @return The x coordinate. Less than x() if the shape is empty or not valid
         */
        int16_t x2() { return _x2; }

        /**
         * @brief The last line of pixels that the shape touches
         * @return The y coordinate. Less than y() if the shape is empty or not valid
         */
        int16_t y2() { return _y2; }

        /**
         * @brief Prepare a line of pixels
         *
         * Lines are fastest in order from top to bottom: the line after the previous
         * one only moves each edge one line down. Any other line makes the rasteriser
         * find the edges on that line from the start.
         * @param y The y coordinate of the line
         */
        void beginLine(int16_t y);

        /**
         * @brief Write a run of pixels of the line that beginLine prepared
         *
         * Can be called more than once for one line, for any part of the line.
         * @param x     The x coordinate of the first pixel
         * @param count The number of pixels
         * @param out   (out) The pixels as ARGB, with the color not multiplied by the
         *              alpha. A pixel outside the shape has the value 0
         */
        void renderSpan(int16_t x, int16_t count, color8888* out);

        /**
         * @brief The number of edges that continue below the line that beginLine prepared
         * @return The number of edges
         */
        uint16_t activeEdges() { return _activeCount; }

        /**
         * @brief The number of straight parts of edges inside the line that beginLine prepared
         * @return The number of segments. A curve can have several in one line
         */
        uint16_t segments() { return _segmentCount; }

    protected:

        /**
         * @brief An edge, or one of the two parts of a curve, that only goes down the display
         *
         * A curve whose highest or lowest point is between its ends is cut there into
         * two pieces.
         */
        struct Piece {
            /**
             * The y coordinate of the top end, in units of 1/16 pixel
             */
            int16_t top;
            /**
             * The index of the edge in the low 14 bits. Bit 15 is set if the piece goes
             * down the display from its end toward its start. Bit 14 is set for the
             * second part of a curve that was cut
             */
            uint16_t edge;
        };

        /**
         * @brief A piece as three points, from its top end to its bottom end
         */
        struct PiecePoints {
            /**
             * X of the top end as 16.16 fixed point
             */
            int32_t topX;
            /**
             * X of the control point as 16.16 fixed point
             */
            int32_t controlX;
            /**
             * X of the bottom end as 16.16 fixed point
             */
            int32_t bottomX;
            /**
             * Y of the top end in units of 1/16 pixel
             */
            int16_t topY;
            /**
             * Y of the control point in units of 1/16 pixel
             */
            int16_t controlY;
            /**
             * Y of the bottom end in units of 1/16 pixel
             */
            int16_t bottomY;
            /**
             * True if the piece is a curve
             */
            bool curved;
        };

        /**
         * @brief A piece that the current line crosses
         *
         * The piece is walked as a row of chords. Only the current chord is held: the
         * end of the next one is made by forward differencing (additions only) when
         * the line passes the end of the current one.
         */
        struct ActiveEdge {
            /**
             * X of the position that the walk has reached, as 16.16 fixed point
             */
            int32_t x;
            /**
             * Y of the position that the walk has reached, as 24.8 fixed point
             */
            int32_t y;
            /**
             * X of the end of the current chord, as 16.16 fixed point
             */
            int32_t endX;
            /**
             * Y of the end of the current chord, as 24.8 fixed point
             */
            int32_t endY;
            /**
             * The change of x over one whole line along the current chord, as 16.16
             * fixed point. Valid if hasSlope is set
             */
            int32_t slope;
            /**
             * Y of the end of the current chord as 16.16 fixed point, before it is
             * rounded for endY
             */
            int32_t curveY;
            /**
             * The change of x to the end of the next chord, with "shift" more bits
             */
            int32_t stepX;
            /**
             * The change of y to the end of the next chord, with "shift" more bits
             */
            int32_t stepY;
            /**
             * The change of stepX from one chord to the next
             */
            int32_t stepStepX;
            /**
             * The change of stepY from one chord to the next
             */
            int32_t stepStepY;
            /**
             * X of the bottom end of the piece in units of 1/16 pixel
             */
            int16_t bottomX;
            /**
             * Y of the bottom end of the piece in units of 1/16 pixel
             */
            int16_t bottomY;
            /**
             * The number of chords after the current one
             */
            uint8_t remaining;
            /**
             * The piece has 1 << shift chords
             */
            uint8_t shift;
            /**
             * 1 if slope is calculated for the current chord
             */
            uint8_t hasSlope;
            /**
             * The fill at smaller x
             */
            uint8_t before;
            /**
             * The fill at larger x
             */
            uint8_t after;
            /**
             * The layer of the edge
             */
            uint8_t layer;
        };

        /**
         * @brief The part of an edge that is inside the current line: a straight line
         */
        struct Segment {
            /**
             * The smaller x of the two ends, as 24.8 fixed point
             */
            int32_t xl;
            /**
             * The larger x of the two ends, as 24.8 fixed point
             */
            int32_t xr;
            /**
             * The height of the part: 256 is the whole line
             */
            uint16_t height;
            /**
             * The fill at smaller x
             */
            uint8_t before;
            /**
             * The fill at larger x
             */
            uint8_t after;
            /**
             * The layer of the edge
             */
            uint8_t layer;
        };

        /**
         * @brief A segment that the pixel being written is inside, while renderSpan runs
         */
        struct OpenSegment {
            /**
             * The index of the segment
             */
            uint16_t segment;
            /**
             * The height of the segment that lies left of the pixel being written
             */
            uint16_t done;
        };

        /**
         * @brief How much of one fill of one layer is present, while renderSpan runs
         */
        struct TableEntry {
            /**
             * The layer
             */
            uint8_t layer;
            /**
             * The fill. 0 is nothing
             */
            uint8_t fill;
            /**
             * The height of the line that has this fill at the left side of the pixel
             * being written: 256 is the whole line
             */
            int16_t height;
            /**
             * The area of the pixel being written that has this fill: 65536 is the
             * whole pixel
             */
            int32_t cover;
        };

        /**
         * @brief Free all memory and forget the shape
         */
        void _free();

        /**
         * @brief Make room for more edges on one line
         * @param edges The number of edges
         * @return true if the memory was allocated
         */
        bool _reserveEdges(uint16_t edges);

        /**
         * @brief Make room for more segments in one line
         * @param segments The number of segments
         * @return true if the memory was allocated
         */
        bool _reserveSegments(uint16_t segments);

        /**
         * @brief Find the three points of a piece from the transformed points
         * @param piece The piece
         * @param points (out) The points, from the top end to the bottom end
         */
        void _piecePoints(const Piece& piece, PiecePoints& points);

        /**
         * @brief Make the next chord of an active edge the current one
         * @param a The active edge. Its position must be at the end of the current chord
         * @return false if the piece has no more chords
         */
        bool _nextChord(ActiveEdge& a);

        /**
         * @brief Walk an active edge to the bottom of a line and add its parts in that
         * line to the segments
         * @param a The active edge
         * @param lineBottom Y of the bottom of the line as 24.8 fixed point
         * @return false if the piece ends in this line
         */
        bool _trace(ActiveEdge& a, int32_t lineBottom);

        /**
         * @brief Add a segment for a part of an active edge
         * @param a The active edge
         * @param x0 X of one end as 16.16 fixed point
         * @param x1 X of the other end as 16.16 fixed point
         * @param height The height of the part: 256 is the whole line
         */
        void _emit(const ActiveEdge& a, int32_t x0, int32_t x1, int32_t height);

        /**
         * @brief Make the pieces from the edges and the transformed points, sort them
         * by their top end and calculate the bounds
         * @param mirrored True if the matrix mirrors the shape, which swaps the sides
         *                 of every edge
         */
        void _buildPieces(bool mirrored);

        /**
         * @brief Add a piece to the active edges if it reaches below the top of the line
         * @param piece The piece
         * @param lineTop Y of the top of the line as 24.8 fixed point
         */
        void _activate(const Piece& piece, int32_t lineTop);

        /**
         * @brief Put the table in the state at the far left of a line: every layer has
         * nothing over the whole height
         */
        void _resetTable();

        /**
         * @brief Find the table entry of a fill of a layer, and add it if it is absent
         * @param layer The layer
         * @param fill The fill
         * @param inserted (out) The index at which an entry was added, or -1
         * @return The index of the entry, or -1 if the table is full
         */
        int16_t _entry(uint8_t layer, uint8_t fill, int16_t& inserted);

        /**
         * @brief Move height and area from one fill of a layer to another
         * @param layer The layer
         * @param from The fill that loses
         * @param to The fill that gains
         * @param height The height to move (256 is the whole line)
         * @param cover The area of the current pixel to move (65536 is the whole pixel)
         */
        void _move(uint8_t layer, uint8_t from, uint8_t to, int16_t height, int32_t cover);

        /**
         * @brief Remove the table entries that have no height
         */
        void _cleanTable();

        /**
         * @brief The height of a segment that lies left of a position
         * @param s The segment
         * @param x The position as 24.8 fixed point, between the ends of the segment
         * @return The height: 256 is the whole line
         */
        uint16_t _heightAt(const Segment& s, int32_t x);

        /**
         * @brief The color of a run of pixels between edges, from the heights in the table
         * @return The color as ARGB
         */
        color8888 _runColor();

        /**
         * @brief The color of a pixel from the areas (cover) in the table
         *
         * Mixes the fills of each layer by their area, and draws each layer over the
         * layers below it.
         * @return The color as ARGB
         */
        color8888 _compose();

        /**
         * The shape
         */
        const ShapeData* _data = nullptr;

        /**
         * True if the shape can be drawn
         */
        bool _valid = false;

        /**
         * True if the last matrix mirrors the shape, which swaps the sides of every edge
         */
        bool _mirrored = false;

        /**
         * The transformed points, in units of 1/16 pixel
         */
        ShapePointData* _points = nullptr;

        /**
         * The pieces, sorted by their top end
         */
        Piece* _pieces = nullptr;

        /**
         * The number of pieces
         */
        uint16_t _pieceCount = 0;

        /**
         * The index of the first piece that has not been made active in this sweep
         */
        uint16_t _nextPiece = 0;

        /**
         * The edges that continue below the current line, sorted by x
         */
        ActiveEdge* _active = nullptr;

        /**
         * The number of active edges
         */
        uint16_t _activeCount = 0;

        /**
         * The number of active edges that there is memory for
         */
        uint16_t _capacity = 0;

        /**
         * The straight parts of the edges inside the current line, sorted by their left end
         */
        Segment* _segments = nullptr;

        /**
         * The number of segments
         */
        uint16_t _segmentCount = 0;

        /**
         * The number of segments that there is memory for
         */
        uint16_t _segmentCapacity = 0;

        /**
         * The segments that the pixel being written is inside
         */
        OpenSegment* _open = nullptr;

        /**
         * The fills that are present at the pixel being written, sorted by layer with
         * the highest first
         */
        TableEntry* _table = nullptr;

        /**
         * The number of table entries
         */
        uint16_t _tableCount = 0;

        /**
         * The number of table entries that there is memory for
         */
        uint16_t _tableCapacity = 0;

        /**
         * The line that beginLine prepared last
         */
        int16_t _line = 0;

        /**
         * True if _line is valid, so that the next line can continue from it
         */
        bool _hasLine = false;

        /**
         * First column of pixels that the shape touches
         */
        int16_t _x = 0;

        /**
         * First line of pixels that the shape touches
         */
        int16_t _y = 0;

        /**
         * Last column of pixels that the shape touches
         */
        int16_t _x2 = -1;

        /**
         * Last line of pixels that the shape touches
         */
        int16_t _y2 = -1;

    }; // class

} // namespace craft

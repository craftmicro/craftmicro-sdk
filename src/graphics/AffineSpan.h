#pragma once

#include "Common.h"
#include "geom/Matrix.h"

namespace craft {

    /**
     * @brief Limit a run of pixels to those whose position in a source picture is inside a range
     *
     * The position of pixel x of a line is p + x * dp, in one direction of the
     * source picture, and it is inside if it is at least 0 and below the limit.
     * Call it once for each direction to limit a run to a rectangle.
     *
     * @param p     The position of pixel 0 of the line, in 16.16 fixed point
     * @param dp    The change of the position for each pixel, in 16.16 fixed point
     * @param limit The size of the range, in 16.16 fixed point
     * @param first (in, out) The first pixel of the run
     * @param last  (in, out) The last pixel of the run. It is before the first if the run is empty
     */
    inline void affineClip(int32_t p, int32_t dp, int32_t limit, int32_t& first, int32_t& last) {
        if (dp == 0) {
            if (p < 0 || p >= limit) last = first - 1;
            return;
        }
        if (dp < 0) {
            // The same line, counted from the other end of the range
            p = limit - 1 - p;
            dp = -dp;
        }
        // The first pixel at 0 or more: -p / dp, rounded up
        int32_t n = -p;
        int32_t lo = n / dp;
        if (lo * dp < n) lo++;
        // The last pixel below the limit: (limit - 1 - p) / dp, rounded down
        n = limit - 1 - p;
        int32_t hi = n / dp;
        if (hi * dp > n) hi--;
        if (lo > first) first = lo;
        if (hi < last) last = hi;
    }

    /**
     * @brief The positions in a source picture of the pixels of an area of the display
     *
     * For a picture that is drawn with any scale and rotation. Each pixel of the
     * area shows the pixel of the source picture that the centre of the display
     * pixel is in (nearest neighbour sampling). The position (u, v) in the source
     * changes by the same amount for each pixel to the right and for each line
     * down, so it is kept in 16.16 fixed point and a loop over a run of pixels
     * only adds the step.
     *
     * set() takes the inverse of the matrix that draws the picture. line() then
     * gives the position at the start of a line and the pixels of the line that
     * are inside the source picture. The position of any pixel is calculated
     * from the start of its line, so a pixel has the same color in a run that
     * starts anywhere.
     */
    class AffineSpan {
    public:
        /**
         * The largest position in the source picture, and the largest step of the
         * position for one pixel of the display, in pixels of the source. Positions
         * are in 16.16 fixed point in 32 bits, and this limit leaves room for the
         * sum of two of them
         */
        static const int32_t LIMIT = 16000;

        /**
         * A value of lineY that is not a line
         */
        static const int32_t NO_LINE = INT32_MIN;

        int32_t u0 = 0;     ///< X position in the source of the centre of the top left pixel of the area, in 16.16 fixed point
        int32_t v0 = 0;     ///< Y position in the source of the centre of the top left pixel of the area, in 16.16 fixed point
        int32_t duX = 0;    ///< Change of the x position in the source for each pixel to the right, in 16.16 fixed point
        int32_t dvX = 0;    ///< Change of the y position in the source for each pixel to the right, in 16.16 fixed point
        int32_t duY = 0;    ///< Change of the x position in the source for each line down, in 16.16 fixed point
        int32_t dvY = 0;    ///< Change of the y position in the source for each line down, in 16.16 fixed point

        int32_t lineY = NO_LINE;    ///< The line that line() was last called for, from the top of the area, or NO_LINE
        int32_t lineU = 0;          ///< X position in the source of the centre of pixel 0 of that line, in 16.16 fixed point
        int32_t lineV = 0;          ///< Y position in the source of the centre of pixel 0 of that line, in 16.16 fixed point
        int32_t lineFirst = 0;      ///< The first pixel of that line whose centre is in the source picture
        int32_t lineLast = -1;      ///< The last pixel of that line whose centre is in the source picture. It is before lineFirst if none is

        /**
         * @brief Set the positions for an area of the display
         *
         * @param inverse The matrix from a position on the display to a position in the
         *                object that is drawn (the inverse of the matrix that draws it)
         * @param x       The left pixel of the area on the display
         * @param y       The top pixel of the area on the display
         * @param width   The width of the area, in pixels
         * @param height  The height of the area, in pixels
         * @param sourceX The x position in the object of the left edge of the source picture
         * @param sourceY The y position in the object of the top edge of the source picture
         * @return false if a position in the area, or a step, is above LIMIT or is not
         *         a number (the picture is then too small to draw)
         */
        bool set(const Matrix* inverse, int32_t x, int32_t y, int32_t width, int32_t height, float_t sourceX, float_t sourceY);

        /**
         * @brief Check if every line of the display shows one row of the source (a scale without rotation)
         * @return true if the y position in the source is the same along a line
         */
        bool isRowAligned() const {
            return dvX == 0 && duY == 0;
        }

        /**
         * @brief Calculate lineU, lineV, lineFirst and lineLast for a line
         * @param ry           The line, from the top of the area
         * @param pixels       The number of pixels of a line of the area
         * @param sourceWidth  The width of the source picture, in pixels (below LIMIT)
         * @param sourceHeight The height of the source picture, in pixels (below LIMIT)
         */
        void line(int32_t ry, int32_t pixels, int32_t sourceWidth, int32_t sourceHeight) {
            lineY = ry;
            lineU = u0 + ry * duY;
            lineV = v0 + ry * dvY;
            lineFirst = 0;
            lineLast = pixels - 1;
            affineClip(lineU, duX, sourceWidth << 16, lineFirst, lineLast);
            affineClip(lineV, dvX, sourceHeight << 16, lineFirst, lineLast);
        }
    };

} // namespace craft

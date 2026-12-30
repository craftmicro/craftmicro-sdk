#pragma once

#include <math.h>
#include "Common.h"
#include "graphics/Color.h"

/**
 * Functions that read the colors of a gradient from a table.
 *
 * A gradient table holds the color of a gradient at CRAFTMICRO_GRADIENT_TABLE_SIZE
 * positions, evenly spaced from the start of the gradient (position 0.0, the first
 * entry) to its end (position 1.0, the last entry). A position before the start has the
 * first color and a position after the end has the last color.
 *
 * Every function takes the position of pixel 0 of a line and the change of the position
 * from one pixel to the next, and calculates the position of pixel n from those two
 * values and n alone. A pixel therefore gets exactly the same color whether it is
 * written alone, as part of a run, or as part of a run that starts at another pixel,
 * which a redraw of a part of the display relies on. Rasteriser and EllipticalGradient
 * use these functions.
 */
namespace craft {

    /**
     * @brief The number of colors in a gradient table
     */
    #define CRAFTMICRO_GRADIENT_TABLE_SIZE 256

    /**
     * @brief The square root of a value from 0.0 to 1.0, to within 0.18 percent
     *
     * A radial gradient needs one square root per pixel. The result is at most 0.44
     * entries of a gradient table from the exact root, so a pixel reads the right entry or
     * the one next to it. The value is calculated without a call to the library: the
     * bits of the value give a first estimate of 1 / root, which one step of Newton's
     * method improves. On an ESP32-S3 this takes about 40 processor cycles where sqrtf
     * takes about 130; on a Teensy 4.1, which has an instruction for the square root,
     * the two take the same time.
     * @param value The value, 0.0 to 1.0
     * @return The square root of the value
     */
    inline float gradientRoot(float value) {
        union {
            float f;
            uint32_t i;
        } bits = { value };
        bits.i = 0x5f3759df - (bits.i >> 1);
        float y = bits.f;
        y = y * (1.5f - 0.5f * value * y * y);
        // For 0 the estimate is a large number, and 0 multiplied by it is 0
        return value * y;
    }

    /**
     * @brief Convert a position along a linear gradient to 48.16 fixed point in entries
     * of the table
     * @param position The position (0.0 is the start, 1.0 is the end), or a change of position
     * @return The fixed point value. A value that is not a number gives 0, and a value
     *         too large for the result gives the largest value that is used
     */
    inline int64_t gradientFixed(float_t position) {
        // Far beyond any position that matters: a gradient that starts 4 million lengths away
        const float_t limit = (float_t)4.0e6;
        if (!(position > -limit)) return (position < 0) ? -((int64_t)1 << 46) : 0;
        if (position > limit) return (int64_t)1 << 46;
        return (int64_t)(position * (float_t)((CRAFTMICRO_GRADIENT_TABLE_SIZE - 1) * 65536.0));
    }

    /**
     * @brief Write a run of pixels of a linear gradient
     * @param table The gradient table
     * @param origin The position along the gradient of the centre of pixel 0 of the line
     *               (0.0 is the start of the gradient, 1.0 is the end)
     * @param step The change of the position from one pixel to the next
     * @param first The number of the first pixel of the run. It can be negative
     * @param count The number of pixels
     * @param out (out) The pixels as ARGB
     */
    inline void gradientSpanLinear(const color8888* table, float_t origin, float_t step, int32_t first, int32_t count, color8888* out) {
        if (count <= 0) return;
        const int32_t last = CRAFTMICRO_GRADIENT_TABLE_SIZE - 1;
        // The position as an entry of the table in fixed point, with a half added so
        // that dropping the fraction rounds to the nearest entry. Whole numbers are added
        // and multiplied without error, so the entry of a pixel does not depend on where
        // the run starts
        int64_t fs = gradientFixed(step);
        int64_t fp = gradientFixed(origin) + 32768 + fs * first;
        int64_t end = fp + fs * (count - 1);
        // The whole run is before the start or after the end: one color
        bool before = (fp < 65536 && end < 65536);
        bool after = (fp >= ((int64_t)last << 16) && end >= ((int64_t)last << 16));
        if (before || after) {
            color8888 c = table[before ? 0 : last];
            while (count-- > 0) *out++ = c;
            return;
        }
        const int64_t limit = (int64_t)1 << 29;
        if (fp > -limit && fp < limit && end > -limit && end < limit) {
            // All positions of the run fit in 32 bits: one 32-bit addition per pixel
            int32_t p = (int32_t)fp;
            int32_t s = (int32_t)fs;
            while (count-- > 0) {
                int32_t i = p >> 16;
                if ((uint32_t)i > (uint32_t)last) i = (i < 0) ? 0 : last;
                *out++ = table[i];
                p += s;
            }
            return;
        }
        // A gradient that is much shorter than a pixel
        while (count-- > 0) {
            int64_t i = fp >> 16;
            *out++ = table[i < 0 ? 0 : (i > last ? last : (int32_t)i)];
            fp += fs;
        }
    }

    /**
     * @brief Write a run of pixels of a radial gradient
     *
     * The points are in the positions of the gradient, in which the gradient starts at
     * (0, 0) and ends on the circle of radius 1. If the steps come from a matrix that
     * scales the two axes by different amounts, the rings on the display are ellipses.
     * @param table The gradient table
     * @param originX X of the centre of pixel 0 of the line, in the positions of the gradient
     * @param originY Y of the centre of pixel 0 of the line
     * @param stepX The change of x from one pixel to the next
     * @param stepY The change of y from one pixel to the next
     * @param first The number of the first pixel of the run. It can be negative
     * @param count The number of pixels
     * @param out (out) The pixels as ARGB
     */
    inline void gradientSpanRadial(const color8888* table, float_t originX, float_t originY, float_t stepX, float_t stepY, int32_t first, int32_t count, color8888* out) {
        const float_t last = CRAFTMICRO_GRADIENT_TABLE_SIZE - 1;
        const color8888 lastColor = table[CRAFTMICRO_GRADIENT_TABLE_SIZE - 1];
        // The number of the pixel as a floating point value. Adding 1 has no rounding error,
        // so the position of a pixel does not depend on where the run starts
        float_t n = (float_t)first;
        while (count-- > 0) {
            float_t x = originX + stepX * n;
            float_t y = originY + stepY * n;
            float_t d = x * x + y * y;
            // Outside the circle no square root is needed. Written so that a distance that is
            // not a number gives the last color. d is not below 0, so the root is of 0.0 to 1.0
            *out++ = (d < 1) ? table[(int32_t)(gradientRoot((float)d) * last + (float_t)0.5)] : lastColor;
            n += 1;
        }
    }

    /**
     * @brief The color of one pixel of a linear gradient
     * @param table The gradient table
     * @param origin The position along the gradient of the centre of pixel 0 of the line
     * @param step The change of the position from one pixel to the next
     * @param pixel The number of the pixel
     * @return The color as ARGB, the same as gradientSpanLinear writes for that pixel
     */
    inline color8888 gradientColorLinear(const color8888* table, float_t origin, float_t step, int32_t pixel) {
        color8888 c;
        gradientSpanLinear(table, origin, step, pixel, 1, &c);
        return c;
    }

    /**
     * @brief The color of one pixel of a radial gradient
     * @param table The gradient table
     * @param originX X of the centre of pixel 0 of the line, in the positions of the gradient
     * @param originY Y of the centre of pixel 0 of the line
     * @param stepX The change of x from one pixel to the next
     * @param stepY The change of y from one pixel to the next
     * @param pixel The number of the pixel
     * @return The color as ARGB, the same as gradientSpanRadial writes for that pixel
     */
    inline color8888 gradientColorRadial(const color8888* table, float_t originX, float_t originY, float_t stepX, float_t stepY, int32_t pixel) {
        color8888 c;
        gradientSpanRadial(table, originX, originY, stepX, stepY, pixel, 1, &c);
        return c;
    }

} // namespace craft

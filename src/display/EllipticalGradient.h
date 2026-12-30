#pragma once

#include "Gradient.h"

namespace craft {

    /**
     * @brief A gradient whose color changes with the distance from a center point, with
     * rings that are ellipses.
     *
     * The ellipse of the outer edge has two radii at a right angle to each other. Set it
     * in one of two ways:
     *
     * - ellipse(centerX, centerY, radiusX, radiusY, rotation): the center, the two radii
     *   and the angle that the ellipse is turned by.
     * - position(centerX, centerY, x2, y2) and ratio(value): the center, the end of the
     *   first radius, and the length of the second radius as a part of the first.
     *
     * Stop position 0.0 is at the center and 1.0 is on the ellipse. Pixels beyond the
     * ellipse have the color of the last stop. With a ratio of 1.0 the rings are circles,
     * as those of RadialGradient.
     *
     * The colors are read from a lookup table of 256 entries (1 KB of memory).
     */
    class EllipticalGradient : public Gradient, public MemoryPool<EllipticalGradient> {
    public:
        /**
         * Create a new object or take one from the pool
         * @param numStops The number of stops. Must be at least 2
         * @return The new or recycled object
         */
        static EllipticalGradient* Create(uint8_t numStops);

        /**
         * @brief Construct a new elliptical gradient object
         *
         * @param numStops The number of stops. Must be at least 2
         */
        EllipticalGradient(uint8_t numStops = 2) : Gradient(numStops) {}

        /**
         * @brief Recycle back to the memory pool
         */
        void recycle() override;

        /**
         * @brief Set the ellipse of the outer edge by its center, radii and rotation
         *
         * This sets the same values as position and ratio.
         * @param x The x coordinate of the center
         * @param y The y coordinate of the center
         * @param radiusX The first radius, which is along the x axis at a rotation of 0
         * @param radiusY The second radius, which is along the y axis at a rotation of 0
         * @param rotation The angle that the ellipse is turned by, in degrees. A positive
         *                 angle is clockwise on the display
         */
        void ellipse(float_t x, float_t y, float_t radiusX, float_t radiusY, float_t rotation = 0);

        /**
         * @brief The length of the second radius as a part of the first radius
         * @return The ratio. 1.0 is a circle
         */
        float_t ratio();

        /**
         * @brief Set the length of the second radius as a part of the first radius
         *
         * The first radius is from the center to the point x2,y2 of position. The second
         * radius is at a right angle to it.
         * @param value The ratio. 1.0 is a circle, 0.5 is half as long as the first radius,
         *              and a value above 1.0 is longer than the first radius
         */
        void ratio(float_t value);

        /**
         * @brief Begin the render sweep for the current frame
         * @param updateArea The area of the display being updated
         */
        void beginRender(ClipRect* updateArea) override;

        /**
         * @brief Calculate one pixel
         * @param rx The x position in local coordinates
         * @param ry The y position in local coordinates
         */
        void calcPixel(int16_t rx, int16_t ry) override;

        /**
         * @brief Calculate a run of pixels on a line
         * @param rx    The X position of the first pixel in local coordinates
         * @param ry    The Y position in local coordinates
         * @param count The number of pixels
         * @param out   (out) The ARGB pixels
         */
        void renderSpan(int16_t rx, int16_t ry, int16_t count, color8888* out) override;

    protected:

        /**
         * @brief The length of the second radius as a part of the first radius
         */
        float_t _ratio = 0.5;

        /**
         * @brief The matrix from a position measured from the center, in pixels, to a
         * position in the gradient, in which the outer edge is the circle of radius 1:
         * the change of x per pixel to the right
         */
        float_t _a = 0;
        /** @brief The change of y per pixel to the right */
        float_t _b = 0;
        /** @brief The change of x per pixel down */
        float_t _c = 0;
        /** @brief The change of y per pixel down */
        float_t _d = 0;
    };

} // namespace craft

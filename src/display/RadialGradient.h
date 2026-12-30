#pragma once

#include "Gradient.h"

namespace craft {

    /**
     * @brief A gradient whose color changes with the distance from a center point.
     *
     * The color changes with the distance from the center. Set the center and a point
     * on the outer edge with position(centerX, centerY, edgeX, edgeY). Stop position 0.0
     * is at the center and 1.0 is at the outer edge. Pixels beyond the outer edge have
     * the color of the last stop.
     *
     * The colors are read from a lookup table of 256 entries (1 KB of memory).
     */
    class RadialGradient : public Gradient, public MemoryPool<RadialGradient> {
    public:
        /**
         * Create a new object or take one from the pool
         * @param numStops The number of stops. Must be at least 2
         * @return The new or recycled object
         */
        static RadialGradient* Create(uint8_t numStops);

        /**
         * @brief Construct a new radial gradient object
         *
         * @param numStops The number of stops. Must be at least 2
         */
        RadialGradient(uint8_t numStops = 2) : Gradient(numStops) {}

        /**
         * @brief Recycle back to the memory pool
         */
        void recycle() override;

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
         * @brief The part of the radius that one pixel of distance from the center is
         */
        float_t _scale = 0;
    };

} // namespace craft

#pragma once

#include "Gradient.h"

namespace craft {

    /**
     * @brief A gradient whose color changes with the angle around a center point.
     *
     * The color changes with the angle around the center. Set the center and the
     * direction of the first stop with position(centerX, centerY, x2, y2): stop position
     * 0.0 is on the line from the center towards x2,y2, and the position increases
     * clockwise on the display until it reaches 1.0 after a full turn. Give the first and
     * last stops the same color to avoid a hard edge where the turn ends.
     *
     * The colors are read from a lookup table of 256 entries (1 KB of memory).
     */
    class ConicalGradient : public Gradient, public MemoryPool<ConicalGradient> {
    public:
        /**
         * Create a new object or take one from the pool
         * @param numStops The number of stops. Must be at least 2
         * @return The new or recycled object
         */
        static ConicalGradient* Create(uint8_t numStops);

        /**
         * @brief Construct a new conical gradient object
         *
         * @param numStops The number of stops. Must be at least 2
         */
        ConicalGradient(uint8_t numStops = 2) : Gradient(numStops) {}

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
         * @brief The angle of stop position 0.0, in turns
         */
        float_t _start = 0;
    };

} // namespace craft

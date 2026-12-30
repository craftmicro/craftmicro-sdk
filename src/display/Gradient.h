#pragma once

#include "display/IDrawable.h"
#include "graphics/Bitmap.h"
#include "utils/MemoryPool.h"

namespace craft {

    /**
     * @brief A gradient stop
     **/
    class GradientStop : public MemoryPool<GradientStop> {
    public:

        /**
         * Reset the object back to default settings
         */
        void reset() override;

        /**
         * @brief Calculate r, g, b and a for a position along the gradient
         * @param pos The position along the gradient
         */
        void update(float_t pos);

        /** @brief The color of the stop */
        color888 color = 0;
        /** @brief The alpha at the stop (0.0 - 1.0) */
        float_t alpha = 1.0;
        /** @brief The position of the stop along the gradient (0.0 - 1.0) */
        float_t position = 0.0;
        /** @brief The position of the next stop minus the position of this stop */
        float_t distance = 0.0;
        /** @brief 1.0 divided by distance */
        float_t step = 0.0;
        /** @brief The red component calculated by update (0.0 - 255.0) */
        float_t r = 0.0;
        /** @brief The green component calculated by update (0.0 - 255.0) */
        float_t g = 0.0;
        /** @brief The blue component calculated by update (0.0 - 255.0) */
        float_t b = 0.0;
        /** @brief The alpha calculated by update (0.0 - 1.0) */
        float_t a = 0.0;
        /** @brief The red component of the next stop minus the red component of this stop */
        float_t dr = 0.0;
        /** @brief The green component of the next stop minus the green component of this stop */
        float_t dg = 0.0;
        /** @brief The blue component of the next stop minus the blue component of this stop */
        float_t db = 0.0;
        /** @brief The alpha of the next stop minus the alpha of this stop */
        float_t da = 0.0;
    };

    /**
     * @brief Base class for gradients. A gradient is a list of color stops that a Box uses as its fill.
     */
    class Gradient : public IDrawable {

    public:

        /**
         * @brief Construct a new Gradient object
         *
         * @param numStops The number of stops. Must be at least 2
         */
        Gradient(uint8_t numStops = 2);

        /**
         * @brief Destroy the Gradient object
         */
        virtual ~Gradient();

        /**
         * @brief Removes all stops and sets default position
         */
        virtual void recycle() {}

        /**
         * @brief Removes all stops and sets default position
         */
        virtual void reset();

        /**
         * @brief Specify the start and end points
         *
         * Linear gradient: position 0.0 is at x,y and position 1.0 is at x2,y2.
         * Radial gradient: x,y is the center and x2,y2 is a point on the outer edge.
         * Elliptical gradient: x,y is the center and x2,y2 is the end of the first radius
         * of the outer edge (see EllipticalGradient::ratio for the second radius).
         * Conical gradient: x,y is the center and position 0.0 is in the direction of x2,y2.
         */
        void position(float_t x, float_t y, float_t x2, float_t y2);

        /**
         * @brief Set a gradient stop
         * @param index The stop index
         * @param color The color of the stop
         * @param alpha The alpha at the stop
         * @param position The position along the gradient (0.0 - 1.0)
         * @return self, for chaining
         */
        Gradient* stop(uint8_t index, color888 color, float_t alpha, float_t position);

        /**
         * @brief Reverse the stops
         *
         */
        void reverse();

        /**
         * @brief True if all stops are fully opaque
         */
        bool isOpaque() override;

        /**
         * Read a pixel
         * @param rx The x position in local coordinates
         * @param ry The y position in local coordinates
         */
        virtual void calcPixel(int16_t rx, int16_t ry) {
            rc = 0;
            ra = 1.0;
        }

        /**
         * @brief Calculate a run of pixels on the current line
         * @param rx    The X position of the first pixel in local coordinates
         * @param ry    The Y position in local coordinates
         * @param count The number of pixels
         * @param out   (out) The ARGB pixels
         */
        void renderSpan(int16_t rx, int16_t ry, int16_t count, color8888* out) override {
            for (int16_t i = 0; i < count; i++) {
                calcPixel(rx + i, ry);
                out[i] = ((uint32_t)alpha8bit(ra) << 24) | (rc & 0xffffff);
            }
        }

        /**
         * @brief The color value result of calcPixel
         */
        color888 rc;

        /**
         * @brief The alpha value result of calcPixel
         */
        float_t ra;

    protected:

        /**
         * @brief The number of entries in the color lookup table
         */
        static const int16_t lutSize = 256;

        /**
         * @brief Replace the stops with a new set of default stops
         * @param numStops The number of stops. Must be at least 2
         */
        void _setStops(uint8_t numStops);

        /**
         * @brief Calculate the color lookup table from the stops
         *
         * The table holds the ARGB color at lutSize positions, evenly spaced from 0.0 to
         * 1.0. It is allocated on the first call (4 bytes per entry), and calculated again
         * only if the stops changed since the last call. Gradients that need
         * a calculation for every pixel (radial, conical) use it so that the calculation
         * gives only a position, and the color is read from the table.
         */
        void _buildLut();

        /**
         * @brief Color lookup table, or null if not used. See _buildLut
         */
        color8888* _lut = nullptr;

        /**
         * @brief The number of stops
         */
        uint8_t _numStops = 0;

        /**
         * @brief The active stop (while rendering)
         */
        int _activeStop = 0;

        /**
         * @brief The stops that make up this gradient
         */
        GradientStop** _stops = 0;

        /**
         * @brief Flag to indicate if stops need recalculating
         */
        bool _needsCalc = true;

        /**
         * @brief Flag to indicate that the stops changed, so the color lookup table (if
         * used) is out of date. A change of position does not set it
         */
        bool _needsLut = true;

        /**
         * @brief Flag to indicate whether the stops are reversed
         */
        bool _reverse = false;

        /** @brief The x coordinate of the first point. Set by position */
        float_t _x = 0;
        /** @brief The y coordinate of the first point. Set by position */
        float_t _y = 0;
        /** @brief The x coordinate of the second point. Set by position */
        float_t _x2 = 0;
        /** @brief The y coordinate of the second point. Set by position */
        float_t _y2 = 0;

        /** @brief The y coordinate of the update area when the stops were last calculated (linear gradient) */
        float_t _y0 = 0;

        /** @brief The gradient position at the local origin (linear gradient) */
        float_t _pos0 = 0;
        /** @brief The gradient position of the current pixel (linear gradient) */
        float_t _pos = 0;
        /** @brief The change in gradient position for each pixel in the x direction (linear gradient) */
        float_t _dx = 0;
        /** @brief The change in gradient position for each line in the y direction (linear gradient) */
        float_t _dy = 0;
    };

} // namespace craft

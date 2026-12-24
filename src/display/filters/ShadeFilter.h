#pragma once

#include "Filter.h"

namespace craft {

    /**
     * @brief A filter that lightens or darkens each pixel by a fixed amount.
     */
    class ShadeFilter : public Filter, public MemoryPool<ShadeFilter> {
    public:
        /**
         * @brief Construct a new Shade Filter object
         *
         * @param amount The amount to shade by (-1.0 is fully dark, 1.0 is fully light)
         */
        ShadeFilter(float_t amount) {
            _a = (amount < -1.0) ? -1.0 : (amount > 1.0) ? 1.0 : amount;
        }

        /**
         * @brief Apply the filter to the specified pixel
         *
         * @param rx The current X position in local coordinates
         * @param ry The current Y position in local coordinates
         * @param a (in/out) The alpha value of the pixel being filtered
         * @param c (in/out) The color value of the pixel being filtered
         */
        void filterPixel(int16_t rx, int16_t ry, float_t& a, color888& c) {
            if (_a < 0) c = darken(c, -_a);
            else c = lighten(c, _a);
        }

        /**
         * @brief Apply the filter to a run of pixels
         *
         * @param rx    The X position of the first pixel in local coordinates
         * @param ry    The Y position in local coordinates
         * @param count The number of pixels
         * @param px    (in/out) The ARGB pixels
         */
        void filterSpan(int16_t rx, int16_t ry, int16_t count, color8888* px) override {
            for (int16_t i = 0; i < count; i++) {
                // The filter has no effect on a transparent pixel
                color8888 c = px[i];
                if ((c >> 24) == 0) continue;
                px[i] = (c & 0xff000000) | (((_a < 0) ? darken(c, -_a) : lighten(c, _a)) & 0xffffff);
            }
        }

        /**
         * @brief Set the amount of tint (0.0 - 1,.0)
         *
         * @param value The amount
         */
        void amount(float_t value) {
            _a = (value < -1.0) ? -1.0 : (value > 1.0) ? 1.0 : value;
        }

        /**
         * @brief Get the amount
         *
         * @return float_t
         */
        float_t amount() { return _a; }

    protected:

        /**
         * @brief The amount to shade by (-1.0 to 1.0). Negative darkens, positive lightens
         */
        float_t _a;

    };



} // namespace craft

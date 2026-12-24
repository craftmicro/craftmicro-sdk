#pragma once

#include "Filter.h"

namespace craft {

    /**
     * @brief A filter that tints each pixel with a color by a fixed amount.
     */
    class TintFilter : public Filter, public MemoryPool<TintFilter> {
    public:
        /**
         * @brief Construct a new Tint Filter object
         *
         * @param color The color to tint with
         * @param amount The amount to tint by
         */
        TintFilter(color888 color, float_t amount) {
            this->color = color;
            _a = alphaClamp(amount);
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
            c = tint(c, color, _a);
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
                px[i] = (c & 0xff000000) | (tint(c, color, _a) & 0xffffff);
            }
        }

        /**
         * @brief The color to tint
         *
         */
        color888 color;

        /**
         * @brief Set the amount of tint (0.0 - 1,.0)
         *
         * @param value The amount
         */
        void amount(float_t value) {
            _a = alphaClamp(value);
        }

        /**
         * @brief Get the amount
         *
         * @return float_t
         */
        float_t amount() { return _a; }

    protected:

        /**
         * @brief The amount of tint (0.0 - 1.0)
         */
        float_t _a;

    };



} // namespace craft

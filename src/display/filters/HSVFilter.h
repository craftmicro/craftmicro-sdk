#pragma once

#include "Filter.h"

namespace craft {

    /**
     * @brief A filter that adds an amount to the hue, saturation and value of each pixel.
     */
    class HSVFilter : public Filter, public MemoryPool<HSVFilter> {

    public:
        /**
         * @brief Construct a new Hue Saturation Value Filter object
         *
         * @param h The hue shift (is in the range 0 to 360 after the shift)
         * @param s The saturation shift (is in the range 0.0 to 1.0 after the shift)
         * @param v The value shift (is in the range 0.0 to 1.0 after the shift)
         */
        HSVFilter(float_t h = 0, float_t s = 0, float_t v = 0) {
            this->h = h;
            this->s = s;
            this->v = v;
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
            float_t h, s, v;
            toHSV(c, h, s, v);
            h += this->h;
            s += this->s;
            v += this->v;
            c = to8888(h, s, v);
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
                float_t h, s, v;
                toHSV(c, h, s, v);
                px[i] = (c & 0xff000000) | (to8888(h + this->h, s + this->s, v + this->v) & 0xffffff);
            }
        }

        /**
         * @brief Reset filter back to defaults
         */
        void reset() override {
            h = 0;
            s = 0;
            v = 0;
        }

        /**
         * @brief The amount added to the hue
         */
        float_t h = 0;

        /**
         * @brief The amount added to the saturation
         */
        float_t s = 0;

        /**
         * @brief The amount added to the value
         */
        float_t v = 0;

    };

} // namespace craft

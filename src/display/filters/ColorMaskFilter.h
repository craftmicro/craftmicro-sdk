#pragma once

#include "Filter.h"

namespace craft {

    /**
     * @brief A filter that makes pixels of one specific color transparent.
     */
    class ColorMaskFilter : public Filter, public MemoryPool<ColorMaskFilter> {
    public:
        /**
         * @brief Construct a new Color Mask Filter object
         *
         * @param color The color to mask
         */
        ColorMaskFilter(color888 color) {
            this->color = color & 0xffffff;
        }

        /**
         * @brief Apply the filter to the specified pixel
         *
         * @param rx The current X position in local coordinates
         * @param ry The current Y position in local coordinates
         * @param a (in/out) The alpha value of the pixel being filtered
         * @param c (in/out) The color value of the pixel being filtered
         */
        void filterPixel(int16_t rx, int16_t ry, float_t& a, color888& c) override {
            if ((c & 0xffffff) == this->color) a = 0;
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
                if ((c & 0xffffff) == this->color) px[i] = c & 0xffffff;
            }
        }

        /**
         * @brief The color being masked
         */
        color888 color = 0;

        /**
         * @brief Reset filter back to defaults
         */
        void reset() override {
            color = 0;
        }

    };

} // namespace craft

#pragma once

#include "utils/LinkedList.h"
#include "graphics/Color8888.h"
#include "display/IDrawable.h"

namespace craft
{

    /**
     * @brief Base class for filters.
     *
     * A filter is used to modify pixels of a display object just before rendering them.
     *
     * A filter is treated as a display object. All the render methods of IDrawable are
     * applied to filter (except calcPixel) and can be used to create complex filters.
     * Most filters will not need to use them and will only implement filterPixel.
     */
    class Filter : public IDrawable, public LinkedList<Filter>
    {

    public:
        /**
         * @brief Destroy the Filter object
         */
        virtual ~Filter() {};

        /**
         * @brief Apply the filter to the specified pixel
         *
         * @param rx The current X position in local coordinates
         * @param ry The current Y position in local coordinates
         * @param a (in/out) The alpha value of the pixel being filtered
         * @param c (in/out) The color value of the pixel being filtered
         */
        virtual void filterPixel(int16_t rx, int16_t ry, float_t& a, color888& c) {}

        /**
         * @brief Apply the filter to a run of pixels on the current line
         *
         * The default calls filterPixel for each pixel. Override this as well to filter faster.
         *
         * @param rx    The X position of the first pixel in local coordinates
         * @param ry    The Y position in local coordinates
         * @param count The number of pixels
         * @param px    (in/out) The ARGB pixels, with alpha in the top 8 bits
         */
        virtual void filterSpan(int16_t rx, int16_t ry, int16_t count, color8888* px) {
            for (int16_t i = 0; i < count; i++) {
                float_t a = alphaFloat(px[i] >> 24);
                color8888 c = px[i];
                filterPixel(rx + i, ry, a, c);
                px[i] = ((uint32_t)alpha8bit(a) << 24) | (c & 0xffffff);
            }
        }

        /**
         * @brief Recycle the filter back to the pool
         */
        virtual void recycle() {}
    };

} // namespace craft

#pragma once

#include "Common.h"
#include "geom/ClipRect.h"
#include "graphics/Color.h"

namespace craft {

    /**
     * @brief The interface that the renderer uses to read pixels from an object (display objects, filters and gradients).
     */
    class IDrawable {
    public:
        /**
         * @brief Begin the render sweep for the current frame
         *
         * The render sweep for each frame is:
         * @code
         * beginRender
         *     beginLine y
         *         renderSpan x ... x2
         *     (beginLine and renderSpan for each line between y and y2)
         *     beginLine y2
         *         renderSpan x ... x2
         * endRender
         * @endcode
         * The sweep runs once for each dirty area that the object is in, so it can run more
         * than once per frame. The default renderSpan calls calcPixel for each pixel.
         * @param updateArea The area of the display being updated
         */
        virtual void beginRender(ClipRect* updateArea) {}

        /**
         * @brief Initialise the next line to be read for rendering
         *
         * Identified the y coordinate in local space at which the next line of pixels
         * will be read (@see readPixel). In the same sweep, ry will always be 1 greater
         * than ry on the last call to prepareLine
         *
         * @param ry The current Y position (line) in local coordinates
         */
        virtual void beginLine(int16_t ry) {}

        /**
         * @brief Calculate the pixel to be rendered at the current position
         *
         * The coordinates, rx and ry, are in local coordinates. rx will always be n + 1
         * higher than rx the previous call to calcPixel, calcMaskPixel or skipPixel for
         * a given line (prepareLine is called at the start of a line). ry will be
         * identical.
         *
         * The renderer expects the  results of calcPixel to be in _rc (the color, 24bit RGB)
         * and _ra (alpha 0.0 - 1.0).
         *
         * @param rx The current X position in local coordinates
         * @param ry The current Y position in local coordinates
         */
        virtual void calcPixel(int16_t rx, int16_t ry) {
            _rc = 0;
            _ra = 0.0;
        }

        /**
         * @brief Calculate a run of pixels on the current line
         *
         * Called by the renderer once per line, after beginLine, for the part of the line
         * that is being drawn. Writes one ARGB pixel for each position from rx to
         * rx + count - 1. The alpha of each pixel is in the top 8 bits (0 = transparent,
         * 255 = opaque).
         *
         * The default calls calcPixel for each position, so an object only needs to
         * implement calcPixel. Override this as well to draw faster: it removes one virtual
         * call and one floating point conversion per pixel.
         *
         * @param rx    The X position of the first pixel in local coordinates
         * @param ry    The Y position in local coordinates
         * @param count The number of pixels
         * @param out   (out) The pixels
         */
        virtual void renderSpan(int16_t rx, int16_t ry, int16_t count, color8888* out) {
            for (int16_t i = 0; i < count; i++) {
                calcPixel(rx + i, ry);
                out[i] = (alphaToByte(_ra) << 24) | (_rc & 0xffffff);
            }
        }

        /**
         * @brief Report whether every pixel written by renderSpan is fully opaque
         *
         * If true, the renderer skips blending for this object. Only return true if the
         * alpha of every pixel is 255.
         */
        virtual bool isOpaque() { return false; }

        /**
         * @brief Convert an alpha from 0.0 - 1.0 to 0 - 255
         */
        static inline uint32_t alphaToByte(float_t a) {
            if (a <= 0) return 0;
            if (a >= 1) return 255;
            return (uint32_t)(a * 255.0f + 0.5f);
        }

        /**
         * @brief Skip the pixel at the current position
         * @deprecated The renderer no longer calls this. It always asks for every pixel of a run.
         * If the object is not being drawn (for example, it is masked by a higher object) then
         * skipPixel will be called instead of calcPixel. Some implementations may require some
         * processing, even if the pixel is not being rendered.
         *
         * @param rx The current X position in local coordinates
         * @param ry The current Y position in local coordinates
         */
        virtual void skipPixel(int16_t rx, int16_t ry) {}

        /**
         * @brief End the render sweep for the current frame
         * @see beginRender
         */
        virtual void endRender() {}

        /**
         * @brief Return the color calculated by the last calcPixel call
         * @return color888 The color
         */
        inline color888 getCalcColor() {
            return _rc;
        }

        /**
         * @brief Return the alpha calculated by the last calcPixel call
         * @return float_t The alpha
         */
        inline float_t getCalcAlpha() {
            return _ra;
        }

    protected:
        /**
         * @brief The color from the previous call to calcPixel
         */
        color8888 _rc = 0;

        /**
         * @brief The alpha from the previous call to calcPixel
         */
        float_t _ra = 1.0;

    }; // class

} // namespace craft

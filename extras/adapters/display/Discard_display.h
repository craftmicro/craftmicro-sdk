#pragma once

/**
 * Craft Micro display adapter that sends nothing: it takes the pixels and
 * discards them. It needs no display and no display library.
 *
 * Use it to measure how long the SDK takes to compose a frame without the time
 * to send the pixels. The stage does the same work as with a real display of
 * the same size and pixel format (it composes every line and fills the transfer
 * buffer), and this adapter returns at once. The time of a render with a real
 * adapter that does not use DMA, minus the time with this adapter, is the time
 * that the real adapter takes to send. With DMA the two times overlap, so the
 * difference is smaller than the sending time.
 *
 * The adapter counts the pixels and the areas it receives, so a sketch can
 * print how many pixels each frame would send.
 *
 * Tested on a Teensy 4.1 and a LilyGo T-Display S3 (../sdk-testing/040-shape).
 */

#include <CraftMicro.h>

namespace craft {

    /**
     * @brief A display that discards its pixels
     */
    class DiscardDisplay : public Display {
    public:
        /**
         * The number of pixels received since the sketch last set this to 0
         */
        uint32_t pixels = 0;

        /**
         * The number of areas (calls of drawBegin) since the sketch last set this to 0
         */
        uint32_t areas = 0;

        /**
         * @brief Construct a new DiscardDisplay object
         *
         * @param width         The width of the display to stand in for, in pixels of that display
         * @param height        The height of that display
         * @param pixelScale    The amount to scale pixels by (1 = no scaling, 2 = double size, etc.)
         * @param format        The pixel format of that display: PixelFormat::RGB565 or PixelFormat::RGB888
         */
        DiscardDisplay(int width, int height, int pixelScale = 1, PixelFormat format = PixelFormat::RGB565) {
            this->pixelScale = pixelScale;
            pixelFormat = format;
            this->width = width;
            this->height = height;
        }
        void drawBegin(ClipRect* rect) override {
            areas++;
        }
        void drawPixels565(const uint16_t* data, int count) override {
            pixels += count;
        }
        void drawPixels888(const uint8_t* data, int count) override {
            pixels += count;
        }
    };

} // namespace craft

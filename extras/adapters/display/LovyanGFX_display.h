#pragma once

/**
 * Craft Micro display adapter for the LovyanGFX library (lovyan03).
 * https://github.com/lovyan03/LovyanGFX
 *
 * LovyanGFX is configured in the sketch: the sketch defines a class derived
 * from lgfx::LGFX_Device that names the panel, the bus and the pins (see the
 * LovyanGFX documentation, or extras/adapters/README.md for an example), and
 * passes an object of that class to this adapter. LovyanGFX also has ready-made
 * classes for many boards (LGFX_AUTODETECT).
 *
 * By default the adapter sends with DMA where LovyanGFX supports it for the bus:
 * the transfer of a block of pixels continues while Craft Micro composes the
 * next block. For this it sets Display::doubleBuffer, which uses a second
 * transfer buffer (Display::bufferPixels * 2 bytes more memory). Pass false as
 * the last constructor argument to send without DMA and with one buffer.
 *
 * Tested with LovyanGFX 1.3.2 on:
 *   - Waveshare ESP32-S3-LCD-1.28-B (GC9A01, SPI)
 */

#include <CraftMicro.h>
#include <LovyanGFX.hpp>

namespace craft {

    /**
     * @brief A display that is driven by LovyanGFX
     */
    class LovyanGFXDisplay : public Display {
    public:
        /**
         * @brief The LovyanGFX device that was passed to the constructor
         */
        lgfx::LGFX_Device* gfx;

        /**
         * @brief Construct a new LovyanGFXDisplay object
         *
         * @param gfx           The configured LovyanGFX device. The adapter calls its init()
         * @param rotation      Display rotation (0 to 3, see LGFX_Device::setRotation)
         * @param pixelScale    The amount to scale pixels by (1 = no scaling, 2 = double size, etc.)
         * @param dma           Send with DMA, using two transfer buffers
         */
        LovyanGFXDisplay(lgfx::LGFX_Device* gfx, int rotation = 0, int pixelScale = 1, bool dma = true) : gfx(gfx), _dma(dma) {
            gfx->init();
            gfx->setRotation(rotation);
            gfx->fillScreen(0);

            this->pixelScale = pixelScale;
            pixelFormat = PixelFormat::RGB565;
            width = gfx->width();
            height = gfx->height();
            if (_dma) {
                // The transfer continues after drawPixels565 returns, so the stage
                // must fill another buffer meanwhile. LovyanGFX sends a block with
                // DMA only if it needs no conversion, so the pixels are stored
                // with the high byte first, as the display expects them
                doubleBuffer = true;
                swapBytes = true;
            }
        }
        void drawBegin(ClipRect* rect) override {
            gfx->startWrite();
            gfx->setAddrWindow(rect->x, rect->y, rect->width, rect->height);
        }
        void drawPixels565(const uint16_t* data, int count) override {
            if (_dma) {
                // false: the pixels already have the high byte first. LovyanGFX
                // waits for the previous transfer to end, starts this one and returns
                gfx->writePixelsDMA(data, count, false);
            }
            else {
                // true: the pixels are in the processor's byte order, and LovyanGFX
                // sends the high byte of each pixel first
                gfx->writePixels(data, count, true);
            }
        }
        void drawEnd() override {
            // Waits for the last transfer to end
            gfx->endWrite();
        }

    private:
        bool _dma;
    };

} // namespace craft

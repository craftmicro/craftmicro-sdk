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
 *   - ESP32-WROVER-B on an ESP32-DevKitC V4 (ILI9341, SPI)
 *   - ZX2D10GE01R-V4848 (ST7701S, RGB interface). LovyanGFX's Panel_ST7701 class
 *     sends the start-up commands of another panel, with which this display
 *     shows only blue: derive a class from lgfx::Panel_ST7701_Base that returns
 *     this panel's commands from getInitCommands, and set pclk_active_neg = 0
 *     in the configuration of the bus (see extras/adapters/README.md)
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
            // Possible speed improvement, not implemented yet: send a small block
            // without DMA and a large block with it.
            //
            // Measured on an ESP32-WROVER-B (ESP32-DevKitC V4) with a 320x240 ILI9341
            // on SPI at 40 MHz, with examples/012-benchmark:
            //   - Every pixel redrawn (one area, blocks of 4096 pixels): 45.6 ms with
            //     DMA, 71.5 ms without. DMA is faster, because the stage composes the
            //     next block while this one is sent.
            //   - Small changes (5 small areas for each frame): 11.9 ms with DMA,
            //     11.0 ms without. DMA is slower, because each DMA transfer has a
            //     cost to set up, and a small block gives the stage little time to
            //     use while it is sent.
            // The second pair was measured when a fault kept the transfer buffers in
            // PSRAM, where LovyanGFX did not use DMA. A build without PSRAM showed
            // the same direction: 12.6 ms with this adapter and DMA, 11.7 ms with
            // the TFT_eSPI adapter, which has no DMA.
            //
            // Before this is implemented, measure on more boards to see whether the
            // result is the same there. On the Waveshare ESP32-S3-LCD-1.28-B (SPI at
            // 80 MHz) the small changes took 9.5 to 9.8 ms with DMA and 9.4 to 9.8 ms
            // without, so no difference was seen on that board.
            //
            // What the change needs:
            //   - A number of pixels below which the block is sent with writePixels.
            //     It must be found by measurement, and may differ between boards.
            //   - With DMA the pixels are stored high byte first (Display::swapBytes),
            //     so that LovyanGFX sends them without a conversion. writePixels
            //     must then be called with swap = false for the same buffer.
            //   - writePixels returns when the block is sent, so two transfer buffers
            //     stay correct: a buffer is never changed while it is being sent.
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

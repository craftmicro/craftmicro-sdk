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
         */
        LovyanGFXDisplay(lgfx::LGFX_Device* gfx, int rotation = 0, int pixelScale = 1) : gfx(gfx) {
            gfx->init();
            gfx->setRotation(rotation);
            gfx->fillScreen(0);

            this->pixelScale = pixelScale;
            pixelFormat = PixelFormat::RGB565;
            width = gfx->width();
            height = gfx->height();
        }
        void drawBegin(ClipRect* rect) override {
            gfx->startWrite();
            gfx->setAddrWindow(rect->x, rect->y, rect->width, rect->height);
        }
        void drawPixels565(const uint16_t* data, int count) override {
            // true: the pixels are in the processor's byte order, and LovyanGFX
            // sends the high byte of each pixel first
            gfx->writePixels(data, count, true);
        }
        void drawEnd() override {
            gfx->endWrite();
        }
    };

} // namespace craft

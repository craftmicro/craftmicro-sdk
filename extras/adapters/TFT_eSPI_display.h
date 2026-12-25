#pragma once

/**
 * Craft Micro display adapter for the TFT_eSPI library (Bodmer).
 * https://github.com/Bodmer/TFT_eSPI
 *
 * TFT_eSPI is configured at compile time (driver, pins and bus). Follow its
 * instructions to set it up for your display before using this adapter.
 *
 * Tested with TFT_eSPI 2.5.43 on:
 *   - LilyGo T-Display S3 (ST7789, 8-bit parallel)
 *   - Waveshare ESP32-S3-LCD-1.28-B (GC9A01, SPI; needs -DUSE_HSPI_PORT=1)
 */

#include <CraftMicro.h>
#include <TFT_eSPI.h>

namespace craft {

    /**
     * @brief A display that is driven by TFT_eSPI
     */
    class TFTeSPIDisplay : public Display {
    public:
        TFT_eSPI tft = TFT_eSPI();

        /**
         * @brief Construct a new TFTeSPIDisplay object
         *
         * @param rotation      Display rotation (0 to 3, see TFT_eSPI::setRotation)
         * @param pixelScale    The amount to scale pixels by (1 = no scaling, 2 = double size, etc.)
         */
        TFTeSPIDisplay(int rotation = 0, int pixelScale = 1) {
            tft.init();
            tft.setRotation(rotation);
            tft.fillScreen(TFT_BLACK);
            // pushPixels sends the bytes of each pixel in memory order unless this is set
            tft.setSwapBytes(true);

            this->pixelScale = pixelScale;
            pixelFormat = PixelFormat::RGB565;
            width = tft.width();
            height = tft.height();
        }
        void drawBegin(ClipRect* rect) override {
            tft.startWrite();
            tft.setAddrWindow(rect->x, rect->y, rect->width, rect->height);
        }
        void drawPixels565(const uint16_t* data, int count) override {
            tft.pushPixels(data, count);
        }
        void drawEnd() override {
            tft.endWrite();
        }
    };

} // namespace craft

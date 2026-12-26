#pragma once

/**
 * Craft Micro display adapter for Adafruit's display drivers that are derived
 * from Adafruit_SPITFT, which is part of the Adafruit GFX library. Examples are
 * Adafruit_GC9A01A, Adafruit_ILI9341, Adafruit_ST7789 and Adafruit_ST7735.
 * https://github.com/adafruit/Adafruit-GFX-Library
 *
 * The sketch creates the driver object with its pins and passes it to this
 * adapter. The adapter calls its begin().
 *
 * The Adafruit GFX library can send with DMA on some boards. It does so if
 * USE_SPI_DMA is defined when the library is compiled: the library defines it
 * for some Adafruit boards, and a project can define it for others (in
 * PlatformIO: -DUSE_SPI_DMA in build_flags; the library supports this for the
 * ESP32-S2, ESP32-S3, SAMD21 and SAMD51). When it is defined, this adapter
 * sets Display::doubleBuffer, which uses a second transfer buffer, and the
 * transfer of a block of pixels continues while Craft Micro composes the next
 * block. Pass false as the last constructor argument to prevent this.
 *
 * Tested with Adafruit GFX Library 2.0.1 and Adafruit GC9A01A 1.2.0 on:
 *   - Waveshare ESP32-S3-LCD-1.28-B (GC9A01, SPI)
 *   - ESP32-WROVER-B on an ESP32-DevKitC V4 (ILI9341, SPI, with Adafruit ILI9341 1.7.1)
 */

#include <CraftMicro.h>
#include <Adafruit_SPITFT.h>

namespace craft {

    /**
     * @brief A display that is driven by one of Adafruit's Adafruit_SPITFT drivers
     */
    class AdafruitSPITFTDisplay : public Display {
    public:
        /**
         * @brief The driver object that was passed to the constructor
         */
        Adafruit_SPITFT* tft;

        /**
         * @brief Construct a new AdafruitSPITFTDisplay object
         *
         * @param tft           The driver object. The adapter calls its begin()
         * @param rotation      Display rotation (0 to 3, see Adafruit_GFX::setRotation)
         * @param pixelScale    The amount to scale pixels by (1 = no scaling, 2 = double size, etc.)
         * @param frequency     SPI clock frequency in Hz (0 = the driver's default)
         * @param backlight     Backlight pin, which is set high (-1 if not connected)
         * @param dma           Send with DMA, using two transfer buffers. Has an effect only
         *                      if the Adafruit GFX library is compiled with USE_SPI_DMA
         */
        AdafruitSPITFTDisplay(Adafruit_SPITFT* tft, int rotation = 0, int pixelScale = 1,
            uint32_t frequency = 0, int backlight = -1, bool dma = true) : tft(tft) {
            tft->begin(frequency);
            tft->setRotation(rotation);
            tft->fillScreen(0);
            if (backlight >= 0) {
                pinMode(backlight, OUTPUT);
                digitalWrite(backlight, HIGH);
            }

            this->pixelScale = pixelScale;
            pixelFormat = PixelFormat::RGB565;
            width = tft->width();
            height = tft->height();
            // The pixels are stored with the high byte first, as the display
            // expects them, so the library sends them as they are
            swapBytes = true;
#if defined(USE_SPI_DMA)
            _dma = dma;
#else
            (void)dma;
#endif
            // With DMA the transfer continues after drawPixels565 returns, so
            // the stage must fill another buffer meanwhile
            doubleBuffer = _dma;
        }
        void drawBegin(ClipRect* rect) override {
            tft->startWrite();
            tft->setAddrWindow(rect->x, rect->y, rect->width, rect->height);
        }
        void drawPixels565(const uint16_t* data, int count) override {
            // Wait for the previous block. The library does not change the pixels
            // when its last argument (high byte first) is true
            if (_dma) tft->dmaWait();
            tft->writePixels(const_cast<uint16_t*>(data), count, !_dma, true);
        }
        void drawEnd() override {
            if (_dma) tft->dmaWait();
            tft->endWrite();
        }

    private:
        bool _dma = false;
    };

} // namespace craft

#pragma once

/**
 * Craft Micro display adapter for the ILI9341_t3 library (PJRC), for an ILI9341
 * display connected to a Teensy 3.x or 4.x by SPI.
 * https://github.com/PaulStoffregen/ILI9341_t3
 *
 * The library is installed with Teensyduino. In PlatformIO, add ILI9341_t3 and SPI
 * to lib_deps.
 *
 * Tested with the ILI9341_t3 version in PlatformIO's Teensy framework on:
 *   - Teensy 3.6 with a 320x240 ILI9341 display
 *   - Teensy 4.1 with the same display (chip select on pin 9, no MISO)
 */

#include <CraftMicro.h>
#include <SPI.h>
#include <ILI9341_t3.h>

namespace craft {

    /**
     * @brief An ILI9341 display that is driven by ILI9341_t3
     */
    class ILI9341t3Display : public Display {
    public:
        ILI9341_t3 tft;

        /**
         * @brief Construct a new ILI9341t3Display object
         *
         * @param rotation      Display rotation (0 to 3, see ILI9341_t3::setRotation)
         * @param pixelScale    The amount to scale pixels by (1 = no scaling, 2 = double size, etc.)
         * @param cs            Chip select pin
         * @param dc            Data/command pin
         * @param rst           Reset pin (255 if not connected)
         * @param mosi          SPI data out pin
         * @param sclk          SPI clock pin
         * @param miso          SPI data in pin
         * @param backlight     Backlight pin, which is set high (255 if not connected)
         */
        ILI9341t3Display(int rotation = 0, int pixelScale = 1,
            uint8_t cs = 10, uint8_t dc = 15, uint8_t rst = 4,
            uint8_t mosi = 11, uint8_t sclk = 13, uint8_t miso = 12, uint8_t backlight = 6)
            : tft(cs, dc, rst, mosi, sclk, miso) {
            tft.begin();
            tft.setRotation(rotation);
            tft.fillScreen(ILI9341_BLACK);
            if (backlight != 255) {
                pinMode(backlight, OUTPUT);
                digitalWrite(backlight, HIGH);
            }

            this->pixelScale = pixelScale;
            pixelFormat = PixelFormat::RGB565;
            width = tft.width();
            height = tft.height();
        }
        void drawBegin(ClipRect* rect) override {
            // ILI9341_t3 sets the address window in each block write, so only
            // remember where the next block goes
            _x = rect->x;
            _y = rect->y;
            _w = rect->width;
        }
        void drawPixels565(const uint16_t* data, int count) override {
            // Each call holds whole rows of the area. writeRect sends them in one
            // SPI transaction, high byte first
            int rows = count / _w;
            if (rows == 0) return;
            tft.writeRect(_x, _y, _w, rows, data);
            _y += rows;
        }
        void drawEnd() override {}

    private:
        int16_t _x = 0;
        int16_t _y = 0;
        int16_t _w = 1;
    };

} // namespace craft

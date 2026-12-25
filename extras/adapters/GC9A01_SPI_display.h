#pragma once

/**
 * Craft Micro display adapter for a GC9A01 display (240x240, usually round)
 * connected by SPI. It needs no display library: it uses only the SPI library
 * of the Arduino framework.
 *
 * The default pins are those of the Waveshare ESP32-S3-LCD-1.28 and
 * ESP32-S3-LCD-1.28-B boards. On an ESP32 the SPI bus uses the mosi and sclk
 * pins given to the constructor. On other boards the bus uses the default pins
 * of the board's SPI library, and those two arguments are ignored.
 *
 * The default SPI clock is 80 MHz. Pass a lower frequency if the picture has
 * noise or shifted lines, for example with a display on long wires.
 *
 * Tested on:
 *   - Waveshare ESP32-S3-LCD-1.28-B
 */

#include <CraftMicro.h>
#include <SPI.h>

namespace craft {

    /**
     * @brief A GC9A01 display on SPI, driven without a display library
     */
    class GC9A01Display : public Display {
    public:
        /**
         * @brief Construct a new GC9A01Display object
         *
         * @param rotation      Display rotation (0 to 3, in steps of 90 degrees)
         * @param pixelScale    The amount to scale pixels by (1 = no scaling, 2 = double size, etc.)
         * @param cs            Chip select pin
         * @param dc            Data/command pin
         * @param rst           Reset pin (255 if not connected)
         * @param mosi          SPI data out pin (ESP32 only)
         * @param sclk          SPI clock pin (ESP32 only)
         * @param backlight     Backlight pin, which is set high (255 if not connected)
         * @param frequency     SPI clock frequency in Hz
         */
        GC9A01Display(int rotation = 0, int pixelScale = 1,
            uint8_t cs = 9, uint8_t dc = 8, uint8_t rst = 12,
            uint8_t mosi = 11, uint8_t sclk = 10, uint8_t backlight = 40,
            uint32_t frequency = 80000000)
            : _cs(cs), _dc(dc), _settings(frequency, MSBFIRST, SPI_MODE0) {
            pinMode(_cs, OUTPUT);
            digitalWrite(_cs, HIGH);
            pinMode(_dc, OUTPUT);
            digitalWrite(_dc, HIGH);
#if defined(ESP32)
            SPI.begin(sclk, -1, mosi, -1);
#else
            (void)mosi;
            (void)sclk;
            SPI.begin();
#endif

            // Hardware reset
            if (rst != 255) {
                pinMode(rst, OUTPUT);
                digitalWrite(rst, HIGH);
                delay(10);
                digitalWrite(rst, LOW);
                delay(10);
                digitalWrite(rst, HIGH);
                delay(120);
            }

            // Start-up commands of the GC9A01. Most set registers that the datasheet
            // does not describe; the values are those of the panel manufacturers' code
            static const uint8_t initCommands[] = {
                0xEF, 0,
                0xEB, 1, 0x14,
                0xFE, 0,
                0xEF, 0,
                0xEB, 1, 0x14,
                0x84, 1, 0x40,
                0x85, 1, 0xFF,
                0x86, 1, 0xFF,
                0x87, 1, 0xFF,
                0x88, 1, 0x0A,
                0x89, 1, 0x21,
                0x8A, 1, 0x00,
                0x8B, 1, 0x80,
                0x8C, 1, 0x01,
                0x8D, 1, 0x01,
                0x8E, 1, 0xFF,
                0x8F, 1, 0xFF,
                0xB6, 2, 0x00, 0x20,
                0x3A, 1, 0x05,                  // 16 bits per pixel
                0x90, 4, 0x08, 0x08, 0x08, 0x08,
                0xBD, 1, 0x06,
                0xBC, 1, 0x00,
                0xFF, 3, 0x60, 0x01, 0x04,
                0xC3, 1, 0x13,
                0xC4, 1, 0x13,
                0xC9, 1, 0x22,
                0xBE, 1, 0x11,
                0xE1, 2, 0x10, 0x0E,
                0xDF, 3, 0x21, 0x0C, 0x02,
                0xF0, 6, 0x45, 0x09, 0x08, 0x08, 0x26, 0x2A,
                0xF1, 6, 0x43, 0x70, 0x72, 0x36, 0x37, 0x6F,
                0xF2, 6, 0x45, 0x09, 0x08, 0x08, 0x26, 0x2A,
                0xF3, 6, 0x43, 0x70, 0x72, 0x36, 0x37, 0x6F,
                0xED, 2, 0x1B, 0x0B,
                0xAE, 1, 0x77,
                0xCD, 1, 0x63,
                0x70, 9, 0x07, 0x07, 0x04, 0x0E, 0x0F, 0x09, 0x07, 0x08, 0x03,
                0xE8, 1, 0x34,
                0x62, 12, 0x18, 0x0D, 0x71, 0xED, 0x70, 0x70, 0x18, 0x0F, 0x71, 0xEF, 0x70, 0x70,
                0x63, 12, 0x18, 0x11, 0x71, 0xF1, 0x70, 0x70, 0x18, 0x13, 0x71, 0xF3, 0x70, 0x70,
                0x64, 7, 0x28, 0x29, 0xF1, 0x01, 0xF1, 0x00, 0x07,
                0x66, 10, 0x3C, 0x00, 0xCD, 0x67, 0x45, 0x45, 0x10, 0x00, 0x00, 0x00,
                0x67, 10, 0x00, 0x3C, 0x00, 0x00, 0x00, 0x01, 0x54, 0x10, 0x32, 0x98,
                0x74, 7, 0x10, 0x85, 0x80, 0x00, 0x00, 0x4E, 0x00,
                0x98, 2, 0x3E, 0x07,
                0x35, 0,                        // Tearing effect line on
                0x21, 0,                        // Display inversion on (needed by IPS panels)
            };

            // Send the start-up commands. Each entry in the table is a command
            // byte, the number of data bytes, then the data bytes
            SPI.beginTransaction(_settings);
            digitalWrite(_cs, LOW);
            const uint8_t* p = initCommands;
            const uint8_t* end = initCommands + sizeof(initCommands);
            while (p < end) {
                uint8_t command = *p++;
                uint8_t count = *p++;
                _command(command);
                while (count--) SPI.transfer(*p++);
            }

            // Memory access control: scan direction for the rotation, and BGR colour order
            static const uint8_t madctl[4] = { 0x08, 0x68, 0xC8, 0xA8 };
            _command(0x36);
            SPI.transfer(madctl[rotation & 3]);

            // Sleep out, then wait as the datasheet requires
            _command(0x11);
            digitalWrite(_cs, HIGH);
            SPI.endTransaction();
            delay(120);

            this->pixelScale = pixelScale;
            pixelFormat = PixelFormat::RGB565;
            width = 240;
            height = 240;

            // Fill the display with black before it is switched on, because its
            // memory holds random data after power-up
            ClipRect all;
            all.setPosAndSize(0, 0, width, height);
            uint16_t black[60] = { 0 };
            drawBegin(&all);
            for (int i = 0; i < width * height; i += 60) drawPixels565(black, 60);
            drawEnd();

            // Display on
            SPI.beginTransaction(_settings);
            digitalWrite(_cs, LOW);
            _command(0x29);
            digitalWrite(_cs, HIGH);
            SPI.endTransaction();
            delay(20);

            if (backlight != 255) {
                pinMode(backlight, OUTPUT);
                digitalWrite(backlight, HIGH);
            }
        }
        void drawBegin(ClipRect* rect) override {
            uint16_t x2 = rect->x + rect->width - 1;
            uint16_t y2 = rect->y + rect->height - 1;
            SPI.beginTransaction(_settings);
            digitalWrite(_cs, LOW);
            // Column address set
            _command(0x2A);
            SPI.transfer(rect->x >> 8);
            SPI.transfer(rect->x & 0xFF);
            SPI.transfer(x2 >> 8);
            SPI.transfer(x2 & 0xFF);
            // Row address set
            _command(0x2B);
            SPI.transfer(rect->y >> 8);
            SPI.transfer(rect->y & 0xFF);
            SPI.transfer(y2 >> 8);
            SPI.transfer(y2 & 0xFF);
            // Memory write: the pixel data follows
            _command(0x2C);
        }
        void drawPixels565(const uint16_t* data, int count) override {
            // The display expects the high byte of each pixel first
#if defined(ESP32)
            // writePixels sends each 16-bit value high byte first
            SPI.writePixels(data, count * 2);
#else
            uint8_t bytes[64];
            while (count > 0) {
                int n = count < 32 ? count : 32;
                for (int i = 0; i < n; i++) {
                    bytes[i * 2] = data[i] >> 8;
                    bytes[i * 2 + 1] = data[i] & 0xFF;
                }
                SPI.transfer(bytes, n * 2);
                data += n;
                count -= n;
            }
#endif
        }
        void drawEnd() override {
            digitalWrite(_cs, HIGH);
            SPI.endTransaction();
        }

    private:
        uint8_t _cs;
        uint8_t _dc;
        SPISettings _settings;

        /**
         * @brief Send a command byte. The data/command pin is low only for this byte
         */
        void _command(uint8_t command) {
            digitalWrite(_dc, LOW);
            SPI.transfer(command);
            digitalWrite(_dc, HIGH);
        }
    };

} // namespace craft

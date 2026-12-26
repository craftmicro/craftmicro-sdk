#pragma once

/**
 * Craft Micro display adapter for an ILI9341 display (240x320) connected by
 * SPI. It needs no display library: it uses only the SPI library of the
 * Arduino framework.
 *
 * The default pins are those of the wiring it was tested with: an ESP32-DevKitC
 * with the display on GPIO 14 (clock), 13 (data out), 15 (chip select), 32
 * (data/command), 33 (reset) and 27 (backlight). On an ESP32 the SPI bus uses
 * the mosi and sclk pins given to the constructor. On other boards the bus uses
 * the default pins of the board's SPI library, and those two arguments are
 * ignored.
 *
 * The data out pin of the display (MISO) is not used: the adapter never reads
 * from the display.
 *
 * The default SPI clock is 40 MHz. Pass a lower frequency if the picture has
 * noise or shifted lines, for example with a display on long wires. At 80 MHz
 * the picture was garbled with a display on a breadboard.
 *
 * With rotation 0 or 2 the display is 240 pixels wide and 320 high. With
 * rotation 1 or 3 it is 320 wide and 240 high.
 *
 * Tested on:
 *   - ESP32-WROVER-B (ESP32-DevKitC V4)
 */

#include <CraftMicro.h>
#include <SPI.h>
#include <string.h>

namespace craft {

    /**
     * @brief An ILI9341 display on SPI, driven without a display library
     */
    class ILI9341Display : public Display {
    public:
        /**
         * @brief Construct a new ILI9341Display object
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
        ILI9341Display(int rotation = 0, int pixelScale = 1,
            uint8_t cs = 15, uint8_t dc = 32, uint8_t rst = 33,
            uint8_t mosi = 13, uint8_t sclk = 14, uint8_t backlight = 27,
            uint32_t frequency = 40000000)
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

            // Hardware reset, or the software reset command if the reset pin is
            // not connected
            if (rst != 255) {
                pinMode(rst, OUTPUT);
                digitalWrite(rst, HIGH);
                delay(10);
                digitalWrite(rst, LOW);
                delay(10);
                digitalWrite(rst, HIGH);
            }
            else {
                SPI.beginTransaction(_settings);
                digitalWrite(_cs, LOW);
                _command(0x01);
                digitalWrite(_cs, HIGH);
                SPI.endTransaction();
            }
            delay(150);

            // Start-up commands of the ILI9341. The first seven set registers that
            // the datasheet does not describe; the values are those that the display
            // libraries for this chip use
            static const uint8_t initCommands[] = {
                0xEF, 3, 0x03, 0x80, 0x02,
                0xCF, 3, 0x00, 0xC1, 0x30,
                0xED, 4, 0x64, 0x03, 0x12, 0x81,
                0xE8, 3, 0x85, 0x00, 0x78,
                0xCB, 5, 0x39, 0x2C, 0x00, 0x34, 0x02,
                0xF7, 1, 0x20,
                0xEA, 2, 0x00, 0x00,
                0xC0, 1, 0x23,                  // Power control 1
                0xC1, 1, 0x10,                  // Power control 2
                0xC5, 2, 0x3E, 0x28,            // VCOM control 1
                0xC7, 1, 0x86,                  // VCOM control 2
                0x37, 1, 0x00,                  // Vertical scroll start: none
                0x3A, 1, 0x55,                  // 16 bits per pixel
                0xB1, 2, 0x00, 0x18,            // Frame rate
                0xB6, 3, 0x08, 0x82, 0x27,      // Display function control
                0xF2, 1, 0x00,                  // Gamma adjustment of each color off
                0x26, 1, 0x01,                  // Gamma curve 1
                0xE0, 15, 0x0F, 0x31, 0x2B, 0x0C, 0x0E, 0x08, 0x4E, 0xF1, 0x37, 0x07, 0x10, 0x03, 0x0E, 0x09, 0x00,
                0xE1, 15, 0x00, 0x0E, 0x14, 0x03, 0x11, 0x07, 0x31, 0xC1, 0x48, 0x08, 0x0F, 0x0C, 0x31, 0x36, 0x0F,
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
            static const uint8_t madctl[4] = { 0x48, 0x28, 0x88, 0xE8 };
            _command(0x36);
            SPI.transfer(madctl[rotation & 3]);

            // Sleep out, then wait as the datasheet requires
            _command(0x11);
            digitalWrite(_cs, HIGH);
            SPI.endTransaction();
            delay(120);

            this->pixelScale = pixelScale;
            pixelFormat = PixelFormat::RGB565;
            // The glass is 240 x 320. Rotations 1 and 3 turn it on its side
            width = (rotation & 1) ? 320 : 240;
            height = (rotation & 1) ? 240 : 320;
            // The display expects the high byte of each pixel first. With this
            // set, the stage stores the pixels that way, so they are sent as they are
            swapBytes = true;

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
            SPI.beginTransaction(_settings);
            digitalWrite(_cs, LOW);
            // Column address set, row address set
            _range(0x2A, rect->x, rect->x + rect->width - 1);
            _range(0x2B, rect->y, rect->y + rect->height - 1);
            // Memory write: the pixel data follows
            _command(0x2C);
        }
        void drawPixels565(const uint16_t* data, int count) override {
#if defined(ESP32)
            SPI.writeBytes((const uint8_t*)data, count * 2);
#else
            // SPI.transfer stores the received bytes in the buffer it sends from,
            // so send from a copy
            const uint8_t* p = (const uint8_t*)data;
            uint8_t bytes[64];
            int remaining = count * 2;
            while (remaining > 0) {
                int n = remaining < 64 ? remaining : 64;
                memcpy(bytes, p, n);
                SPI.transfer(bytes, n);
                p += n;
                remaining -= n;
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

        /**
         * @brief Send a command with a first and a last position, each as 16 bits, high byte first
         */
        void _range(uint8_t command, uint16_t first, uint16_t last) {
            uint8_t bytes[4] = { (uint8_t)(first >> 8), (uint8_t)first, (uint8_t)(last >> 8), (uint8_t)last };
            _command(command);
            SPI.transfer(bytes, 4);
        }
    };

} // namespace craft

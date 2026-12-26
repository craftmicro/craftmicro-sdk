#pragma once

/**
 * Craft Micro display adapter for a GC9A01 display (240x240, usually round)
 * connected by SPI. It needs no display library: it uses only the SPI library
 * of the Arduino framework, or on an ESP32 with DMA the SPI driver that is part
 * of the framework there.
 *
 * The default pins are those of the Waveshare ESP32-S3-LCD-1.28 and
 * ESP32-S3-LCD-1.28-B boards. On an ESP32 the SPI bus uses the mosi and sclk
 * pins given to the constructor. On other boards the bus uses the default pins
 * of the board's SPI library, and those two arguments are ignored.
 *
 * The default SPI clock is 80 MHz. Pass a lower frequency if the picture has
 * noise or shifted lines, for example with a display on long wires.
 *
 * On an ESP32 the adapter sends with DMA by default: the transfer of a block of
 * pixels continues while Craft Micro composes the next block. For this it sets
 * Display::doubleBuffer, which uses a second transfer buffer
 * (Display::bufferPixels * 2 bytes more memory), and it uses the SPI driver of
 * the ESP32 framework on the bus SPI2_HOST, not the SPI object of the Arduino
 * framework. A sketch must then not use that bus for something else through
 * SPI.
 *
 * Pass false as the last constructor argument to send without DMA, through the
 * SPI object and with one buffer. Which is faster depends on what the sketch
 * redraws. Measured on a Waveshare ESP32-S3-LCD-1.28-B at 80 MHz:
 *   - Every pixel redrawn: 29.8 ms with DMA, 43.1 ms without.
 *   - Frames that change 5 small areas: 10.1 ms with DMA, 9.6 ms without,
 *     because the SPI driver of the ESP32 framework takes longer for each of
 *     the short transfers that set the area.
 *
 * Tested on:
 *   - Waveshare ESP32-S3-LCD-1.28-B
 */

#include <CraftMicro.h>
#include <string.h>
#include <SPI.h>
#if defined(ESP32)
#include <driver/spi_master.h>
#endif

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
         * @param dma           ESP32 only: send with DMA, using two transfer buffers and the SPI
         *                      driver of the ESP32 framework. false: send through the SPI object
         */
        GC9A01Display(int rotation = 0, int pixelScale = 1,
            uint8_t cs = 9, uint8_t dc = 8, uint8_t rst = 12,
            uint8_t mosi = 11, uint8_t sclk = 10, uint8_t backlight = 40,
            uint32_t frequency = 80000000, bool dma = true)
            : _cs(cs), _dc(dc) {
            pinMode(_cs, OUTPUT);
            digitalWrite(_cs, HIGH);
            pinMode(_dc, OUTPUT);
            digitalWrite(_dc, HIGH);
            _busBegin(mosi, sclk, frequency, dma);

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
            _begin();
            const uint8_t* p = initCommands;
            const uint8_t* end = initCommands + sizeof(initCommands);
            while (p < end) {
                uint8_t command = *p++;
                uint8_t count = *p++;
                _command(command);
                while (count--) _byte(*p++);
            }

            // Memory access control: scan direction for the rotation, and BGR colour order
            static const uint8_t madctl[4] = { 0x08, 0x68, 0xC8, 0xA8 };
            _command(0x36);
            _byte(madctl[rotation & 3]);

            // Sleep out, then wait as the datasheet requires
            _command(0x11);
            _end();
            delay(120);

            this->pixelScale = pixelScale;
            pixelFormat = PixelFormat::RGB565;
            width = 240;
            height = 240;
            // The display expects the high byte of each pixel first. With this
            // set, the stage stores the pixels that way, so they are sent as they are
            swapBytes = true;
            // With DMA the transfer continues after drawPixels565 returns, so the
            // stage must fill another buffer meanwhile
            doubleBuffer = _dma;

            // Fill the display with black before it is switched on, because its
            // memory holds random data after power-up
            ClipRect all;
            all.setPosAndSize(0, 0, width, height);
            uint16_t black[60] = { 0 };
            drawBegin(&all);
            for (int i = 0; i < width * height; i += 60) drawPixels565(black, 60);
            drawEnd();

            // Display on
            _begin();
            _command(0x29);
            _end();
            delay(20);

            if (backlight != 255) {
                pinMode(backlight, OUTPUT);
                digitalWrite(backlight, HIGH);
            }
        }
        void drawBegin(ClipRect* rect) override {
            _begin();
#if defined(ESP32)
            _areaBytes = (int32_t)rect->width * rect->height * 2;
#endif
            // Column address set, row address set
            _range(0x2A, rect->x, rect->x + rect->width - 1);
            _range(0x2B, rect->y, rect->y + rect->height - 1);
            // Memory write: the pixel data follows
            _command(0x2C);
        }
        void drawPixels565(const uint16_t* data, int count) override {
            const uint8_t* p = (const uint8_t*)data;
            int remaining = count * 2;
#if defined(ESP32)
            if (!_dma) {
                SPI.writeBytes(p, remaining);
                return;
            }
            // The previous block must be sent before the next one starts
            _wait();
            // A block larger than the bus accepts in one transfer is sent in parts
            while (remaining > MAX_TRANSFER) {
                _send(p, MAX_TRANSFER);
                p += MAX_TRANSFER;
                remaining -= MAX_TRANSFER;
            }
            // The last block of an area is not sent with DMA: drawEnd waits for it
            // anyway, so nothing is composed while it is sent, and starting a DMA
            // transfer costs an interrupt and a switch between tasks. Measured on
            // an ESP32-WROVER-B at 40 MHz with frames that change 5 small areas:
            // 0.6 to 0.7 ms per frame. An area that fits in one block, which is
            // usual for small changes, is therefore sent without DMA (measured
            // with this code in ILI9341_SPI_display.h)
            _areaBytes -= count * 2;
            if (_areaBytes > 0) {
                // Start the transfer and return. The stage composes the next block
                // into the other transfer buffer while this one is sent
                _transfer = {};
                _transfer.length = (size_t)remaining * 8;
                _transfer.tx_buffer = p;
                _pending = (spi_device_polling_start(_spi, &_transfer, portMAX_DELAY) == ESP_OK);
            }
            else {
                _send(p, remaining);
            }
#else
            // SPI.transfer stores the received bytes in the buffer it sends from,
            // so send from a copy
            uint8_t bytes[64];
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
            _end();
        }

    private:
        uint8_t _cs;
        uint8_t _dc;
        // Send with DMA, through the SPI driver of the ESP32 framework. Always
        // false on other boards
        bool _dma = false;
        SPISettings _settings;

#if defined(ESP32)
        // The largest number of bytes in one transfer
        static const int MAX_TRANSFER = 32768;

        spi_device_handle_t _spi = nullptr;
        // A transfer that was started with DMA and has not been waited for. It is
        // started with spi_device_polling_start, which returns while the bytes
        // are sent and uses no interrupt. spi_device_queue_trans was 0.6 to 0.7 ms
        // slower for a full redraw of 240x240 (ESP32-S3 at 80 MHz), because it
        // passes each transfer through a queue and an interrupt
        spi_transaction_t _transfer;
        bool _pending = false;
        // Bytes of the area given to drawBegin that are not sent yet
        int32_t _areaBytes = 0;

        /**
         * @brief Wait until a transfer that was started with DMA has ended
         */
        void _wait() {
            if (!_pending) return;
            spi_device_polling_end(_spi, portMAX_DELAY);
            _pending = false;
        }

        /**
         * @brief Send bytes through the SPI driver of the ESP32 framework and wait until they are sent
         */
        void _send(const uint8_t* bytes, int count) {
            _wait();
            spi_transaction_t t = {};
            t.length = (size_t)count * 8;
            t.tx_buffer = bytes;
            spi_device_polling_transmit(_spi, &t);
        }
#endif

        /**
         * @brief Start the SPI bus
         */
        void _busBegin(uint8_t mosi, uint8_t sclk, uint32_t frequency, bool dma) {
            _settings = SPISettings(frequency, MSBFIRST, SPI_MODE0);
#if defined(ESP32)
            _dma = dma;
            if (!_dma) {
                SPI.begin(sclk, -1, mosi, -1);
                return;
            }
            spi_bus_config_t bus = {};
            bus.mosi_io_num = mosi;
            bus.miso_io_num = -1;
            bus.sclk_io_num = sclk;
            bus.quadwp_io_num = -1;
            bus.quadhd_io_num = -1;
            bus.max_transfer_sz = MAX_TRANSFER;
            spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO);

            spi_device_interface_config_t device = {};
            device.mode = 0;
            device.clock_speed_hz = (int)frequency;
            // The adapter switches the chip select pin itself, because the pin must
            // stay low from the memory write command to the last block of pixels
            device.spics_io_num = -1;
            device.queue_size = 1;
            // The adapter only sends
            device.flags = SPI_DEVICE_HALFDUPLEX;
            spi_bus_add_device(SPI2_HOST, &device, &_spi);
#else
            // The bus uses the default pins of the board's SPI library
            (void)mosi;
            (void)sclk;
            (void)dma;
            SPI.begin();
#endif
        }

        /**
         * @brief Begin a series of commands or pixels: take the bus and select the display
         */
        void _begin() {
            if (!_dma) SPI.beginTransaction(_settings);
#if defined(ESP32)
            // The driver then does not take and release the bus for every transfer
            if (_dma) spi_device_acquire_bus(_spi, portMAX_DELAY);
#endif
            digitalWrite(_cs, LOW);
        }

        /**
         * @brief End the series: wait for the last transfer, deselect the display and release the bus
         */
        void _end() {
#if defined(ESP32)
            _wait();
#endif
            digitalWrite(_cs, HIGH);
#if defined(ESP32)
            if (_dma) spi_device_release_bus(_spi);
#endif
            if (!_dma) SPI.endTransaction();
        }

        /**
         * @brief Send up to 4 bytes
         */
        void _sendShort(const uint8_t* bytes, int count) {
#if defined(ESP32)
            if (_dma) {
                // The bytes are copied into the transfer itself
                _wait();
                spi_transaction_t t = {};
                t.flags = SPI_TRANS_USE_TXDATA;
                t.length = (size_t)count * 8;
                for (int i = 0; i < count; i++) t.tx_data[i] = bytes[i];
                spi_device_polling_transmit(_spi, &t);
                return;
            }
#endif
            for (int i = 0; i < count; i++) SPI.transfer(bytes[i]);
        }

        /**
         * @brief Send one data byte
         */
        void _byte(uint8_t value) {
            _sendShort(&value, 1);
        }

        /**
         * @brief Send a command byte. The data/command pin is low only for this byte
         */
        void _command(uint8_t command) {
            digitalWrite(_dc, LOW);
            _sendShort(&command, 1);
            digitalWrite(_dc, HIGH);
        }

        /**
         * @brief Send a command with a first and a last position, each as 16 bits, high byte first
         */
        void _range(uint8_t command, uint16_t first, uint16_t last) {
            uint8_t bytes[4] = { (uint8_t)(first >> 8), (uint8_t)first, (uint8_t)(last >> 8), (uint8_t)last };
            _command(command);
            _sendShort(bytes, 4);
        }
    };

} // namespace craft

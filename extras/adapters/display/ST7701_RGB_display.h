#pragma once

/**
 * Craft Micro display adapter for an ST7701S display on a 16-bit RGB interface,
 * driven by an ESP32-S3. It needs no display library: it uses the LCD driver
 * that is part of the ESP32 Arduino framework (esp_lcd).
 *
 * An ST7701S on an RGB interface has no memory for the picture. The ESP32-S3
 * holds a framebuffer of the whole display (width * height * 2 bytes, in
 * PSRAM) and its LCD hardware sends that framebuffer to the display
 * continuously, without code running for it. Craft Micro composes straight
 * into the framebuffer, so this adapter has no drawPixels565: it sets
 * Display::framebuffer.
 *
 * The ST7701S also has a 3-wire SPI connection (chip select, clock, data; 9
 * bits per byte), which is used once, to send the start-up commands. The
 * adapter sends them by switching the pins itself, because the clock and data
 * pins are often also two of the RGB data pins.
 *
 * All pins, the timing of the RGB signals and the start-up commands are in an
 * ST7701RGBConfig. Its default values are those of the ZX2D10GE01R-V4848 (round
 * 480x480 display with a rotary encoder). Another board with an ST7701S needs
 * its own pins, and usually its own start-up commands, because these set
 * voltages and timing that belong to the glass of the panel.
 *
 * Limits:
 *   - ESP32-S3 with PSRAM only (build with -DBOARD_HAS_PSRAM and the memory
 *     type of the board, for example board_build.arduino.memory_type = qio_opi
 *     in PlatformIO), and version 3 or newer of the ESP32 Arduino framework.
 *   - No rotation: the framebuffer is sent as it is.
 *   - The backlight pin is only set high.
 *
 * Tested on:
 *   - ZX2D10GE01R-V4848 (ESP32-S3R8)
 */

#include <CraftMicro.h>
#include <string.h>

#if !defined(CONFIG_IDF_TARGET_ESP32S3)
#error "ST7701_RGB_display.h needs an ESP32-S3"
#endif
#if !defined(ESP_ARDUINO_VERSION_MAJOR) || (ESP_ARDUINO_VERSION_MAJOR < 3)
#error "ST7701_RGB_display.h needs version 3 or newer of the ESP32 Arduino framework"
#endif

#include <esp_lcd_panel_ops.h>
#include <esp_lcd_panel_rgb.h>
#include <rom/cache.h>

namespace craft {

    /**
     * @brief Start-up commands of the ST7701S on the ZX2D10GE01R-V4848
     *
     * Each entry is a command byte, the number of data bytes, then the data
     * bytes. The adapter sends "sleep out" and "display on" after these. Most
     * commands set voltages, gamma and gate timing for the glass of this panel;
     * the values are those of the panel manufacturer's code.
     */
    static const uint8_t ST7701_ZX2D10GE01R_INIT[] = {
        0xFF, 5, 0x77, 0x01, 0x00, 0x00, 0x10,     // Select command page 0 of the second set
        0xC0, 2, 0x3B, 0x00,                        // Number of lines: 480
        0xC1, 2, 0x0B, 0x02,                        // Vertical porches
        0xC2, 2, 0x07, 0x02,                        // Inversion and line time
        0xCC, 1, 0x10,
        0xCD, 1, 0x08,
        0xB0, 16, 0x00, 0x11, 0x16, 0x0E, 0x11, 0x06, 0x05, 0x09, 0x08, 0x21, 0x06, 0x13, 0x10, 0x29, 0x31, 0x18, // Gamma, positive
        0xB1, 16, 0x00, 0x11, 0x16, 0x0E, 0x11, 0x07, 0x05, 0x09, 0x09, 0x21, 0x05, 0x13, 0x11, 0x2A, 0x31, 0x18, // Gamma, negative
        0xFF, 5, 0x77, 0x01, 0x00, 0x00, 0x11,     // Select command page 1 of the second set
        0xB0, 1, 0x6D,                              // Voltages
        0xB1, 1, 0x37,
        0xB2, 1, 0x81,
        0xB3, 1, 0x80,
        0xB5, 1, 0x43,
        0xB7, 1, 0x85,
        0xB8, 1, 0x20,
        0xC1, 1, 0x78,
        0xC2, 1, 0x78,
        0xD0, 1, 0x88,
        0xE0, 3, 0x00, 0x00, 0x02,                  // Gate signals
        0xE1, 11, 0x03, 0xA0, 0x00, 0x00, 0x04, 0xA0, 0x00, 0x00, 0x00, 0x20, 0x20,
        0xE2, 13, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0xE3, 4, 0x00, 0x00, 0x11, 0x00,
        0xE4, 2, 0x22, 0x00,
        0xE5, 16, 0x05, 0xEC, 0xA0, 0xA0, 0x07, 0xEE, 0xA0, 0xA0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0xE6, 4, 0x00, 0x00, 0x11, 0x00,
        0xE7, 2, 0x22, 0x00,
        0xE8, 16, 0x06, 0xED, 0xA0, 0xA0, 0x08, 0xEF, 0xA0, 0xA0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0xEB, 7, 0x00, 0x00, 0x40, 0x40, 0x00, 0x00, 0x00,
        0xED, 16, 0xFF, 0xFF, 0xFF, 0xBA, 0x0A, 0xBF, 0x45, 0xFF, 0xFF, 0x54, 0xFB, 0xA0, 0xAB, 0xFF, 0xFF, 0xFF,
        0xEF, 6, 0x10, 0x0D, 0x04, 0x08, 0x3F, 0x1F,
        0xFF, 5, 0x77, 0x01, 0x00, 0x00, 0x13,     // Select command page 3 of the second set
        0xEF, 1, 0x08,
        0xFF, 5, 0x77, 0x01, 0x00, 0x00, 0x00,     // Back to the normal commands
        0x36, 1, 0x00,                              // Scan direction, RGB colour order
        0x3A, 1, 0x66,                              // Pixel format of the RGB interface
    };

    /**
     * @brief The pins, signal timing and start-up commands of an ST7701S on an RGB interface
     *
     * The default values are those of the ZX2D10GE01R-V4848.
     */
    struct ST7701RGBConfig {
        /** Width of the display in pixels */
        uint16_t width = 480;
        /** Height of the display in pixels */
        uint16_t height = 480;

        /** Chip select pin of the 3-wire SPI connection */
        int8_t cs = 21;
        /** Clock pin of the 3-wire SPI connection (may also be an RGB data pin) */
        int8_t sclk = 47;
        /** Data pin of the 3-wire SPI connection (may also be an RGB data pin) */
        int8_t mosi = 41;
        /** Reset pin (-1 if not connected) */
        int8_t rst = -1;
        /** Backlight pin, which is set high (-1 if not connected) */
        int8_t backlight = 38;

        /** Data enable pin of the RGB interface */
        int8_t de = 39;
        /** Vertical sync pin */
        int8_t vsync = 48;
        /** Horizontal sync pin */
        int8_t hsync = 40;
        /** Pixel clock pin */
        int8_t pclk = 45;
        /** The 16 data pins, from the lowest bit of a pixel: blue 0 to 4, green 0 to 5, red 0 to 4 */
        int8_t data[16] = {
            47, 41, 0, 42, 14,          // Blue
            8, 13, 18, 12, 11, 17,      // Green
            10, 16, 9, 15, 46,          // Red
        };

        /**
         * Pixel clock frequency in Hz. The display is refreshed
         * pclkHz / ((width + horizontal porches and pulse) * (height + vertical porches and pulse))
         * times per second: 46 times with the default values. The pixels are
         * read from PSRAM at this rate, so a higher frequency leaves less of the
         * PSRAM's speed for composing.
         */
        uint32_t pclkHz = 12000000;
        /** Horizontal sync: pulse width, back porch and front porch, in pixel clocks */
        uint16_t hsyncPulse = 10, hsyncBack = 10, hsyncFront = 10;
        /** Vertical sync: pulse width, back porch and front porch, in lines */
        uint16_t vsyncPulse = 2, vsyncBack = 12, vsyncFront = 14;
        /** The sync signals are low between pulses (false: high between pulses) */
        bool hsyncIdleLow = false, vsyncIdleLow = false;
        /** The display reads the data on the falling edge of the pixel clock */
        bool pclkActiveNeg = false;

        /** Start-up commands: command, number of data bytes, data bytes, repeated */
        const uint8_t* initCommands = ST7701_ZX2D10GE01R_INIT;
        /** Size of initCommands in bytes */
        uint16_t initSize = sizeof(ST7701_ZX2D10GE01R_INIT);
    };

    /**
     * @brief An ST7701S display on a 16-bit RGB interface of an ESP32-S3, driven without a display library
     */
    class ST7701RGBDisplay : public Display {
    public:
        /**
         * @brief Construct a new ST7701RGBDisplay object
         *
         * @param pixelScale    The amount to scale pixels by (1 = no scaling, 2 = double size, etc.)
         * @param config        Pins, timing and start-up commands. The default is the ZX2D10GE01R-V4848
         */
        ST7701RGBDisplay(int pixelScale = 1, const ST7701RGBConfig& config = ST7701RGBConfig()) {
            const ST7701RGBConfig& c = config;
            _cs = c.cs;
            _sclk = c.sclk;
            _mosi = c.mosi;

            // Keep the backlight off until the picture is black
            if (c.backlight >= 0) {
                pinMode(c.backlight, OUTPUT);
                digitalWrite(c.backlight, LOW);
            }

            pinMode(_cs, OUTPUT);
            digitalWrite(_cs, HIGH);
            pinMode(_sclk, OUTPUT);
            digitalWrite(_sclk, LOW);
            pinMode(_mosi, OUTPUT);
            digitalWrite(_mosi, LOW);

            // Hardware reset
            if (c.rst >= 0) {
                pinMode(c.rst, OUTPUT);
                digitalWrite(c.rst, HIGH);
                delay(10);
                digitalWrite(c.rst, LOW);
                delay(10);
                digitalWrite(c.rst, HIGH);
                delay(120);
            }

            // Send the start-up commands
            digitalWrite(_cs, LOW);
            const uint8_t* p = c.initCommands;
            const uint8_t* end = p + c.initSize;
            while (p < end) {
                uint8_t command = *p++;
                uint8_t count = *p++;
                _write9(false, command);
                while (count--) _write9(true, *p++);
            }
            // Sleep out, then wait as the datasheet requires
            _write9(false, 0x11);
            digitalWrite(_cs, HIGH);
            delay(120);
            // Display on
            digitalWrite(_cs, LOW);
            _write9(false, 0x29);
            digitalWrite(_cs, HIGH);

            // Start the RGB interface. From here the LCD hardware of the ESP32-S3
            // owns the data pins, including the two that sent the commands
            esp_lcd_rgb_panel_config_t panel = {};
            panel.clk_src = LCD_CLK_SRC_DEFAULT;
            panel.timings.pclk_hz = c.pclkHz;
            panel.timings.h_res = c.width;
            panel.timings.v_res = c.height;
            panel.timings.hsync_pulse_width = c.hsyncPulse;
            panel.timings.hsync_back_porch = c.hsyncBack;
            panel.timings.hsync_front_porch = c.hsyncFront;
            panel.timings.vsync_pulse_width = c.vsyncPulse;
            panel.timings.vsync_back_porch = c.vsyncBack;
            panel.timings.vsync_front_porch = c.vsyncFront;
            panel.timings.flags.hsync_idle_low = c.hsyncIdleLow;
            panel.timings.flags.vsync_idle_low = c.vsyncIdleLow;
            panel.timings.flags.pclk_active_neg = c.pclkActiveNeg;
            panel.data_width = 16;
#if ESP_ARDUINO_VERSION_MAJOR >= 4
            // Version 4 of the framework names the pixel format and the size of
            // one read from the framebuffer
            panel.in_color_format = LCD_COLOR_FMT_RGB565;
            panel.dma_burst_size = 64;
#else
            panel.bits_per_pixel = 16;
            panel.sram_trans_align = 8;
            panel.psram_trans_align = 64;
#endif
            panel.num_fbs = 1;
            panel.hsync_gpio_num = (gpio_num_t)c.hsync;
            panel.vsync_gpio_num = (gpio_num_t)c.vsync;
            panel.de_gpio_num = (gpio_num_t)c.de;
            panel.pclk_gpio_num = (gpio_num_t)c.pclk;
            panel.disp_gpio_num = (gpio_num_t)-1;
            for (int i = 0; i < 16; i++) panel.data_gpio_nums[i] = (gpio_num_t)c.data[i];
            panel.flags.fb_in_psram = true;

            esp_lcd_panel_handle_t handle = nullptr;
            void* fb = nullptr;
            if ((esp_lcd_new_rgb_panel(&panel, &handle) == ESP_OK)
                && (esp_lcd_panel_reset(handle) == ESP_OK)
                && (esp_lcd_panel_init(handle) == ESP_OK)) {
                esp_lcd_rgb_panel_get_frame_buffer(handle, 1, &fb);
            }

            this->pixelScale = pixelScale;
            pixelFormat = PixelFormat::RGB565;
            width = c.width;
            height = c.height;
            framebuffer = fb;

            // Start with a black picture
            if (fb) {
                memset(fb, 0, (size_t)width * height * 2);
                Cache_WriteBack_Addr((uint32_t)fb, (uint32_t)width * height * 2);
            }

            if (c.backlight >= 0) digitalWrite(c.backlight, HIGH);
        }
        void drawBegin(ClipRect* rect) override {
            _y = rect->y;
            _h = rect->height;
        }
        void drawEnd() override {
            // The processor writes to PSRAM through a cache, and the LCD hardware
            // reads the PSRAM itself, not the cache. Write the cached rows of this
            // area to the PSRAM now, or some of them reach the display much later
            if (!framebuffer || (_h <= 0)) return;
            Cache_WriteBack_Addr((uint32_t)framebuffer + (uint32_t)_y * width * 2, (uint32_t)_h * width * 2);
        }

    private:
        int8_t _cs = -1;
        int8_t _sclk = -1;
        int8_t _mosi = -1;
        int _y = 0;
        int _h = 0;

        /**
         * @brief Send 9 bits to the ST7701S: one bit that says command (0) or data (1), then the byte, high bit first
         */
        void _write9(bool isData, uint8_t value) {
            uint16_t bits = (isData ? 0x100 : 0) | value;
            for (int i = 8; i >= 0; i--) {
                digitalWrite(_mosi, (bits >> i) & 1);
                // The display reads the data pin when the clock rises
                digitalWrite(_sclk, HIGH);
                digitalWrite(_sclk, LOW);
            }
        }
    };

} // namespace craft

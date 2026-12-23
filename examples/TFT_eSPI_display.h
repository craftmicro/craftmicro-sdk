#pragma once

#include <TFT_eSPI.h>

/**
 * @brief Create an interface to the display using TFT_eSPI
 *
 * Make sure you follow the instructions for TFT_eSPI to set up your display
 */
class TFTDisplay : public craft::Display {
public:
    TFT_eSPI tft = TFT_eSPI();

    /**
     * @brief Construct a new TFTDisplay object
     *
     * @param rotation      Display rotation
     * @param pixelScale    The amount to scale pixels by (1 = no scaling, 2 = double size, etc.)
     */
    TFTDisplay(int rotation = 0, int pixelScale = 1) {
        tft.init();
        tft.setRotation(rotation);
        tft.fillScreen(TFT_BLACK);
        // pushPixels sends the bytes of each pixel in memory order unless this is set
        tft.setSwapBytes(true);

        this->pixelScale = pixelScale;
        pixelFormat = craft::PixelFormat::RGB565;
        width = tft.width();
        height = tft.height();
    }
    void drawBegin(craft::ClipRect* rect) override {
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


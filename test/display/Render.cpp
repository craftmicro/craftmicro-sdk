#include "catch.hpp"
#include <vector>
#include "display/App.h"
#include "display/Box.h"
#include "display/Pixel.h"

using namespace craft;

namespace {
    class TestDisplay : public Display {
    public:
        std::vector<uint8_t> pixels;
        TestDisplay(int w, int h, int scale, bool useFramebuffer) {
            pixelFormat = PixelFormat::RGB888;
            width = w;
            height = h;
            pixelScale = scale;
            if (useFramebuffer) {
                pixels.resize(w * h * 3);
                framebuffer = pixels.data();
            }
        }
        void draw888(uint32_t color) override {
            pixels.push_back(red(color));
            pixels.push_back(green(color));
            pixels.push_back(blue(color));
        }
    };

    std::vector<uint8_t> solid(int count, uint8_t r, uint8_t g, uint8_t b) {
        std::vector<uint8_t> out;
        while (count--) out.insert(out.end(), { r, g, b });
        return out;
    }
}

TEST_CASE("Pixel stack") {
    SECTION("Keeps existing pixels when it grows") {
        // Solid pixel at the bottom, under enough transparent ones to need more capacity
        PixelStack stack;
        for (int i = 0; i < 40; i++) REQUIRE_FALSE(stack.push(0x00ff00, 0.0f));
        REQUIRE(stack.push(0x123456, 1.0f));
        REQUIRE((stack.flatten(0) & 0xffffff) == 0x123456);

        // Visible top pixel, pushed before the stack grows
        PixelStack stack2;
        stack2.push(0xffffff, 0.99f);
        for (int i = 0; i < 40; i++) stack2.push(0x000000, 0.0f);
        REQUIRE(red(stack2.flatten(0)) > 200);
    }
}

TEST_CASE("RGB888 display") {
    for (bool useFramebuffer : { true, false }) {
        for (int scale : { 1, 2, 3 }) {
            CAPTURE(useFramebuffer, scale);
            TestDisplay display(12, 6, scale, useFramebuffer);
            App app(&display);
            app.stage->backgroundColor(0x102030);
            app.update();
            REQUIRE(display.pixels == solid(12 * 6, 0x10, 0x20, 0x30));
        }
    }
}

TEST_CASE("App without a display") {
    App app;
    REQUIRE(app.display == nullptr);
    REQUIRE(app.stage != nullptr);
    app.update();
    app.update();
}

TEST_CASE("Repeated rendering") {
    // Uses pooled objects over many frames, including objects that are removed
    TestDisplay display(12, 6, 1, true);
    App app(&display);
    app.stage->backgroundColor(0x000000);
    for (int frame = 0; frame < 20; frame++) {
        Box* below = Box::Create(0, 0, 12, 6);
        below->color = 0xff0000;
        Box* above = Box::Create(0, 0, 12, 6);
        above->color = 0x0000ff;
        app.stage->addChild(below);
        app.stage->addChild(above);
        app.update();
        REQUIRE(display.pixels == solid(12 * 6, 0x00, 0x00, 0xff));
        app.stage->removeChild(above);
        app.stage->removeChild(below);
        above->recycle();
        below->recycle();
    }
}

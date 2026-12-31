#include "catch.hpp"
#include <vector>
#include "core/App.h"
#include "display/Box.h"
#include "display/filters/BumpFilter.h"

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

namespace {
    // Records each block it is given, and checks that the block of the previous
    // call was not changed before this call
    class BlockDisplay : public Display {
    public:
        std::vector<const uint16_t*> blocks;
        std::vector<uint16_t> all;
        std::vector<uint16_t> previousCopy;
        const uint16_t* previous = nullptr;
        bool previousUnchanged = true;
        BlockDisplay(int w, int h, bool twoBuffers, bool swap, int scale = 1) {
            pixelFormat = PixelFormat::RGB565;
            width = w;
            height = h;
            pixelScale = scale;
            bufferPixels = w * 2;
            doubleBuffer = twoBuffers;
            swapBytes = swap;
        }
        void drawPixels565(const uint16_t* data, int count) override {
            if (previous) {
                for (size_t i = 0; i < previousCopy.size(); i++) {
                    if (previous[i] != previousCopy[i]) previousUnchanged = false;
                }
            }
            blocks.push_back(data);
            all.insert(all.end(), data, data + count);
            previous = data;
            previousCopy.assign(data, data + count);
        }
    };

    // Draws a different color on each pair of lines
    void addStripes(App& app, int w, int h) {
        const color888 colors[] = { 0xff0000, 0x00ff00, 0x0000ff, 0xffff00 };
        for (int i = 0; i < h / 2; i++) {
            Box* box = Box::Create(0, i * 2, w, 2);
            box->color = colors[i % 4];
            app.stage->addChild(box);
        }
    }
}

TEST_CASE("Two transfer buffers") {
    for (bool twoBuffers : { false, true }) {
        CAPTURE(twoBuffers);
        BlockDisplay display(8, 8, twoBuffers, false);
        App app(&display);
        addStripes(app, 8, 8);
        app.update();

        // 8 lines, 2 lines per block
        REQUIRE(display.blocks.size() == 4);
        REQUIRE(display.all.size() == 64);
        REQUIRE(display.all[0] == 0xF800);
        REQUIRE(display.all[16] == 0x07E0);
        REQUIRE(display.all[32] == 0x001F);
        REQUIRE(display.all[48] == 0xFFE0);
        if (twoBuffers) {
            // The blocks alternate, and a block is not written during the next call
            REQUIRE(display.blocks[0] != display.blocks[1]);
            REQUIRE(display.blocks[0] == display.blocks[2]);
            REQUIRE(display.blocks[1] == display.blocks[3]);
            REQUIRE(display.previousUnchanged);
        }
        else {
            REQUIRE(display.blocks[0] == display.blocks[1]);
            REQUIRE_FALSE(display.previousUnchanged);
        }
    }
}

TEST_CASE("RGB565 pixels with the high byte first") {
    BlockDisplay display(8, 8, false, true);
    App app(&display);
    addStripes(app, 8, 8);
    app.update();
    REQUIRE(display.all[0] == 0x00F8);
    REQUIRE(display.all[16] == 0xE007);
    REQUIRE(display.all[32] == 0x1F00);
    REQUIRE(display.all[48] == 0xE0FF);
}

namespace {
    // An RGB565 display with a framebuffer
    class Framebuffer565Display : public Display {
    public:
        std::vector<uint16_t> pixels;
        Framebuffer565Display(int w, int h, int scale, bool swap) {
            pixelFormat = PixelFormat::RGB565;
            width = w;
            height = h;
            pixelScale = scale;
            swapBytes = swap;
            pixels.resize(w * h);
            framebuffer = pixels.data();
        }
    };
}

TEST_CASE("RGB565 display with a pixel scale") {
    // A stage of 5 x 2 pixels (an odd width, so the last pixel of a line is
    // converted alone) with a different color in every pixel
    const int W = 5, H = 2;
    for (int scale : { 2, 3, 4, 5 }) {
        for (bool swap : { false, true }) {
            for (bool useFramebuffer : { false, true }) {
                CAPTURE(scale, swap, useFramebuffer);
                BlockDisplay blocks(W * scale, H * scale, false, swap, scale);
                Framebuffer565Display framed(W * scale, H * scale, scale, swap);
                Display* display = useFramebuffer ? (Display*)&framed : (Display*)&blocks;
                App app(display);
                color888 colors[W * H];
                for (int i = 0; i < W * H; i++) {
                    colors[i] = 0x123457u * (i + 3) & 0xffffff;
                    Box* box = Box::Create(i % W, i / W, 1, 1);
                    box->color = colors[i];
                    app.stage->addChild(box);
                }
                app.update();
                const std::vector<uint16_t>& pixels = useFramebuffer ? framed.pixels : blocks.all;
                REQUIRE((int)pixels.size() == W * scale * H * scale);
                bool same = true;
                for (int y = 0; y < H * scale; y++) {
                    for (int x = 0; x < W * scale; x++) {
                        color8888 c = 0xff000000 | colors[(y / scale) * W + (x / scale)];
                        uint16_t expected = swap ? to565Swapped(c) : to565(c);
                        same = same && (pixels[y * W * scale + x] == expected);
                    }
                }
                REQUIRE(same);
            }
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

namespace {
    // Display with no framebuffer. Stores what is sent, and counts the areas that are updated
    class WindowDisplay : public Display {
    public:
        int w, h;
        std::vector<uint8_t> pixels;
        std::vector<ClipRect> windows;
        int cursor = 0;
        WindowDisplay(int w, int h, int buffer) : w(w), h(h) {
            pixelFormat = PixelFormat::RGB888;
            width = w;
            height = h;
            bufferPixels = buffer;
            pixels.resize(w * h * 3);
        }
        void drawBegin(ClipRect* area) override {
            windows.push_back(*area);
            cursor = 0;
        }
        void drawPixels888(const uint8_t* data, int count) override {
            ClipRect& a = windows.back();
            while (count--) {
                int x = a.x + cursor % a.width;
                int y = a.y + cursor / a.width;
                for (int i = 0; i < 3; i++) pixels[(y * w + x) * 3 + i] = *data++;
                cursor++;
            }
        }
        bool is(int x, int y, uint32_t color) {
            uint8_t* p = &pixels[(y * w + x) * 3];
            return (to8888(p[0], p[1], p[2]) & 0xffffff) == color;
        }
    };
}

TEST_CASE("Hidden object is erased") {
    TestDisplay display(12, 6, 1, true);
    App app(&display);
    app.stage->backgroundColor(0x000000);
    Box* box = Box::Create(2, 1, 4, 3);
    box->color = 0xff0000;
    app.stage->addChild(box);
    app.update();
    REQUIRE(display.pixels[(1 * 12 + 2) * 3] == 0xff);
    box->visible(false);
    app.update();
    REQUIRE(display.pixels == solid(12 * 6, 0, 0, 0));
    app.update();
    REQUIRE(display.pixels == solid(12 * 6, 0, 0, 0));
    box->visible(true);
    app.update();
    REQUIRE(display.pixels[(1 * 12 + 2) * 3] == 0xff);
}

TEST_CASE("Separate dirty areas") {
    for (int buffer : { 1, 64, 100000 }) {
        CAPTURE(buffer);
        WindowDisplay display(100, 80, buffer);
        App app(&display);
        app.stage->backgroundColor(0x000000);
        Box* a = Box::Create(2, 2, 4, 4);
        a->color = 0xff0000;
        Box* b = Box::Create(90, 70, 4, 4);
        b->color = 0x00ff00;
        app.stage->addChild(a);
        app.stage->addChild(b);
        app.update();
        REQUIRE(display.windows.size() == 1);

        // Nothing changed: nothing is sent
        display.windows.clear();
        app.update();
        REQUIRE(display.windows.empty());

        // Two objects far apart move by one pixel: two small areas are sent, not the area that contains both
        a->x(3);
        b->x(91);
        app.update();
        REQUIRE(display.windows.size() == 2);
        int sent = 0;
        for (ClipRect& w : display.windows) sent += w.width * w.height;
        REQUIRE(sent == 2 * 5 * 4);
        REQUIRE(display.is(2, 2, 0x000000));
        REQUIRE(display.is(3, 2, 0xff0000));
        REQUIRE(display.is(6, 5, 0xff0000));
        REQUIRE(display.is(90, 70, 0x000000));
        REQUIRE(display.is(94, 73, 0x00ff00));

        app.stage->removeChild(a);
        app.stage->removeChild(b);
        a->recycle();
        b->recycle();
    }
}

TEST_CASE("Half-transparent object over opaque object") {
    TestDisplay display(4, 1, 1, true);
    App app(&display);
    app.stage->backgroundColor(0x000000);
    Box* below = Box::Create(0, 0, 4, 1);
    below->color = 0xffffff;
    Box* above = Box::Create(1, 0, 2, 1);
    above->color = 0x000000;
    above->alpha(0.5);
    app.stage->addChild(below);
    app.stage->addChild(above);
    app.update();
    REQUIRE(display.pixels[0] == 0xff);
    REQUIRE(display.pixels[3] >= 0x7e);
    REQUIRE(display.pixels[3] <= 0x81);
    REQUIRE(display.pixels[9] == 0xff);
}

TEST_CASE("Bump filter when part of the object is redrawn") {
    // Normal map of 8 x 4 pixels in RGB888. The horizontal slope (red) is different in every column
    std::vector<uint8_t> data;
    for (int y = 0; y < 4; y++) {
        for (int x = 0; x < 8; x++) data.insert(data.end(), { uint8_t(x * 36), 0x7f, 0xff });
    }
    PixmapData normals = {
        (uint32_t(CRAFTMICRO_PIXMAP_MAGIC) << 8) | CRAFTMICRO_PIXMAP_VERSION, uint32_t(PixelFormat::RGB888), 0,
        8, 4, 8, 4, nullptr, data.data()
    };

    TestDisplay display(12, 6, 1, true);
    App app(&display);
    app.stage->backgroundColor(0x000000);
    Box* box = Box::Create(2, 1, 8, 4);
    box->color = 0x808080;
    Light* light = Light::Create(LightType::Directional);
    light->update();
    box->filters = BumpFilter::Create(&normals, 0, light);
    app.stage->addChild(box);
    Box* dot = Box::Create(7, 3, 1, 1);
    dot->color = 0xff0000;
    dot->visible(false);
    app.stage->addChild(dot);

    // Whole stage is drawn. The filter darkens the left of the box and lightens the right
    app.update();
    std::vector<uint8_t> whole = display.pixels;
    REQUIRE(whole[(1 * 12 + 2) * 3] < 0x60);
    REQUIRE(whole[(1 * 12 + 9) * 3] > 0xa0);

    // Show then hide a dot over the box, so that one pixel in the middle of the box is redrawn
    dot->visible(true);
    app.update();
    REQUIRE(display.pixels != whole);
    dot->visible(false);
    app.update();
    REQUIRE(display.pixels == whole);
}

#include "display/Text.h"
#include "../../examples/resources/font_PixelSix.h"

TEST_CASE("Text with a word that is wider than the text area") {
    // Before the fix, the size calculation returned to the start of the word on
    // every pass and never finished
    Text* text = Text::Create(&PixelSix);
    text->width(12);
    text->text("ab ABCDEFGHIJKLMNOP cd");
    float_t lineHeight = PixelSix.line_space;
    // The long word is split over several lines, and all text is counted
    REQUIRE(text->height() > lineHeight * 3);
    REQUIRE(text->height() < lineHeight * 30);

    // A text area that is narrower than one character still finishes
    text->width(1);
    REQUIRE(text->height() >= lineHeight * 3);
    text->recycle();
}

#include "display/LinearGradient.h"

TEST_CASE("Linear gradient that starts and ends inside the box") {
    // The gradient runs from x = 10 (black) to x = 30 (white). Pixels before the
    // first stop have the first color, and the color changes from the first stop on.
    // Before the fix, the first color continued up to the second stop.
    TestDisplay display(40, 1, 1, true);
    App app(&display);
    Box* box = Box::Create(0, 0, 40, 1);
    LinearGradient* gradient = LinearGradient::Create(3);
    gradient->stop(0, 0x000000, 1.0, 0.0)->stop(1, 0x808080, 1.0, 0.5)->stop(2, 0xffffff, 1.0, 1.0);
    gradient->position(10, 0, 30, 0);
    box->gradient = gradient;
    app.stage->addChild(box);
    app.update();
    auto at = [&](int x) { return (int)display.pixels[x * 3]; };
    REQUIRE(at(0) == 0);
    REQUIRE(at(9) == 0);
    REQUIRE(at(15) > 50);
    REQUIRE(at(15) < 80);
    REQUIRE(at(20) > 118);
    REQUIRE(at(20) < 138);
    REQUIRE(at(25) > 180);
    REQUIRE(at(25) < 205);
    REQUIRE(at(31) == 255);
    REQUIRE(at(39) == 255);
}

TEST_CASE("Radial gradient") {
    // Center at x = 20, outer edge at x = 30. Black at the center, white at the edge
    TestDisplay display(41, 1, 1, true);
    App app(&display);
    Box* box = Box::Create(0, 0, 41, 1);
    RadialGradient* gradient = RadialGradient::Create(2);
    gradient->stop(0, 0x000000, 1.0, 0.0)->stop(1, 0xffffff, 1.0, 1.0);
    gradient->position(20, 0, 30, 0);
    box->gradient = gradient;
    app.stage->addChild(box);
    app.update();
    auto at = [&](int x) { return (int)display.pixels[x * 3]; };
    REQUIRE(at(20) == 0);
    REQUIRE(at(25) > 118);
    REQUIRE(at(25) < 138);
    // The same distance on each side of the center has the same color
    REQUIRE(at(15) == at(25));
    REQUIRE(at(12) == at(28));
    // The color increases with distance, up to the outer edge
    REQUIRE(at(22) < at(24));
    REQUIRE(at(24) < at(28));
    REQUIRE(at(30) == 255);
    // Beyond the outer edge the last color continues
    REQUIRE(at(0) == 255);
    REQUIRE(at(40) == 255);

    // A change to a stop after rendering appears in the next frame
    gradient->stop(0, 0xffffff, 1.0, 0.0);
    box->dirty();
    app.update();
    REQUIRE(at(20) == 255);
}

TEST_CASE("Elliptical gradient") {
    // Center at 20, 10. The outer edge is 20 pixels wide and 10 pixels high from the
    // center. Black at the center, white at the edge
    const int W = 41, H = 21;
    TestDisplay display(W, H, 1, true);
    App app(&display);
    Box* box = Box::Create(0, 0, W, H);
    EllipticalGradient* gradient = EllipticalGradient::Create(2);
    gradient->stop(0, 0x000000, 1.0, 0.0)->stop(1, 0xffffff, 1.0, 1.0);
    gradient->ellipse(20, 10, 20, 10);
    box->gradient = gradient;
    app.stage->addChild(box);
    app.update();
    auto at = [&](int x, int y) { return (int)display.pixels[(y * W + x) * 3]; };
    // The level of gray that a distance from the center gives (1.0 is the outer edge)
    auto level = [](double distance) { return distance >= 1 ? 255 : (int)(distance * 255 + 0.5); };
    auto near = [](int value, int expected) { return (value >= expected - 1) && (value <= expected + 1); };
    REQUIRE(at(20, 10) == 0);
    // Half of each radius is the same ring
    REQUIRE(near(at(30, 10), 128));
    REQUIRE(at(20, 15) == at(30, 10));
    REQUIRE(at(10, 10) == at(30, 10));
    REQUIRE(at(20, 5) == at(30, 10));
    // Every pixel has the gray of its distance, measured in parts of the two radii
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            CAPTURE(x, y);
            double dx = (x - 20) / 20.0, dy = (y - 10) / 10.0;
            REQUIRE(near(at(x, y), level(sqrt(dx * dx + dy * dy))));
        }
    }
    // On the outer edge and beyond it the last color continues
    REQUIRE(at(40, 10) == 255);
    REQUIRE(at(20, 20) == 255);
    REQUIRE(at(0, 0) == 255);

    SECTION("position and ratio set the same ellipse") {
        std::vector<uint8_t> before = display.pixels;
        gradient->ellipse(3, 4, 5, 6, 7);
        gradient->position(20, 10, 40, 10);
        gradient->ratio(0.5);
        REQUIRE(gradient->ratio() == Approx(0.5));
        box->dirty();
        app.update();
        REQUIRE(display.pixels == before);
    }

    SECTION("Turned by a quarter") {
        // The radius of 20 is now down the display, and the radius of 10 is across it
        gradient->ellipse(20, 10, 20, 10, 90);
        box->dirty();
        app.update();
        for (int y = 0; y < H; y++) {
            for (int x = 0; x < W; x++) {
                CAPTURE(x, y);
                double dx = (x - 20) / 10.0, dy = (y - 10) / 20.0;
                REQUIRE(near(at(x, y), level(sqrt(dx * dx + dy * dy))));
            }
        }
    }

    SECTION("Turned by any angle") {
        gradient->ellipse(18.5, 9.25, 16, 6, 30);
        box->dirty();
        app.update();
        double c = cos(30 * 3.14159265358979 / 180), s = sin(30 * 3.14159265358979 / 180);
        for (int y = 0; y < H; y++) {
            for (int x = 0; x < W; x++) {
                CAPTURE(x, y);
                // The position along each radius: the first points 30 degrees clockwise from the x axis
                double px = x - 18.5, py = y - 9.25;
                double dx = (px * c + py * s) / 16, dy = (-px * s + py * c) / 6;
                REQUIRE(near(at(x, y), level(sqrt(dx * dx + dy * dy))));
            }
        }
    }

    SECTION("A ratio of 1 gives the circles of a radial gradient") {
        gradient->position(20, 10, 32, 10);
        gradient->ratio(1);
        box->dirty();
        app.update();
        std::vector<uint8_t> elliptical = display.pixels;
        RadialGradient* radial = RadialGradient::Create(2);
        radial->stop(0, 0x000000, 1.0, 0.0)->stop(1, 0xffffff, 1.0, 1.0);
        radial->position(20, 10, 32, 10);
        box->gradient = radial;
        box->dirty();
        app.update();
        for (size_t i = 0; i < elliptical.size(); i++) {
            CAPTURE(i);
            REQUIRE(near(elliptical[i], display.pixels[i]));
        }
        // The box deletes the gradient that it has
        gradient->recycle();
    }

    SECTION("A radius of 0 does not crash") {
        gradient->ellipse(20, 10, 0, 10);
        box->dirty();
        app.update();
        REQUIRE(at(20, 10) == 0);
        REQUIRE(at(25, 10) == 255);
        gradient->ellipse(20, 10, 20, 0);
        box->dirty();
        app.update();
        // Only the line of the first radius is inside the ellipse
        REQUIRE(at(20, 10) == 0);
        REQUIRE(near(at(30, 10), 128));
        REQUIRE(at(30, 11) == 255);
    }

    SECTION("A change to a stop after rendering appears in the next frame") {
        gradient->stop(0, 0xffffff, 1.0, 0.0);
        box->dirty();
        app.update();
        REQUIRE(at(20, 10) == 255);
    }

    SECTION("Any part of a line gives the same pixels") {
        gradient->ellipse(18.5, 9.25, 16, 6, 30);
        box->dirty();
        app.update();
        gradient->beginRender(nullptr);
        for (int y = 0; y < H; y++) {
            for (int x = 0; x < W; x += 3) {
                color8888 part[5];
                int count = (x + 5 <= W) ? 5 : W - x;
                gradient->renderSpan((int16_t)x, (int16_t)y, (int16_t)count, part);
                for (int i = 0; i < count; i++) {
                    CAPTURE(x, y, i);
                    REQUIRE((int)(part[i] & 0xff) == at(x + i, y));
                }
            }
        }
    }
}

TEST_CASE("Conical gradient") {
    // Center in the middle of the box. Black at the start direction, changing to
    // white over one clockwise turn
    TestDisplay display(21, 21, 1, true);
    App app(&display);
    Box* box = Box::Create(0, 0, 21, 21);
    ConicalGradient* gradient = ConicalGradient::Create(2);
    gradient->stop(0, 0x000000, 1.0, 0.0)->stop(1, 0xffffff, 1.0, 1.0);
    gradient->position(10, 10, 20, 10);
    box->gradient = gradient;
    app.stage->addChild(box);
    app.update();
    auto at = [&](int x, int y) { return (int)display.pixels[(y * 21 + x) * 3]; };
    auto near = [](int value, int expected) { return (value >= expected - 3) && (value <= expected + 3); };
    // Right of center is the start. Below is a quarter turn, left a half, above three quarters
    REQUIRE(at(20, 10) == 0);
    REQUIRE(near(at(10, 20), 64));
    REQUIRE(near(at(0, 10), 128));
    REQUIRE(near(at(10, 0), 191));
    REQUIRE(near(at(20, 20), 32));
    // Just before the end of the turn the color is close to the last stop
    REQUIRE(at(20, 9) > 240);

    // Change the start direction to below the center. All positions move a quarter turn
    gradient->position(10, 10, 10, 20);
    box->dirty();
    app.update();
    REQUIRE(at(10, 20) == 0);
    REQUIRE(near(at(0, 10), 64));
    REQUIRE(near(at(10, 0), 128));
    REQUIRE(near(at(20, 10), 191));
}

TEST_CASE("Text that has no string") {
    // Before the fix, a Text object was read through a null pointer if it was
    // rendered before text() was called
    TestDisplay display(20, 20, 1, true);
    App app(&display);
    Text* text = Text::Create(&PixelSix);
    text->width(20);
    app.stage->addChild(text);
    app.update();
    text->text(nullptr);
    app.update();
    REQUIRE(text->height() >= 0);
}

namespace {
    // Renders what changed, then redraws everything, and checks that both gave the same picture
    void requireSameAsFullRedraw(App& app, TestDisplay& display) {
        app.update();
        std::vector<uint8_t> partial = display.pixels;
        app.stage->dirty();
        app.update();
        REQUIRE(partial == display.pixels);
    }

    uint32_t pixelAt(TestDisplay& display, int x, int y) {
        uint8_t* p = &display.pixels[(y * display.width + x) * 3];
        return to8888(p[0], p[1], p[2]) & 0xffffff;
    }
}

TEST_CASE("Masks") {
    TestDisplay display(20, 10, 1, true);
    App app(&display);
    app.stage->backgroundColor(0x000000);
    Box* parent = Box::Create(4, 2, 8, 6);
    parent->color = 0xff0000;
    app.stage->addChild(parent);
    Box* mask = Box::Create(0, 0, 3, 3);
    mask->mask(MaskType::mask);
    parent->addChild(mask);

    SECTION("Only the part of the parent under the mask is drawn") {
        requireSameAsFullRedraw(app, display);
        REQUIRE(pixelAt(display, 4, 2) == 0xff0000);
        REQUIRE(pixelAt(display, 6, 4) == 0xff0000);
        REQUIRE(pixelAt(display, 7, 4) == 0x000000);
        REQUIRE(pixelAt(display, 6, 5) == 0x000000);
    }

    SECTION("Mask moves") {
        app.update();
        mask->x(4);
        mask->y(2);
        requireSameAsFullRedraw(app, display);
        REQUIRE(pixelAt(display, 4, 2) == 0x000000);
        REQUIRE(pixelAt(display, 8, 4) == 0xff0000);
        REQUIRE(pixelAt(display, 10, 6) == 0xff0000);
        REQUIRE(pixelAt(display, 11, 6) == 0x000000);
    }

    SECTION("Mask reaches outside the parent") {
        app.update();
        mask->x(6);
        mask->y(4);
        requireSameAsFullRedraw(app, display);
        REQUIRE(pixelAt(display, 11, 7) == 0xff0000);
        REQUIRE(pixelAt(display, 12, 7) == 0x000000);
        REQUIRE(pixelAt(display, 11, 8) == 0x000000);
        mask->x(20);
        requireSameAsFullRedraw(app, display);
        REQUIRE(display.pixels == solid(20 * 10, 0, 0, 0));
    }

    SECTION("Inverse mask moves") {
        mask->mask(MaskType::inverse);
        app.update();
        REQUIRE(pixelAt(display, 4, 2) == 0x000000);
        REQUIRE(pixelAt(display, 7, 2) == 0xff0000);
        mask->x(5);
        requireSameAsFullRedraw(app, display);
        REQUIRE(pixelAt(display, 4, 2) == 0xff0000);
        REQUIRE(pixelAt(display, 9, 2) == 0x000000);
        // From inverse to normal, with no other change
        mask->mask(MaskType::mask);
        requireSameAsFullRedraw(app, display);
        REQUIRE(pixelAt(display, 4, 2) == 0x000000);
        REQUIRE(pixelAt(display, 9, 2) == 0xff0000);
    }

    SECTION("Other child that reaches outside the parent is not masked") {
        Box* other = Box::Create(6, 4, 6, 4);
        other->color = 0x0000ff;
        parent->addChild(other);
        requireSameAsFullRedraw(app, display);
        REQUIRE(pixelAt(display, 15, 9) == 0x0000ff);
        REQUIRE(pixelAt(display, 10, 6) == 0x0000ff);
        mask->x(5);
        mask->y(3);
        requireSameAsFullRedraw(app, display);
        REQUIRE(pixelAt(display, 15, 9) == 0x0000ff);
        REQUIRE(pixelAt(display, 9, 5) == 0xff0000);
        other->x(7);
        requireSameAsFullRedraw(app, display);
        parent->x(2);
        requireSameAsFullRedraw(app, display);
    }

    SECTION("Parent moves") {
        app.update();
        parent->x(10);
        requireSameAsFullRedraw(app, display);
        REQUIRE(pixelAt(display, 4, 2) == 0x000000);
        REQUIRE(pixelAt(display, 10, 2) == 0xff0000);
    }

    SECTION("Mask is hidden and shown") {
        app.update();
        mask->visible(false);
        requireSameAsFullRedraw(app, display);
        REQUIRE(pixelAt(display, 11, 7) == 0xff0000);
        mask->visible(true);
        requireSameAsFullRedraw(app, display);
        REQUIRE(pixelAt(display, 11, 7) == 0x000000);
        REQUIRE(pixelAt(display, 4, 2) == 0xff0000);
    }

    SECTION("Mask is removed") {
        app.update();
        parent->removeChild(mask);
        requireSameAsFullRedraw(app, display);
        REQUIRE(pixelAt(display, 11, 7) == 0xff0000);
        parent->addChild(mask);
        requireSameAsFullRedraw(app, display);
        REQUIRE(pixelAt(display, 11, 7) == 0x000000);
    }

    SECTION("Mask becomes a normal object and a mask again") {
        mask->color = 0x00ff00;
        app.update();
        mask->mask(MaskType::none);
        requireSameAsFullRedraw(app, display);
        REQUIRE(pixelAt(display, 4, 2) == 0x00ff00);
        REQUIRE(pixelAt(display, 11, 7) == 0xff0000);
        mask->mask(MaskType::mask);
        requireSameAsFullRedraw(app, display);
        REQUIRE(pixelAt(display, 4, 2) == 0xff0000);
        REQUIRE(pixelAt(display, 11, 7) == 0x000000);
    }

    SECTION("Parent is partly outside the display") {
        parent->x(-3);
        app.update();
        mask->x(4);
        requireSameAsFullRedraw(app, display);
        REQUIRE(pixelAt(display, 1, 2) == 0xff0000);
        REQUIRE(pixelAt(display, 0, 2) == 0x000000);
    }
}

TEST_CASE("Mask as the first child of the stage") {
    // The stage draws nothing itself, so a mask on it has nothing to mask.
    // The other children of the stage must still be drawn
    TestDisplay display(12, 6, 1, true);
    App app(&display);
    app.stage->backgroundColor(0x000000);
    Box* mask = Box::Create(0, 0, 3, 3);
    mask->mask(MaskType::mask);
    app.stage->addChild(mask);
    Box* box = Box::Create(4, 1, 4, 3);
    box->color = 0xff0000;
    app.stage->addChild(box);
    app.update();
    REQUIRE(pixelAt(display, 4, 1) == 0xff0000);
    REQUIRE(pixelAt(display, 0, 0) == 0x000000);
}

TEST_CASE("Alpha is changed") {
    TestDisplay display(12, 6, 1, true);
    App app(&display);
    app.stage->backgroundColor(0x000000);
    Box* box = Box::Create(2, 1, 4, 3);
    box->color = 0xff0000;
    app.stage->addChild(box);
    app.update();
    REQUIRE(pixelAt(display, 2, 1) == 0xff0000);
    box->alpha(0.5);
    requireSameAsFullRedraw(app, display);
    REQUIRE(red(pixelAt(display, 2, 1)) > 0x70);
    REQUIRE(red(pixelAt(display, 2, 1)) < 0x90);
    box->alpha(0);
    requireSameAsFullRedraw(app, display);
    REQUIRE(display.pixels == solid(12 * 6, 0, 0, 0));
    box->alpha(1);
    requireSameAsFullRedraw(app, display);
    REQUIRE(pixelAt(display, 2, 1) == 0xff0000);
    // Values outside the range are limited
    box->alpha(3);
    REQUIRE(box->alpha() == 1);
    box->alpha(-1);
    REQUIRE(box->alpha() == 0);
}

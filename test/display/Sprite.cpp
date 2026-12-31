#include "catch.hpp"
#include <string>
#include <vector>
#include "core/App.h"
#include "display/Box.h"
#include "display/Sprite.h"

using namespace craft;

namespace {
    class TestDisplay : public Display {
    public:
        std::vector<uint8_t> pixels;
        TestDisplay(int w, int h) {
            pixelFormat = PixelFormat::RGB888;
            width = w;
            height = h;
            pixels.resize(w * h * 3);
            framebuffer = pixels.data();
        }
        color888 at(int x, int y) {
            const uint8_t* p = &pixels[(y * width + x) * 3];
            return (p[0] << 16) | (p[1] << 8) | p[2];
        }
        void clear() {
            std::fill(pixels.begin(), pixels.end(), 0);
        }
    };

    const int DISPLAY_W = 12;
    const int DISPLAY_H = 10;
    const int TILE_W = 3;
    const int TILE_H = 2;
    const int TILES = 2;

    // A pixmap with two tiles of 3 x 2 pixels. Every pixel has a different opaque
    // color. The tests name the pixels of the first tile A to F and those of the
    // second tile G to L:
    //   A B C    G H I
    //   D E F    J K L
    struct TestPixmap {
        std::vector<uint8_t> palette;
        std::vector<uint8_t> data;
        PixmapData pixmapData;

        TestPixmap(bool withPalette) {
            const int count = TILE_W * TILE_H * TILES;
            std::vector<uint8_t> colors;
            for (int i = 0; i < count; i++) colors.insert(colors.end(), { 0xff, uint8_t(0x10 + i), uint8_t(0x30 + i), uint8_t(0x50 + i) });
            uint32_t format = uint32_t(PixelFormat::ARGB8888);
            if (withPalette) {
                // 12 colors need indexes of 4 bits. The entries are in another order than the pixels
                palette = colors;
                data.assign(count / 2 + 1, 0);
                for (int i = 0; i < count; i++) {
                    int index = count - 1 - i;
                    for (int c = 0; c < 4; c++) palette[index * 4 + c] = colors[i * 4 + c];
                    data[i / 2] |= (i & 1) ? index : (index << 4);
                }
                format |= 0x80 | (uint32_t(count - 1) << 8);
            }
            else {
                data = colors;
            }
            pixmapData = {
                (uint32_t(CRAFTMICRO_PIXMAP_MAGIC) << 8) | CRAFTMICRO_PIXMAP_VERSION, format, 0,
                uint16_t(TILE_W), uint16_t(TILE_H * TILES), uint16_t(TILE_W), uint16_t(TILE_H),
                withPalette ? palette.data() : nullptr, data.data()
            };
        }

        // The color of a pixel by its letter
        color888 color(char letter) {
            Pixmap pixmap(&pixmapData);
            return pixmap.getPixel(letter - 'A') & 0xffffff;
        }
    };

    // Where a sprite is expected on the display: the top left of its pixels, and
    // the letters of its pixels in rows, which are separated by spaces
    struct Expected {
        int x, y;
        std::string rows;
    };

    // Compare the whole display: the letters at their place, the background elsewhere
    void requireDisplay(TestDisplay& display, TestPixmap& pixmap, Expected expected, color888 background = 0) {
        std::vector<color888> want(DISPLAY_W * DISPLAY_H, background), got;
        int x = expected.x, y = expected.y;
        for (char letter : expected.rows) {
            if (letter == ' ') {
                x = expected.x;
                y++;
                continue;
            }
            REQUIRE((x >= 0 && x < DISPLAY_W && y >= 0 && y < DISPLAY_H));
            if (letter != '.') want[y * DISPLAY_W + x] = pixmap.color(letter);
            x++;
        }
        for (int py = 0; py < DISPLAY_H; py++) {
            for (int px = 0; px < DISPLAY_W; px++) got.push_back(display.at(px, py));
        }
        REQUIRE(got == want);
    }

    // The rotation and scale of a sprite at (5, 5) with its origin at the top left,
    // and what it shows
    struct Orientation {
        craft::float_t rotation, scaleX, scaleY;
        Expected first;   // Tile 0
        Expected second;  // Tile 1
    };

    const Orientation ORIENTATIONS[] = {
        { 0, 1, 1, { 5, 5, "ABC DEF" }, { 5, 5, "GHI JKL" } },
        { 90, 1, 1, { 3, 5, "DA EB FC" }, { 3, 5, "JG KH LI" } },
        { 180, 1, 1, { 2, 3, "FED CBA" }, { 2, 3, "LKJ IHG" } },
        { 270, 1, 1, { 5, 2, "CF BE AD" }, { 5, 2, "IL HK GJ" } },
        { 0, -1, 1, { 2, 5, "CBA FED" }, { 2, 5, "IHG LKJ" } },
        { 0, 1, -1, { 5, 3, "DEF ABC" }, { 5, 3, "JKL GHI" } },
        // The scale is applied after the rotation, so these are the picture of a
        // rotation by 90 degrees, flipped on the display
        { 90, -1, 1, { 5, 5, "AD BE CF" }, { 5, 5, "GJ HK IL" } },
        { 90, 1, -1, { 3, 2, "FC EB DA" }, { 3, 2, "LI KH JG" } },
        // The same orientations given in other ways
        { -90, 1, 1, { 5, 2, "CF BE AD" }, { 5, 2, "IL HK GJ" } },
        { 450, 1, 1, { 3, 5, "DA EB FC" }, { 3, 5, "JG KH LI" } },
        { 0, -1, -1, { 2, 3, "FED CBA" }, { 2, 3, "LKJ IHG" } },
        { 180, -1, 1, { 5, 3, "DEF ABC" }, { 5, 3, "JKL GHI" } },
        { 270, 1, -1, { 5, 5, "AD BE CF" }, { 5, 5, "GJ HK IL" } },
    };
}

TEST_CASE("Sprite: rotations by 90 degrees and flips", "[sprite]") {
    for (bool withPalette : { false, true }) {
        for (const Orientation& o : ORIENTATIONS) {
            for (int tile : { 0, 1 }) {
                CAPTURE(withPalette, o.rotation, o.scaleX, o.scaleY, tile);
                TestPixmap pixmap(withPalette);
                TestDisplay display(DISPLAY_W, DISPLAY_H);
                App app(&display);
            app.stage->backgroundColor(0x000000);
                app.stage->backgroundColor(0x000000);
    app.stage->backgroundColor(0x000000);
        app.stage->backgroundColor(0x000000);
                Sprite* sprite = Sprite::Create(&pixmap.pixmapData, tile);
                sprite->position(5, 5);
                sprite->rotation(o.rotation);
                sprite->scale(o.scaleX, o.scaleY);
                app.stage->addChild(sprite);
                app.update();
                REQUIRE(sprite->isTransformSupported());
                requireDisplay(display, pixmap, tile ? o.second : o.first);
            }
        }
    }
}

TEST_CASE("Sprite: the orientation changes when the transform changes", "[sprite]") {
    TestPixmap pixmap(false);
    TestDisplay display(DISPLAY_W, DISPLAY_H);
    App app(&display);
    app.stage->backgroundColor(0x000000);
    Sprite* sprite = Sprite::Create(&pixmap.pixmapData);
    sprite->position(5, 5);
    app.stage->addChild(sprite);
    app.update();
    requireDisplay(display, pixmap, { 5, 5, "ABC DEF" });
    sprite->rotation(90);
    app.update();
    requireDisplay(display, pixmap, { 3, 5, "DA EB FC" });
    sprite->scale(-1, 1);
    app.update();
    requireDisplay(display, pixmap, { 5, 5, "AD BE CF" });
    sprite->rotation(0);
    sprite->scale(1);
    app.update();
    requireDisplay(display, pixmap, { 5, 5, "ABC DEF" });
}

TEST_CASE("Sprite: turns and flips around its origin", "[sprite]") {
    TestPixmap pixmap(false);
    TestDisplay display(DISPLAY_W, DISPLAY_H);
    App app(&display);
    app.stage->backgroundColor(0x000000);
    Sprite* sprite = Sprite::Create(&pixmap.pixmapData);
    // The origin is the corner between B, C, E and F
    sprite->originX(2);
    sprite->originY(1);
    sprite->position(6, 5);
    app.stage->addChild(sprite);
    app.update();
    requireDisplay(display, pixmap, { 4, 4, "ABC DEF" });
    sprite->rotation(90);
    app.update();
    requireDisplay(display, pixmap, { 5, 3, "DA EB FC" });
    sprite->rotation(180);
    app.update();
    requireDisplay(display, pixmap, { 5, 4, "FED CBA" });
    sprite->rotation(0);
    sprite->scale(-1, 1);
    app.update();
    requireDisplay(display, pixmap, { 5, 4, "CBA FED" });
}

TEST_CASE("Sprite: the transform of the parent counts", "[sprite]") {
    TestPixmap pixmap(true);
    TestDisplay display(DISPLAY_W, DISPLAY_H);
    App app(&display);
    app.stage->backgroundColor(0x000000);
    DisplayObject* container = new DisplayObject();
    container->position(6, 4);
    container->rotation(90);
    app.stage->addChild(container);
    Sprite* sprite = Sprite::Create(&pixmap.pixmapData);
    // The position is turned with the parent: 1 to the right in the parent is 1 down on the display
    sprite->position(1, 0);
    container->addChild(sprite);
    app.update();
    REQUIRE(sprite->isTransformSupported());
    requireDisplay(display, pixmap, { 4, 5, "DA EB FC" });

    // 90 degrees of the parent and 90 degrees of the sprite
    sprite->rotation(90);
    app.update();
    requireDisplay(display, pixmap, { 3, 3, "FED CBA" });

    // A flipped parent and a sprite that is flipped back
    container->rotation(0);
    container->scale(-1, 1);
    sprite->rotation(0);
    sprite->scale(-1, 1);
    app.update();
    requireDisplay(display, pixmap, { 5, 4, "ABC DEF" });
}

TEST_CASE("Sprite: whole pixel positions in a turned parent are exact", "[sprite]") {
    // The matrix of a parent that is not a sprite is not exact: the cosine of 90
    // degrees is about -0.00000004, so a turned position is slightly off a whole pixel
    for (int px = -3; px <= 3; px++) {
        for (int py = -2; py <= 2; py++) {
            CAPTURE(px, py);
            TestPixmap pixmap(false);
            TestDisplay display(DISPLAY_W, DISPLAY_H);
            App app(&display);
            app.stage->backgroundColor(0x000000);
            DisplayObject* container = new DisplayObject();
            container->position(6, 4);
            container->rotation(90);
            app.stage->addChild(container);
            Sprite* sprite = Sprite::Create(&pixmap.pixmapData);
            sprite->position(px, py);
            container->addChild(sprite);
            app.update();
            requireDisplay(display, pixmap, { 6 - py - 2, 4 + px, "DA EB FC" });
        }
    }
}

TEST_CASE("Sprite: a child of a turned sprite is placed by the exact transform", "[sprite]") {
    TestPixmap pixmap(false);
    TestDisplay display(DISPLAY_W, DISPLAY_H);
    App app(&display);
    app.stage->backgroundColor(0x000000);
    Sprite* sprite = Sprite::Create(&pixmap.pixmapData);
    sprite->position(5, 5);
    sprite->rotation(180);
    app.stage->addChild(sprite);
    Sprite* child = Sprite::Create(&pixmap.pixmapData, 1);
    child->position(0, 2);
    sprite->addChild(child);
    app.update();
    // The child is below the parent in the parent, so above it on the display
    requireDisplay(display, pixmap, { 2, 1, "LKJ IHG FED CBA" });
}

TEST_CASE("Sprite: a redraw of one area of a turned sprite", "[sprite]") {
    TestPixmap pixmap(true);
    TestDisplay display(DISPLAY_W, DISPLAY_H);
    App app(&display);
    app.stage->backgroundColor(0x000000);
    Sprite* sprite = Sprite::Create(&pixmap.pixmapData);
    sprite->position(5, 5);
    sprite->rotation(180);
    app.stage->addChild(sprite);
    app.update();
    requireDisplay(display, pixmap, { 2, 3, "FED CBA" });

    // Only the area is drawn again, with the same pixels as in the full redraw.
    // B and E are the column of the sprite from x = 1
    display.clear();
    sprite->dirty(1, 0, 1, 2);
    app.update();
    requireDisplay(display, pixmap, { 2, 3, ".E. .B." });

    // An object that changes over a part of the sprite: a box over F, which is
    // at the top left of the turned sprite, is hidden
    Box* box = Box::Create(2, 3, 1, 1);
    box->color = 0x123456;
    app.stage->addChild(box);
    app.update();
    display.clear();
    box->visible(false);
    app.update();
    requireDisplay(display, pixmap, { 2, 3, "F" });
}

TEST_CASE("Sprite: stamp blend mode on a turned sprite", "[sprite]") {
    // One tile of 3 x 2 pixels. Every byte of a pixel is 0xff or 0, so the blue
    // channel, which is the alpha of the stamp, is 255 or 0:
    //   1 0 0
    //   1 1 0
    const uint8_t on[] = { 1, 0, 0, 1, 1, 0 };
    std::vector<uint8_t> data;
    for (uint8_t value : on) data.insert(data.end(), 4, value ? 0xff : 0);
    PixmapData pixmapData = {
        (uint32_t(CRAFTMICRO_PIXMAP_MAGIC) << 8) | CRAFTMICRO_PIXMAP_VERSION, uint32_t(PixelFormat::ARGB8888), 0,
        3, 2, 3, 2, nullptr, data.data()
    };
    TestDisplay display(DISPLAY_W, DISPLAY_H);
    App app(&display);
    app.stage->backgroundColor(0x000000);
    Sprite* sprite = Sprite::Create(&pixmapData);
    sprite->blendMode = BlendMode::Stamp;
    sprite->color = 0x00ff00;
    sprite->position(5, 5);
    sprite->rotation(90);
    app.stage->addChild(sprite);
    app.update();
    // Turned clockwise:
    //   1 1
    //   1 0
    //   0 0
    std::vector<color888> want(DISPLAY_W * DISPLAY_H, 0), got;
    want[5 * DISPLAY_W + 3] = 0x00ff00;
    want[5 * DISPLAY_W + 4] = 0x00ff00;
    want[6 * DISPLAY_W + 3] = 0x00ff00;
    for (int y = 0; y < DISPLAY_H; y++) {
        for (int x = 0; x < DISPLAY_W; x++) got.push_back(display.at(x, y));
    }
    REQUIRE(got == want);
}

TEST_CASE("Sprite: a transform that is not supported draws the tile without it", "[sprite]") {
    struct Case {
        craft::float_t rotation, scaleX, scaleY;
        Expected expected;
    };
    const Case cases[] = {
        // Twice the size: the bounds are 6 x 4 pixels from the position
        { 0, 2, 2, { 5, 5, "ABC DEF" } },
        // Half the size: the bounds are 1 x 1 pixel
        { 0, 0.5, 0.5, { 5, 5, "A" } },
        // Flipped and 1.5 times as wide: the bounds are 5 x 2 pixels to the left of the position
        { 0, -1.5, 1, { 0, 5, "ABC DEF" } },
        // 45 degrees: the bounds hold the turned rectangle
        { 45, 1, 1, { 3, 5, "ABC DEF" } },
    };
    for (bool withPalette : { false, true }) {
        for (const Case& c : cases) {
            CAPTURE(withPalette, c.rotation, c.scaleX, c.scaleY);
            TestPixmap pixmap(withPalette);
            TestDisplay display(DISPLAY_W, DISPLAY_H);
            App app(&display);
            app.stage->backgroundColor(0x000000);
    app.stage->backgroundColor(0x000000);
        app.stage->backgroundColor(0x000000);
            Sprite* sprite = Sprite::Create(&pixmap.pixmapData, 0);
            sprite->position(5, 5);
            sprite->rotation(c.rotation);
            sprite->scale(c.scaleX, c.scaleY);
            app.stage->addChild(sprite);
            app.update();
            REQUIRE_FALSE(sprite->isTransformSupported());
            requireDisplay(display, pixmap, c.expected);
        }
    }
}

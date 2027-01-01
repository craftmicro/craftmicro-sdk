#include "catch.hpp"
#include <algorithm>
#include <cmath>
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
        // The scale is applied before the rotation, so these are the flipped tile
        // (CBA FED, and DEF ABC), turned by 90 degrees
        { 90, -1, 1, { 3, 2, "FC EB DA" }, { 3, 2, "LI KH JG" } },
        { 90, 1, -1, { 5, 5, "AD BE CF" }, { 5, 5, "GJ HK IL" } },
        // The same orientations given in other ways
        { -90, 1, 1, { 5, 2, "CF BE AD" }, { 5, 2, "IL HK GJ" } },
        { 450, 1, 1, { 3, 5, "DA EB FC" }, { 3, 5, "JG KH LI" } },
        { 0, -1, -1, { 2, 3, "FED CBA" }, { 2, 3, "LKJ IHG" } },
        { 180, -1, 1, { 5, 3, "DEF ABC" }, { 5, 3, "JKL GHI" } },
        { 270, 1, -1, { 3, 2, "FC EB DA" }, { 3, 2, "LI KH JG" } },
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
                sprite->sampling(Sampling::nearest);
                sprite->position(5, 5);
                sprite->rotation(o.rotation);
                sprite->scale(o.scaleX, o.scaleY);
                app.stage->addChild(sprite);
                app.update();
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
    sprite->sampling(Sampling::nearest);
    sprite->position(5, 5);
    app.stage->addChild(sprite);
    app.update();
    requireDisplay(display, pixmap, { 5, 5, "ABC DEF" });
    sprite->rotation(90);
    app.update();
    requireDisplay(display, pixmap, { 3, 5, "DA EB FC" });
    sprite->scale(-1, 1);
    app.update();
    requireDisplay(display, pixmap, { 3, 2, "FC EB DA" });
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
    sprite->sampling(Sampling::nearest);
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
    sprite->sampling(Sampling::nearest);
    // The position is turned with the parent: 1 to the right in the parent is 1 down on the display
    sprite->position(1, 0);
    container->addChild(sprite);
    app.update();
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
            sprite->sampling(Sampling::nearest);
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
    sprite->sampling(Sampling::nearest);
    sprite->position(5, 5);
    sprite->rotation(180);
    app.stage->addChild(sprite);
    Sprite* child = Sprite::Create(&pixmap.pixmapData, 1);
    child->sampling(Sampling::nearest);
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
    sprite->sampling(Sampling::nearest);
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
    sprite->sampling(Sampling::nearest);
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

namespace {
    // A pixmap of any size with a palette of 5 colors, so that an index has 3 bits
    // and most indexes cross from one byte into the next
    struct PackedPixmap {
        std::vector<uint8_t> palette;
        std::vector<uint8_t> data;
        PixmapData pixmapData;

        PackedPixmap(int tileW, int tileH, int tiles) {
            for (int i = 0; i < 5; i++) palette.insert(palette.end(), { 0xff, uint8_t(0x20 + i * 0x11), uint8_t(0x90 - i * 0x13), uint8_t(0x40 + i * 0x17) });
            int count = tileW * tileH * tiles;
            data.assign((count * 3 + 7) / 8, 0);
            for (int i = 0; i < count; i++) {
                // Neighbours in a row and in a column have different colors
                int index = (i * 3 + (i / tileW)) % 5;
                for (int bit = 0; bit < 3; bit++) {
                    int position = i * 3 + bit;
                    if (index & (4 >> bit)) data[position / 8] |= 0x80 >> (position & 7);
                }
            }
            pixmapData = {
                (uint32_t(CRAFTMICRO_PIXMAP_MAGIC) << 8) | CRAFTMICRO_PIXMAP_VERSION,
                uint32_t(PixelFormat::ARGB8888) | 0x80 | (4u << 8), 0,
                uint16_t(tileW), uint16_t(tileH * tiles), uint16_t(tileW), uint16_t(tileH),
                palette.data(), data.data()
            };
        }
    };

    const int BIG_W = 40;
    const int BIG_H = 32;

    // What a sprite must show, calculated here in double precision from the global
    // matrix of the sprite: for each pixel of the display, the pixel of the tile
    // that the centre of the display pixel is in. -1 is the background, and -2 is
    // a pixel whose centre is so close to an edge between two pixels of the tile
    // that both are correct
    std::vector<int32_t> reference(Sprite* sprite, const PixmapData* data, int tile, int w, int h) {
        const Matrix* m = sprite->transform();
        double det = double(m->a) * m->d - double(m->b) * m->c;
        Pixmap pixmap(data);
        std::vector<int32_t> want;
        for (int y = 0; y < h; y++) {
            for (int x = 0; x < w; x++) {
                double gx = x + 0.5 - m->tx, gy = y + 0.5 - m->ty;
                double u = (m->d * gx - m->c * gy) / det + sprite->originX();
                double v = (-m->b * gx + m->a * gy) / det + sprite->originY();
                const double near = 0.002;
                bool edge = std::fabs(u - std::round(u)) < near || std::fabs(v - std::round(v)) < near;
                bool inside = u >= 0 && u < data->tileWidth && v >= 0 && v < data->tileHeight;
                if (edge) want.push_back(-2);
                else if (!inside) want.push_back(-1);
                else want.push_back(pixmap.getPixel((tile * data->tileHeight + int(v)) * data->tileWidth + int(u)) & 0xffffff);
            }
        }
        return want;
    }

    // Compare the display with the reference. Returns the number of pixels of the sprite that were compared
    int requireReference(TestDisplay& display, Sprite* sprite, const PixmapData* data, int tile) {
        std::vector<int32_t> want = reference(sprite, data, tile, display.width, display.height);
        std::vector<int32_t> got;
        int compared = 0;
        for (int y = 0; y < display.height; y++) {
            for (int x = 0; x < display.width; x++) {
                int32_t w = want[y * display.width + x];
                got.push_back(w == -2 ? -2 : int32_t(display.at(x, y)));
                if (w >= 0) compared++;
            }
        }
        for (int32_t& w : want) if (w == -1) w = 0;
        REQUIRE(got == want);
        return compared;
    }

    struct TransformCase {
        craft::float_t x, y, rotation, scaleX, scaleY;
        bool centre;
    };

    const TransformCase TRANSFORMS[] = {
        // Scale without rotation
        { 12, 10, 0, 2, 2, false },
        { 12, 10, 0, 3, 1, false },
        { 12, 10, 0, 1, 2.5, false },
        // At a whole position every centre would be on an edge between two pixels of the tile
        { 12.25, 10.25, 0, 0.5, 0.5, false },
        { 12, 10, 0, 0.3, 0.7, false },
        { 20, 16, 0, -1.5, 1, false },
        { 20, 16, 0, 1.7, -2.2, true },
        { 12.3, 10.6, 0, 1.25, 1.25, false },
        // Rotation without scale
        { 20, 16, 45, 1, 1, false },
        { 20, 16, 30, 1, 1, true },
        { 20, 16, 1, 1, 1, true },
        { 20, 16, 100, 1, 1, true },
        { 20, 16, 211, 1, 1, true },
        { 20.4, 15.7, 317, 1, 1, true },
        // Both
        { 20, 16, 30, 2, 1.5, true },
        { 20, 16, 200, -1.3, 0.7, true },
        { 20, 16, 60, 0.4, 0.4, true },
        { 20, 16, 90, 2, 2, true },
        // (at a whole x every centre would be on an edge between two pixels of the tile)
        { 20.25, 16, 180, 1, 2, true },
        { 18, 12, 75, 3, -3, false },
    };

    void applyCase(Sprite* sprite, const TransformCase& c) {
        if (c.centre) sprite->origin(OriginType::center);
        sprite->position(c.x, c.y);
        sprite->rotation(c.rotation);
        sprite->scale(c.scaleX, c.scaleY);
    }
}

TEST_CASE("Sprite: twice the size", "[sprite]") {
    for (bool withPalette : { false, true }) {
        CAPTURE(withPalette);
        TestPixmap pixmap(withPalette);
        TestDisplay display(DISPLAY_W, DISPLAY_H);
        App app(&display);
        app.stage->backgroundColor(0x000000);
        Sprite* sprite = Sprite::Create(&pixmap.pixmapData, 0);
        sprite->sampling(Sampling::nearest);
        sprite->position(5, 5);
        sprite->scale(2, 2);
        app.stage->addChild(sprite);
        app.update();
        requireDisplay(display, pixmap, { 5, 5, "AABBCC AABBCC DDEEFF DDEEFF" });

        // Three times as wide, and the second tile
        sprite->tileIndex = 1;
        sprite->scale(3, 1);
        sprite->position(1, 2);
        app.update();
        requireDisplay(display, pixmap, { 1, 2, "GGGHHHIII JJJKKKLLL" });
    }
}

TEST_CASE("Sprite: any scale and rotation", "[sprite]") {
    // 0: colors in the data, 1: a palette with indexes of 4 bits, 2: a palette with indexes of 3 bits
    for (int kind : { 0, 1, 2 }) {
        for (const TransformCase& c : TRANSFORMS) {
            for (int tile : { 0, 1 }) {
                CAPTURE(kind, c.x, c.y, c.rotation, c.scaleX, c.scaleY, c.centre, tile);
                TestPixmap small(kind == 1);
                PackedPixmap packed(7, 5, 2);
                const PixmapData* data = (kind == 2) ? &packed.pixmapData : &small.pixmapData;
                TestDisplay display(BIG_W, BIG_H);
                App app(&display);
                app.stage->backgroundColor(0x000000);
                Sprite* sprite = Sprite::Create(data, tile);
                sprite->sampling(Sampling::nearest);
                applyCase(sprite, c);
                app.stage->addChild(sprite);
                app.update();
                int compared = requireReference(display, sprite, data, tile);
                // The case must show the sprite, or it tests nothing. The tile of 3 x 2
                // pixels can cover no centre of a pixel at a small scale
                if (kind == 2) REQUIRE(compared > 0);
            }
        }
    }
}

TEST_CASE("Sprite: the scale and rotation of the parent count", "[sprite]") {
    PackedPixmap pixmap(7, 5, 1);
    TestDisplay display(BIG_W, BIG_H);
    App app(&display);
    app.stage->backgroundColor(0x000000);
    DisplayObject* container = new DisplayObject();
    container->position(20, 14);
    container->rotation(25);
    container->scale(1.5, 2);
    app.stage->addChild(container);
    Sprite* sprite = Sprite::Create(&pixmap.pixmapData);
    sprite->sampling(Sampling::nearest);
    sprite->position(-2, 1);
    sprite->rotation(20);
    container->addChild(sprite);
    app.update();
    REQUIRE(requireReference(display, sprite, &pixmap.pixmapData, 0) > 50);

    // The parent turns the sprite back to a right angle: drawn by the code for right angles
    container->scale(1, 1);
    container->rotation(70);
    app.update();
    REQUIRE(requireReference(display, sprite, &pixmap.pixmapData, 0) == 35);
}

TEST_CASE("Sprite: a redraw of one area of a transformed sprite", "[sprite]") {
    for (const TransformCase& c : TRANSFORMS) {
        CAPTURE(c.x, c.y, c.rotation, c.scaleX, c.scaleY, c.centre);
        PackedPixmap pixmap(7, 5, 1);
        TestDisplay display(BIG_W, BIG_H);
        App app(&display);
        app.stage->backgroundColor(0x000000);
        Sprite* sprite = Sprite::Create(&pixmap.pixmapData);
        sprite->sampling(Sampling::nearest);
        applyCase(sprite, c);
        app.stage->addChild(sprite);
        app.update();
        std::vector<uint8_t> full = display.pixels;

        // A box over a part of the sprite is shown and then hidden. The stage then
        // draws only the area of the box again, in runs that start inside the sprite
        // (the box is in the part of the bounds that is on the display)
        int left = std::max<int>(sprite->globalBounds->x, 0), right = std::min<int>(sprite->globalBounds->x2, BIG_W - 1);
        int top = std::max<int>(sprite->globalBounds->y, 0), bottom = std::min<int>(sprite->globalBounds->y2, BIG_H - 1);
        int bx = left + (right - left) / 3;
        int by = top + (bottom - top) / 3;
        Box* box = Box::Create(bx, by, 3, 2);
        box->color = 0x123456;
        app.stage->addChild(box);
        app.update();
        REQUIRE(display.pixels != full);
        box->visible(false);
        app.update();
        REQUIRE(display.pixels == full);

        // One area of the sprite is drawn again on a cleared display: every pixel
        // is as in the full redraw, or was not drawn
        display.clear();
        sprite->dirty(1, 1, 4, 3);
        app.update();
        int drawn = 0;
        for (size_t i = 0; i < full.size(); i++) {
            if (display.pixels[i] == 0) continue;
            REQUIRE(display.pixels[i] == full[i]);
            drawn++;
        }
        if (sprite->globalBounds->width > 6 && sprite->globalBounds->height > 6) REQUIRE(drawn > 0);
    }
}

TEST_CASE("Sprite: stamp blend mode on a scaled and a turned sprite", "[sprite]") {
    // One tile of 3 x 2 pixels, as in the test of a turned stamp:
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
    sprite->sampling(Sampling::nearest);
    sprite->blendMode = BlendMode::Stamp;
    sprite->color = 0x00ff00;
    sprite->position(2, 3);
    sprite->scale(2, 2);
    app.stage->addChild(sprite);
    app.update();
    std::vector<color888> want(DISPLAY_W * DISPLAY_H, 0), got;
    for (int y = 0; y < 4; y++) {
        for (int x = 0; x < 6; x++) {
            if (on[(y / 2) * 3 + x / 2]) want[(3 + y) * DISPLAY_W + 2 + x] = 0x00ff00;
        }
    }
    for (int y = 0; y < DISPLAY_H; y++) {
        for (int x = 0; x < DISPLAY_W; x++) got.push_back(display.at(x, y));
    }
    REQUIRE(got == want);

    // Turned by 45 degrees: only the stamp color and the background appear
    sprite->position(6, 3);
    sprite->rotation(45);
    app.update();
    int stamped = 0;
    for (int y = 0; y < DISPLAY_H; y++) {
        for (int x = 0; x < DISPLAY_W; x++) {
            color888 c = display.at(x, y);
            REQUIRE((c == 0 || c == 0x00ff00));
            if (c) stamped++;
        }
    }
    // Half of the 24 pixels of the scaled tile are on
    REQUIRE(stamped > 6);
    REQUIRE(stamped < 18);
}

TEST_CASE("Sprite: a scale of 0, or one that is too small, draws nothing", "[sprite]") {
    struct Case {
        craft::float_t rotation, scaleX, scaleY;
    };
    const Case cases[] = {
        { 0, 0, 1 }, { 0, 1, 0 }, { 0, 0, 0 }, { 30, 0, 1 }, { 30, 1, 0 },
        { 0, 0.00001, 1 }, { 30, 1, 0.00001 }, { 45, 0.00001, 0.00001 },
    };
    for (const Case& c : cases) {
        CAPTURE(c.rotation, c.scaleX, c.scaleY);
        TestPixmap pixmap(true);
        TestDisplay display(DISPLAY_W, DISPLAY_H);
        App app(&display);
        app.stage->backgroundColor(0x000000);
        Sprite* sprite = Sprite::Create(&pixmap.pixmapData, 0);
        sprite->sampling(Sampling::nearest);
        sprite->position(5.5, 5.5);
        sprite->rotation(c.rotation);
        sprite->scale(c.scaleX, c.scaleY);
        app.stage->addChild(sprite);
        app.update();
        requireDisplay(display, pixmap, { 0, 0, "" });

        // The sprite is drawn again when the scale is one that can be drawn
        sprite->scale(2, 2);
        sprite->rotation(0);
        sprite->position(5, 5);
        app.update();
        requireDisplay(display, pixmap, { 5, 5, "AABBCC AABBCC DDEEFF DDEEFF" });
    }
}

TEST_CASE("Sprite: a large scale and a sprite that is partly off the display", "[sprite]") {
    PackedPixmap pixmap(7, 5, 1);
    TestDisplay display(BIG_W, BIG_H);
    App app(&display);
    app.stage->backgroundColor(0x000000);
    Sprite* sprite = Sprite::Create(&pixmap.pixmapData);
    sprite->sampling(Sampling::nearest);
    sprite->origin(OriginType::center);
    sprite->position(20, 16);
    app.stage->addChild(sprite);
    for (craft::float_t scale : { 10.0, 37.5, 400.0 }) {
        for (craft::float_t rotation : { 0.0, 33.0, 181.0 }) {
            CAPTURE(scale, rotation);
            sprite->scale(scale, scale);
            sprite->rotation(rotation);
            app.update();
            REQUIRE(requireReference(display, sprite, &pixmap.pixmapData, 0) > BIG_W * BIG_H / 2);
        }
    }
}

namespace {
    // A pixmap of 5 x 4 pixels with colors in the data (ARGB8888). Some pixels
    // are transparent and have a bright color, which must not show in a mixed
    // pixel, and some are half transparent
    struct AlphaPixmap {
        std::vector<uint8_t> data;
        PixmapData pixmapData;

        AlphaPixmap() {
            const int w = 5, h = 4;
            for (int i = 0; i < w * h; i++) {
                int x = i % w, y = i / w;
                uint8_t alpha = 255;
                if ((x + y * 2) % 5 == 1) alpha = 0;
                else if ((x * 2 + y) % 5 == 3) alpha = 128;
                if (alpha == 0) data.insert(data.end(), { 0, 0xff, 0x00, 0xff });
                else data.insert(data.end(), { alpha, uint8_t(0x20 + x * 0x30), uint8_t(0xe0 - y * 0x35), uint8_t(0x40 + ((x + y) % 3) * 0x50) });
            }
            pixmapData = {
                (uint32_t(CRAFTMICRO_PIXMAP_MAGIC) << 8) | CRAFTMICRO_PIXMAP_VERSION, uint32_t(PixelFormat::ARGB8888), 0,
                uint16_t(w), uint16_t(h), uint16_t(w), uint16_t(h), nullptr, data.data()
            };
        }
    };

    const color888 BILINEAR_BACKGROUND = 0x204060;

    // Compare the display with what a sprite with bilinear sampling must show,
    // calculated here in double precision from the global matrix of the sprite:
    // the 4 pixels of the tile around the centre of each display pixel, mixed
    // with premultiplied alpha, with transparent pixels outside the tile, over
    // the background. Each channel can differ by `tolerance`.
    // With `steps` above 0 the position between two pixels of the tile is rounded
    // down to that number of steps (Sampling::bilinear has 4). A position
    // that is very near a step can be on either side of it in the fixed point
    // of the sprite, so a pixel is right if it has the color of either side.
    // Returns the number of pixels that are not the background
    int requireBilinear(TestDisplay& display, Sprite* sprite, const PixmapData* data, int tile, int tolerance = 3, int steps = 0) {
        const Matrix* m = sprite->transform();
        double det = double(m->a) * m->d - double(m->b) * m->c;
        Pixmap pixmap(data);
        const int tw = data->tileWidth, th = data->tileHeight;
        int covered = 0, worst = 0, worstX = -1, worstY = -1;
        // The color and the coverage at a position of the tile
        auto sample = [&](double u, double v, double* want) -> double {
            int x0 = int(std::floor(u)), y0 = int(std::floor(v));
            double fx = u - x0, fy = v - y0;
            if (steps) {
                fx = std::floor(fx * steps) / steps;
                fy = std::floor(fy * steps) / steps;
            }
            double sum[4] = { 0, 0, 0, 0 };
            for (int corner = 0; corner < 4; corner++) {
                int px = x0 + (corner & 1), py = y0 + (corner >> 1);
                if (px < 0 || py < 0 || px >= tw || py >= th) continue;
                double weight = ((corner & 1) ? fx : 1 - fx) * ((corner >> 1) ? fy : 1 - fy);
                color8888 c = pixmap.getPixel((tile * th + py) * tw + px);
                double alpha = (c >> 24) / 255.0;
                sum[0] += weight * alpha;
                for (int channel = 0; channel < 3; channel++) sum[1 + channel] += weight * alpha * ((c >> (16 - channel * 8)) & 255);
            }
            for (int channel = 0; channel < 3; channel++) want[channel] = sum[1 + channel] + (1 - sum[0]) * ((BILINEAR_BACKGROUND >> (16 - channel * 8)) & 255);
            return sum[0];
        };
        for (int y = 0; y < display.height; y++) {
            for (int x = 0; x < display.width; x++) {
                double gx = x + 0.5 - m->tx, gy = y + 0.5 - m->ty;
                double u = (m->d * gx - m->c * gy) / det + sprite->originX() - 0.5;
                double v = (-m->b * gx + m->a * gy) / det + sprite->originY() - 0.5;
                color888 got = display.at(x, y);
                double want[3];
                if (sample(u, v, want) > 0.02) covered++;
                int best = 1000;
                // Without steps one position, with steps the 4 positions around it
                const double near = 1.0 / 512;
                for (int side = 0; side < (steps ? 4 : 1); side++) {
                    if (steps) sample(u + ((side & 1) ? near : -near), v + ((side >> 1) ? near : -near), want);
                    int difference = 0;
                    for (int channel = 0; channel < 3; channel++) {
                        int d = int(std::fabs(want[channel] - double((got >> (16 - channel * 8)) & 255)) + 0.5);
                        if (d > difference) difference = d;
                    }
                    if (difference < best) best = difference;
                }
                if (best > worst) {
                    worst = best;
                    worstX = x;
                    worstY = y;
                }
            }
        }
        CAPTURE(worstX, worstY);
        REQUIRE(worst <= tolerance);
        return covered;
    }
}

TEST_CASE("Sprite: bilinear sampling at any scale and rotation", "[sprite]") {
    // 0: colors in the data, 1: a palette with indexes of 4 bits, 2: a palette with
    // indexes of 3 bits, 3: colors in the data, some transparent
    for (int kind : { 0, 1, 2, 3 }) {
        for (const TransformCase& c : TRANSFORMS) {
            for (int tile : { 0, 1 }) {
                if (kind == 3 && tile == 1) continue;
                CAPTURE(kind, c.x, c.y, c.rotation, c.scaleX, c.scaleY, c.centre, tile);
                TestPixmap small(kind == 1);
                PackedPixmap packed(7, 5, 2);
                AlphaPixmap withAlpha;
                const PixmapData* data = (kind == 2) ? &packed.pixmapData : (kind == 3) ? &withAlpha.pixmapData : &small.pixmapData;
                TestDisplay display(BIG_W, BIG_H);
                App app(&display);
                app.stage->backgroundColor(BILINEAR_BACKGROUND);
                Sprite* sprite = Sprite::Create(data, tile);
                sprite->sampling(Sampling::bilinearFine);
                REQUIRE(sprite->sampling() == Sampling::bilinearFine);
                applyCase(sprite, c);
                app.stage->addChild(sprite);
                app.update();
                REQUIRE(requireBilinear(display, sprite, data, tile) > 0);
            }
        }
    }
}

TEST_CASE("Sprite: bilinear sampling mixes the pixels of an enlarged tile", "[sprite]") {
    // Two pixels, black and white, 4 times as wide: between the centres of the two
    // pixels the color changes in even steps, and outside them the tile is mixed
    // with the background (here black, so the white side gets darker)
    const uint8_t pixels[] = { 0xff, 0, 0, 0, 0xff, 0xff, 0xff, 0xff };
    PixmapData data = {
        (uint32_t(CRAFTMICRO_PIXMAP_MAGIC) << 8) | CRAFTMICRO_PIXMAP_VERSION, uint32_t(PixelFormat::ARGB8888), 0,
        2, 1, 2, 1, nullptr, pixels
    };
    TestDisplay display(DISPLAY_W, DISPLAY_H);
    App app(&display);
    app.stage->backgroundColor(0x000000);
    Sprite* sprite = Sprite::Create(&data);
    sprite->sampling(Sampling::bilinearFine);
    sprite->position(2, 4);
    sprite->scale(4, 1.0001);
    app.stage->addChild(sprite);
    app.update();
    // Display pixel x has its centre at (x + 0.5 - 2) / 4 in the tile. The centres
    // of the tile pixels are at 0.5 and 1.5: display pixels 3.5 and 7.5
    int previous = -1;
    for (int x = 4; x <= 7; x++) {
        int red = display.at(x, 4) >> 16;
        REQUIRE(red > previous);
        previous = red;
    }
    REQUIRE((display.at(4, 4) >> 16) == Approx(32).margin(3));
    REQUIRE((display.at(7, 4) >> 16) == Approx(223).margin(3));
    // The tile ends at display pixel 10. Half a tile pixel (2 display pixels)
    // outside it the white side still shows, weaker with each pixel
    for (int x = 8; x <= 10; x++) REQUIRE((display.at(x, 4) >> 16) > (display.at(x + 1, 4) >> 16));
    REQUIRE((display.at(11, 4) >> 16) == Approx(32).margin(3));
    // The black side ends 2 display pixels before the tile, and shows nothing on black
    REQUIRE(display.at(0, 4) == 0);
    // Nearest sampling has two colors only
    sprite->sampling(Sampling::nearest);
    app.update();
    for (int x = 0; x < DISPLAY_W; x++) {
        color888 want = (x >= 6 && x < 10) ? 0xffffff : 0x000000;
        REQUIRE(display.at(x, 4) == want);
    }
}

TEST_CASE("Sprite: bilinear sampling does not change a sprite at a right angle", "[sprite]") {
    for (craft::float_t rotation : { 0.0, 90.0, 180.0, 270.0 }) {
        PackedPixmap pixmap(7, 5, 1);
        std::vector<uint8_t> pictures[3];
        for (int bilinear = 0; bilinear < 3; bilinear++) {
            TestDisplay display(BIG_W, BIG_H);
            App app(&display);
            app.stage->backgroundColor(BILINEAR_BACKGROUND);
            Sprite* sprite = Sprite::Create(&pixmap.pixmapData);
            sprite->sampling(bilinear == 0 ? Sampling::nearest : bilinear == 1 ? Sampling::bilinearFine : Sampling::bilinear);
            sprite->origin(OriginType::center);
            sprite->position(20, 16);
            sprite->rotation(rotation);
            sprite->scale(-1, 1);
            app.stage->addChild(sprite);
            app.update();
            pictures[bilinear] = display.pixels;
        }
        REQUIRE(pictures[0] == pictures[1]);
        REQUIRE(pictures[0] == pictures[2]);
    }
}

TEST_CASE("Sprite: a redraw of one area of a sprite with bilinear sampling", "[sprite]") {
    for (const TransformCase& c : TRANSFORMS) {
        CAPTURE(c.x, c.y, c.rotation, c.scaleX, c.scaleY, c.centre);
        AlphaPixmap pixmap;
        TestDisplay display(BIG_W, BIG_H);
        App app(&display);
        app.stage->backgroundColor(BILINEAR_BACKGROUND);
        Sprite* sprite = Sprite::Create(&pixmap.pixmapData);
        sprite->sampling(Sampling::bilinearFine);
        applyCase(sprite, c);
        app.stage->addChild(sprite);
        app.update();
        std::vector<uint8_t> full = display.pixels;

        // Boxes over parts of the sprite are shown and then hidden. The stage then
        // draws only those areas again, in runs that start anywhere in a line
        int left = std::max<int>(sprite->globalBounds->x, 0), right = std::min<int>(sprite->globalBounds->x2, BIG_W - 1);
        int top = std::max<int>(sprite->globalBounds->y, 0), bottom = std::min<int>(sprite->globalBounds->y2, BIG_H - 1);
        for (int part = 0; part < 4; part++) {
            Box* box = Box::Create(left + (right - left) * part / 4, top + (bottom - top) * part / 4, 2, 2);
            box->color = 0x123456;
            app.stage->addChild(box);
            app.update();
            box->visible(false);
            app.update();
            REQUIRE(display.pixels == full);
        }

        // The sampling changes the picture, and changing it back gives the first picture
        sprite->sampling(Sampling::nearest);
        app.update();
        REQUIRE(display.pixels != full);
        sprite->sampling(Sampling::bilinearFine);
        app.update();
        REQUIRE(display.pixels == full);
    }
}

TEST_CASE("Sprite: stamp blend mode with bilinear sampling", "[sprite]") {
    // The blue channel is the alpha of the stamp color: a tile of one pixel with
    // full blue, 4 times the size. Its middle has the stamp color, and its outline
    // is mixed with the background
    const uint8_t pixels[] = { 0xff, 0, 0, 0xff };
    PixmapData data = {
        (uint32_t(CRAFTMICRO_PIXMAP_MAGIC) << 8) | CRAFTMICRO_PIXMAP_VERSION, uint32_t(PixelFormat::ARGB8888), 0,
        1, 1, 1, 1, nullptr, pixels
    };
    TestDisplay display(DISPLAY_W, DISPLAY_H);
    App app(&display);
    app.stage->backgroundColor(0x000000);
    Sprite* sprite = Sprite::Create(&data);
    sprite->sampling(Sampling::bilinearFine);
    sprite->blendMode = BlendMode::Stamp;
    sprite->color = 0x00c800;
    sprite->origin(OriginType::center);
    sprite->position(6, 5);
    sprite->scale(4, 4);
    app.stage->addChild(sprite);
    app.update();
    // The centre of the tile pixel is at (6, 5), between 4 display pixels that are
    // 1/8 of a tile pixel from it in each direction: (7/8)^2 of the stamp color
    int middle = (display.at(5, 4) >> 8) & 255;
    REQUIRE(middle == Approx(200 * 0.765625).margin(3));
    // Towards the outline the stamp color gets weaker, and it ends 4 pixels from the centre
    REQUIRE(((display.at(6, 4) >> 8) & 255) == middle);
    int previous = middle;
    for (int x = 7; x <= 9; x++) {
        int green = (display.at(x, 4) >> 8) & 255;
        REQUIRE(green < previous);
        REQUIRE(green > 0);
        REQUIRE((display.at(x, 4) & 0xff00ff) == 0);
        previous = green;
    }
    REQUIRE(display.at(10, 4) == 0);
}

TEST_CASE("Sprite: a pixmap without alpha is drawn as the same colors with alpha", "[sprite]") {
    // RGB888 and ARGB8888 data are read by code of their own. Both must give the
    // same display at right angles, at any scale and rotation, and with either
    // sampling
    TestPixmap withAlpha(false);
    std::vector<uint8_t> rgb;
    for (size_t i = 0; i < withAlpha.data.size(); i += 4) rgb.insert(rgb.end(), { withAlpha.data[i + 1], withAlpha.data[i + 2], withAlpha.data[i + 3] });
    PixmapData rgbData = withAlpha.pixmapData;
    rgbData.pixelFormat = uint32_t(PixelFormat::RGB888);
    rgbData.data = rgb.data();

    std::vector<TransformCase> cases(std::begin(TRANSFORMS), std::end(TRANSFORMS));
    for (float_t rotation : { 0, 90, 180, 270 }) {
        cases.push_back({ 20, 16, rotation, 1, 1, false });
        cases.push_back({ 20, 16, rotation, -1, 1, true });
    }
    for (Sampling sampling : { Sampling::nearest, Sampling::bilinearFine, Sampling::bilinear }) {
        for (const TransformCase& c : cases) {
            for (int tile : { 0, 1 }) {
                CAPTURE(int(sampling), c.x, c.y, c.rotation, c.scaleX, c.scaleY, c.centre, tile);
                TestDisplay expected(BIG_W, BIG_H);
                TestDisplay display(BIG_W, BIG_H);
                int drawn = 0;
                for (int pass = 0; pass < 2; pass++) {
                    TestDisplay& target = pass ? display : expected;
                    App app(&target);
                    app.stage->backgroundColor(BILINEAR_BACKGROUND);
                    Sprite* sprite = Sprite::Create(pass ? &rgbData : &withAlpha.pixmapData, tile);
                    sprite->sampling(sampling);
                    applyCase(sprite, c);
                    app.stage->addChild(sprite);
                    app.update();
                }
                for (int y = 0; y < BIG_H; y++) {
                    for (int x = 0; x < BIG_W; x++) {
                        if (expected.at(x, y) != BILINEAR_BACKGROUND) drawn++;
                    }
                }
                REQUIRE(display.pixels == expected.pixels);
                // At the smallest scale with nearest sampling the tile can cover no centre of a pixel
                if (c.scaleX > 0.45 || sampling != Sampling::nearest) REQUIRE(drawn > 0);
            }
        }
    }
}

TEST_CASE("Sprite: fast bilinear sampling at any scale and rotation", "[sprite]") {
    // As the test of bilinear sampling, with the position between two pixels of
    // the tile in 4 steps.
    // 0: colors in the data, 1: a palette with indexes of 4 bits, 2: a palette with
    // indexes of 3 bits, 3: colors in the data, some transparent
    for (int kind : { 0, 1, 2, 3 }) {
        for (const TransformCase& c : TRANSFORMS) {
            for (int tile : { 0, 1 }) {
                if (kind == 3 && tile == 1) continue;
                CAPTURE(kind, c.x, c.y, c.rotation, c.scaleX, c.scaleY, c.centre, tile);
                TestPixmap small(kind == 1);
                PackedPixmap packed(7, 5, 2);
                AlphaPixmap withAlpha;
                const PixmapData* data = (kind == 2) ? &packed.pixmapData : (kind == 3) ? &withAlpha.pixmapData : &small.pixmapData;
                TestDisplay display(BIG_W, BIG_H);
                App app(&display);
                app.stage->backgroundColor(BILINEAR_BACKGROUND);
                Sprite* sprite = Sprite::Create(data, tile);
                sprite->sampling(Sampling::bilinear);
                REQUIRE(sprite->sampling() == Sampling::bilinear);
                applyCase(sprite, c);
                app.stage->addChild(sprite);
                app.update();
                REQUIRE(requireBilinear(display, sprite, data, tile, 3, 4) > 0);
            }
        }
    }
}

TEST_CASE("Sprite: fast bilinear sampling has 4 steps between two pixels", "[sprite]") {
    // Two pixels, black and white, 8 times as wide: the 8 display pixels between
    // the centres of the two have 4 values, each twice
    static const uint8_t pixels[] = { 0xff, 0, 0, 0, 0xff, 0xff, 0xff, 0xff };
    static const PixmapData data = {
        (uint32_t(CRAFTMICRO_PIXMAP_MAGIC) << 8) | CRAFTMICRO_PIXMAP_VERSION, uint32_t(PixelFormat::ARGB8888), 0,
        2, 1, 2, 1, nullptr, pixels
    };
    TestDisplay display(BIG_W, 4);
    App app(&display);
    app.stage->backgroundColor(0x000000);
    Sprite* sprite = Sprite::Create(&data);
    sprite->sampling(Sampling::bilinear);
    sprite->position(4, 1);
    sprite->scale(8, 1);
    app.stage->addChild(sprite);
    app.update();
    // The centre of the black pixel is at x = 8 and that of the white pixel at 16
    const int expected[] = { 0, 0, 63, 63, 127, 127, 191, 191 };
    for (int i = 0; i < 8; i++) {
        CAPTURE(i);
        REQUIRE(int(display.at(8 + i, 1) & 255) == expected[i]);
    }
    REQUIRE((display.at(16, 1) & 255) == 255);
}

TEST_CASE("Sprite: a new sprite has bilinear sampling", "[sprite]") {
    TestPixmap pixmap(false);
    Sprite* sprite = Sprite::Create(&pixmap.pixmapData);
    REQUIRE(sprite->sampling() == Sampling::bilinear);
    sprite->sampling(Sampling::nearest);
    REQUIRE(sprite->sampling() == Sampling::nearest);
    // A sprite that is used again starts with the default
    sprite->recycle();
    sprite = Sprite::Create(&pixmap.pixmapData);
    REQUIRE(sprite->sampling() == Sampling::bilinear);
    sprite->recycle();
}

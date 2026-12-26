#include "catch.hpp"
#include <vector>
#include "display/App.h"
#include "display/Box.h"
#include "display/World.h"

using namespace craft;

namespace {
    // A display without a framebuffer, which counts the pixels that are sent to it
    class WorldDisplay : public Display {
    public:
        std::vector<uint8_t> pixels;
        ClipRect area;
        int cursor = 0;
        int sent = 0;
        WorldDisplay(int w, int h) {
            pixelFormat = PixelFormat::RGB888;
            width = w;
            height = h;
            bufferPixels = w;
            pixels.resize(w * h * 3);
        }
        void drawBegin(ClipRect* a) override {
            area = *a;
            cursor = 0;
        }
        void drawPixels888(const uint8_t* data, int count) override {
            sent += count;
            while (count--) {
                int x = area.x + cursor % area.width;
                int y = area.y + cursor / area.width;
                for (int i = 0; i < 3; i++) pixels[(y * width + x) * 3 + i] = *data++;
                cursor++;
            }
        }
        uint32_t at(int x, int y) {
            uint8_t* p = &pixels[(y * width + x) * 3];
            return (p[0] << 16) | (p[1] << 8) | p[2];
        }
    };

    // Colors: R, G and B are tiles, W and K are characters, _ is the background of the stage
    const uint32_t R = 0xff0000, G = 0x00ff00, B = 0x0000ff, W = 0xffffff, K = 0x000000, _ = 0x808080;

    #define OPAQUE(c) 0xff, (uint8_t)((c) >> 16), (uint8_t)((c) >> 8), (uint8_t)(c)

    // Three tiles of 2x2 pixels, each in one color: 0 red, 1 green, 2 blue
    const uint8_t sheetData[] = {
        OPAQUE(R), OPAQUE(R), OPAQUE(R), OPAQUE(R),
        OPAQUE(G), OPAQUE(G), OPAQUE(G), OPAQUE(G),
        OPAQUE(B), OPAQUE(B), OPAQUE(B), OPAQUE(B),
    };
    const PixmapData sheet = {
        .header = 0xB5707801,
        .pixelFormat = (uint8_t)PixelFormat::ARGB8888,
        .transparentColor = 0,
        .width = 6,
        .height = 2,
        .tileWidth = 2,
        .tileHeight = 2,
        .palette = nullptr,
        .data = sheetData,
    };

    // Prefab 0 is a green tile and prefab 1 is a blue tile, each with its origin at
    // the bottom-left corner
    const TileItemData items[] = {
        { 1, 0, -2, 0, 0 },
        { 2, 0, -2, 0, 0 },
    };
    const PrefabData prefabList[] = {
        { 0, 1, 0, -2, 2, 2 },
        { 1, 1, 0, -2, 2, 2 },
    };
    const uint16_t GREEN = 0, BLUE = 1;
    const TileStackData noStacks[] = { { 0, 0, 0 } };
    const TileEffectData noEffects[] = { { 0, 0, 0, 0, 0 } };
    const PrefabMapData prefabs = {
        .header = 0xB5706602,
        .prefabCount = 2,
        .stackCount = 0,
        .itemCount = 2,
        .effectCount = 0,
        .maxAbove = 2,
        .maxBelow = 0,
        .prefabs = prefabList,
        .stacks = noStacks,
        .items = items,
        .effects = noEffects,
    };

    // A map of 3x3 cells (6x6 pixels) with two layers. Layer 0 has a grid with one red
    // tile in the top-left cell. Layer 1 has one green tile whose depth line is at y = 4:
    //   . . . . . .
    //   . . . . . .
    //   . . G G . .
    //   . . G G . .
    const uint16_t E = CRAFTMICRO_TILEMAP_EMPTY;
    const uint16_t cells[] = {
        0, E, E,
        E, E, E,
        E, E, E,
    };
    const PlacementData placements[] = { { 2, 4, GREEN, 0, 0 } };
    const TileMapLayerData layers[] = {
        { cells, nullptr, 0, 0, 0 },
        { nullptr, placements, 1, 0, 0 },
    };
    const TileMapData mapData = { 0xB5746D02, 3, 3, 2, 0, 3, layers };

    struct Fixture {
        WorldDisplay display;
        App app;
        TileMap tileMap;
        World* world;
        Fixture(int w = 6, int h = 6, uint8_t characterLayer = 1) : display(w, h), app(&display), tileMap(&sheet, &prefabs, &mapData) {
            app.stage->backgroundColor(_);
            world = World::Create(&tileMap, 0, 0, w, h, characterLayer);
            app.stage->addChild(world);
            app.update();
        }
        // A character of 2x2 pixels in one color, with its origin at the bottom-left
        // corner, so that its y position is its depth line
        Box* character(uint32_t color, int x, int y) {
            Box* box = Box::Create(0, 0, 2, 2);
            box->color = color;
            box->origin(OriginType::leftBottom);
            box->x(x);
            box->y(y);
            world->addCharacter(box);
            return box;
        }
        // The number of pixels that the last check sent to the display, before its full redraw
        int redrawn = 0;
        void check(std::vector<uint32_t> expected) {
            // The picture after drawing only what changed
            display.sent = 0;
            app.update();
            redrawn = display.sent;
            std::vector<uint32_t> actual;
            for (int y = 0; y < display.height; y++) {
                for (int x = 0; x < display.width; x++) actual.push_back(display.at(x, y));
            }
            REQUIRE(actual == expected);
            // It is the same as the picture after drawing everything
            std::vector<uint8_t> partial = display.pixels;
            app.stage->dirty();
            app.update();
            bool same = partial == display.pixels;
            REQUIRE(same);
        }
    };
}

TEST_CASE("World draws all layers of a tile map") {
    Fixture f;
    f.check({
        R, R, _, _, _, _,
        R, R, _, _, _, _,
        _, _, G, G, _, _,
        _, _, G, G, _, _,
        _, _, _, _, _, _,
        _, _, _, _, _, _,
    });
    CHECK(f.world->characterLayer() == 1);
    CHECK(f.world->characterCount() == 0);
    CHECK(f.world->tileMap() == &f.tileMap);
}

TEST_CASE("World draws a character in front of or behind a placement by depth") {
    Fixture f;
    // The feet of the character are one line under the base of the green tile, so
    // the character is in front
    Box* hero = f.character(W, 3, 5);
    f.check({
        R, R, _, _, _, _,
        R, R, _, _, _, _,
        _, _, G, G, _, _,
        _, _, G, W, W, _,
        _, _, _, W, W, _,
        _, _, _, _, _, _,
    });
    // The same depth line as the green tile: the character is still in front
    hero->y(4);
    f.check({
        R, R, _, _, _, _,
        R, R, _, _, _, _,
        _, _, G, W, W, _,
        _, _, G, W, W, _,
        _, _, _, _, _, _,
        _, _, _, _, _, _,
    });
    // Only the area where the character was and is: 2 x 3 pixels
    CHECK(f.redrawn == 6);
    // One line higher: the character is behind
    hero->y(3);
    f.check({
        R, R, _, _, _, _,
        R, R, _, W, W, _,
        _, _, G, G, W, _,
        _, _, G, G, _, _,
        _, _, _, _, _, _,
        _, _, _, _, _, _,
    });
    // And in front again
    hero->y(5);
    f.check({
        R, R, _, _, _, _,
        R, R, _, _, _, _,
        _, _, G, G, _, _,
        _, _, G, W, W, _,
        _, _, _, W, W, _,
        _, _, _, _, _, _,
    });
    // The grid of the layer under the character layer is always behind the character
    hero->x(1);
    hero->y(2);
    f.check({
        R, W, W, _, _, _,
        R, W, W, _, _, _,
        _, _, G, G, _, _,
        _, _, G, G, _, _,
        _, _, _, _, _, _,
        _, _, _, _, _, _,
    });
}

TEST_CASE("World draws characters in the order of their depth") {
    Fixture f;
    // White is lower than black, so white is in front of black. The green tile is
    // between them: in front of black and behind white
    Box* white = f.character(W, 3, 5);
    Box* black = f.character(K, 1, 3);
    f.check({
        R, R, _, _, _, _,
        R, K, K, _, _, _,
        _, K, G, G, _, _,
        _, _, G, W, W, _,
        _, _, _, W, W, _,
        _, _, _, _, _, _,
    });
    CHECK(f.world->characterCount() == 2);
    // Black walks down past the green tile and past white
    black->x(2);
    black->y(6);
    f.check({
        R, R, _, _, _, _,
        R, R, _, _, _, _,
        _, _, G, G, _, _,
        _, _, G, W, W, _,
        _, _, K, K, W, _,
        _, _, K, K, _, _,
    });
    // The two characters change their order. Only the rectangle that holds black
    // before and after is redrawn (3 x 5 pixels), not the whole view (36 pixels)
    CHECK(f.redrawn == 15);
    // White walks up behind the green tile
    white->x(3);
    white->y(3);
    f.check({
        R, R, _, _, _, _,
        R, R, _, W, W, _,
        _, _, G, G, W, _,
        _, _, G, G, _, _,
        _, _, K, K, _, _,
        _, _, K, K, _, _,
    });
    // A character that is removed is not drawn and not deleted
    CHECK(f.world->removeCharacter(black));
    CHECK_FALSE(f.world->removeCharacter(black));
    CHECK(f.world->characterCount() == 1);
    f.check({
        R, R, _, _, _, _,
        R, R, _, W, W, _,
        _, _, G, G, W, _,
        _, _, G, G, _, _,
        _, _, _, _, _, _,
        _, _, _, _, _, _,
    });
    // Only the area where the character was
    CHECK(f.redrawn == 4);
    CHECK(black->y() == 6);
    black->recycle();
}

TEST_CASE("World draws a placement that is added in depth order") {
    Fixture f;
    f.character(W, 3, 5);
    // A blue tile with its base under the feet of the character is in front of it,
    // and one with its base above is behind it
    uint32_t front = f.world->addPlacement(1, BLUE, 4, 6);
    REQUIRE(front != CRAFTMICRO_TILEMAP_NO_PLACEMENT);
    f.check({
        R, R, _, _, _, _,
        R, R, _, _, _, _,
        _, _, G, G, _, _,
        _, _, G, W, W, _,
        _, _, _, W, B, B,
        _, _, _, _, B, B,
    });
    // Only the rectangle that holds the new character and the placement (3 x 3 pixels)
    CHECK(f.redrawn == 9);
    CHECK(f.world->removePlacement(1, front));
    f.check({
        R, R, _, _, _, _,
        R, R, _, _, _, _,
        _, _, G, G, _, _,
        _, _, G, W, W, _,
        _, _, _, W, W, _,
        _, _, _, _, _, _,
    });
    // Only the area where the placement was
    CHECK(f.redrawn == 4);
    f.world->addPlacement(1, BLUE, 4, 4);
    f.check({
        R, R, _, _, _, _,
        R, R, _, _, _, _,
        _, _, G, G, B, B,
        _, _, G, W, W, B,
        _, _, _, W, W, _,
        _, _, _, _, _, _,
    });
    // A placement in a layer under the character layer is always behind the character
    f.world->addPlacement(0, BLUE, 3, 5);
    f.check({
        R, R, _, _, _, _,
        R, R, _, _, _, _,
        _, _, G, G, B, B,
        _, _, G, W, W, B,
        _, _, _, W, W, _,
        _, _, _, _, _, _,
    });
    CHECK(f.world->addPlacement(2, BLUE, 0, 0) == CRAFTMICRO_TILEMAP_NO_PLACEMENT);
}

TEST_CASE("World draws the layers over the character layer in front of the characters") {
    // The character layer is layer 0, so the green tile of layer 1 is always in front
    Fixture f(6, 6, 0);
    f.character(W, 3, 5);
    f.check({
        R, R, _, _, _, _,
        R, R, _, _, _, _,
        _, _, G, G, _, _,
        _, _, G, G, W, _,
        _, _, _, W, W, _,
        _, _, _, _, _, _,
    });
}

TEST_CASE("World view moves the layers and the characters") {
    Fixture f;
    Box* hero = f.character(W, 3, 5);
    f.world->view(2, 2);
    CHECK(f.world->viewX() == 2);
    CHECK(f.world->viewY() == 2);
    f.check({
        G, G, _, _, _, _,
        G, W, W, _, _, _,
        _, W, W, _, _, _,
        _, _, _, _, _, _,
        _, _, _, _, _, _,
        _, _, _, _, _, _,
    });
    // The position of the character is still in pixels of the tile map
    CHECK(hero->x() == 3);
    hero->y(3);
    f.check({
        G, G, W, _, _, _,
        G, G, _, _, _, _,
        _, _, _, _, _, _,
        _, _, _, _, _, _,
        _, _, _, _, _, _,
        _, _, _, _, _, _,
    });
    f.world->view(-1, 0);
    f.check({
        _, R, R, _, _, _,
        _, R, R, _, W, W,
        _, _, _, G, G, W,
        _, _, _, G, G, _,
        _, _, _, _, _, _,
        _, _, _, _, _, _,
    });
}

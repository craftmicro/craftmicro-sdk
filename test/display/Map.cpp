#include "catch.hpp"
#include <vector>
#include "display/App.h"
#include "display/Map.h"
#include "resources/tiny_town_tiles.h"
#include "resources/tiny_town.h"

using namespace craft;

namespace {
    class MapDisplay : public Display {
    public:
        std::vector<uint8_t> pixels;
        MapDisplay(int w, int h) {
            pixelFormat = PixelFormat::RGB888;
            width = w;
            height = h;
            pixels.resize(w * h * 3);
            framebuffer = pixels.data();
        }
        uint32_t at(int x, int y) {
            uint8_t* p = &pixels[(y * width + x) * 3];
            return (p[0] << 16) | (p[1] << 8) | p[2];
        }
    };

    // Colors of the test tilesheet
    const uint32_t R = 0xff0000, A = 0x101010, B = 0x202020, C = 0x303030, D = 0x404040, G = 0x00ff00;
    // The background of the stage, which is seen where the map is transparent
    const uint32_t _ = 0x0000ff;

    #define OPAQUE(c) 0xff, (uint8_t)((c) >> 16), (uint8_t)((c) >> 8), (uint8_t)(c)
    #define CLEAR 0x00, 0x00, 0x00, 0x00

    // Four tiles of 2x2 pixels, stored tile by tile as ARGB8888:
    //   0: red        1: A B      2: G .      3: . .
    //                    C D         . .         . .
    const uint8_t sheetData[] = {
        OPAQUE(R), OPAQUE(R), OPAQUE(R), OPAQUE(R),
        OPAQUE(A), OPAQUE(B), OPAQUE(C), OPAQUE(D),
        OPAQUE(G), CLEAR, CLEAR, CLEAR,
        CLEAR, CLEAR, CLEAR, CLEAR,
    };
    const PixmapData sheet = {
        .header = 0xB5707801,
        .pixelFormat = (uint8_t)PixelFormat::ARGB8888,
        .transparentColor = 0,
        .width = 8,
        .height = 2,
        .tileWidth = 2,
        .tileHeight = 2,
        .palette = nullptr,
        .data = sheetData,
    };
    const uint8_t sheetFlags[] = { 1, 1, 0, 2 };

    const uint8_t FX = (uint8_t)PrefabTransformFlag::FlipX;
    const uint8_t FY = (uint8_t)PrefabTransformFlag::FlipY;
    const uint8_t R90 = (uint8_t)PrefabTransformFlag::Rotate90;
    const uint8_t R180 = (uint8_t)PrefabTransformFlag::Rotate180;
    const uint8_t R270 = (uint8_t)PrefabTransformFlag::Rotate270;
    const uint8_t STAMP = (uint8_t)PrefabTransformFlag::Stamp;
    const uint8_t ALPHA = (uint8_t)PrefabTransformFlag::Alpha;
    const uint8_t TINT = (uint8_t)PrefabTransformFlag::Tint;
    const uint8_t WRAP = (uint8_t)PrefabTransformFlag::Wrap;

    // Position value for an offset
    constexpr uint8_t offset(int dx, int dy) { return (uint8_t)(((dx + 8) << 4) | (dy + 8)); }

    const PrefabItemData items[] = {
        { 1, 0x88, FX, 0 },             // 0
        { 1, 0x88, FY, 0 },             // 1
        { 1, 0x88, R90, 0 },            // 2
        { 1, 0x88, R180, 0 },           // 3
        { 1, 0x88, R270, 0 },           // 4
        { 1, 0x88, (uint8_t)(FX | R90), 0 }, // 5
        { 1, offset(1, 0), 0, 0 },      // 6
        { 1, offset(-1, 1), 0, 0 },     // 7
        { 0, 0x88, 0, 0 },              // 8: red, with
        { 2, 0x88, 0, 0 },              // 9: green corner over it
        { 1, 0x88, 0, 0 },              // 10: hidden under
        { 0, 0x88, 0, 0 },              // 11: red, with
        { 2, offset(1, 0), FY, 0 },     // 12: green corner, flipped in y and moved right, over it
        { 3, 0x88, 0, 0 },              // 13: a tile with no pixels
        { 1, offset(1, 0), WRAP, 0 },   // 14
        { 1, offset(-1, 1), WRAP, 0 },  // 15
        { 1, 0x88, STAMP, 0x123456 },   // 16
        { 0, 0x88, 0, 0 },              // 17: red, with
        { 2, 0x88, STAMP, 0xffffff },   // 18: the green corner in white over it
        { 1, 0x88, TINT, 0xffffffff },  // 19: tinted to white by the full amount
        { 0, 0x88, TINT, 0x80000000 },  // 20: red tinted to black by half
        { 0, 0x88, ALPHA, 0x80000000 }, // 21: red with half alpha
        { 0, 0x88, (uint8_t)(STAMP | ALPHA), 0x00ffffff }, // 22: alpha 0
        { 0, 0x88, (uint8_t)(STAMP | ALPHA), 0x80ffffff }, // 23: white with half alpha
        { 2, 0x88, TINT, 0xff000000 },  // 24: the green corner tinted to black
    };
    // Prefab tiles: first item, count, flags. A cell refers to tile n with the value 4 + n
    const PrefabTileData tiles[] = {
        { 0, 1, 1 }, { 1, 1, 1 }, { 2, 1, 1 }, { 3, 1, 1 }, { 4, 1, 1 }, { 5, 1, 1 },
        { 6, 1, 0 }, { 7, 1, 0 },
        { 8, 2, 1 },
        { 10, 3, 1 },
        { 13, 1, 0 },
        { 14, 1, 1 }, { 15, 1, 1 },    // 11, 12
        { 16, 1, 1 }, { 17, 2, 1 },    // 13, 14
        { 19, 1, 1 }, { 20, 1, 1 },    // 15, 16
        { 21, 1, 0 }, { 22, 1, 0 }, { 23, 1, 0 }, { 24, 1, 0 },   // 17, 18, 19, 20
    };
    const PrefabData prefabList[] = { { 0x00, 0, 0 } };
    const PrefabMapData prefabs = {
        .header = 0xB5706601,
        .prefabCount = 1,
        .tileCount = 21,
        .itemCount = 25,
        .reserved = 0,
        .prefabs = prefabList,
        .tiles = tiles,
        .items = items,
    };

    TileMapData grid(uint16_t w, uint16_t h, uint8_t layers, const uint16_t* cells, uint8_t flags = 0) {
        return { 0xB5746D01, w, h, layers, flags, 4, cells, sheetFlags };
    }

    // Draws a tile map with a Map at the top-left corner of a display, and compares the picture
    struct Fixture {
        MapDisplay display;
        App app;
        TileMap tileMap;
        Map* map;
        Fixture(const TileMapData* data, int w, int h) : display(w, h), app(&display), tileMap(&sheet, &prefabs, data) {
            app.stage->backgroundColor(_);
            map = Map::Create(&tileMap, 0, 0, w, h);
            app.stage->addChild(map);
            app.update();
        }
        void check(std::vector<uint32_t> expected) {
            std::vector<uint32_t> actual;
            for (int y = 0; y < display.height; y++) {
                for (int x = 0; x < display.width; x++) actual.push_back(display.at(x, y));
            }
            REQUIRE(actual == expected);
        }
        // The picture after drawing only what changed is the same as after drawing everything
        void checkPartialRedraw() {
            app.update();
            std::vector<uint8_t> partial = display.pixels;
            app.stage->dirty();
            app.update();
            REQUIRE(partial == display.pixels);
        }
    };
}

TEST_CASE("Map draws tiles of the tilesheet") {
    const uint16_t cells[] = {
        1, 0, 2,
        0, 1, CRAFTMICRO_TILEMAP_EMPTY,
    };
    TileMapData data = grid(3, 2, 1, cells);
    Fixture f(&data, 6, 4);
    f.check({
        A, B, R, R, G, _,
        C, D, R, R, _, _,
        R, R, A, B, _, _,
        R, R, C, D, _, _,
    });
    CHECK_FALSE(f.map->isOpaque());
    CHECK(f.tileMap.pixelWidth() == 6);
    CHECK(f.tileMap.pixelHeight() == 4);
    CHECK(f.tileMap.cell(0, 2, 0) == 2);
    CHECK(f.tileMap.cell(0, 3, 0) == CRAFTMICRO_TILEMAP_EMPTY);
    CHECK(f.tileMap.cell(1, 0, 0) == CRAFTMICRO_TILEMAP_EMPTY);
}

TEST_CASE("Map draws flipped and rotated items") {
    // Tile 1, then flipped in x, flipped in y, rotated by 90, 180 and 270 degrees
    // clockwise, and flipped in x then rotated by 90 degrees
    const uint16_t cells[] = { 1, 4, 5, 6, 7, 8, 9 };
    TileMapData data = grid(7, 1, 1, cells);
    Fixture f(&data, 14, 2);
    f.check({
        A, B,  B, A,  C, D,  C, A,  D, C,  B, D,  D, B,
        C, D,  D, C,  A, B,  D, B,  B, A,  A, C,  C, A,
    });
}

TEST_CASE("Map draws moved items, and only inside their cell") {
    // Tile 1 moved right by one pixel, and tile 1 moved left by one and down by one
    const uint16_t cells[] = { 10, 11, 0 };
    TileMapData data = grid(3, 1, 1, cells);
    Fixture f(&data, 6, 2);
    f.check({
        _, A,  _, _,  R, R,
        _, C,  B, _,  R, R,
    });
}

TEST_CASE("Map draws the items of a cell over each other") {
    SECTION("Items of one prefab tile") {
        // Red with the green corner over it. Then a hidden item under red, with the
        // green corner flipped and moved to the bottom-right corner. Then a tile with no pixels
        const uint16_t cells[] = { 12, 13, 14 };
        TileMapData data = grid(3, 1, 1, cells);
        Fixture f(&data, 6, 2);
        f.check({
            G, R,  R, R,  _, _,
            R, R,  R, G,  _, _,
        });
        TileMapItem found[CRAFTMICRO_TILEMAP_MAX_ITEMS];
        bool firstIsOpaque = false;
        // The item under the opaque red tile is left out
        CHECK(f.tileMap.getItems(1, 0, found, firstIsOpaque) == 2);
        CHECK(firstIsOpaque);
        CHECK(found[0].index == 0);
        CHECK(f.tileMap.getItems(2, 0, found, firstIsOpaque) == 0);
        CHECK(f.tileMap.getItems(5, 0, found, firstIsOpaque) == 0);
    }
    SECTION("Layers") {
        const uint16_t cells[] = {
            // Layer 0
            1, 0, CRAFTMICRO_TILEMAP_EMPTY,
            // Layer 1
            2, CRAFTMICRO_TILEMAP_EMPTY, 2,
        };
        TileMapData data = grid(3, 1, 2, cells);
        Fixture f(&data, 6, 2);
        f.check({
            G, B,  R, R,  G, _,
            C, D,  R, R,  _, _,
        });
    }
}

TEST_CASE("Map draws moved items that wrap around") {
    // Tile 1 moved right by one pixel, and tile 1 moved left by one and down by one.
    // The parts that leave the cell are drawn at the opposite side
    const uint16_t cells[] = { 15, 16 };
    TileMapData data = grid(2, 1, 1, cells);
    Fixture f(&data, 4, 2);
    f.check({
        B, A,  D, C,
        D, C,  B, A,
    });
    // An opaque tile that wraps still covers the whole cell
    TileMapItem found[CRAFTMICRO_TILEMAP_MAX_ITEMS];
    bool firstIsOpaque = false;
    CHECK(f.tileMap.getItems(0, 0, found, firstIsOpaque) == 1);
    CHECK(firstIsOpaque);
    // A view that starts inside the cells reads the wrapped pixels from the correct position
    f.map->view(1, 1);
    f.checkPartialRedraw();
    CHECK(f.display.at(0, 0) == C);
    CHECK(f.display.at(1, 0) == B);
    CHECK(f.display.at(2, 0) == A);
}

TEST_CASE("Map draws the stamp, tint and alpha of items") {
    const uint32_t W = 0xffffff;
    SECTION("Stamp") {
        // Every pixel of tile 1 in one color. Then the green corner in white over red
        const uint16_t cells[] = { 17, 18 };
        TileMapData data = grid(2, 1, 1, cells);
        Fixture f(&data, 4, 2);
        f.check({
            0x123456, 0x123456,  W, R,
            0x123456, 0x123456,  R, R,
        });
    }
    SECTION("Tint") {
        // Tile 1 tinted to white by the full amount, red tinted to black by half, and
        // the green corner tinted to black: its transparent pixels stay transparent
        const uint16_t cells[] = { 19, 20, 24 };
        TileMapData data = grid(3, 1, 1, cells);
        Fixture f(&data, 6, 2);
        f.check({
            W, W,  0x7e0000, 0x7e0000,  0x000000, _,
            W, W,  0x7e0000, 0x7e0000,  _, _,
        });
    }
    SECTION("Alpha") {
        // Red with half alpha, an item with an alpha of 0, and white with half alpha.
        // The background of the stage (blue) is seen through them
        const uint16_t cells[] = { 21, 22, 23 };
        TileMapData data = grid(3, 1, 1, cells);
        Fixture f(&data, 6, 2);
        f.check({
            0x80007e, 0x80007e,  _, _,  0x8080ff, 0x8080ff,
            0x80007e, 0x80007e,  _, _,  0x8080ff, 0x8080ff,
        });
        // An opaque tile with less than full alpha does not cover the cell
        TileMapItem found[CRAFTMICRO_TILEMAP_MAX_ITEMS];
        bool firstIsOpaque = true;
        CHECK(f.tileMap.getItems(0, 0, found, firstIsOpaque) == 1);
        CHECK_FALSE(firstIsOpaque);
        CHECK(found[0].transformData == 0x80000000);
    }
    SECTION("Alpha over the layer under it") {
        // Layer 0 is tile 1. Layer 1 is white with half alpha
        const uint16_t cells[] = { 1, 23 };
        TileMapData data = grid(1, 1, 2, cells);
        Fixture f(&data, 2, 2);
        f.check({
            blendOver888(0x80ffffff, A), blendOver888(0x80ffffff, B),
            blendOver888(0x80ffffff, C), blendOver888(0x80ffffff, D),
        });
    }
}

TEST_CASE("Map view") {
    const uint16_t cells[] = {
        1, 0,
        0, 1,
    };
    TileMapData data = grid(2, 2, 1, cells, (uint8_t)TileMapFlag::Opaque);
    Fixture f(&data, 4, 4);
    CHECK(f.map->isOpaque());

    SECTION("Inside the tile map") {
        f.map->width(2);
        f.map->height(2);
        f.map->view(1, 1);
        f.checkPartialRedraw();
        CHECK(f.map->isOpaque());
        CHECK(f.display.at(0, 0) == D);
        CHECK(f.display.at(1, 0) == R);
        CHECK(f.display.at(0, 1) == R);
        CHECK(f.display.at(1, 1) == A);
        CHECK(f.display.at(2, 0) == _);
        CHECK(f.display.at(0, 2) == _);
    }
    SECTION("Partly outside the tile map") {
        f.map->view(-1, -1);
        f.checkPartialRedraw();
        CHECK_FALSE(f.map->isOpaque());
        f.check({
            _, _, _, _,
            _, A, B, R,
            _, C, D, R,
            _, R, R, A,
        });
        f.map->view(2, 3);
        f.checkPartialRedraw();
        f.check({
            C, D, _, _,
            _, _, _, _,
            _, _, _, _,
            _, _, _, _,
        });
    }
    SECTION("Outside the tile map") {
        f.map->view(100, 0);
        f.checkPartialRedraw();
        f.check(std::vector<uint32_t>(16, _));
        f.map->view(0, -100);
        f.checkPartialRedraw();
        f.check(std::vector<uint32_t>(16, _));
    }
    SECTION("Moved on the stage") {
        f.map->x(1);
        f.map->y(2);
        f.checkPartialRedraw();
        CHECK(f.display.at(0, 0) == _);
        CHECK(f.display.at(1, 2) == A);
        CHECK(f.display.at(3, 3) == R);
    }
    SECTION("No tile map") {
        f.map->tileMap(nullptr);
        f.checkPartialRedraw();
        f.check(std::vector<uint32_t>(16, _));
    }
}

TEST_CASE("Tile map of example 016") {
    // The headers made by pixmap_to_h.py and tilemap_to_h.py are accepted
    TileMap tileMap(&tiny_town_tiles, &tiny_town_prefabs, &tiny_town_map);
    CHECK(tileMap.pixelWidth() == TINY_TOWN_MAP_WIDTH * TINY_TOWN_TILE_WIDTH);
    CHECK(tileMap.pixelHeight() == TINY_TOWN_MAP_HEIGHT * TINY_TOWN_TILE_HEIGHT);
    REQUIRE(tileMap.isOpaque());

    // The script states that the map has no transparent pixel. Then the picture
    // does not depend on the background of the stage
    std::vector<uint8_t> pictures[2];
    const uint32_t backgrounds[] = { 0x000000, 0xff00ff };
    for (int i = 0; i < 2; i++) {
        MapDisplay display(tileMap.pixelWidth(), tileMap.pixelHeight());
        App app(&display);
        app.stage->backgroundColor(backgrounds[i]);
        Map* map = Map::Create(&tileMap, 0, 0, display.width, display.height);
        app.stage->addChild(map);
        CHECK(map->isOpaque());
        app.update();
        pictures[i] = display.pixels;
    }
    // Compared outside CHECK, which would otherwise print both pictures as text
    bool samePicture = pictures[0] == pictures[1];
    CHECK(samePicture);

    // Every cell holds at most the number of items that is drawn
    TileMapItem items[CRAFTMICRO_TILEMAP_MAX_ITEMS];
    bool firstIsOpaque;
    for (int row = 0; row < TINY_TOWN_MAP_HEIGHT; row++) {
        for (int column = 0; column < TINY_TOWN_MAP_WIDTH; column++) {
            int count = tileMap.getItems(column, row, items, firstIsOpaque);
            if ((count < 1) || !firstIsOpaque) {
                CAPTURE(column, row, count);
                REQUIRE(firstIsOpaque);
            }
        }
    }
}

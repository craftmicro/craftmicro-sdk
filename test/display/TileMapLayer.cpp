#include "catch.hpp"
#include <vector>
#include "display/App.h"
#include "display/TileMapLayer.h"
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
    const uint8_t FX = (uint8_t)TileTransformFlag::FlipX;
    const uint8_t FY = (uint8_t)TileTransformFlag::FlipY;
    const uint8_t R90 = (uint8_t)TileTransformFlag::Rotate90;
    const uint8_t R180 = (uint8_t)TileTransformFlag::Rotate180;
    const uint8_t R270 = (uint8_t)TileTransformFlag::Rotate270;
    const uint8_t STAMP = (uint8_t)TileEffectFlag::Stamp;
    const uint8_t TINT = (uint8_t)TileEffectFlag::Tint;
    const uint8_t ALPHA = (uint8_t)TileEffectFlag::Alpha;
    const uint8_t FLIP = (uint8_t)PlacementFlag::FlipX;

    // Effects: flags, alpha, amount, reserved, color. An item refers to effect n with n + 1
    const TileEffectData effects[] = {
        { STAMP, 0, 0, 0, 0x123456 },                       // 1
        { STAMP, 0, 0, 0, 0xffffff },                       // 2
        { TINT, 0, 255, 0, 0xffffff },                      // 3: to white by the full amount
        { TINT, 0, 0x80, 0, 0x000000 },                     // 4: to black by half
        { ALPHA, 0x80, 0, 0, 0 },                           // 5: half alpha
        { (uint8_t)(STAMP | ALPHA), 0x80, 0, 0, 0xffffff }, // 6: white with half alpha
        { TINT, 0, 255, 0, 0x000000 },                      // 7: to black by the full amount
        { (uint8_t)(TINT | ALPHA), 0x80, 255, 0, 0xffffff },// 8: to white, with half alpha
    };

    // Items: tile, x, y, transforms, effect
    const TileItemData items[] = {
        // Items of tile stacks, where x and y are not used
        { 1, 0, 0, FX, 0 },             // 0
        { 1, 0, 0, FY, 0 },             // 1
        { 1, 0, 0, R90, 0 },            // 2
        { 1, 0, 0, R180, 0 },           // 3
        { 1, 0, 0, R270, 0 },           // 4
        { 1, 0, 0, (uint8_t)(FX | R90), 0 }, // 5
        { 0, 0, 0, 0, 0 },              // 6: red, with
        { 2, 0, 0, 0, 0 },              // 7: the green corner over it
        { 1, 0, 0, 0, 1 },              // 8: stamp
        { 0, 0, 0, 0, 0 },              // 9: red, with
        { 2, 0, 0, 0, 2 },              // 10: the green corner in white over it
        { 1, 0, 0, 0, 3 },              // 11: tinted to white
        { 0, 0, 0, 0, 4 },              // 12: red tinted to black by half
        { 0, 0, 0, 0, 5 },              // 13: red with half alpha
        { 0, 0, 0, 0, 6 },              // 14: white with half alpha
        { 2, 0, 0, 0, 7 },              // 15: the green corner tinted to black
        { 0, 0, 0, 0, 8 },              // 16: red tinted to white, with half alpha
        // Items of prefabs, with a position from the origin of the prefab
        { 1, 0, -2, 0, 0 },             // 17: prefab 0
        { 1, 0, -4, 0, 0 },             // 18: prefab 1
        { 2, 0, -2, 0, 0 },             // 19
        { 1, 0, -2, 0, 0 },             // 20: prefab 2
        { 1, 3, -3, FX, 0 },            // 21
        { 1, 0, -2, R90, 0 },           // 22: prefab 3
        { 0, 0, -2, 0, 0 },             // 23: prefab 4
        { 2, 0, -2, 0, 0 },             // 24: prefab 5
    };
    // Tile stacks: first item, count. A cell refers to stack n with the value 4 + n
    const TileStackData stacks[] = {
        { 0, 1, 0 }, { 1, 1, 0 }, { 2, 1, 0 }, { 3, 1, 0 }, { 4, 1, 0 }, { 5, 1, 0 },
        { 6, 2, 0 },                                // 6
        { 8, 1, 0 }, { 9, 2, 0 },                   // 7, 8
        { 11, 1, 0 }, { 12, 1, 0 },                 // 9, 10
        { 13, 1, 0 }, { 14, 1, 0 }, { 15, 1, 0 },   // 11, 12, 13
        { 16, 1, 0 },                               // 14
    };
    // Prefabs: first item, count, and the bounding box from the origin
    const PrefabData prefabList[] = {
        { 17, 1, 0, -2, 2, 2 },     // 0: tile 1
        { 18, 2, 0, -4, 2, 4 },     // 1: tile 1 with the green corner under it
        { 20, 2, 0, -3, 5, 3 },     // 2: tile 1, and tile 1 flipped in x 3 pixels right and 1 pixel up
        { 22, 1, 0, -2, 2, 2 },     // 3: tile 1 rotated by 90 degrees
        { 23, 1, 0, -2, 2, 2 },     // 4: red
        { 24, 1, 0, -2, 2, 2 },     // 5: the green corner
    };
    const uint16_t TILE1 = 0, TALL = 1, WIDE = 2, ROTATED = 3, RED = 4, CORNER = 5;
    const PrefabMapData prefabs = {
        .header = 0xB5706602,
        .prefabCount = 6,
        .stackCount = 15,
        .itemCount = 25,
        .effectCount = 8,
        .maxAbove = 4,
        .maxBelow = 0,
        .prefabs = prefabList,
        .stacks = stacks,
        .items = items,
        .effects = effects,
    };

    TileMapLayerData gridLayer(const uint16_t* cells, uint8_t flags = 0) {
        return { cells, nullptr, 0, flags, 0 };
    }
    template <size_t N> TileMapLayerData placementLayer(const PlacementData (&placements)[N], const uint16_t* cells = nullptr, uint8_t flags = 0) {
        return { cells, placements, (uint16_t)N, flags, 0 };
    }
    TileMapData mapOf(uint16_t w, uint16_t h, const TileMapLayerData* layers, uint8_t count = 1) {
        return { 0xB5746D02, w, h, count, 0, 4, layers };
    }

    // Draws every layer of a tile map with a TileMapLayer at the top-left corner of a
    // display, and compares the picture
    struct Fixture {
        MapDisplay display;
        App app;
        TileMap tileMap;
        TileMapLayer* map;      // The object that draws layer 0
        Fixture(const TileMapData* data, int w, int h) : display(w, h), app(&display), tileMap(&sheet, &prefabs, data) {
            app.stage->backgroundColor(_);
            map = nullptr;
            for (uint8_t i = 0; i < data->layerCount; i++) {
                TileMapLayer* object = TileMapLayer::Create(&tileMap, i, 0, 0, w, h);
                app.stage->addChild(object);
                if (!map) map = object;
            }
            app.update();
        }
        void check(std::vector<uint32_t> expected) {
            app.update();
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

TEST_CASE("TileMapLayer draws tiles of the tilesheet") {
    const uint16_t cells[] = {
        1, 0, 2,
        0, 1, CRAFTMICRO_TILEMAP_EMPTY,
    };
    TileMapLayerData layer = gridLayer(cells);
    TileMapData data = mapOf(3, 2, &layer);
    Fixture f(&data, 6, 4);
    f.check({
        A, B, R, R, G, _,
        C, D, R, R, _, _,
        R, R, A, B, _, _,
        R, R, C, D, _, _,
    });
    CHECK_FALSE(f.map->isOpaque());
    CHECK(f.map->layer() == 0);
    CHECK(f.tileMap.pixelWidth() == 6);
    CHECK(f.tileMap.pixelHeight() == 4);
    CHECK(f.tileMap.cell(0, 2, 0) == 2);
    CHECK(f.tileMap.cell(0, 3, 0) == CRAFTMICRO_TILEMAP_EMPTY);
    CHECK(f.tileMap.cell(1, 0, 0) == CRAFTMICRO_TILEMAP_EMPTY);
}

TEST_CASE("TileMapLayer draws flipped and rotated items") {
    // Tile 1, then flipped in x, flipped in y, rotated by 90, 180 and 270 degrees
    // clockwise, and flipped in x then rotated by 90 degrees
    const uint16_t cells[] = { 1, 4, 5, 6, 7, 8, 9 };
    TileMapLayerData layer = gridLayer(cells);
    TileMapData data = mapOf(7, 1, &layer);
    Fixture f(&data, 14, 2);
    f.check({
        A, B,  B, A,  C, D,  C, A,  D, C,  B, D,  D, B,
        C, D,  D, C,  A, B,  D, B,  B, A,  A, C,  C, A,
    });
}

TEST_CASE("TileMapLayer draws the items of a tile stack over each other") {
    // Red with the green corner over it
    const uint16_t cells[] = { 10, 2 };
    TileMapLayerData layer = gridLayer(cells);
    TileMapData data = mapOf(2, 1, &layer);
    Fixture f(&data, 4, 2);
    f.check({
        G, R,  G, _,
        R, R,  _, _,
    });
    // A view that starts inside the cells
    f.map->view(1, 1);
    f.checkPartialRedraw();
    f.check({
        R, _,  _, _,
        _, _,  _, _,
    });
}

TEST_CASE("TileMapLayer draws the effects of items") {
    const uint32_t W = 0xffffff;
    SECTION("Stamp") {
        // Every pixel of tile 1 in one color. Then the green corner in white over red
        const uint16_t cells[] = { 11, 12 };
        TileMapLayerData layer = gridLayer(cells);
        TileMapData data = mapOf(2, 1, &layer);
        Fixture f(&data, 4, 2);
        f.check({
            0x123456, 0x123456,  W, R,
            0x123456, 0x123456,  R, R,
        });
    }
    SECTION("Tint") {
        // Tile 1 tinted to white by the full amount, red tinted to black by half, and
        // the green corner tinted to black: its transparent pixels stay transparent
        const uint16_t cells[] = { 13, 14, 17 };
        TileMapLayerData layer = gridLayer(cells);
        TileMapData data = mapOf(3, 1, &layer);
        Fixture f(&data, 6, 2);
        f.check({
            W, W,  0x7e0000, 0x7e0000,  0x000000, _,
            W, W,  0x7e0000, 0x7e0000,  _, _,
        });
    }
    SECTION("Alpha") {
        // Red with half alpha, white with half alpha, and red tinted to white with
        // half alpha. The background of the stage (blue) is seen through them
        const uint16_t cells[] = { 15, 16, 18 };
        TileMapLayerData layer = gridLayer(cells);
        TileMapData data = mapOf(3, 1, &layer);
        Fixture f(&data, 6, 2);
        f.check({
            0x80007e, 0x80007e,  0x8080ff, 0x8080ff,  0x8080ff, 0x8080ff,
            0x80007e, 0x80007e,  0x8080ff, 0x8080ff,  0x8080ff, 0x8080ff,
        });
    }
    SECTION("Alpha over the layer under it") {
        // Layer 0 is tile 1. Layer 1 is white with half alpha
        const uint16_t cells0[] = { 1 };
        const uint16_t cells1[] = { 16 };
        TileMapLayerData layers[] = { gridLayer(cells0), gridLayer(cells1) };
        TileMapData data = mapOf(1, 1, layers, 2);
        Fixture f(&data, 2, 2);
        f.check({
            blendOver888(0x80ffffff, A), blendOver888(0x80ffffff, B),
            blendOver888(0x80ffffff, C), blendOver888(0x80ffffff, D),
        });
    }
}

TEST_CASE("TileMapLayer draws placements at any pixel position") {
    // A layer without a grid. Tile 1 across the borders of cells, tile 1 partly
    // left of the map, and a prefab of two items
    const PlacementData placements[] = {
        { 1, 3, TILE1, 0, 0 },
        { -1, 6, TILE1, 0, 0 },
        { 3, 6, TALL, 0, 0 },
    };
    TileMapLayerData layer = placementLayer(placements);
    TileMapData data = mapOf(3, 3, &layer);
    Fixture f(&data, 6, 6);
    f.check({
        _, _, _, _, _, _,
        _, A, B, _, _, _,
        _, C, D, A, B, _,
        _, _, _, C, D, _,
        B, _, _, G, _, _,
        D, _, _, _, _, _,
    });
    CHECK_FALSE(f.map->isOpaque());
    CHECK(f.tileMap.cell(0, 0, 0) == CRAFTMICRO_TILEMAP_EMPTY);
    CHECK(f.tileMap.placementCount(0) == 3);

    SECTION("A view that starts inside a placement") {
        f.map->view(2, 2);
        f.checkPartialRedraw();
        f.check({
            D, A, B, _, _, _,
            _, C, D, _, _, _,
            _, G, _, _, _, _,
            _, _, _, _, _, _,
            _, _, _, _, _, _,
            _, _, _, _, _, _,
        });
    }
    SECTION("A view outside the map still shows a placement that is partly outside") {
        f.map->view(-2, 4);
        f.checkPartialRedraw();
        CHECK(f.display.at(1, 0) == A);
        CHECK(f.display.at(2, 0) == B);
        CHECK(f.display.at(1, 1) == C);
        CHECK(f.display.at(0, 0) == _);
    }
}

TEST_CASE("TileMapLayer draws placements in the order of their y position") {
    // Red, and tile 1 one line lower, which is drawn over it
    const PlacementData placements[] = {
        { 1, 2, RED, 0, 0 },
        { 0, 3, TILE1, 0, 0 },
    };
    TileMapLayerData layer = placementLayer(placements);
    TileMapData data = mapOf(2, 2, &layer);
    Fixture f(&data, 4, 4);
    f.check({
        _, R, R, _,
        A, B, R, _,
        C, D, _, _,
        _, _, _, _,
    });

    SECTION("An added placement that is lower is drawn over the others") {
        uint32_t id = f.map->addPlacement(RED, 1, 4);
        CHECK(id != CRAFTMICRO_TILEMAP_NO_PLACEMENT);
        f.checkPartialRedraw();
        f.check({
            _, R, R, _,
            A, B, R, _,
            C, R, R, _,
            _, R, R, _,
        });
    }
    SECTION("An added placement that is higher is drawn under the others") {
        f.map->addPlacement(RED, 0, 2);
        f.checkPartialRedraw();
        f.check({
            R, R, R, _,
            A, B, R, _,
            C, D, _, _,
            _, _, _, _,
        });
    }
    SECTION("With the same y, the added placement is drawn last") {
        f.map->addPlacement(RED, 0, 3);
        f.checkPartialRedraw();
        f.check({
            _, R, R, _,
            R, R, R, _,
            R, R, _, _,
            _, _, _, _,
        });
    }
}

TEST_CASE("TileMapLayer draws placements over the grid") {
    // An opaque red grid, with the green corner as a placement
    const uint16_t cells[] = { 0, 0 };
    const PlacementData placements[] = { { 1, 2, CORNER, 0, 0 } };
    TileMapLayerData layer = placementLayer(placements, cells, (uint8_t)TileMapLayerFlag::Opaque);
    TileMapData data = mapOf(2, 1, &layer);
    Fixture f(&data, 4, 2);
    f.check({
        R, G, R, R,
        R, R, R, R,
    });
    CHECK(f.map->isOpaque());
}

TEST_CASE("TileMapLayer draws flipped placements and placements with an effect") {
    SECTION("Not flipped") {
        const PlacementData placements[] = { { 0, 3, WIDE, 0, 0 } };
        TileMapLayerData layer = placementLayer(placements);
        TileMapData data = mapOf(3, 2, &layer);
        Fixture f(&data, 6, 4);
        f.check({
            _, _, _, B, A, _,
            A, B, _, D, C, _,
            C, D, _, _, _, _,
            _, _, _, _, _, _,
        });
    }
    SECTION("Flipped inside the bounding box") {
        const PlacementData placements[] = { { 0, 3, WIDE, FLIP, 0 } };
        TileMapLayerData layer = placementLayer(placements);
        TileMapData data = mapOf(3, 2, &layer);
        Fixture f(&data, 6, 4);
        f.check({
            A, B, _, _, _, _,
            C, D, _, B, A, _,
            _, _, _, D, C, _,
            _, _, _, _, _, _,
        });
    }
    SECTION("A rotated item") {
        // Tile 1 rotated by 90 degrees, and the same mirrored
        const PlacementData placements[] = { { 0, 2, ROTATED, 0, 0 }, { 2, 2, ROTATED, FLIP, 0 } };
        TileMapLayerData layer = placementLayer(placements);
        TileMapData data = mapOf(2, 1, &layer);
        Fixture f(&data, 4, 2);
        f.check({
            C, A, A, C,
            D, B, B, D,
        });
    }
    SECTION("An effect") {
        const PlacementData placements[] = { { 0, 2, TILE1, 0, 1 }, { 2, 2, CORNER, 0, 2 } };
        TileMapLayerData layer = placementLayer(placements);
        TileMapData data = mapOf(2, 1, &layer);
        Fixture f(&data, 4, 2);
        f.check({
            0x123456, 0x123456, 0xffffff, _,
            0x123456, 0x123456, _, _,
        });
    }
}

TEST_CASE("Placements are added and removed") {
    const PlacementData placements[] = {
        { 0, 2, TILE1, 0, 0 },
        { 2, 2, RED, 0, 0 },
    };
    TileMapLayerData layer = placementLayer(placements);
    TileMapData data = mapOf(2, 2, &layer);
    Fixture f(&data, 4, 4);
    const std::vector<uint32_t> start = {
        A, B, R, R,
        C, D, R, R,
        _, _, _, _,
        _, _, _, _,
    };
    f.check(start);
    PlacementData found;

    SECTION("A placement in flash memory is removed") {
        CHECK(f.tileMap.getPlacement(0, 1, found));
        CHECK(found.prefab == RED);
        CHECK(f.map->removePlacement(1));
        f.checkPartialRedraw();
        f.check({
            A, B, _, _,
            C, D, _, _,
            _, _, _, _,
            _, _, _, _,
        });
        CHECK_FALSE(f.tileMap.getPlacement(0, 1, found));
        CHECK_FALSE(f.map->removePlacement(1));
        CHECK(f.tileMap.getPlacement(0, 0, found));
    }
    SECTION("A placement is added and removed again") {
        uint32_t id = f.map->addPlacement(TILE1, 1, 4, FLIP);
        REQUIRE(id != CRAFTMICRO_TILEMAP_NO_PLACEMENT);
        f.checkPartialRedraw();
        f.check({
            A, B, R, R,
            C, D, R, R,
            _, B, A, _,
            _, D, C, _,
        });
        CHECK(f.tileMap.getPlacement(0, id, found));
        CHECK(found.x == 1);
        CHECK(found.y == 4);
        CHECK(found.flags == FLIP);
        CHECK(f.map->removePlacement(id));
        f.checkPartialRedraw();
        f.check(start);
        CHECK_FALSE(f.tileMap.getPlacement(0, id, found));
        CHECK_FALSE(f.map->removePlacement(id));
    }
    SECTION("More placements than the first allocation holds") {
        // Added from the bottom line to the top, so each is inserted before the others
        std::vector<uint32_t> ids;
        for (int i = 0; i < 20; i++) ids.push_back(f.tileMap.addPlacement(0, RED, 0, (int16_t)(40 - i)));
        for (int i = 0; i < 20; i++) {
            REQUIRE(f.tileMap.getPlacement(0, ids[i], found));
            CHECK(found.y == 40 - i);
        }
        // Remove every second one. The others are still found
        for (int i = 0; i < 20; i += 2) CHECK(f.tileMap.removePlacement(0, ids[i]));
        for (int i = 0; i < 20; i++) CHECK(f.tileMap.getPlacement(0, ids[i], found) == (i % 2 == 1));
    }
    SECTION("A prefab, effect or layer that does not exist") {
        CHECK(f.map->addPlacement(6, 0, 0) == CRAFTMICRO_TILEMAP_NO_PLACEMENT);
        CHECK(f.map->addPlacement(RED, 0, 0, 0, 9) == CRAFTMICRO_TILEMAP_NO_PLACEMENT);
        CHECK(f.tileMap.addPlacement(1, RED, 0, 0) == CRAFTMICRO_TILEMAP_NO_PLACEMENT);
        CHECK_FALSE(f.tileMap.removePlacement(1, 0));
        CHECK_FALSE(f.map->removePlacement(2));
        f.check(start);
    }
}

TEST_CASE("TileMapLayer view") {
    const uint16_t cells[] = {
        1, 0,
        0, 1,
    };
    TileMapLayerData layer = gridLayer(cells, (uint8_t)TileMapLayerFlag::Opaque);
    TileMapData data = mapOf(2, 2, &layer);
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
    REQUIRE(tileMap.isOpaque(TINY_TOWN_LAYER_TOWN));

    // The script states that the layer has no transparent pixel. Then the picture
    // does not depend on the background of the stage
    std::vector<uint8_t> pictures[2];
    const uint32_t backgrounds[] = { 0x000000, 0xff00ff };
    for (int i = 0; i < 2; i++) {
        MapDisplay display(tileMap.pixelWidth(), tileMap.pixelHeight());
        App app(&display);
        app.stage->backgroundColor(backgrounds[i]);
        TileMapLayer* map = TileMapLayer::Create(&tileMap, TINY_TOWN_LAYER_TOWN, 0, 0, display.width, display.height);
        app.stage->addChild(map);
        CHECK(map->isOpaque());
        app.update();
        pictures[i] = display.pixels;
    }
    // Compared outside CHECK, which would otherwise print both pictures as text
    bool samePicture = pictures[0] == pictures[1];
    CHECK(samePicture);

    // The placements are sorted by y, and every prefab is inside the limits that the
    // search for the placements of a line uses
    const TileMapLayerData& layer = tiny_town_map.layers[TINY_TOWN_LAYER_TOWN];
    REQUIRE(layer.placementCount > 0);
    for (uint16_t i = 1; i < layer.placementCount; i++) {
        CHECK(layer.placements[i - 1].y <= layer.placements[i].y);
    }
    for (uint16_t i = 0; i < tiny_town_prefabs.prefabCount; i++) {
        const PrefabData& prefab = tiny_town_prefabs.prefabs[i];
        CHECK(-prefab.y <= (int)tiny_town_prefabs.maxAbove);
        CHECK(prefab.y + (int)prefab.height <= (int)tiny_town_prefabs.maxBelow);
    }
}

#include "catch.hpp"
#include "graphics/Bitmap.h"
#include "data/Data.h"
#include "data/Prefab.h"

using namespace craft;

TEST_CASE("RGB888 pixel to RGB565") {
    // Each access function, with a pure red, green and blue pixel, and white
    for (auto get : { get888as5565, get888as8565 }) {
        uint16_t c = 0;
        uint8_t a = 0;
        uint8_t red[] = { 0xff, 0x00, 0x00 };
        get(red, c, a);
        CHECK(c == 0xF800);
        uint8_t green[] = { 0x00, 0xff, 0x00 };
        get(green, c, a);
        CHECK(c == 0x07E0);
        uint8_t blue[] = { 0x00, 0x00, 0xff };
        get(blue, c, a);
        CHECK(c == 0x001F);
        uint8_t white[] = { 0xff, 0xff, 0xff };
        get(white, c, a);
        CHECK(c == 0xFFFF);
    }
    CHECK(getAccessor5565(PixelFormat::RGB888) == get888as5565);
    CHECK(getAccessor8565(PixelFormat::RGB888) == get888as8565);
}

TEST_CASE("RGB565 pixel to 8-bit components") {
    uint8_t a = 0, r = 0, g = 0, b = 0;

    // Full green must be 255: the low bits repeat the high bits of the 6-bit value
    uint8_t green[] = { 0x07, 0xE0 };
    get565asARGB(green, a, r, g, b);
    CHECK(r == 0);
    CHECK(g == 255);
    CHECK(b == 0);

    uint8_t white[] = { 0xFF, 0xFF };
    get565asARGB(white, a, r, g, b);
    CHECK(r == 255);
    CHECK(g == 255);
    CHECK(b == 255);

    uint8_t black[] = { 0x00, 0x00 };
    get565asARGB(black, a, r, g, b);
    CHECK(r == 0);
    CHECK(g == 0);
    CHECK(b == 0);

    // Green 100000 (6 bits) becomes 10000010 (8 bits)
    uint8_t halfGreen[] = { 0x04, 0x00 };
    get565asARGB(halfGreen, a, r, g, b);
    CHECK(g == 0b10000010);
}

TEST_CASE("Access function for a number of bits") {
    uint8_t data[] = { 0x12, 0x34, 0x56, 0x78, 0x9A, 0xBC, 0xDE, 0xF0 };

    // Each width reads whole values of that width, most significant byte first
    REQUIRE(getAccessorForBits(32) != nullptr);
    CHECK(getAccessorForBits(32)(data, 0) == 0x12345678);
    CHECK(getAccessorForBits(32)(data, 1) == 0x9ABCDEF0);
    REQUIRE(getAccessorForBits(24) != nullptr);
    CHECK(getAccessorForBits(24)(data, 0) == 0x123456);
    CHECK(getAccessorForBits(24)(data, 1) == 0x789ABC);
    REQUIRE(getAccessorForBits(16) != nullptr);
    CHECK(getAccessorForBits(16)(data, 0) == 0x1234);
    CHECK(getAccessorForBits(16)(data, 3) == 0xDEF0);
    CHECK(getAccessorForBits(8)(data, 2) == 0x56);
    CHECK(getAccessorForBits(4)(data, 0) == 0x1);
    CHECK(getAccessorForBits(4)(data, 3) == 0x4);
    CHECK(getAccessorForBits(2)(data, 3) == 0b10);
    CHECK(getAccessorForBits(1)(data, 3) == 1);
    CHECK(getAccessorForBits(3) == nullptr);
}

TEST_CASE("Tile transform flags") {
    // Every flag is one bit of TileItemData::transforms, which is 8 bits wide
    int all = 0;
    for (TileTransformFlag flag : { TileTransformFlag::FlipX, TileTransformFlag::FlipY,
            TileTransformFlag::Rotate90, TileTransformFlag::Rotate180 }) {
        int value = int(flag);
        CAPTURE(value);
        CHECK(value > 0);
        CHECK(value <= 0xff);
        CHECK((value & (value - 1)) == 0);
        CHECK((all & value) == 0);
        all |= value;
    }
    CHECK(sizeof(TileItemData::transforms) == 1);
    // Rotating by 270 degrees is both rotation bits
    CHECK(int(TileTransformFlag::Rotate270) == (int(TileTransformFlag::Rotate90) | int(TileTransformFlag::Rotate180)));
    // The sizes that the converter script reports
    CHECK(sizeof(TileItemData) == 8);
    CHECK(sizeof(TileEffectData) == 8);
    CHECK(sizeof(TileStackData) == 4);
    CHECK(sizeof(PrefabData) == 12);
    CHECK(sizeof(PlacementData) == 8);
}

TEST_CASE("RGB565 pixel to 32-bit ARGB") {
    // Every RGB565 value. The 5 or 6 bits of each channel become the high bits of the
    // 8-bit channel, and the highest bits are repeated in the low bits that remain
    for (uint32_t v = 0; v < 0x10000; v++) {
        uint8_t p[] = { (uint8_t)(v >> 8), (uint8_t)v };
        uint32_t c = 0;
        get565as8888(p, 0, c);
        uint32_t r = v >> 11, g = (v >> 5) & 0x3f, b = v & 0x1f;
        uint32_t expected = 0xff000000 | (((r << 3) | (r >> 2)) << 16) | (((g << 2) | (g >> 4)) << 8) | ((b << 3) | (b >> 2));
        if (c != expected) {
            CAPTURE(v);
            REQUIRE(c == expected);
        }
    }
    CHECK(getAccessor8888(PixelFormat::RGB565) == get565as8888);
}

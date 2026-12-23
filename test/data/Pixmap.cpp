#include "catch.hpp"
#include <vector>
#include "data/Pixmap.h"

using namespace craft;

TEST_CASE("Pixmap palette") {
    // Palette sizes on each side of a change in index width
    for (int size : { 2, 3, 4, 5, 7, 8, 9, 16, 17, 255, 256 }) {
        CAPTURE(size);
        int bits = 1;
        while ((1 << bits) < size) bits++;

        // ARGB8888 palette and one row of pixels that uses each entry once
        std::vector<uint8_t> palette;
        std::vector<uint8_t> data((size * bits + 7) / 8 + 1, 0);
        for (int i = 0; i < size; i++) {
            palette.insert(palette.end(), { 0xff, uint8_t(i), uint8_t(255 - i), 0x55 });
            for (int b = 0; b < bits; b++) {
                int pos = i * bits + b;
                if (i & (1 << (bits - 1 - b))) data[pos >> 3] |= 0x80 >> (pos & 7);
            }
        }
        uint32_t format = 0x80 | uint32_t(PixelFormat::ARGB8888) | (uint32_t(size - 1) << 8);
        PixmapData pixmapData = {
            (uint32_t(CRAFTMICRO_PIXMAP_MAGIC) << 8) | CRAFTMICRO_PIXMAP_VERSION, format, 0,
            uint16_t(size), 1, uint16_t(size), 1, palette.data(), data.data()
        };

        Pixmap pixmap(&pixmapData);
        REQUIRE(pixmap.paletteLength == size);
        std::vector<color8888> expected(size), actual(size);
        for (int i = 0; i < size; i++) {
            // The accessor defines the byte order, so use it for the expected value
            getAccessor8888(PixelFormat::ARGB8888)(palette.data(), i, expected[i]);
            actual[i] = pixmap.getPixel(i);
        }
        REQUIRE(actual == expected);

        // Reading a run of pixels gives the same result, in both directions and from any start
        std::vector<color8888> run(size);
        pixmap.getPixels(0, 1, size, run.data());
        REQUIRE(run == expected);
        pixmap.getPixels(size - 1, -1, size, run.data());
        REQUIRE(run == std::vector<color8888>(expected.rbegin(), expected.rend()));
        pixmap.getPixels(1, 1, size - 1, run.data());
        REQUIRE(std::vector<color8888>(run.begin(), run.end() - 1) == std::vector<color8888>(expected.begin() + 1, expected.end()));
    }
}

#include "catch.hpp"
#include "data/Pixmap.h"
#include "resources/gui_controls.h"
#include "resources/gui_icons.h"

using namespace craft;

// The GUI images in examples/resources were converted from the older Tilemap format.
// Check that Pixmap accepts them and reads the expected pixels.
TEST_CASE("GUI resource pixmaps") {
    SECTION("Controls") {
        Pixmap pixmap(&guiControls);
        CHECK(pixmap.pixelFormat == PixelFormat::RGB565);
        CHECK(pixmap.paletteLength == 0);
        CHECK(guiControls.width / guiControls.tileWidth * (guiControls.height / guiControls.tileHeight) == 48);
        // Stored pixel 0 is 0x0000, pixel 18 is 0xffff and pixel 22 is 0x0861
        CHECK(pixmap.getPixel(0) == 0xff000000);
        CHECK(pixmap.getPixel(18) == 0xffffffff);
        CHECK(pixmap.getPixel(22) == 0xff080c08);
        // The last pixel of the last tile can be read
        color8888 last[1];
        pixmap.getPixels(48 * 100 - 1, 1, 1, last);
        CHECK((last[0] >> 24) == 0xff);
    }
    SECTION("Icons") {
        Pixmap pixmap(&guiIcons);
        CHECK(pixmap.pixelFormat == PixelFormat::Grayscale2);
        CHECK(guiIcons.width / guiIcons.tileWidth * (guiIcons.height / guiIcons.tileHeight) == 110);
        // Each pixel has one of the four levels of gray
        for (uint32_t i = 0; i < 110 * 144; i++) {
            uint32_t c = pixmap.getPixel(i) & 0xffffff;
            if ((c != 0x000000) && (c != 0x555555) && (c != 0xaaaaaa) && (c != 0xffffff)) {
                CAPTURE(i);
                REQUIRE(c == 0);
            }
        }
    }
}

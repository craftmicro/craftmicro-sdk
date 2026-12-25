#include <CraftMicro.h>
#include "016-tile-map/TileMapScene.h"

// The display depends on the board
#if defined(ARDUINO_ARCH_ESP32)
#include "TFT_eSPI_display.h"
#else
#include "ILI9341_t3_display.h"
#endif

using namespace craft;

/**
 * Tile map: a level that is built from the tiles of one image.
 *
 * The display shows a part of a small town, and a panel with the word "menu"
 * on the right. The panel is a quarter of the width of the display. The town
 * is 40 x 30 cells of 16 x 16 pixels (640 x 480 pixels), which is larger than
 * the area beside the panel, so only a part of it is visible. This example
 * does not scroll.
 *
 * Three parts of constant data describe the town:
 *
 *   - The tilesheet (resources/tiny_town_tiles.h): a Pixmap with 132 tiles.
 *   - The prefabs (in resources/tiny_town.h): reusable parts that are made of
 *     several tiles, such as a tree (2 tiles) or a house (12 tiles). One cell
 *     of a prefab can hold several tiles over each other.
 *   - The grid (in resources/tiny_town.h): which tile or prefab tile is in
 *     each cell of the town.
 *
 * A TileMap holds the three parts. It is data, not a display object. A Map is
 * the display object that draws the part of a TileMap that is inside its
 * view: Map::view sets which pixel of the tile map is at the top-left corner
 * of the Map. The scene is built in TileMapScene.h.
 *
 * The prefabs and the grid are written as text in
 * resources/tiny_town/tiny_town.json, and extras/scripts/maps/tilemap_to_h.py
 * converts that file to the header. The README in resources/tiny_town has the
 * commands.
 *
 * The tiles are "Tiny Town" by Kenney (kenney.nl), which is in the public
 * domain (CC0).
 */

// Pixel scale of the display. At 2, the picture is half the display size in each direction
#ifndef TILE_MAP_PIXEL_SCALE
#define TILE_MAP_PIXEL_SCALE 1
#endif

// ESP32: a display driven by TFT_eSPI. Teensy 3.5 or 3.6: an ILI9341 display.
// Both are used in landscape (rotation 1)
#if defined(ARDUINO_ARCH_ESP32)
typedef TFTeSPIDisplay ExampleDisplay;
#else
typedef ILI9341t3Display ExampleDisplay;
#endif

App* app;
TileMapScene* scene;

void setup() {
    // Create a new application
    app = new App(new ExampleDisplay(1, TILE_MAP_PIXEL_SCALE));
    app->serialBegin(true);

    // Nothing in the scene changes, so it is drawn once
    scene = new TileMapScene(app);
}

void loop() {
    app->update();
}

#include <CraftMicro.h>
#include "017-world/WorldScene.h"

// The display depends on the board
#if defined(ARDUINO_ARCH_ESP32)
#include "TFT_eSPI_display.h"
#else
#include "ILI9341_t3_display.h"
#endif

using namespace craft;

/**
 * World: a character that walks through a level made of tiles, and is drawn in
 * front of or behind the objects of the level.
 *
 * The level is 20 x 15 cells of 16 x 16 pixels, made from the same tilesheet as
 * example 016. It has two layers:
 *
 *   - "ground": a grid of tiles (grass and a road). It is always behind the
 *     character.
 *   - "objects": trees, buildings, a well and a sign. Each is a placement: a
 *     prefab at a pixel position, with a depth line at its base.
 *
 * A World is the display object that draws all layers of a TileMap and holds
 * the characters. A character is any display object; here it is a
 * LayeredSprite. Its position is in pixels of the tile map. Before each frame
 * the World compares the depth line of each character (the y position of its
 * feet) with the depth lines of the placements. A placement whose depth line
 * is higher on the screen than the feet of the character is drawn behind the
 * character, and every other placement is drawn in front of it.
 *
 * The character walks along a path: first in front of a row of objects, then
 * behind the same row, then behind a building and a group of trees, and back.
 * WorldScene.h builds the scene and moves the character.
 *
 * The level is written as text in resources/tiny_town/tiny_world.json, and
 * extras/scripts/maps/tilemap_to_h.py converts it. The character is made of
 * six tiles (body, trousers, shoes, tunic, hair and sword) that are drawn
 * over each other. resources/hero/hero.json lists them and the frames of the
 * animations, and extras/scripts/images/layered_sprite_to_h.py converts it.
 * The READMEs in resources/tiny_town and resources/hero have the commands.
 *
 * The tiles are "Tiny Town" and the character is from "Roguelike Characters",
 * both by Kenney (kenney.nl) and in the public domain (CC0).
 */

// Pixel scale of the display. At 2, the picture is half the display size in each direction
#ifndef WORLD_PIXEL_SCALE
#define WORLD_PIXEL_SCALE 1
#endif

// ESP32: a display driven by TFT_eSPI. Teensy 3.5 or 3.6: an ILI9341 display.
// Both are used in landscape (rotation 1)
#if defined(ARDUINO_ARCH_ESP32)
typedef TFTeSPIDisplay ExampleDisplay;
#else
typedef ILI9341t3Display ExampleDisplay;
#endif

App* app;
WorldScene* scene;
// The time of the last call of loop, in microseconds
uint32_t lastMicros;

void setup() {
    // Create a new application
    app = new App(new ExampleDisplay(1, WORLD_PIXEL_SCALE));
    app->serialBegin(true);

    scene = new WorldScene(app);
    lastMicros = micros();
}

void loop() {
    // Move the character by the time since the last call, then update and draw
    uint32_t now = micros();
    scene->update((now - lastMicros) * 0.000001f);
    lastMicros = now;
    app->update();
}

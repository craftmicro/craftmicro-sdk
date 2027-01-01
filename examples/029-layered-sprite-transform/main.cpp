#include <CraftMicro.h>
#include "029-layered-sprite-transform/NinjaCircleScene.h"

// The display depends on the board
#if defined(ARDUINO_ARCH_ESP32)
#include "TFT_eSPI_display.h"
#else
#include "ILI9341_t3_display.h"
#endif

using namespace craft;

/**
 * Layered sprite transform: a ninja that walks around the inside of a circle.
 *
 * A LayeredSprite is drawn with the transform of the display object and of its
 * parents: any rotation and any scale. Each pixel of the display takes the
 * color of the one pixel of the sprite that is at that place (nearest
 * neighbour sampling), so a turned or enlarged sprite has hard pixel edges.
 *
 * The ninja is the child of one object at the centre of the display, and
 * stands at the bottom of it. While the ninja plays its walk animation that
 * object turns, which moves the ninja around the circle. After a full circle
 * the object is flipped with a scale of -1 in x, so the ninja faces the other
 * way and walks back. A tween with an easing function changes the scale of
 * the object between 0.5 and 1.5 at the same time.
 *
 * The ninja plays the steps of example 011-layered-sprite: it walks, stands,
 * and walks on, and at one stop in four it scratches.
 *
 * The scene is in NinjaCircleScene.h.
 */

App* app;
NinjaCircleScene* scene;

// The time of the last call of loop, in microseconds
uint32_t lastMicros;

void setup() {
    // Create a new application. Scale all pixels to 2x2
#if defined(ARDUINO_ARCH_ESP32)
    app = new App(new TFTeSPIDisplay(1, 2));
#elif defined(__IMXRT1062__)
    // Teensy 4: the display's chip select is on pin 9
    app = new App(new ILI9341t3Display(1, 2, 9, 15, 4, 11, 13, 255, 6));
#else
    app = new App(new ILI9341t3Display(1, 2));
#endif

    scene = new NinjaCircleScene(app);
    lastMicros = micros();
}

void loop() {
    // Turn the group by the time since the last call, then update and draw
    uint32_t now = micros();
    scene->update((now - lastMicros) * 0.000001f);
    lastMicros = now;
    app->update();
}

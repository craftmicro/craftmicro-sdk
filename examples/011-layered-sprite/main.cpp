#include <CraftMicro.h>
#include "NinjaScene.h"

// The display depends on the board
#if defined(ARDUINO_ARCH_ESP32)
#include "TFT_eSPI_display.h"
#else
#include "ILI9341_t3_display.h"
#endif

using namespace craft;

/**
 * Layered sprite: two ninjas that walk, stand, and walk on. At one stop in
 * four, chosen at random, a ninja scratches and stands again before it walks on. One
 * walks left and right along the bottom of the display, and one walks up and
 * down along the right edge. Each turns around at the ends of its path.
 *
 * A LayeredSprite draws each frame from parts (small images) that are placed
 * over each other, so a part that is used in many frames is stored once. The
 * ninja has three animations, which are in resources/ninja.h.
 *
 * An animation stops after a number of repeats, which is stored with the
 * animation (0 = it loops forever) and can be set with LayeredSprite::repeats.
 * LayeredSprite::isFinished is true when all repeats have been played. The
 * sprite then stays on its last frame until the sketch starts another animation.
 *
 * A LayeredSprite is turned by a multiple of 90 degrees with rotation() and
 * flipped with scale(-1, 1) or scale(1, -1). The ninja on the right edge is
 * turned by 270 degrees, and both ninjas are flipped to walk the other way.
 *
 * The scene is in NinjaScene.h.
 */

App* app;
NinjaScene* scene;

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

    scene = new NinjaScene(app->stage);
    lastMicros = micros();
}

void loop() {
    // Move the ninjas by the time since the last call, then update and draw
    uint32_t now = micros();
    scene->update((now - lastMicros) * 0.000001f);
    lastMicros = now;
    app->update();
}

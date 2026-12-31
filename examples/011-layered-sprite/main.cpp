#include <CraftMicro.h>
#include "resources/ninja.h"

// The display depends on the board
#if defined(ARDUINO_ARCH_ESP32)
#include "TFT_eSPI_display.h"
#else
#include "ILI9341_t3_display.h"
#endif

using namespace craft;

/**
 * Layered sprite: a character that stands, scratches its head and walks.
 *
 * A LayeredSprite draws each frame from parts (small images) that are placed
 * over each other, so a part that is used in many frames is stored once. The
 * ninja has three animations, which are in resources/ninja.h.
 *
 * An animation stops after a number of repeats, which is stored with the
 * animation (0 = it loops forever). "Scratch" has 3 repeats.
 * "Stand" and "Walk" have 0, so this example sets the number for them with
 * LayeredSprite::repeats. LayeredSprite::isFinished is true when all repeats
 * have been played. The sprite then stays on its last frame until the sketch
 * starts another animation.
 */

App* app;
LayeredSprite* ninjaSprite;

// The animations are played one after the other: 0 = Stand, 1 = Scratch, 2 = Walk
int step = 0;

// Start the animation of the current step
void startStep() {
    if (step == 0) {
        // One frame of 0.1 seconds, shown for 1.5 seconds
        ninjaSprite->animation(S("Stand"));
        ninjaSprite->repeats(15);
    }
    else if (step == 1) {
        // Plays the number of times that is stored with the animation
        ninjaSprite->animation(S("Scratch"));
    }
    else {
        // Eight frames of 0.1 seconds, played twice
        ninjaSprite->animation(S("Walk"));
        ninjaSprite->repeats(2);
    }
}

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

    // Set background color
    app->stage->backgroundColor(Color8888::SaddleBrown);

    // Add animated layered sprite to center of the stage
    ninjaSprite = LayeredSprite::Create(&ninja, 0, true);
    app->stage->addChild(ninjaSprite);
    ninjaSprite->origin(OriginType::center, true);
    ninjaSprite->x(app->stage->width() / 2);
    ninjaSprite->y(app->stage->height() / 2);
    startStep();
}

void loop() {
    // Call update as often as possible
    app->update();

    // Start the next animation when this one has played all of its repeats
    if (ninjaSprite->isFinished()) {
        step = (step + 1) % 3;
        startStep();
    }
}

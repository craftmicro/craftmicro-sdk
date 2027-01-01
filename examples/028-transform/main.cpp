#include <CraftMicro.h>
#include "028-transform/TransformScene.h"

// The display depends on the board
#if defined(ARDUINO_ARCH_ESP32)
#include "TFT_eSPI_display.h"
#else
#include "ILI9341_t3_display.h"
#endif

using namespace craft;

/**
 * Transform: sprites that are turned and scaled, alone and as a group.
 *
 * Every display object has a position, a rotation, a scale and an origin (the
 * point of the object that is at its position, and that it turns and scales
 * about). The transform of an object also applies to its children, so a group
 * of objects is moved, turned and scaled by their parent.
 *
 * Three sprites stand on the inside of a circle, 120 degrees apart, with their
 * heads to the centre. They are children of one object at the centre of the
 * display. That object turns slowly and changes its scale between 0.5 and 1.5,
 * and one of the sprites changes its own width between 1 and 2 times at the
 * same time. The scale of an object is along its own axes, whatever its
 * rotation. The feet of all three stay on the same circle, because each
 * sprite has its origin at the middle of its top edge and is placed its own
 * height short of the circle.
 *
 * Sprite::sampling sets how a turned or scaled sprite is read. With
 * Sampling::bilinear (the default) each pixel of the display mixes the 4
 * nearest pixels of the picture, which gives smooth edges. With
 * Sampling::nearest each pixel of the display takes the color of the one pixel
 * of the picture that is at that place, so the sprite has hard pixel edges;
 * it takes less time. The example changes between the two after every full
 * turn. (Sampling::bilinearFine mixes in finer steps and takes more time; the
 * difference shows only in a picture that is enlarged many times.)
 *
 * All three changes are tweens: the rotation at a constant speed, the two
 * scales with easing functions. TransformScene.h builds the scene and starts
 * the tweens.
 */

App* app;
TransformScene* scene;

// Called after each render (30 times a second by default), after the app has
// moved the tweens on. The changes are drawn by the next render
bool updateScene(uint32_t event, void* data) {
    scene->update();
    return true;
}

void setup() {
    // Create a new application
#if defined(ARDUINO_ARCH_ESP32)
    app = new App(new TFTeSPIDisplay(1, 1));
#elif defined(__IMXRT1062__)
    // Teensy 4: the display's chip select is on pin 9
    app = new App(new ILI9341t3Display(1, 1, 9, 15, 4, 11, 13, 255, 6));
#else
    app = new App(new ILI9341t3Display(1, 1));
#endif
    app->serialBegin();

    scene = new TransformScene(app);

    // Give the values of the tweens to the objects once per rendered frame
    app->messenger->addListener(Event::update_render, new CallbackListener(updateScene));
}

void loop() {
    // Call update as often as possible
    app->update();
}

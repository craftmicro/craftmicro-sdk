#include <CraftMicro.h>
#include "027-shape/ShapeScene.h"

// The display depends on the board
#if defined(ARDUINO_ARCH_ESP32)
#include "TFT_eSPI_display.h"
#else
#include "ILI9341_t3_display.h"
#endif

using namespace craft;

/**
 * Shape: a vector drawing that turns and changes size.
 *
 * A Sprite draws a picture that is stored as pixels. A Shape draws a picture
 * that is stored as points and edges with a fill color on each side. The
 * position, scale and rotation of the Shape are applied to the points, and the
 * edges are drawn from the points with anti-aliasing, so the picture is sharp
 * at every size and angle.
 *
 * The drawing is the Craft Micro icon. It was drawn in a vector drawing
 * program and exported as an SVG file, and extras/scripts/vector/svg_to_h.py
 * converted it to resources/craftmicro_icon_flat.h: 115 points and 69 edges
 * (20 lines and 49 curves) in 1092 bytes of flash. The README in
 * resources/craftmicro_icon has the command.
 *
 * Behind the icon is a second Shape, resources/craftmicro_background.h: one
 * rectangle whose fill is a radial gradient (176 bytes of flash, and about
 * 2 KB of RAM for the table of colors of the gradient while it is displayed).
 *
 * ShapeScene.h builds the scene and moves the icon.
 */

App* app;
ShapeScene* scene;
// The time of the last call of updateScene, in microseconds
uint32_t lastMicros;

// Called after each render (30 times a second by default). The changes are
// drawn by the next render
bool updateScene(uint32_t event, void* data) {
    uint32_t now = micros();
    scene->update((now - lastMicros) * 0.000001f);
    lastMicros = now;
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

    scene = new ShapeScene(app);

    // Move the icon once per rendered frame
    lastMicros = micros();
    app->messenger->addListener(Event::update_render, new CallbackListener(updateScene));
}

void loop() {
    // Call update as often as possible
    app->update();
}

#include <CraftMicro.h>
#include "resources/font_PixelSix.h"

// The display depends on the board
#if defined(ARDUINO_ARCH_ESP32)
#include "TFT_eSPI_display.h"
#else
#include "ILI9341_t3_display.h"
#endif

using namespace craft;

/**
 * A rotary encoder sets a level, shown as a bar, by reading how far the knob
 * was turned.
 *
 * The example 025-encoder uses the events of the encoder: one event per
 * detent (a position that the knob clicks into). This example reads the
 * movement itself. Once per frame, Input::motion returns the number of detents
 * that the knob was turned since the previous frame: positive for clockwise,
 * negative for counter-clockwise, and more than 1 if it was turned fast. The
 * sketch adds that number to the level.
 *
 * Use this for a value that follows the knob (a volume, a scroll position, an
 * angle), and events for steps through a list. Both can be used together.
 *
 * A click of the push switch sets the level back to the middle.
 *
 * Wiring: the two signals of the encoder (A and B, or CLK and DT on a module)
 * and its switch (SW) to three pins, and its common pin to ground. If the
 * module has a "+" pin, connect it to the board's 3.3 V. If the bar moves the
 * wrong way, exchange ENCODER_A_PIN and ENCODER_B_PIN.
 */

// The pins of the two signals of the encoder
#ifndef ENCODER_A_PIN
#define ENCODER_A_PIN 17
#endif
#ifndef ENCODER_B_PIN
#define ENCODER_B_PIN 18
#endif
// The pin of the push switch
#ifndef ENCODER_SWITCH_PIN
#define ENCODER_SWITCH_PIN 19
#endif

// The highest level. The lowest is 0. An encoder with 20 detents per turn
// goes from one end to the other in two turns
const int32_t LEVEL_MAX = 40;

// The bar
const float_t BAR_HEIGHT = 16;
const float_t BAR_MARGIN = 10;

App* app;
Box* track;
Box* bar;
Text* text;

// The current level, 0 to LEVEL_MAX
int32_t level = LEVEL_MAX / 2;

// The sketch's own names for its controls. Input only sees the numbers. Motion
// inputs and buttons are numbered separately, each from 0
enum Motions : uint8_t {
    dial
};
enum Buttons : uint8_t {
    dialSwitch
};

// A custom event for the click of the switch. Custom events can be any number > 255 (0-255 are reserved)
typedef enum {
    switch_click = 1000,
} CustomEvent;

// Make the bar as long as the level
void showLevel() {
    // The bar is at least 1 pixel wide, so that level 0 is visible
    float_t width = track->width() * level / LEVEL_MAX;
    bar->width((width < 1) ? 1 : width);
}

// Called once per rendered frame, before the frame is drawn
bool onRenderFrame(uint32_t event, void* data) {
    // The detents that the knob was turned since this was last read. Reading
    // sets the count back to zero
    int32_t turned = app->input->motion(dial);
    if (turned == 0) return true;

    level += turned;
    if (level < 0) level = 0;
    if (level > LEVEL_MAX) level = LEVEL_MAX;
    showLevel();
    text->text((turned > 0) ? S("Clockwise") : S("Counter-clockwise"));
    return true;
}

// Called when the switch is clicked
bool onSwitchClick(uint32_t event, void* data) {
    level = LEVEL_MAX / 2;
    showLevel();
    text->text(S("Middle (click)"));
    return true;
}

void setup() {
    // Create a new application. Scale all pixels to 2x2
#if defined(ARDUINO_ARCH_ESP32)
    app = new App(new TFTeSPIDisplay(0, 2));
#elif defined(__IMXRT1062__)
    // Teensy 4: the display's chip select is on pin 9
    app = new App(new ILI9341t3Display(1, 2, 9, 15, 4, 11, 13, 255, 6));
#else
    app = new App(new ILI9341t3Display(1, 2));
#endif

    app->serialBegin();
    // Set background color
    app->stage->backgroundColor(Color8888::SaddleBrown);

    // The track shows the full range, and the bar on top of it shows the level
    track = Box::Create(BAR_MARGIN, 20, app->stage->width() - 2 * BAR_MARGIN, BAR_HEIGHT);
    track->color = Color8888::DimGray;
    app->stage->addChild(track);
    bar = Box::Create(BAR_MARGIN, 20, 1, BAR_HEIGHT);
    bar->color = Color8888::PaleGreen;
    app->stage->addChild(bar);
    showLevel();

    // Create a text area to show the last action
    text = Text::Create(&PixelSix);
    text->text(S("Turn the knob"));
    text->width(app->stage->width() - 2 * BAR_MARGIN);
    text->x(BAR_MARGIN);
    text->y(50);
    text->color(Color8888::White);
    app->stage->addChild(text);

    // Add the encoder as an input device. Its outputs are motion 0 (the knob) and button 0 (the switch).
    // The 'false' means that the device is not also mapped to the built-in input events,
    // because this sketch maps the outputs itself
    PinEncoder* encoder = new PinEncoder(ENCODER_A_PIN, ENCODER_B_PIN, ENCODER_SWITCH_PIN);
    app->input->addDevice(encoder, false);

    // Give the outputs the sketch's names
    app->input->mapMotion(dial, encoder, 0);
    app->input->mapButton(dialSwitch, encoder, 0);

    // Send an event when the switch is clicked, and listen for it
    app->input->mapEvent(dialSwitch, ClickType::click, CustomEvent::switch_click);
    app->messenger->addListener(CustomEvent::switch_click, new CallbackListener(onSwitchClick));

    // Read the knob once per rendered frame
    app->messenger->addListener(Event::update_render, new CallbackListener(onRenderFrame));
}

void loop() {
    // Call update as often as possible
    app->update();
}

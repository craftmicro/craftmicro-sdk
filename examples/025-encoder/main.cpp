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
 * A rotary encoder with a push switch controls a row of boxes with the
 * built-in events of the SDK.
 *
 * Input::addDevice maps the encoder to the events that a knob with a push
 * switch usually sends (the device's standard events):
 *      one detent clockwise            Event::input_next
 *      one detent counter-clockwise    Event::input_previous
 *      a click of the switch           Event::input_action
 *      a hold of the switch            Event::input_back
 * Here, next and previous move the selection along a row of boxes, action
 * changes the color of the selected box, and back sets all boxes to their
 * first color again.
 *
 * The listener is the one of the example 023-button-events with one more
 * event: a sketch that listens for the built-in events works with any control
 * that is mapped to them.
 *
 * Wiring: the two signals of the encoder (A and B, or CLK and DT on a module)
 * and its switch (SW) to three pins, and its common pin to ground. If the
 * module has a "+" pin, connect it to the board's 3.3 V. If the selection
 * moves the wrong way, exchange ENCODER_A_PIN and ENCODER_B_PIN.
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

// The row of boxes
const uint8_t BOXES = 5;
const float_t BOX_SIZE = 20;
const float_t BOX_GAP = 6;

App* app;
Box* boxes[BOXES];
Box* marker;
Text* text;

// The number of the selected box, from 0
uint8_t selected = 0;

// Move the marker under the selected box
void showSelection() {
    marker->x(boxes[selected]->x());
}

// Called for each of the built-in input events that this sketch listens for
bool onInput(uint32_t event, void* data) {
    switch (event) {
        case Event::input_next:
            selected = (selected + 1) % BOXES;
            showSelection();
            text->text(S("Next (clockwise)"));
            break;
        case Event::input_previous:
            selected = (selected + BOXES - 1) % BOXES;
            showSelection();
            text->text(S("Previous (counter-clockwise)"));
            break;
        case Event::input_action: {
            Box* box = boxes[selected];
            box->color = (box->color == Color8888::PaleGreen) ? Color8888::Crimson : Color8888::PaleGreen;
            box->dirty(); // Force the box to redraw after a change
            text->text(S("Action (click)"));
            break;
        }
        case Event::input_back:
            for (uint8_t i = 0; i < BOXES; i++) {
                boxes[i]->color = Color8888::PaleGreen;
                boxes[i]->dirty();
            }
            text->text(S("Back (hold)"));
            break;
    }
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

    // Create the row of boxes, centred on the display
    float_t rowWidth = BOXES * BOX_SIZE + (BOXES - 1) * BOX_GAP;
    float_t left = (app->stage->width() - rowWidth) / 2;
    for (uint8_t i = 0; i < BOXES; i++) {
        boxes[i] = Box::Create(left + i * (BOX_SIZE + BOX_GAP), 20, BOX_SIZE, BOX_SIZE);
        boxes[i]->color = Color8888::PaleGreen;
        app->stage->addChild(boxes[i]);
    }

    // A bar under the selected box
    marker = Box::Create(left, 20 + BOX_SIZE + 3, BOX_SIZE, 3);
    marker->color = Color8888::White;
    app->stage->addChild(marker);

    // Create a text area to show the last event
    text = Text::Create(&PixelSix);
    text->text(S("Turn, click or hold"));
    text->width(app->stage->width() - 20);
    text->x(10);
    text->y(60);
    text->color(Color8888::White);
    app->stage->addChild(text);

    // Add the encoder as an input device. This also maps it to the events that a
    // knob with a push switch usually sends, so the sketch needs no mapMotion,
    // mapButton or event mapping calls
    app->input->addDevice(new PinEncoder(ENCODER_A_PIN, ENCODER_B_PIN, ENCODER_SWITCH_PIN));

    // Listen for the built-in events
    CallbackListener* listener = new CallbackListener(onInput);
    app->messenger->addListener(Event::input_next, listener);
    app->messenger->addListener(Event::input_previous, listener);
    app->messenger->addListener(Event::input_action, listener);
    app->messenger->addListener(Event::input_back, listener);
}

void loop() {
    // Call update as often as possible
    app->update();
}

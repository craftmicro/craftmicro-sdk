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
 * One button controls a row of boxes with the built-in events of the SDK.
 *
 * The example 004-button defines its own events and maps each action of the
 * button to one of them. This example defines none. Input::addDevice maps the
 * button to the three events that a control with a single button usually sends
 * (the device's standard events):
 *      a click         Event::input_next
 *      a hold          Event::input_previous
 *      a double click  Event::input_action
 * With these three, one button can step through a menu in both directions and
 * choose an entry. Here, next and previous move the selection along a row of
 * boxes, and action changes the color of the selected box.
 *
 * Any other control that is mapped to the same events works with the same
 * listener.
 *
 * Wiring: a switch between BUTTON_PIN and ground. For a button module that
 * drives its output itself, set the two constants below to match it.
 */

// The pin that the button is connected to
#ifndef BUTTON_PIN
#define BUTTON_PIN 40
#endif
// true: the pin reads LOW while the button is down. false: it reads HIGH while the button is down
#ifndef BUTTON_DOWN_IS_LOW
#define BUTTON_DOWN_IS_LOW true
#endif
// true: use the processor's internal resistor to hold the pin at the level of a released button.
// false: the circuit has its own resistor, or a module drives the pin
#ifndef BUTTON_INTERNAL_PULL
#define BUTTON_INTERNAL_PULL true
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
            text->text(S("Next (click)"));
            break;
        case Event::input_previous:
            selected = (selected + BOXES - 1) % BOXES;
            showSelection();
            text->text(S("Previous (hold)"));
            break;
        case Event::input_action: {
            Box* box = boxes[selected];
            box->color = (box->color == Color8888::PaleGreen) ? Color8888::Crimson : Color8888::PaleGreen;
            box->dirty(); // Force the box to redraw after a change
            text->text(S("Action (double click)"));
            break;
        }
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
    text->text(S("Click, hold or double click"));
    text->width(app->stage->width() - 20);
    text->x(10);
    text->y(60);
    text->color(Color8888::White);
    app->stage->addChild(text);

    // Add the button as an input device. This also maps it to the events that a
    // control with one button usually sends, so the sketch needs no mapButton
    // or mapEvent calls
    app->input->addDevice(new PinButton(BUTTON_PIN, BUTTON_DOWN_IS_LOW, BUTTON_INTERNAL_PULL));

    // Listen for the built-in events
    CallbackListener* listener = new CallbackListener(onInput);
    app->messenger->addListener(Event::input_next, listener);
    app->messenger->addListener(Event::input_previous, listener);
    app->messenger->addListener(Event::input_action, listener);
}

void loop() {
    // Call update as often as possible
    app->update();
}

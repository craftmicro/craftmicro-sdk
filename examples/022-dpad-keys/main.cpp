#include <CraftMicro.h>

// The display depends on the board
#if defined(ARDUINO_ARCH_ESP32)
#include "TFT_eSPI_display.h"
#else
#include "ILI9341_t3_display.h"
#endif

using namespace craft;

/**
 * A direction pad moves a box around the display in steps, and its centre
 * switch changes the color of the box.
 *
 * The sketch only listens for built-in events of the SDK: Event::input_up,
 * input_down, input_left and input_right for the directions, and
 * Event::input_action for the centre switch. It defines no events of its own.
 * Any other control that is mapped to the same events (the analogue joystick
 * of the example 019-joystick-events, or single buttons) works with the same
 * listener.
 *
 * The four directions of the direction pad are keys (PinDPad::keys). A key
 * sends its click at the moment it is pushed, and repeats it while it is held:
 * first after a quarter of a second, then ten times per second. The box moves
 * one step per click. This is how a menu or a grid is usually controlled.
 *
 * The centre switch is not a key. It stays a normal button, whose click is
 * sent when it is released.
 *
 * Wiring: the common pin of the switches (COM) to ground, and each switch to
 * its own digital pin. No resistors are needed, because the processor's
 * internal pull-up resistors are used. The pins below are for a Teensy 4.1.
 */

// The pins that the switches are connected to
#ifndef DPAD_UP_PIN
#define DPAD_UP_PIN 21
#endif
#ifndef DPAD_DOWN_PIN
#define DPAD_DOWN_PIN 20
#endif
#ifndef DPAD_LEFT_PIN
#define DPAD_LEFT_PIN 19
#endif
#ifndef DPAD_RIGHT_PIN
#define DPAD_RIGHT_PIN 18
#endif
// The centre switch. 255 if the control has none
#ifndef DPAD_CENTRE_PIN
#define DPAD_CENTRE_PIN 17
#endif

// Change these to true if the box moves the wrong way. It depends on how the
// control is mounted
#ifndef DPAD_INVERT_X
#define DPAD_INVERT_X false
#endif
#ifndef DPAD_INVERT_Y
#define DPAD_INVERT_Y false
#endif

// While a direction is held its click is repeated: the first time after
// FIRST_REPEAT seconds, and then every REPEAT seconds
const float_t REPEAT = 0.1f;
const float_t FIRST_REPEAT = 0.25f;

// Pixels that the box moves per event. It is half the size of the box
const float_t STEP = 10.0f;

App* app;
Box* box;

// The sketch's own names for its controls. Input only sees the numbers
enum Buttons : uint8_t {
    centreButton,
    upKey,
    downKey,
    leftKey,
    rightKey
};

// Called for each of the built-in input events that this sketch listens for
bool onInput(uint32_t event, void* data) {
    float_t x = box->x();
    float_t y = box->y();
    switch (event) {
        case Event::input_left:
            x -= STEP;
            break;
        case Event::input_right:
            x += STEP;
            break;
        case Event::input_up:
            y -= STEP;
            break;
        case Event::input_down:
            y += STEP;
            break;
        case Event::input_action:
            // Change the color of the box
            box->color = (box->color == Color8888::PaleGreen) ? Color8888::Crimson : Color8888::PaleGreen;
            box->dirty(); // Force the box to redraw after a change
            return true;
    }

    // Keep all of the box on the display
    float_t maxX = app->stage->width() - box->width();
    float_t maxY = app->stage->height() - box->height();
    if (x < 0) x = 0;
    if (x > maxX) x = maxX;
    if (y < 0) y = 0;
    if (y > maxY) y = maxY;
    box->x(x);
    box->y(y);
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

    // Create the box
    box = Box::Create(10, 10, 20, 20);
    box->color = Color8888::PaleGreen;
    app->stage->addChild(box);

    // Add the direction pad as an input device, and make its four directions keys
    PinDPad* pad = new PinDPad(DPAD_UP_PIN, DPAD_DOWN_PIN, DPAD_LEFT_PIN, DPAD_RIGHT_PIN, DPAD_CENTRE_PIN);
    pad->invert(DPAD_INVERT_X, DPAD_INVERT_Y);
    pad->keys(true);
    pad->repeat(REPEAT, FIRST_REPEAT);
    app->input->addDevice(pad);

    // Give the button outputs the sketch's names
    app->input->mapButton(centreButton, pad, PinDPad::centre);
    app->input->mapButton(upKey, pad, PinDPad::up);
    app->input->mapButton(downKey, pad, PinDPad::down);
    app->input->mapButton(leftKey, pad, PinDPad::left);
    app->input->mapButton(rightKey, pad, PinDPad::right);

    // Send a built-in event for each click. The click of a key is sent when it
    // is pushed, and again for each repeat
    app->input->mapEvent(upKey, ClickType::click, Event::input_up);
    app->input->mapEvent(downKey, ClickType::click, Event::input_down);
    app->input->mapEvent(leftKey, ClickType::click, Event::input_left);
    app->input->mapEvent(rightKey, ClickType::click, Event::input_right);
    app->input->mapEvent(centreButton, ClickType::click, Event::input_action);

    // Listen for the built-in events
    CallbackListener* listener = new CallbackListener(onInput);
    app->messenger->addListener(Event::input_up, listener);
    app->messenger->addListener(Event::input_down, listener);
    app->messenger->addListener(Event::input_left, listener);
    app->messenger->addListener(Event::input_right, listener);
    app->messenger->addListener(Event::input_action, listener);
}

void loop() {
    // Call update as often as possible
    app->update();
}

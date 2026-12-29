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
 * A direction pad moves a box around the display, and its centre switch
 * changes the box and the text as the button does in the example 004-button.
 *
 * A direction pad (PinDPad) is a control with one switch per direction: a
 * D-pad, a digital (arcade) joystick or a five-way navigation switch. It gives
 * the same outputs as the analogue joystick of the example 018-joystick (two
 * axes and a button), so the rest of this sketch is the same as that example.
 * The difference is in the values: an axis of a direction pad is at rest or at
 * its end, so the box is still or moves at full speed.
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

// Pixels that the box moves per frame while a direction is pushed
const float_t SPEED = 3.0f;

App* app;
Box* box;
Text* text;

// The position of the box, with its fraction of a pixel
float_t boxX = 10;
float_t boxY = 10;

// The sketch's own names for its controls. Input only sees the numbers. Axes
// and buttons are numbered separately, each from 0
enum Axes : uint8_t {
    moveX,
    moveY
};
enum Buttons : uint8_t {
    centreButton
};

// Define custom events we want to capture. These events can be any number > 255 (0-255 are reserved)
typedef enum {
    button_down = 1000,
    button_up = 1001,
    button_click = 1002,
    button_dblclick = 1003,
    button_hold = 1004,
    button_clickhold = 1005,
} CustomEvent;

bool buttonEvent(uint32_t event, void* data) {
    // Perform different action based on the event that we received
    switch (event) {
        case button_down:
            box->color = Color8888::Crimson;
            box->dirty(); // Force the box to redraw after a change
            break;
        case button_up:
            box->color = Color8888::PaleGreen;
            box->dirty(); // Force the box to redraw after a change
            break;
        case button_click:
            text->text(S("Click"));
            break;
        case button_dblclick:
            text->text(S("Double-click"));
            break;
        case button_hold:
            text->text(S("Hold"));
            break;
        case button_clickhold:
            text->text(S("Click then hold"));
            break;
    }
    return true;
}

// Called once per rendered frame, before the frame is drawn
bool onRenderFrame(uint32_t event, void* data) {
    // axis() returns -1.0, 0 or 1.0 for a direction pad. On a diagonal both axes give
    // 0.707, so that the box is as fast diagonally as it is straight
    float_t dx = app->input->axis(moveX) * SPEED;
    float_t dy = app->input->axis(moveY) * SPEED;
    if ((dx == 0) && (dy == 0)) return true;

    // Move the box, and keep all of it on the display
    float_t maxX = app->stage->width() - box->width();
    float_t maxY = app->stage->height() - box->height();
    boxX += dx;
    boxY += dy;
    if (boxX < 0) boxX = 0;
    if (boxX > maxX) boxX = maxX;
    if (boxY < 0) boxY = 0;
    if (boxY > maxY) boxY = maxY;
    box->x(boxX);
    box->y(boxY);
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

    // Create a text area to show click types
    text = Text::Create(&PixelSix);
    text->text(S("Push a direction or the centre"));
    text->width(app->stage->width() - 20);
    text->x(10);
    text->y(40);
    text->color(Color8888::White);
    app->stage->addChild(text);

    // Create a box to show the state of the button. It is added after the text, so it is drawn over it
    box = Box::Create(boxX, boxY, 20, 20);
    box->color = Color8888::PaleGreen;
    app->stage->addChild(box);

    // Add the direction pad as an input device. Its outputs are axis 0 (x), axis 1 (y)
    // and button 0 (the centre switch). The four directions are also buttons 1 to 4
    // (PinDPad::up, down, left and right), which this sketch does not use
    PinDPad* pad = new PinDPad(DPAD_UP_PIN, DPAD_DOWN_PIN, DPAD_LEFT_PIN, DPAD_RIGHT_PIN, DPAD_CENTRE_PIN);
    pad->invert(DPAD_INVERT_X, DPAD_INVERT_Y);
    // The 'false' means that the device is not also mapped to the built-in input events,
    // because this sketch maps the outputs itself
    app->input->addDevice(pad, false);

    // Give the outputs the sketch's names
    app->input->mapAxis(moveX, pad, 0);
    app->input->mapAxis(moveY, pad, 1);
    app->input->mapButton(centreButton, pad, PinDPad::centre);

    // Define which actions of the centre switch we want events fired for
    app->input->mapEvent(centreButton, ClickType::down, CustomEvent::button_down);
    app->input->mapEvent(centreButton, ClickType::up, CustomEvent::button_up);
    app->input->mapEvent(centreButton, ClickType::click, CustomEvent::button_click);           // A quick click of the button
    app->input->mapEvent(centreButton, ClickType::dbl_click, CustomEvent::button_dblclick);    // A quick double-click of the button
    app->input->mapEvent(centreButton, ClickType::hold, CustomEvent::button_hold);             // Hold the button down
    app->input->mapEvent(centreButton, ClickType::click_hold, CustomEvent::button_clickhold);  // A quick click followed by holding the button down

    // Listen for the events we are interested in
    app->messenger->addListener(CustomEvent::button_down, new CallbackListener(buttonEvent));
    app->messenger->addListener(CustomEvent::button_up, new CallbackListener(buttonEvent));
    app->messenger->addListener(CustomEvent::button_click, new CallbackListener(buttonEvent));
    app->messenger->addListener(CustomEvent::button_dblclick, new CallbackListener(buttonEvent));
    app->messenger->addListener(CustomEvent::button_hold, new CallbackListener(buttonEvent));
    app->messenger->addListener(CustomEvent::button_clickhold, new CallbackListener(buttonEvent));

    // Move the box once per rendered frame
    app->messenger->addListener(Event::update_render, new CallbackListener(onRenderFrame));
}

void loop() {
    // Call update as often as possible
    app->update();
}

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
 * An analogue joystick (thumb stick) moves a box around the display, and the
 * switch under the stick changes the box and the text as the button does in
 * the example 004-button.
 *
 * The further the stick is pushed, the faster the box moves. The box stops at
 * the edges of the display.
 *
 * Wiring of a joystick module (two potentiometers and a switch):
 *      GND         ground
 *      +5V / VCC   3.3 V. Do not use 5 V on a board whose pins are for 3.3 V
 *      VRX         an analogue input pin (JOY_X_PIN)
 *      VRY         an analogue input pin (JOY_Y_PIN)
 *      SW          a digital pin (JOY_BUTTON_PIN). The switch connects it to ground
 * The pins below are for a Teensy 4.1, where the three signal pins of the
 * module line up with pins 39, 38 and 37.
 */

// The pins that the joystick is connected to
#ifndef JOY_X_PIN
#define JOY_X_PIN 39
#endif
#ifndef JOY_Y_PIN
#define JOY_Y_PIN 38
#endif
#ifndef JOY_BUTTON_PIN
#define JOY_BUTTON_PIN 37
#endif

// Change these to true if the box moves the wrong way. It depends on how the
// joystick is mounted
#ifndef JOY_INVERT_X
#define JOY_INVERT_X false
#endif
#ifndef JOY_INVERT_Y
#define JOY_INVERT_Y false
#endif

// How the box's speed follows the stick, -1.0 to 1.0. At 0 the speed rises in a
// straight line with the stick. Above 0 a small push already gives a high speed.
// Below 0 the speed stays low for longer, which makes small movements easier
#ifndef JOY_SENSITIVITY
#define JOY_SENSITIVITY 0.0f
#endif

// Pixels that the box moves per frame when the stick is pushed all the way
const float_t SPEED = 6.0f;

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
    stickButton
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
    // axis() returns -1.0 to 1.0, and 0 while the stick is at rest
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
    text->text(S("Move the stick, press it"));
    text->width(app->stage->width() - 20);
    text->x(10);
    text->y(40);
    text->color(Color8888::White);
    app->stage->addChild(text);

    // Create a box to show the state of the button. It is added after the text, so it is drawn over it
    box = Box::Create(boxX, boxY, 20, 20);
    box->color = Color8888::PaleGreen;
    app->stage->addChild(box);

    // Add the joystick as an input device. Its outputs are axis 0 (x), axis 1 (y) and button 0 (the switch)
    PinJoystick* joystick = new PinJoystick(JOY_X_PIN, JOY_Y_PIN, JOY_BUTTON_PIN);
    joystick->invert(JOY_INVERT_X, JOY_INVERT_Y);
    joystick->sensitivity(JOY_SENSITIVITY);
    // The 'false' means that the device is not also mapped to the built-in input events,
    // because this sketch maps the outputs itself
    app->input->addDevice(joystick, false);

    // The stick is at rest now: take its position as the centre. A stick seldom
    // rests at exactly the middle of its range, and the box would drift without this
    joystick->calibrateCentre();

    // Give the outputs the sketch's names
    app->input->mapAxis(moveX, joystick, 0);
    app->input->mapAxis(moveY, joystick, 1);
    app->input->mapButton(stickButton, joystick, 0);


    // Define which actions of the switch we want events fired for
    app->input->mapEvent(stickButton, ClickType::down, CustomEvent::button_down);
    app->input->mapEvent(stickButton, ClickType::up, CustomEvent::button_up);
    app->input->mapEvent(stickButton, ClickType::click, CustomEvent::button_click);           // A quick click of the button
    app->input->mapEvent(stickButton, ClickType::dbl_click, CustomEvent::button_dblclick);    // A quick double-click of the button
    app->input->mapEvent(stickButton, ClickType::hold, CustomEvent::button_hold);             // Hold the button down
    app->input->mapEvent(stickButton, ClickType::click_hold, CustomEvent::button_clickhold);  // A quick click followed by holding the button down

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

#if defined(JOY_PRINT)
    // For testing: print the raw and the calibrated values 5 times per second
    static uint32_t last = 0;
    if (millis() - last >= 200) {
        last = millis();
        Serial.print(F("raw "));
        Serial.print(app->input->axisRaw(moveX));
        Serial.print(F(" "));
        Serial.print(app->input->axisRaw(moveY));
        Serial.print(F("  axis "));
        Serial.print(app->input->axis(moveX));
        Serial.print(F(" "));
        Serial.print(app->input->axis(moveY));
        Serial.print(F("  button "));
        Serial.println(app->input->button(stickButton));
    }
#endif
}

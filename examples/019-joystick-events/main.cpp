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
 * An analogue joystick (thumb stick) moves a box around the display in steps,
 * and the switch under the stick changes the box and the text as the button
 * does in the example 004-button.
 *
 * This is the example 018-joystick with one difference. There, the sketch reads
 * the position of the stick every frame. Here, Input sends an event when the
 * stick is pushed past half of its travel in a direction (Event::input_left,
 * input_right, input_up, input_down), and the box moves one step per event.
 * While the stick is held there, the event is repeated: first after a quarter
 * of a second, then ten times per second. A click of the switch turns the
 * different first repeat off and on: when it is off, the first repeat comes
 * after the same time as the later ones. This is how a menu or a grid is usually
 * controlled, and the same events can come from buttons, so the code that
 * handles them does not depend on the kind of control.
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

// How far the stick must be pushed to send an event: 0.0 to 1.0, where 1.0 is all the way
const float_t THRESHOLD = 0.5f;

// While the stick is held past the threshold the event is repeated: the first
// time after FIRST_REPEAT seconds, and then every REPEAT seconds
const float_t REPEAT = 0.1f;
const float_t FIRST_REPEAT = 0.25f;

// Pixels that the box moves per event. It is half the size of the box
const float_t STEP = 10.0f;

App* app;
Box* box;
Text* text;
Text* repeatText;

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

// Whether the first repeat takes a different time (FIRST_REPEAT) from the later ones (REPEAT)
bool firstRepeatDiffers = true;

// Set the repeat of both axes, and show which setting is used
void applyRepeat() {
    // A first repeat period of 0 means the same as the repeat period
    float_t first = firstRepeatDiffers ? FIRST_REPEAT : 0;
    app->input->axisEventRepeat(moveX, REPEAT, first);
    app->input->axisEventRepeat(moveY, REPEAT, first);
    repeatText->text(firstRepeatDiffers ? S("First repeat: longer") : S("First repeat: same"));
}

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
            firstRepeatDiffers = !firstRepeatDiffers;
            applyRepeat();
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

// Called for each move event: when the stick passes the threshold, and for each repeat
bool moveEvent(uint32_t event, void* data) {
    switch (event) {
        case Event::input_left:
            boxX -= STEP;
            break;
        case Event::input_right:
            boxX += STEP;
            break;
        case Event::input_up:
            boxY -= STEP;
            break;
        case Event::input_down:
            boxY += STEP;
            break;
    }
#if defined(JOY_PRINT)
    // For testing: print the number of the event and the time
    Serial.print(F("event "));
    Serial.print(event);
    Serial.print(F(" at "));
    Serial.println(millis());
#endif

    // Keep all of the box on the display
    float_t maxX = app->stage->width() - box->width();
    float_t maxY = app->stage->height() - box->height();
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

    // A second line of text shows how the first repeat is set
    repeatText = Text::Create(&PixelSix);
    repeatText->width(app->stage->width() - 20);
    repeatText->x(10);
    repeatText->y(55);
    repeatText->color(Color8888::White);
    app->stage->addChild(repeatText);

    // Create a box to show the state of the button. It is added after the text, so it is drawn over it
    box = Box::Create(boxX, boxY, 20, 20);
    box->color = Color8888::PaleGreen;
    app->stage->addChild(box);

    // Add the joystick as an input device. Its outputs are axis 0 (x), axis 1 (y) and button 0 (the switch)
    PinJoystick* joystick = new PinJoystick(JOY_X_PIN, JOY_Y_PIN, JOY_BUTTON_PIN);
    joystick->invert(JOY_INVERT_X, JOY_INVERT_Y);
    app->input->addDevice(joystick);

    // The stick is at rest now: take its position as the centre. A stick seldom
    // rests at exactly the middle of its range
    joystick->calibrateCentre();

    // Give the outputs the sketch's names
    app->input->mapAxis(moveX, joystick, 0);
    app->input->mapAxis(moveY, joystick, 1);
    app->input->mapButton(stickButton, joystick, 0);

    // Send an event when an axis passes the threshold in a direction. Left and
    // up are the negative directions
    app->input->mapAxisEvent(moveX, MoveType::move_negative, Event::input_left, THRESHOLD);
    app->input->mapAxisEvent(moveX, MoveType::move_positive, Event::input_right, THRESHOLD);
    app->input->mapAxisEvent(moveY, MoveType::move_negative, Event::input_up, THRESHOLD);
    app->input->mapAxisEvent(moveY, MoveType::move_positive, Event::input_down, THRESHOLD);

    // Repeat the events while the stick is held. The repeat belongs to the axis
    // and is used for both of its directions. mapAxisEvent can also set it,
    // with two more parameters after the threshold
    applyRepeat();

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

    // Move the box when a move event arrives
    app->messenger->addListener(Event::input_left, new CallbackListener(moveEvent));
    app->messenger->addListener(Event::input_right, new CallbackListener(moveEvent));
    app->messenger->addListener(Event::input_up, new CallbackListener(moveEvent));
    app->messenger->addListener(Event::input_down, new CallbackListener(moveEvent));
}

void loop() {
    // Call update as often as possible
    app->update();
}

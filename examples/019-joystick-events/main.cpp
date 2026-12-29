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
 * An analogue joystick (thumb stick) moves a box around the display in steps.
 *
 * In the example 018-joystick the sketch reads the position of the stick every
 * frame. Here the sketch only listens for built-in events of the SDK:
 * Event::input_left, input_right, input_up and input_down for the stick, and
 * Event::input_action for the switch under it. It defines no events of its own.
 *
 * Input::addDevice maps the joystick to these events (the device's standard
 * events), so the sketch needs no mapping calls of its own. An event is sent when the stick is
 * pushed past half of its travel in a direction, and the box moves one step
 * per event. While the stick is held there, the event is repeated: first after
 * a quarter of a second, then ten times per second. This is how a menu or a
 * grid is usually controlled. The direction pad of the example 022-dpad-keys
 * sends the same events, so the listener is the same in both.
 *
 * A click of the switch turns the different first repeat off and on: when it
 * is off, the first repeat comes after the same time as the later ones. The
 * text shows which is used.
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

// While the stick is held in a direction the event is repeated: the first
// time after FIRST_REPEAT seconds, and then every REPEAT seconds
const float_t REPEAT = 0.1f;
const float_t FIRST_REPEAT = 0.25f;

// Pixels that the box moves per event. It is half the size of the box
const float_t STEP = 10.0f;

App* app;
Box* box;
Text* repeatText;
PinJoystick* joystick;

// Whether the first repeat takes a different time (FIRST_REPEAT) from the later ones (REPEAT)
bool firstRepeatDiffers = true;

// Set the repeat of the joystick's events, and show which setting is used
void applyRepeat() {
    // A first repeat period of 0 means the same as the repeat period
    joystick->repeat(REPEAT, firstRepeatDiffers ? FIRST_REPEAT : 0);
    repeatText->text(firstRepeatDiffers ? S("First repeat: longer") : S("First repeat: same"));
}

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
            firstRepeatDiffers = !firstRepeatDiffers;
            applyRepeat();
            return true;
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

    // A line of text shows how the first repeat is set
    repeatText = Text::Create(&PixelSix);
    repeatText->width(app->stage->width() - 20);
    repeatText->x(10);
    repeatText->y(40);
    repeatText->color(Color8888::White);
    app->stage->addChild(repeatText);

    // Create the box. It is added after the text, so it is drawn over it
    box = Box::Create(10, 10, 20, 20);
    box->color = Color8888::PaleGreen;
    app->stage->addChild(box);

    // Add the joystick as an input device. This also maps it to the events that
    // such a control usually sends: Event::input_left, input_right, input_up
    // and input_down for the stick, and Event::input_action for a click of the
    // switch. The sketch needs no mapAxis, mapAxisEvent, mapButton or mapEvent calls
    joystick = new PinJoystick(JOY_X_PIN, JOY_Y_PIN, JOY_BUTTON_PIN);
    joystick->invert(JOY_INVERT_X, JOY_INVERT_Y);
    app->input->addDevice(joystick);

    // The stick is at rest now: take its position as the centre. A stick seldom
    // rests at exactly the middle of its range
    joystick->calibrateCentre();

    // Set how the events repeat while the stick is held
    applyRepeat();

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

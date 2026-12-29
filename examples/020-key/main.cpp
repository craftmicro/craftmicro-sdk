#include <CraftMicro.h>

// The display depends on the board
#if defined(ARDUINO_ARCH_ESP32)
#include "TFT_eSPI_display.h"
#else
#include "ILI9341_t3_display.h"
#endif

using namespace craft;

/**
 * A key makes a box jump. The box rests on the bottom edge of the display. Each
 * click of the key makes it jump up and a little to the side, and it turns
 * around when it reaches the left or right edge.
 *
 * A key (PinKey) is a simpler kind of button than the one in the example
 * 004-button (PinButton). It has three actions: down, click and up. The click
 * is sent at the moment the key goes down, so the box jumps without delay. A
 * PinButton sends its click when the button comes up, because it first has to
 * find out whether the push is a click, a double click or a hold.
 *
 * While the key is held it repeats, as a key of a keyboard does: it sends up,
 * down and click again, first after half a second and then five times per
 * second. The box therefore keeps jumping while the key is held.
 *
 * Wiring: a switch between KEY_PIN and ground. For a button module that drives
 * its output itself, set the two constants below to match it.
 */

// The pin that the key is connected to
#ifndef KEY_PIN
#define KEY_PIN 40
#endif
// true: the pin reads LOW while the key is down. false: it reads HIGH while the key is down
#ifndef KEY_DOWN_IS_LOW
#define KEY_DOWN_IS_LOW true
#endif
// true: use the processor's internal resistor to hold the pin at the level of a released key.
// false: the circuit has its own resistor, or a module drives the pin
#ifndef KEY_INTERNAL_PULL
#define KEY_INTERNAL_PULL true
#endif

// The movement of the box, in pixels per rendered frame
const float_t JUMP_SPEED = 9.0f;    // Upward speed at the start of a jump
const float_t GRAVITY = 3.0f;       // The upward speed is reduced by this much every frame
const float_t SIDE_SPEED = 2.5f;    // Sideways speed while the box is in the air

const float_t BOX_SIZE = 20;

App* app;
Box* box;

// The position of the box, with its fraction of a pixel
float_t boxX = 10;
float_t boxY = 0;
// The speed of the box. speedY is negative while the box moves up
float_t speedY = 0;
// 1: the box jumps to the right. -1: to the left
float_t direction = 1;
// Whether the box is in the air
bool jumping = false;
// A click that arrived while the box was in the air. The box jumps again when it lands
bool jumpWaiting = false;

// The sketch's own names for its buttons. Input only sees the numbers
enum Buttons : uint8_t {
    jumpKey
};

// Define custom events we want to capture. These events can be any number > 255 (0-255 are reserved)
typedef enum {
    key_down = 1000,
    key_up = 1001,
    key_click = 1002,
} CustomEvent;

bool keyEvent(uint32_t event, void* data) {
    switch (event) {
        case key_down:
            box->color = Color8888::Crimson;
            box->dirty(); // Force the box to redraw after a change
            break;
        case key_up:
            box->color = Color8888::PaleGreen;
            box->dirty();
            break;
        case key_click:
            // Jump now, or as soon as the box lands
            if (jumping) jumpWaiting = true;
            else {
                jumping = true;
                speedY = -JUMP_SPEED;
            }
            break;
    }
    return true;
}

// Called once per rendered frame, before the frame is drawn
bool onRenderFrame(uint32_t event, void* data) {
    if (!jumping) return true;
    float_t maxX = app->stage->width() - BOX_SIZE;
    float_t floorY = app->stage->height() - BOX_SIZE;

    // Sideways, and turn around at the edges of the display
    boxX += SIDE_SPEED * direction;
    if (boxX < 0) {
        boxX = 0;
        direction = 1;
    }
    else if (boxX > maxX) {
        boxX = maxX;
        direction = -1;
    }

    // Up, then down again
    boxY += speedY;
    speedY += GRAVITY;
    if (boxY >= floorY) {
        // Landed
        boxY = floorY;
        jumping = jumpWaiting;
        jumpWaiting = false;
        speedY = jumping ? -JUMP_SPEED : 0;
    }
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

    // Create the box, resting on the bottom edge of the display
    boxY = app->stage->height() - BOX_SIZE;
    box = Box::Create(boxX, boxY, BOX_SIZE, BOX_SIZE);
    box->color = Color8888::PaleGreen;
    app->stage->addChild(box);

    // Add the key as an input device, and give it the name 'jumpKey'. A key is
    // mapped in the same way as a button
    PinKey* key = new PinKey(KEY_PIN, KEY_DOWN_IS_LOW, KEY_INTERNAL_PULL);
    // The 'false' means that the device is not also mapped to the built-in input events,
    // because this sketch maps the outputs itself
    app->input->addDevice(key, false);
    app->input->mapButton(jumpKey, key);

    // While the key is held: the first repeat after 0.5 seconds, then one every
    // 0.2 seconds. These are also the defaults. key->repeat(0) turns the repeat off
    key->repeat(0.2f, 0.5f);

    // Define which actions we want events fired for. A key has only these three
    app->input->mapEvent(jumpKey, ClickType::down, CustomEvent::key_down);
    app->input->mapEvent(jumpKey, ClickType::click, CustomEvent::key_click);
    app->input->mapEvent(jumpKey, ClickType::up, CustomEvent::key_up);

    // Listen for the events we are interested in
    app->messenger->addListener(CustomEvent::key_down, new CallbackListener(keyEvent));
    app->messenger->addListener(CustomEvent::key_click, new CallbackListener(keyEvent));
    app->messenger->addListener(CustomEvent::key_up, new CallbackListener(keyEvent));

    // Move the box once per rendered frame
    app->messenger->addListener(Event::update_render, new CallbackListener(onRenderFrame));
}

void loop() {
    // Call update as often as possible
    app->update();
}

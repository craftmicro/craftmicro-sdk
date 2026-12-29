#include <CraftMicro.h>
#include "TFT_eSPI_display.h"
#include "resources/font_PixelSix.h"

using namespace craft;

App* app;
Box* box;
Text* text;

// The pin that the button is connected to
const uint8_t BUTTON_PIN = 35;
// false: the pin reads HIGH while the button is down. Change this to true if it reads LOW while the button is down
const bool BUTTON_DOWN_IS_LOW = false;
// false: the circuit has its own resistor that holds the pin at the level of a released button.
// Change this to true to use the processor's internal resistor instead
const bool BUTTON_INTERNAL_PULL = false;

// The sketch's own names for its buttons. Input only sees the numbers
enum Buttons : uint8_t {
    mainButton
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
            box->dirty(); // Force the box to rdraw after a change
            break;
        case button_up:
            box->color = Color8888::PaleGreen;
            box->dirty(); // Force the box to rdraw after a change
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

void setup() {
    // Create a new application. Scale all pixels to 2x2
    app = new App(new TFTeSPIDisplay(0, 2));

    app->serialBegin();
    // Set background color
    app->stage->backgroundColor(Color8888::SaddleBrown);

    // Create a box to show the state of the button 
    box = Box::Create(10, 10, 20, 20);
    box->color = Color8888::PaleGreen;
    app->stage->addChild(box);

    // Create a text area to show click types
    text = Text::Create(&PixelSix);
    text->text(S("Press the button"));
    text->width(app->stage->width() - 20);
    text->x(10);
    text->y(40);
    text->color(Color8888::White);
    app->stage->addChild(text);

    // Add the button as an input device, and give it the name 'mainButton'
    // The 'false' means that the button is not also mapped to the built-in events of a
    // button (see the example 023-button-events), because this sketch defines its own
    InputDevice* button = app->input->addDevice(new PinButton(BUTTON_PIN, BUTTON_DOWN_IS_LOW, BUTTON_INTERNAL_PULL), false);
    app->input->mapButton(mainButton, button);

    // Define which actions we want events fired for
    app->input->mapEvent(mainButton, ClickType::down, CustomEvent::button_down);
    app->input->mapEvent(mainButton, ClickType::up, CustomEvent::button_up);
    app->input->mapEvent(mainButton, ClickType::click, CustomEvent::button_click);           // A quick click of the button
    app->input->mapEvent(mainButton, ClickType::dbl_click, CustomEvent::button_dblclick);    // A quick double-click of the button
    app->input->mapEvent(mainButton, ClickType::hold, CustomEvent::button_hold);             // Hold the button down
    app->input->mapEvent(mainButton, ClickType::click_hold, CustomEvent::button_clickhold);  // A quick click followed by holding the button down

    // Listen for the events we are interested in
    app->messenger->addListener(CustomEvent::button_down, new CallbackListener(buttonEvent));
    app->messenger->addListener(CustomEvent::button_up, new CallbackListener(buttonEvent));
    app->messenger->addListener(CustomEvent::button_click, new CallbackListener(buttonEvent));
    app->messenger->addListener(CustomEvent::button_dblclick, new CallbackListener(buttonEvent));
    app->messenger->addListener(CustomEvent::button_hold, new CallbackListener(buttonEvent));
    app->messenger->addListener(CustomEvent::button_clickhold, new CallbackListener(buttonEvent));
}

void loop() {
    // Call update as often as possible
    app->update();
}

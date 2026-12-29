#include <CraftMicro.h>

// The display depends on the board
#if defined(ARDUINO_ARCH_ESP32)
#include "TFT_eSPI_display.h"
#else
#include "ILI9341_t3_display.h"
#endif

using namespace craft;

/**
 * A matrix of buttons (a keypad, or a block of buttons) with a PinMatrix.
 *
 * In a matrix, each switch connects one row line to one column line. A block
 * of 2 x 2 buttons has 4 pins and a keypad of 4 x 4 keys has 8, and none of
 * them is a ground pin. The lines are often labelled R1, R2, ... for the rows
 * and C1, C2, ... or L1, L2, ... for the columns. PinMatrix finds the closed
 * switches by driving one row at a time and reading the columns.
 *
 * The display shows one box for each button, in the same arrangement:
 *      A box is white while its button is held down. The sketch reads this
 *      with Input::button, once for each frame.
 *      A click of a button changes the color of its box between green and
 *      red. The sketch receives this as an event.
 *
 * Without a diode at each switch, three buttons at the corners of a rectangle
 * cannot be told from four. PinMatrix then leaves those four buttons as they
 * were, so the third button does not turn white until another is released.
 *
 * Wiring: each row line and each column line to a digital pin. No resistors
 * are needed. If a box other than the one expected answers to a button, change
 * the order of the pins in the two lists below.
 */

// The pins of the row lines, in order from the first row, separated by commas
#ifndef MATRIX_ROW_PINS
#define MATRIX_ROW_PINS 18, 17
#endif
// The pins of the column lines, in order from the first column
#ifndef MATRIX_COLUMN_PINS
#define MATRIX_COLUMN_PINS 20, 19
#endif

const uint8_t ROW_PINS[] = { MATRIX_ROW_PINS };
const uint8_t COLUMN_PINS[] = { MATRIX_COLUMN_PINS };
const uint8_t ROWS = sizeof(ROW_PINS);
const uint8_t COLUMNS = sizeof(COLUMN_PINS);
const uint8_t BUTTONS = ROWS * COLUMNS;

// The sketch's identifier of a button is the number of its switch in the
// matrix: 0 for row 0 column 0, counting along each row. The click of each
// button has its own event. Custom events can be any number > 255
const uint32_t FIRST_CLICK_EVENT = 1000;

// The size of a box and the space between two boxes, in pixels
const float_t BOX_GAP = 6;

App* app;
Box** boxes;
// For each button: whether a click has changed its box to red, and whether the box is drawn as held
bool* isRed;
bool* shownDown;

// Set the color of a box from the state of its button
void showButton(uint8_t button, bool down) {
    boxes[button]->color = down ? Color8888::White : isRed[button] ? Color8888::Crimson : Color8888::PaleGreen;
    boxes[button]->dirty(); // Force the box to redraw after a change
    shownDown[button] = down;
}

// Called for a click of any button
bool onClick(uint32_t event, void* data) {
    uint8_t button = event - FIRST_CLICK_EVENT;
    isRed[button] = !isRed[button];
    showButton(button, shownDown[button]);
    return true;
}

// Called once for each frame
bool onRenderFrame(uint32_t event, void* data) {
    for (uint8_t button = 0; button < BUTTONS; button++) {
        bool down = app->input->button(button);
        if (down != shownDown[button]) showButton(button, down);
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

    // One box for each button, in the arrangement of the matrix. The boxes are
    // as large as fits on the display, up to 30 pixels
    float_t boxSize = 30;
    float_t fitX = (app->stage->width() - (COLUMNS + 1) * BOX_GAP) / COLUMNS;
    float_t fitY = (app->stage->height() - (ROWS + 1) * BOX_GAP) / ROWS;
    if (fitX < boxSize) boxSize = fitX;
    if (fitY < boxSize) boxSize = fitY;
    float_t left = (app->stage->width() - COLUMNS * boxSize - (COLUMNS - 1) * BOX_GAP) / 2;
    float_t top = (app->stage->height() - ROWS * boxSize - (ROWS - 1) * BOX_GAP) / 2;
    boxes = new Box*[BUTTONS];
    isRed = new bool[BUTTONS];
    shownDown = new bool[BUTTONS];

    // Add the matrix as an input device. A matrix has no standard events, so
    // the sketch maps each button itself
    PinMatrix* matrix = new PinMatrix(ROW_PINS, ROWS, COLUMN_PINS, COLUMNS);
    app->input->addDevice(matrix);

    CallbackListener* clickListener = new CallbackListener(onClick);
    for (uint8_t row = 0; row < ROWS; row++) {
        for (uint8_t column = 0; column < COLUMNS; column++) {
            // The number of the switch in this row and column
            uint8_t button = matrix->output(row, column);

            boxes[button] = Box::Create(left + column * (boxSize + BOX_GAP), top + row * (boxSize + BOX_GAP), boxSize, boxSize);
            app->stage->addChild(boxes[button]);
            isRed[button] = false;
            showButton(button, false);

            // Connect the switch to the identifier of the same number, and send an event for its click
            app->input->mapButton(button, matrix, button);
            app->input->mapEvent(button, ClickType::click, FIRST_CLICK_EVENT + button);
            app->messenger->addListener(FIRST_CLICK_EVENT + button, clickListener);
        }
    }

    // Read the buttons once for each frame
    app->messenger->addListener(Event::update_render, new CallbackListener(onRenderFrame));
}

void loop() {
    // Call update as often as possible
    app->update();
}

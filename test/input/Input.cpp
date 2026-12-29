#include "catch.hpp"
#include <vector>
#include "core/Messenger.h"
#include "input/Input.h"
#include "input/PinInput.h"

using namespace craft;

namespace {
    const int PIN = 5;
    const int PIN_X = 6;
    const int PIN_Y = 7;
    enum { EV_DOWN = 1000, EV_UP, EV_CLICK, EV_DBL, EV_HOLD, EV_LEFT, EV_RIGHT, EV_MOVE, EV_RELEASE };
    enum { BUTTON = 3 };
    enum { AXIS_X = 0, AXIS_Y = 1 };
    std::vector<uint32_t> events;
    bool record(uint32_t event, void*) {
        events.push_back(event);
        return true;
    }

    // Hold the pin at one level for a time, updating the input every 5 ms
    void run(Input& input, int level, float_t seconds) {
        testPinState[PIN] = level;
        for (float_t t = 0; t < seconds; t += 0.005f) input.update(0.005f);
    }

    // A button that is down while its pin is high
    struct Fixture {
        Messenger messenger;
        Input input;
        PinButton button;
        Fixture() : input(&messenger), button(PIN, false, false) {
            events.clear();
            testPinState[PIN] = LOW;
            input.addDevice(&button);
            input.mapButton(BUTTON, &button);
            const ClickType types[] = { ClickType::down, ClickType::up, ClickType::click, ClickType::dbl_click, ClickType::hold };
            for (int i = 0; i < 5; i++) {
                input.mapEvent(BUTTON, types[i], EV_DOWN + i);
                messenger.addListener(EV_DOWN + i, new CallbackListener(record));
            }
        }
    };

    // A device whose values the test sets
    struct TestDevice : public InputDevice {
        int16_t axisValue = 0;
        // Counts that the device has collected on its two motion outputs (0: x, 1: y). The next update takes them
        int32_t dx = 0;
        int32_t dy = 0;
        // Counts of the last update, which motion() returns
        int32_t updateDx = 0;
        int32_t updateDy = 0;
        bool down = false;
        int16_t axisRaw(uint8_t) override { return axisValue; }
        void update(float_t) override {
            updateDx = dx;
            updateDy = dy;
            dx = 0;
            dy = 0;
        }
        int32_t motion(uint8_t output) override { return (output == 0) ? updateDx : updateDy; }
        bool button(uint8_t) override { return down; }
    };
}

TEST_CASE("Button click") {
    Fixture f;
    run(f.input, HIGH, 0.1f);
    REQUIRE(f.input.button(BUTTON));
    run(f.input, LOW, 0.5f);
    REQUIRE(!f.input.button(BUTTON));
    REQUIRE(events == std::vector<uint32_t>{ EV_DOWN, EV_UP, EV_CLICK });
}

TEST_CASE("Button double-click and hold") {
    Fixture f;
    run(f.input, HIGH, 0.1f);
    run(f.input, LOW, 0.1f);
    run(f.input, HIGH, 0.1f);
    run(f.input, LOW, 0.5f);
    REQUIRE(events == std::vector<uint32_t>{ EV_DOWN, EV_UP, EV_DOWN, EV_DBL, EV_UP });
    REQUIRE(!f.input.button(BUTTON));

    events.clear();
    run(f.input, HIGH, 1.0f);
    REQUIRE(f.input.button(BUTTON));
    run(f.input, LOW, 0.5f);
    REQUIRE(events == std::vector<uint32_t>{ EV_DOWN, EV_HOLD, EV_UP });
}

TEST_CASE("False release reading while a button is down") {
    // The pin reads as released for 10 ms in the middle of a press. Before the fix,
    // this sent 'down' twice with no 'up' between them
    Fixture f;
    run(f.input, HIGH, 0.1f);
    run(f.input, LOW, 0.01f);
    run(f.input, HIGH, 0.1f);
    run(f.input, LOW, 0.5f);
    REQUIRE(events == std::vector<uint32_t>{ EV_DOWN, EV_UP, EV_CLICK });

    // The time before the false reading still counts towards a hold
    events.clear();
    run(f.input, HIGH, 0.4f);
    run(f.input, LOW, 0.01f);
    run(f.input, HIGH, 0.4f);
    run(f.input, LOW, 0.5f);
    REQUIRE(events == std::vector<uint32_t>{ EV_DOWN, EV_HOLD, EV_UP });
}

TEST_CASE("A button that is down while its pin is low") {
    Messenger messenger;
    Input input(&messenger);
    PinButton button(PIN);
    testPinState[PIN] = HIGH;
    input.addDevice(&button);
    input.mapButton(0, &button);
    for (int i = 0; i < 20; i++) input.update(0.005f);
    REQUIRE(!input.button(0));
    testPinState[PIN] = LOW;
    for (int i = 0; i < 20; i++) input.update(0.005f);
    REQUIRE(input.button(0));
}

TEST_CASE("A key sends its click when it goes down, and repeats while held") {
    Messenger messenger;
    Input input(&messenger);
    PinKey key(PIN);
    key.repeat(0.2f, 0.5f);
    testPinState[PIN] = HIGH;
    events.clear();
    input.addDevice(&key);
    input.mapButton(0, &key);
    // Mapped in another order than they are sent in
    input.mapEvent(0, ClickType::click, EV_CLICK);
    input.mapEvent(0, ClickType::up, EV_UP);
    input.mapEvent(0, ClickType::down, EV_DOWN);
    // A key has none of these actions
    input.mapEvent(0, ClickType::dbl_click, EV_DBL);
    input.mapEvent(0, ClickType::hold, EV_HOLD);
    for (uint32_t e = EV_DOWN; e <= EV_HOLD; e++) messenger.addListener(e, new CallbackListener(record));

    // Hold the pin at a level for a time, in updates of 5 ms, and return the events sent
    auto hold = [&](int level, float_t seconds) {
        testPinState[PIN] = level;
        int steps = (int)(seconds * 200 + 0.5f);
        for (int i = 0; i < steps; i++) input.update(0.005f);
        std::vector<uint32_t> sent = events;
        events.clear();
        return sent;
    };
    std::vector<uint32_t> press = { EV_DOWN, EV_CLICK };
    std::vector<uint32_t> repeat = { EV_UP, EV_DOWN, EV_CLICK };
    std::vector<uint32_t> release = { EV_UP };

    REQUIRE(hold(HIGH, 0.1f).empty());
    // A short push: the click comes with the first update, not at the release
    REQUIRE(hold(LOW, 0.005f) == press);
    REQUIRE(input.button(0));
    REQUIRE(hold(LOW, 0.1f).empty());
    REQUIRE(hold(HIGH, 0.1f) == release);
    REQUIRE(!input.button(0));

    // Two quick pushes are two clicks, not a double click
    REQUIRE(hold(LOW, 0.05f) == press);
    REQUIRE(hold(HIGH, 0.05f) == release);
    REQUIRE(hold(LOW, 0.05f) == press);
    REQUIRE(hold(HIGH, 0.05f) == release);

    // Held: the first repeat after 0.5 s, then every 0.2 s
    REQUIRE(hold(LOW, 0.45f) == press);
    REQUIRE(hold(LOW, 0.1f) == repeat);
    REQUIRE(hold(LOW, 0.2f) == repeat);
    REQUIRE(hold(LOW, 0.2f) == repeat);
    REQUIRE(hold(HIGH, 0.1f) == release);

    // Bouncing contacts in the 30 ms after a change send nothing more
    REQUIRE(hold(LOW, 0.005f) == press);
    REQUIRE(hold(HIGH, 0.005f).empty());
    REQUIRE(hold(LOW, 0.005f).empty());
    REQUIRE(hold(HIGH, 0.1f) == release);

    // No repeat
    key.repeat(0);
    REQUIRE(hold(LOW, 2.0f) == press);
    REQUIRE(hold(HIGH, 0.1f) == release);
}

TEST_CASE("A key and a button on one identifier are a button") {
    Messenger messenger;
    Input input(&messenger);
    PinKey key(PIN);
    TestDevice other;
    testPinState[PIN] = HIGH;
    events.clear();
    input.addDevice(&key);
    input.addDevice(&other);
    input.mapButton(0, &key);
    input.mapButton(0, &other);
    input.mapEvent(0, ClickType::click, EV_CLICK);
    messenger.addListener(EV_CLICK, new CallbackListener(record));
    other.down = true;
    for (int i = 0; i < 20; i++) input.update(0.005f);
    REQUIRE(events.empty());                // a button sends its click at the release
    other.down = false;
    for (int i = 0; i < 60; i++) input.update(0.005f);
    REQUIRE(events == std::vector<uint32_t>{ EV_CLICK });
}

TEST_CASE("Two devices mapped to one button") {
    Messenger messenger;
    Input input(&messenger);
    TestDevice a, b;
    input.addDevice(&a);
    input.addDevice(&b);
    input.mapButton(0, &a);
    input.mapButton(0, &b);
    b.down = true;
    for (int i = 0; i < 20; i++) input.update(0.005f);
    REQUIRE(input.button(0));
    b.down = false;
    for (int i = 0; i < 20; i++) input.update(0.005f);
    REQUIRE(!input.button(0));

    // After a device is removed, its output is no longer read
    input.removeDevice(&b);
    b.down = true;
    for (int i = 0; i < 20; i++) input.update(0.005f);
    REQUIRE(!input.button(0));
}

TEST_CASE("Analogue pin as an axis") {
    Messenger messenger;
    Input input(&messenger);
    PinJoystick stick(PIN_X, PIN_Y);
    // The stick rests a little off the middle of the range of 0 to 1023
    testAnalogState[PIN_X] = 530;
    testAnalogState[PIN_Y] = 500;
    input.addDevice(&stick);
    input.mapAxis(AXIS_X, &stick, 0);
    input.mapAxis(AXIS_Y, &stick, 1);
    stick.calibrateCentre();
    input.update(0.01f);
    REQUIRE(input.axis(AXIS_X) == 0);
    REQUIRE(input.axis(AXIS_Y) == 0);
    REQUIRE(input.axisRaw(AXIS_X) == 0);

    // Both ends reach the whole range, although the centre is not in the middle
    testAnalogState[PIN_X] = 1023;
    testAnalogState[PIN_Y] = 0;
    input.update(0.01f);
    REQUIRE(input.axis(AXIS_X) == Approx(1.0f));
    REQUIRE(input.axis(AXIS_Y) == Approx(-1.0f));
    REQUIRE(input.axisRaw(AXIS_X) == 32767);
    REQUIRE(input.axisRaw(AXIS_Y) == -32767);
    REQUIRE(stick.reading(1) == -32768);

    // Inside the dead zone the value is 0, and it rises from 0 at the edge of the zone
    testAnalogState[PIN_X] = 530 + 30;      // 6% of the travel of 493
    input.update(0.01f);
    REQUIRE(input.axis(AXIS_X) == 0);
    testAnalogState[PIN_X] = 530 + 271;     // 55% of the travel: half of what is outside the zone
    input.update(0.01f);
    REQUIRE(input.axis(AXIS_X) == Approx(0.5f).margin(0.01f));

    // The pins are read only once per interval
    testAnalogState[PIN_X] = 1023;
    input.update(0.001f);
    REQUIRE(input.axis(AXIS_X) == Approx(0.5f).margin(0.01f));
    input.update(0.005f);
    REQUIRE(input.axis(AXIS_X) == Approx(1.0f));
}

TEST_CASE("A device reverses the direction of its axis") {
    Messenger messenger;
    Input input(&messenger);
    PinJoystick stick(PIN_X, PIN_Y);
    testAnalogState[PIN_X] = 530;
    testAnalogState[PIN_Y] = 500;
    stick.invert(true, false);
    input.addDevice(&stick);
    input.mapAxis(AXIS_X, &stick, 0);
    input.mapAxis(AXIS_Y, &stick, 1);
    stick.calibrateCentre();
    input.update(0.01f);
    REQUIRE(input.axis(AXIS_X) == 0);

    // The highest voltage is now the negative end of x, and still the positive end of y
    testAnalogState[PIN_X] = 1023;
    testAnalogState[PIN_Y] = 1023;
    input.update(0.01f);
    REQUIRE(input.axis(AXIS_X) == Approx(-1.0f));
    REQUIRE(input.axis(AXIS_Y) == Approx(1.0f));
    REQUIRE(input.axisRaw(AXIS_X) == -32767);
    testAnalogState[PIN_X] = 0;
    input.update(0.01f);
    REQUIRE(input.axis(AXIS_X) == Approx(1.0f));
}

TEST_CASE("A direction pad gives two axes and five buttons") {
    Messenger messenger;
    Input input(&messenger);
    const uint8_t UP = 20, DOWN = 21, LEFT = 22, RIGHT = 23, CENTRE = 24;
    for (uint8_t pin = UP; pin <= CENTRE; pin++) testPinState[pin] = HIGH;
    PinDPad pad(UP, DOWN, LEFT, RIGHT, CENTRE);
    input.addDevice(&pad);
    input.mapAxis(AXIS_X, &pad, 0);
    input.mapAxis(AXIS_Y, &pad, 1);
    input.mapButton(0, &pad, PinDPad::centre);
    input.mapButton(1, &pad, PinDPad::up);
    input.mapButton(2, &pad, PinDPad::right);

    // Close the switches of the pins given (the pins read low), and update for 100 ms
    auto push = [&](std::vector<uint8_t> pins) {
        for (uint8_t pin = UP; pin <= CENTRE; pin++) testPinState[pin] = HIGH;
        for (uint8_t pin : pins) testPinState[pin] = LOW;
        for (int i = 0; i < 20; i++) input.update(0.005f);
    };
    push({});
    REQUIRE(input.axis(AXIS_X) == 0);
    REQUIRE(input.axis(AXIS_Y) == 0);
    REQUIRE(!input.button(0));

    push({ LEFT });
    REQUIRE(input.axis(AXIS_X) == Approx(-1.0f));
    REQUIRE(input.axis(AXIS_Y) == 0);
    push({ DOWN });
    REQUIRE(input.axis(AXIS_X) == 0);
    REQUIRE(input.axis(AXIS_Y) == Approx(1.0f));
    REQUIRE(!input.button(1));

    // A diagonal is reduced, so that the distance from rest stays 1
    push({ UP, RIGHT });
    REQUIRE(input.axis(AXIS_X) == Approx(0.7071f).margin(0.001f));
    REQUIRE(input.axis(AXIS_Y) == Approx(-0.7071f).margin(0.001f));
    REQUIRE(input.button(1));
    REQUIRE(input.button(2));
    pad.scaleDiagonals(false);
    push({ UP, RIGHT });
    REQUIRE(input.axis(AXIS_X) == Approx(1.0f));
    REQUIRE(input.axis(AXIS_Y) == Approx(-1.0f));

    // Opposite switches together give rest
    push({ LEFT, RIGHT });
    REQUIRE(input.axis(AXIS_X) == 0);

    // The centre switch does not move the axes
    push({ CENTRE });
    REQUIRE(input.button(0));
    REQUIRE(input.axis(AXIS_X) == 0);
    REQUIRE(input.axis(AXIS_Y) == 0);

    // Reversed: the axes and the direction buttons both change
    pad.invert(true, true);
    push({ UP, RIGHT });
    REQUIRE(input.axis(AXIS_X) == Approx(-1.0f));
    REQUIRE(input.axis(AXIS_Y) == Approx(1.0f));
    REQUIRE(!input.button(1));
    REQUIRE(!input.button(2));
}

TEST_CASE("The directions of a direction pad as keys") {
    Messenger messenger;
    Input input(&messenger);
    const uint8_t UP = 20, DOWN = 21, LEFT = 22, RIGHT = 23, CENTRE = 24;
    for (uint8_t pin = UP; pin <= CENTRE; pin++) testPinState[pin] = HIGH;
    PinDPad pad(UP, DOWN, LEFT, RIGHT, CENTRE);
    pad.keys(true);
    pad.repeat(0.2f, 0.5f);
    events.clear();
    input.addDevice(&pad);
    input.mapAxis(AXIS_X, &pad, 0);
    input.mapButton(0, &pad, PinDPad::centre);
    input.mapButton(1, &pad, PinDPad::left);
    input.mapEvent(0, ClickType::click, EV_CLICK);
    input.mapEvent(1, ClickType::click, EV_LEFT);
    input.mapEvent(1, ClickType::hold, EV_HOLD);
    for (uint32_t e = EV_DOWN; e <= EV_RELEASE; e++) messenger.addListener(e, new CallbackListener(record));

    // Hold one pin low (or none, with 255) for a time, in updates of 5 ms, and return the events sent
    auto hold = [&](uint8_t lowPin, float_t seconds) {
        for (uint8_t pin = UP; pin <= CENTRE; pin++) testPinState[pin] = (pin == lowPin) ? LOW : HIGH;
        int steps = (int)(seconds * 200 + 0.5f);
        for (int i = 0; i < steps; i++) input.update(0.005f);
        std::vector<uint32_t> sent = events;
        events.clear();
        return sent;
    };
    REQUIRE(hold(255, 0.1f).empty());
    // A direction: the click comes with the push and repeats, and there is no hold
    REQUIRE(hold(LEFT, 0.005f) == std::vector<uint32_t>{ EV_LEFT });
    REQUIRE(hold(LEFT, 0.44f).empty());
    REQUIRE(hold(LEFT, 0.1f) == std::vector<uint32_t>{ EV_LEFT });
    REQUIRE(hold(LEFT, 0.4f) == std::vector<uint32_t>{ EV_LEFT, EV_LEFT });
    // The axis does not follow the repeats: it stays at its end while the direction is held
    REQUIRE(input.axis(AXIS_X) == Approx(-1.0f));
    REQUIRE(hold(255, 0.1f).empty());

    // The centre switch is a normal button: its click is sent after the release
    REQUIRE(hold(CENTRE, 0.1f).empty());
    REQUIRE(hold(255, 0.4f) == std::vector<uint32_t>{ EV_CLICK });

    // Without keys, a direction is a normal button again
    pad.keys(false);
    input.mapButton(2, &pad, PinDPad::right);
    input.mapEvent(2, ClickType::click, EV_RIGHT);
    REQUIRE(hold(RIGHT, 0.1f).empty());
    REQUIRE(hold(255, 0.4f) == std::vector<uint32_t>{ EV_RIGHT });
}

TEST_CASE("A device maps its standard events") {
    Messenger messenger;
    Input input(&messenger);
    const uint8_t UP = 20, DOWN = 21, LEFT = 22, RIGHT = 23, CENTRE = 24;
    for (uint8_t pin = UP; pin <= CENTRE; pin++) testPinState[pin] = HIGH;
    testPinState[PIN] = HIGH;
    PinDPad pad(UP, DOWN, LEFT, RIGHT, CENTRE);
    PinButton button(PIN);
    TestDevice other;
    events.clear();
    // A device that is added without its standard events takes no identifiers
    input.addDevice(&pad, false);
    input.addDevice(&other);
    REQUIRE(!pad.keys());
    // The sketch's own identifiers, numbered from 0, are not taken
    input.mapButton(0, &other);
    REQUIRE(input.unusedButton() == 255 - 1);
    REQUIRE(pad.mapStandardEvents(&input));
    REQUIRE(pad.keys());
    REQUIRE(input.unusedButton() == 255 - 6);
    // By default, addDevice maps the standard events
    input.addDevice(&button);
    REQUIRE(input.unusedButton() == 255 - 7);
    // A device without a standard mapping
    REQUIRE(!other.mapStandardEvents(&input));

    const uint32_t all[] = { Event::input_up, Event::input_down, Event::input_left, Event::input_right,
        Event::input_action, Event::input_next, Event::input_previous };
    for (uint32_t e : all) messenger.addListener(e, new CallbackListener(record));

    // Hold one pin low (or none, with 255) for a time, in updates of 5 ms, and return the events sent
    auto hold = [&](uint8_t lowPin, float_t seconds) {
        for (uint8_t pin = UP; pin <= CENTRE; pin++) testPinState[pin] = (pin == lowPin) ? LOW : HIGH;
        testPinState[PIN] = (lowPin == PIN) ? LOW : HIGH;
        int steps = (int)(seconds * 200 + 0.5f);
        for (int i = 0; i < steps; i++) input.update(0.005f);
        std::vector<uint32_t> sent = events;
        events.clear();
        return sent;
    };
    hold(255, 0.1f);
    REQUIRE(hold(UP, 0.005f) == std::vector<uint32_t>{ Event::input_up });
    hold(255, 0.1f);
    REQUIRE(hold(DOWN, 0.005f) == std::vector<uint32_t>{ Event::input_down });
    hold(255, 0.1f);
    REQUIRE(hold(LEFT, 0.005f) == std::vector<uint32_t>{ Event::input_left });
    hold(255, 0.1f);
    REQUIRE(hold(RIGHT, 0.005f) == std::vector<uint32_t>{ Event::input_right });
    hold(255, 0.1f);
    hold(CENTRE, 0.1f);
    REQUIRE(hold(255, 0.4f) == std::vector<uint32_t>{ Event::input_action });
    // One button: click is next, hold is previous
    hold(PIN, 0.1f);
    REQUIRE(hold(255, 0.4f) == std::vector<uint32_t>{ Event::input_next });
    REQUIRE(hold(PIN, 1.0f) == std::vector<uint32_t>{ Event::input_previous });
    hold(255, 0.4f);
    events.clear();

    // Not enough identifiers left
    for (uint8_t i = 1; i < 255; i++) input.mapButton(i, &other);
    REQUIRE(input.unusedButton() == 255);
    PinKey key(PIN);
    REQUIRE(!key.mapStandardEvents(&input));
}

TEST_CASE("A joystick maps its standard events") {
    Messenger messenger;
    Input input(&messenger);
    const uint8_t PIN_X = 30, PIN_Y = 31, PIN_SW = 32;
    testAnalogState[PIN_X] = 512;
    testAnalogState[PIN_Y] = 512;
    testPinState[PIN_SW] = HIGH;
    PinJoystick stick(PIN_X, PIN_Y, PIN_SW, 0);
    events.clear();
    input.addDevice(&stick);
    REQUIRE(input.unusedAxis() == 255 - 3);
    REQUIRE(input.unusedButton() == 255 - 2);
    const uint32_t all[] = { Event::input_up, Event::input_down, Event::input_left, Event::input_right, Event::input_action };
    for (uint32_t e : all) messenger.addListener(e, new CallbackListener(record));

    auto run = [&](float_t seconds) {
        int steps = (int)(seconds * 200 + 0.5f);
        for (int i = 0; i < steps; i++) input.update(0.005f);
        std::vector<uint32_t> sent = events;
        events.clear();
        return sent;
    };
    REQUIRE(run(0.1f).empty());
    testAnalogState[PIN_X] = 0;
    REQUIRE(run(0.1f) == std::vector<uint32_t>{ Event::input_left });
    REQUIRE(run(0.45f) == std::vector<uint32_t>{ Event::input_left });   // the first repeat, 0.5 s after the event
    testAnalogState[PIN_X] = 512;
    testAnalogState[PIN_Y] = 1023;
    REQUIRE(run(0.1f) == std::vector<uint32_t>{ Event::input_down });
    testAnalogState[PIN_Y] = 512;
    run(0.1f);
    testPinState[PIN_SW] = LOW;
    run(0.1f);
    testPinState[PIN_SW] = HIGH;
    REQUIRE(run(0.4f) == std::vector<uint32_t>{ Event::input_action });

    // The repeat can be changed after the mapping
    stick.repeat(0.1f);
    testAnalogState[PIN_Y] = 0;
    REQUIRE(run(0.35f) == std::vector<uint32_t>{ Event::input_up, Event::input_up, Event::input_up, Event::input_up });
    testAnalogState[PIN_Y] = 512;
}

TEST_CASE("Events of an axis") {
    Messenger messenger;
    Input input(&messenger);
    TestDevice device;
    events.clear();
    input.addDevice(&device);
    input.mapAxis(AXIS_X, &device);
    input.mapAxisEvent(AXIS_X, MoveType::move_negative, EV_LEFT);
    input.mapAxisEvent(AXIS_X, MoveType::move_positive, EV_RIGHT);
    input.mapAxisEvent(AXIS_X, MoveType::move, EV_MOVE);
    input.mapAxisEvent(AXIS_X, MoveType::release, EV_RELEASE);
    for (uint32_t e = EV_LEFT; e <= EV_RELEASE; e++) messenger.addListener(e, new CallbackListener(record));

    auto set = [&](int16_t value) {
        device.axisValue = value;
        input.update(0.005f);
        std::vector<uint32_t> sent = events;
        std::sort(sent.begin(), sent.end());
        events.clear();
        return sent;
    };
    REQUIRE(set(0).empty());
    REQUIRE(set(10000).empty());                                        // below the threshold of 0.5
    REQUIRE(set(30000) == std::vector<uint32_t>{ EV_RIGHT, EV_MOVE });  // past it: sent once
    REQUIRE(set(32000).empty());
    REQUIRE(set(17000).empty());                                        // not yet back to 0.4
    REQUIRE(set(0) == std::vector<uint32_t>{ EV_RELEASE });
    REQUIRE(set(-30000) == std::vector<uint32_t>{ EV_LEFT, EV_MOVE });
    REQUIRE(set(30000) == std::vector<uint32_t>{ EV_RIGHT });           // straight across: no release
}

TEST_CASE("Repeat of the events of an axis") {
    Messenger messenger;
    Input input(&messenger);
    TestDevice device;
    events.clear();
    input.addDevice(&device);
    input.mapAxis(AXIS_X, &device);
    // Each call gives a repeat: the last one is used for every event of the axis
    input.mapAxisEvent(AXIS_X, MoveType::move_negative, EV_LEFT, 0.5f, 1.0f);
    input.mapAxisEvent(AXIS_X, MoveType::move_positive, EV_RIGHT, 0.5f, 0.2f, 0.5f);
    input.mapAxisEvent(AXIS_X, MoveType::release, EV_RELEASE);
    for (uint32_t e = EV_LEFT; e <= EV_RELEASE; e++) messenger.addListener(e, new CallbackListener(record));

    // Hold the axis at a value for a time, in updates of 10 ms, and return the events sent
    auto hold = [&](int16_t value, float_t seconds) {
        device.axisValue = value;
        int steps = (int)(seconds * 100 + 0.5f);
        for (int i = 0; i < steps; i++) input.update(0.01f);
        std::vector<uint32_t> sent = events;
        events.clear();
        return sent;
    };
    REQUIRE(hold(0, 0.1f).empty());
    REQUIRE(hold(30000, 0.45f) == std::vector<uint32_t>{ EV_RIGHT });           // the event, no repeat yet
    REQUIRE(hold(30000, 0.1f) == std::vector<uint32_t>{ EV_RIGHT });            // first repeat at 0.5 s
    REQUIRE(hold(30000, 0.4f) == std::vector<uint32_t>{ EV_RIGHT, EV_RIGHT });  // then every 0.2 s: at 0.7 and 0.9
    REQUIRE(hold(0, 1.0f) == std::vector<uint32_t>{ EV_RELEASE });              // the release is not repeated
    REQUIRE(hold(-30000, 0.55f) == std::vector<uint32_t>{ EV_LEFT, EV_LEFT });  // the same repeat for the other event
    hold(0, 0.1f);

    // A first period that is not given is the same as the period
    input.axisEventRepeat(AXIS_X, 0.3f);
    REQUIRE(hold(30000, 0.65f) == std::vector<uint32_t>{ EV_RIGHT, EV_RIGHT, EV_RIGHT });
    hold(0, 0.1f);

    // No events while Input is not active, and no repeat when it is turned off
    input.active(false);
    REQUIRE(hold(30000, 1.0f).empty());
    input.active(true);
    hold(0, 0.1f);
    input.axisEventRepeat(AXIS_X, 0);
    REQUIRE(hold(30000, 2.0f) == std::vector<uint32_t>{ EV_RIGHT });
}

TEST_CASE("Two devices mapped to one axis") {
    Messenger messenger;
    Input input(&messenger);
    TestDevice stick, pad;
    input.addDevice(&stick);
    input.addDevice(&pad);
    input.mapAxis(AXIS_X, &stick);
    input.mapAxis(AXIS_X, &pad);
    stick.axisValue = 8000;
    pad.axisValue = -32768;
    input.update(0.005f);
    REQUIRE(input.axis(AXIS_X) == Approx(-1.0f));
    pad.axisValue = 0;
    input.update(0.005f);
    REQUIRE(input.axis(AXIS_X) > 0);
}

TEST_CASE("Sensitivity of an axis") {
    AxisCalibration c;
    c.deadZone = 0;
    // A straight line
    REQUIRE(c.apply(16384) == Approx(16384).margin(2));
    // Rest and both ends are the same at every setting
    for (float_t s = -1; s <= 1; s += 0.5f) {
        c.sensitivity = s;
        REQUIRE(c.apply(0) == 0);
        REQUIRE(c.apply(32767) == 32767);
        REQUIRE(c.apply(-32768) == -32767);
    }
    // More sensitive: above the line. Less sensitive: below it, by the mirror image
    c.sensitivity = 1;
    REQUIRE(c.apply(8192) == Approx(0.625f * 32767).margin(8));
    REQUIRE(c.apply(-8192) == Approx(-0.625f * 32767).margin(8));
    c.sensitivity = -1;
    REQUIRE(c.apply(24575) == Approx(0.375f * 32767).margin(8));
    c.sensitivity = 0.5f;
    REQUIRE(c.apply(16384) > 16384);
    c.sensitivity = -0.5f;
    REQUIRE(c.apply(16384) < 16384);

    // The value never falls as the control moves further
    for (float_t s = -1; s <= 1; s += 0.25f) {
        c.sensitivity = s;
        int16_t last = -32767;
        for (int32_t r = -32768; r <= 32767; r += 257) {
            int16_t v = c.apply((int16_t)r);
            REQUIRE(v >= last);
            last = v;
        }
    }

    // The dead zone comes before the curve, so noise at rest is not amplified
    c.deadZone = 0.1f;
    c.sensitivity = 1;
    REQUIRE(c.apply(3000) == 0);
    REQUIRE(c.apply(-3000) == 0);

    // A joystick: one value for both axes, or one per axis
    Messenger messenger;
    Input input(&messenger);
    PinJoystick stick(PIN_X, PIN_Y);
    testAnalogState[PIN_X] = 512;
    testAnalogState[PIN_Y] = 512;
    input.addDevice(&stick);
    input.mapAxis(AXIS_X, &stick, 0);
    input.mapAxis(AXIS_Y, &stick, 1);
    stick.calibrateCentre();
    stick.deadZone(0);
    testAnalogState[PIN_X] = 768;
    testAnalogState[PIN_Y] = 768;
    stick.sensitivity(1);
    input.update(0.01f);
    REQUIRE(input.axis(AXIS_X) == Approx(0.833f).margin(0.01f));
    REQUIRE(input.axis(AXIS_Y) == Approx(0.833f).margin(0.01f));
    stick.sensitivity(0, -1);
    REQUIRE(input.axis(AXIS_X) == Approx(0.833f).margin(0.01f));    // not read again yet
    input.update(0.01f);
    REQUIRE(input.axis(AXIS_X) == Approx(0.5f).margin(0.01f));
    REQUIRE(input.axis(AXIS_Y) == Approx(0.167f).margin(0.01f));
}

TEST_CASE("Two sticks with different rest positions on one axis") {
    Messenger messenger;
    Input input(&messenger);
    PinAxis first(PIN_X);
    PinAxis second(PIN_Y);
    testAnalogState[PIN_X] = 560;
    testAnalogState[PIN_Y] = 450;
    input.addDevice(&first);
    input.addDevice(&second);
    input.mapAxis(AXIS_X, &first);
    input.mapAxis(AXIS_X, &second);
    first.calibrateCentre();
    second.calibrateCentre();
    input.update(0.01f);
    REQUIRE(input.axisRaw(AXIS_X) == 0);

    // A limited travel: the second stick reaches only 100 to 900
    second.range(-26363, second.reading(), 24887);
    testAnalogState[PIN_Y] = 900;
    input.update(0.01f);
    REQUIRE(input.axis(AXIS_X) == Approx(1.0f).margin(0.01f));
    testAnalogState[PIN_Y] = 450;
    testAnalogState[PIN_X] = 0;
    input.update(0.01f);
    REQUIRE(input.axis(AXIS_X) == Approx(-1.0f));
}

TEST_CASE("Motion is added up until it is cleared") {
    Messenger messenger;
    Input input(&messenger);
    TestDevice ball;
    input.addDevice(&ball);
    // The two outputs of the device are two motion inputs
    input.mapMotion(1, &ball, 0);
    input.mapMotion(4, &ball, 1);
    REQUIRE(input.motion(1) == 0);

    ball.dx = 3;
    ball.dy = -2;
    input.update(0.005f);
    ball.dx = 4;
    input.update(0.005f);
    input.update(0.005f);

    // Reading without clearing keeps the movement
    REQUIRE(input.motion(1, false) == 7);
    REQUIRE(input.motion(4, false) == -2);
    REQUIRE(input.motion(1) == 7);
    REQUIRE(input.motion(1) == 0);
    // Each motion input is cleared separately
    REQUIRE(input.motion(4) == -2);
    REQUIRE(input.motion(4) == 0);

    ball.dy = 5;
    input.update(0.005f);
    input.clearMotion(4);
    REQUIRE(input.motion(4) == 0);

    // One output mapped to two identifiers: both receive the movement, and each is cleared separately
    input.mapMotion(2, &ball);
    input.mapMotion(3, &ball);
    ball.dx = 7;
    input.update(0.005f);
    input.update(0.005f);   // an update without movement adds nothing
    REQUIRE(input.motion(2, false) == 7);
    REQUIRE(input.motion(3) == 7);
    REQUIRE(input.motion(2) == 7);
    REQUIRE(input.motion(3) == 0);
    input.unmapMotion(2);
    input.unmapMotion(3);

    // Two outputs mapped to one identifier: their movements are added
    input.mapMotion(5, &ball, 0);
    input.mapMotion(5, &ball, 1);
    ball.dx = 7;
    ball.dy = -2;
    input.update(0.005f);
    REQUIRE(input.motion(5) == 5);
    input.unmapMotion(5);

    // An identifier that was not mapped gives nothing, and 255 cannot be mapped
    REQUIRE(input.motion(200) == 0);
    REQUIRE(!input.mapMotion(255, &ball));
    REQUIRE(!input.mapButton(255, &ball));
    REQUIRE(!input.mapAxis(255, &ball));

    // Any other number is an identifier, without a limit on how many are used
    input.unmapAll();
    TestDevice others;
    REQUIRE(input.unusedMotion() == 254);
    for (uint8_t id = 0; id < 255; id++) REQUIRE(input.mapMotion(id, (id == 200) ? &ball : &others));
    REQUIRE(input.unusedMotion() == 255);
    ball.dx = 3;
    input.update(0.005f);
    REQUIRE(input.motion(200) == 3);
    REQUIRE(input.motion(199) == 0);
    input.unmapAll();
    REQUIRE(input.unusedMotion() == 254);
    ball.dx = 3;
    input.update(0.005f);
    REQUIRE(input.motion(200) == 0);
}

namespace {
    // Counts the events that the motion tests receive
    int motionNext = 0;
    int motionPrevious = 0;
    int motionAny = 0;
    bool onMotionNext(uint32_t, void*) { motionNext++; return true; }
    bool onMotionPrevious(uint32_t, void*) { motionPrevious++; return true; }
    bool onMotionAny(uint32_t, void*) { motionAny++; return true; }
}

TEST_CASE("A motion input sends an event for every count of a rotary encoder") {
    enum { DIAL = 0, EV_NEXT = 300, EV_PREVIOUS, EV_ANY };
    Messenger messenger;
    Input input(&messenger);
    TestDevice dial;
    input.addDevice(&dial);
    input.mapMotion(DIAL, &dial);
    REQUIRE(input.mapMotionEvent(DIAL, MoveType::move_positive, EV_NEXT));
    REQUIRE(input.mapMotionEvent(DIAL, MoveType::move_negative, EV_PREVIOUS));
    REQUIRE(input.mapMotionEvent(DIAL, MoveType::move, EV_ANY));
    messenger.addListener(EV_NEXT, new CallbackListener(onMotionNext));
    messenger.addListener(EV_PREVIOUS, new CallbackListener(onMotionPrevious));
    messenger.addListener(EV_ANY, new CallbackListener(onMotionAny));
    motionNext = motionPrevious = motionAny = 0;

    // No movement, no events
    input.update(0.005f);
    REQUIRE(motionNext + motionPrevious + motionAny == 0);

    // One detent
    dial.dx = 1;
    input.update(0.005f);
    REQUIRE(motionNext == 1);
    REQUIRE(motionPrevious == 0);
    REQUIRE(motionAny == 1);
    // The device reports nothing new, so nothing is sent again
    input.update(0.005f);
    REQUIRE(motionNext == 1);

    // Three detents in one update send three events
    dial.dx = 3;
    input.update(0.005f);
    REQUIRE(motionNext == 4);
    REQUIRE(motionAny == 4);

    // The other direction
    dial.dx = -2;
    input.update(0.005f);
    REQUIRE(motionNext == 4);
    REQUIRE(motionPrevious == 2);
    REQUIRE(motionAny == 6);

    // Reading or clearing the movement does not change the events
    REQUIRE(input.motion(DIAL) == 2);
    dial.dx = 1;
    input.update(0.005f);
    input.clearMotion(DIAL);
    REQUIRE(motionNext == 5);

    // Movement while not active sends nothing, also not later
    input.active(false);
    dial.dx = 4;
    input.update(0.005f);
    input.active(true);
    input.update(0.005f);
    REQUIRE(motionNext == 5);
    REQUIRE(motionAny == 7);
    REQUIRE(input.motion(DIAL) == 4);   // the movement itself is still counted

    // Mappings are removed by move type, or all at once
    input.unmapMotionEvent(DIAL, MoveType::move_positive);
    dial.dx = 1;
    input.update(0.005f);
    REQUIRE(motionNext == 5);
    REQUIRE(motionAny == 8);
    input.unmapMotionEvent(DIAL);
    dial.dx = -1;
    input.update(0.005f);
    REQUIRE(motionPrevious == 2);
    REQUIRE(motionAny == 8);

    // The mapping of the device output stays after its events are removed, and the other way round
    REQUIRE(input.motion(DIAL) == 0);
    dial.dx = 2;
    input.update(0.005f);
    REQUIRE(input.motion(DIAL) == 2);

    // Not valid: the identifier 255, and the move types none and release
    REQUIRE(!input.mapMotionEvent(255, MoveType::move, EV_ANY));
    REQUIRE(!input.mapMotionEvent(DIAL, MoveType::none, EV_ANY));
    REQUIRE(!input.mapMotionEvent(DIAL, MoveType::release, EV_ANY));
}

TEST_CASE("A motion input sends an event per number of counts") {
    enum { BALL_Y = 7, EV_DOWN = 310, EV_UP, EV_ANY };
    Messenger messenger;
    Input input(&messenger);
    TestDevice ball;
    input.addDevice(&ball);
    input.mapMotion(BALL_Y, &ball, 1);
    input.mapMotionEvent(BALL_Y, MoveType::move_positive, EV_DOWN, 10);
    input.mapMotionEvent(BALL_Y, MoveType::move_negative, EV_UP, 10);
    input.mapMotionEvent(BALL_Y, MoveType::move, EV_ANY, 10);
    messenger.addListener(EV_DOWN, new CallbackListener(onMotionNext));
    messenger.addListener(EV_UP, new CallbackListener(onMotionPrevious));
    messenger.addListener(EV_ANY, new CallbackListener(onMotionAny));
    motionNext = motionPrevious = motionAny = 0;

    // Less than the number of counts is kept for the next update
    ball.dy = 6;
    input.update(0.005f);
    REQUIRE(motionNext == 0);
    ball.dy = 6;
    input.update(0.005f);
    REQUIRE(motionNext == 1);   // 12 counts: one event, 2 are kept
    REQUIRE(motionAny == 1);

    // A large movement sends several events
    ball.dy = 29;
    input.update(0.005f);
    REQUIRE(motionNext == 4);   // 2 + 29 = 31: three events, 1 is kept
    REQUIRE(motionAny == 4);

    // Movement the other way first takes away what was kept
    ball.dy = -5;
    input.update(0.005f);       // positive: 1 - 5, kept at 0. negative: 5. either: 1 - 5 = -4
    REQUIRE(motionPrevious == 0);
    ball.dy = -5;
    input.update(0.005f);       // negative: 10, one event. either: -9
    REQUIRE(motionPrevious == 1);
    REQUIRE(motionAny == 4);
    ball.dy = -1;
    input.update(0.005f);       // either: -10, one event
    REQUIRE(motionAny == 5);
    REQUIRE(motionNext == 4);

    // After movement the other way, the full number of counts is needed again
    ball.dy = 9;
    input.update(0.005f);
    REQUIRE(motionNext == 4);
    ball.dy = 1;
    input.update(0.005f);
    REQUIRE(motionNext == 5);

    // The x output of the device is not mapped, so it sends nothing
    ball.dx = 100;
    input.update(0.005f);
    REQUIRE(motionNext == 5);

    // Less than 1 count per event is taken as 1
    input.unmapMotionEvent(BALL_Y);
    input.mapMotionEvent(BALL_Y, MoveType::move_positive, EV_DOWN, 0);
    ball.dy = 2;
    input.update(0.005f);
    REQUIRE(motionNext == 7);
}

namespace {
    // A matrix of switches without diodes: rows on pins 30 to 32, columns on pins 40 to 42
    const uint8_t MATRIX_ROWS[3] = { 30, 31, 32 };
    const uint8_t MATRIX_COLUMNS[3] = { 40, 41, 42 };
    bool matrixClosed[3][3];

    // A column pin reads low if closed switches connect it to a row pin that is driven low.
    // The connection can pass through several switches, as it does in a matrix without diodes
    int matrixRead(int pin) {
        bool rowLow[3], columnLow[3] = { false, false, false };
        for (int r = 0; r < 3; r++) rowLow[r] = (testPinMode[MATRIX_ROWS[r]] == OUTPUT) && (testPinWrite[MATRIX_ROWS[r]] == LOW);
        for (int pass = 0; pass < 6; pass++) {
            for (int r = 0; r < 3; r++) {
                for (int c = 0; c < 3; c++) {
                    if (!matrixClosed[r][c]) continue;
                    if (rowLow[r]) columnLow[c] = true;
                    if (columnLow[c]) rowLow[r] = true;
                }
            }
        }
        for (int c = 0; c < 3; c++) {
            if (pin == MATRIX_COLUMNS[c]) return columnLow[c] ? LOW : HIGH;
        }
        return HIGH;
    }

    struct MatrixFixture {
        Messenger messenger;
        Input input;
        PinMatrix matrix;
        MatrixFixture() : input(&messenger), matrix(MATRIX_ROWS, 3, MATRIX_COLUMNS, 3) {
            for (auto& row : matrixClosed) for (bool& closed : row) closed = false;
            testDigitalReadHook = matrixRead;
            input.addDevice(&matrix);
            for (uint8_t i = 0; i < 9; i++) input.mapButton(i, &matrix, i);
        }
        ~MatrixFixture() { testDigitalReadHook = 0; }
        // Update for 100 ms
        void run() {
            for (int i = 0; i < 20; i++) input.update(0.005f);
        }
        // The buttons that are down, as a bit per output
        uint16_t down() {
            uint16_t bits = 0;
            for (uint8_t i = 0; i < 9; i++) bits |= input.button(i) ? (1 << i) : 0;
            return bits;
        }
    };
}

TEST_CASE("A matrix of switches gives one button per switch") {
    MatrixFixture f;
    REQUIRE(f.matrix.rows() == 3);
    REQUIRE(f.matrix.columns() == 3);
    REQUIRE(f.matrix.output(1, 2) == 5);
    // The matrix has no standard events, so it took no identifiers
    REQUIRE(f.input.unusedButton() == 254);
    // The rows are not driven between scans
    for (uint8_t pin : MATRIX_ROWS) REQUIRE(testPinMode[pin] == INPUT);
    for (uint8_t pin : MATRIX_COLUMNS) REQUIRE(testPinMode[pin] == INPUT_PULLUP);

    f.run();
    REQUIRE(f.down() == 0);

    // Each switch alone
    for (uint8_t r = 0; r < 3; r++) {
        for (uint8_t c = 0; c < 3; c++) {
            matrixClosed[r][c] = true;
            f.run();
            REQUIRE(f.down() == (1 << f.matrix.output(r, c)));
            matrixClosed[r][c] = false;
            f.run();
            REQUIRE(f.down() == 0);
        }
    }
    for (uint8_t pin : MATRIX_ROWS) REQUIRE(testPinMode[pin] == INPUT);

    // Two switches at once, in one row, in one column and in neither
    matrixClosed[0][0] = true;
    matrixClosed[0][2] = true;
    f.run();
    REQUIRE(f.down() == ((1 << 0) | (1 << 2)));
    matrixClosed[0][2] = false;
    matrixClosed[2][0] = true;
    f.run();
    REQUIRE(f.down() == ((1 << 0) | (1 << 6)));
    matrixClosed[2][0] = false;
    matrixClosed[1][1] = true;
    f.run();
    REQUIRE(f.down() == ((1 << 0) | (1 << 4)));

    // An output that does not exist
    REQUIRE(!f.matrix.button(9));
}

TEST_CASE("Three switches at the corners of a rectangle of a matrix") {
    MatrixFixture f;
    // Two corners, then the third: all four read as closed, so the device keeps what it had
    matrixClosed[0][0] = true;
    matrixClosed[0][1] = true;
    f.run();
    REQUIRE(f.down() == ((1 << 0) | (1 << 1)));
    matrixClosed[1][0] = true;
    f.run();
    REQUIRE(f.down() == ((1 << 0) | (1 << 1)));
    // A switch outside the rectangle is still read
    matrixClosed[2][2] = true;
    f.run();
    REQUIRE(f.down() == ((1 << 0) | (1 << 1) | (1 << 8)));
    matrixClosed[2][2] = false;
    // One of the first two opens: the three that are left are no rectangle, and the third is read
    matrixClosed[0][1] = false;
    f.run();
    REQUIRE(f.down() == ((1 << 0) | (1 << 3)));

    // With diodes(true) the device does not look for rectangles. (The simulated
    // matrix has no diodes, so it reads the fourth corner as closed.)
    f.matrix.diodes(true);
    matrixClosed[0][1] = true;
    f.run();
    REQUIRE(f.down() == ((1 << 0) | (1 << 1) | (1 << 3) | (1 << 4)));
}

TEST_CASE("The buttons of a matrix as keys") {
    MatrixFixture f;
    events.clear();
    f.matrix.keys(true);
    f.matrix.repeat(0.2f, 0.5f);
    // keys() changes what the outputs are, so map again
    f.input.unmapAll();
    f.input.mapButton(0, &f.matrix, f.matrix.output(1, 2));
    f.input.mapEvent(0, ClickType::down, EV_DOWN);
    f.input.mapEvent(0, ClickType::click, EV_CLICK);
    f.input.mapEvent(0, ClickType::up, EV_UP);
    for (uint32_t e = EV_DOWN; e <= EV_CLICK; e++) f.messenger.addListener(e, new CallbackListener(record));

    // Down and click when the switch closes
    matrixClosed[1][2] = true;
    f.input.update(0.005f);
    REQUIRE(events == std::vector<uint32_t>{ EV_DOWN, EV_CLICK });
    // Held for one second: the first repeat after 0.5 s, then one every 0.2 s
    for (int i = 0; i < 200; i++) f.input.update(0.005f);
    REQUIRE(events == std::vector<uint32_t>{ EV_DOWN, EV_CLICK, EV_UP, EV_DOWN, EV_CLICK, EV_UP, EV_DOWN, EV_CLICK, EV_UP, EV_DOWN, EV_CLICK });
    events.clear();
    matrixClosed[1][2] = false;
    f.run();
    REQUIRE(events == std::vector<uint32_t>{ EV_UP });
}

namespace {
    enum { ENC_A = 30, ENC_B = 31, ENC_SW = 32 };

    // Set the two signals of an encoder (bit 0: A is high, bit 1: B is high) and run the interrupt, if one is attached
    void encoderState(int state, int pinA = ENC_A, int pinB = ENC_B) {
        testPinState[pinA] = (state & 1) ? HIGH : LOW;
        testPinState[pinB] = (state & 2) ? HIGH : LOW;
        if (testInterruptFunction[pinA]) testInterruptFunction[pinA]();
    }

    // Turn an encoder with 4 changes per detent by one detent, from rest (both signals high) to rest
    void encoderDetent(bool clockwise, int pinA = ENC_A, int pinB = ENC_B) {
        static const int cw[4] = { 2, 0, 1, 3 };
        static const int ccw[4] = { 1, 0, 2, 3 };
        for (int i = 0; i < 4; i++) encoderState(clockwise ? cw[i] : ccw[i], pinA, pinB);
    }
}

TEST_CASE("PinEncoder counts detents in an interrupt") {
    Messenger messenger;
    Input input(&messenger);
    testPinState[ENC_A] = testPinState[ENC_B] = testPinState[ENC_SW] = HIGH;
    PinEncoder* encoder = new PinEncoder(ENC_A, ENC_B, ENC_SW);
    input.addDevice(encoder, false);
    input.mapMotion(0, encoder);
    input.mapButton(0, encoder);
    REQUIRE(testPinMode[ENC_A] == INPUT_PULLUP);
    REQUIRE(testPinMode[ENC_SW] == INPUT_PULLUP);
    REQUIRE(!encoder->polled());
    REQUIRE(testInterruptFunction[ENC_A] != nullptr);
    REQUIRE(testInterruptFunction[ENC_A] == testInterruptFunction[ENC_B]);

    // Several detents between two updates are all counted
    for (int i = 0; i < 3; i++) encoderDetent(true);
    input.update(0.005f);
    REQUIRE(input.motion(0) == 3);
    // Nothing new at the next update
    input.update(0.005f);
    REQUIRE(input.motion(0) == 0);

    encoderDetent(false);
    encoderDetent(false);
    input.update(0.005f);
    REQUIRE(input.motion(0) == -2);

    // Part of a detent is not counted until the detent is reached
    encoderState(2);
    encoderState(0);
    input.update(0.005f);
    REQUIRE(input.motion(0) == 0);
    encoderState(1);
    encoderState(3);
    input.update(0.005f);
    REQUIRE(input.motion(0) == 1);

    // Leaving the detent and returning to it is not a count, nor is a bouncing contact
    encoderState(2);
    encoderState(3);
    encoderState(2);
    encoderState(0);
    encoderState(2);
    encoderState(3);
    input.update(0.005f);
    REQUIRE(input.motion(0) == 0);

    // Bounces during a turn do not change the count
    encoderState(2);
    encoderState(3);
    encoderState(2);
    encoderState(0);
    encoderState(2);
    encoderState(0);
    encoderState(1);
    encoderState(0);
    encoderState(1);
    encoderState(3);
    encoderState(1);
    encoderState(3);
    input.update(0.005f);
    REQUIRE(input.motion(0) == 1);

    // One change that was not seen (both signals then change at once) does not lose the detent
    encoderState(2);
    encoderState(1);
    encoderState(3);
    input.update(0.005f);
    REQUIRE(input.motion(0) == 1);

    // The other direction of count
    encoder->invert(true);
    encoderDetent(true);
    input.update(0.005f);
    REQUIRE(input.motion(0) == -1);
    encoder->invert(false);

    // The switch is a button, down while the pin is low
    REQUIRE(!encoder->button(0));
    testPinState[ENC_SW] = LOW;
    REQUIRE(encoder->button(0));
    REQUIRE(!encoder->button(1));
    testPinState[ENC_SW] = HIGH;

    // Deleting the encoder releases its interrupts
    input.removeDevice(encoder);
    delete encoder;
    REQUIRE(testInterruptFunction[ENC_A] == nullptr);
    REQUIRE(testInterruptFunction[ENC_B] == nullptr);
}

TEST_CASE("PinEncoder with 2 changes or 1 change per detent") {
    testPinState[ENC_A] = testPinState[ENC_B] = HIGH;
    PinEncoder encoder(ENC_A, ENC_B);
    encoder.stepsPerDetent(2);
    REQUIRE(encoder.stepsPerDetent() == 2);
    encoder.begin();

    // Detents where both signals are high and where both are low
    encoderState(2);
    encoder.update(0.005f);
    REQUIRE(encoder.motion(0) == 0);
    encoderState(0);
    encoder.update(0.005f);
    REQUIRE(encoder.motion(0) == 1);
    encoderState(1);
    encoderState(3);
    encoderState(1);
    encoderState(0);
    encoder.update(0.005f);
    REQUIRE(encoder.motion(0) == 0);    // one detent on and one back
    encoderState(2);
    encoderState(3);
    encoder.update(0.005f);
    REQUIRE(encoder.motion(0) == -1);

    // Every change counts
    encoder.stepsPerDetent(1);
    encoderState(2);
    encoderState(0);
    encoderState(1);
    encoder.update(0.005f);
    REQUIRE(encoder.motion(0) == 3);
    encoderState(0);
    encoder.update(0.005f);
    REQUIRE(encoder.motion(0) == -1);
    encoderState(3);    // both signals changed: no direction

    // Other values are taken as 4, and an encoder without a switch has no button
    encoder.stepsPerDetent(3);
    REQUIRE(encoder.stepsPerDetent() == 4);
    REQUIRE(!encoder.button(0));
}

TEST_CASE("PinEncoder without an interrupt is read in update") {
    // The stand-in has no interrupts for pins from 60
    testPinState[60] = testPinState[61] = HIGH;
    PinEncoder noInterrupt(60, 61);
    noInterrupt.begin();
    REQUIRE(noInterrupt.polled());
    static const int cw[4] = { 2, 0, 1, 3 };
    for (int i = 0; i < 4; i++) {
        encoderState(cw[i], 60, 61);
        noInterrupt.update(0.001f);
        REQUIRE(noInterrupt.motion(0) == ((i == 3) ? 1 : 0));
    }

    // An encoder that was set to polled attaches no interrupt
    testPinState[ENC_A] = testPinState[ENC_B] = HIGH;
    PinEncoder polled(ENC_A, ENC_B);
    polled.polled(true);
    polled.begin();
    REQUIRE(testInterruptFunction[ENC_A] == nullptr);

    // Only MAX_INTERRUPT_ENCODERS encoders are read in interrupts. The next one is polled
    PinEncoder* encoders[PinEncoder::MAX_INTERRUPT_ENCODERS + 1];
    for (int i = 0; i <= PinEncoder::MAX_INTERRUPT_ENCODERS; i++) {
        testPinState[40 + i * 2] = testPinState[41 + i * 2] = HIGH;
        encoders[i] = new PinEncoder(40 + i * 2, 41 + i * 2);
        encoders[i]->begin();
        REQUIRE(encoders[i]->polled() == (i == PinEncoder::MAX_INTERRUPT_ENCODERS));
    }
    // Each interrupt reaches its own encoder
    encoderDetent(true, 42, 43);
    encoderDetent(false, 46, 47);
    for (int i = 0; i <= PinEncoder::MAX_INTERRUPT_ENCODERS; i++) encoders[i]->update(0.005f);
    REQUIRE(encoders[0]->motion(0) == 0);
    REQUIRE(encoders[1]->motion(0) == 1);
    REQUIRE(encoders[3]->motion(0) == -1);
    // A deleted encoder frees its place for another
    delete encoders[1];
    PinEncoder again(42, 43);
    again.begin();
    REQUIRE(!again.polled());
    for (int i = 0; i <= PinEncoder::MAX_INTERRUPT_ENCODERS; i++) if (i != 1) delete encoders[i];
}

TEST_CASE("PinEncoder standard events") {
    Messenger messenger;
    Input input(&messenger);
    testPinState[ENC_A] = testPinState[ENC_B] = testPinState[ENC_SW] = HIGH;
    PinEncoder encoder(ENC_A, ENC_B, ENC_SW);
    input.addDevice(&encoder);
    events.clear();
    uint32_t all[] = { Event::input_next, Event::input_previous, Event::input_action, Event::input_back };
    for (uint32_t e : all) messenger.addListener(e, new CallbackListener(record));

    encoderDetent(true);
    encoderDetent(true);
    input.update(0.005f);
    REQUIRE(events == std::vector<uint32_t>{ Event::input_next, Event::input_next });
    events.clear();
    encoderDetent(false);
    input.update(0.005f);
    REQUIRE(events == std::vector<uint32_t>{ Event::input_previous });
    events.clear();

    // A click of the switch, then a hold
    testPinState[ENC_SW] = LOW;
    for (int i = 0; i < 20; i++) input.update(0.005f);
    testPinState[ENC_SW] = HIGH;
    for (int i = 0; i < 120; i++) input.update(0.005f);
    REQUIRE(events == std::vector<uint32_t>{ Event::input_action });
    events.clear();
    testPinState[ENC_SW] = LOW;
    for (int i = 0; i < 400; i++) input.update(0.005f);
    REQUIRE(events == std::vector<uint32_t>{ Event::input_back });
    testPinState[ENC_SW] = HIGH;
    for (int i = 0; i < 120; i++) input.update(0.005f);
    input.removeDevice(&encoder);
}

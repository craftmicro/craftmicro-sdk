#include "catch.hpp"
#include <vector>
#include "display/Messenger.h"
#include "input/Input.h"

using namespace craft;

namespace {
    const int PIN = 5;
    enum { EV_DOWN = 1000, EV_UP, EV_CLICK, EV_DBL, EV_HOLD };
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

    struct Fixture {
        Messenger messenger;
        Input input;
        Fixture() : input(&messenger) {
            events.clear();
            testPinState[PIN] = LOW;
            const ClickType types[] = { ClickType::down, ClickType::up, ClickType::click, ClickType::dbl_click, ClickType::hold };
            for (int i = 0; i < 5; i++) {
                input.map(PIN, PinType::digital, types[i], EV_DOWN + i);
                messenger.addListener(EV_DOWN + i, new CallbackListener(record));
            }
        }
    };
}

TEST_CASE("Button click") {
    Fixture f;
    run(f.input, HIGH, 0.1f);
    run(f.input, LOW, 0.5f);
    REQUIRE(events == std::vector<uint32_t>{ EV_DOWN, EV_UP, EV_CLICK });
}

TEST_CASE("Button double-click and hold") {
    Fixture f;
    run(f.input, HIGH, 0.1f);
    run(f.input, LOW, 0.1f);
    run(f.input, HIGH, 0.1f);
    run(f.input, LOW, 0.5f);
    REQUIRE(events == std::vector<uint32_t>{ EV_DOWN, EV_UP, EV_DOWN, EV_DBL, EV_UP });

    events.clear();
    run(f.input, HIGH, 1.0f);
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

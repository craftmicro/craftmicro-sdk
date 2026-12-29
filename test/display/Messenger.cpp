#include "catch.hpp"
#include <vector>
#include "display/Messenger.h"

using namespace craft;

namespace {
    enum { EV_A = 1000, EV_B, EV_C };
    std::vector<int> calls;
    Messenger* current;

    // A listener that records its number. The functions below give it something to do during the call
    struct Recorder : public Listener {
        int number;
        bool keep = true;
        void (*during)(Recorder* self) = 0;
        Recorder(int number) : number(number) {}
        bool listen(uint32_t, void*) override {
            calls.push_back(number);
            if (during) during(this);
            return keep;
        }
    };

    std::vector<int> send(Messenger& m, uint32_t event) {
        calls.clear();
        m.sendMessage(event);
        return calls;
    }
}

TEST_CASE("Removing listeners of a messenger") {
    Messenger m;
    Recorder one(1), two(2), three(3);
    // The listener added last is called first
    m.addListener(EV_A, &one);
    m.addListener(EV_A, &two);
    m.addListener(EV_B, &two);
    m.addListener(EV_A, &three);
    REQUIRE(send(m, EV_A) == std::vector<int>{ 3, 2, 1 });
    REQUIRE(send(m, EV_B) == std::vector<int>{ 2 });

    // From the middle of the list: the others stay
    m.removeListener(EV_A, &two);
    REQUIRE(send(m, EV_A) == std::vector<int>{ 3, 1 });
    REQUIRE(send(m, EV_B) == std::vector<int>{ 2 });
    // The first of the list
    m.removeListener(EV_A, &three);
    REQUIRE(send(m, EV_A) == std::vector<int>{ 1 });
    // One that is not in the list
    m.removeListener(EV_C, &one);
    m.removeListener(EV_A, &three);
    REQUIRE(send(m, EV_A) == std::vector<int>{ 1 });
    // The last of the list, and then the only one left
    m.removeListener(EV_A, &one);
    REQUIRE(send(m, EV_A).empty());
    m.removeListener(EV_B, &two);
    REQUIRE(send(m, EV_B).empty());

    // The list can be filled again. One listener twice for one event is called twice, and removed as one
    m.addListener(EV_A, &one);
    m.addListener(EV_A, &one);
    m.addListener(EV_B, &two);
    REQUIRE(send(m, EV_A) == std::vector<int>{ 1, 1 });
    m.removeListener(EV_A, &one);
    REQUIRE(send(m, EV_A).empty());
    REQUIRE(send(m, EV_B) == std::vector<int>{ 2 });
}

TEST_CASE("Removing all listeners of an event") {
    Messenger m;
    Recorder one(1), two(2), three(3);
    m.addListener(EV_A, &one);
    m.addListener(EV_B, &two);
    m.addListener(EV_A, &three);
    m.removeListenersForEvent(EV_A);
    REQUIRE(send(m, EV_A).empty());
    REQUIRE(send(m, EV_B) == std::vector<int>{ 2 });
    m.removeListenersForEvent(EV_B);
    m.removeListenersForEvent(EV_B);
    REQUIRE(send(m, EV_B).empty());
}

TEST_CASE("A listener that returns false is removed") {
    Messenger m;
    Recorder one(1), two(2), three(3);
    m.addListener(EV_A, &one);
    m.addListener(EV_A, &two);
    m.addListener(EV_A, &three);
    // The first of the list
    three.keep = false;
    REQUIRE(send(m, EV_A) == std::vector<int>{ 3, 2, 1 });
    REQUIRE(send(m, EV_A) == std::vector<int>{ 2, 1 });
    // The last, then the only one
    one.keep = false;
    REQUIRE(send(m, EV_A) == std::vector<int>{ 2, 1 });
    two.keep = false;
    REQUIRE(send(m, EV_A) == std::vector<int>{ 2 });
    REQUIRE(send(m, EV_A).empty());
}

TEST_CASE("A listener changes the listeners during a message") {
    Messenger m;
    current = &m;
    Recorder one(1), two(2), three(3);
    static Recorder* other;
    static Recorder added(4);
    m.addListener(EV_A, &one);
    m.addListener(EV_A, &two);
    m.addListener(EV_A, &three);

    // A listener removes itself
    two.during = [](Recorder* self) { current->removeListener(EV_A, self); };
    REQUIRE(send(m, EV_A) == std::vector<int>{ 3, 2, 1 });
    REQUIRE(send(m, EV_A) == std::vector<int>{ 3, 1 });
    two.during = 0;

    // A listener removes the one that would be called next: it is not called for this message either
    other = &one;
    three.during = [](Recorder*) { current->removeListener(EV_A, other); };
    REQUIRE(send(m, EV_A) == std::vector<int>{ 3 });
    REQUIRE(send(m, EV_A) == std::vector<int>{ 3 });

    // A listener removes one that was called before it, and adds one, which is called from the next message
    m.addListener(EV_A, &one);
    three.during = 0;
    other = &one;
    one.during = 0;
    three.during = 0;
    m.addListener(EV_A, &two);
    two.during = [](Recorder*) {
        current->removeListener(EV_A, other);
        current->addListener(EV_A, &added);
    };
    other = &three;
    // The list is now: two, one, three
    REQUIRE(send(m, EV_A) == std::vector<int>{ 2, 1 });
    two.during = 0;
    REQUIRE(send(m, EV_A) == std::vector<int>{ 4, 2, 1 });

    // A listener removes all listeners of the event that is being sent
    two.during = [](Recorder*) { current->removeListenersForEvent(EV_A); };
    REQUIRE(send(m, EV_A) == std::vector<int>{ 4, 2 });
    REQUIRE(send(m, EV_A).empty());
}

TEST_CASE("A listener sends a message during a message") {
    Messenger m;
    current = &m;
    Recorder one(1), two(2), three(3);
    m.addListener(EV_A, &one);
    m.addListener(EV_B, &two);
    m.addListener(EV_A, &three);
    // The listener of the inner message removes a listener of the outer message that was not called yet
    static Recorder* other;
    other = &one;
    three.during = [](Recorder*) { current->sendMessage(EV_B); };
    two.during = [](Recorder*) { current->removeListener(EV_A, other); };
    REQUIRE(send(m, EV_A) == std::vector<int>{ 3, 2 });
    REQUIRE(send(m, EV_A) == std::vector<int>{ 3, 2 });
}

TEST_CASE("Timers of a messenger") {
    Messenger m;
    current = &m;
    Recorder one(1), two(2), three(3);
    m.addTimer(EV_A, 1.0f, &one);
    m.addTimer(EV_B, 0.5f, &two);
    m.addTimer(EV_C, 1.0f, &three);
    auto update = [&](float_t dt) {
        calls.clear();
        m.update(dt);
        return calls;
    };
    REQUIRE(update(0.25f).empty());
    REQUIRE(update(0.25f) == std::vector<int>{ 2 });
    REQUIRE(update(0.5f) == std::vector<int>{ 3, 2, 1 });

    // Remove the first of the list and one from the end
    m.removeTimer(EV_C, &three);
    REQUIRE(update(1.0f) == std::vector<int>{ 2, 1 });
    m.removeTimersForEvent(EV_A);
    REQUIRE(update(1.0f) == std::vector<int>{ 2 });

    // A timer whose listener returns false runs once
    two.keep = false;
    REQUIRE(update(1.0f) == std::vector<int>{ 2 });
    REQUIRE(update(1.0f).empty());

    // A timer removes another timer during the update: that one does not run
    static Recorder* other;
    other = &one;
    two.keep = true;
    m.addTimer(EV_A, 1.0f, &one);
    m.addTimer(EV_B, 1.0f, &two);
    two.during = [](Recorder*) { current->removeTimer(EV_A, other); };
    REQUIRE(update(1.0f) == std::vector<int>{ 2 });
    REQUIRE(update(1.0f) == std::vector<int>{ 2 });
}

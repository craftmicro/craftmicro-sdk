#include "catch.hpp"
#include "physics/Tween.h"

using namespace craft;

namespace {
    Tween* tweens;
    float_t a, b, c;
    int done;
    float_t linear(float_t t) { return t; }
}

TEST_CASE("Tweens change values and are removed") {
    Tween t;
    a = b = c = -1;
    t.addTween(&a, 0, 10, 1.0f, linear, nullptr, nullptr);
    t.addTween(&b, 0, 10, 2.0f, linear, nullptr, nullptr);
    t.addTween(&c, 0, 10, 4.0f, linear, nullptr, nullptr);
    REQUIRE(a == 0);
    t.update(0.5f);
    REQUIRE(a == Approx(5));
    REQUIRE(b == Approx(2.5f));
    // Remove the tween in the middle of the list, then the first of the list
    t.removeTween(&b);
    t.update(0.5f);
    REQUIRE(a == Approx(10));
    REQUIRE(b == Approx(2.5f));
    REQUIRE(c == Approx(2.5f));
    t.removeTween(&c);
    // The tween of a is done and was removed: nothing changes any more
    a = 3;
    t.update(1.0f);
    REQUIRE(a == 3);
    REQUIRE(c == Approx(2.5f));
    // Removing a property without a tween, and from an empty list
    t.removeTween(&a);
}

TEST_CASE("The callback of a tween adds and removes tweens") {
    Tween t;
    tweens = &t;
    done = 0;
    a = b = c = -1;
    // The tweens are updated in the order c, b, a. When b is done, its callback removes
    // the tween of a, which the update would go to next, and the tween of c, which it has passed
    t.addTween(&a, 0, 10, 4.0f, linear, nullptr, nullptr);
    t.addTween(&b, 0, 10, 1.0f, linear, [](void*) {
        done++;
        tweens->removeTween(&a);
        tweens->removeTween(&c);
        // A new tween on the same value starts at the next update
        tweens->addTween(&b, 100, 200, 1.0f, linear, [](void*) { done += 10; }, nullptr);
    }, nullptr);
    t.addTween(&c, 0, 10, 4.0f, linear, nullptr, nullptr);
    t.update(1.0f);
    REQUIRE(done == 1);
    REQUIRE(a == 0);
    REQUIRE(b == 100);
    REQUIRE(c == Approx(2.5f));
    t.update(0.5f);
    REQUIRE(a == 0);
    REQUIRE(b == Approx(150));
    REQUIRE(c == Approx(2.5f));
    t.update(0.5f);
    REQUIRE(done == 11);
    REQUIRE(b == Approx(200));
    b = 7;
    t.update(1.0f);
    REQUIRE(b == 7);
    REQUIRE(done == 11);
}

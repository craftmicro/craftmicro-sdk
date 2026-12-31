#include "catch.hpp"
#include <cmath>
#include "Common.h"
#include "utils/Math.h"

using namespace craft;

TEST_CASE("Math::approx", "[math]") {
    typedef craft::float_t F;

    SECTION("with the default tolerance") {
        REQUIRE(Math::approx(1, 1));
        REQUIRE(Math::approx(0, 0));
        REQUIRE(Math::approx(-5, -5));
        // The order of the values makes no difference
        REQUIRE(Math::approx((F)1.0005, 1));
        REQUIRE(Math::approx(1, (F)1.0005));
        REQUIRE(Math::approx((F)-0.0005, 0));
        REQUIRE_FALSE(Math::approx((F)1.002, 1));
        REQUIRE_FALSE(Math::approx(1, (F)1.002));
        REQUIRE_FALSE(Math::approx(1, -1));
        // A difference of exactly the tolerance is not nearly equal
        REQUIRE_FALSE(Math::approx(Math::Tolerance, 0));
        REQUIRE_FALSE(Math::approx(0, Math::Tolerance));
    }

    SECTION("values that were calculated") {
        REQUIRE(Math::approx(sinf((float)Math::degToRad(90)), 1));
        REQUIRE(Math::approx(cosf((float)Math::degToRad(90)), 0));
        REQUIRE(Math::approx(cosf((float)Math::degToRad(180)), -1));
        REQUIRE(Math::approx((F)0.1 + (F)0.2, (F)0.3));
        REQUIRE_FALSE(Math::approx(sinf((float)Math::degToRad(89)), 1, (F)0.0001));
    }

    SECTION("with a tolerance from the caller") {
        REQUIRE(Math::approx(10, (F)10.4, (F)0.5));
        REQUIRE_FALSE(Math::approx(10, (F)10.6, (F)0.5));
        // With a tolerance of 0, no values are nearly equal, the same value included
        REQUIRE_FALSE(Math::approx(1, 1, 0));
    }

    SECTION("values that are not numbers") {
        F nan = std::nan("");
        F inf = INFINITY;
        REQUIRE_FALSE(Math::approx(nan, 0));
        REQUIRE_FALSE(Math::approx(0, nan));
        REQUIRE_FALSE(Math::approx(nan, nan));
        REQUIRE_FALSE(Math::approx(inf, 0));
        REQUIRE_FALSE(Math::approx(inf, inf));
    }
}

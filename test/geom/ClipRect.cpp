#include "catch.hpp"
#include <cmath>
#include "Common.h"
#include "geom/ClipRect.h"

using namespace craft;

TEST_CASE("ClipRect::setPixelCentres", "[cliprect]") {
    typedef craft::float_t F;
    ClipRect clip;

    SECTION("takes the pixels whose centres are inside the rect") {
        // From 2.4 to 5.6: the centres 2.5, 3.5, 4.5 and 5.5 are inside. From 1.5
        // to 3.5: the centres 1.5 and 2.5 are inside, and 3.5 is on the far edge
        Rect rect(F(2.4), F(1.5), F(3.2), F(2));
        REQUIRE(clip.setPixelCentres(&rect));
        REQUIRE((clip.x == 2 && clip.x2 == 5 && clip.width == 4));
        REQUIRE((clip.y == 1 && clip.y2 == 2 && clip.height == 2));
    }

    SECTION("whole numbers give the same pixels as set") {
        Rect rect(F(-3), F(4), F(6), F(2));
        ClipRect truncated;
        truncated.set(&rect);
        REQUIRE(clip.setPixelCentres(&rect));
        REQUIRE((clip.x == truncated.x && clip.y == truncated.y && clip.x2 == truncated.x2 && clip.y2 == truncated.y2));
    }

    SECTION("a rect that holds no centre is empty") {
        Rect rect(F(2.6), F(1), F(0.8), F(4));
        REQUIRE(clip.setPixelCentres(&rect));
        REQUIRE(clip.isEmpty());
    }

    SECTION("a rect outside the limit or with a value that is not a number fails") {
        Rect large(F(0), F(0), F(40000), F(2));
        REQUIRE_FALSE(clip.setPixelCentres(&large));
        REQUIRE(clip.isEmpty());
        Rect bad(F(0), F(0), F(NAN), F(2));
        REQUIRE_FALSE(clip.setPixelCentres(&bad));
        REQUIRE(clip.isEmpty());
    }
}

#include "catch.hpp"
#include <cmath>
#include "Common.h"
#include "graphics/AffineSpan.h"
#include "utils/Math.h"

using namespace craft;

namespace {
    const int32_t ONE = 65536;
}

TEST_CASE("affineClip limits a run to the positions inside a range", "[affinespan]") {
    // Compare with a test of every pixel
    const int32_t starts[] = { -5 * ONE, -ONE / 2, 0, ONE / 3, 3 * ONE, 7 * ONE + 1, 12 * ONE };
    const int32_t steps[] = { 0, 1, ONE / 7, ONE / 2, ONE, ONE + 5, 3 * ONE, -1, -ONE / 3, -ONE, -2 * ONE - 9 };
    const int32_t limit = 8 * ONE;
    for (int32_t p : starts) {
        for (int32_t dp : steps) {
            CAPTURE(p, dp);
            int32_t first = 2, last = 40;
            affineClip(p, dp, limit, first, last);
            int32_t wantFirst = -1, wantLast = -2;
            for (int32_t x = 2; x <= 40; x++) {
                int64_t position = int64_t(p) + int64_t(x) * dp;
                if (position >= 0 && position < limit) {
                    if (wantFirst < 0) wantFirst = x;
                    wantLast = x;
                }
            }
            if (wantFirst < 0) REQUIRE(last < first);
            else REQUIRE((first == wantFirst && last == wantLast));
        }
    }
}

TEST_CASE("AffineSpan gives the position in the source of the centre of a pixel", "[affinespan]") {
    typedef craft::float_t F;
    // A source picture of 6 x 4 pixels, drawn twice as large at (10, 20)
    Matrix m(F(2), F(2), F(0), F(10), F(20));
    Matrix inverse;
    inverse.copy(&m);
    REQUIRE(inverse.invert());
    AffineSpan span;
    REQUIRE(span.set(&inverse, 10, 20, 12, 8, 0, 0));
    REQUIRE(span.isRowAligned());
    // The centre of the top left pixel is a quarter of a source pixel in
    REQUIRE((span.u0 == ONE / 4 && span.v0 == ONE / 4));
    REQUIRE((span.duX == ONE / 2 && span.dvY == ONE / 2 && span.dvX == 0 && span.duY == 0));
    span.line(3, 12, 6, 4);
    REQUIRE((span.lineY == 3 && span.lineV >> 16 == 1));
    REQUIRE((span.lineFirst == 0 && span.lineLast == 11));

    // An area that is wider than the picture: only the pixels inside it
    REQUIRE(span.set(&inverse, 6, 20, 24, 8, 0, 0));
    span.line(0, 24, 6, 4);
    REQUIRE((span.lineFirst == 4 && span.lineLast == 15));

    // Turned: the position changes in both directions along a line
    Matrix turned(F(1), F(1), Math::degToRad(F(30)), F(10), F(20));
    inverse.copy(&turned);
    REQUIRE(inverse.invert());
    REQUIRE(span.set(&inverse, 8, 20, 10, 8, 0, 0));
    REQUIRE_FALSE(span.isRowAligned());
}

TEST_CASE("AffineSpan refuses positions that do not fit", "[affinespan]") {
    typedef craft::float_t F;
    AffineSpan span;
    // One pixel of the display covers 100000 pixels of the source
    Matrix tiny(F(0.00001), F(1), F(0), F(0), F(0));
    Matrix inverse;
    inverse.copy(&tiny);
    REQUIRE(inverse.invert());
    REQUIRE_FALSE(span.set(&inverse, 0, 0, 4, 4, 0, 0));
    // An area far from the picture
    Matrix half(F(0.01), F(0.01), F(0), F(0), F(0));
    inverse.copy(&half);
    REQUIRE(inverse.invert());
    REQUIRE_FALSE(span.set(&inverse, 0, 0, 400, 4, 0, 0));
    REQUIRE(span.set(&inverse, 0, 0, 100, 4, 0, 0));
}

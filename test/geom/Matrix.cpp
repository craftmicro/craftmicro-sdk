#include "catch.hpp"
#include <cmath>
#include "Common.h"
#include "geom/Matrix.h"
#include "utils/Math.h"

using namespace craft;

TEST_CASE("Matrix::snapToRightAngles", "[matrix]") {
    typedef craft::float_t F;

    SECTION("accepts the 8 orientations and makes their values exact") {
        const int values[8][4] = {
            { 1, 0, 0, 1 }, { -1, 0, 0, 1 }, { 1, 0, 0, -1 }, { -1, 0, 0, -1 },
            { 0, 1, 1, 0 }, { 0, -1, 1, 0 }, { 0, 1, -1, 0 }, { 0, -1, -1, 0 },
        };
        const F error = (F)1 / 2048;
        for (const int* v : values) {
            Matrix m;
            m.a = v[0] + error;
            m.b = v[1] - error;
            m.c = v[2] + error;
            m.d = v[3] - error;
            REQUIRE(m.snapToRightAngles());
            REQUIRE(m.a == v[0]);
            REQUIRE(m.b == v[1]);
            REQUIRE(m.c == v[2]);
            REQUIRE(m.d == v[3]);
        }
    }

    SECTION("rejects other matrices and leaves them unchanged") {
        const F values[][4] = {
            { 2, 0, 0, 1 }, { 1, 0, 0, 0 }, { 1, 1, 0, 1 }, { 0, 0, 0, 0 }, { 1, 1, 1, 1 },
            { (F)0.7071, (F)0.7071, (F)-0.7071, (F)0.7071 }, { (F)0.99, 0, 0, 1 }, { NAN, 0, 0, 1 },
        };
        for (const F* v : values) {
            Matrix m;
            m.a = v[0];
            m.b = v[1];
            m.c = v[2];
            m.d = v[3];
            m.tx = (F)4.9999995;
            REQUIRE_FALSE(m.snapToRightAngles());
            REQUIRE((m.b == v[1] && m.c == v[2] && m.d == v[3]));
            REQUIRE(m.tx == (F)4.9999995);
        }
    }

    SECTION("makes a position whole only within the tolerance, as floor(value + 0.5) does") {
        // Every multiple of 1/8192 from -40 to 40: positive and negative values, whole
        // numbers, values halfway between two whole numbers and both edges of the tolerance
        int snapped = 0;
        for (int i = -40 * 8192; i <= 40 * 8192; i++) {
            F value = (F)i / 8192;
            F whole = std::floor(value + (F)0.5);
            F expected = Math::approx(value, whole) ? whole : value;
            Matrix m;
            m.tx = value;
            m.ty = -value;
            REQUIRE(m.snapToRightAngles());
            if (m.tx != expected) FAIL("tx " << value << " gave " << m.tx << ", expected " << expected);
            F wholeY = std::floor(-value + (F)0.5);
            F expectedY = Math::approx(-value, wholeY) ? wholeY : -value;
            if (m.ty != expectedY) FAIL("ty " << -value << " gave " << m.ty << ", expected " << expectedY);
            if (expected != value) snapped++;
        }
        REQUIRE(snapped > 0);
    }

    SECTION("leaves a position that does not fit an integer, or is not a number, unchanged") {
        const F values[] = { (F)3e9, (F)-3e9, (F)1e30, (F)16777216, (F)-16777216, INFINITY, -INFINITY };
        for (F value : values) {
            Matrix m;
            m.tx = value;
            m.ty = (F)2.0000002;
            REQUIRE(m.snapToRightAngles());
            REQUIRE(m.tx == value);
            REQUIRE(m.ty == 2);
        }
        Matrix m;
        m.tx = NAN;
        REQUIRE(m.snapToRightAngles());
        REQUIRE(std::isnan(m.tx));
    }
}

TEST_CASE("Matrix::invert", "[matrix]") {
    typedef craft::float_t F;

    SECTION("the inverse takes a transformed point back") {
        Matrix m(F(2), F(0.5), Math::degToRad(F(30)), F(12), F(-7));
        Point p(F(3), F(4));
        m.transform(&p);
        Matrix inverse;
        inverse.copy(&m);
        REQUIRE(inverse.invert());
        inverse.transform(&p);
        REQUIRE(std::fabs(p.x - 3) < 0.0001);
        REQUIRE(std::fabs(p.y - 4) < 0.0001);
    }

    SECTION("a matrix without an inverse is not changed") {
        for (int which = 0; which < 3; which++) {
            // A scale of 0 in x, in y, and a value that is not a number
            Matrix m(which == 0 ? F(0) : F(2), which == 1 ? F(0) : F(3), Math::degToRad(F(30)), F(12), F(-7));
            if (which == 2) m.a = NAN;
            Matrix before;
            before.copy(&m);
            REQUIRE_FALSE(m.invert());
            REQUIRE((m.b == before.b && m.c == before.c && m.d == before.d && m.tx == before.tx && m.ty == before.ty));
            if (which != 2) REQUIRE(m.a == before.a);
        }
    }
}

TEST_CASE("Matrix: the scale is along the axes of the object", "[matrix]") {
    typedef craft::float_t F;
    // Twice as wide, then turned by 90 degrees: the point (1, 0) of the object is
    // 2 along its own x axis, which points down on the display
    Matrix m(F(2), F(1), Math::degToRad(F(90)), F(0), F(0));
    Point p(F(1), F(0));
    m.transform(&p);
    REQUIRE(std::fabs(p.x) < 0.0001);
    REQUIRE(std::fabs(p.y - 2) < 0.0001);
    Point q(F(0), F(1));
    m.transform(&q);
    REQUIRE(std::fabs(q.x + 1) < 0.0001);
    REQUIRE(std::fabs(q.y) < 0.0001);
}

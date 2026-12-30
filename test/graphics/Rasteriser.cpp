#include "catch.hpp"
#include <cmath>
#include <utility>
#include <vector>
#include "graphics/Rasteriser.h"
#include "resources/craftmicro_icon_flat.h"
#include "ShapeTestSupport.h"

using namespace craft;

namespace {

    const color8888 RED = 0xffff0000;
    const color8888 GREEN = 0xff00ff00;
    const color8888 BLUE = 0xff0000ff;

    typedef std::vector<std::pair<double, double>> Outline;

    // Builds a ShapeData. Positions are in pixels and must be multiples of 1/16
    struct TestShape {
        std::vector<ShapePointData> points;
        std::vector<ShapeEdgeData> edges;
        std::vector<ShapeLayerData> layers;
        std::vector<ShapeFillData> fills;
        ShapeData data;

        TestShape() {
            fills.push_back({ 0, 0, 0, 0 });
        }

        uint8_t fill(color8888 color) {
            fills.push_back({ 0, (uint8_t)((color >> 24) == 255 ? 1 : 0), 0, color });
            return (uint8_t)(fills.size() - 1);
        }

        uint16_t point(double x, double y) {
            ShapePointData p = { (int16_t)lround(x * 16), (int16_t)lround(y * 16) };
            for (size_t i = 0; i < points.size(); i++) {
                if (points[i].x == p.x && points[i].y == p.y) return (uint16_t)i;
            }
            points.push_back(p);
            return (uint16_t)(points.size() - 1);
        }

        void edge(double x0, double y0, double x1, double y1, uint8_t left, uint8_t right) {
            edges.push_back({ point(x0, y0), point(x1, y1), CRAFTMICRO_SHAPE_NO_CONTROL, left, right });
        }

        void curve(double x0, double y0, double cx, double cy, double x1, double y1, uint8_t left, uint8_t right) {
            edges.push_back({ point(x0, y0), point(x1, y1), point(cx, cy), left, right });
        }

        // A closed outline of curves: from each point to the next, with the control point
        // of the same number. The outline must bulge outward everywhere
        void arcs(const Outline& ends, const Outline& controls, uint8_t inside) {
            double sum = 0;
            size_t n = ends.size();
            for (size_t i = 0; i < n; i++) {
                const auto& a = ends[i];
                const auto& b = ends[(i + 1) % n];
                sum += a.first * b.second - b.first * a.second;
            }
            for (size_t i = 0; i < n; i++) {
                const auto& a = ends[i];
                const auto& b = ends[(i + 1) % n];
                const auto& c = controls[i];
                if (sum > 0) curve(a.first, a.second, c.first, c.second, b.first, b.second, 0, inside);
                else curve(a.first, a.second, c.first, c.second, b.first, b.second, inside, 0);
            }
        }

        // A closed outline with one fill inside and one outside. The side of the inside
        // comes from the direction of the outline
        void polygon(const Outline& outline, uint8_t inside, uint8_t outside = 0) {
            double sum = 0;
            size_t n = outline.size();
            for (size_t i = 0; i < n; i++) {
                const auto& a = outline[i];
                const auto& b = outline[(i + 1) % n];
                sum += a.first * b.second - b.first * a.second;
            }
            for (size_t i = 0; i < n; i++) {
                const auto& a = outline[i];
                const auto& b = outline[(i + 1) % n];
                // With y down, a positive sum is an outline with its inside on the right
                if (sum > 0) edge(a.first, a.second, b.first, b.second, outside, inside);
                else edge(a.first, a.second, b.first, b.second, inside, outside);
            }
        }

        // The edges added since the last call are one layer
        void layer() {
            uint16_t first = layers.empty() ? 0 : (uint16_t)(layers.back().firstEdge + layers.back().edgeCount);
            layers.push_back({ first, (uint16_t)(edges.size() - first) });
        }

        const ShapeData* finish() {
            if (layers.empty()) layer();
            data = {};
            data.maxActiveEdges = 4;
            data.pointCount = (uint16_t)points.size();
            data.frameCount = 1;
            data.edgeCount = (uint16_t)edges.size();
            data.layerCount = (uint16_t)layers.size();
            data.fillCount = (uint16_t)fills.size();
            data.points = points.data();
            data.edges = edges.data();
            data.layers = layers.data();
            data.fills = fills.data();
            return &data;
        }
    };

    // The area of an outline in square pixels
    double areaOf(const Outline& outline) {
        double sum = 0;
        size_t n = outline.size();
        for (size_t i = 0; i < n; i++) {
            const auto& a = outline[i];
            const auto& b = outline[(i + 1) % n];
            sum += a.first * b.second - b.first * a.second;
        }
        return fabs(sum) / 2;
    }

    // The area inside an outline of curves that bulges outward: the area between the
    // ends, and for each curve two thirds of the triangle of its three points
    double areaOfArcs(const Outline& ends, const Outline& controls) {
        double area = areaOf(ends);
        size_t n = ends.size();
        for (size_t i = 0; i < n; i++) {
            area += areaOf({ ends[i], controls[i], ends[(i + 1) % n] }) * 2 / 3;
        }
        return area;
    }

    // Draws the lines 0 to height - 1, each from x to x + width - 1
    std::vector<color8888> render(Rasteriser& r, int width, int height, int x = 0) {
        std::vector<color8888> out(width * height, 0x12345678);
        for (int y = 0; y < height; y++) {
            r.beginLine((int16_t)y);
            r.renderSpan((int16_t)x, (int16_t)width, &out[y * width]);
        }
        return out;
    }

    // The sum of the alpha of all pixels, in pixels
    double alphaSum(const std::vector<color8888>& pixels) {
        double sum = 0;
        for (color8888 c : pixels) sum += (c >> 24) / 255.0;
        return sum;
    }

    const int W = 48;
    const int H = 40;
}

TEST_CASE("Rasteriser: no shape draws nothing") {
    Rasteriser r;
    CHECK_FALSE(r.shape(nullptr));
    CHECK_FALSE(r.isValid());
    CHECK(r.x2() < r.x());
    CHECK(r.y2() < r.y());
    auto pixels = render(r, 8, 4);
    for (color8888 c : pixels) CHECK(c == 0);
}

TEST_CASE("Rasteriser: a rectangle on whole pixels") {
    TestShape shape;
    uint8_t red = shape.fill(RED);
    shape.polygon({ { 4, 3 }, { 20, 3 }, { 20, 11 }, { 4, 11 } }, red);
    Rasteriser r;
    REQUIRE(r.shape(shape.finish()));
    CHECK(r.x() == 4);
    CHECK(r.y() == 3);
    CHECK(r.x2() == 19);
    CHECK(r.y2() == 10);

    auto pixels = render(r, W, H);
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            bool inside = x >= 4 && x < 20 && y >= 3 && y < 11;
            CAPTURE(x, y);
            CHECK(pixels[y * W + x] == (inside ? RED : 0));
        }
    }
}

TEST_CASE("Rasteriser: the sum of alpha is the area of a triangle") {
    // Every corner is inside a pixel and inside a line. At the second corner one edge
    // ends and another starts in the same line
    std::vector<Outline> outlines = {
        { { 3.25, 2.5 }, { 40.75, 10.125 }, { 12.5, 33.0625 } },
        { { 3.25, 2.5 }, { 12.5, 33.0625 }, { 40.75, 10.125 } },   // the other direction
        { { 1.5, 20.25 }, { 46.9375, 21.75 }, { 20.0625, 23.5 } }, // edges that cross many pixels in one line
        { { 20.5, 1.0625 }, { 22.25, 38.5 }, { 19.0625, 37.25 } }, // steep edges
    };
    for (size_t i = 0; i < outlines.size(); i++) {
        CAPTURE(i);
        TestShape shape;
        uint8_t red = shape.fill(RED);
        shape.polygon(outlines[i], red);
        Rasteriser r;
        REQUIRE(r.shape(shape.finish()));
        auto pixels = render(r, W, H);
        double area = areaOf(outlines[i]);
        // Each pixel on an edge is rounded to 1/255, and x is kept in 1/256 pixel
        CHECK(alphaSum(pixels) == Approx(area).margin(0.25));
        for (color8888 c : pixels) {
            if (c >> 24) CHECK((c & 0xffffff) == (RED & 0xffffff));
            else CHECK(c == 0);
        }
    }
}

TEST_CASE("Rasteriser: a point inside a line") {
    // The top corner is in the middle of pixel (10, 10). Both edges leave it at 45 degrees
    TestShape shape;
    uint8_t red = shape.fill(RED);
    shape.polygon({ { 10.5, 10.5 }, { 15.5, 15.5 }, { 5.5, 15.5 } }, red);
    Rasteriser r;
    REQUIRE(r.shape(shape.finish()));
    auto pixels = render(r, W, H);
    auto alphaAt = [&](int x, int y) { return (int)(pixels[y * W + x] >> 24); };

    // Line 10 has only the triangle below the corner: 1 pixel wide and half a pixel high
    CHECK(alphaAt(9, 10) == 0);
    CHECK(alphaAt(10, 10) == 64);
    CHECK(alphaAt(11, 10) == 0);
    // Line 11: the edges go through the pixels at each side, from corner to corner
    CHECK(alphaAt(8, 11) == 0);
    CHECK(alphaAt(9, 11) == 128);
    CHECK(alphaAt(10, 11) == 255);
    CHECK(alphaAt(11, 11) == 128);
    CHECK(alphaAt(12, 11) == 0);
    // Line 15: the level bottom edge is at half the height of the line
    CHECK(alphaAt(5, 15) == 32);
    CHECK(alphaAt(6, 15) == 128);
    CHECK(alphaAt(10, 15) == 128);
    CHECK(alphaAt(14, 15) == 128);
    CHECK(alphaAt(15, 15) == 32);
    CHECK(alphaAt(10, 16) == 0);
}

TEST_CASE("Rasteriser: two fills on a shared edge leave no gap") {
    SECTION("A square cut from corner to corner") {
        TestShape shape;
        uint8_t red = shape.fill(RED);
        uint8_t blue = shape.fill(BLUE);
        // An edge that goes down the display has its left fill at larger x
        shape.edge(2, 2, 18, 2, 0, red);      // top
        shape.edge(18, 2, 18, 18, 0, red);    // right side
        shape.edge(2, 2, 2, 18, blue, 0);     // left side
        shape.edge(2, 18, 18, 18, blue, 0);   // bottom
        shape.edge(2, 2, 18, 18, red, blue);  // the shared edge
        Rasteriser r;
        REQUIRE(r.shape(shape.finish()));
        auto pixels = render(r, W, H);
        for (int y = 0; y < H; y++) {
            for (int x = 0; x < W; x++) {
                CAPTURE(x, y);
                color8888 c = pixels[y * W + x];
                if (x < 2 || x >= 18 || y < 2 || y >= 18) CHECK(c == 0);
                else if (x > y) CHECK(c == RED);
                else if (x < y) CHECK(c == BLUE);
                else CHECK(c == 0xff800080);   // half of each
            }
        }
    }

    SECTION("Edges that are not on whole pixels") {
        // The shared edge is steep in one shape and crosses many pixels per line in the other
        std::vector<std::pair<Outline, Outline>> halves = {
            { { { 2.25, 3.5 }, { 30.75, 3.5 }, { 2.25, 17.25 } }, { { 30.75, 3.5 }, { 30.75, 17.25 }, { 2.25, 17.25 } } },
            { { { 5.5, 2.25 }, { 9.75, 2.25 }, { 5.5, 36.5 } }, { { 9.75, 2.25 }, { 9.75, 36.5 }, { 5.5, 36.5 } } },
        };
        for (size_t i = 0; i < halves.size(); i++) {
            CAPTURE(i);
            TestShape shape;
            uint8_t red = shape.fill(RED);
            uint8_t blue = shape.fill(BLUE);
            const Outline& a = halves[i].first;
            const Outline& b = halves[i].second;
            // The two outer edges of each half, then the shared edge once with both fills
            shape.polygon({ a[2], a[0], a[1] }, red);
            shape.edges.pop_back();
            shape.polygon({ b[0], b[1], b[2] }, blue);
            shape.edges.pop_back();
            // a[1] to a[2] goes down and to the left: red is at smaller x, which is its right
            shape.edge(a[1].first, a[1].second, a[2].first, a[2].second, blue, red);
            Rasteriser r;
            REQUIRE(r.shape(shape.finish()));
            auto pixels = render(r, W, H);

            double x0 = a[0].first, y0 = a[0].second, x1 = b[1].first, y1 = b[1].second;
            int mixed = 0;
            for (int y = 0; y < H; y++) {
                for (int x = 0; x < W; x++) {
                    CAPTURE(x, y);
                    color8888 c = pixels[y * W + x];
                    bool whole = x >= x0 && x + 1 <= x1 && y >= y0 && y + 1 <= y1;
                    // Every pixel that is inside the rectangle is opaque, also on the shared edge
                    if (whole) CHECK((c >> 24) == 255);
                    if (whole && c != RED && c != BLUE) {
                        mixed++;
                        CHECK(((c >> 8) & 0xff) == 0);
                        // The two fills share the pixel: red and blue add up to 255
                        CHECK((int)((c >> 16) & 0xff) + (int)(c & 0xff) == 255);
                    }
                }
            }
            CHECK(mixed > 10);
            CHECK(alphaSum(pixels) == Approx((x1 - x0) * (y1 - y0)).margin(0.25));
        }
    }
}

TEST_CASE("Rasteriser: an opaque layer over another layer") {
    Outline box = { { 2.5, 2.5 }, { 29.5, 2.5 }, { 29.5, 21.5 }, { 2.5, 21.5 } };
    Outline triangle = { { 8.25, 5.5 }, { 24.5, 9.75 }, { 12.75, 18.25 } };

    // Two layers: the triangle lies over the box
    TestShape layered;
    uint8_t green = layered.fill(GREEN);
    uint8_t red = layered.fill(RED);
    layered.polygon(box, green);
    layered.layer();
    layered.polygon(triangle, red);
    layered.layer();

    // One layer: the triangle is cut out of the box, and its edges have the box outside
    TestShape cut;
    green = cut.fill(GREEN);
    red = cut.fill(RED);
    cut.polygon(box, green);
    cut.polygon(triangle, red, green);

    Rasteriser a, b;
    REQUIRE(a.shape(layered.finish()));
    REQUIRE(b.shape(cut.finish()));
    auto pixelsA = render(a, W, H);
    auto pixelsB = render(b, W, H);
    CHECK(pixelsA == pixelsB);
    CHECK(pixelsA[12 * W + 14] == RED);
    CHECK(pixelsA[4 * W + 4] == GREEN);

    SECTION("Edges of the lower layer under the higher layer are hidden") {
        // A box of the lower layer that ends inside the triangle
        Outline inner = { { 12.5, 9.5 }, { 16.5, 9.5 }, { 16.5, 13.5 }, { 12.5, 13.5 } };
        TestShape hidden;
        green = hidden.fill(GREEN);
        red = hidden.fill(RED);
        uint8_t blue = hidden.fill(BLUE);
        hidden.polygon(box, green);
        hidden.polygon(inner, blue, green);
        hidden.layer();
        hidden.polygon(triangle, red);
        hidden.layer();
        Rasteriser c;
        REQUIRE(c.shape(hidden.finish()));
        CHECK(render(c, W, H) == pixelsA);
    }

    SECTION("A translucent layer shows the layer below it") {
        TestShape glass;
        green = glass.fill(GREEN);
        uint8_t half = glass.fill(0x80ff0000);
        glass.polygon(box, green);
        glass.layer();
        glass.polygon(triangle, half);
        glass.layer();
        Rasteriser c;
        REQUIRE(c.shape(glass.finish()));
        auto pixels = render(c, W, H);
        CHECK(pixels[4 * W + 4] == GREEN);
        // Red with alpha 128 over green
        CHECK(pixels[12 * W + 14] == 0xff807f00);
        // Every pixel inside the box stays opaque
        for (int y = 3; y < 21; y++) {
            for (int x = 3; x < 29; x++) {
                CAPTURE(x, y);
                CHECK((pixels[y * W + x] >> 24) == 255);
            }
        }
    }
}

TEST_CASE("Rasteriser: a translucent fill keeps its color") {
    TestShape shape;
    uint8_t half = shape.fill(0x80ff0000);
    shape.polygon({ { 4, 3 }, { 20, 3 }, { 20, 11.5 }, { 4, 11.5 } }, half);
    Rasteriser r;
    REQUIRE(r.shape(shape.finish()));
    auto pixels = render(r, W, H);
    CHECK(pixels[5 * W + 10] == 0x80ff0000);
    // The last line is half covered
    CHECK(pixels[11 * W + 10] == 0x40ff0000);
    CHECK(pixels[12 * W + 10] == 0);
}

TEST_CASE("Rasteriser: any part of a line, and lines in any order") {
    TestShape shape;
    uint8_t red = shape.fill(RED);
    uint8_t blue = shape.fill(BLUE);
    shape.polygon({ { 3.25, 2.5 }, { 40.75, 10.125 }, { 12.5, 33.0625 } }, red);
    shape.polygon({ { 20.5, 12.25 }, { 26.75, 14.5 }, { 18.25, 20.75 } }, blue, red);
    Rasteriser r;
    REQUIRE(r.shape(shape.finish()));
    auto whole = render(r, W, H);

    SECTION("Parts of a line") {
        for (int y = 0; y < H; y++) {
            r.beginLine((int16_t)y);
            for (int x = 0; x < W; x += 5) {
                for (int count : { 1, 2, 7, W - x }) {
                    if (x + count > W) continue;
                    std::vector<color8888> part(count, 0x12345678);
                    r.renderSpan((int16_t)x, (int16_t)count, part.data());
                    CAPTURE(x, y, count);
                    CHECK(part == std::vector<color8888>(whole.begin() + y * W + x, whole.begin() + y * W + x + count));
                }
            }
        }
    }

    SECTION("A run that starts left of the shape and ends right of it") {
        std::vector<color8888> wide(W + 20);
        for (int y = 0; y < H; y++) {
            r.beginLine((int16_t)y);
            r.renderSpan(-10, (int16_t)wide.size(), wide.data());
            CAPTURE(y);
            for (int x = 0; x < 10; x++) CHECK(wide[x] == 0);
            CHECK(std::vector<color8888>(wide.begin() + 10, wide.begin() + 10 + W) ==
                std::vector<color8888>(whole.begin() + y * W, whole.begin() + (y + 1) * W));
            for (int x = W + 10; x < W + 20; x++) CHECK(wide[x] == 0);
        }
    }

    SECTION("Lines from the bottom to the top") {
        std::vector<color8888> line(W);
        for (int y = H - 1; y >= 0; y--) {
            r.beginLine((int16_t)y);
            r.renderSpan(0, W, line.data());
            CAPTURE(y);
            CHECK(line == std::vector<color8888>(whole.begin() + y * W, whole.begin() + (y + 1) * W));
        }
    }

    SECTION("A sweep that starts inside the shape") {
        std::vector<color8888> line(W);
        for (int start : { 5, 11, 20, 32 }) {
            for (int y = start; y < start + 6; y++) {
                r.beginLine((int16_t)y);
                r.renderSpan(0, W, line.data());
                CAPTURE(start, y);
                // An edge that starts above the first line has its x from a different
                // calculation, so a pixel on it can differ by one step of alpha
                for (int x = 0; x < W; x++) {
                    color8888 a = line[x], b = whole[y * W + x];
                    for (int shift = 0; shift < 32; shift += 8) {
                        CHECK(abs((int)((a >> shift) & 0xff) - (int)((b >> shift) & 0xff)) <= 1);
                    }
                }
            }
        }
    }
}

TEST_CASE("Rasteriser: transform") {
    TestShape shape;
    uint8_t red = shape.fill(RED);
    uint8_t blue = shape.fill(BLUE);
    // The square that is cut from corner to corner, at the origin
    shape.edge(0, 0, 16, 0, 0, red);
    shape.edge(16, 0, 16, 16, 0, red);
    shape.edge(0, 0, 0, 16, blue, 0);
    shape.edge(0, 16, 16, 16, blue, 0);
    shape.edge(0, 0, 16, 16, red, blue);
    Rasteriser r;
    REQUIRE(r.shape(shape.finish()));
    auto plain = render(r, W, H);

    SECTION("Move by whole pixels") {
        Matrix m;
        m.tx = 7;
        m.ty = 5;
        REQUIRE(r.transform(&m));
        CHECK(r.x() == 7);
        CHECK(r.y() == 5);
        CHECK(r.x2() == 22);
        CHECK(r.y2() == 20);
        auto moved = render(r, W, H);
        for (int y = 0; y < 20; y++) {
            for (int x = 0; x < 20; x++) {
                CAPTURE(x, y);
                CHECK(moved[(y + 5) * W + x + 7] == plain[y * W + x]);
            }
        }
        // Without a matrix the shape is back at its own coordinates
        REQUIRE(r.transform(nullptr));
        CHECK(render(r, W, H) == plain);
    }

    SECTION("Mirror") {
        // x becomes 20 - x. Red was right of the shared edge and is now left of it
        Matrix m;
        m.a = -1;
        m.tx = 20;
        REQUIRE(r.transform(&m));
        auto mirrored = render(r, W, H);
        for (int y = 0; y < 20; y++) {
            for (int x = 0; x < 24; x++) {
                CAPTURE(x, y);
                int from = 19 - x;
                color8888 expected = (from >= 0) ? plain[y * W + from] : 0;
                CHECK(mirrored[y * W + x] == expected);
            }
        }
        CHECK(mirrored[2 * W + 6] == RED);
        CHECK(mirrored[12 * W + 16] == BLUE);
    }

    SECTION("Turn and scale") {
        // Twice the size, turned by 30 degrees about the origin, then moved
        Matrix m(2, 2, 0.5235988f, 22, 2);
        REQUIRE(r.transform(&m));
        auto pixels = render(r, 64, 64);
        // Four times the area. The corners are rounded to 1/16 pixel after the matrix,
        // which can move each of the four sides (32 pixels long) by up to 1/32 pixel
        CHECK(alphaSum(pixels) == Approx(4 * 256).margin(4.0));
        // The middle of the red half and of the blue half, transformed by hand
        Point p(11, 5);
        m.transform(&p);
        CHECK(pixels[(int)p.y * 64 + (int)p.x] == RED);
        p.set(5, 11);
        m.transform(&p);
        CHECK(pixels[(int)p.y * 64 + (int)p.x] == BLUE);
    }

    SECTION("A point out of range") {
        Matrix m;
        m.tx = 2040;
        CHECK_FALSE(r.transform(&m));
        CHECK_FALSE(r.isValid());
        CHECK(r.x2() < r.x());
        for (color8888 c : render(r, W, H)) CHECK(c == 0);
        // The rasteriser draws again after a matrix that fits
        m.tx = 2;
        CHECK(r.transform(&m));
        CHECK(r.isValid());
        CHECK(render(r, W, H)[4 * W + 12] == RED);
    }
}

TEST_CASE("Rasteriser: more edges on a line than the shape says") {
    // 30 thin boxes next to each other: 60 edges on every line, and the shape says 4
    TestShape shape;
    uint8_t red = shape.fill(RED);
    for (int i = 0; i < 30; i++) {
        double x = 1 + i * 1.5;
        shape.polygon({ { x, 2 }, { x + 0.5, 2 }, { x + 0.5, 10 }, { x, 10 } }, red);
    }
    Rasteriser r;
    REQUIRE(r.shape(shape.finish()));
    auto pixels = render(r, W, H);
    CHECK(r.activeEdges() == 0);
    r.beginLine(5);
    CHECK(r.activeEdges() == 60);
    // 30 boxes of 8 lines, each half a pixel wide: alpha 128 of 255 in every pixel
    CHECK(alphaSum(pixels) == Approx(30 * 8 * 128 / 255.0).margin(0.001));
    // Box 0 covers the left half of pixel 1, and box 1 covers the second half of pixel 2
    CHECK(pixels[5 * W + 1] == 0x80ff0000);
    CHECK(pixels[5 * W + 2] == 0x80ff0000);
    CHECK(pixels[5 * W + 3] == 0);
}

TEST_CASE("Rasteriser: data that breaks the rules does not crash") {
    TestShape shape;
    uint8_t red = shape.fill(RED);
    // Fills that do not exist, points that do not exist, and edges that disagree
    shape.edge(2, 2, 2, 12, 9, 0);
    shape.edge(6, 2, 6, 12, red, red);
    shape.edge(10, 2, 14, 12, 0, red);
    shape.edge(12, 2, 9, 12, 0, red);
    shape.edge(16, 2, 16, 12, 0, red);
    shape.edges.push_back({ 200, 0, CRAFTMICRO_SHAPE_NO_CONTROL, 1, 0 });
    Rasteriser r;
    REQUIRE(r.shape(shape.finish()));
    auto pixels = render(r, W, H);
    for (color8888 c : pixels) {
        // Every pixel is nothing or the one fill
        if (c >> 24) CHECK((c & 0xffffff) == (RED & 0xffffff));
    }
}

TEST_CASE("Rasteriser: the area and the symmetry of a round shape") {
    // Both shapes are the same when mirrored about x = 24 and about y = 20
    struct Round {
        Outline ends;
        Outline controls;
    };
    std::vector<Round> shapes = {
        // Eight curves. Each has its control point between its ends in y, so none is cut
        {
            { { 39, 20 }, { 34.625, 30.625 }, { 24, 35 }, { 13.375, 30.625 }, { 9, 20 }, { 13.375, 9.375 }, { 24, 5 }, { 34.625, 9.375 } },
            { { 39, 26.25 }, { 30.25, 35 }, { 17.75, 35 }, { 9, 26.25 }, { 9, 13.75 }, { 17.75, 5 }, { 30.25, 5 }, { 39, 13.75 } },
        },
        // Four curves. The top and the bottom one are cut at their highest and lowest
        // point, and the two at the sides turn back in x
        {
            { { 34.625, 30.625 }, { 13.375, 30.625 }, { 13.375, 9.375 }, { 34.625, 9.375 } },
            { { 24, 41.25 }, { 2.75, 20 }, { 24, -1.25 }, { 45.25, 20 } },
        },
        // Small: 3 pixels wide, with its middle on a pixel corner
        {
            { { 25.5, 20 }, { 24, 21.5 }, { 22.5, 20 }, { 24, 18.5 } },
            { { 25.5, 21.5 }, { 22.5, 21.5 }, { 22.5, 18.5 }, { 25.5, 18.5 } },
        },
    };
    for (size_t i = 0; i < shapes.size(); i++) {
        CAPTURE(i);
        TestShape shape;
        uint8_t red = shape.fill(RED);
        shape.arcs(shapes[i].ends, shapes[i].controls, red);
        Rasteriser r;
        REQUIRE(r.shape(shape.finish()));
        auto pixels = render(r, W, H);

        // The chords are inside the curves by up to 1/32 pixel, which makes the area
        // smaller by less than 1/32 pixel for each pixel of outline
        double area = areaOfArcs(shapes[i].ends, shapes[i].controls);
        double sum = alphaSum(pixels);
        CHECK(sum <= area + 0.25);
        CHECK(sum >= area * 0.995 - 0.25);

        for (int y = 0; y < H; y++) {
            for (int x = 0; x < W; x++) {
                CAPTURE(x, y);
                int a = (int)(pixels[y * W + x] >> 24);
                // The steps along a curve are rounded, so a mirrored pixel can differ a little
                CHECK(abs(a - (int)(pixels[y * W + (W - 1 - x)] >> 24)) <= 2);
                CHECK(abs(a - (int)(pixels[(H - 1 - y) * W + x] >> 24)) <= 2);
            }
        }
        // The middle is inside and the corners of the picture are outside
        CHECK(pixels[20 * W + 24] == RED);
        CHECK(pixels[0] == 0);
    }
}

TEST_CASE("Rasteriser: a curve shared by two fills leaves no gap") {
    // A box with a curve from its top left corner to its bottom right corner
    TestShape shape;
    uint8_t red = shape.fill(RED);
    uint8_t blue = shape.fill(BLUE);
    shape.edge(4.5, 3.25, 40.5, 3.25, 0, red);
    shape.edge(40.5, 3.25, 40.5, 30.75, 0, red);
    shape.edge(4.5, 3.25, 4.5, 30.75, blue, 0);
    shape.edge(4.5, 30.75, 40.5, 30.75, blue, 0);
    // The curve goes down the display: red is at larger x, which is its left
    shape.curve(4.5, 3.25, 38.25, 6.5, 40.5, 30.75, red, blue);
    Rasteriser r;
    REQUIRE(r.shape(shape.finish()));
    auto pixels = render(r, W, H);
    int mixed = 0;
    for (int y = 4; y < 30; y++) {
        for (int x = 5; x < 40; x++) {
            CAPTURE(x, y);
            color8888 c = pixels[y * W + x];
            CHECK((c >> 24) == 255);
            if (c != RED && c != BLUE) {
                mixed++;
                CHECK((int)((c >> 16) & 0xff) + (int)(c & 0xff) == 255);
            }
        }
    }
    CHECK(mixed > 20);
    CHECK(pixels[6 * W + 36] == RED);
    CHECK(pixels[26 * W + 8] == BLUE);
    CHECK(alphaSum(pixels) == Approx(36 * 27.5).margin(0.25));
}

TEST_CASE("Rasteriser: the flat icon against the importer's pictures") {
    for (int i = 0; i < shape_reference_count; i++) {
        const ShapeReference& reference = *shape_references[i];
        CAPTURE(reference.name);
        Rasteriser r;
        REQUIRE(r.shape(&craftmicro_icon_flat));
        Matrix m;
        m.a = reference.matrix[0];
        m.b = reference.matrix[1];
        m.c = reference.matrix[2];
        m.d = reference.matrix[3];
        m.tx = reference.matrix[4];
        m.ty = reference.matrix[5];
        REQUIRE(r.transform(&m));
        auto pixels = render(r, reference.width, reference.height);
        auto expected = shapeReferencePixels(reference);
        REQUIRE(expected.size() == pixels.size());
        ShapeDifference d = shapeDifference(pixels, expected, reference.width);
        CAPTURE(d.largest, d.x, d.y, d.over8);
        // The rasteriser rounds every point to 1/16 pixel after the matrix and draws curves
        // as chords up to 1/32 pixel from the curve; the importer does neither. 1/32 pixel
        // of a whole pixel side is 8 of 255, and the two can add up in one pixel. Measured
        // on 30 December 2026: the largest difference was 16, 13 and 13, and 65, 15 and 36
        // pixels differed by more than 8
        CHECK(d.largest <= 20);
        CHECK(d.over8 <= 100);
    }
}

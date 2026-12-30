#include "catch.hpp"
#include <cmath>
#include <utility>
#include <vector>
#include "graphics/Rasteriser.h"
#include "resources/craftmicro_icon.h"
#include "resources/craftmicro_icon_flat.h"
#include "resources/craftmicro_icon_stroke.h"
#include "resources/craftmicro_logo.h"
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
        std::vector<ShapeGradientData> gradients;
        std::vector<std::vector<ShapeGradientStopData>> stops;
        ShapeData data;

        TestShape() {
            fills.push_back({ 0, 0, 0, 0 });
        }

        // A gradient fill. The matrix (a, b, c, d, tx, ty) converts a position in the shape,
        // in pixels, to a position in the gradient
        uint8_t gradient(ShapeFillType type, const std::vector<float_t>& matrix, const std::vector<ShapeGradientStopData>& gradientStops) {
            ShapeGradientData g = {};
            for (int i = 0; i < 6; i++) g.matrix[i] = matrix[i];
            g.stopCount = (uint16_t)gradientStops.size();
            gradients.push_back(g);
            stops.push_back(gradientStops);
            uint8_t opaque = 1;
            for (const ShapeGradientStopData& stop : gradientStops) {
                if ((stop.color >> 24) != 255) opaque = 0;
            }
            fills.push_back({ (uint8_t)type, opaque, (uint16_t)(gradients.size() - 1), 0 });
            return (uint8_t)(fills.size() - 1);
        }

        // A linear gradient that starts at x0, y0 and ends at x1, y1
        uint8_t linear(double x0, double y0, double x1, double y1, const std::vector<ShapeGradientStopData>& gradientStops) {
            double dx = x1 - x0, dy = y1 - y0;
            double length2 = dx * dx + dy * dy;
            return gradient(ShapeFillType::Linear, { (float_t)(dx / length2), 0, (float_t)(dy / length2), 0,
                (float_t)(-(x0 * dx + y0 * dy) / length2), 0 }, gradientStops);
        }

        // A radial gradient around cx, cy whose last ring is an ellipse with the radii rx and ry
        uint8_t radial(double cx, double cy, double rx, double ry, const std::vector<ShapeGradientStopData>& gradientStops) {
            return gradient(ShapeFillType::Radial, { (float_t)(1 / rx), 0, 0, (float_t)(1 / ry),
                (float_t)(-cx / rx), (float_t)(-cy / ry) }, gradientStops);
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
            for (size_t i = 0; i < gradients.size(); i++) gradients[i].stops = stops[i].data();
            data.gradientCount = (uint16_t)gradients.size();
            data.gradients = gradients.empty() ? nullptr : gradients.data();
            return &data;
        }
    };

    // From black at the start to white at the end: the gray level of a pixel is the
    // entry of the gradient's table that the pixel reads
    const std::vector<ShapeGradientStopData> BLACK_TO_WHITE = { { 0, 0xff000000 }, { 65535, 0xffffffff } };

    // The entry of a table of 256 colors for a position along a gradient
    int entryAt(double position) {
        int entry = (int)floor(position * 255 + 0.5);
        return entry < 0 ? 0 : (entry > 255 ? 255 : entry);
    }

    // The largest difference of a channel between a pixel and an opaque gray
    int grayDifference(color8888 c, int gray) {
        int worst = abs((int)(c >> 24) - 255);
        for (int shift = 0; shift < 24; shift += 8) {
            int d = abs((int)((c >> shift) & 0xff) - gray);
            if (d > worst) worst = d;
        }
        return worst;
    }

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
                // An edge that starts above the first line is placed as a sweep from the
                // top places it, so every pixel is the same
                CHECK(line == std::vector<color8888>(whole.begin() + y * W, whole.begin() + (y + 1) * W));
            }
        }
    }
}

TEST_CASE("Rasteriser: a sweep that starts at any line gives the pixels of a sweep from the top") {
    // Long edges and curves at many angles: the flat icon, and the icon with its background
    for (const ShapeData* data : { &craftmicro_icon_flat, &craftmicro_icon }) {
        for (int angle = -40; angle <= 40; angle += 10) {
            CAPTURE(data->gradientCount, angle);
            Rasteriser r;
            REQUIRE(r.shape(data));
            Matrix m;
            float_t c = (float_t)cos(angle * 3.14159265358979 / 180), sn = (float_t)sin(angle * 3.14159265358979 / 180);
            m.a = (float_t)0.3 * c;
            m.b = (float_t)0.3 * sn;
            m.c = (float_t)-0.3 * sn;
            m.d = (float_t)0.3 * c;
            m.tx = (float_t)0.3;
            m.ty = (float_t)0.7;
            REQUIRE(r.transform(&m));
            int width = r.x2() - r.x() + 1;
            std::vector<std::vector<color8888>> whole;
            std::vector<color8888> line(width);
            for (int y = r.y(); y <= r.y2(); y++) {
                r.beginLine((int16_t)y);
                r.renderSpan(r.x(), (int16_t)width, line.data());
                whole.push_back(line);
            }
            int wrong = 0;
            for (int start = r.y() + 1; start < r.y2(); start += 5) {
                // A line far away first, so that the sweep does not continue from the last one
                r.beginLine(r.y2());
                for (int y = start; y < start + 4 && y <= r.y2(); y++) {
                    r.beginLine((int16_t)y);
                    r.renderSpan(r.x(), (int16_t)width, line.data());
                    if (line != whole[y - r.y()]) wrong++;
                }
            }
            CHECK(wrong == 0);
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

        // The chords are inside the curves by up to 1/8 pixel, which makes the area
        // smaller by less than 1/8 pixel for each pixel of outline. Measured on 30
        // December 2026: 0.6% smaller for the two large shapes
        double area = areaOfArcs(shapes[i].ends, shapes[i].controls);
        double sum = alphaSum(pixels);
        CHECK(sum <= area + 0.25);
        CHECK(sum >= area * 0.99 - 0.25);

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
        // The rasteriser rounds every point to 1/16 pixel after the matrix, which moves
        // an edge by up to 1/32 pixel, and draws curves as chords up to 1/8 pixel from
        // the curve; the importer does neither. Of a whole pixel side, 1/32 pixel is 8 of
        // 255 and 1/8 pixel is 32, and the two can add up in one pixel. Measured on 30
        // December 2026: the largest difference was 28 to 34, and 106 to 172 pixels
        // differed by more than 8. (With chords up to 1/32 pixel from the curve, as the
        // rasteriser drew until that day: 13 to 16, and 15 to 65 pixels)
        CHECK(d.largest <= 44);
        CHECK(d.over8 <= 220);
    }
}

TEST_CASE("Rasteriser: a linear gradient") {
    TestShape shape;
    // From x = 10 to x = 30. The rectangle is wider than the gradient on both sides
    uint8_t fill = shape.linear(10, 0, 30, 0, BLACK_TO_WHITE);
    shape.polygon({ { 2, 2 }, { 42, 2 }, { 42, 12 }, { 2, 12 } }, fill);
    Rasteriser r;
    REQUIRE(r.shape(shape.finish()));
    auto pixels = render(r, W, H);
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            CAPTURE(x, y);
            color8888 c = pixels[y * W + x];
            if (x < 2 || x >= 42 || y < 2 || y >= 12) {
                CHECK(c == 0);
                continue;
            }
            // The color of a pixel is the color at its centre
            int gray = entryAt((x + 0.5 - 10) / 20);
            CHECK(grayDifference(c, gray) <= 1);
            // Before the start and after the end the color stays
            if (x < 10) CHECK(c == 0xff000000);
            if (x >= 30) CHECK(c == 0xffffffff);
        }
    }
    // The middle of the gradient is neither end
    CHECK(grayDifference(pixels[5 * W + 20], 134) <= 1);

    SECTION("At an angle") {
        TestShape slanted;
        // From (8, 4) to (32, 22): the position of a point is its distance along that line
        fill = slanted.linear(8, 4, 32, 22, BLACK_TO_WHITE);
        slanted.polygon({ { 0, 0 }, { 48, 0 }, { 48, 40 }, { 0, 40 } }, fill);
        Rasteriser a;
        REQUIRE(a.shape(slanted.finish()));
        auto slantedPixels = render(a, W, H);
        for (int y = 0; y < H; y++) {
            for (int x = 0; x < W; x++) {
                CAPTURE(x, y);
                double t = ((x + 0.5 - 8) * 24 + (y + 0.5 - 4) * 18) / (24 * 24 + 18 * 18);
                CHECK(grayDifference(slantedPixels[y * W + x], entryAt(t)) <= 1);
            }
        }
    }
}

TEST_CASE("Rasteriser: stops of a gradient") {
    SECTION("Three stops") {
        TestShape shape;
        uint8_t fill = shape.linear(0, 0, 40, 0, { { 0, RED }, { 16384, GREEN }, { 65535, BLUE } });
        shape.polygon({ { 0, 0 }, { 48, 0 }, { 48, 4 }, { 0, 4 } }, fill);
        Rasteriser r;
        REQUIRE(r.shape(shape.finish()));
        auto pixels = render(r, W, H);
        // Pixel 0 has its centre at 0.5 of 40, which is 1/20 of the way to the second stop
        CHECK(abs((int)((pixels[0] >> 16) & 0xff) - 242) <= 3);
        CHECK(abs((int)((pixels[0] >> 8) & 0xff) - 13) <= 3);
        // Pixel 9 has its centre at 9.5 of 40, just before the second stop at a quarter
        CHECK(((pixels[9] >> 8) & 0xff) > 230);
        CHECK(((pixels[9] >> 16) & 0xff) < 25);
        // Pixel 24 has its centre at 24.5 of 40, which is 0.483 of the way from the second
        // stop to the third
        color8888 c = pixels[24];
        CHECK(abs((int)((c >> 8) & 0xff) - 132) <= 3);
        CHECK(abs((int)(c & 0xff) - 123) <= 3);
        CHECK(((c >> 16) & 0xff) == 0);
        CHECK(pixels[40] == BLUE);
        CHECK(pixels[47] == BLUE);
    }

    SECTION("Two stops at one position make a step") {
        TestShape shape;
        uint8_t fill = shape.linear(0, 0, 40, 0, { { 0, RED }, { 32768, RED }, { 32768, BLUE }, { 65535, BLUE } });
        shape.polygon({ { 0, 0 }, { 48, 0 }, { 48, 4 }, { 0, 4 } }, fill);
        Rasteriser r;
        REQUIRE(r.shape(shape.finish()));
        auto pixels = render(r, W, H);
        for (int x = 0; x < W; x++) {
            CAPTURE(x);
            CHECK(pixels[x] == (x < 20 ? RED : BLUE));
        }
    }

    SECTION("One stop is one color") {
        TestShape shape;
        uint8_t fill = shape.linear(0, 0, 40, 0, { { 30000, GREEN } });
        shape.polygon({ { 0, 0 }, { 48, 0 }, { 48, 4 }, { 0, 4 } }, fill);
        Rasteriser r;
        REQUIRE(r.shape(shape.finish()));
        auto pixels = render(r, W, H);
        for (int x = 0; x < W; x++) CHECK(pixels[x] == GREEN);
    }

    SECTION("A gradient that is much shorter than a pixel") {
        TestShape shape;
        uint8_t fill = shape.linear(20.2, 0, 20.2001, 0, BLACK_TO_WHITE);
        shape.polygon({ { 0, 0 }, { 48, 0 }, { 48, 4 }, { 0, 4 } }, fill);
        Rasteriser r;
        REQUIRE(r.shape(shape.finish()));
        auto pixels = render(r, W, H);
        for (int x = 0; x < W; x++) {
            CAPTURE(x);
            // The centre of pixel 19 is at 19.5, before the gradient, and that of pixel 20 after it
            CHECK(pixels[x] == (x < 20 ? 0xff000000 : 0xffffffff));
        }
    }
}

TEST_CASE("Rasteriser: a radial gradient with rings that are ellipses") {
    TestShape shape;
    // The centre of the gradient is the centre of pixel (24, 20). The last ring is 20 pixels
    // wide and 10 pixels high from the centre
    uint8_t fill = shape.radial(24.5, 20.5, 20, 10, BLACK_TO_WHITE);
    shape.polygon({ { 0, 0 }, { 48, 0 }, { 48, 40 }, { 0, 40 } }, fill);
    Rasteriser r;
    REQUIRE(r.shape(shape.finish()));
    auto pixels = render(r, W, H);
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            CAPTURE(x, y);
            double dx = (x - 24) / 20.0, dy = (y - 20) / 10.0;
            CHECK(grayDifference(pixels[y * W + x], entryAt(sqrt(dx * dx + dy * dy))) <= 1);
        }
    }
    CHECK(pixels[20 * W + 24] == 0xff000000);
    // 8 pixels to the right is the same ring as 4 pixels down
    CHECK(pixels[20 * W + 32] == pixels[24 * W + 24]);
    CHECK(grayDifference(pixels[20 * W + 32], 102) <= 1);
    // After the last ring the color stays
    CHECK(pixels[20 * W + 45] == 0xffffffff);
    CHECK(pixels[31 * W + 24] == 0xffffffff);
    CHECK(pixels[0] == 0xffffffff);
}

TEST_CASE("Rasteriser: a gradient follows the matrix of the shape") {
    TestShape shape;
    // 20 x 10 pixels around the origin, with the gradient along its length
    uint8_t fill = shape.linear(-10, 0, 10, 0, BLACK_TO_WHITE);
    shape.polygon({ { -10, -5 }, { 10, -5 }, { 10, 5 }, { -10, 5 } }, fill);
    Rasteriser r;
    REQUIRE(r.shape(shape.finish()));

    SECTION("Turned by a quarter and twice the size") {
        // x of the shape goes down the display: 40 lines from y = 0, 20 pixels wide from x = 14
        Matrix m;
        m.a = 0;
        m.b = 2;
        m.c = -2;
        m.d = 0;
        m.tx = 24;
        m.ty = 20;
        REQUIRE(r.transform(&m));
        auto pixels = render(r, W, H);
        for (int y = 0; y < H; y++) {
            for (int x = 0; x < W; x++) {
                CAPTURE(x, y);
                if (x < 14 || x >= 34) CHECK(pixels[y * W + x] == 0);
                else CHECK(grayDifference(pixels[y * W + x], entryAt((y + 0.5) / 40)) <= 1);
            }
        }
    }

    SECTION("Mirrored") {
        Matrix m;
        m.a = -1;
        m.tx = 24;
        m.ty = 20;
        REQUIRE(r.transform(&m));
        auto pixels = render(r, W, H);
        for (int x = 14; x < 34; x++) {
            CAPTURE(x);
            // The start of the gradient is now on the right, at x = 34
            CHECK(grayDifference(pixels[20 * W + x], entryAt((34 - (x + 0.5)) / 20)) <= 1);
        }
    }

    SECTION("A matrix that makes the shape flat draws nothing") {
        Matrix m;
        m.a = 0;
        m.d = 0;
        REQUIRE(r.transform(&m));
        for (color8888 c : render(r, W, H)) CHECK(c == 0);
    }

    SECTION("A radial gradient scaled by different amounts") {
        TestShape round;
        fill = round.radial(0, 0, 10, 10, BLACK_TO_WHITE);
        round.polygon({ { -12, -12 }, { 12, -12 }, { 12, 12 }, { -12, 12 } }, fill);
        Rasteriser a;
        REQUIRE(a.shape(round.finish()));
        // Twice as wide and half as high, with the centre at the centre of pixel (24, 20)
        Matrix m;
        m.a = 2;
        m.d = 0.5;
        m.tx = 24.5;
        m.ty = 20.5;
        REQUIRE(a.transform(&m));
        auto pixels = render(a, W, H);
        for (int y = 15; y < 26; y++) {
            for (int x = 1; x < 48; x++) {
                CAPTURE(x, y);
                double dx = (x - 24) / 20.0, dy = (y - 20) / 5.0;
                CHECK(grayDifference(pixels[y * W + x], entryAt(sqrt(dx * dx + dy * dy))) <= 1);
            }
        }
    }
}

TEST_CASE("Rasteriser: a gradient with alpha, and at an edge") {
    TestShape shape;
    // Red from transparent to opaque. The last line of the rectangle is half covered
    uint8_t fill = shape.linear(0, 0, 40, 0, { { 0, 0x00ff0000 }, { 65535, 0xffff0000 } });
    shape.polygon({ { 0, 2 }, { 40, 2 }, { 40, 11.5 }, { 0, 11.5 } }, fill);
    Rasteriser r;
    REQUIRE(r.shape(shape.finish()));
    auto pixels = render(r, W, H);
    for (int x = 0; x < 40; x++) {
        CAPTURE(x);
        int alpha = entryAt((x + 0.5) / 40);
        color8888 c = pixels[5 * W + x];
        CHECK(abs((int)(c >> 24) - alpha) <= 1);
        if (c >> 24) CHECK((c & 0xffffff) == 0xff0000);
        c = pixels[11 * W + x];
        CHECK(abs((int)(c >> 24) - alpha / 2) <= 1);
        if (c >> 24) CHECK((c & 0xffffff) == 0xff0000);
    }

    SECTION("An edge between a gradient and a color") {
        TestShape two;
        uint8_t gray = two.linear(0, 0, 0, 20, BLACK_TO_WHITE);
        uint8_t red = two.fill(RED);
        // The edge between the two fills is in the middle of the pixels of column 10
        two.edge(10.5, 0, 10.5, 20, red, gray);
        two.edge(0, 20, 0, 0, 0, gray);
        two.edge(20, 0, 20, 20, 0, red);
        Rasteriser a;
        REQUIRE(a.shape(two.finish()));
        auto twoPixels = render(a, W, H);
        for (int y = 0; y < 20; y++) {
            CAPTURE(y);
            int level = entryAt((y + 0.5) / 20);
            CHECK(grayDifference(twoPixels[y * W + 5], level) <= 1);
            CHECK(twoPixels[y * W + 15] == RED);
            // Half of the gradient and half red
            color8888 c = twoPixels[y * W + 10];
            CHECK((c >> 24) == 255);
            CHECK(abs((int)((c >> 16) & 0xff) - (255 + level) / 2) <= 1);
            CHECK(abs((int)((c >> 8) & 0xff) - level / 2) <= 1);
            CHECK(abs((int)(c & 0xff) - level / 2) <= 1);
        }
    }
}

TEST_CASE("Rasteriser: gradients in layers") {
    Outline box = { { 2.5, 2.5 }, { 29.5, 2.5 }, { 29.5, 21.5 }, { 2.5, 21.5 } };
    Outline triangle = { { 8.25, 5.5 }, { 24.5, 9.75 }, { 12.75, 18.25 } };

    SECTION("A translucent layer over a gradient") {
        TestShape shape;
        uint8_t gray = shape.linear(0, 0, 32, 0, BLACK_TO_WHITE);
        uint8_t half = shape.fill(0x80ff0000);
        shape.polygon(box, gray);
        shape.layer();
        shape.polygon(triangle, half);
        shape.layer();
        Rasteriser r;
        REQUIRE(r.shape(shape.finish()));
        auto pixels = render(r, W, H);
        // Inside the triangle, every pixel of a line has another color below the red
        for (int x = 13; x < 20; x++) {
            CAPTURE(x);
            int level = entryAt((x + 0.5) / 32);
            color8888 c = pixels[12 * W + x];
            CHECK((c >> 24) == 255);
            CHECK(abs((int)((c >> 16) & 0xff) - (255 * 128 + level * 127) / 255) <= 2);
            CHECK(abs((int)((c >> 8) & 0xff) - level * 127 / 255) <= 2);
            CHECK(abs((int)(c & 0xff) - level * 127 / 255) <= 2);
        }
        CHECK(grayDifference(pixels[4 * W + 4], entryAt(4.5 / 32)) <= 1);
    }

    SECTION("A gradient with alpha over a color") {
        TestShape shape;
        uint8_t green = shape.fill(GREEN);
        uint8_t fade = shape.linear(0, 0, 32, 0, { { 0, 0x00ff0000 }, { 65535, 0xffff0000 } });
        shape.polygon(box, green);
        shape.layer();
        shape.polygon(triangle, fade);
        shape.layer();
        Rasteriser r;
        REQUIRE(r.shape(shape.finish()));
        auto pixels = render(r, W, H);
        for (int x = 13; x < 20; x++) {
            CAPTURE(x);
            int alpha = entryAt((x + 0.5) / 32);
            color8888 c = pixels[12 * W + x];
            CHECK((c >> 24) == 255);
            CHECK(abs((int)((c >> 16) & 0xff) - alpha) <= 2);
            CHECK(abs((int)((c >> 8) & 0xff) - (255 - alpha)) <= 2);
            CHECK((c & 0xff) == 0);
        }
        CHECK(pixels[4 * W + 4] == GREEN);
    }

    SECTION("Edges of the lower layer under an opaque gradient are hidden") {
        TestShape plain;
        uint8_t green = plain.fill(GREEN);
        uint8_t gray = plain.linear(8, 0, 25, 0, BLACK_TO_WHITE);
        plain.polygon(box, green);
        plain.layer();
        plain.polygon(triangle, gray);
        plain.layer();

        // The same with a box of the lower layer that ends inside the triangle
        Outline inner = { { 12.5, 9.5 }, { 16.5, 9.5 }, { 16.5, 13.5 }, { 12.5, 13.5 } };
        TestShape hidden;
        green = hidden.fill(GREEN);
        uint8_t blue = hidden.fill(BLUE);
        gray = hidden.linear(8, 0, 25, 0, BLACK_TO_WHITE);
        hidden.polygon(box, green);
        hidden.polygon(inner, blue, green);
        hidden.layer();
        hidden.polygon(triangle, gray);
        hidden.layer();

        Rasteriser a, b;
        REQUIRE(a.shape(plain.finish()));
        REQUIRE(b.shape(hidden.finish()));
        auto pixelsA = render(a, W, H);
        CHECK(pixelsA == render(b, W, H));
        CHECK(grayDifference(pixelsA[12 * W + 14], entryAt((14.5 - 8) / 17)) <= 1);
    }
}

TEST_CASE("Rasteriser: a pixel of a gradient does not depend on the run it is written in") {
    for (int kind = 0; kind < 2; kind++) {
        CAPTURE(kind);
        TestShape shape;
        std::vector<ShapeGradientStopData> stops = { { 0, 0xff102030 }, { 20000, 0x80f0e010 }, { 65535, 0xff0040ff } };
        uint8_t fill = kind ? shape.radial(21.3, 17.7, 23.1, 12.9, stops) : shape.linear(3.3, 1.7, 40.1, 30.9, stops);
        uint8_t red = shape.fill(RED);
        shape.polygon({ { 1.5, 1.25 }, { 44.75, 3.5 }, { 40.25, 36.5 }, { 4.5, 30.25 } }, fill);
        shape.polygon({ { 20, 10 }, { 26, 12 }, { 22, 20 } }, red, fill);
        Rasteriser r;
        REQUIRE(r.shape(shape.finish()));
        Matrix m;
        m.a = 0.93f;
        m.b = 0.21f;
        m.c = -0.17f;
        m.d = 0.88f;
        m.tx = 6.3f;
        m.ty = 1.9f;
        REQUIRE(r.transform(&m));
        auto whole = render(r, W, H);
        // Runs of other lengths, which start at other pixels
        for (int length : { 1, 3, 7, 16 }) {
            CAPTURE(length);
            std::vector<color8888> parts(W * H, 0);
            for (int y = 0; y < H; y++) {
                r.beginLine((int16_t)y);
                for (int x = (y * 5) % length - length; x < W; x += length) {
                    int from = x < 0 ? 0 : x;
                    int to = x + length > W ? W : x + length;
                    if (to > from) r.renderSpan((int16_t)from, (int16_t)(to - from), &parts[y * W + from]);
                }
            }
            CHECK(parts == whole);
        }
        // A line drawn again after other lines
        std::vector<color8888> again(W);
        r.beginLine(30);
        r.beginLine(12);
        r.renderSpan(0, W, again.data());
        CHECK(again == std::vector<color8888>(whole.begin() + 12 * W, whole.begin() + 13 * W));
    }
}

TEST_CASE("Rasteriser: gradient data that is not valid is refused") {
    TestShape shape;
    uint8_t fill = shape.linear(0, 0, 10, 0, BLACK_TO_WHITE);
    shape.polygon({ { 0, 0 }, { 10, 0 }, { 10, 10 }, { 0, 10 } }, fill);
    Rasteriser r;
    REQUIRE(r.shape(shape.finish()));

    SECTION("A fill that names a gradient that does not exist") {
        shape.fills[fill].gradient = 1;
        CHECK_FALSE(r.shape(shape.finish()));
        CHECK_FALSE(r.isValid());
    }
    SECTION("A kind of fill that does not exist") {
        shape.fills[fill].type = 3;
        CHECK_FALSE(r.shape(shape.finish()));
    }
    SECTION("A gradient without stops") {
        shape.stops[0].clear();
        shape.gradients[0].stopCount = 0;
        CHECK_FALSE(r.shape(shape.finish()));
    }
    SECTION("Gradients are counted but absent") {
        const ShapeData* data = shape.finish();
        ShapeData copy = *data;
        copy.gradients = nullptr;
        CHECK_FALSE(r.shape(&copy));
    }
    SECTION("Positions that are not numbers do not crash") {
        shape.gradients[0].matrix[0] = NAN;
        shape.gradients[0].matrix[4] = INFINITY;
        REQUIRE(r.shape(shape.finish()));
        auto pixels = render(r, W, H);
        CHECK((pixels[5 * W + 5] >> 24) == 255);
    }
}

TEST_CASE("Rasteriser: the icon with a gradient against the importer's pictures") {
    for (int i = 0; i < gradient_reference_count; i++) {
        const ShapeReference& reference = *gradient_references[i];
        CAPTURE(reference.name);
        Rasteriser r;
        REQUIRE(r.shape(&craftmicro_icon));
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
        // The limits are those of the flat icon: the differences are at the edges. Inside
        // the gradient, the color of a pixel comes from a table of 256 colors, where the
        // importer calculates it from the stops
        CHECK(d.largest <= 44);
        CHECK(d.over8 <= 220);
        // Away from the edges, a pixel of the gradient differs by at most 1 of 255. Such a
        // pixel has a color between those of the first and the last stop, and the four
        // pixels next to it have nearly the same color
        auto inGradient = [&](int x, int y) {
            color8888 e = expected[y * reference.width + x];
            uint32_t red = (e >> 16) & 0xff, green = (e >> 8) & 0xff, blue = e & 0xff;
            return (e >> 24) == 255 && red >= 78 && red <= 129 && red > green && green > blue;
        };
        auto channelDifference = [](color8888 a, color8888 b) {
            int worst = 0;
            for (int shift = 0; shift < 32; shift += 8) {
                int diff = abs((int)((a >> shift) & 0xff) - (int)((b >> shift) & 0xff));
                if (diff > worst) worst = diff;
            }
            return worst;
        };
        int checked = 0, wrong = 0;
        for (int y = 1; y < reference.height - 1; y++) {
            for (int x = 1; x < reference.width - 1; x++) {
                color8888 e = expected[y * reference.width + x];
                bool inside = inGradient(x, y);
                const int next[4][2] = { { -1, 0 }, { 1, 0 }, { 0, -1 }, { 0, 1 } };
                for (int n = 0; n < 4 && inside; n++) {
                    int nx = x + next[n][0], ny = y + next[n][1];
                    inside = inGradient(nx, ny) && channelDifference(e, expected[ny * reference.width + nx]) <= 3;
                }
                if (!inside) continue;
                checked++;
                if (channelDifference(pixels[y * reference.width + x], e) > 1) wrong++;
            }
        }
        CAPTURE(checked, wrong);
        CHECK(checked > 1000);
        CHECK(wrong == 0);
    }
}

TEST_CASE("Rasteriser: the bands hold every pixel that is drawn") {
    const ShapeData* data = GENERATE(&craftmicro_icon_flat, &craftmicro_icon_stroke, &craftmicro_logo);
    CAPTURE(data->pointCount);
    Rasteriser r;
    REQUIRE(r.shape(data));
    const int PW = 420, PH = 420;
    long boundsPixels = 0, bandPixels = 0;
    for (int step = 0; step < 40; step++) {
        CAPTURE(step);
        double angle = step * 9.37 * 3.14159265358979 / 180;
        double scale = 0.35 + 0.02 * (step % 23);
        Matrix m;
        m.a = (float_t)(cos(angle) * scale);
        m.b = (float_t)(sin(angle) * scale);
        m.c = (float_t)(-sin(angle) * scale);
        m.d = (float_t)(cos(angle) * scale);
        // Some are mirrored
        if (step % 5 == 0) {
            m.a = -m.a;
            m.b = -m.b;
        }
        m.tx = (float_t)(210 + 0.37 * step);
        m.ty = (float_t)(210 - 0.21 * step);
        REQUIRE(r.transform(&m));
        REQUIRE(r.y() >= 0);
        REQUIRE(r.y2() < PH);
        auto pixels = render(r, PW, PH);
        for (int height : { 8, 16, 32, 64 }) {
            CAPTURE(height);
            // The first band starts on a line that is a multiple of the height, as Shape asks for
            int first = (r.y() / height) * height;
            int count = (r.y2() - first) / height + 1;
            std::vector<int16_t> left(count), right(count);
            uint8_t shift = 0;
            while ((1 << shift) < height) shift++;
            r.bands((int16_t)first, shift, (uint8_t)count, left.data(), right.data());
            int outside = 0;
            for (int y = 0; y < PH; y++) {
                for (int x = 0; x < PW; x++) {
                    if (!(pixels[y * PW + x] >> 24)) continue;
                    int band = (y - first) / height;
                    if (y < first || band >= count || x < left[band] || x > right[band]) outside++;
                }
            }
            CHECK(outside == 0);
            for (int b = 0; b < count; b++) {
                if (right[b] < left[b]) continue;
                CHECK(left[b] >= r.x());
                CHECK(right[b] <= r.x2());
                if (height == 16) {
                    int top = first + b * height, bottom = top + height - 1;
                    if (top < r.y()) top = r.y();
                    if (bottom > r.y2()) bottom = r.y2();
                    bandPixels += (long)(right[b] - left[b] + 1) * (bottom - top + 1);
                }
            }
        }
        boundsPixels += (long)(r.x2() - r.x() + 1) * (r.y2() - r.y() + 1);
    }
    // Over all these angles the bands of 16 lines hold fewer pixels than the bounds
    CAPTURE(boundsPixels, bandPixels);
    CHECK(bandPixels < boundsPixels * 0.85);
}

TEST_CASE("Rasteriser: the bands of a square on its corner follow its sides") {
    // A square with a diagonal of 96 pixels, standing on a corner at (60, 100)
    TestShape shape;
    uint8_t red = shape.fill(RED);
    shape.edge(60, 4, 108, 52, 0, red);
    shape.edge(108, 52, 60, 100, 0, red);
    shape.edge(60, 100, 12, 52, 0, red);
    shape.edge(12, 52, 60, 4, 0, red);
    Rasteriser r;
    REQUIRE(r.shape(shape.finish()));
    REQUIRE(r.transform(nullptr));
    CHECK(r.x() == 12);
    CHECK(r.x2() == 107);
    CHECK(r.y() == 4);
    CHECK(r.y2() == 99);
    int16_t left[13], right[13];
    r.bands(0, 3, 13, left, right);
    // Lines 0 to 7 hold the top corner down to line 7: 4 lines below the corner at y = 4,
    // so the sides are 4 pixels from x = 60 at the bottom of the band. One pixel more
    // is allowed on each side
    CHECK(left[0] <= 56);
    CHECK(left[0] >= 55);
    CHECK(right[0] >= 63);
    CHECK(right[0] <= 64);
    // Lines 48 to 55 hold the widest part
    CHECK(left[6] == 12);
    CHECK(right[6] == 107);
    // Lines 88 to 95: the sides are 12 pixels from x = 60 at the top of the band
    CHECK(left[11] <= 48);
    CHECK(left[11] >= 47);
    CHECK(right[11] >= 71);
    CHECK(right[11] <= 72);
    // Lines 96 to 103 hold the bottom corner from line 96
    CHECK(left[12] <= 56);
    CHECK(left[12] >= 55);
    // A band that the shape does not reach is empty, and so is every band of no shape
    r.bands(104, 3, 2, left, right);
    CHECK(right[0] < left[0]);
    CHECK(right[1] < left[1]);
    Rasteriser none;
    none.bands(0, 3, 2, left, right);
    CHECK(right[0] < left[0]);
}

TEST_CASE("Rasteriser: without antialiasing a pixel has the fill at its centre") {
    SECTION("polygons") {
        // Edges at many slopes. The points are on whole sixteenths of a pixel
        std::vector<Outline> outlines = {
            { { 3.25, 2.1875 }, { 30.6875, 6.4375 }, { 12.125, 33.5625 } },
            { { 2.3125, 1.4375 }, { 7.625, 1.4375 }, { 7.625, 5.6875 }, { 2.3125, 5.6875 } },
            { { 40.5, 3.5 }, { 44.5, 20.25 }, { 36.75, 36.5 }, { 20.25, 38.0625 }, { 33.5, 19.5 } },
        };
        for (size_t i = 0; i < outlines.size(); i++) {
            CAPTURE(i);
            const Outline& outline = outlines[i];
            TestShape shape;
            shape.polygon(outline, shape.fill(RED));
            Rasteriser r;
            REQUIRE(r.shape(shape.finish()));
            r.antialias(false);
            auto pixels = render(r, W, H);
            int inside = 0;
            for (int y = 0; y < H; y++) {
                for (int x = 0; x < W; x++) {
                    CAPTURE(x, y);
                    color8888 pixel = pixels[y * W + x];
                    // No pixel is a mix
                    CHECK((pixel == RED || pixel == 0));
                    // Is the centre inside, and how far is it from the nearest edge?
                    double px = x + 0.5, py = y + 0.5, nearest = 1e9;
                    bool in = false;
                    for (size_t n = 0; n < outline.size(); n++) {
                        const auto& a = outline[n];
                        const auto& b = outline[(n + 1) % outline.size()];
                        if ((a.second > py) != (b.second > py) && px < a.first + (py - a.second) * (b.first - a.first) / (b.second - a.second)) in = !in;
                        double dx = b.first - a.first, dy = b.second - a.second;
                        double t = ((px - a.first) * dx + (py - a.second) * dy) / (dx * dx + dy * dy);
                        t = t < 0 ? 0 : (t > 1 ? 1 : t);
                        double ex = a.first + t * dx - px, ey = a.second + t * dy - py;
                        nearest = std::min(nearest, sqrt(ex * ex + ey * ey));
                    }
                    // A centre on an edge, or nearly, can be on either side
                    if (nearest < 0.02) continue;
                    CHECK(pixel == (in ? RED : (color8888)0));
                    if (in) inside++;
                }
            }
            CHECK(inside > 10);
        }
    }
    SECTION("curves") {
        // A round shape of eight curves about (24, 20), within 0.1 pixel of a circle of radius 15
        TestShape shape;
        shape.arcs(
            { { 39, 20 }, { 34.625, 30.625 }, { 24, 35 }, { 13.375, 30.625 }, { 9, 20 }, { 13.375, 9.375 }, { 24, 5 }, { 34.625, 9.375 } },
            { { 39, 26.25 }, { 30.25, 35 }, { 17.75, 35 }, { 9, 26.25 }, { 9, 13.75 }, { 17.75, 5 }, { 30.25, 5 }, { 39, 13.75 } },
            shape.fill(RED));
        Rasteriser r;
        REQUIRE(r.shape(shape.finish()));
        r.antialias(false);
        auto pixels = render(r, W, H);
        for (int y = 0; y < H; y++) {
            for (int x = 0; x < W; x++) {
                CAPTURE(x, y);
                color8888 pixel = pixels[y * W + x];
                CHECK((pixel == RED || pixel == 0));
                double d = sqrt((x + 0.5 - 24) * (x + 0.5 - 24) + (y + 0.5 - 20) * (y + 0.5 - 20));
                if (d < 14.8) CHECK(pixel == RED);
                if (d > 15.2) CHECK(pixel == 0);
            }
        }
    }
}

TEST_CASE("Rasteriser: without antialiasing, the icons in any part of a line and from any line") {
    for (const ShapeData* data : { &craftmicro_icon_flat, &craftmicro_icon }) {
        for (int angle = -40; angle <= 40; angle += 20) {
            CAPTURE(data->gradientCount, angle);
            Rasteriser r;
            REQUIRE(r.shape(data));
            Matrix m;
            float_t c = (float_t)cos(angle * 3.14159265358979 / 180), sn = (float_t)sin(angle * 3.14159265358979 / 180);
            m.a = (float_t)0.3 * c;
            m.b = (float_t)0.3 * sn;
            m.c = (float_t)-0.3 * sn;
            m.d = (float_t)0.3 * c;
            m.tx = (float_t)0.3;
            m.ty = (float_t)0.7;
            REQUIRE(r.transform(&m));
            int width = r.x2() - r.x() + 1, height = r.y2() - r.y() + 1;
            // With antialiasing, for the comparison
            std::vector<std::vector<color8888>> smooth;
            std::vector<color8888> line(width);
            for (int y = r.y(); y <= r.y2(); y++) {
                r.beginLine((int16_t)y);
                r.renderSpan(r.x(), (int16_t)width, line.data());
                smooth.push_back(line);
            }
            r.antialias(false);
            std::vector<std::vector<color8888>> whole;
            for (int y = r.y(); y <= r.y2(); y++) {
                r.beginLine((int16_t)y);
                r.renderSpan(r.x(), (int16_t)width, line.data());
                whole.push_back(line);
            }
            int mixed = 0, changedInside = 0, different = 0;
            for (int y = 0; y < height; y++) {
                for (int x = 0; x < width; x++) {
                    color8888 pixel = whole[y][x];
                    if (pixel != smooth[y][x]) different++;
                    if (!data->gradientCount) {
                        // The color of one fill, or nothing
                        bool found = (pixel == 0);
                        for (uint16_t f = 1; f < data->fillCount; f++) {
                            if (pixel == data->fills[f].color) found = true;
                        }
                        if (!found) mixed++;
                    }
                    // Where the antialiased picture has one color in a pixel and the four
                    // pixels beside it, no edge is near and the pixel is the same. The
                    // color of a gradient changes from pixel to pixel, so this is for
                    // the flat icon
                    if (!data->gradientCount && x > 0 && y > 0 && x < width - 1 && y < height - 1) {
                        color8888 s = smooth[y][x];
                        if (smooth[y][x - 1] == s && smooth[y][x + 1] == s && smooth[y - 1][x] == s && smooth[y + 1][x] == s && pixel != s) changedInside++;
                    }
                }
            }
            CHECK(mixed == 0);
            CHECK(changedInside == 0);
            // Only pixels on an edge differ. At this size they are about a fifth of the bounds
            CHECK(different > 0);
            CHECK(different < width * height / 3);

            // Any part of a line
            int wrong = 0;
            std::vector<color8888> parts(width);
            for (int y = r.y(); y <= r.y2(); y += 3) {
                r.beginLine((int16_t)y);
                for (int x = 0; x < width; x += 7) {
                    int n = std::min(7, width - x);
                    r.renderSpan((int16_t)(r.x() + x), (int16_t)n, parts.data() + x);
                }
                if (parts != whole[y - r.y()]) wrong++;
            }
            CHECK(wrong == 0);

            // A sweep that starts at any line
            for (int start = r.y() + 1; start < r.y2(); start += 5) {
                r.beginLine(r.y2());
                for (int y = start; y < start + 4 && y <= r.y2(); y++) {
                    r.beginLine((int16_t)y);
                    r.renderSpan(r.x(), (int16_t)width, line.data());
                    if (line != whole[y - r.y()]) wrong++;
                }
            }
            CHECK(wrong == 0);
        }
    }
}

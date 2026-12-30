#include "catch.hpp"
#include <string>
#include <vector>
#include "core/App.h"
#include "display/Box.h"
#include "display/Shape.h"
#include "display/filters/TintFilter.h"
#include "resources/craftmicro_icon.h"
#include "resources/craftmicro_icon_flat.h"
#include "resources/craftmicro_icon_stroke.h"
#include "resources/craftmicro_logo.h"
#include "../graphics/ShapeTestSupport.h"

using namespace craft;

namespace {
    // A display without a framebuffer that records each area that is sent to it
    class AreaDisplay : public Display {
    public:
        int w, h;
        std::vector<uint8_t> pixels;
        std::vector<ClipRect> areas;
        int cursor = 0;
        AreaDisplay(int w, int h) : w(w), h(h) {
            pixelFormat = PixelFormat::RGB888;
            width = w;
            height = h;
            bufferPixels = w;
            pixels.resize(w * h * 3);
        }
        void drawBegin(ClipRect* area) override {
            areas.push_back(*area);
            cursor = 0;
        }
        void drawPixels888(const uint8_t* data, int count) override {
            ClipRect& a = areas.back();
            while (count--) {
                int x = a.x + cursor % a.width;
                int y = a.y + cursor / a.width;
                for (int i = 0; i < 3; i++) pixels[(y * w + x) * 3 + i] = *data++;
                cursor++;
            }
        }
        uint32_t at(int x, int y) {
            uint8_t* p = &pixels[(y * w + x) * 3];
            return (p[0] << 16) | (p[1] << 8) | p[2];
        }
        // The pixels as opaque ARGB
        std::vector<color8888> picture() {
            std::vector<color8888> out(w * h);
            for (int i = 0; i < w * h; i++) out[i] = 0xff000000 | at(i % w, i / w);
            return out;
        }
    };

    const uint32_t RED = 0xff0000, GREEN = 0x00ff00, BLUE = 0x0000ff, GREY = 0x808080;

    struct Scene {
        AreaDisplay display;
        App app;
        Scene(int w, int h) : display(w, h), app(&display) {
            app.stage->backgroundColor(GREY);
            app.update();
        }
        // Render, and return the areas that were sent to the display as "x,y,w,h" separated by spaces
        std::string render() {
            display.areas.clear();
            app.update();
            std::string out;
            for (ClipRect& a : display.areas) {
                if (!out.empty()) out += " ";
                out += std::to_string(a.x) + "," + std::to_string(a.y) + "," + std::to_string(a.width) + "," + std::to_string(a.height);
            }
            return out;
        }
        // true if the display shows what a redraw of everything shows
        bool complete() {
            std::vector<uint8_t> before = display.pixels;
            app.stage->dirty();
            app.update();
            return before == display.pixels;
        }
    };

    // A pixel of a picture drawn over an opaque color
    color8888 over(color8888 pixel, uint32_t background) {
        int a = (int)(pixel >> 24);
        color8888 out = 0xff000000;
        for (int shift = 0; shift < 24; shift += 8) {
            int c = (int)((pixel >> shift) & 0xff), b = (int)((background >> shift) & 0xff);
            out |= (uint32_t)((c * a + b * (255 - a) + 127) / 255) << shift;
        }
        return out;
    }

    // A red box of 10 x 6 pixels with its origin at its top left corner. Each edge has
    // the fill on its right for a person who stands at its start and faces its end
    const ShapePointData boxPoints[] = { { 0, 0 }, { 160, 0 }, { 160, 96 }, { 0, 96 } };
    const ShapeEdgeData boxEdges[] = {
        { 0, 1, CRAFTMICRO_SHAPE_NO_CONTROL, 0, 1 },
        { 1, 2, CRAFTMICRO_SHAPE_NO_CONTROL, 0, 1 },
        { 2, 3, CRAFTMICRO_SHAPE_NO_CONTROL, 0, 1 },
        { 3, 0, CRAFTMICRO_SHAPE_NO_CONTROL, 0, 1 },
    };
    const ShapeLayerData boxLayers[] = { { 0, 4 } };
    const ShapeFillData boxFills[] = {
        { (uint8_t)ShapeFillType::Solid, 0, 0, 0x00000000 },
        { (uint8_t)ShapeFillType::Solid, 1, 0, 0xffff0000 },
    };
    const ShapeData boxShape = { 0, 0, 160, 96, 4, 4, 1, 4, 1, 2, boxPoints, boxEdges, boxLayers, boxFills };

    // The number of pixels of the display that have the color
    int count(AreaDisplay& display, uint32_t color) {
        int n = 0;
        for (int y = 0; y < display.h; y++) {
            for (int x = 0; x < display.w; x++) {
                if (display.at(x, y) == color) n++;
            }
        }
        return n;
    }
}

namespace {
    // Draws a shape as each picture of a set describes, and compares
    void compareWithPictures(const ShapeData* data, const ShapeReference* const* references, int referenceCount);
}

TEST_CASE("Shape: the flat icon scaled, rotated and mirrored against the importer's pictures") {
    compareWithPictures(&craftmicro_icon_flat, shape_references, shape_reference_count);
}

TEST_CASE("Shape: the icon with a gradient scaled, rotated and mirrored against the importer's pictures") {
    compareWithPictures(&craftmicro_icon, gradient_references, gradient_reference_count);
}

TEST_CASE("Shape: the icon with a stroke scaled and rotated against the importer's pictures") {
    compareWithPictures(&craftmicro_icon_stroke, stroke_references, stroke_reference_count);
}

namespace {
void compareWithPictures(const ShapeData* data, const ShapeReference* const* references, int referenceCount) {
    for (int i = 0; i < referenceCount; i++) {
        const ShapeReference& reference = *references[i];
        CAPTURE(reference.name);
        Scene s(reference.width, reference.height);
        Shape* shape = Shape::Create(data);
        shape->position(reference.x, reference.y);
        shape->scale(reference.scaleX, reference.scaleY);
        shape->rotation(reference.rotation);
        s.app.stage->addChild(shape);
        s.render();
        CHECK(shape->isValid());

        auto expected = shapeReferencePixels(reference);
        for (auto& pixel : expected) pixel = over(pixel, GREY);
        ShapeDifference d = shapeDifference(s.display.picture(), expected, reference.width);
        CAPTURE(d.largest, d.x, d.y, d.over8);
        // The same limits as for the rasteriser alone
        CHECK(d.largest <= 44);
        CHECK(d.over8 <= 220);

        // The bounds hold every pixel that is not background, and are not far larger
        ClipRect* bounds = shape->globalBounds;
        int minX = reference.width, minY = reference.height, maxX = -1, maxY = -1;
        for (int y = 0; y < reference.height; y++) {
            for (int x = 0; x < reference.width; x++) {
                if (s.display.at(x, y) == GREY) continue;
                if (x < minX) minX = x;
                if (x > maxX) maxX = x;
                if (y < minY) minY = y;
                if (y > maxY) maxY = y;
            }
        }
        CHECK(bounds->x <= minX);
        CHECK(bounds->y <= minY);
        CHECK(bounds->x2 >= maxX);
        CHECK(bounds->y2 >= maxY);
        // A curve is inside its control point, so the bounds can be larger than the pixels.
        // A shape that is larger than the picture has pixels only inside the picture
        CHECK(max((int)bounds->x, 0) >= minX - 12);
        CHECK(max((int)bounds->y, 0) >= minY - 12);
        CHECK(min((int)bounds->x2, reference.width - 1) <= maxX + 12);
        CHECK(min((int)bounds->y2, reference.height - 1) <= maxY + 12);
        // The stage recycles its children when the scene ends
    }
}
}

TEST_CASE("Shape: a redraw of areas gives the same pixels as a redraw of everything") {
    // The flat icon, and the icon with a gradient: a pixel of a gradient must get the
    // same color in an area that starts at any column
    const ShapeData* data = GENERATE(&craftmicro_icon_flat, &craftmicro_icon);
    CAPTURE(data->gradientCount);
    const int W = 200, H = 160;
    Scene s(W, H);
    Shape* shape = Shape::Create(data);
    shape->position(100, 80);
    shape->scale(0.6);
    shape->rotation(25);
    s.app.stage->addChild(shape);
    s.render();
    std::vector<uint8_t> full = s.display.pixels;
    ClipRect bounds = *shape->globalBounds;
    REQUIRE(bounds.width > 100);
    REQUIRE(bounds.height > 60);

    // Areas in the coordinates of the stage: x, y, w, h. They start at any line and any
    // column of the shape, so the rasteriser must start in the middle of the shape, and
    // some come before the area that was drawn last
    const int areas[][4] = {
        { 60, 100, 50, 30 }, { 120, 40, 40, 20 }, { 100, 79, 1, 1 }, { 30, 60, 140, 1 },
        { 99, 20, 1, 120 }, { 40, 30, 120, 100 }, { 150, 120, 50, 40 }, { 0, 0, 80, 70 },
        { 70, 70, 7, 5 }, { 70, 75, 7, 5 }, { 70, 65, 7, 5 },
    };
    for (const auto& a : areas) {
        CAPTURE(a[0], a[1], a[2], a[3]);
        // Wipe the display, so that only what is drawn now can match
        std::fill(s.display.pixels.begin(), s.display.pixels.end(), 0x55);
        // A dirty area of the stage is in the coordinates of the stage
        s.app.stage->dirty(a[0], a[1], a[2], a[3]);
        CHECK(s.render() == std::to_string(a[0]) + "," + std::to_string(a[1]) + "," + std::to_string(a[2]) + "," + std::to_string(a[3]));
        int wrong = 0;
        for (int y = a[1]; y < a[1] + a[3]; y++) {
            for (int x = a[0]; x < a[0] + a[2]; x++) {
                for (int c = 0; c < 3; c++) {
                    if (s.display.pixels[(y * W + x) * 3 + c] != full[(y * W + x) * 3 + c]) wrong++;
                }
            }
        }
        CHECK(wrong == 0);
    }

    // Several areas in one render: two boxes behind the shape change
    s.display.pixels = full;
    Box* left = Box::Create(bounds.x + 10, bounds.y + 20, 12, 30);
    Box* right = Box::Create(bounds.x2 - 20, bounds.y2 - 40, 12, 30);
    left->color = GREEN;
    right->color = BLUE;
    s.app.stage->addChildBefore(left, shape);
    s.app.stage->addChildBefore(right, shape);
    s.render();
    CHECK(s.display.areas.size() == 2);
    CHECK(s.complete());
    left->color = BLUE;
    left->dirty();
    right->color = GREEN;
    right->dirty();
    s.render();
    CHECK(s.display.areas.size() == 2);
    CHECK(s.complete());
}

TEST_CASE("Shape: a move by whole pixels moves every pixel") {
    const ShapeData* data = GENERATE(&craftmicro_icon_flat, &craftmicro_icon);
    CAPTURE(data->gradientCount);
    const int W = 120, H = 100;
    Scene s(W, H);
    Shape* shape = Shape::Create(data);
    shape->scale(0.25);
    shape->rotation(-15);
    shape->position(50.3, 40.7);
    s.app.stage->addChild(shape);
    s.render();
    auto before = s.display.picture();
    ClipRect old = *shape->globalBounds;

    shape->position(50.3 + 9, 40.7 - 6);
    s.render();
    auto after = s.display.picture();
    CHECK(shape->globalBounds->x == old.x + 9);
    CHECK(shape->globalBounds->y == old.y - 6);
    CHECK(shape->globalBounds->width == old.width);
    CHECK(shape->globalBounds->height == old.height);
    int wrong = 0;
    for (int y = 6; y < H; y++) {
        for (int x = 0; x < W - 9; x++) {
            if (after[(y - 6) * W + x + 9] != before[y * W + x]) { wrong++; printf("DEBUG %d %d: %08x %08x bounds %d %d\n", x, y, (unsigned)before[y * W + x], (unsigned)after[(y - 6) * W + x + 9], old.x, old.y); }
        }
    }
    CHECK(wrong == 0);
    CHECK(s.complete());

    // A move that puts the top of the shape above the display: the sweep then starts
    // below the top of the edges, and every pixel is still the same
    shape->position(50.3 + 9, 40.7 - 26);
    s.render();
    auto higher = s.display.picture();
    wrong = 0;
    for (int y = 26; y < H; y++) {
        for (int x = 0; x < W - 9; x++) {
            if (higher[(y - 26) * W + x + 9] != before[y * W + x]) wrong++;
        }
    }
    CHECK(wrong == 0);
    shape->position(50.3 + 9, 40.7 - 6);
    s.render();

    // A move by a part of a pixel changes the pixels at the edges
    shape->position(50.3 + 9.5, 40.7 - 6);
    s.render();
    CHECK(s.display.picture() != after);
    CHECK(s.complete());
}

TEST_CASE("Shape: position, origin, alpha and children") {
    Scene s(40, 30);
    Shape* shape = Shape::Create(&boxShape);
    CHECK(shape->data() == &boxShape);
    CHECK(shape->width() == 10);
    CHECK(shape->height() == 6);
    shape->position(5, 4);
    s.app.stage->addChild(shape);
    CHECK(s.render() == "5,4,10,6");
    CHECK(count(s.display, RED) == 60);
    CHECK(s.display.at(5, 4) == RED);
    CHECK(s.display.at(14, 9) == RED);
    CHECK(s.display.at(15, 9) == GREY);
    CHECK(s.render() == "");

    // The origin is the point of the drawing that is at the position of the object
    shape->origin(OriginType::center);
    CHECK(shape->originX() == 5);
    CHECK(shape->originY() == 3);
    CHECK(s.render() == "0,1,15,9");
    CHECK(shape->globalBounds->x == 0);
    CHECK(shape->globalBounds->y == 1);
    CHECK(count(s.display, RED) == 60);
    // It is also the point that the drawing is turned about
    shape->position(20, 15);
    shape->rotation(90);
    s.render();
    CHECK(shape->globalBounds->x == 17);
    CHECK(shape->globalBounds->y == 10);
    CHECK(shape->globalBounds->width == 6);
    CHECK(shape->globalBounds->height == 10);
    CHECK(count(s.display, RED) == 60);
    CHECK(s.complete());
    shape->rotation(0);
    shape->origin(OriginType::leftTop);
    shape->position(5, 4);
    s.render();

    // Half a pixel: the columns at both ends are half covered
    shape->x(5.5);
    s.render();
    CHECK(count(s.display, RED) == 54);
    // Red with alpha 128 over the grey background
    CHECK(s.display.at(5, 6) == 0xbf3f3f);
    CHECK(s.display.at(15, 6) == 0xbf3f3f);
    CHECK(s.display.at(6, 6) == RED);
    shape->x(5);

    // The alpha of the object
    shape->alpha(0.5);
    s.render();
    CHECK(count(s.display, RED) == 0);
    uint32_t mixed = s.display.at(8, 6);
    CHECK(abs((int)(mixed >> 16) - 0xc0) <= 1);
    CHECK(abs((int)((mixed >> 8) & 0xff) - 0x40) <= 1);
    shape->alpha(1);

    // Scale: twice the size from the position
    shape->scale(2);
    CHECK(s.render() == "5,4,20,12");
    CHECK(count(s.display, RED) == 240);
    // A child is placed in the coordinates of the shape
    Box* box = Box::Create(2, 1, 3, 2);
    box->color = BLUE;
    shape->addChild(box);
    s.render();
    CHECK(box->globalBounds->x == 9);
    CHECK(box->globalBounds->y == 6);
    CHECK(s.display.at(9, 6) == BLUE);
    shape->removeChild(box);
    box->recycle();
    shape->scale(1);
    s.render();
    CHECK(count(s.display, RED) == 60);

    // Not visible, then visible again
    shape->visible(false);
    CHECK(s.render() == "5,4,10,6");
    CHECK(count(s.display, RED) == 0);
    shape->visible(true);
    CHECK(s.render() == "5,4,10,6");
    CHECK(count(s.display, RED) == 60);

    // No drawing: nothing is drawn, and the area where it was is redrawn
    CHECK_FALSE(shape->set(nullptr));
    CHECK(shape->data() == nullptr);
    CHECK_FALSE(shape->isValid());
    CHECK(s.render() == "5,4,10,6");
    CHECK(count(s.display, RED) == 0);
    CHECK(shape->set(&boxShape));
    CHECK(s.render() == "5,4,10,6");
    CHECK(count(s.display, RED) == 60);

    // A recycled object is a new object
    s.app.stage->removeChild(shape);
    shape->recycle();
    Shape* second = Shape::Create();
    CHECK(second->data() == nullptr);
    CHECK(second->x() == 0);
    s.app.stage->addChild(second);
    s.render();
    CHECK(count(s.display, RED) == 0);
    second->set(&boxShape);
    s.render();
    CHECK(count(s.display, RED) == 60);
    CHECK(s.display.at(0, 0) == RED);
}

TEST_CASE("Shape: positions and sizes at the limits") {
    Scene s(40, 30);
    Shape* shape = Shape::Create(&boxShape);
    s.app.stage->addChild(shape);

    // Partly outside the display
    shape->position(-4, -2);
    s.render();
    CHECK(count(s.display, RED) == 24);
    shape->position(36, 27);
    s.render();
    CHECK(count(s.display, RED) == 12);
    CHECK(s.complete());

    // Far outside the display: not drawn, and drawn again when it comes back
    for (float_t far : { 3000.0f, -3000.0f, 29000.0f, 40000.0f, -1.0e9f }) {
        CAPTURE(far);
        shape->position(far, 5);
        s.render();
        CHECK(count(s.display, RED) == 0);
        shape->position(5, far);
        s.render();
        CHECK(count(s.display, RED) == 0);
    }
    shape->position(5, 4);
    s.render();
    CHECK(count(s.display, RED) == 60);

    // Inside a parent that is far away. The limit of 2048 pixels is from the position
    // of the shape, not from the corner of the stage
    s.app.stage->removeChild(shape);
    Box* parent = Box::Create(-5000, 6000, 1, 1);
    parent->color = GREEN;
    s.app.stage->addChild(parent);
    parent->addChild(shape);
    shape->position(5005, -5996);
    s.render();
    CHECK(shape->isValid());
    CHECK(count(s.display, RED) == 60);
    CHECK(s.display.at(5, 4) == RED);
    parent->removeChild(shape);
    s.app.stage->removeChild(parent);
    parent->recycle();
    s.app.stage->addChild(shape);
    shape->position(5, 4);

    // A scale that puts a point further than 2048 pixels from the position: not drawn
    shape->scale(250);
    s.render();
    CHECK_FALSE(shape->isValid());
    CHECK(count(s.display, RED) == 0);
    shape->scale(100);
    s.render();
    CHECK(shape->isValid());
    CHECK(count(s.display, RED) == 35 * 26);
    // No size
    shape->scale(0);
    s.render();
    CHECK(count(s.display, RED) == 0);
    shape->scale(1);
    s.render();
    CHECK(count(s.display, RED) == 60);
    CHECK(s.complete());
}

TEST_CASE("Shape: a shape that changes is redrawn in bands, which hold fewer pixels than its bounds") {
    const ShapeData* data = GENERATE(&craftmicro_icon_flat, &craftmicro_icon_stroke, &craftmicro_logo);
    // How often the display is compared with a redraw of everything. A redraw of
    // everything also makes the bands again, so with 4 a pixel that one render left
    // behind is found up to 3 renders later
    int every = GENERATE(1, 4);
    CAPTURE(data->pointCount, every);
    const int W = 240, H = 200;
    Scene s(W, H);
    Box* behind = Box::Create(30, 20, 180, 150);
    behind->color = BLUE;
    s.app.stage->addChild(behind);
    Shape* shape = Shape::Create(data);
    shape->position(120, 100);
    shape->scale(0.4);
    s.app.stage->addChild(shape);
    s.render();
    REQUIRE(s.complete());

    long sent = 0, bounds = 0;
    ClipRect display(0, 0, W, H);
    for (int frame = 1; frame <= 72; frame++) {
        CAPTURE(frame);
        ClipRect before(shape->globalBounds);
        shape->rotation(frame * 7.3f);
        shape->scale(0.35f + 0.005f * frame);
        // It moves by whole pixels in some frames, by parts of a pixel in others, and
        // leaves the display at the end
        shape->position(120 + (frame % 3) * 7.25f + (frame > 60 ? (frame - 60) * 25 : 0), 100 - (frame % 5) * 4);
        s.render();
        for (ClipRect& a : s.display.areas) sent += (long)a.width * a.height;
        // What the stage sent before: the bounds of the old and of the new place
        ClipRect both(&before);
        both.grow(shape->globalBounds);
        both.clip(&display);
        if (!both.isEmpty()) bounds += (long)both.width * both.height;
        if (frame % every == 0) REQUIRE(s.complete());
    }
    REQUIRE(s.complete());
    CAPTURE(sent, bounds);
    CHECK(sent < bounds * 0.85);
}

TEST_CASE("Shape: a shape with a filter is redrawn in its whole bounds") {
    const int W = 240, H = 200;
    Scene s(W, H);
    Shape* shape = Shape::Create(&craftmicro_icon_flat);
    shape->position(120, 100);
    shape->scale(0.5);
    shape->rotation(30);
    s.app.stage->addChild(shape);
    s.render();
    ClipRect bounds(shape->globalBounds);
    long boundsPixels = (long)bounds.width * bounds.height;

    // Without a filter a change of alpha redraws the bands
    shape->alpha(0.5);
    s.render();
    long sent = 0;
    for (ClipRect& a : s.display.areas) sent += (long)a.width * a.height;
    CHECK(s.display.areas.size() > 1);
    CHECK(sent < boundsPixels * 0.85);
    CHECK(s.complete());

    // With a filter the whole bounds are redrawn. The areas of the render before are
    // bands, and they are inside the bounds
    shape->filters = new TintFilter(RED, 0.5);
    shape->dirty();
    CHECK(s.render() == std::to_string(bounds.x) + "," + std::to_string(bounds.y) + "," + std::to_string(bounds.width) + "," + std::to_string(bounds.height));
    CHECK(s.complete());
    shape->alpha(1);
    CHECK(s.render() == std::to_string(bounds.x) + "," + std::to_string(bounds.y) + "," + std::to_string(bounds.width) + "," + std::to_string(bounds.height));
    CHECK(s.complete());

    // Without the filter again: the place of the last render is the whole bounds
    shape->clearFilters();
    shape->dirty();
    CHECK(s.render() == std::to_string(bounds.x) + "," + std::to_string(bounds.y) + "," + std::to_string(bounds.width) + "," + std::to_string(bounds.height));
    CHECK(s.complete());
    shape->alpha(0.7);
    s.render();
    CHECK(s.display.areas.size() > 1);
    CHECK(s.complete());
}

TEST_CASE("Shape: a small shape is redrawn in its whole bounds") {
    const int W = 240, H = 200;
    Scene s(W, H);
    Shape* shape = Shape::Create(&craftmicro_icon_flat);
    shape->position(120, 100);
    shape->scale(0.15);
    shape->rotation(30);
    s.app.stage->addChild(shape);
    s.render();
    ClipRect bounds(shape->globalBounds);
    long boundsPixels = (long)bounds.width * bounds.height;
    REQUIRE(boundsPixels > 400);
    REQUIRE(boundsPixels < 2048);

    // To make the bands of a small shape takes more time than they save
    ClipRect areas[8];
    CHECK(shape->drawnAreas(areas, 8, false) == 0);
    CHECK(shape->drawnAreas(areas, 8, true) == 0);
    shape->alpha(0.5);
    CHECK(s.render() == std::to_string(bounds.x) + "," + std::to_string(bounds.y) + "," + std::to_string(bounds.width) + "," + std::to_string(bounds.height));
    CHECK(s.complete());

    // The shape grows: its old place is its whole bounds, and its new place is bands
    shape->scale(0.5);
    s.render();
    CHECK(s.display.areas.size() > 1);
    CHECK(s.complete());
    CHECK(shape->drawnAreas(areas, 8, true) > 1);

    // The shape is small again: its old place is bands
    shape->scale(0.15);
    s.render();
    CHECK(s.display.areas.size() > 1);
    CHECK(s.complete());
    CHECK(shape->drawnAreas(areas, 8, true) == 0);
}

TEST_CASE("Shape: the areas of a render are sent from the top of the display down") {
    const int W = 240, H = 200;
    Scene s(W, H);
    Shape* shape = Shape::Create(&craftmicro_logo);
    shape->position(120, 100);
    shape->scale(0.6);
    s.app.stage->addChild(shape);
    Box* box = Box::Create(4, 4, 6, 6);
    box->color = RED;
    s.app.stage->addChild(box);
    s.render();
    size_t most = 0;
    for (int frame = 1; frame <= 48; frame++) {
        CAPTURE(frame);
        shape->rotation(frame * 7.5);
        shape->scale(0.6 + 0.3 * std::sin(frame * 0.4));
        // The box is added to the dirty areas after the bands, above or below them
        box->y(frame % 2 ? 190 : 4);
        s.render();
        if (s.display.areas.size() > most) most = s.display.areas.size();
        for (size_t i = 1; i < s.display.areas.size(); i++) {
            ClipRect& a = s.display.areas[i - 1];
            ClipRect& b = s.display.areas[i];
            bool ordered = (a.y < b.y) || (a.y == b.y && a.x <= b.x);
            CHECK(ordered);
        }
        REQUIRE(s.complete());
    }
    CHECK(most > 3);
}

TEST_CASE("Shape: without antialiasing while it moves, and with antialiasing at rest") {
    const int W = 200, H = 160;
    // Three scenes with the same movements: at rest only, always, and never
    Scene atRest(W, H), smooth(W, H), hard(W, H);
    Scene* scenes[3] = { &atRest, &smooth, &hard };
    Shape* shapes[3];
    for (int i = 0; i < 3; i++) {
        Box* behind = Box::Create(20, 20, 150, 110);
        behind->color = BLUE;
        scenes[i]->app.stage->addChild(behind);
        shapes[i] = Shape::Create(&craftmicro_icon_flat);
        shapes[i]->position(100, 80);
        shapes[i]->scale(0.6);
        scenes[i]->app.stage->addChild(shapes[i]);
    }
    CHECK(shapes[0]->antialias() == Antialias::always);
    shapes[0]->antialias(Antialias::atRest);
    CHECK(shapes[0]->antialias() == Antialias::atRest);
    shapes[2]->antialias(Antialias::none);
    CHECK(shapes[2]->antialias() == Antialias::none);

    // Frames 0 to 4 turn, 5 to 8 are at rest, 9 moves by whole pixels, 10 to 12 are at rest
    for (int frame = 0; frame < 13; frame++) {
        CAPTURE(frame);
        std::string areas;
        for (int i = 0; i < 3; i++) {
            if (frame < 5) shapes[i]->rotation(frame * 7 + 5);
            if (frame == 9) shapes[i]->x(shapes[i]->x() + 3);
            std::string sent = scenes[i]->render();
            if (i == 0) areas = sent;
        }
        bool moving = (frame < 5 || frame == 9);
        bool firstAtRest = (frame == 5 || frame == 10);
        // Compared outside CHECK, which would print both pictures
        bool asHard = (atRest.display.pixels == hard.display.pixels);
        bool asSmooth = (atRest.display.pixels == smooth.display.pixels);
        if (moving) {
            CHECK(asHard);
            CHECK_FALSE(asSmooth);
        }
        else {
            CHECK(asSmooth);
            // One render with antialiasing after the drawing stops, and then none
            CHECK(areas.empty() == !firstAtRest);
        }
    }
    CHECK(atRest.complete());

    // A dirty drawing that did not move is drawn with antialiasing
    shapes[0]->dirty();
    shapes[1]->dirty();
    CHECK(atRest.render() != "");
    smooth.render();
    bool same = (atRest.display.pixels == smooth.display.pixels);
    CHECK(same);
}

TEST_CASE("Shape: a change of the antialias setting redraws the drawing only if its pixels change") {
    const int W = 200, H = 160;
    // Compared outside CHECK, which would print both pictures
    bool same;
    Scene s(W, H), smooth(W, H), hard(W, H);
    Scene* scenes[3] = { &s, &smooth, &hard };
    Shape* shapes[3];
    for (int i = 0; i < 3; i++) {
        shapes[i] = Shape::Create(&craftmicro_icon);
        shapes[i]->position(100, 80);
        shapes[i]->scale(0.5);
        scenes[i]->app.stage->addChild(shapes[i]);
    }
    shapes[2]->antialias(Antialias::none);
    for (Scene* scene : scenes) scene->render();
    CHECK(s.render() == "");

    // always to none, and the same setting again
    shapes[0]->antialias(Antialias::none);
    CHECK(s.render() != "");
    same = (s.display.pixels == hard.display.pixels);
    CHECK(same);
    shapes[0]->antialias(Antialias::none);
    CHECK(s.render() == "");

    // none to atRest while at rest: drawn once with antialiasing
    shapes[0]->antialias(Antialias::atRest);
    CHECK(s.render() != "");
    same = (s.display.pixels == smooth.display.pixels);
    CHECK(same);
    CHECK(s.render() == "");

    // atRest to always while at rest, and always to atRest: the pixels are the same
    shapes[0]->antialias(Antialias::always);
    CHECK(s.render() == "");
    shapes[0]->antialias(Antialias::atRest);
    CHECK(s.render() == "");

    // atRest to always right after a movement: drawn with antialiasing at once
    for (int i = 0; i < 3; i++) shapes[i]->rotation(20);
    for (Scene* scene : scenes) scene->render();
    same = (s.display.pixels == hard.display.pixels);
    CHECK(same);
    shapes[0]->antialias(Antialias::always);
    CHECK(s.render() != "");
    same = (s.display.pixels == smooth.display.pixels);
    CHECK(same);

    // atRest to none while at rest: drawn without antialiasing
    shapes[0]->antialias(Antialias::atRest);
    CHECK(s.render() == "");
    shapes[0]->antialias(Antialias::none);
    CHECK(s.render() != "");
    same = (s.display.pixels == hard.display.pixels);
    CHECK(same);
    CHECK(s.complete());
}

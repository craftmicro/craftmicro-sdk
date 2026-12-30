#include "catch.hpp"
#include <string>
#include <vector>
#include "core/App.h"
#include "display/Box.h"
#include "display/Shape.h"
#include "resources/craftmicro_icon_flat.h"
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

TEST_CASE("Shape: the flat icon scaled, rotated and mirrored against the importer's pictures") {
    for (int i = 0; i < shape_reference_count; i++) {
        const ShapeReference& reference = *shape_references[i];
        CAPTURE(reference.name);
        Scene s(reference.width, reference.height);
        Shape* shape = Shape::Create(&craftmicro_icon_flat);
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
        CHECK(d.largest <= 20);
        CHECK(d.over8 <= 100);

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
        // A curve is inside its control point, so the bounds can be larger than the pixels
        CHECK(bounds->x >= minX - 12);
        CHECK(bounds->y >= minY - 12);
        CHECK(bounds->x2 <= maxX + 12);
        CHECK(bounds->y2 <= maxY + 12);
        // The stage recycles its children when the scene ends
    }
}

TEST_CASE("Shape: a redraw of areas gives the same pixels as a redraw of everything") {
    const int W = 200, H = 160;
    Scene s(W, H);
    Shape* shape = Shape::Create(&craftmicro_icon_flat);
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
    const int W = 120, H = 100;
    Scene s(W, H);
    Shape* shape = Shape::Create(&craftmicro_icon_flat);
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
            if (after[(y - 6) * W + x + 9] != before[y * W + x]) wrong++;
        }
    }
    CHECK(wrong == 0);
    CHECK(s.complete());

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

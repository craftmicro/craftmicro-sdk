#include "catch.hpp"
#include <string>
#include <vector>
#include "display/App.h"
#include "display/Box.h"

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
    };

    const uint32_t RED = 0xff0000, GREEN = 0x00ff00, BLUE = 0x0000ff, GREY = 0x808080;

    struct Scene {
        AreaDisplay display;
        App app;
        Scene(int w = 20, int h = 20) : display(w, h), app(&display) {
            app.stage->backgroundColor(GREY);
            app.update();
        }
        Box* box(uint32_t color, int x, int y, int w, int h) {
            Box* b = Box::Create(x, y, w, h);
            b->color = color;
            return b;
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
}

TEST_CASE("A dirty area redraws only that area of an object") {
    Scene s;
    Box* box = s.box(RED, 5, 5, 10, 10);
    s.app.stage->addChild(box);
    CHECK(s.render() == "5,5,10,10");
    CHECK(s.render() == "");

    // The area is in the coordinates of the object
    CHECK_FALSE(box->isDirty());
    box->dirty(2, 3, 4, 2);
    CHECK(box->isDirty());
    CHECK(s.render() == "7,8,4,2");
    CHECK_FALSE(box->isDirty());
    CHECK(s.render() == "");

    // Only the area shows a change of the object
    box->color = GREEN;
    box->dirty(0, 0, 2, 2);
    CHECK(s.render() == "5,5,2,2");
    CHECK(s.display.at(5, 5) == GREEN);
    CHECK(s.display.at(6, 6) == GREEN);
    CHECK(s.display.at(7, 7) == RED);
    CHECK(s.display.at(14, 14) == RED);
}

TEST_CASE("Dirty areas of one object are merged, and the whole object overrides them") {
    Scene s;
    Box* box = s.box(RED, 5, 5, 10, 10);
    s.app.stage->addChild(box);
    s.render();

    // Two areas: the smallest rectangle that holds both
    box->dirty(0, 0, 2, 2);
    box->dirty(6, 1, 2, 4);
    CHECK(s.render() == "5,5,8,5");

    // The whole object after an area
    box->dirty(0, 0, 2, 2);
    box->dirty();
    CHECK(s.render() == "5,5,10,10");

    // An area after the whole object changes nothing
    box->dirty();
    box->dirty(0, 0, 2, 2);
    CHECK(s.render() == "5,5,10,10");

    // An object that moves is redrawn where it was and where it is
    box->dirty(0, 0, 2, 2);
    box->x(6);
    CHECK(s.render() == "5,5,11,10");
    CHECK(s.complete());

    // An area without pixels is ignored
    box->dirty(0, 0, 0, 5);
    box->dirty(0, 0, 5, -1);
    CHECK_FALSE(box->isDirty());
    CHECK(s.render() == "");

    // An object that is not visible has nothing to redraw
    box->visible(false);
    s.render();
    box->dirty(0, 0, 2, 2);
    CHECK(s.render() == "");
}

TEST_CASE("A dirty area redraws the children inside the area only") {
    Scene s;
    // A container without a size, whose child is drawn outside its bounds
    DisplayObject* container = new DisplayObject();
    container->position(4, 4);
    Box* child = s.box(RED, 2, 2, 6, 6);        // 6,6 to 11,11 on the display
    container->addChild(child);
    s.app.stage->addChild(container);
    s.render();

    // The color of the child changes without a redraw of the child. The area of the
    // container is redrawn with the child in it, and the child is not redrawn outside it
    child->color = GREEN;
    container->dirty(0, 0, 5, 5);               // 4,4 to 8,8 on the display
    CHECK(s.render() == "4,4,5,5");
    CHECK(s.display.at(6, 6) == GREEN);
    CHECK(s.display.at(8, 8) == GREEN);
    CHECK(s.display.at(9, 8) == RED);
    CHECK(s.display.at(11, 11) == RED);
    CHECK(s.display.at(5, 5) == GREY);
    CHECK_FALSE(child->isDirty());

    // The whole container redraws the whole child
    container->dirty();
    CHECK(s.render() == "6,6,6,6");
    CHECK(s.display.at(11, 11) == GREEN);
}

TEST_CASE("A dirty area of the stage") {
    Scene s;
    Box* box = s.box(RED, 5, 5, 10, 10);
    s.app.stage->addChild(box);
    s.render();
    box->color = GREEN;
    s.app.stage->dirty(4, 4, 3, 3);
    CHECK(s.render() == "4,4,3,3");
    CHECK(s.display.at(4, 4) == GREY);
    CHECK(s.display.at(6, 6) == GREEN);
    CHECK(s.display.at(7, 7) == RED);
    s.app.stage->dirty();
    CHECK(s.render() == "0,0,20,20");
}

TEST_CASE("Adding and removing a child redraws the area of the child only") {
    Scene s;
    Box* back = s.box(RED, 0, 0, 20, 20);
    s.app.stage->addChild(back);
    s.render();

    Box* box = s.box(GREEN, 5, 5, 4, 4);
    s.app.stage->addChild(box);
    CHECK(s.render() == "5,5,4,4");
    CHECK(s.display.at(5, 5) == GREEN);

    s.app.stage->removeChild(box);
    CHECK(box->parent() == nullptr);
    CHECK(s.render() == "5,5,4,4");
    CHECK(s.display.at(5, 5) == RED);
    CHECK(s.render() == "");

    // A child of the removed object that was drawn outside it is erased as well
    Box* far = s.box(BLUE, 8, 0, 2, 2);         // 13,5 on the display
    box->addChild(far);
    s.app.stage->addChild(box);
    CHECK(s.render() == "5,5,10,4");
    CHECK(s.display.at(13, 5) == BLUE);
    s.app.stage->removeChild(box);
    s.render();
    CHECK(s.display.at(5, 5) == RED);
    CHECK(s.display.at(13, 5) == RED);
    CHECK(s.complete());

    // Removed from a container that is removed before the next render
    DisplayObject* container = new DisplayObject();
    s.app.stage->addChild(container);
    container->addChild(box);
    s.render();
    container->removeChild(box);
    s.app.stage->removeChild(container);
    s.render();
    CHECK(s.display.at(5, 5) == RED);
    CHECK(s.display.at(13, 5) == RED);
    CHECK(s.complete());
    delete container;

    // Without a redraw, nothing is sent
    s.app.stage->addChild(box, false);
    CHECK(s.render() == "");
    CHECK(s.display.at(5, 5) == RED);
    box->dirty();
    s.render();
    CHECK(s.display.at(5, 5) == GREEN);
    s.app.stage->removeChild(box, false);
    CHECK(s.render() == "");
    CHECK(s.display.at(5, 5) == GREEN);
    box->recycle();
}

TEST_CASE("Removing all children redraws their areas") {
    Scene s;
    DisplayObject* container = new DisplayObject();
    s.app.stage->addChild(container);
    container->addChild(s.box(RED, 1, 1, 2, 2));
    container->addChild(s.box(GREEN, 10, 10, 2, 2));
    s.render();
    container->removeAllChildren();
    CHECK_FALSE(container->hasChildren());
    s.render();
    CHECK(s.display.at(1, 1) == GREY);
    CHECK(s.display.at(10, 10) == GREY);
    CHECK(s.complete());
}

TEST_CASE("Children can be added before and moved before another child") {
    Scene s;
    Box* red = s.box(RED, 2, 2, 6, 6);
    Box* green = s.box(GREEN, 5, 5, 6, 6);
    Box* blue = s.box(BLUE, 4, 4, 2, 8);
    s.app.stage->addChild(red);
    s.app.stage->addChild(green);
    // Blue is behind green and in front of red
    s.app.stage->addChildBefore(blue, green);
    CHECK(s.app.stage->firstChild() == red);
    CHECK(red->next() == blue);
    CHECK(blue->next() == green);
    CHECK(s.app.stage->lastChild() == green);
    s.render();
    CHECK(s.display.at(4, 4) == BLUE);
    CHECK(s.display.at(5, 5) == GREEN);
    CHECK(s.complete());

    // Red to the front: only the area of red is redrawn
    s.app.stage->moveChildBefore(red, nullptr);
    CHECK(s.app.stage->firstChild() == blue);
    CHECK(s.app.stage->lastChild() == red);
    CHECK(red->prev() == green);
    CHECK(s.render() == "2,2,6,6");
    CHECK(s.display.at(4, 4) == RED);
    CHECK(s.display.at(5, 5) == RED);
    CHECK(s.complete());

    // Green to the back, before the first child
    s.app.stage->moveChildBefore(green, blue);
    CHECK(s.app.stage->firstChild() == green);
    CHECK(green->prev() == nullptr);
    CHECK(green->next() == blue);
    CHECK(s.render() == "5,5,6,6");
    CHECK(s.display.at(5, 8) == BLUE);
    CHECK(s.complete());

    // Without a redraw the order changes and nothing is sent until an area is dirty
    s.app.stage->moveChildBefore(blue, nullptr, false);
    CHECK(s.app.stage->lastChild() == blue);
    CHECK(s.render() == "");
    CHECK(s.display.at(4, 4) == RED);
    red->dirty(2, 2, 1, 1);
    CHECK(s.render() == "4,4,1,1");
    CHECK(s.display.at(4, 4) == BLUE);

    // A sibling that is not a child of the object: to the front
    Box* other = s.box(RED, 0, 0, 1, 1);
    s.app.stage->moveChildBefore(green, other);
    CHECK(s.app.stage->lastChild() == green);
    // An object that is not a child is not moved
    s.app.stage->moveChildBefore(other, green);
    CHECK(other->parent() == nullptr);
    other->recycle();
    // Blue was moved without a redraw, so its area still shows the old order
    blue->dirty();
    s.render();
    CHECK(s.complete());
}

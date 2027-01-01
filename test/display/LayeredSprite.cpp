#include "catch.hpp"
#include <algorithm>
#include <cmath>
#include <vector>
#include <string>
#include "core/App.h"
#include "display/Box.h"
#include "display/Sprite.h"
#include "resources/hero.h"
#include "resources/ninja.h"

using namespace craft;

namespace {
    // Gives access to the state of the sprite
    class TestSprite : public LayeredSprite {
    public:
        int frame() { return _frameIndex; }
        bool hasFrame() { return _frame != nullptr; }
        craft::float_t framePosition() { return _framePos; }
        void clean() { _setClean(); }
    };

    // Every frame is shown for 0.25 seconds, which a float stores exactly
    const craft::float_t DURATION = 0.25;

    // The data of a sprite with two animations, "one" and "two", which have the same frames
    struct TestData {
        std::vector<SpriteFrame> frames;
        SpriteAnim anims[2];
        const int8_t names[8] = { 3, 'o', 'n', 'e', 3, 't', 'w', 'o' };
        LayeredSpriteData data = {};

        TestData(int direction, uint8_t repeats, int frameCount = 3, craft::float_t duration = DURATION) {
            for (int i = 0; i < frameCount; i++) {
                SpriteFrame frame = {};
                frame.duration = duration;
                frames.push_back(frame);
            }
            for (int i = 0; i < 2; i++) {
                anims[i] = {};
                anims[i].direction = direction;
                anims[i].repeats = repeats;
                anims[i].frameCount = frameCount;
                anims[i].frameData = frames.data();
            }
            data.animCount = 2;
            data.animData = anims;
            data.animNames = names;
            data.width = 8;
            data.height = 8;
        }
    };

    // Play for a number of frame durations, in steps of half a frame, with the update
    // that App calls for each render. Returns the frame that was shown in the middle of
    // each duration, and stops when the animation has finished
    std::vector<int> play(TestSprite& sprite, int durations) {
        std::vector<int> shown;
        for (int i = 0; i < durations && !sprite.isFinished(); i++) {
            sprite.update(DURATION / 2, true);
            shown.push_back(sprite.frame());
            REQUIRE_FALSE(sprite.isFinished());
            sprite.update(DURATION / 2, true);
        }
        return shown;
    }

    typedef std::vector<int> Frames;
}

TEST_CASE("LayeredSprite repeats", "[layeredsprite]") {
    struct Case {
        int direction;
        uint8_t repeats;
        Frames frames;
    };
    const std::vector<Case> cases = {
        { Forward, 1, { 0, 1, 2 } },
        { Forward, 2, { 0, 1, 2, 0, 1, 2 } },
        { Forward, 3, { 0, 1, 2, 0, 1, 2, 0, 1, 2 } },
        { Reverse, 1, { 2, 1, 0 } },
        { Reverse, 2, { 2, 1, 0, 2, 1, 0 } },
        { Reverse, 3, { 2, 1, 0, 2, 1, 0, 2, 1, 0 } },
        { PingPong, 1, { 0, 1, 2 } },
        { PingPong, 2, { 0, 1, 2, 1, 0 } },
        { PingPong, 3, { 0, 1, 2, 1, 0, 1, 2 } },
        { PingPongReverse, 1, { 2, 1, 0 } },
        { PingPongReverse, 2, { 2, 1, 0, 1, 2 } },
        { PingPongReverse, 3, { 2, 1, 0, 1, 2, 1, 0 } },
    };
    for (const Case& c : cases) {
        INFO("direction " << c.direction << ", repeats " << (int)c.repeats);
        TestData data(c.direction, c.repeats);
        TestSprite sprite;
        sprite.set(&data.data, 0, true);

        // The sprite finishes at the end of the last frame, and stays on it
        REQUIRE(play(sprite, 100) == c.frames);
        REQUIRE(sprite.isFinished());
        sprite.update(10, true);
        REQUIRE(sprite.isFinished());
        REQUIRE(sprite.frame() == c.frames.back());

        // One long step ends on the same frame
        sprite.seek(0);
        REQUIRE_FALSE(sprite.isFinished());
        REQUIRE(sprite.frame() == c.frames.front());
        sprite.advance(1000);
        REQUIRE(sprite.isFinished());
        REQUIRE(sprite.frame() == c.frames.back());

        // seek goes to the correct frame at every time, and finishes at the end
        for (size_t i = 0; i < c.frames.size(); i++) {
            sprite.seek(DURATION * (i + 0.5));
            REQUIRE(sprite.frame() == c.frames[i]);
            REQUIRE_FALSE(sprite.isFinished());
        }
        sprite.seek(DURATION * c.frames.size());
        REQUIRE(sprite.isFinished());
        REQUIRE(sprite.frame() == c.frames.back());
    }
}

TEST_CASE("LayeredSprite loops forever with 0 repeats", "[layeredsprite]") {
    struct Case {
        int direction;
        Frames loop;
    };
    const std::vector<Case> cases = {
        { Forward, { 0, 1, 2 } },
        { Reverse, { 2, 1, 0 } },
        { PingPong, { 0, 1, 2, 1 } },
        { PingPongReverse, { 2, 1, 0, 1 } },
    };
    for (const Case& c : cases) {
        INFO("direction " << c.direction);
        TestData data(c.direction, 0);
        TestSprite sprite;
        sprite.set(&data.data, 0, true);
        // More passes than a count of 8 bits can hold
        Frames shown = play(sprite, 1200);
        REQUIRE(shown.size() == 1200);
        for (size_t i = 0; i < shown.size(); i++) REQUIRE(shown[i] == c.loop[i % c.loop.size()]);
        REQUIRE_FALSE(sprite.isFinished());
    }
}

TEST_CASE("LayeredSprite with one frame", "[layeredsprite]") {
    for (int direction : { Forward, Reverse, PingPong, PingPongReverse }) {
        INFO("direction " << direction);
        for (int repeats = 1; repeats <= 3; repeats++) {
            TestData data(direction, repeats, 1);
            TestSprite sprite;
            sprite.set(&data.data, 0, true);
            REQUIRE(play(sprite, 100) == Frames(repeats, 0));
            REQUIRE(sprite.isFinished());
        }
        TestData data(direction, 0, 1);
        TestSprite sprite;
        sprite.set(&data.data, 0, true);
        REQUIRE(play(sprite, 100) == Frames(100, 0));
        REQUIRE_FALSE(sprite.isFinished());
    }
}

TEST_CASE("LayeredSprite keeps the time that is left after a frame", "[layeredsprite]") {
    TestData data(Forward, 0, 4);
    TestSprite sprite;
    sprite.set(&data.data);
    sprite.seek(DURATION * 3.5);
    REQUIRE(sprite.frame() == 3);
    REQUIRE(sprite.framePosition() == Approx(DURATION / 2));
    sprite.advance(DURATION * 2);
    REQUIRE(sprite.frame() == 1);
    REQUIRE(sprite.framePosition() == Approx(DURATION / 2));
}

TEST_CASE("LayeredSprite pause, resume, seek and animation", "[layeredsprite]") {
    TestData data(Forward, 2);
    TestSprite sprite;
    sprite.set(&data.data);

    // Does not play until resume
    sprite.update(100, true);
    REQUIRE(sprite.frame() == 0);
    REQUIRE_FALSE(sprite.isFinished());

    // pause and resume keep the count and the time in the frame
    sprite.resume();
    sprite.update(DURATION * 3.5, true);
    REQUIRE(sprite.frame() == 0);
    sprite.pause();
    sprite.update(100, true);
    REQUIRE_FALSE(sprite.isFinished());
    sprite.resume();
    REQUIRE(sprite.framePosition() == Approx(DURATION / 2));
    sprite.update(DURATION * 2.25, true);
    REQUIRE(sprite.frame() == 2);
    REQUIRE_FALSE(sprite.isFinished());
    sprite.update(DURATION * 0.25, true);
    REQUIRE(sprite.isFinished());

    // resume does not play a finished animation again
    sprite.pause();
    sprite.resume();
    sprite.update(DURATION * 1.5, true);
    REQUIRE(sprite.isFinished());
    REQUIRE(sprite.frame() == 2);

    // seek does, and starts the count again
    sprite.seek(0);
    REQUIRE(play(sprite, 100) == Frames({ 0, 1, 2, 0, 1, 2 }));

    // animation starts the other animation, without resume
    REQUIRE(sprite.animation("two") == 1);
    REQUIRE_FALSE(sprite.isFinished());
    REQUIRE(play(sprite, 100) == Frames({ 0, 1, 2, 0, 1, 2 }));

    // animation in the middle of a pass starts the count and the time again
    sprite.seek(DURATION * 4.5);
    sprite.animation(0);
    REQUIRE(sprite.framePosition() == 0);
    REQUIRE(play(sprite, 100) == Frames({ 0, 1, 2, 0, 1, 2 }));

    // A paused sprite stays paused when the animation changes
    sprite.pause();
    sprite.animation(1);
    sprite.update(100, true);
    REQUIRE(sprite.frame() == 0);
}

TEST_CASE("LayeredSprite count set by the sketch", "[layeredsprite]") {
    TestData data(Forward, 0);
    TestSprite sprite;
    sprite.set(&data.data, 0, true);
    REQUIRE(sprite.repeats() == 0);

    // A looping animation played once
    sprite.repeats(1);
    REQUIRE(sprite.repeats() == 1);
    REQUIRE(play(sprite, 100) == Frames({ 0, 1, 2 }));

    // seek keeps the count
    sprite.seek(0);
    REQUIRE(sprite.repeats() == 1);
    REQUIRE(play(sprite, 100) == Frames({ 0, 1, 2 }));

    // animation takes the count of the data
    sprite.animation(0);
    REQUIRE(sprite.repeats() == 0);
    REQUIRE(play(sprite, 30).size() == 30);

    // A count set after many passes counts from then on, and the running pass is one
    sprite.update(DURATION * 1.5, true);
    sprite.repeats(2);
    sprite.advance(DURATION * 4.25);
    REQUIRE_FALSE(sprite.isFinished());
    sprite.advance(DURATION * 0.25);
    REQUIRE(sprite.isFinished());

    // A count lower than the passes that were played finishes at the end of the pass
    sprite.animation(0);
    sprite.repeats(5);
    sprite.advance(DURATION * 9.5);
    sprite.repeats(1);
    REQUIRE_FALSE(sprite.isFinished());
    REQUIRE(sprite.frame() == 0);
    sprite.advance(DURATION * 10);
    REQUIRE(sprite.isFinished());
    REQUIRE(sprite.frame() == 2);
}

TEST_CASE("LayeredSprite redraws only when the frame changes", "[layeredsprite]") {
    TestData data(Forward, 1);
    // The second animation has frames of its own
    TestData other(Forward, 1);
    data.anims[1].frameData = other.frames.data();
    TestSprite sprite;
    sprite.set(&data.data, 0, true);

    sprite.clean();
    sprite.animation(1);
    REQUIRE(sprite.isDirty());

    sprite.clean();
    sprite.update(DURATION / 2, true);
    REQUIRE_FALSE(sprite.isDirty());
    sprite.update(DURATION, true);
    REQUIRE(sprite.isDirty());

    // Nothing is redrawn when the animation finishes and after it
    sprite.update(DURATION, true);
    sprite.clean();
    sprite.update(DURATION, true);
    REQUIRE(sprite.isFinished());
    sprite.update(DURATION, true);
    REQUIRE_FALSE(sprite.isDirty());
}

TEST_CASE("LayeredSprite with unusual data", "[layeredsprite]") {
    SECTION("an animation that does not exist") {
        TestData data(Forward, 1);
        TestSprite sprite;
        sprite.set(&data.data, 7, true);
        REQUIRE_FALSE(sprite.hasFrame());
        sprite.update(1, true);
        sprite.seek(1);
        REQUIRE_FALSE(sprite.isFinished());
        // The name is not found, so the animation does not change
        REQUIRE(sprite.animation("none") == -1);
        sprite.animation(0);
        REQUIRE(sprite.hasFrame());
    }
    SECTION("an animation without frames") {
        TestData data(Reverse, 1, 0);
        TestSprite sprite;
        sprite.set(&data.data, 0, true);
        REQUIRE_FALSE(sprite.hasFrame());
        sprite.update(1, true);
        sprite.seek(1);
    }
    SECTION("no data") {
        TestSprite sprite;
        sprite.set(nullptr, 0, true);
        sprite.animation(0);
        sprite.resume();
        sprite.update(1, true);
        sprite.seek(1);
        REQUIRE_FALSE(sprite.isFinished());
    }
    SECTION("more than 127 frames") {
        for (int direction : { Forward, Reverse }) {
            TestData data(direction, 1, 255);
            TestSprite sprite;
            sprite.set(&data.data, 0, true);
            sprite.seek(DURATION * 200.5);
            REQUIRE(sprite.frame() == (direction == Forward ? 200 : 54));
            sprite.seek(DURATION * 255);
            REQUIRE(sprite.isFinished());
            REQUIRE(sprite.frame() == (direction == Forward ? 254 : 0));
        }
    }
    SECTION("frames without a duration") {
        for (int direction : { Forward, Reverse, PingPong, PingPongReverse }) {
            for (int frameCount : { 1, 3 }) {
                // Does not finish, but advance returns
                TestData looping(direction, 0, frameCount, 0);
                TestSprite sprite;
                sprite.set(&looping.data, 0, true);
                sprite.update(1, true);
                REQUIRE_FALSE(sprite.isFinished());
                // Finishes, also with the highest count
                TestData counted(direction, 255, frameCount, 0);
                sprite.set(&counted.data, 0, true);
                sprite.update(1, true);
                REQUIRE(sprite.isFinished());
            }
        }
    }
}

TEST_CASE("LayeredSprite finds an animation by its whole name", "[layeredsprite]") {
    TestData data(Forward, 0);
    std::vector<SpriteAnim> anims(4, data.anims[0]);
    const int8_t names[] = { 5, 'S', 't', 'a', 'n', 'd', 8, 'S', 't', 'a', 'n', 'd', 'i', 'n', 'g', 4, 'W', 'a', 'l', 'k', 2, 'W', 'a' };
    data.data.animCount = 4;
    data.data.animData = anims.data();
    data.data.animNames = names;
    TestSprite sprite;
    REQUIRE(sprite.animationIndex("Stand") == -1);
    sprite.set(&data.data);
    REQUIRE(sprite.animationIndex("Stand") == 0);
    // The start of this name is the name of another animation
    REQUIRE(sprite.animationIndex("Standing") == 1);
    REQUIRE(sprite.animationIndex("Walk") == 2);
    // This name is the start of the name of another animation
    REQUIRE(sprite.animationIndex("Wa") == 3);
    REQUIRE(sprite.animationIndex("Sta") == -1);
    REQUIRE(sprite.animationIndex("Stands") == -1);
    REQUIRE(sprite.animationIndex("Walking") == -1);
    REQUIRE(sprite.animationIndex("stand") == -1);
    REQUIRE(sprite.animationIndex("") == -1);
}

TEST_CASE("LayeredSpriteData stores the palette count minus 1", "[layeredsprite]") {
    // One header from each converter
    REQUIRE(hero.paletteCount + 1 == sizeof(hero_palette) / sizeof(hero_palette[0]));
    REQUIRE(ninja.paletteCount + 1 == sizeof(ninja_palette) / sizeof(ninja_palette[0]));
}

namespace {
    class PixelDisplay : public Display {
    public:
        std::vector<uint8_t> pixels;
        PixelDisplay(int w, int h) {
            pixelFormat = PixelFormat::RGB888;
            width = w;
            height = h;
            pixels.resize(w * h * 3);
            framebuffer = pixels.data();
        }
        color888 at(int x, int y) {
            const uint8_t* p = &pixels[(y * width + x) * 3];
            return (p[0] << 16) | (p[1] << 8) | p[2];
        }
        void clear() {
            std::fill(pixels.begin(), pixels.end(), 0);
        }
    };

    const int PIXELS_W = 12;
    const int PIXELS_H = 10;

    // The color of the pixel with a letter. Palette entry 0 is transparent, entry 1 is A
    color8888 letterColor(char letter) {
        int i = letter - 'A' + 1;
        return 0xff000000 | (i * 0x10 << 16) | (i * 7 << 8) | (255 - i);
    }

    // A sprite of 4 x 3 pixels with one frame of three layers. The tests name the
    // pixels by letters:
    //   A B C .
    //   D E G H
    //   L K I J
    // Layer 0 is the part ABC DEF at (0, 0). Layer 1 is the part GH IJ at (2, 1), which
    // covers F. Layer 2 is the part KL at (0, 2), flipped horizontally by its own
    // orientation. The pixel at the top right is not drawn by any layer
    struct TurnData {
        color8888 palette[13];
        const uint8_t pixels0[6] = { 1, 2, 3, 4, 5, 6 };
        const uint8_t pixels1[4] = { 7, 8, 9, 10 };
        const uint8_t pixels2[2] = { 11, 12 };
        SpritePart parts[3];
        SpriteLayer layers[3];
        SpriteFrame frame;
        SpriteAnim anim;
        const int8_t names[2] = { 1, 'a' };
        LayeredSpriteData data = {};

        TurnData() {
            palette[0] = 0;
            for (int i = 1; i < 13; i++) palette[i] = letterColor('A' + i - 1);
            parts[0] = { 3, 2, pixels0 };
            parts[1] = { 2, 2, pixels1 };
            parts[2] = { 2, 1, pixels2 };
            layers[0] = { 0, Transform::None, 0, 0, 0, 1, 3 };
            layers[1] = { 1, Transform::None, 2, 1, 0, 1, 2 };
            // Flipped: starts at the last pixel of the row and steps back
            layers[2] = { 2, Transform::FlipH, 0, 2, 1, -1, 2 };
            frame = {};
            frame.duration = 1;
            frame.layerCount = 3;
            frame.layerData = layers;
            anim = {};
            anim.frameCount = 1;
            anim.frameData = &frame;
            data.paletteCount = 12;
            data.paletteData = palette;
            data.partCount = 3;
            data.partData = parts;
            data.animCount = 1;
            data.animData = &anim;
            data.animNames = names;
            data.width = 4;
            data.height = 3;
        }
    };

    // Compare the whole display: the letters in rows (separated by spaces) from
    // (x, y), and the background elsewhere. A dot is a pixel that shows the background
    void requirePixels(PixelDisplay& display, int x0, int y0, const std::string& rows) {
        std::vector<color888> want(PIXELS_W * PIXELS_H, 0), got;
        int x = x0, y = y0;
        for (char letter : rows) {
            if (letter == ' ') {
                x = x0;
                y++;
                continue;
            }
            REQUIRE((x >= 0 && x < PIXELS_W && y >= 0 && y < PIXELS_H));
            if (letter != '.') want[y * PIXELS_W + x] = letterColor(letter) & 0xffffff;
            x++;
        }
        for (int py = 0; py < PIXELS_H; py++) {
            for (int px = 0; px < PIXELS_W; px++) got.push_back(display.at(px, py));
        }
        REQUIRE(got == want);
    }

    // A stage with a black background
    struct TurnScene {
        TurnData turn;
        PixelDisplay display;
        App app;
        TurnScene() : display(PIXELS_W, PIXELS_H), app(&display) {
            app.stage->backgroundColor(0x000000);
        }
        LayeredSprite* sprite() {
            return LayeredSprite::Create(&turn.data, 0, false);
        }
    };
}

TEST_CASE("LayeredSprite: rotations by 90 degrees and flips", "[layeredsprite]") {
    struct Orientation {
        craft::float_t rotation, scaleX, scaleY;
        int x, y;
        const char* rows;
    };
    // A sprite at (5, 5) with its origin at the top left
    const Orientation orientations[] = {
        { 0, 1, 1, 5, 5, "ABC. DEGH LKIJ" },
        { 90, 1, 1, 2, 5, "LDA KEB IGC JH." },
        { 180, 1, 1, 1, 2, "JIKL HGED .CBA" },
        { 270, 1, 1, 5, 1, ".HJ CGI BEK ADL" },
        { 0, -1, 1, 1, 5, ".CBA HGED JIKL" },
        { 0, 1, -1, 5, 2, "LKIJ DEGH ABC." },
        // The scale is applied before the rotation, so these are the flipped
        // sprite, turned by 90 degrees
        { 90, -1, 1, 2, 1, "JH. IGC KEB LDA" },
        { 90, 1, -1, 5, 5, "ADL BEK CGI .HJ" },
        // The same orientations given in other ways
        { -90, 1, 1, 5, 1, ".HJ CGI BEK ADL" },
        { 0, -1, -1, 1, 2, "JIKL HGED .CBA" },
        { 270, 1, -1, 2, 1, "JH. IGC KEB LDA" },
    };
    for (const Orientation& o : orientations) {
        CAPTURE(o.rotation, o.scaleX, o.scaleY);
        TurnScene scene;
        LayeredSprite* sprite = scene.sprite();
        sprite->position(5, 5);
        sprite->rotation(o.rotation);
        sprite->scale(o.scaleX, o.scaleY);
        scene.app.stage->addChild(sprite);
        scene.app.update();
        requirePixels(scene.display, o.x, o.y, o.rows);
    }
}

TEST_CASE("LayeredSprite: turns and flips around its origin, and when the transform changes", "[layeredsprite]") {
    TurnScene scene;
    LayeredSprite* sprite = scene.sprite();
    // The origin is the corner between E, G, K and I
    sprite->originX(2);
    sprite->originY(2);
    sprite->position(6, 5);
    scene.app.stage->addChild(sprite);
    scene.app.update();
    requirePixels(scene.display, 4, 3, "ABC. DEGH LKIJ");
    sprite->rotation(180);
    scene.app.update();
    requirePixels(scene.display, 4, 4, "JIKL HGED .CBA");
    sprite->rotation(90);
    scene.app.update();
    requirePixels(scene.display, 5, 3, "LDA KEB IGC JH.");
    sprite->rotation(0);
    sprite->scale(-1, 1);
    scene.app.update();
    requirePixels(scene.display, 4, 3, ".CBA HGED JIKL");
}

TEST_CASE("LayeredSprite: the transform of the parent counts", "[layeredsprite]") {
    for (int px = -2; px <= 2; px++) {
        for (int py = -2; py <= 1; py++) {
            CAPTURE(px, py);
            TurnScene scene;
            DisplayObject* container = new DisplayObject();
            container->position(6, 4);
            container->rotation(90);
            scene.app.stage->addChild(container);
            LayeredSprite* sprite = scene.sprite();
            // The position is turned with the parent: to the right in the parent is down on the display
            sprite->position(px, py);
            container->addChild(sprite);
            scene.app.update();
            requirePixels(scene.display, 6 - py - 3, 4 + px, "LDA KEB IGC JH.");
        }
    }
}

TEST_CASE("LayeredSprite: a redraw of one area of a turned sprite", "[layeredsprite]") {
    TurnScene scene;
    LayeredSprite* sprite = scene.sprite();
    sprite->position(5, 5);
    sprite->rotation(180);
    scene.app.stage->addChild(sprite);
    scene.app.update();
    requirePixels(scene.display, 1, 2, "JIKL HGED .CBA");

    // Only the area is drawn again, with the same pixels as in the full redraw.
    // B, E and K are the column of the sprite from x = 1
    scene.display.clear();
    sprite->dirty(1, 0, 1, 3);
    scene.app.update();
    requirePixels(scene.display, 1, 2, "..K. ..E. ..B.");
}

namespace {
    // A sprite of 16 x 12 pixels with one frame of 8 layers: one part of 3 x 2
    // pixels in each of the 8 orientations of a layer. Some layers overlap, and
    // some pixels of the part are transparent
    struct OrientedData {
        color8888 palette[8];
        // Palette indexes. 0 is transparent
        const uint8_t pixels[6] = { 1, 2, 3, 0, 4, 5 };
        const uint8_t marker[1] = { 6 };
        SpritePart parts[2];
        SpriteLayer layers[9];
        SpriteFrame frame;
        SpriteAnim anim;
        const int8_t names[2] = { 1, 'a' };
        LayeredSpriteData data = {};

        OrientedData() {
            palette[0] = 0;
            for (int i = 1; i < 8; i++) palette[i] = 0xff000000 | ((40 + i * 30) << 16) | ((250 - i * 25) << 8) | (i * 33);
            parts[0] = { 3, 2, pixels };
            parts[1] = { 1, 1, marker };
            const int w = 3, h = 2;
            for (int o = 0; o < 8; o++) {
                bool flipH = o & Transform::FlipH, flipV = o & Transform::FlipV, turned = o & Transform::Rotate90;
                // The pixel of the part that a pixel (lu, lv) of the layer shows:
                //   not turned: (lu, lv), turned: (lv, h - 1 - lu); then the flips
                // as a start offset and a step in the data for lu and for lv
                int startX = 0, startY = 0, stepXu = 1, stepYu = 0, stepXv = 0, stepYv = 1;
                if (turned) {
                    startY = h - 1;
                    stepXu = 0; stepYu = -1;
                    stepXv = 1; stepYv = 0;
                }
                if (flipH) {
                    startX = w - 1 - startX;
                    stepXu = -stepXu; stepXv = -stepXv;
                }
                if (flipV) {
                    startY = h - 1 - startY;
                    stepYu = -stepYu; stepYv = -stepYv;
                }
                layers[o] = { 0, uint8_t(o), int16_t(1 + (o % 4) * 3 + (o / 4)), int16_t(1 + (o / 4) * 4 + (o % 3)),
                    uint32_t(startY * w + startX), int16_t(stepYu * w + stepXu), int16_t(stepYv * w + stepXv) };
            }
            // One pixel at the bottom right, so that the sprite is not symmetrical
            layers[8] = { 1, Transform::None, 15, 11, 0, 1, 1 };
            frame = {};
            frame.duration = 1;
            frame.layerCount = 9;
            frame.layerData = layers;
            anim = {};
            anim.frameCount = 1;
            anim.frameData = &frame;
            data.paletteCount = 7;
            data.paletteData = palette;
            data.partCount = 2;
            data.partData = parts;
            data.animCount = 1;
            data.animData = &anim;
            data.animNames = names;
            data.width = 16;
            data.height = 12;
        }
    };

    const int WIDE_W = 72;
    const int WIDE_H = 60;
    // A background that no sprite has as a color
    const color888 WIDE_BACKGROUND = 0x010203;

    // The picture of a sprite that is not transformed, drawn by the code for right
    // angles: the color of each pixel of the sprite, and the background where it
    // is transparent
    std::vector<color888> flatPicture(const LayeredSpriteData* data, int animation, craft::float_t time) {
        PixelDisplay display(data->width, data->height);
        App app(&display);
        app.stage->backgroundColor(WIDE_BACKGROUND);
        LayeredSprite* sprite = LayeredSprite::Create(data, animation, false);
        sprite->seek(time);
        // The sprite is placed by its origin
        sprite->position(sprite->originX(), sprite->originY());
        app.stage->addChild(sprite);
        app.update();
        std::vector<color888> picture;
        for (int y = 0; y < data->height; y++) {
            for (int x = 0; x < data->width; x++) picture.push_back(display.at(x, y));
        }
        return picture;
    }

    // Compare the display with what the sprite must show, calculated here in
    // double precision from the global matrix of the sprite: each pixel of the
    // display has the color of the pixel of the flat picture that its centre is
    // in. A pixel whose centre is close to an edge between two pixels of the
    // sprite is not compared, because both are correct.
    // Returns the number of pixels inside the sprite that were compared
    int requireTransformed(PixelDisplay& display, LayeredSprite* sprite, const LayeredSpriteData* data, const std::vector<color888>& flat) {
        const Matrix* m = sprite->transform();
        double det = double(m->a) * m->d - double(m->b) * m->c;
        std::vector<int32_t> want, got;
        int compared = 0;
        for (int y = 0; y < display.height; y++) {
            for (int x = 0; x < display.width; x++) {
                double gx = x + 0.5 - m->tx, gy = y + 0.5 - m->ty;
                double u = (m->d * gx - m->c * gy) / det + sprite->originX();
                double v = (-m->b * gx + m->a * gy) / det + sprite->originY();
                const double near = 0.002;
                bool edge = std::fabs(u - std::round(u)) < near || std::fabs(v - std::round(v)) < near;
                bool inside = u >= 0 && u < data->width && v >= 0 && v < data->height;
                if (edge) {
                    want.push_back(-2);
                    got.push_back(-2);
                    continue;
                }
                want.push_back(inside ? int32_t(flat[int(v) * data->width + int(u)]) : int32_t(WIDE_BACKGROUND));
                got.push_back(int32_t(display.at(x, y)));
                if (inside) compared++;
            }
        }
        REQUIRE(got == want);
        return compared;
    }

    struct TransformCase {
        craft::float_t x, y, rotation, scaleX, scaleY;
    };

    const TransformCase TRANSFORMS[] = {
        // Scale without rotation
        { 30, 30, 0, 2, 2 },
        { 30, 30, 0, 1, 1.5 },
        { 30.25, 30.25, 0, 0.5, 0.5 },
        { 36, 30, 0, -1.5, 1 },
        { 36.3, 28.6, 0, 1.7, -1.2 },
        // Rotation without scale
        { 36, 30, 45, 1, 1 },
        { 36, 30, 1, 1, 1 },
        { 36, 30, 100, 1, 1 },
        { 36.4, 29.7, 211, 1, 1 },
        // Both
        { 36, 30, 30, 2, 1.5 },
        { 36, 30, 200, -1.3, 0.7 },
        { 36, 30, 60, 0.4, 0.4 },
        { 36, 30, 90, 2, 2 },
        { 36.25, 30, 180, 1, 2 },
        { 30, 24, 75, 3, -3 },
    };
}

TEST_CASE("LayeredSprite: twice the size", "[layeredsprite]") {
    TurnScene scene;
    LayeredSprite* sprite = scene.sprite();
    sprite->position(2, 2);
    sprite->scale(2, 2);
    scene.app.stage->addChild(sprite);
    scene.app.update();
    requirePixels(scene.display, 2, 2, "AABBCC.. AABBCC.. DDEEGGHH DDEEGGHH LLKKIIJJ LLKKIIJJ");
}

TEST_CASE("LayeredSprite: any scale and rotation", "[layeredsprite]") {
    OrientedData oriented;
    struct Subject {
        const LayeredSpriteData* data;
        int animation;
        craft::float_t time;
    };
    const Subject subjects[] = {
        // Layers in each of the 8 orientations
        { &oriented.data, 0, 0 },
        // Sprites of the examples, at a frame inside an animation. The ninja has an
        // anchor, which is its origin
        { &ninja, 2, 0.35 },
        { &ninja, 1, 0 },
        { &hero, 1, 0.2 },
    };
    for (const Subject& subject : subjects) {
        std::vector<color888> flat = flatPicture(subject.data, subject.animation, subject.time);
        // The flat picture must show the sprite
        REQUIRE(std::count(flat.begin(), flat.end(), WIDE_BACKGROUND) < (long)flat.size());
        for (const TransformCase& c : TRANSFORMS) {
            CAPTURE(subject.data->width, subject.animation, c.x, c.y, c.rotation, c.scaleX, c.scaleY);
            PixelDisplay display(WIDE_W, WIDE_H);
            App app(&display);
            app.stage->backgroundColor(WIDE_BACKGROUND);
            LayeredSprite* sprite = LayeredSprite::Create(subject.data, subject.animation, false);
            sprite->seek(subject.time);
            sprite->position(c.x, c.y);
            sprite->rotation(c.rotation);
            sprite->scale(c.scaleX, c.scaleY);
            app.stage->addChild(sprite);
            app.update();
            REQUIRE(requireTransformed(display, sprite, subject.data, flat) > 0);
        }
    }
}

TEST_CASE("LayeredSprite: the scale and rotation of the parent count", "[layeredsprite]") {
    std::vector<color888> flat = flatPicture(&ninja, 2, 0);
    PixelDisplay display(WIDE_W, WIDE_H);
    App app(&display);
    app.stage->backgroundColor(WIDE_BACKGROUND);
    DisplayObject* container = new DisplayObject();
    container->position(36, 30);
    container->rotation(25);
    container->scale(1.5, 1.2);
    app.stage->addChild(container);
    LayeredSprite* sprite = LayeredSprite::Create(&ninja, 2, false);
    sprite->position(-3, 8);
    sprite->rotation(20);
    container->addChild(sprite);
    app.update();
    REQUIRE(requireTransformed(display, sprite, &ninja, flat) > 500);

    // A flipped parent at a right angle: drawn by the code for right angles
    container->scale(-1, 1);
    container->rotation(70);
    app.update();
    REQUIRE(requireTransformed(display, sprite, &ninja, flat) > 500);
}

TEST_CASE("LayeredSprite: a redraw of one area of a transformed sprite", "[layeredsprite]") {
    for (const TransformCase& c : TRANSFORMS) {
        CAPTURE(c.x, c.y, c.rotation, c.scaleX, c.scaleY);
        PixelDisplay display(WIDE_W, WIDE_H);
        App app(&display);
        app.stage->backgroundColor(0x000000);
        LayeredSprite* sprite = LayeredSprite::Create(&ninja, 2, false);
        sprite->position(c.x, c.y);
        sprite->rotation(c.rotation);
        sprite->scale(c.scaleX, c.scaleY);
        app.stage->addChild(sprite);
        app.update();
        std::vector<uint8_t> full = display.pixels;

        // A box over a part of the sprite is shown and then hidden. The stage then
        // draws only the area of the box again, in runs that start inside the sprite
        // (the box is in the part of the bounds that is on the display)
        int left = std::max<int>(sprite->globalBounds->x, 0), right = std::min<int>(sprite->globalBounds->x2, WIDE_W - 1);
        int top = std::max<int>(sprite->globalBounds->y, 0), bottom = std::min<int>(sprite->globalBounds->y2, WIDE_H - 1);
        Box* box = Box::Create(left + (right - left) / 3, top + (bottom - top) / 3, 5, 4);
        box->color = 0x123456;
        app.stage->addChild(box);
        app.update();
        REQUIRE(display.pixels != full);
        box->visible(false);
        app.update();
        REQUIRE(display.pixels == full);

        // One area of the sprite is drawn again on a cleared display: every pixel
        // is as in the full redraw, or was not drawn
        display.clear();
        sprite->dirty(2, 2, 6, 5);
        app.update();
        for (size_t i = 0; i < full.size(); i++) {
            if (display.pixels[i] == 0) continue;
            REQUIRE(display.pixels[i] == full[i]);
        }
    }
}

TEST_CASE("LayeredSprite: a scale of 0, or one that is too small, draws nothing", "[layeredsprite]") {
    struct Case {
        craft::float_t rotation, scaleX, scaleY;
    };
    const Case cases[] = {
        { 0, 0, 1 }, { 0, 1, 0 }, { 0, 0, 0 }, { 30, 0, 1 }, { 30, 1, 0 },
        { 0, 0.00001, 1 }, { 30, 1, 0.00001 }, { 45, 0.00001, 0.00001 },
    };
    for (const Case& c : cases) {
        CAPTURE(c.rotation, c.scaleX, c.scaleY);
        TurnScene scene;
        LayeredSprite* sprite = scene.sprite();
        sprite->position(5.5, 5.5);
        sprite->rotation(c.rotation);
        sprite->scale(c.scaleX, c.scaleY);
        scene.app.stage->addChild(sprite);
        scene.app.update();
        requirePixels(scene.display, 0, 0, "");

        // The sprite is drawn again when the scale is one that can be drawn
        sprite->scale(2, 2);
        sprite->rotation(0);
        sprite->position(2, 2);
        scene.app.update();
        requirePixels(scene.display, 2, 2, "AABBCC.. AABBCC.. DDEEGGHH DDEEGGHH LLKKIIJJ LLKKIIJJ");
    }
}

TEST_CASE("LayeredSprite uses the anchor of the animation as its origin", "[layeredsprite]") {
    TestData test(AnimationDirection::Forward, 0);
    test.anims[0].anchorX = 4;
    test.anims[0].anchorY = 8;
    test.anims[1].anchorX = 2;
    test.anims[1].anchorY = 5;
    Matrix identity;

    SECTION("the origin is the anchor of the first animation") {
        TestSprite sprite;
        sprite.set(&test.data, 0);
        REQUIRE(sprite.anchorOrigin());
        REQUIRE(sprite.originX() == 4);
        REQUIRE(sprite.originY() == 8);
    }

    SECTION("the sprite is placed by the anchor") {
        TestSprite sprite;
        sprite.set(&test.data, 0);
        sprite.x(20);
        sprite.y(30);
        sprite.transform(&identity);
        // The top left of the 8x8 sprite is the anchor's distance above and left of the position
        REQUIRE(sprite.globalBounds->x == 16);
        REQUIRE(sprite.globalBounds->y == 22);
        REQUIRE(sprite.globalBounds->x2 == 23);
        REQUIRE(sprite.globalBounds->y2 == 29);
    }

    SECTION("a change of animation moves the picture, not the anchor") {
        TestSprite sprite;
        sprite.set(&test.data, 0);
        sprite.x(20);
        sprite.y(30);
        sprite.clean();
        sprite.animation(1);
        REQUIRE(sprite.originX() == 2);
        REQUIRE(sprite.originY() == 5);
        REQUIRE(sprite.x() == 20);
        REQUIRE(sprite.y() == 30);
        REQUIRE(sprite.isDirty());
        sprite.transform(&identity);
        REQUIRE(sprite.globalBounds->x == 18);
        REQUIRE(sprite.globalBounds->y == 25);
        // By name as well
        sprite.animation("one");
        REQUIRE(sprite.originX() == 4);
        REQUIRE(sprite.originY() == 8);
    }

    SECTION("the sprite turns and flips around the anchor") {
        TestSprite sprite;
        sprite.set(&test.data, 1);
        sprite.x(20);
        sprite.y(30);
        sprite.scale(-1, 1);
        sprite.transform(&identity);
        // The anchor is 2 pixels from the left edge and 6 from the right edge.
        // Flipped, 6 pixels are left of the position and 2 are right of it
        REQUIRE(sprite.globalBounds->x == 14);
        REQUIRE(sprite.globalBounds->x2 == 21);
        REQUIRE(sprite.globalBounds->y == 25);
    }

    SECTION("an origin that the sketch sets stays when the animation changes") {
        TestSprite sprite;
        sprite.set(&test.data, 0);
        SECTION("origin()") {
            sprite.origin(OriginType::center);
            REQUIRE(sprite.originX() == 4);
            REQUIRE(sprite.originY() == 4);
        }
        SECTION("originX()") {
            sprite.originX(1);
            REQUIRE(sprite.originX() == 1);
            REQUIRE(sprite.originY() == 8);
        }
        SECTION("originY()") {
            sprite.originY(1);
            REQUIRE(sprite.originX() == 4);
            REQUIRE(sprite.originY() == 1);
        }
        REQUIRE_FALSE(sprite.anchorOrigin());
        craft::float_t x = sprite.originX();
        craft::float_t y = sprite.originY();
        sprite.animation(1);
        REQUIRE(sprite.originX() == x);
        REQUIRE(sprite.originY() == y);
        // New data keeps the choice of the sketch as well
        sprite.set(&test.data, 1);
        REQUIRE_FALSE(sprite.anchorOrigin());
        REQUIRE(sprite.originX() == x);
        REQUIRE(sprite.originY() == y);
    }

    SECTION("anchorOrigin(true) goes back to the anchor") {
        TestSprite sprite;
        sprite.set(&test.data, 1);
        sprite.origin(OriginType::rightBottom);
        sprite.anchorOrigin(true);
        REQUIRE(sprite.anchorOrigin());
        REQUIRE(sprite.originX() == 2);
        REQUIRE(sprite.originY() == 5);
        sprite.animation(0);
        REQUIRE(sprite.originX() == 4);
        REQUIRE(sprite.originY() == 8);
        // anchorOrigin(false) keeps the origin as it is
        sprite.anchorOrigin(false);
        sprite.animation(1);
        REQUIRE(sprite.originX() == 4);
        REQUIRE(sprite.originY() == 8);
    }

    SECTION("an animation without an anchor has its origin at the top left") {
        TestData plain(AnimationDirection::Forward, 0);
        TestSprite sprite;
        sprite.set(&plain.data, 0);
        REQUIRE(sprite.originX() == 0);
        REQUIRE(sprite.originY() == 0);
        sprite.clean();
        // The same anchor: nothing to redraw for the origin
        sprite.anchorOrigin(true);
        REQUIRE_FALSE(sprite.isDirty());
    }

    SECTION("an animation that does not exist leaves the origin as it is") {
        TestSprite sprite;
        sprite.set(&test.data, 0);
        sprite.animation(7);
        REQUIRE(sprite.originX() == 4);
        REQUIRE(sprite.originY() == 8);
    }

    SECTION("the generated data of the ninja has its anchor between the feet") {
        LayeredSprite* sprite = LayeredSprite::Create(&ninja, 0);
        REQUIRE(sprite->originX() == 13);
        REQUIRE(sprite->originY() == 32);
        sprite->recycle();
    }
}

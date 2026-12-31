#include "catch.hpp"
#include <vector>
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

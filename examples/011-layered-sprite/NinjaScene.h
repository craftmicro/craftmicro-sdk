#pragma once

#include <CraftMicro.h>
#include "resources/ninja.h"

/**
 * One ninja that walks along an edge of the stage. It walks for a while,
 * stands, and walks on. At one stop in four, chosen at random, it scratches and
 * stands again before it walks on. At each end of its path it turns around.
 *
 * The ninja in resources/ninja.h is drawn upright and faces right. A
 * LayeredSprite can be turned by a multiple of 90 degrees with rotation() and
 * flipped with scale(), so the same data is used for a ninja that walks left,
 * and for a ninja that stands on the right edge of the stage and walks up and down.
 */
class NinjaWalker {
public:
    /// The sprite of the ninja
    craft::LayeredSprite* sprite = nullptr;

    /// What the ninja does now. The steps are played in this order, and then from
    /// the start again. Scratch and StandAfter are left out at 3 of 4 stops
    enum Step {
        Walk = 0,
        StandBefore = 1,
        Scratch = 2,
        StandAfter = 3,
        StepCount = 4
    };

    /// The current step
    int step = Walk;

    /**
     * Create the sprite and add it to a display object.
     * @param parent   The display object to add the sprite to
     * @param vertical false for a ninja that stands on the bottom edge and walks
     *                 left and right. true for a ninja that stands on the right
     *                 edge and walks up and down
     * @param edge     The position of the feet: y for a ninja on the bottom edge, x for a ninja on the right edge
     * @param from     The lowest position along the path (x, or y if vertical)
     * @param to       The highest position along the path
     * @param firstStep The step to start with (a Step value)
     */
    void begin(craft::DisplayObject* parent, bool vertical, craft::float_t edge, craft::float_t from, craft::float_t to, int firstStep) {
        _vertical = vertical;
        _edge = edge;
        _from = from;
        _to = to;
        _position = (from + to) / 2;

        sprite = craft::LayeredSprite::Create(&ninja, 0, true);
        parent->addChild(sprite);
        // The origin of the sprite is the anchor of its animation, which is between
        // the feet in the data of the ninja. The sprite is placed by this point, and
        // turns and flips around it
        // Turned by 270 degrees, the feet point to the right edge of the stage
        if (vertical) sprite->rotation(270);

        // To find an animation by its name compares strings, so do it once
        _walkAnimation = sprite->animationIndex("Walk");
        _standAnimation = sprite->animationIndex("Stand");
        _scratchAnimation = sprite->animationIndex("Scratch");
        _place();
        _start(firstStep);
    }

    /**
     * Move the ninja and start its next animation. Call it once for each call of App::update.
     * @param dt The time since the last call, in seconds
     */
    void update(craft::float_t dt) {
        if (step == Walk) {
            _position += _direction * SPEED * dt;
            // Turn around at the ends of the path
            if (_position >= _to) {
                _position = _to;
                _direction = -1;
            }
            else if (_position <= _from) {
                _position = _from;
                _direction = 1;
            }
            _place();
        }
        // An animation is finished when it has played all of its repeats. The
        // sprite then stays on its last frame until another animation is started
        if (sprite->isFinished()) {
            int next = (step + 1) % StepCount;
            // After the stand, the ninja scratches at 1 stop in 4. At the others it walks on
            if (step == StandBefore && random(SCRATCH_ONE_IN) != 0) next = Walk;
            _start(next);
        }
    }

private:
    /// The speed of the walk, in pixels per second
    static constexpr craft::float_t SPEED = 20;

    /// The ninja scratches at one stop in this many
    static const int SCRATCH_ONE_IN = 4;

    bool _vertical = false;
    craft::float_t _edge = 0;
    craft::float_t _from = 0;
    craft::float_t _to = 0;
    craft::float_t _position = 0;
    /// 1 if the ninja walks to the right (or down, if vertical), -1 if it walks to the left (or up)
    int _direction = 1;
    int _walkAnimation = 0;
    int _standAnimation = 0;
    int _scratchAnimation = 0;

    // Start a step
    void _start(int newStep) {
        step = newStep;
        if (step == Walk) {
            // "Walk" has 8 frames of 0.1 seconds. In the data it repeats forever
            // (0 repeats), so set the number of repeats: 3 repeats are 2.4 seconds
            sprite->animation(_walkAnimation);
            sprite->repeats(3);
        }
        else if (step == Scratch) {
            // "Scratch" has 2 frames of 0.1 seconds, and 3 repeats in the data.
            // 6 repeats are 1.2 seconds
            sprite->animation(_scratchAnimation);
            sprite->repeats(6);
        }
        else {
            // "Stand" has 1 frame of 0.1 seconds, and repeats forever in the
            // data. 6 repeats are 0.6 seconds
            sprite->animation(_standAnimation);
            sprite->repeats(6);
        }
    }

    // Set the position and the direction of the sprite
    void _place() {
        // Whole pixels, so that every part of the sprite moves by the same amount
        craft::float_t position = floor(_position);
        if (!_vertical) {
            sprite->position(position, _edge);
            // The ninja faces right. A scale of -1 in x flips it to face left
            sprite->scale(_direction, 1);
        }
        else {
            sprite->position(_edge, position);
            // Turned by 270 degrees, the ninja faces up. The scale is applied before
            // the rotation, so a scale of -1 in x flips the ninja itself, as for the
            // ninja that is not turned, and the turned ninja then faces down
            sprite->scale(-_direction, 1);
        }
    }
};

/**
 * The scene of the example: one ninja on the bottom edge of the stage and one
 * on the right edge. It has no board-specific code.
 */
class NinjaScene {
public:
    /// The ninja that walks left and right along the bottom edge
    NinjaWalker bottom;

    /// The ninja that walks up and down along the right edge
    NinjaWalker right;

    /**
     * Add the ninjas to the stage.
     * @param stage The stage of the app
     */
    NinjaScene(craft::Stage* stage) {
        stage->backgroundColor(craft::Color8888::SaddleBrown);

        craft::float_t w = stage->width();
        craft::float_t h = stage->height();
        // The distance from the feet to the edge of the stage
        const craft::float_t margin = 4;
        // Half the width of the sprite: the distance that a ninja keeps from the ends of its path
        const craft::float_t half = ninja.width / 2;

        // The bottom ninja stops before the column that the right ninja walks in
        // The ninjas start at different steps, so that they do not move together
        bottom.begin(stage, false, h - margin, margin + half, w - margin - ninja.height - margin - half, NinjaWalker::Walk);
        right.begin(stage, true, w - margin, margin + half, h - margin - half, NinjaWalker::Scratch);
    }

    /**
     * Move the ninjas. Call it once for each call of App::update.
     * @param dt The time since the last call, in seconds
     */
    void update(craft::float_t dt) {
        bottom.update(dt);
        right.update(dt);
    }
};

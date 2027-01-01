#pragma once

#include <CraftMicro.h>
#include "resources/ninja.h"

/**
 * The picture of example 029-layered-sprite-transform: a ninja that walks
 * around the inside of a circle.
 *
 * The ninja is a LayeredSprite, and the child of a DisplayObject (the group)
 * at the centre of the stage. It stands at the bottom of the group, the radius
 * of the circle below the centre, and it never moves inside the group. The
 * stage applies the transform of the group to the ninja:
 *
 * - While the ninja plays its walk animation, the group turns, by the angle
 *   that moves the feet along the circle at the speed of the walk. The ninja
 *   is therefore drawn at every angle, not only at right angles.
 * - After a full circle the group is flipped horizontally (a scale of -1 in
 *   x). The ninja then faces the other way, and the group turns the other way.
 * - A tween with an easing function changes the scale of the group between
 *   0.5 and 1.5, so the circle and the ninja get smaller and larger.
 *
 * The ninja plays the same steps as in example 011: it walks, stands, and
 * walks on, and at one stop in four, chosen at random, it scratches and
 * stands again before it walks on.
 */
class NinjaCircleScene {
public:
    /// What the ninja does now. The steps are played in this order, and then from
    /// the start again. Scratch and StandAfter are left out at 3 of 4 stops
    enum Step {
        Walk = 0,
        StandBefore = 1,
        Scratch = 2,
        StandAfter = 3,
        StepCount = 4
    };

    /// The object at the centre of the stage that holds the ninja
    craft::DisplayObject* group;
    /// The sprite of the ninja
    craft::LayeredSprite* sprite;
    /// The current step
    int step = Walk;

    /**
     * @param app The application whose stage the picture is added to, and whose tweens are used
     */
    NinjaCircleScene(craft::App* app) {
        using namespace craft;
        _app = app;
        app->stage->backgroundColor(Color8888::SaddleBrown);
        const float_t stageWidth = app->stage->width();
        const float_t stageHeight = app->stage->height();

        // The radius of the circle that the feet are on, before the scale of the
        // group. At the largest scale of the group (1.5) the circle is 0.9 times
        // the shorter side of the stage across. It is at least 36 pixels, so that
        // the head of the ninja (32 pixels tall) does not reach the centre; on a
        // stage that is less than 108 pixels high the ninja is then partly outside
        // the stage while the group is at its largest
        _radius = (stageWidth < stageHeight ? stageWidth : stageHeight) * (float_t)0.3;
        if (_radius < 36) _radius = 36;

        group = new DisplayObject();
        group->position(stageWidth / 2, stageHeight / 2);
        app->stage->addChild(group);

        // The origin of the sprite is the anchor of its animation, which is between
        // the feet in the data of the ninja. The sprite is placed by this point, so
        // its feet are on the circle and its head points to the centre
        sprite = LayeredSprite::Create(&ninja, 0, true);
        sprite->position(0, _radius);
        group->addChild(sprite);

        // To find an animation by its name compares strings, so do it once
        _walkAnimation = sprite->animationIndex("Walk");
        _standAnimation = sprite->animationIndex("Stand");
        _scratchAnimation = sprite->animationIndex("Scratch");
        _start(Walk);

        // The tween changes _size and, when it has finished, calls the function
        // that starts the next one
        sizeDone(this);
        _place();
    }

    /**
     * Turn the group while the ninja walks, and start the next animation of the
     * ninja. Call it once for each call of App::update.
     * @param dt The time since the last call, in seconds
     */
    void update(craft::float_t dt) {
        if (step == Walk) {
            // The angle, in degrees, that moves a point of the circle by the distance
            // that the ninja walks in this time
            craft::float_t angle = SPEED * dt / _radius * (craft::float_t)57.29578;
            // The ninja faces right when the group is not flipped. A point at the
            // bottom of a circle moves to the right when the circle turns
            // anticlockwise, which is a rotation that gets smaller
            _turn -= _facing * angle;
            _turned += angle;
            if (_turned >= 360) {
                // A full circle: flip the group, so that the ninja walks back
                _turned = 0;
                _facing = -_facing;
            }
        }
        _place();

        // An animation is finished when it has played all of its repeats. The
        // sprite then stays on its last frame until another animation is started
        if (sprite->isFinished()) {
            int next = (step + 1) % StepCount;
            // After the stand, the ninja scratches at 1 stop in 4. At the others it walks on
            if (step == StandBefore && random(SCRATCH_ONE_IN) != 0) next = Walk;
            _start(next);
        }
    }

protected:
    /// The speed of the walk along the circle, in pixels of the group per second
    static constexpr craft::float_t SPEED = 20;

    /// The ninja scratches at one stop in this many
    static const int SCRATCH_ONE_IN = 4;

    /// The application
    craft::App* _app;
    /// The radius of the circle that the feet are on, in pixels of the group
    craft::float_t _radius = 36;
    /// The rotation of the group, in degrees
    craft::float_t _turn = 0;
    /// The angle that the group has turned since the last flip, in degrees
    craft::float_t _turned = 0;
    /// 1 if the ninja faces right in the group (the group is not flipped), -1 if it faces left
    craft::float_t _facing = 1;
    /// The size of the group (changed by a tween)
    craft::float_t _size = 1;
    /// True while the group gets larger
    bool _growing = false;
    /// The index of the animation "Walk"
    int _walkAnimation = 0;
    /// The index of the animation "Stand"
    int _standAnimation = 0;
    /// The index of the animation "Scratch"
    int _scratchAnimation = 0;

    /**
     * @brief Give the rotation, the size and the flip to the group
     */
    void _place() {
        group->rotation(_turn);
        // The scale of an object is along its own axes, so a negative scale in x
        // flips the group left to right at every rotation. The ninja is at x = 0
        // in the group, so the flip does not move its feet
        group->scale(_facing * _size, _size);
    }

    /**
     * @brief Start a step
     * @param newStep The step (a Step value)
     */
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

    /**
     * @brief Start the next change of the size of the group: between 0.5 and 1.5, 5 seconds each way
     * @param data The scene
     */
    static void sizeDone(void* data) {
        NinjaCircleScene* scene = (NinjaCircleScene*)data;
        scene->_growing = !scene->_growing;
        scene->_app->tweens->addTween(&scene->_size, scene->_size, scene->_growing ? 1.5 : 0.5, 5, craft::quadraticEaseInOut, sizeDone, scene);
    }
};

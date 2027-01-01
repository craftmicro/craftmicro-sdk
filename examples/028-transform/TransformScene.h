#pragma once

#include <CraftMicro.h>
#include "resources/asterix.h"
#include "resources/obelix.h"
#include "resources/dogmatix.h"

/**
 * The picture of example 028-transform: three sprites that stand on the inside
 * of a circle, in a group that turns and changes size.
 *
 * The group is a DisplayObject at the centre of the stage. The sprites are its
 * children, at 0, 120 and 240 degrees around it, each turned so that its head
 * points to the centre. The stage applies the transform of the group to its
 * children, so one rotation and one scale move all three.
 *
 * Each sprite has its origin at the middle of its top edge, so it is placed and
 * turned by the top of its head. The sprites have different heights, and each
 * is placed its own height short of the circle, so all three pairs of feet are
 * on the circle at every angle and size of the group.
 *
 * Three tweens change three numbers, and update() gives the numbers to the
 * objects: the rotation of the group, which turns at a constant speed, and,
 * with easing functions, the scale of the group and the horizontal scale of
 * Obelix. The scale of an object is along its own axes, so Obelix gets wider
 * and narrower at the angle that he stands at, and his feet stay on the circle.
 *
 * After every full turn of the group the sampling of the three sprites changes
 * between Sampling::nearest (each pixel of the display takes the color of one
 * pixel of the picture: hard pixel edges) and Sampling::bilinear, the default
 * of a sprite (each pixel of the display mixes the 4 nearest pixels of the
 * picture: smooth edges, and more time for each render). The first turn is
 * drawn with nearest sampling.
 */
class TransformScene {
public:
    /// The object at the centre of the stage that holds the three sprites
    craft::DisplayObject* group;
    /// The sprite at 0 degrees (at the bottom of the circle when the group is not turned)
    craft::Sprite* asterix;
    /// The sprite at 120 degrees
    craft::Sprite* obelix;
    /// The sprite at 240 degrees
    craft::Sprite* dogmatix;

    /**
     * @param app The application whose stage the picture is added to, and whose tweens are used
     */
    TransformScene(craft::App* app) {
        using namespace craft;
        _app = app;
        app->stage->backgroundColor(Color8888::SaddleBrown);
        const float_t stageWidth = app->stage->width();
        const float_t stageHeight = app->stage->height();

        // The radius of the circle that the feet are on, before the scale of the
        // group. It is at least 60 pixels, so that the head of Obelix (55 pixels
        // tall) does not reach the centre. At the largest scale of the group (1.5)
        // the picture is then about 210 pixels across, and on a smaller stage the
        // sprites are partly outside the stage at that moment
        _radius = (stageWidth < stageHeight ? stageWidth : stageHeight) * (float_t)0.3;
        if (_radius < 60) _radius = 60;

        group = new DisplayObject();
        group->position(stageWidth / 2, stageHeight / 2);
        app->stage->addChild(group);

        asterix = place(&::asterix, 0);
        obelix = place(&::obelix, 120);
        dogmatix = place(&::dogmatix, 240);

        // Each tween changes one number and, when it has finished, calls the
        // function that starts the next one
        turnDone(this);
        sizeDone(this);
        widthDone(this);
        update();
    }

    /**
     * @brief Give the numbers that the tweens change to the objects
     *
     * Call it once for each rendered frame.
     */
    void update() {
        group->rotation(_turn);
        group->scale(_size);
        obelix->scale(_width, 1);
    }

protected:
    /// The application
    craft::App* _app;
    /// The radius of the circle that the feet are on, in pixels of the group
    float_t _radius = 60;
    /// The rotation of the group, in degrees (changed by a tween)
    float_t _turn = 0;
    /// The scale of the group (changed by a tween)
    float_t _size = 1;
    /// The horizontal scale of Obelix (changed by a tween)
    float_t _width = 1;
    /// True while the group gets larger
    bool _growing = false;
    /// True while Obelix gets wider
    bool _widening = false;
    /// True while the sprites are drawn with bilinear sampling. It changes at the
    /// start of every turn, the first included, so the first turn is nearest
    bool _bilinear = true;

    /**
     * @brief Add a sprite to the group, with its feet on the circle
     * @param pixmap The picture of the sprite
     * @param angle  The place on the circle, in degrees. At 0 the sprite is
     *               upright at the bottom of the circle
     * @return The sprite
     */
    craft::Sprite* place(const craft::PixmapData* pixmap, float_t angle) {
        using namespace craft;
        Sprite* sprite = Sprite::Create(pixmap);
        // A sprite has bilinear sampling unless it is set. The first turn shows nearest
        sprite->sampling(craft::Sampling::nearest);
        // The sprite is placed and turned by the middle of its top edge
        sprite->origin(OriginType::centerTop);
        sprite->rotation(angle);
        // A sprite that is turned by the angle has its feet in this direction from
        // its head. The head is the height of the sprite short of the circle, in
        // that direction from the centre, so the feet are on the circle
        const float_t radians = Math::degToRad(angle);
        const float_t distance = _radius - pixmap->tileHeight;
        sprite->position(-sinf(radians) * distance, cosf(radians) * distance);
        group->addChild(sprite);
        return sprite;
    }

    /**
     * @brief Start the next turn of the group: one turn in 12 seconds, at a constant
     * speed, with the other sampling than in the turn before
     * @param data The scene
     */
    static void turnDone(void* data) {
        TransformScene* scene = (TransformScene*)data;
        scene->_bilinear = !scene->_bilinear;
        const craft::Sampling sampling = scene->_bilinear ? craft::Sampling::bilinear : craft::Sampling::nearest;
        scene->asterix->sampling(sampling);
        scene->obelix->sampling(sampling);
        scene->dogmatix->sampling(sampling);
        // easeNone changes the value by the same amount in every frame
        scene->_app->tweens->addTween(&scene->_turn, 0, 360, 12, craft::easeNone, turnDone, scene);
    }

    /**
     * @brief Start the next change of the size of the group: between 0.5 and 1.5, 5 seconds each way
     * @param data The scene
     */
    static void sizeDone(void* data) {
        TransformScene* scene = (TransformScene*)data;
        scene->_growing = !scene->_growing;
        scene->_app->tweens->addTween(&scene->_size, scene->_size, scene->_growing ? 1.5 : 0.5, 5, craft::quadraticEaseInOut, sizeDone, scene);
    }

    /**
     * @brief Start the next change of the width of Obelix: between 1 and 2 times, 1.5 seconds each way
     * @param data The scene
     */
    static void widthDone(void* data) {
        TransformScene* scene = (TransformScene*)data;
        scene->_widening = !scene->_widening;
        scene->_app->tweens->addTween(&scene->_width, scene->_width, scene->_widening ? 2 : 1, 1.5, craft::cubicEaseInOut, widthDone, scene);
    }
};

#pragma once

#include <CraftMicro.h>
#include "display/Shape.h"
#include "resources/craftmicro_background.h"
#include "resources/craftmicro_icon_flat.h"

/**
 * The picture of example 027-shape: the Craft Micro icon as a vector drawing,
 * which turns and changes size in the middle of the stage, and a small
 * mirrored copy that stays in a corner, over a background with a gradient.
 *
 * A drawing is a list of points and edges (resources/craftmicro_icon_flat.h),
 * not pixels. A Shape applies its position, scale and rotation to the points
 * and draws the edges from them, so the edges are sharp at every size and
 * angle.
 *
 * The background is a second drawing (resources/craftmicro_background.h): one
 * rectangle whose fill is a radial gradient. It does not change, so the stage
 * draws it again only where the icon was and where the icon is now.
 */
class ShapeScene {
public:
    /// The rectangle with the gradient, behind the icons
    craft::Shape* background;
    /// The icon in the middle of the stage
    craft::Shape* icon;
    /// The small copy in the corner
    craft::Shape* small;

    /**
     * @param app The application whose stage the picture is added to
     */
    ShapeScene(craft::App* app) {
        using namespace craft;
        // The color at the centre of the gradient. The background covers the stage,
        // so this color is not seen
        app->stage->backgroundColor(0x81776c);
        const float_t stageWidth = app->stage->width();
        const float_t stageHeight = app->stage->height();

        // The rectangle is 320 x 240 pixels with its origin at its centre, where the
        // gradient has its centre too. It is enlarged if the stage is larger, and on
        // a smaller stage its outer parts are outside the stage. The gradient is
        // scaled with the shape
        const float_t coverX = stageWidth / 320;
        const float_t coverY = stageHeight / 240;
        const float_t cover = (coverX > coverY) ? coverX : coverY;
        background = Shape::Create(&craftmicro_background);
        background->position(stageWidth / 2, stageHeight / 2);
        background->scale((cover > 1) ? cover : 1);
        app->stage->addChild(background);

        // The drawing has its origin at its centre (the importer's option o-centre),
        // so the position of the Shape is the centre of the icon, and the icon turns
        // about it. The icon is 188 x 133 pixels, and a circle of 232 pixels holds
        // it at every angle
        _fit = (stageWidth < stageHeight ? stageWidth : stageHeight) / 232;
        icon = Shape::Create(&craftmicro_icon_flat);
        icon->position(stageWidth / 2, stageHeight / 2);
        app->stage->addChild(icon);

        // A negative scale in one direction mirrors the drawing
        small = Shape::Create(&craftmicro_icon_flat);
        small->scale(-_fit / 5, _fit / 5);
        small->position(stageWidth - 24 * _fit, 18 * _fit);
        app->stage->addChild(small);

        update(0);
    }

    /**
     * @brief Turn the icon and change its size
     * @param dt The time since the last call, in seconds
     */
    void update(float_t dt) {
        _time += dt;
        // One turn in 18 seconds
        icon->rotation(_time * 20);
        // Between 0.3 and 1.0 of the size that fits the stage, in a cycle of 8 seconds
        icon->scale(_fit * ((float_t)0.65 + (float_t)0.35 * sinf(_time * (float_t)0.785)));
    }

protected:
    /// The scale at which the icon fits the stage at every angle
    float_t _fit = 1;
    /// The time since the scene was made, in seconds
    float_t _time = 0;
};

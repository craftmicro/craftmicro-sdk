#pragma once

#include <CraftMicro.h>
#include "display/Shape.h"
#include "resources/craftmicro_icon_flat.h"

/**
 * The picture of example 027-shape: the Craft Micro icon as a vector drawing,
 * which turns and changes size in the middle of the stage, and a small
 * mirrored copy that stays in a corner.
 *
 * The drawing is a list of points and edges (resources/craftmicro_icon_flat.h),
 * not pixels. A Shape applies its position, scale and rotation to the points
 * and draws the edges from them, so the edges are sharp at every size and
 * angle.
 */
class ShapeScene {
public:
    /// The icon in the middle of the stage
    craft::Shape* icon;
    /// The small copy in the corner
    craft::Shape* small;

    /**
     * @param app The application whose stage the picture is added to
     */
    ShapeScene(craft::App* app) {
        using namespace craft;
        // The color behind the icon in the SVG file. The header was made without
        // that rectangle (the importer's option x-background)
        app->stage->backgroundColor(0x81776c);
        const float_t stageWidth = app->stage->width();
        const float_t stageHeight = app->stage->height();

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

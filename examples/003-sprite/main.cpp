#include <CraftMicro.h>
#include "TFT_eSPI_display.h"
#include "resources/asterix.h"
#include "resources/obelix.h"
#include "resources/dogmatix.h"

using namespace craft;

App* app;

/**
 * Add Asterix, Obelix and Dogmatix to the stage as one group.
 *
 * The three sprites are children of a container. The container is turned and
 * flipped, and the sprites follow the transform of their parent: a sprite is
 * drawn turned by 90, 180 or 270 degrees, and flipped by a scale of -1.
 *
 * @param x        The position of the group: the point on the ground between Asterix and Obelix
 * @param y        The position of the group
 * @param rotation The rotation in degrees, clockwise. Must be a multiple of 90
 * @param scaleX   -1 to flip the group horizontally, or 1. The group is flipped before it
 *                 is turned, so its own left and right are swapped at every rotation
 * @param scaleY   -1 to flip the group vertically (its own top and bottom), or 1
 */
void addGroup(float_t x, float_t y, float_t rotation, float_t scaleX, float_t scaleY) {
    // The container draws nothing itself. Its position is the point that the group turns around
    DisplayObject* group = new DisplayObject();
    app->stage->addChild(group);
    group->position(x, y);
    group->rotation(rotation);
    group->scale(scaleX, scaleY);

    // Create an Asterix sprite and put it in the group. Its origin is at its
    // feet, so its position in the group is where it stands
    Sprite* asterixSprite = Sprite::Create(&asterix, 0);
    group->addChild(asterixSprite);
    asterixSprite->origin(OriginType::centerBottom, true);
    asterixSprite->position(-18, 0);

    // Create an Obelix sprite and put it in the group
    Sprite* obelixSprite = Sprite::Create(&obelix, 0);
    group->addChild(obelixSprite);
    obelixSprite->origin(OriginType::centerBottom, true);
    obelixSprite->position(18, 0);

    // Add a Dogmatix sprite and add it as a child of Obelix.
    // This means that it will move with Obelix and is treated as
    // part of obelix.
    Sprite* dogmatixSprite = Sprite::Create(&dogmatix);
    obelixSprite->addChild(dogmatixSprite);
    dogmatixSprite->origin(OriginType::centerBottom, true);
    dogmatixSprite->position(-16, 0);
}

void setup() {
    // Create a new application
    app = new App(new TFTeSPIDisplay(0, 1));

    // Set background color
    app->stage->backgroundColor(Color8888::SaddleBrown);

    float_t w = app->stage->width();
    float_t h = app->stage->height();
    // The distance from the feet to the edge of the display
    const float_t margin = 5;

    // Bottom edge: not turned
    addGroup(w / 2, h - margin, 0, 1, 1);

    // Left edge: turned by 90 degrees
    addGroup(margin, h / 2, 90, 1, 1);

    // Top edge: turned by 180 degrees, and flipped horizontally
    addGroup(w / 2, margin, 180, -1, 1);

    // Right edge: turned by 270 degrees, and flipped horizontally
    addGroup(w - margin, h / 2, 270, -1, 1);
}

void loop() {
    // Call update as often as possible
    app->update();
}

#pragma once

#include <CraftMicro.h>
#include "display/World.h"
#include "resources/font_PixelSix.h"
#include "resources/tiny_town_tiles.h"
#include "resources/tiny_world.h"
#include "resources/hero.h"

/**
 * The picture of example 017-world: a character that walks through a small
 * level, in front of some objects and behind others, and a panel beside it.
 *
 * The level has two layers. The ground layer is a grid of tiles and is always
 * behind the character. The objects layer has no grid: its trees, buildings,
 * well and sign are placements, each with a depth line at its base. The World
 * draws the character in front of a placement when the feet of the character
 * are at or below that line, and behind it otherwise.
 */
class WorldScene {
public:
    /// The level: tilesheet, prefabs and layers. It is data, not a display object
    craft::TileMap* tileMap;
    /// The display object that draws the level and holds the character
    craft::World* world;
    /// The character. Its position is in pixels of the tile map
    craft::LayeredSprite* hero;
    /// The panel beside the map
    craft::Box* panel;
    /// The text on the panel
    craft::Text* label;

    /**
     * @param app The application whose stage the picture is added to
     */
    WorldScene(craft::App* app) {
        using namespace craft;
        app->stage->backgroundColor(Color8888::Black);
        const int stageWidth = (int)app->stage->width();
        const int stageHeight = (int)app->stage->height();
        const int panelWidth = stageWidth / 4;
        const int mapWidth = stageWidth - panelWidth;

        // tiny_town_tiles.h is the tilesheet. tiny_world.h has the prefabs and the layers
        tileMap = new TileMap(&tiny_town_tiles, &tiny_world_prefabs, &tiny_world_map);

        // The World fills the area to the left of the panel and shows the top-left
        // corner of the level. The characters are drawn in depth order with the
        // placements of the objects layer
        world = World::Create(tileMap, 0, 0, mapWidth, stageHeight, TINY_WORLD_LAYER_OBJECTS);
        app->stage->addChild(world);

        // The character. Its origin is at the centre of its bottom edge (its feet), so
        // its y position is its depth line and addCharacter needs no depth offset
        hero = LayeredSprite::Create(&::hero, HERO_ANIM_WALK, true);
        hero->origin(OriginType::centerBottom, true);
        hero->position(_path[0][0], _path[0][1]);
        world->addCharacter(hero);
        _x = _path[0][0];
        _y = _path[0][1];

        // The panel is added after the World, so it is drawn over a character that
        // walks out of the view: the World does not clip its characters
        panel = Box::Create(mapWidth, 0, panelWidth, stageHeight);
        panel->color = 0x262b44;
        app->stage->addChild(panel);
        Box* edge = Box::Create(mapWidth, 0, 2, stageHeight);
        edge->color = 0x5a6988;
        app->stage->addChild(edge);

        label = Text::Create(&PixelSix);
        label->text("menu");
        label->width(panelWidth);
        label->align(TextAlign::center);
        label->wrap(TextWrap::none);
        label->color(Color8888::White);
        label->x(mapWidth);
        label->y((stageHeight - (int)label->height()) / 2);
        app->stage->addChild(label);
    }

    /**
     * @brief Move the character along its path. Call before each App::update
     *
     * @param dt The time since the last call, in seconds
     */
    void update(craft::float_t dt) {
        using namespace craft;
        float_t distance = dt * _speed;
        while (distance > 0) {
            float_t dx = _path[_target][0] - _x;
            float_t dy = _path[_target][1] - _y;
            float_t remaining = fabsf(dx) + fabsf(dy);     // Every part of the path is horizontal or vertical
            if (remaining <= distance) {
                // The corner is reached: go on to the next one, and turn around at the ends
                _x = _path[_target][0];
                _y = _path[_target][1];
                distance -= remaining;
                if ((_target + _step < 0) || (_target + _step >= _pathLength)) _step = -_step;
                _target += _step;
                continue;
            }
            _x += dx / remaining * distance;
            _y += dy / remaining * distance;
            // The parts are drawn for a character that faces left. Mirror it to face right
            if (dx > 0) _face(HERO_ANIM_WALK_FLIPPED);
            else if (dx < 0) _face(HERO_ANIM_WALK);
            distance = 0;
        }
        // The position is set only when it changes by a whole pixel, because every
        // change redraws the character
        int x = (int)(_x + 0.5f);
        int y = (int)(_y + 0.5f);
        if ((x != (int)hero->x()) || (y != (int)hero->y())) hero->position(x, y);
    }

private:
    // The corners of the path, as positions of the feet in pixels of the tile map.
    // The character walks from the first to the last and back. The first part is in
    // front of a row of objects, the second is behind the same row, and the third is
    // behind a building and a group of trees
    static const int _pathLength = 6;
    const int _path[_pathLength][2] = {
        { 24, 118 }, { 224, 118 }, { 224, 108 }, { 24, 108 }, { 24, 60 }, { 224, 60 },
    };
    // Pixels per second
    const craft::float_t _speed = 30;

    craft::float_t _x = 0;
    craft::float_t _y = 0;
    int _target = 1;
    int _step = 1;
    int _animation = HERO_ANIM_WALK;

    void _face(int animation) {
        if (animation == _animation) return;
        _animation = animation;
        hero->animation(animation);
        hero->dirty();
    }
};

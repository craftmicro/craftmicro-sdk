#pragma once

#include <CraftMicro.h>
#include "display/TileMapLayer.h"
#include "resources/font_PixelSix.h"
#include "resources/tiny_town_tiles.h"
#include "resources/tiny_town.h"

/**
 * The picture of example 016-tile-map: a part of a tile map, and a panel with
 * the word "menu" beside it.
 *
 * The panel is on the right and is a quarter of the width of the stage. The
 * map is drawn in the area that remains. The tile map is larger than that
 * area, so only a part of it is visible.
 */
class TileMapScene {
public:
    /// The level: tilesheet, prefabs and layers. It is data, not a display object
    craft::TileMap* tileMap;
    /// The display object that draws a part of one layer of the level
    craft::TileMapLayer* map;
    /// The panel beside the map
    craft::Box* panel;
    /// The text on the panel
    craft::Text* label;

    /**
     * @param app The application whose stage the picture is added to
     */
    TileMapScene(craft::App* app) {
        using namespace craft;
        app->stage->backgroundColor(Color8888::Black);
        const int stageWidth = (int)app->stage->width();
        const int stageHeight = (int)app->stage->height();
        const int panelWidth = stageWidth / 4;
        const int mapWidth = stageWidth - panelWidth;

        // The three parts of the level are constant data in the resource headers.
        // tiny_town_tiles.h is the tilesheet. tiny_town.h has the prefabs and the layers
        tileMap = new TileMap(&tiny_town_tiles, &tiny_town_prefabs, &tiny_town_map);

        // The tile map has one layer. Its grid holds the ground and the buildings, and
        // its placements are the trees that are not aligned to the grid. The layer
        // fills the area to the left of the panel. The view is the pixel of the tile
        // map that is drawn at the top-left corner of the layer. Here that is the
        // corner of the cell in column 9, row 0, where two groups of trees are
        map = TileMapLayer::Create(tileMap, TINY_TOWN_LAYER_TOWN, 0, 0, mapWidth, stageHeight);
        map->view(9 * TINY_TOWN_TILE_WIDTH, 0 * TINY_TOWN_TILE_HEIGHT);
        app->stage->addChild(map);

        // The panel, with a lighter line along the edge that touches the map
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
        // The height of the text is calculated from the font. Half of the space
        // that is left is above the text
        label->y((stageHeight - (int)label->height()) / 2);
        app->stage->addChild(label);
    }
};

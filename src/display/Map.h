#pragma once

#include "data/TileMap.h"
#include "display/DisplayObject.h"
#include "utils/MemoryPool.h"

namespace craft {

    /**
     * @brief A display object that draws a TileMap (a tiled level).
     *
     * A TileMap is the data of the level. A Map is the object on the stage that draws the
     * part of one TileMap that is inside its view. The width and height of the Map are the
     * size of the view in pixels, and view() sets which pixel of the tile map is at the
     * top-left corner of the Map. The parts of the view that are outside the tile map are
     * transparent.
     */
    class Map : public DisplayObject, public MemoryPool<Map> {
    public:
        /**
         * @brief Create a new object or take one from the pool
         *
         * @param tileMap The tile map to draw. The Map does not delete it
         * @param x The x position of the Map
         * @param y The y position of the Map
         * @param w The width of the Map (the width of the view), in pixels
         * @param h The height of the Map (the height of the view), in pixels
         * @return Map* The new object
         */
        static Map* Create(TileMap* tileMap, int16_t x, int16_t y, int16_t w, int16_t h);

        /**
         * @brief Reset the object back to default settings
         */
        void reset() override;

        /**
         * @brief Set the tile map that is drawn
         * @param tileMap The tile map. The Map does not delete it
         */
        void tileMap(TileMap* tileMap);

        /**
         * @return TileMap* The tile map that is drawn
         */
        TileMap* tileMap();

        /**
         * @brief Set the position of the view
         *
         * @param x The x position, in pixels of the tile map, that is drawn at the left edge of the Map
         * @param y The y position, in pixels of the tile map, that is drawn at the top edge of the Map
         */
        void view(int32_t x, int32_t y);

        /**
         * @return int32_t The x position of the view, in pixels of the tile map
         */
        int32_t viewX();

        /**
         * @return int32_t The y position of the view, in pixels of the tile map
         */
        int32_t viewY();

        /**
         * @brief Write a run of pixels of one line
         * @param rx The x position of the first pixel in local coordinates
         * @param ry The y position in local coordinates
         * @param count The number of pixels
         * @param out (out) The pixels, as ARGB
         */
        void renderSpan(int16_t rx, int16_t ry, int16_t count, color8888* out) override;

        /**
         * @return true if every pixel of the Map is opaque: the tile map has no transparent
         * pixels and the view is inside it
         */
        bool isOpaque() override;

    protected:
        TileMap* _tileMap = nullptr;
        int32_t _viewX = 0;
        int32_t _viewY = 0;
    };

}

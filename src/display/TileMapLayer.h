#pragma once

#include "data/TileMap.h"
#include "display/DisplayObject.h"
#include "utils/MemoryPool.h"

namespace craft {

    /**
     * @brief A display object that draws one layer of a TileMap (a tiled level).
     *
     * A TileMap is the data of the level. A TileMapLayer is the object on the stage that
     * draws the part of one layer of a TileMap that is inside its view: first the grid
     * of the layer, then its placements over the grid. The width and height of the
     * TileMapLayer are the size of the view in pixels, and view() sets which pixel of
     * the tile map is at the top-left corner of the TileMapLayer. The parts of the view
     * that are outside the tile map, or that the layer does not cover, are transparent.
     *
     * To draw a tile map with several layers, add one TileMapLayer for each layer to the
     * stage, from layer 0 upward, and give them all the same view. Other display objects
     * (characters) can be added between two of them.
     */
    class TileMapLayer : public DisplayObject, public MemoryPool<TileMapLayer> {
    public:
        /**
         * @brief Create a new object or take one from the pool
         *
         * @param tileMap The tile map to draw. The TileMapLayer does not delete it
         * @param layer The layer of the tile map to draw (0 is the bottom layer)
         * @param x The x position of the TileMapLayer
         * @param y The y position of the TileMapLayer
         * @param w The width of the TileMapLayer (the width of the view), in pixels
         * @param h The height of the TileMapLayer (the height of the view), in pixels
         * @return TileMapLayer* The new object
         */
        static TileMapLayer* Create(TileMap* tileMap, uint8_t layer, int16_t x, int16_t y, int16_t w, int16_t h);

        /**
         * @brief Reset the object back to default settings
         */
        void reset() override;

        /**
         * @brief Set the tile map and the layer that is drawn
         * @param tileMap The tile map. The TileMapLayer does not delete it
         * @param layer The layer of the tile map (0 is the bottom layer)
         */
        void tileMap(TileMap* tileMap, uint8_t layer = 0);

        /**
         * @return TileMap* The tile map that is drawn
         */
        TileMap* tileMap();

        /**
         * @return uint8_t The layer of the tile map that is drawn
         */
        uint8_t layer();

        /**
         * @brief Set the position of the view
         *
         * @param x The x position, in pixels of the tile map, that is drawn at the left edge of the TileMapLayer
         * @param y The y position, in pixels of the tile map, that is drawn at the top edge of the TileMapLayer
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
         * @brief Set which parts of the layer this object draws
         *
         * By default an object draws the grid and all placements. World uses this to
         * draw one layer with several objects, with the characters between them: the
         * first draws the grid and the placements behind the first character, and so on.
         * The y position of a placement is its depth line.
         *
         * @param grid true to draw the grid
         * @param minDepth The lowest y position of a placement that is drawn
         * @param maxDepth The highest y position of a placement that is drawn
         * @param redraw true to redraw the object. With false, the caller makes sure that every pixel that changes is redrawn
         */
        void parts(bool grid, int32_t minDepth = INT16_MIN, int32_t maxDepth = INT16_MAX, bool redraw = true);

        /**
         * @brief Redraw the area of a placement, where it is inside this object
         *
         * @param placement The placement
         */
        void dirtyPlacement(const PlacementData& placement);

        /**
         * @brief Add a placement to the layer and redraw the area of the placement
         *
         * The same as TileMap::addPlacement for this layer. If other TileMapLayer objects
         * draw the same layer, call dirtyPlacement on them.
         *
         * @param prefab The index of the prefab (the header of the map defines a name for each)
         * @param x The x position of the origin of the prefab, in pixels of the tile map
         * @param y The y position of the origin of the prefab (its depth line), in pixels of the tile map
         * @param flags Flags (see PlacementFlag)
         * @param effect 0 for no effect, or the number of an effect of the prefab map plus 1
         * @return uint32_t The id of the placement, or CRAFTMICRO_TILEMAP_NO_PLACEMENT if it was not added
         */
        uint32_t addPlacement(uint16_t prefab, int16_t x, int16_t y, uint8_t flags = 0, uint8_t effect = 0);

        /**
         * @brief Remove a placement from the layer and redraw the area where it was
         *
         * The same as TileMap::removePlacement for this layer.
         *
         * @param id The id of the placement: its index for a placement in flash memory, or the value that addPlacement returned
         * @return true if the placement existed and is now removed
         */
        bool removePlacement(uint32_t id);

        /**
         * @brief Write a run of pixels of one line
         * @param rx The x position of the first pixel in local coordinates
         * @param ry The y position in local coordinates
         * @param count The number of pixels
         * @param out (out) The pixels, as ARGB
         */
        void renderSpan(int16_t rx, int16_t ry, int16_t count, color8888* out) override;

        /**
         * @return true if every pixel of the TileMapLayer is opaque: it draws the grid, the
         * grid of the layer has no transparent pixels and the view is inside the tile map
         */
        bool isOpaque() override;

    protected:
        TileMap* _tileMap = nullptr; ///< The tile map that holds the layer
        uint8_t _layer = 0; ///< The number of the layer in the tile map
        bool _grid = true; ///< Whether this object draws the grid of the layer (see parts)
        int32_t _minDepth = INT16_MIN; ///< The lowest y position of a placement that this object draws (see parts)
        int32_t _maxDepth = INT16_MAX; ///< The highest y position of a placement that this object draws (see parts)
        int32_t _viewX = 0; ///< The x position in the layer, in pixels, of the left edge of this object
        int32_t _viewY = 0; ///< The y position in the layer, in pixels, of the top edge of this object
    };

}

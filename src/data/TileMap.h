#pragma once

#include "Prefab.h"

namespace craft {

    #define CRAFTMICRO_TILEMAP_MAGIC 0xB5746D
    #define CRAFTMICRO_TILEMAP_VERSION 0x02

    /**
     * The value of a cell of a grid that has nothing in it
     */
    #define CRAFTMICRO_TILEMAP_EMPTY 0xFFFF

    /**
     * The value that TileMap::addPlacement returns when it has not added a placement
     */
    #define CRAFTMICRO_TILEMAP_NO_PLACEMENT 0xFFFFFFFF

    /**
     * @brief Flags of one layer of a tile map (TileMapLayerData::flags)
     */
    enum class TileMapLayerFlag {
        Opaque = 0b00000001, ///< Every cell of the grid is covered by an opaque tile, so no pixel of the layer is transparent
    };

    /**
     * @brief One layer of a tile map in flash memory
     *
     * A layer has a grid, placements, or both. The grid is drawn first and the
     * placements are drawn over it.
     */
    struct TileMapLayerData {
        /**
         * The grid: height x width values, row by row, or nullptr for a layer without a
         * grid. A value is one of:
         *   - CRAFTMICRO_TILEMAP_EMPTY: nothing
         *   - Less than TileMapData::tilesheetTileCount: the index of a tile of the tilesheet
         *   - Otherwise: (value - tilesheetTileCount) is the index of a tile stack
         */
        const uint16_t* cells;
        /**
         * The placements, sorted by y. Placements with the same y are drawn in the
         * order in which they are stored
         */
        const PlacementData* placements;
        /**
         * The number of placements
         */
        uint16_t placementCount;
        /**
         * Flags (see TileMapLayerFlag)
         */
        uint8_t flags;
        /**
         * Reserved
         */
        uint8_t reserved;
    };

    /**
     * @brief A tile map in flash memory: the layers of a level
     *
     * Layer 0 is at the bottom. Every grid has width x height cells. The data is made by
     * extras/scripts/maps/tilemap_to_h.py.
     */
    struct TileMapData {
        /**
         * Header:
         *   - The upper 3 bytes are µtm (craft micro tile map: 0xB5746D)
         *   - The lowest byte is the version (current 0x02)
         */
        uint32_t header;
        /**
         * Width of the map, in cells
         */
        uint16_t width;
        /**
         * Height of the map, in cells
         */
        uint16_t height;
        /**
         * Number of layers
         */
        uint8_t layerCount;
        /**
         * Reserved
         */
        uint8_t reserved;
        /**
         * The number of tiles in the tilesheet that the map was made for
         */
        uint16_t tilesheetTileCount;
        /**
         * The layers
         */
        const TileMapLayerData* layers;
    };

    /**
     * @brief A tile map: a level that is drawn from a tilesheet, in layers.
     *
     * A TileMap is data, not a display object; TileMapLayer (display/TileMapLayer.h) is
     * the display object that draws one layer of it. The TileMap holds the three parts of
     * the level, which are in flash memory, and reads the pixels of the tilesheet.
     *
     * Each layer has a grid of cells, a list of placements, or both. A cell holds a tile
     * or a stack of tiles and is aligned to the grid. A placement is a prefab (an object
     * made of several tiles) at any pixel position. Placements can be added and removed
     * while the program runs: the changes are kept in RAM, and the data in flash memory
     * is not changed. A TileMapLayer that draws the layer must then be redrawn, which
     * the methods of TileMapLayer with the same names do.
     */
    class TileMap {
    public:
        /**
         * The pixmap that contains the tiles of the tile map
         */
        const PixmapData* tilesheet;
        /**
         * The prefabs, tile stacks and effects that the tile map uses
         */
        const PrefabMapData* prefabMap;
        /**
         * The layers of the tile map
         */
        const TileMapData* map;

        /**
         * @brief Construct a new TileMap object
         *
         * Asserts that the headers of the prefab map and the tile map have the correct
         * magic number and version, and that the tile map was made for a tilesheet with
         * this number of tiles. If the tilesheet has a palette, allocates memory for it.
         *
         * @param tilesheet The pixmap that contains the tiles of the map
         * @param prefabMap The prefabs that the map uses
         * @param map The layers of the map
         */
        TileMap(const PixmapData* tilesheet, const PrefabMapData* prefabMap, const TileMapData* map);
        /**
         * @brief Destroy the TileMap object
         */
        ~TileMap();

        /**
         * @return int32_t The width of the map in pixels
         */
        int32_t pixelWidth() const { return (int32_t)map->width * tilesheet->tileWidth; }

        /**
         * @return int32_t The height of the map in pixels
         */
        int32_t pixelHeight() const { return (int32_t)map->height * tilesheet->tileHeight; }

        /**
         * @param layer The layer (0 is the bottom layer)
         * @return true if no pixel of the layer is transparent inside the map
         */
        bool isOpaque(uint8_t layer) const;

        /**
         * @brief Get the value of one cell of the grid of one layer
         *
         * @param layer The layer (0 is the bottom layer)
         * @param column The column of the cell
         * @param row The row of the cell
         * @return uint16_t The value (see TileMapLayerData::cells), or CRAFTMICRO_TILEMAP_EMPTY outside the map or without a grid
         */
        uint16_t cell(uint8_t layer, int32_t column, int32_t row) const;

        /**
         * @brief Get a run of pixels of one line of the grid of one layer
         *
         * Every pixel of the run is written. Pixels outside the map, and pixels that no
         * tile covers, are transparent (0).
         *
         * @param layer The layer
         * @param x The x position of the first pixel, in pixels of the tile map
         * @param y The y position of the line, in pixels of the tile map
         * @param count The number of pixels
         * @param out (out) The pixels, as ARGB
         */
        void readGrid(uint8_t layer, int32_t x, int32_t y, int32_t count, color8888* out);

        /**
         * @brief Draw the placements of one layer over a run of pixels of one line
         *
         * The placements are drawn in the order of their y position (their depth line).
         * Only the placements whose y position is from minDepth to maxDepth are drawn,
         * which is how World draws the placements behind a character and those in
         * front of it with two objects.
         *
         * @param layer The layer
         * @param x The x position of the first pixel, in pixels of the tile map
         * @param y The y position of the line, in pixels of the tile map
         * @param count The number of pixels
         * @param out (in/out) The pixels to draw over, as ARGB
         * @param minDepth The lowest y position of a placement that is drawn
         * @param maxDepth The highest y position of a placement that is drawn
         */
        void blendPlacements(uint8_t layer, int32_t x, int32_t y, int32_t count, color8888* out, int32_t minDepth = INT16_MIN, int32_t maxDepth = INT16_MAX);

        /**
         * @brief The number of placements of a layer that are in flash memory
         *
         * Their ids are 0 to this number minus 1, in the order in which they are stored
         * (sorted by y).
         *
         * @param layer The layer
         * @return uint16_t The number of placements
         */
        uint16_t placementCount(uint8_t layer) const;

        /**
         * @brief Add a placement to a layer. It is kept in RAM (12 bytes)
         *
         * @param layer The layer
         * @param prefab The index of the prefab (the header of the map defines a name for each)
         * @param x The x position of the origin of the prefab, in pixels of the tile map
         * @param y The y position of the origin of the prefab (its depth line), in pixels of the tile map
         * @param flags Flags (see PlacementFlag)
         * @param effect 0 for no effect, or the number of an effect of the prefab map plus 1
         * @return uint32_t The id of the placement, or CRAFTMICRO_TILEMAP_NO_PLACEMENT if the layer or the prefab does not exist
         */
        uint32_t addPlacement(uint8_t layer, uint16_t prefab, int16_t x, int16_t y, uint8_t flags = 0, uint8_t effect = 0);

        /**
         * @brief Remove a placement from a layer
         *
         * A placement that is in flash memory is marked as removed in RAM (1 bit for each
         * placement of the layer, allocated at the first removal).
         *
         * @param layer The layer
         * @param id The id of the placement: its index for a placement in flash memory, or the value that addPlacement returned
         * @return true if the placement existed and is now removed
         */
        bool removePlacement(uint8_t layer, uint32_t id);

        /**
         * @brief Get the area that a placement is drawn in
         *
         * @param placement The placement
         * @param x (out) The x position of the area, in pixels of the tile map
         * @param y (out) The y position of the area
         * @param w (out) The width of the area
         * @param h (out) The height of the area
         * @return true if the prefab of the placement exists
         */
        bool placementBounds(const PlacementData& placement, int32_t& x, int32_t& y, int32_t& w, int32_t& h) const;

        /**
         * @brief Get a placement
         *
         * @param layer The layer
         * @param id The id of the placement
         * @param placement (out) The placement
         * @return true if the placement exists and is not removed
         */
        bool getPlacement(uint8_t layer, uint32_t id, PlacementData& placement) const;

    private:
        // A placement that was added while the program runs
        struct AddedPlacement {
            PlacementData data;
            uint32_t id;
        };

        // The changes to the placements of one layer
        struct LayerState {
            uint8_t* removed = nullptr;         // One bit for each placement in flash memory, or nullptr if none is removed
            AddedPlacement* added = nullptr;    // Sorted by y
            uint16_t addedCount = 0;
            uint16_t addedCapacity = 0;
        };

        // Reads the pixels of the tilesheet
        Pixmap _pixmap;

        // One line of one tile, for drawing an item over what is under it
        color8888* _tilePixels = nullptr;

        LayerState* _layers = nullptr;

        // The id of the next placement that is added
        uint32_t _nextId = 0x80000000;

        // Read a run of pixels of a flipped and rotated tile. x + count must not be more
        // than the tile width
        void _readTile(uint16_t index, uint8_t transforms, int32_t x, int32_t y, int32_t count, color8888* out);

        // Change a run of pixels with an effect (effect is the number plus 1, not 0)
        void _applyEffect(uint8_t effect, color8888* px, int32_t count);

        // Draw one placement over a run of pixels of one line
        void _blendPlacement(const PlacementData& placement, int32_t x, int32_t y, int32_t count, color8888* out);
    };

}

#pragma once

#include "Prefab.h"

namespace craft {

    #define CRAFTMICRO_TILEMAP_MAGIC 0xB5746D
    #define CRAFTMICRO_TILEMAP_VERSION 0x01

    /**
     * The value of a cell of a tile map that has nothing in it
     */
    #define CRAFTMICRO_TILEMAP_EMPTY 0xFFFF

    /**
     * The largest number of items that are drawn in one cell, over all layers
     */
    #define CRAFTMICRO_TILEMAP_MAX_ITEMS 8

    /**
     * @brief Flags of a tile map (TileMapData::flags)
     */
    enum class TileMapFlag {
        Opaque = 0b00000001, ///< Every cell of the map is covered by an opaque tile, so no pixel of the map is transparent
    };

    /**
     * @brief Flags of one tile of the tilesheet (TileMapData::tileFlags)
     */
    enum class TileFlag {
        Opaque = 0b00000001, ///< Every pixel of the tile is opaque
        Empty = 0b00000010, ///< Every pixel of the tile is transparent
    };

    /**
     * @brief The grid of a tile map in flash memory: which tile or prefab tile is in each cell
     *
     * The map has one or more layers. Each layer is a grid of width x height cells, and
     * layer 0 is at the bottom. The data is made by extras/scripts/maps/tilemap_to_h.py.
     */
    struct TileMapData {
        /**
         * Header:
         *   - The upper 3 bytes are µtm (craft micro tile map: 0xB5746D)
         *   - The lowest byte is the version (current 0x01)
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
         * Flags (see TileMapFlag)
         */
        uint8_t flags;
        /**
         * The number of tiles in the tilesheet that the map was made for
         */
        uint16_t tilesheetTileCount;
        /**
         * The cells: layerCount x height x width values, layer by layer and row by row.
         * A value is one of:
         *   - CRAFTMICRO_TILEMAP_EMPTY: nothing
         *   - Less than tilesheetTileCount: the index of a tile of the tilesheet
         *   - Otherwise: (value - tilesheetTileCount) is the index of a prefab tile
         */
        const uint16_t* cells;
        /**
         * One byte of flags for each tile of the tilesheet (see TileFlag)
         */
        const uint8_t* tileFlags;
    };

    /**
     * @brief One tilesheet tile to draw in a cell. Used by TileMap::getItems
     */
    struct TileMapItem {
        uint16_t index;     ///< The index of the tile in the tilesheet
        uint8_t position;   ///< The offset (see PrefabItemData::position)
        uint8_t transforms; ///< The transforms (see PrefabTransformFlag)
        uint32_t transformData; ///< Data of the Stamp, Alpha and Tint transforms (see PrefabItemData::transformData)
    };

    /**
     * @brief A tile map: a tiled level that is drawn from a tilesheet and a set of prefabs.
     *
     * A TileMap is data, not a display object; Map (display/Map.h) is the display object
     * that draws one. The TileMap holds the three parts of the level, which are in flash
     * memory, and reads the pixels of the tilesheet. Several Map objects can draw the same
     * TileMap.
     */
    class TileMap {
    public:
        /**
         * The pixmap that contains the tiles of the tile map
         */
        const PixmapData* tilesheet;
        /**
         * The prefabs that the tile map uses
         */
        const PrefabMapData* prefabMap;
        /**
         * The grid of the tile map
         */
        const TileMapData* map;

        /**
         * @brief Construct a new TileMap object
         *
         * Asserts that the headers of the prefab map and the grid have the correct magic
         * number and version, and that the grid was made for a tilesheet with this number
         * of tiles. If the tilesheet has a palette, allocates memory for it.
         *
         * @param tilesheet The pixmap that contains the tiles of the map
         * @param prefabMap The prefabs that the map uses
         * @param map The grid of the map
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
         * @return true if no pixel of the map is transparent
         */
        bool isOpaque() const { return map->flags & (uint8_t)TileMapFlag::Opaque; }

        /**
         * @brief Get the value of one cell of one layer
         *
         * @param layer The layer (0 is the bottom layer)
         * @param column The column of the cell
         * @param row The row of the cell
         * @return uint16_t The value (see TileMapData::cells), or CRAFTMICRO_TILEMAP_EMPTY outside the map
         */
        uint16_t cell(uint8_t layer, int32_t column, int32_t row) const;

        /**
         * @brief Get the tilesheet tiles to draw in one cell, from the bottom to the top
         *
         * The items of all layers are combined. Items that are under an item which covers
         * the whole cell with opaque pixels are left out, because they cannot be seen.
         *
         * @param column The column of the cell
         * @param row The row of the cell
         * @param items (out) The items. Must have space for CRAFTMICRO_TILEMAP_MAX_ITEMS items
         * @param firstIsOpaque (out) true if the first item covers the whole cell with opaque pixels
         * @return int The number of items
         */
        int getItems(int32_t column, int32_t row, TileMapItem* items, bool& firstIsOpaque) const;

        /**
         * @brief Get a run of pixels of one line of one cell
         *
         * Pixels that no item covers are transparent (0).
         *
         * @param items The items of the cell, from getItems
         * @param itemCount The number of items
         * @param firstIsOpaque The value that getItems gave
         * @param tx The x position of the first pixel in the cell
         * @param ty The y position of the line in the cell
         * @param count The number of pixels. tx + count must not be more than the tile width
         * @param out (out) The pixels
         */
        void getPixels(const TileMapItem* items, int itemCount, bool firstIsOpaque, int32_t tx, int32_t ty, int32_t count, color8888* out);

    private:
        // Reads the pixels of the tilesheet
        Pixmap _pixmap;

        // One line of one tile, for drawing an item over the items under it
        color8888* _tilePixels = nullptr;

        // Read a run of pixels of the flipped and rotated tile of an item, without its offset.
        // x + count must not be more than the tile width
        void _readTile(const TileMapItem& item, int32_t x, int32_t y, int32_t count, color8888* out);

        // Read a run of pixels of one item into 'out', with all its transforms. Returns the
        // number of pixels written and sets 'first' to the index in the run of the first one.
        // Pixels of the run that the item does not cover are not written
        int32_t _getItemPixels(const TileMapItem& item, int32_t tx, int32_t ty, int32_t count, color8888* out, int32_t& first);
    };

}

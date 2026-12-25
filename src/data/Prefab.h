#pragma once

#include "Pixmap.h"

namespace craft {

    #define CRAFTMICRO_PREFAB_MAGIC 0xB57066
    #define CRAFTMICRO_PREFAB_VERSION 0x01

    /**
     * @brief Transforms that can be applied to an item of a prefab tile
     *
     * The tile is flipped first, then rotated, then moved by the position offset. Stamp,
     * Tint and Alpha then change its pixels, in that order.
     *
     * Stamp, Alpha and Tint share PrefabItemData::transformData. Stamp and Tint both use
     * the lower 3 bytes, so an item has one of them. Alpha and Tint both use the upper
     * byte, so an item has one of them. Stamp and Alpha can be used together.
     */
    enum class PrefabTransformFlag {
        FlipX = 0b00000001, ///< Flip horizontally
        FlipY = 0b00000010, ///< Flip vertically
        Rotate90 = 0b00000100, ///< Rotate by 90 degrees clockwise. Needs square tiles
        Rotate180 = 0b00001000, ///< Rotate by 180 degrees
        Rotate270 = 0b00001100, ///< Rotate by 270 degrees clockwise. Needs square tiles
        Stamp = 0b00010000, ///< Draw the shape of the tile in one color: every pixel gets the color in the lower 3 bytes of transformData and keeps its alpha
        Alpha = 0b00100000, ///< Multiply the alpha of every pixel by the upper byte of transformData (0 - 255)
        Tint = 0b01000000, ///< Move the color of every pixel toward the color in the lower 3 bytes of transformData. The upper byte is the amount (0 = no change, 255 = that color). The alpha of the pixels is kept
        Wrap = 0b10000000, ///< With a position offset: the parts that are moved out of the cell are drawn at the opposite side. The default is to not draw them
    };

    /**
     * @brief Flags of a prefab tile (PrefabTileData::flags)
     */
    enum class PrefabTileFlag {
        Opaque = 0b00000001, ///< At least one item of the tile covers the whole cell with opaque pixels
    };

    /**
     * The value of PrefabItemData::position that means no offset
     */
    #define CRAFTMICRO_PREFAB_NO_OFFSET 0x88

    /**
     * @brief One item of a prefab tile: a tile of the tilesheet, with an offset and transforms
     *
     * The tile is flipped first, then rotated, then moved by the offset. The parts that
     * the offset moves out of the cell are not drawn, unless the item has the Wrap
     * transform. The Stamp, Tint and Alpha transforms are applied last.
     */
    struct PrefabItemData {
        /**
         * The index of the tile in the tilesheet (the Pixmap that contains the tiles)
         */
        uint16_t index;
        /**
         * The x and y offset, in pixels:
         *   - (position >> 4) - 8 is the x offset (-8 to 7)
         *   - (position & 0x0F) - 8 is the y offset (-8 to 7)
         *   - The default is 0x88 (no offset)
         */
        uint8_t position;
        /**
         * Transform flags (see PrefabTransformFlag)
         */
        uint8_t transforms;
        /**
         * Data for the Stamp, Alpha and Tint transforms (see PrefabTransformFlag): a color
         * in the lower 3 bytes, and an alpha or an amount in the upper byte
         */
        uint32_t transformData;
    };

    /**
     * @brief One tile of a prefab: the items that are drawn in one cell of a tile map
     *
     * The items are drawn in order, so the first item is at the bottom.
     */
    struct PrefabTileData {
        /**
         * The index of the first item of this tile in PrefabMapData::items
         */
        uint16_t firstItem;
        /**
         * The number of items in this tile
         */
        uint8_t count;
        /**
         * Flags (see PrefabTileFlag)
         */
        uint8_t flags;
    };

    /**
     * @brief One prefab: a rectangle of prefab tiles, from 1 to 16 tiles in each direction
     *
     * The tiles are stored row by row. A prefab tile with no items is an empty cell of
     * the prefab: placing the prefab leaves that cell of the tile map as it was.
     */
    struct PrefabData {
        /**
         * (size >> 4) + 1 is the width and (size & 0x0F) + 1 is the height, in tiles.
         */
        uint8_t size;
        /**
         * Reserved
         */
        uint8_t reserved;
        /**
         * The index of the first tile of this prefab in PrefabMapData::tiles
         */
        uint16_t firstTile;
    };

    /**
     * @brief All the prefabs that are made from one tilesheet
     *
     * A prefab is a reusable part of a level (a tree, a building) that is made of layered
     * tiles of the tilesheet. A cell of a tile map refers to a tilesheet tile or to one
     * prefab tile:
     *     - If the value of the cell is less than the number of tiles in the tilesheet, the
     *       tilesheet tile with that index is drawn
     *     - Otherwise the prefab tile at tiles[value - number of tilesheet tiles] is drawn
     *
     * The data is made by extras/scripts/maps/tilemap_to_h.py.
     */
    struct PrefabMapData {
        /**
         * Header:
         *   - The upper 3 bytes are µpf (craft micro prefab: 0xB57066)
         *   - The lowest byte is the version (current 0x01)
         */
        uint32_t header;
        /**
         * The number of prefabs
         */
        uint16_t prefabCount;
        /**
         * The number of prefab tiles
         */
        uint16_t tileCount;
        /**
         * The number of items
         */
        uint16_t itemCount;
        /**
         * Reserved
         */
        uint16_t reserved;
        /**
         * The prefabs
         */
        const PrefabData* prefabs;
        /**
         * The tiles of all prefabs
         */
        const PrefabTileData* tiles;
        /**
         * The items of all prefab tiles
         */
        const PrefabItemData* items;
    };

}

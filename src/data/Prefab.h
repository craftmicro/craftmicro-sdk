#pragma once

#include "Pixmap.h"

namespace craft {

    #define CRAFTMICRO_PREFAB_MAGIC 0xB57066
    #define CRAFTMICRO_PREFAB_VERSION 0x01

    /**
     * @brief Transforms that can be applied to an item of a prefab tile
     */
    enum class PrefabTransformFlag {
        FlipX = 0b00000001, ///< Flip horizontally
        FlipY = 0b00000010, ///< Flip vertically
        Rotate90 = 0b00000100, ///< Rotate by 90 degrees
        Rotate180 = 0b00001000, ///< Rotate by 180 degrees
        Rotate270 = 0b00001100, ///< Rotate by 270 degrees
        Stamp = 0b00010000, ///< Stamp. The lower 3 bytes of transformData[0] are the stamp color
        Alpha = 0b00100000, ///< Alpha. The upper byte of transformData[0] is the alpha value
        Tint = 0b01000000, ///< Tint. transformData[0] is the color, and its alpha is the amount
        Wrap = 0b10000000, ///< Wrap pixels around if a position offset is set. The default is to crop
    };

    /**
     * @brief One item (a tile of the tilesheet, with an offset and transforms) in a prefab tile
     */
    struct PrefabItemData {
        /**
         * The index of the tile in the tilesheet (the Pixmap that contains the tiles)
         */
        uint16_t index;
        /**
         * The x and y offset:
         *   - (p >> 4) - 8 is the x offset
         *   - (p & 0x0F) - 8 is the y offset
         *   - The default is 0x88 (no offset)
         */
        int8_t position;
        /**
         * Transform flags:
         *   - 0x00000001 Flip X
         *   - 0x00000010 Flip Y
         *   - 0x00000100 Rotate 90
         *   - 0x00001000 Rotate 180
         *   - 0x00001100 Rotate 270
         *   - 0x00010000 Stamp (transformData[0] lower 3 bytes is the stamp color)
         *   - 0x00100000 Alpha (transformData[0] upper byte is the alpha value)
         *   - 0x01000000 Tint (transformData[0] is the color and alpha is the amount)
         *   - 0x01010000 Reserved (Cannot be stamp and tint at same time. Tint is ignored)
         *   - 0x10000000 Wrap (wrap pixels around if position is set. Default is crop)
         */
        uint8_t transforms;
        /**
         * Data for transforms:
         *   - 0: Stamp, alpha, tint data
         *   - 1-2: Reserved
         */
        uint32_t transformData[3];
    };

    /**
     * @brief One tile of a prefab. A tile is a list of items
     */
    struct PrefabTileData {
        /**
         * The number of items in this tile
         */
        uint8_t count;
        /**
         * Reserved
         */
        uint8_t reserved[3];
        /**
         * The tile items. Each is 16 bytes long
         */
        PrefabItemData* items;
    };

    /**
     * @brief One prefab: a rectangle of prefab tiles, from 1 to 16 tiles in each direction
     */
    struct PrefabData {
        /**
         * The 4 high bytes (size >> 4) + 1 are the width, the 4 low bytes (size & 0x0F) + 1 are the
         * height. The size is between 1 and 16 tiles in each direction.
         */
        uint8_t size;
        /**
         * Reserved
         */
        uint8_t reserved[3];
        /**
         * The prefab tiles
         */
        PrefabTileData* prefabData;
    };

    /**
     * @brief A prefab is a collection of layered tiles that are used to create a tile map (see TileMap).
     *
     * When rendering a tile map, take the index of the prefab that needs to be drawn and:
     *     - If the index is less than the number of tiles in the tilesheet, directly draw the
     *       tilesheet tile at that index
     *     - If the index is greater than or equal to the number of tiles in the tilesheet, draw
     *       the prefab at prefabs[index - number of tiles]
     */
    struct PrefabMapData {
        /**
         * Header:
         *   - First 3 bytes are µpf (craft micro prefab: 0xB57066)
         *   - The 4th byte is the version (current 0x01)
         */
        uint32_t header;
        /**
         * The number of prefabs
         */
        uint16_t prefabCount;
        /**
         * Offset to each prefab
         */
        uint16_t* prefabOffsets;
        /**
         * The prefabs
         */
        uint8_t* prefabData;
    };

    /*
        Version 1 (0x01)

        PrefabMapData format
        -------|-----------------------|-------------------------
        offset | size                  | description
        -------|-----------------------|-------------------------
        0      | 4                     | Header: "cµp#", # = version
        4      | 2                     | Number of prefabs
        6      | 2 * Number of prefabs | Offset to each prefab in the data
        ? - %4 | ?                     | Prefab data
        -------|-----------------------|-------------------------

        PrefabData format
        -------|-----------------------|-------------------------
        offset | size                  | description
        -------|-----------------------|-------------------------
        0      | 1                     | Width (0xf0) and height (0x0f) of the prefab, in tiles
        1      | 2 * width * height    | Offset to each tile in the data
        ?      | 8 * Width * Height    | Tile data
        -------|-----------------------|-------------------------

        Prefab tile format
        -------|-----------------------|-------------------------
        offset | size                  | description
        -------|-----------------------|-------------------------
        0      | 1                     | Number of items in the tile

    */

}

#pragma once

#include "graphics/Bitmap.h"

namespace craft {

    #define CRAFTMICRO_PREFAB_MAGIC 0x63B570
    #define CRAFTMICRO_PREFAB_VERSION 0x01

    enum class PrefabTransformFlag {
        FlipX = 0x00000001,
        FlipY = 0x00000010,
        Rotate90 = 0x00000100,
        Rotate180 = 0x00001000,
        Rotate270 = 0x00001100,
        Stamp = 0x00010000,
        Alpha = 0x00100000,
        Tint = 0x01000000,
        Reserved = 0x10000000
    };

    struct PrefabItemData {
        // The bitmap tile index in the tilemap
        uint16_t index;
        // The x and y offset
        //   (p >> 4) - 8 is the x offset
        //   (p & 0x0F) - 8 is the y offset
        //   The default is 0x88 (no offset)
        int8_t position;
        // Transform flags
        //   0x00000001 Flip X
        //   0x00000010 Flip Y
        //   0x00000100 Rotate 90
        //   0x00001000 Rotate 180
        //   0x00001100 Rotate 270
        //   0x00010000 Stamp (transformData lower 3 bytes is the stamp color)
        //   0x00100000 Alpha (transformData upper byte is the alpha value)
        //   0x01000000 Tint (transformData is the color and alpha is the amount)
        //   0x10000000 Reserved
        //   Cannot be stamp and tint at same time (tint is ignored)
        uint8_t transforms;
        // Data for transforms
        uint32_t transformData[3];
    };

    struct PrefabTileData {
        // The number of items in this tile
        uint8_t count;
        // Reserved
        uint8_t reserved[3];
        // The tile items. Each is 16 bytes long
        PrefabItemData* items;
    };

    struct PrefabData {
        // The 4 high bytes (size >> 4) + 1 are the width, the 4 low bytes (size & 0x0F) + 1 are the
        // height. The size is between 1 and 16 tiles in each direction.
        uint8_t size;
        // Offsets into the prefabData array
        uint16_t* prefabDataOffsets;
        // The prefab tiles
        uint8_t* prefabData __attribute__((aligned(4))); // Aligned to 4-byte boundary
    };

    /**
     * @brief A prefab is a collection of layered tiles that are used to create a map.
     *
     * When rendering a map, take the index of the prefab that needs to be drawn and:
     *     - If the index is less than tilemap.tileCount, directly draw the tilemap tile at that index
     *     - If the index is greater than or equal to tilemap.tileCount, draw the prefab at
     *       prefabs[index - tilemap.tileCount]
     */
    struct PrefabMapData {
        // Header
        //   First 3 bytes are cµp (craft micro prefab: 0x63, 0xB5, 0x70)
        //   The 4th byte is the version (current 0x01)
        uint32_t header;
        // The number of prefabs
        uint16_t prefabCount;
        // Offset to each prefab
        uint16_t* prefabOffsets;
        // The prefabs
        uint8_t* prefabData __attribute__((aligned(4))); // Aligned to 4-byte boundary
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

        Prefab format
        -------|-----------------------|-------------------------
        offset | size                  | description
        -------|-----------------------|-------------------------
        0      | 1                     | Width (0xf0) and height (0x0f) of the prefab, in tiles
        1      | 1                     | Offset to each tile in the data
        ?      | 2 * Width * Height    | Tile data
        -------|-----------------------|-------------------------

        Prefab tile format
        -------|-----------------------|-------------------------
        offset | size                  | description
        -------|-----------------------|-------------------------
        0      | 1                     | Number of items in the tile

    */

}

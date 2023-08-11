#pragma once

#include "graphics/Bitmap.h"

namespace craft {

    /**
     * @brief Effect to apply to prefab part
     * First byte is type. Currently supported are:
     *        1: Animate X
     *            b1-2=xoffset start, b3-4=xoffset end, b5-b6=initial delay, b7-b8=duration_ms, b9=repeat type, b10-11=loop delay
     *        2: Animate Y
     *        3: Animate alpha
     *            b1=alpha start, b2=alpha end, b3-b4=initial delay, b5-b6=duration_ms, b7=repeat type, b8-9=loop delay
     *        4: Tint
     *            b1-4:color (alpha is amount)
     *        5: Animate tint
     *            b1-4=color start, b5-8=color end, b9-10=initial delay, b11-b12=duration_ms, b13=repeat type, b14-15=loop delay
     */
    struct MapPrefabEffect {
        uint8_t type;                           // Effect type
        uint8_t data[16];                       // 16 bytes worth of user data for the effect
    }

    struct MapPrefabPart {
        uint8_t index;                          // Index of tile in tilemap (0-255)
        int8_t offsetX;                         // Offset in X direction (-127 - 128)
        int8_t offsetY;                         // Offset in Y direction (-127 - 128)
        uint8_t transformEffectCount;           // upper 4 bits: transform, lower 4 bits: Number of effects
        MapPrefabEffect* effectData;            // The effect data
    };

    struct MapPrefab {
        uint8_t options;                        // upper 4 bits: transform, lower 4 bits: Size of prefab
        MapPrefabPart* partData;
    };

    struct MapLayer {
        uint16_t width;                         // Size of map
        uint16_t height;
        uint8_t* prefabData;                    // Array of prefabs
        TilemapData* tilemap;                   // Tilemap to use for prefab
    };

}

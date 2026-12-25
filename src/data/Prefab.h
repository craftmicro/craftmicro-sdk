#pragma once

#include "Pixmap.h"

namespace craft {

    #define CRAFTMICRO_PREFAB_MAGIC 0xB57066
    #define CRAFTMICRO_PREFAB_VERSION 0x02

    /**
     * @brief Transforms of a tile item (TileItemData::transforms)
     *
     * The tile is flipped first and then rotated.
     */
    enum class TileTransformFlag {
        FlipX = 0b00000001, ///< Flip horizontally
        FlipY = 0b00000010, ///< Flip vertically
        Rotate90 = 0b00000100, ///< Rotate by 90 degrees clockwise. Needs square tiles
        Rotate180 = 0b00001000, ///< Rotate by 180 degrees
        Rotate270 = 0b00001100, ///< Rotate by 270 degrees clockwise. Needs square tiles
    };

    /**
     * @brief The changes that an effect makes to pixels (TileEffectData::flags)
     *
     * The changes are made in the order Stamp, Tint, Alpha.
     */
    enum class TileEffectFlag {
        Stamp = 0b00000001, ///< Draw the shape in one color: every pixel gets TileEffectData::color and keeps its alpha
        Tint = 0b00000010, ///< Move the color of every pixel toward TileEffectData::color by TileEffectData::amount. The alpha of the pixels is kept
        Alpha = 0b00000100, ///< Multiply the alpha of every pixel by TileEffectData::alpha
    };

    /**
     * @brief Flags of a placement (PlacementData::flags)
     */
    enum class PlacementFlag {
        FlipX = 0b00000001, ///< Flip the whole prefab horizontally, inside its bounding box
    };

    /**
     * @brief An effect: a change to the pixels of a tile item or of a whole placement
     *
     * Items and placements refer to an effect by its number, so items that look the same
     * share one effect.
     */
    struct TileEffectData {
        /**
         * Which changes are made (see TileEffectFlag)
         */
        uint8_t flags;
        /**
         * Alpha: the alpha of every pixel is multiplied by this (0 - 255)
         */
        uint8_t alpha;
        /**
         * Tint: the amount (0 = no change, 255 = the color)
         */
        uint8_t amount;
        /**
         * Reserved
         */
        uint8_t reserved;
        /**
         * The color of Stamp or Tint, as RGB
         */
        color888 color;
    };

    /**
     * @brief One tile of the tilesheet, with transforms and an effect
     *
     * It is an item of a tile stack (drawn in a cell of a grid, where x and y are not
     * used) or of a prefab (drawn at x and y from the origin of the prefab).
     */
    struct TileItemData {
        /**
         * The index of the tile in the tilesheet (the Pixmap that contains the tiles)
         */
        uint16_t index;
        /**
         * In a prefab: the position of the left edge of the tile, in pixels from the
         * origin of the prefab
         */
        int16_t x;
        /**
         * In a prefab: the position of the top edge of the tile, in pixels from the
         * origin of the prefab. The origin is on the depth line of the prefab, so most
         * values are negative
         */
        int16_t y;
        /**
         * Transform flags (see TileTransformFlag)
         */
        uint8_t transforms;
        /**
         * 0 for no effect. Otherwise the effect is PrefabMapData::effects[effect - 1]
         */
        uint8_t effect;
    };

    /**
     * @brief A tile stack: the items that are drawn over each other in one cell of a grid
     *
     * The items are drawn in order, so the first item is at the bottom.
     */
    struct TileStackData {
        /**
         * The index of the first item of this stack in PrefabMapData::items
         */
        uint16_t firstItem;
        /**
         * The number of items in this stack
         */
        uint8_t count;
        /**
         * Reserved
         */
        uint8_t reserved;
    };

    /**
     * @brief One prefab: a reusable object (a tree, a building) made of tile items
     *
     * The origin of a prefab is at the left edge of its description and on its depth
     * line. The depth line is the line where the object touches the ground: something
     * whose own depth line is lower on the screen is drawn in front of the prefab. The
     * items are drawn in order, so the first item is at the bottom.
     */
    struct PrefabData {
        /**
         * The index of the first item of this prefab in PrefabMapData::items
         */
        uint16_t firstItem;
        /**
         * The number of items in this prefab
         */
        uint16_t itemCount;
        /**
         * The bounding box of all items: left edge, in pixels from the origin
         */
        int16_t x;
        /**
         * The bounding box of all items: top edge, in pixels from the origin
         */
        int16_t y;
        /**
         * The bounding box of all items: width in pixels
         */
        uint16_t width;
        /**
         * The bounding box of all items: height in pixels
         */
        uint16_t height;
    };

    /**
     * @brief One prefab at one position in a layer of a tile map
     *
     * A placement is at any pixel position: it is not aligned to the cells of the grid.
     * The placements of a layer are sorted by y, and are drawn in that order, so a
     * placement that is lower on the screen is drawn over one that is higher.
     */
    struct PlacementData {
        /**
         * The x position of the origin of the prefab, in pixels of the tile map
         */
        int16_t x;
        /**
         * The y position of the origin of the prefab (its depth line), in pixels of the
         * tile map
         */
        int16_t y;
        /**
         * The index of the prefab in PrefabMapData::prefabs
         */
        uint16_t prefab;
        /**
         * Flags (see PlacementFlag)
         */
        uint8_t flags;
        /**
         * 0 for no effect. Otherwise PrefabMapData::effects[effect - 1] is applied to
         * every item of the prefab, after the effect of the item
         */
        uint8_t effect;
    };

    /**
     * @brief The prefabs, tile stacks and effects that are made from one tilesheet
     *
     * The data is made by extras/scripts/maps/tilemap_to_h.py.
     */
    struct PrefabMapData {
        /**
         * Header:
         *   - The upper 3 bytes are µpf (craft micro prefab: 0xB57066)
         *   - The lowest byte is the version (current 0x02)
         */
        uint32_t header;
        /**
         * The number of prefabs
         */
        uint16_t prefabCount;
        /**
         * The number of tile stacks
         */
        uint16_t stackCount;
        /**
         * The number of items
         */
        uint16_t itemCount;
        /**
         * The number of effects
         */
        uint16_t effectCount;
        /**
         * The largest number of lines that any prefab has above its origin
         */
        uint16_t maxAbove;
        /**
         * The largest number of lines that any prefab has at and below its origin
         */
        uint16_t maxBelow;
        /**
         * The prefabs
         */
        const PrefabData* prefabs;
        /**
         * The tile stacks
         */
        const TileStackData* stacks;
        /**
         * The items of all prefabs and tile stacks
         */
        const TileItemData* items;
        /**
         * The effects
         */
        const TileEffectData* effects;
    };

}

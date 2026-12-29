#pragma once

#include "display/TileMapLayer.h"

namespace craft {

    /**
     * @brief A display object that draws a TileMap (a tiled level) together with characters.
     *
     * A World draws every layer of a TileMap inside a view, and holds the characters of
     * the level. A character is any display object, for example a Sprite or a
     * LayeredSprite. Its x and y position are in pixels of the tile map, not of the stage:
     * the World moves it on the stage when the view moves.
     *
     * One layer of the tile map is the character layer. The layers under it are always
     * drawn behind the characters, and the layers over it are always drawn in front of
     * them. The placements of the character layer (trees, buildings) and the characters
     * are drawn in the order of their depth lines, so a character is drawn in front of a
     * tree when it stands lower on the screen than the base of the tree, and behind the
     * tree when it stands higher. The depth line of a placement is its y position. The
     * depth line of a character is its y position plus the depth offset that
     * addCharacter was given: with the origin of the character at its feet, that
     * offset is 0. The grid of the character layer is always behind the characters.
     *
     * The World does this with TileMapLayer objects, which it creates: one for each
     * other layer, and for the character layer one more than the number of characters.
     * The characters are sorted by depth line, and each of those objects draws the
     * placements that are between two neighbouring characters.
     *
     * The width and height of the World itself are 0. The size of the view is given to
     * Create. Characters are not clipped to the view.
     */
    class World : public DisplayObject, public MemoryPool<World> {
    public:
        World();
        ~World();

        /**
         * @brief Create a new object or take one from the pool
         *
         * @param tileMap The tile map to draw. The World does not delete it
         * @param x The x position of the World on the stage
         * @param y The y position of the World on the stage
         * @param w The width of the view, in pixels
         * @param h The height of the view, in pixels
         * @param characterLayer The layer of the tile map whose placements are drawn in depth order with the characters
         * @return World* The new object
         */
        static World* Create(TileMap* tileMap, int16_t x, int16_t y, int16_t w, int16_t h, uint8_t characterLayer = 0);

        /**
         * @return TileMap* The tile map that is drawn
         */
        TileMap* tileMap();

        /**
         * @return uint8_t The layer whose placements are drawn in depth order with the characters
         */
        uint8_t characterLayer();

        /**
         * @brief Set the position of the view
         *
         * @param x The x position, in pixels of the tile map, that is drawn at the left edge of the World
         * @param y The y position, in pixels of the tile map, that is drawn at the top edge of the World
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
         * @brief Add a character
         *
         * The World becomes the owner of the object: it is deleted with the World,
         * unless removeCharacter takes it out first. Set the position of the character
         * with its own x() and y(), in pixels of the tile map.
         *
         * @param character The display object
         * @param depthOffset Added to the y position of the character to get its depth line. 0 if the origin of the object is at the feet of the character
         */
        void addCharacter(DisplayObject* character, float_t depthOffset = 0);

        /**
         * @brief Remove a character. It is not deleted
         *
         * @param character The display object
         * @return true if the character was in the World
         */
        bool removeCharacter(DisplayObject* character);

        /**
         * @return uint16_t The number of characters
         */
        uint16_t characterCount();

        /**
         * @brief Add a placement to a layer and redraw the area of the placement
         *
         * The same as TileMap::addPlacement.
         *
         * @param layer The layer
         * @param prefab The index of the prefab
         * @param x The x position of the origin of the prefab, in pixels of the tile map
         * @param y The y position of the origin of the prefab (its depth line), in pixels of the tile map
         * @param flags Flags (see PlacementFlag)
         * @param effect 0 for no effect, or the number of an effect of the prefab map plus 1
         * @return uint32_t The id of the placement, or CRAFTMICRO_TILEMAP_NO_PLACEMENT if it was not added
         */
        uint32_t addPlacement(uint8_t layer, uint16_t prefab, int16_t x, int16_t y, uint8_t flags = 0, uint8_t effect = 0);

        /**
         * @brief Remove a placement from a layer and redraw the area where it was
         *
         * @param layer The layer
         * @param id The id of the placement
         * @return true if the placement existed and is now removed
         */
        bool removePlacement(uint8_t layer, uint32_t id);

        /**
         * @brief Update the object. Before a render, puts the characters in the order of their depth lines
         *
         * @param dt Time since the last update in seconds
         * @param isRenderUpdate true if this update is before a render
         */
        void update(float_t dt, boolean isRenderUpdate = false) override;

    protected:
        /**
         * @brief A character of the world
         */
        struct Character {
            DisplayObject* object; ///< The display object of the character
            float_t depthOffset; ///< Pixels from the y position of the object down to its depth line, as given to addCharacter
            int32_t depth; ///< The depth line at the last sort: the y position of the object plus depthOffset, rounded down
        };

        TileMap* _tileMap = nullptr; ///< The tile map whose layers are drawn
        uint8_t _characterLayer = 0; ///< The number of the layer that the characters are drawn in
        int16_t _viewWidth = 0; ///< The width of the view in pixels
        int16_t _viewHeight = 0; ///< The height of the view in pixels
        int32_t _viewX = 0; ///< The x position in the tile map, in pixels, of the left edge of the view
        int32_t _viewY = 0; ///< The y position in the tile map, in pixels, of the top edge of the view

        /**
         * The parent of the layers and the characters. It is moved against the view, so
         * that the positions of its children are in pixels of the tile map
         */
        DisplayObject* _content = nullptr;

        /**
         * One object for each layer of the tile map. The entry of the character layer is null
         */
        TileMapLayer** _layers = nullptr;

        /**
         * The objects that draw the character layer. Each draws the placements between two
         * neighbouring characters, so there is one more than the number of characters
         */
        TileMapLayer** _slices = nullptr;

        uint16_t _sliceCount = 0; ///< The number of objects in _slices

        /**
         * The characters, sorted by depth
         */
        Character* _characters = nullptr;

        uint16_t _characterCount = 0; ///< The number of characters in _characters
        uint16_t _characterCapacity = 0; ///< The number of characters that the memory of _characters has room for

        /**
         * @brief Set up the world. Called once, when the world is created
         * @param tileMap           The tile map
         * @param w                 The width of the view in pixels
         * @param h                 The height of the view in pixels
         * @param characterLayer    The number of the layer for the characters. A number past the last layer means the last layer
         */
        void _set(TileMap* tileMap, int16_t w, int16_t h, uint8_t characterLayer);

        /**
         * @brief Create a layer object at the position of the view
         * @param layer The number of the layer in the tile map
         * @return The new object. It is not yet a child of _content
         */
        TileMapLayer* _createLayer(uint8_t layer);

        /**
         * @brief Create the first object of the character layer, and add the layers to _content in the order in which they are drawn
         *
         * The order is: the layers under the character layer, the object of
         * the character layer, the layers over it. There are no characters yet.
         */
        void _arrange();

        /**
         * @brief Sort the characters by depth and give each slice its range of depth
         * @param place true to put the characters between the slices even if their order did not change
         */
        void _sort(bool place = false);

        /**
         * @brief Redraw the area of a placement of any layer, where it is inside the view
         *
         * Every layer and character is redrawn in that area.
         *
         * @param placement The placement
         */
        void _dirtyPlacement(const PlacementData& placement);
    };

}

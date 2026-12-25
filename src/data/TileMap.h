#pragma once

#include "Prefab.h"

namespace craft {

    /**
     * @brief A tile map: a tiled level that is drawn from a tilesheet and a set of prefabs.
     *
     * This class is incomplete. The constructor only checks the header of the prefab map,
     * and there is no data yet for the grid that states which tile or prefab is at each
     * position. A TileMap is data, not a display object; Map (display/Map.h) is the
     * (incomplete) display object that draws one.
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
        //const TileMapData* map;

        /**
         * @brief Construct a new TileMap object
         *
         * Asserts that the header of the prefab map has the prefab magic number and version.
         *
         * @param tilesheet The pixmap that contains the tiles of the tile map
         * @param prefabMap The prefabs that the tile map uses
         */
        TileMap(const PixmapData* tilesheet, const PrefabMapData* prefabMap /*, const TileMapData* map*/);
        /**
         * @brief Destroy the TileMap object
         */
        ~TileMap();

        /**
         * @brief Go to a particular section of the tile map. Unloads the current section and loads the new one.
         *
         * This method is declared but has no implementation yet.
         *
         * @param section The index of the section to load
         */
        void goToSection(uint8_t section);

        // 
    };

}

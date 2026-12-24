#pragma once

#include "Prefab.h"

namespace craft {

    /**
     * @brief A tiled map that is drawn from a tilesheet and a set of prefabs.
     *
     * This class is incomplete. The constructor only checks the header of the prefab map.
     */
    class Map {
    public:
        /**
         * The pixmap that contains the tiles of the map
         */
        const PixmapData* tilesheet;
        /**
         * The prefabs that the map uses
         */
        const PrefabMapData* prefabMap;
        //const MapData* map;

        /**
         * @brief Construct a new Map object
         *
         * Asserts that the header of the prefab map has the prefab magic number and version.
         *
         * @param tilesheet The pixmap that contains the tiles of the map
         * @param prefabMap The prefabs that the map uses
         */
        Map(const PixmapData* tilesheet, const PrefabMapData* prefabMap /*, const MapData* map*/);
        /**
         * @brief Destroy the Map object
         */
        ~Map();

        /**
         * @brief Go to a particular section of the map. Unloads the current section and loads the new one.
         *
         * This method is declared but has no implementation yet.
         *
         * @param section The index of the section to load
         */
        void goToSection(uint8_t section);

        // 
    };

}

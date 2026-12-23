#pragma once

#include "Prefab.h"

namespace craft {

    class Map {
    public:
        const PixmapData* tilesheet;
        const PrefabMapData* prefabMap;
        //const MapData* map;

        Map(const PixmapData* tilesheet, const PrefabMapData* prefabMap /*, const MapData* map*/);
        ~Map();

        // Go to a particular section of the map. Unloads the current section and loads the new one.
        void goToSection(uint8_t section);

        // 
    };

}

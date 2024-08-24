#include "../Map.h"

namespace craft {

    Map::Map(const TilemapData* tilemap, const PrefabMapData* prefabMap /*, const MapData* map*/)
        : tilemap(tilemap), prefabMap(prefabMap)/*, map(map)*/ {
        // Check prefab map header and version
        assert((prefabMap->header >> 8) == CRAFTMICRO_PREFAB_MAGIC);
        assert((prefabMap->header & 0xff) == CRAFTMICRO_PREFAB_VERSION);
    }

    Map::~Map() {}


}
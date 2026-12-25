#include "../TileMap.h"
#include <assert.h>

namespace craft {

    TileMap::TileMap(const PixmapData* tilesheet, const PrefabMapData* prefabMap /*, const TileMapData* map*/)
        : tilesheet(tilesheet), prefabMap(prefabMap)/*, map(map)*/ {
        // Check prefab map header and version
        assert((prefabMap->header >> 8) == CRAFTMICRO_PREFAB_MAGIC);
        assert((prefabMap->header & 0xff) == CRAFTMICRO_PREFAB_VERSION);
    }

    TileMap::~TileMap() {}

}
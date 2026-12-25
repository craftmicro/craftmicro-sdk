#include "../TileMap.h"
#include <assert.h>

namespace craft {

    TileMap::TileMap(const PixmapData* tilesheet, const PrefabMapData* prefabMap, const TileMapData* map)
        : tilesheet(tilesheet), prefabMap(prefabMap), map(map), _pixmap(tilesheet) {
        // Check the headers and versions
        assert((prefabMap->header >> 8) == CRAFTMICRO_PREFAB_MAGIC);
        assert((prefabMap->header & 0xff) == CRAFTMICRO_PREFAB_VERSION);
        assert((map->header >> 8) == CRAFTMICRO_TILEMAP_MAGIC);
        assert((map->header & 0xff) == CRAFTMICRO_TILEMAP_VERSION);
        // The grid refers to tiles by index, so it must have been made for this tilesheet
        uint32_t tiles = (uint32_t)(tilesheet->width / tilesheet->tileWidth) * (tilesheet->height / tilesheet->tileHeight);
        assert(map->tilesheetTileCount == tiles);
        _tilePixels = new color8888[tilesheet->tileWidth];
    }

    TileMap::~TileMap() {
        delete[] _tilePixels;
    }

    uint16_t TileMap::cell(uint8_t layer, int32_t column, int32_t row) const {
        if ((layer >= map->layerCount) || (column < 0) || (row < 0) || (column >= map->width) || (row >= map->height)) {
            return CRAFTMICRO_TILEMAP_EMPTY;
        }
        return map->cells[((uint32_t)layer * map->height + row) * map->width + column];
    }

    int TileMap::getItems(int32_t column, int32_t row, TileMapItem* items, bool& firstIsOpaque) const {
        int count = 0;
        firstIsOpaque = false;
        if ((column < 0) || (row < 0) || (column >= map->width) || (row >= map->height)) return 0;
        const uint16_t* cells = map->cells + (uint32_t)row * map->width + column;
        uint32_t layerSize = (uint32_t)map->width * map->height;
        const uint8_t* tileFlags = map->tileFlags;
        uint16_t tileCount = map->tilesheetTileCount;
        for (uint8_t layer = 0; layer < map->layerCount; layer++) {
            uint16_t value = *cells;
            cells += layerSize;
            if (value == CRAFTMICRO_TILEMAP_EMPTY) continue;
            if (value < tileCount) {
                // A tile of the tilesheet
                uint8_t flags = tileFlags[value];
                if (flags & (uint8_t)TileFlag::Empty) continue;
                if (flags & (uint8_t)TileFlag::Opaque) {
                    // Everything under an opaque tile is hidden
                    count = 0;
                    firstIsOpaque = true;
                }
                if (count == CRAFTMICRO_TILEMAP_MAX_ITEMS) continue;
                items[count++] = { value, CRAFTMICRO_PREFAB_NO_OFFSET, 0 };
            }
            else {
                // A prefab tile: a list of items
                const PrefabTileData& tile = prefabMap->tiles[value - tileCount];
                const PrefabItemData* item = prefabMap->items + tile.firstItem;
                for (uint8_t i = 0; i < tile.count; i++, item++) {
                    uint8_t flags = tileFlags[item->index];
                    if (flags & (uint8_t)TileFlag::Empty) continue;
                    if ((flags & (uint8_t)TileFlag::Opaque) && (item->position == CRAFTMICRO_PREFAB_NO_OFFSET)) {
                        count = 0;
                        firstIsOpaque = true;
                    }
                    if (count == CRAFTMICRO_TILEMAP_MAX_ITEMS) continue;
                    items[count++] = { item->index, item->position, item->transforms };
                }
            }
        }
        return count;
    }

    int32_t TileMap::_getItemPixels(const TileMapItem& item, int32_t tx, int32_t ty, int32_t count, color8888* out, int32_t& first) {
        int32_t tw = tilesheet->tileWidth;
        int32_t th = tilesheet->tileHeight;
        // Position in the moved tile. The parts that are moved out of the cell are not drawn
        int32_t x = tx;
        int32_t y = ty;
        first = 0;
        if (item.position != CRAFTMICRO_PREFAB_NO_OFFSET) {
            x -= (item.position >> 4) - 8;
            y -= (item.position & 0x0f) - 8;
            if ((y < 0) || (y >= th)) return 0;
            if (x < 0) {
                first = -x;
                count += x;
                x = 0;
            }
            if (x + count > tw) count = tw - x;
            if (count <= 0) return 0;
        }
        // Position (u, v) in the stored tile of the first pixel, and the change of the
        // position for each pixel to the right. The stored tile is flipped first and then
        // rotated clockwise, so the steps are undone in the opposite order
        int32_t u, v, du, dv;
        switch (item.transforms & (uint8_t)PrefabTransformFlag::Rotate270) {
            case (uint8_t)PrefabTransformFlag::Rotate90:
                u = y; v = th - 1 - x; du = 0; dv = -1;
                break;
            case (uint8_t)PrefabTransformFlag::Rotate180:
                u = tw - 1 - x; v = th - 1 - y; du = -1; dv = 0;
                break;
            case (uint8_t)PrefabTransformFlag::Rotate270:
                u = tw - 1 - y; v = x; du = 0; dv = 1;
                break;
            default:
                u = x; v = y; du = 1; dv = 0;
        }
        if (item.transforms & (uint8_t)PrefabTransformFlag::FlipX) {
            u = tw - 1 - u;
            du = -du;
        }
        if (item.transforms & (uint8_t)PrefabTransformFlag::FlipY) {
            v = th - 1 - v;
            dv = -dv;
        }
        // Pixels are stored tile by tile
        _pixmap.getPixels(((uint32_t)item.index * th + v) * tw + u, dv * tw + du, count, out + first);
        return count;
    }

    void TileMap::getPixels(const TileMapItem* items, int itemCount, bool firstIsOpaque, int32_t tx, int32_t ty, int32_t count, color8888* out) {
        int32_t first;
        int i = 0;
        if (itemCount && firstIsOpaque) {
            // The first item covers the cell, so it is read straight into the output
            _getItemPixels(items[0], tx, ty, count, out, first);
            i = 1;
        }
        else {
            for (int32_t n = 0; n < count; n++) out[n] = 0;
        }
        for (; i < itemCount; i++) {
            int32_t n = _getItemPixels(items[i], tx, ty, count, _tilePixels, first);
            if (n) blendSpanOver8888(out + first, _tilePixels + first, n);
        }
    }

}

#include "../TileMap.h"
#include <assert.h>
#include <string.h>

namespace craft {

    TileMap::TileMap(const PixmapData* tilesheet, const PrefabMapData* prefabMap, const TileMapData* map)
        : tilesheet(tilesheet), prefabMap(prefabMap), map(map), _pixmap(tilesheet) {
        // Check the headers and versions
        assert((prefabMap->header >> 8) == CRAFTMICRO_PREFAB_MAGIC);
        assert((prefabMap->header & 0xff) == CRAFTMICRO_PREFAB_VERSION);
        assert((map->header >> 8) == CRAFTMICRO_TILEMAP_MAGIC);
        assert((map->header & 0xff) == CRAFTMICRO_TILEMAP_VERSION);
        // The grids refer to tiles by index, so they must have been made for this tilesheet
        uint32_t tiles = (uint32_t)(tilesheet->width / tilesheet->tileWidth) * (tilesheet->height / tilesheet->tileHeight);
        assert(map->tilesheetTileCount == tiles);
        _tilePixels = new color8888[tilesheet->tileWidth];
        _layers = new LayerState[map->layerCount];
    }

    TileMap::~TileMap() {
        for (uint8_t i = 0; i < map->layerCount; i++) {
            delete[] _layers[i].removed;
            delete[] _layers[i].added;
        }
        delete[] _layers;
        delete[] _tilePixels;
    }

    bool TileMap::isOpaque(uint8_t layer) const {
        return (layer < map->layerCount) && (map->layers[layer].flags & (uint8_t)TileMapLayerFlag::Opaque);
    }

    uint16_t TileMap::cell(uint8_t layer, int32_t column, int32_t row) const {
        if ((layer >= map->layerCount) || (column < 0) || (row < 0) || (column >= map->width) || (row >= map->height)) {
            return CRAFTMICRO_TILEMAP_EMPTY;
        }
        const uint16_t* cells = map->layers[layer].cells;
        if (!cells) return CRAFTMICRO_TILEMAP_EMPTY;
        return cells[(uint32_t)row * map->width + column];
    }

    void TileMap::_readTile(uint16_t index, uint8_t transforms, int32_t x, int32_t y, int32_t count, color8888* out) {
        int32_t tw = tilesheet->tileWidth;
        int32_t th = tilesheet->tileHeight;
        // Position (u, v) in the stored tile of the first pixel, and the change of the
        // position for each pixel to the right. The stored tile is flipped first and then
        // rotated clockwise, so the steps are undone in the opposite order
        int32_t u, v, du, dv;
        switch (transforms & (uint8_t)TileTransformFlag::Rotate270) {
            case (uint8_t)TileTransformFlag::Rotate90:
                u = y; v = th - 1 - x; du = 0; dv = -1;
                break;
            case (uint8_t)TileTransformFlag::Rotate180:
                u = tw - 1 - x; v = th - 1 - y; du = -1; dv = 0;
                break;
            case (uint8_t)TileTransformFlag::Rotate270:
                u = tw - 1 - y; v = x; du = 0; dv = 1;
                break;
            default:
                u = x; v = y; du = 1; dv = 0;
        }
        if (transforms & (uint8_t)TileTransformFlag::FlipX) {
            u = tw - 1 - u;
            du = -du;
        }
        if (transforms & (uint8_t)TileTransformFlag::FlipY) {
            v = th - 1 - v;
            dv = -dv;
        }
        // Pixels are stored tile by tile
        _pixmap.getPixels(((uint32_t)index * th + v) * tw + u, dv * tw + du, count, out);
    }

    void TileMap::_applyEffect(uint8_t effect, color8888* px, int32_t count) {
        const TileEffectData& e = prefabMap->effects[effect - 1];
        if (e.flags & (uint8_t)TileEffectFlag::Stamp) {
            for (int32_t i = 0; i < count; i++) px[i] = stamp(px[i], e.color);
        }
        if (e.flags & (uint8_t)TileEffectFlag::Tint) {
            for (int32_t i = 0; i < count; i++) px[i] = tintA8(px[i], e.color, e.amount);
        }
        if (e.flags & (uint8_t)TileEffectFlag::Alpha) {
            for (int32_t i = 0; i < count; i++) px[i] = multiplyAlpha(px[i], e.alpha);
        }
    }

    void TileMap::readGrid(uint8_t layer, int32_t x, int32_t y, int32_t count, color8888* out) {
        const uint16_t* cells = (layer < map->layerCount) ? map->layers[layer].cells : nullptr;
        if (!cells || (y < 0) || (y >= pixelHeight())) {
            while (count-- > 0) *out++ = 0;
            return;
        }
        // Left of the map
        while ((x < 0) && (count > 0)) {
            *out++ = 0;
            x++;
            count--;
        }
        int32_t tw = tilesheet->tileWidth;
        int32_t th = tilesheet->tileHeight;
        int32_t columns = map->width;
        uint16_t tileCount = map->tilesheetTileCount;
        int32_t row = y / th;
        int32_t ty = y - row * th;
        int32_t column = x / tw;
        int32_t tx = x - column * tw;
        if (column < columns) cells += (uint32_t)row * columns + column;
        // One cell at a time
        while ((count > 0) && (column < columns)) {
            int32_t n = tw - tx;
            if (n > count) n = count;
            uint16_t value = *cells++;
            if (value == CRAFTMICRO_TILEMAP_EMPTY) {
                for (int32_t i = 0; i < n; i++) out[i] = 0;
            }
            else if (value < tileCount) {
                _readTile(value, 0, tx, ty, n, out);
            }
            else {
                // A stack of items. Nothing is under the first, so it is read straight
                // into the output
                const TileStackData& stack = prefabMap->stacks[value - tileCount];
                const TileItemData* item = prefabMap->items + stack.firstItem;
                _readTile(item->index, item->transforms, tx, ty, n, out);
                if (item->effect) _applyEffect(item->effect, out, n);
                for (uint8_t i = 1; i < stack.count; i++) {
                    item++;
                    _readTile(item->index, item->transforms, tx, ty, n, _tilePixels);
                    if (item->effect) _applyEffect(item->effect, _tilePixels, n);
                    blendSpanOver8888(out, _tilePixels, n);
                }
            }
            out += n;
            count -= n;
            column++;
            tx = 0;
        }
        // Right of the map
        while (count-- > 0) *out++ = 0;
    }

    void TileMap::_blendPlacement(const PlacementData& placement, int32_t x, int32_t y, int32_t count, color8888* out) {
        const PrefabData& prefab = prefabMap->prefabs[placement.prefab];
        // Position of the line and of the run from the origin of the prefab
        int32_t py = y - placement.y;
        int32_t px = x - placement.x;
        if ((py < prefab.y) || (py >= prefab.y + (int32_t)prefab.height)) return;
        if ((px + count <= prefab.x) || (px >= prefab.x + (int32_t)prefab.width)) return;
        int32_t tw = tilesheet->tileWidth;
        int32_t th = tilesheet->tileHeight;
        bool flip = placement.flags & (uint8_t)PlacementFlag::FlipX;
        const TileItemData* item = prefabMap->items + prefab.firstItem;
        for (uint16_t i = 0; i < prefab.itemCount; i++, item++) {
            int32_t ty = py - item->y;
            if ((ty < 0) || (ty >= th)) continue;
            int32_t ix = item->x;
            uint8_t transforms = item->transforms;
            if (flip) {
                // Mirror the position inside the bounding box, and mirror the tile. A
                // tile that is rotated by 90 or 270 degrees is mirrored on the screen by
                // flipping it vertically before the rotation
                ix = 2 * prefab.x + (int32_t)prefab.width - ix - tw;
                transforms ^= (transforms & (uint8_t)TileTransformFlag::Rotate90) ? (uint8_t)TileTransformFlag::FlipY : (uint8_t)TileTransformFlag::FlipX;
            }
            // The part of the run that the tile covers
            int32_t first = (ix > px) ? ix - px : 0;
            int32_t end = ix + tw - px;
            if (end > count) end = count;
            int32_t n = end - first;
            if (n <= 0) continue;
            _readTile(item->index, transforms, px + first - ix, ty, n, _tilePixels);
            if (item->effect) _applyEffect(item->effect, _tilePixels, n);
            if (placement.effect) _applyEffect(placement.effect, _tilePixels, n);
            blendSpanOver8888(out + first, _tilePixels, n);
        }
    }

    void TileMap::blendPlacements(uint8_t layer, int32_t x, int32_t y, int32_t count, color8888* out, int32_t minDepth, int32_t maxDepth) {
        if ((layer >= map->layerCount) || (count <= 0)) return;
        const TileMapLayerData& data = map->layers[layer];
        const LayerState& state = _layers[layer];
        if (!data.placementCount && !state.addedCount) return;
        // A placement at py covers lines from (py - maxAbove) to (py + maxBelow - 1) at
        // most, so only placements with (y - maxBelow) < py <= (y + maxAbove) can be on
        // this line
        int32_t lowest = y - (int32_t)prefabMap->maxBelow;
        int32_t highest = y + (int32_t)prefabMap->maxAbove;
        // The range of depth that the caller draws
        if (lowest < minDepth - 1) lowest = minDepth - 1;
        if (highest > maxDepth) highest = maxDepth;
        if (lowest >= highest) return;
        // The first placement in flash memory that is after 'lowest'. They are sorted by y
        uint32_t ci = 0, cn = data.placementCount;
        while (ci < cn) {
            uint32_t mid = (ci + cn) >> 1;
            if (data.placements[mid].y > lowest) cn = mid; else ci = mid + 1;
        }
        cn = data.placementCount;
        // The same for the placements that were added, which are few
        uint32_t ai = 0, an = state.addedCount;
        while ((ai < an) && (state.added[ai].data.y <= lowest)) ai++;
        // Draw both lists in the order of y. With the same y, flash memory is first
        while (true) {
            bool c = (ci < cn) && (data.placements[ci].y <= highest);
            bool a = (ai < an) && (state.added[ai].data.y <= highest);
            if (!c && !a) break;
            if (c && (!a || (data.placements[ci].y <= state.added[ai].data.y))) {
                if (!state.removed || !(state.removed[ci >> 3] & (1 << (ci & 7)))) {
                    _blendPlacement(data.placements[ci], x, y, count, out);
                }
                ci++;
            }
            else {
                _blendPlacement(state.added[ai].data, x, y, count, out);
                ai++;
            }
        }
    }

    uint16_t TileMap::placementCount(uint8_t layer) const {
        return (layer < map->layerCount) ? map->layers[layer].placementCount : 0;
    }

    uint32_t TileMap::addPlacement(uint8_t layer, uint16_t prefab, int16_t x, int16_t y, uint8_t flags, uint8_t effect) {
        if ((layer >= map->layerCount) || (prefab >= prefabMap->prefabCount) || (effect > prefabMap->effectCount)) {
            return CRAFTMICRO_TILEMAP_NO_PLACEMENT;
        }
        LayerState& state = _layers[layer];
        if (state.addedCount == state.addedCapacity) {
            if (state.addedCapacity > 0xffff - 8) return CRAFTMICRO_TILEMAP_NO_PLACEMENT;
            AddedPlacement* larger = new AddedPlacement[state.addedCapacity + 8];
            if (state.addedCount) memcpy(larger, state.added, state.addedCount * sizeof(AddedPlacement));
            delete[] state.added;
            state.added = larger;
            state.addedCapacity += 8;
        }
        // Keep the list sorted by y. With the same y, the new placement is last
        uint16_t i = state.addedCount;
        while ((i > 0) && (state.added[i - 1].data.y > y)) {
            state.added[i] = state.added[i - 1];
            i--;
        }
        state.added[i] = { { x, y, prefab, flags, effect }, _nextId };
        state.addedCount++;
        return _nextId++;
    }

    bool TileMap::removePlacement(uint8_t layer, uint32_t id) {
        if (layer >= map->layerCount) return false;
        LayerState& state = _layers[layer];
        uint16_t count = map->layers[layer].placementCount;
        if (id < count) {
            if (!state.removed) {
                uint32_t bytes = (count + 7) >> 3;
                state.removed = new uint8_t[bytes];
                memset(state.removed, 0, bytes);
            }
            uint8_t bit = 1 << (id & 7);
            if (state.removed[id >> 3] & bit) return false;
            state.removed[id >> 3] |= bit;
            return true;
        }
        for (uint16_t i = 0; i < state.addedCount; i++) {
            if (state.added[i].id != id) continue;
            for (uint16_t j = i + 1; j < state.addedCount; j++) state.added[j - 1] = state.added[j];
            state.addedCount--;
            return true;
        }
        return false;
    }

    bool TileMap::placementBounds(const PlacementData& placement, int32_t& x, int32_t& y, int32_t& w, int32_t& h) const {
        if (placement.prefab >= prefabMap->prefabCount) return false;
        // A flipped placement is mirrored inside the bounding box of its prefab, so
        // the area is the same
        const PrefabData& prefab = prefabMap->prefabs[placement.prefab];
        x = (int32_t)placement.x + prefab.x;
        y = (int32_t)placement.y + prefab.y;
        w = prefab.width;
        h = prefab.height;
        return true;
    }

    bool TileMap::getPlacement(uint8_t layer, uint32_t id, PlacementData& placement) const {
        if (layer >= map->layerCount) return false;
        const LayerState& state = _layers[layer];
        if (id < map->layers[layer].placementCount) {
            if (state.removed && (state.removed[id >> 3] & (1 << (id & 7)))) return false;
            placement = map->layers[layer].placements[id];
            return true;
        }
        for (uint16_t i = 0; i < state.addedCount; i++) {
            if (state.added[i].id != id) continue;
            placement = state.added[i].data;
            return true;
        }
        return false;
    }

}

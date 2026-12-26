#include "../TileMapLayer.h"

namespace craft {

    TileMapLayer* TileMapLayer::Create(TileMap* tileMap, uint8_t layer, int16_t x, int16_t y, int16_t w, int16_t h) {
        TileMapLayer* object = MemoryPool<TileMapLayer>::Create();
        object->x(x);
        object->y(y);
        object->width(w);
        object->height(h);
        object->tileMap(tileMap, layer);
        return object;
    }

    void TileMapLayer::reset() {
        DisplayObject::reset();
        _tileMap = nullptr;
        _layer = 0;
        _grid = true;
        _minDepth = INT16_MIN;
        _maxDepth = INT16_MAX;
        _viewX = 0;
        _viewY = 0;
    }

    void TileMapLayer::tileMap(TileMap* tileMap, uint8_t layer) {
        if ((tileMap == _tileMap) && (layer == _layer)) return;
        _tileMap = tileMap;
        _layer = layer;
        dirty();
    }

    TileMap* TileMapLayer::tileMap() {
        return _tileMap;
    }

    uint8_t TileMapLayer::layer() {
        return _layer;
    }

    void TileMapLayer::view(int32_t x, int32_t y) {
        if ((x == _viewX) && (y == _viewY)) return;
        _viewX = x;
        _viewY = y;
        dirty();
    }

    int32_t TileMapLayer::viewX() {
        return _viewX;
    }

    int32_t TileMapLayer::viewY() {
        return _viewY;
    }

    void TileMapLayer::parts(bool grid, int32_t minDepth, int32_t maxDepth, bool redraw) {
        if ((grid == _grid) && (minDepth == _minDepth) && (maxDepth == _maxDepth)) return;
        _grid = grid;
        _minDepth = minDepth;
        _maxDepth = maxDepth;
        if (redraw) dirty();
    }

    uint32_t TileMapLayer::addPlacement(uint16_t prefab, int16_t x, int16_t y, uint8_t flags, uint8_t effect) {
        if (!_tileMap) return CRAFTMICRO_TILEMAP_NO_PLACEMENT;
        uint32_t id = _tileMap->addPlacement(_layer, prefab, x, y, flags, effect);
        PlacementData placement;
        if (_tileMap->getPlacement(_layer, id, placement)) dirtyPlacement(placement);
        return id;
    }

    bool TileMapLayer::removePlacement(uint32_t id) {
        PlacementData placement;
        if (!_tileMap || !_tileMap->getPlacement(_layer, id, placement)) return false;
        if (!_tileMap->removePlacement(_layer, id)) return false;
        dirtyPlacement(placement);
        return true;
    }

    void TileMapLayer::dirtyPlacement(const PlacementData& placement) {
        int32_t x, y, w, h;
        if (!_tileMap || !_tileMap->placementBounds(placement, x, y, w, h)) return;
        // From pixels of the tile map to pixels of this object, and only the part
        // that is inside the object
        x -= _viewX;
        y -= _viewY;
        if (x < 0) { w += x; x = 0; }
        if (y < 0) { h += y; y = 0; }
        if (x + w > (int32_t)width()) w = (int32_t)width() - x;
        if (y + h > (int32_t)height()) h = (int32_t)height() - y;
        if ((w > 0) && (h > 0)) dirty(x, y, w, h);
    }

    bool TileMapLayer::isOpaque() {
        if (!_tileMap || !_grid || !_tileMap->isOpaque(_layer)) return false;
        return (_viewX >= 0) && (_viewY >= 0)
            && (_viewX + (int32_t)width() <= _tileMap->pixelWidth())
            && (_viewY + (int32_t)height() <= _tileMap->pixelHeight());
    }

    void TileMapLayer::renderSpan(int16_t rx, int16_t ry, int16_t count, color8888* out) {
        if (!_tileMap) {
            while (count-- > 0) *out++ = 0;
            return;
        }
        // The grid writes every pixel of the run, and the placements are drawn over it
        if (_grid) {
            _tileMap->readGrid(_layer, _viewX + rx, _viewY + ry, count, out);
        }
        else {
            for (int16_t i = 0; i < count; i++) out[i] = 0;
        }
        _tileMap->blendPlacements(_layer, _viewX + rx, _viewY + ry, count, out, _minDepth, _maxDepth);
    }

}

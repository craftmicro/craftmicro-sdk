#include "../Map.h"

namespace craft {

    Map* Map::Create(TileMap* tileMap, int16_t x, int16_t y, int16_t w, int16_t h) {
        Map* map = MemoryPool<Map>::Create();
        map->x(x);
        map->y(y);
        map->width(w);
        map->height(h);
        map->tileMap(tileMap);
        return map;
    }

    void Map::reset() {
        DisplayObject::reset();
        _tileMap = nullptr;
        _viewX = 0;
        _viewY = 0;
    }

    void Map::tileMap(TileMap* tileMap) {
        if (tileMap == _tileMap) return;
        _tileMap = tileMap;
        dirty();
    }

    TileMap* Map::tileMap() {
        return _tileMap;
    }

    void Map::view(int32_t x, int32_t y) {
        if ((x == _viewX) && (y == _viewY)) return;
        _viewX = x;
        _viewY = y;
        dirty();
    }

    int32_t Map::viewX() {
        return _viewX;
    }

    int32_t Map::viewY() {
        return _viewY;
    }

    bool Map::isOpaque() {
        if (!_tileMap || !_tileMap->isOpaque()) return false;
        return (_viewX >= 0) && (_viewY >= 0)
            && (_viewX + (int32_t)width() <= _tileMap->pixelWidth())
            && (_viewY + (int32_t)height() <= _tileMap->pixelHeight());
    }

    void Map::renderSpan(int16_t rx, int16_t ry, int16_t count, color8888* out) {
        // Position in the tile map
        int32_t mx = _viewX + rx;
        int32_t my = _viewY + ry;
        if (!_tileMap || (my < 0) || (my >= _tileMap->pixelHeight())) {
            while (count--) *out++ = 0;
            return;
        }
        // Left of the map
        while ((mx < 0) && count) {
            *out++ = 0;
            mx++;
            count--;
        }
        int32_t tw = _tileMap->tilesheet->tileWidth;
        int32_t th = _tileMap->tilesheet->tileHeight;
        int32_t columns = _tileMap->map->width;
        int32_t row = my / th;
        int32_t ty = my - row * th;
        int32_t column = mx / tw;
        int32_t tx = mx - column * tw;
        TileMapItem items[CRAFTMICRO_TILEMAP_MAX_ITEMS];
        // One cell at a time
        while (count && (column < columns)) {
            int32_t n = tw - tx;
            if (n > count) n = count;
            bool firstIsOpaque;
            int itemCount = _tileMap->getItems(column, row, items, firstIsOpaque);
            _tileMap->getPixels(items, itemCount, firstIsOpaque, tx, ty, n, out);
            out += n;
            count -= n;
            column++;
            tx = 0;
        }
        // Right of the map
        while (count--) *out++ = 0;
    }

}

#include "../World.h"
#include <string.h>
#include <math.h>

namespace craft {

    World::World() {
        _content = new DisplayObject();
        addChild(_content);
    }

    World::~World() {
        // The base class deletes _content, which deletes the layers and the characters
        delete[] _layers;
        delete[] _slices;
        delete[] _characters;
    }

    World* World::Create(TileMap* tileMap, int16_t x, int16_t y, int16_t w, int16_t h, uint8_t characterLayer) {
        World* world = MemoryPool<World>::Create();
        world->x(x);
        world->y(y);
        world->_set(tileMap, w, h, characterLayer);
        return world;
    }

    void World::_set(TileMap* tileMap, int16_t w, int16_t h, uint8_t characterLayer) {
        _tileMap = tileMap;
        _viewWidth = w;
        _viewHeight = h;
        uint8_t count = tileMap->map->layerCount;
        _characterLayer = (characterLayer < count) ? characterLayer : count - 1;
        _layers = new TileMapLayer*[count];
        for (uint8_t i = 0; i < count; i++) {
            _layers[i] = (i == _characterLayer) ? nullptr : _createLayer(i);
        }
        _arrange();
    }

    TileMapLayer* World::_createLayer(uint8_t layer) {
        TileMapLayer* object = TileMapLayer::Create(_tileMap, layer, _viewX, _viewY, _viewWidth, _viewHeight);
        object->view(_viewX, _viewY);
        return object;
    }

    TileMap* World::tileMap() {
        return _tileMap;
    }

    uint8_t World::characterLayer() {
        return _characterLayer;
    }

    void World::view(int32_t x, int32_t y) {
        if ((x == _viewX) && (y == _viewY)) return;
        _viewX = x;
        _viewY = y;
        // The content moves against the view, and the layers stay where they are on the stage
        _content->position(-x, -y);
        for (uint8_t i = 0; i < _tileMap->map->layerCount; i++) {
            if (!_layers[i]) continue;
            _layers[i]->position(x, y);
            _layers[i]->view(x, y);
        }
        for (uint16_t i = 0; i < _sliceCount; i++) {
            _slices[i]->position(x, y);
            _slices[i]->view(x, y);
        }
    }

    int32_t World::viewX() {
        return _viewX;
    }

    int32_t World::viewY() {
        return _viewY;
    }

    void World::addCharacter(DisplayObject* character, float_t depthOffset) {
        if (_characterCount == _characterCapacity) {
            // One object of the character layer more than there are characters
            Character* characters = new Character[_characterCapacity + 4];
            TileMapLayer** slices = new TileMapLayer*[_characterCapacity + 5];
            if (_characterCount) memcpy(characters, _characters, _characterCount * sizeof(Character));
            memcpy(slices, _slices, _sliceCount * sizeof(TileMapLayer*));
            delete[] _characters;
            delete[] _slices;
            _characters = characters;
            _slices = slices;
            _characterCapacity += 4;
        }
        // The new object of the character layer goes after the others, and the
        // character goes before it. The new object is not redrawn: it will draw
        // placements that the object before it has drawn until now, so no pixel changes.
        // The character is redrawn, which also redraws what is in front of it
        TileMapLayer* slice = _createLayer(_characterLayer);
        DisplayObject* above = (_characterLayer + 1 < _tileMap->map->layerCount) ? _layers[_characterLayer + 1] : nullptr;
        _content->addChildBefore(slice, above, false);
        _content->addChildBefore(character, slice);
        _slices[_sliceCount++] = slice;
        _characters[_characterCount++] = { character, depthOffset, 0 };
        _sort(true);
    }

    bool World::removeCharacter(DisplayObject* character) {
        for (uint16_t i = 0; i < _characterCount; i++) {
            if (_characters[i].object != character) continue;
            for (uint16_t j = i + 1; j < _characterCount; j++) _characters[j - 1] = _characters[j];
            _characterCount--;
            // The area where the character was is redrawn. The last object of the
            // character layer is removed without a redraw: the object before it draws
            // its placements from now on, so no pixel changes
            _content->removeChild(character);
            TileMapLayer* slice = _slices[--_sliceCount];
            _content->removeChild(slice, false);
            slice->recycle();
            _sort(true);
            return true;
        }
        return false;
    }

    uint16_t World::characterCount() {
        return _characterCount;
    }

    uint32_t World::addPlacement(uint8_t layer, uint16_t prefab, int16_t x, int16_t y, uint8_t flags, uint8_t effect) {
        uint32_t id = _tileMap->addPlacement(layer, prefab, x, y, flags, effect);
        PlacementData placement;
        if (_tileMap->getPlacement(layer, id, placement)) _dirtyPlacement(placement);
        return id;
    }

    bool World::removePlacement(uint8_t layer, uint32_t id) {
        PlacementData placement;
        if (!_tileMap->getPlacement(layer, id, placement)) return false;
        if (!_tileMap->removePlacement(layer, id)) return false;
        _dirtyPlacement(placement);
        return true;
    }

    void World::_dirtyPlacement(const PlacementData& placement) {
        int32_t x, y, w, h;
        if (!_tileMap->placementBounds(placement, x, y, w, h)) return;
        // Only the part inside the view. The positions of the content are in pixels of
        // the tile map, and the redraw of an area of the content redraws every layer
        // and character in that area
        if (x < _viewX) { w -= _viewX - x; x = _viewX; }
        if (y < _viewY) { h -= _viewY - y; y = _viewY; }
        if (x + w > _viewX + _viewWidth) w = _viewX + _viewWidth - x;
        if (y + h > _viewY + _viewHeight) h = _viewY + _viewHeight - y;
        if ((w > 0) && (h > 0)) _content->dirty(x, y, w, h);
    }

    void World::_arrange() {
        // Children are drawn in the order of the list: the layers under the character
        // layer, then the first object of the character layer, then the layers over it.
        // addCharacter adds a character and one more object of the character layer
        _slices = new TileMapLayer*[1];
        _slices[0] = _createLayer(_characterLayer);
        _sliceCount = 1;
        uint8_t count = _tileMap->map->layerCount;
        for (uint8_t i = 0; i < _characterLayer; i++) _content->addChild(_layers[i]);
        _content->addChild(_slices[0]);
        for (uint8_t i = _characterLayer + 1; i < count; i++) _content->addChild(_layers[i]);
    }

    void World::_sort(bool place) {
        // The characters move little between two frames, so the list is nearly sorted
        // and an insertion sort does few steps
        for (uint16_t i = 0; i < _characterCount; i++) {
            Character c = _characters[i];
            c.depth = (int32_t)floorf(c.object->y() + c.depthOffset);
            uint16_t j = i;
            while ((j > 0) && (_characters[j - 1].depth > c.depth)) {
                _characters[j] = _characters[j - 1];
                j--;
                place = true;
            }
            _characters[j] = c;
        }
        // In the list of children, character i is between object i and object i + 1 of
        // the character layer. The characters are moved in the list without a redraw.
        // The order of two objects matters only where they overlap. The order changes
        // only when a character has moved, and the stage redraws the area where that
        // character was and the area where it is now
        if (place) {
            for (uint16_t i = 0; i < _characterCount; i++) {
                _content->moveChildBefore(_characters[i].object, _slices[i + 1], false);
            }
        }
        // Object i draws the placements that are behind character i and in front of
        // character i - 1. A placement is behind a character whose depth line is at or
        // below its own. No redraw is asked for, for the same reason
        for (uint16_t i = 0; i < _sliceCount; i++) {
            int32_t minDepth = (i == 0) ? INT16_MIN : _characters[i - 1].depth + 1;
            int32_t maxDepth = (i == _characterCount) ? INT16_MAX : _characters[i].depth;
            _slices[i]->parts(i == 0, minDepth, maxDepth, false);
        }
    }

    void World::update(float_t dt, boolean isRenderUpdate) {
        if (isRenderUpdate && _tileMap) _sort();
        DisplayObject::update(dt, isRenderUpdate);
    }

}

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
            Character* larger = new Character[_characterCapacity + 4];
            if (_characterCount) memcpy(larger, _characters, _characterCount * sizeof(Character));
            delete[] _characters;
            _characters = larger;
            _characterCapacity += 4;
        }
        _characters[_characterCount++] = { character, depthOffset, 0 };
        _sort();
        _arrange();
    }

    bool World::removeCharacter(DisplayObject* character) {
        for (uint16_t i = 0; i < _characterCount; i++) {
            if (_characters[i].object != character) continue;
            for (uint16_t j = i + 1; j < _characterCount; j++) _characters[j - 1] = _characters[j];
            _characterCount--;
            _content->removeChild(character);
            _arrange();
            return true;
        }
        return false;
    }

    uint16_t World::characterCount() {
        return _characterCount;
    }

    uint32_t World::addPlacement(uint8_t layer, uint16_t prefab, int16_t x, int16_t y, uint8_t flags, uint8_t effect) {
        uint32_t id = _tileMap->addPlacement(layer, prefab, x, y, flags, effect);
        if (id == CRAFTMICRO_TILEMAP_NO_PLACEMENT) return id;
        if (layer == _characterLayer) {
            for (uint16_t i = 0; i < _sliceCount; i++) _slices[i]->dirty();
        }
        else {
            _layers[layer]->dirty();
        }
        return id;
    }

    bool World::removePlacement(uint8_t layer, uint32_t id) {
        if (!_tileMap->removePlacement(layer, id)) return false;
        if (layer == _characterLayer) {
            for (uint16_t i = 0; i < _sliceCount; i++) _slices[i]->dirty();
        }
        else {
            _layers[layer]->dirty();
        }
        return true;
    }

    void World::_arrange() {
        // The character layer needs one object more than there are characters
        uint16_t needed = _characterCount + 1;
        if (needed != _sliceCount) {
            TileMapLayer** slices = new TileMapLayer*[needed];
            for (uint16_t i = 0; i < needed; i++) {
                slices[i] = (i < _sliceCount) ? _slices[i] : _createLayer(_characterLayer);
            }
            for (uint16_t i = needed; i < _sliceCount; i++) {
                _content->removeChild(_slices[i]);
                _slices[i]->recycle();
            }
            delete[] _slices;
            _slices = slices;
            _sliceCount = needed;
        }
        // Children are drawn in the order of the list: the layers under the character
        // layer, then its objects with one character between each two, then the layers over it
        _content->removeAllChildren(false);
        uint8_t count = _tileMap->map->layerCount;
        for (uint8_t i = 0; i < _characterLayer; i++) _content->addChild(_layers[i]);
        for (uint16_t i = 0; i < _sliceCount; i++) {
            _content->addChild(_slices[i]);
            if (i < _characterCount) _content->addChild(_characters[i].object);
        }
        for (uint8_t i = _characterLayer + 1; i < count; i++) _content->addChild(_layers[i]);
        // Every object is redrawn, so the ranges can be set without a redraw of their own
        _sort();
    }

    void World::_sort() {
        // The characters move little between two frames, so the list is nearly sorted
        // and an insertion sort does few steps
        bool changed = false;
        for (uint16_t i = 0; i < _characterCount; i++) {
            Character c = _characters[i];
            c.depth = (int32_t)floorf(c.object->y() + c.depthOffset);
            uint16_t j = i;
            while ((j > 0) && (_characters[j - 1].depth > c.depth)) {
                _characters[j] = _characters[j - 1];
                j--;
                changed = true;
            }
            _characters[j] = c;
        }
        if (changed && (_sliceCount == _characterCount + 1)) {
            // Two characters passed each other, so the order of the children changes
            _arrange();
            return;
        }
        if (_sliceCount != _characterCount + 1) return;
        // Object i draws the placements that are behind character i and in front of
        // character i - 1. A placement is behind a character whose depth line is at or
        // below its own. No redraw is asked for: a range changes only when a character
        // moves, and the order of a placement and a character matters only where the
        // character is, which is redrawn because the character moved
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

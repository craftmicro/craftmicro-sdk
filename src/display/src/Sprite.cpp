#include "../Sprite.h"

namespace craft {

    Sprite* Sprite::Create(const PixmapData* pixmapData, uint16_t tileIndex) {
        Sprite* sprite = MemoryPool<Sprite>::Create();
        sprite->set(pixmapData, tileIndex);
        return sprite;
    }

    void Sprite::reset() {
        Pixmap::reset();
        tileIndex = 0;
    }

    void Sprite::set(const PixmapData* pixmapData, uint16_t tileIndex) {
        reset();
        if (pixmapData) {
            Pixmap::set(pixmapData);
            this->tileIndex = tileIndex;
            width(pixmapData->tileWidth);
            height(pixmapData->tileHeight);
        }
        _resetOrientation();
        dirty();
    }

    void Sprite::update(float_t dt, boolean isRenderUpdate) {
        // Update self

        // Update children
        DisplayObject::update(dt, isRenderUpdate);
    }

    void Sprite::_resetOrientation() {
        _supported = true;
        _dataStart = 0;
        _dataStepX = 1;
        _dataStepY = pixmapData ? pixmapData->tileWidth : 0;
    }

    bool Sprite::isTransformSupported() {
        return _supported;
    }

    void Sprite::_transformed() {
        _resetOrientation();
        // With exact values, the corners of the bounds are whole pixels from the
        // position, and the children are placed by an exact matrix as well
        _supported = _transform->snapToRightAngles();
        DisplayObject::_transformed();
        if (!_supported || !pixmapData) return;
        int32_t a = (int32_t)_transform->a, b = (int32_t)_transform->b, c = (int32_t)_transform->c, d = (int32_t)_transform->d;

        // The pixel (rx, ry) of the bounds shows the pixel (u, v) of the tile:
        //   u = a * rx + b * ry + u0
        //   v = c * rx + d * ry + v0
        // (the inverse of the transform; u0 and v0 make the lowest value 0)
        int32_t tw = pixmapData->tileWidth;
        int32_t th = pixmapData->tileHeight;
        int32_t u0 = (a + b < 0) ? tw - 1 : 0;
        int32_t v0 = (c + d < 0) ? th - 1 : 0;
        _dataStart = v0 * tw + u0;
        _dataStepX = c * tw + a;
        _dataStepY = d * tw + b;
    }

    void Sprite::beginLine(int16_t ry) {}

    void Sprite::calcPixel(int16_t rx, int16_t ry) {
        renderSpan(rx, ry, 1, &_rc);
        _ra = alphaFloat(_rc >> 24);
    }

    void Sprite::renderSpan(int16_t rx, int16_t ry, int16_t count, color8888* out) {
        int32_t tw = pixmapData->tileWidth;
        int32_t th = pixmapData->tileHeight;
        if (!_supported) {
            // The bounds are those of the transformed tile, which can be larger than
            // the tile. The tile is drawn at their top left, and nothing elsewhere
            int32_t inside = (ry >= 0 && ry < th && rx >= 0) ? min((int32_t)count, tw - rx) : 0;
            if (inside < 0) inside = 0;
            for (int32_t i = inside; i < count; i++) out[i] = 0;
            count = inside;
            if (!count) return;
        }
        // Offset of the first pixel in the data. The step to the next pixel is 1 or -1
        // along a row of the tile, or one row up or down if the tile is turned on its side
        int32_t offset = tileIndex * th * tw + _dataStart + ry * _dataStepY + rx * _dataStepX;
        getPixels(offset, _dataStepX, count, out);
        if (blendMode == BlendMode::Stamp) {
            // The blue channel of the pixmap is the alpha of the stamp color
            color8888 c = color & 0xffffff;
            while (count--) {
                *out = ((*out & 255) << 24) | c;
                out++;
            }
        }
    }

    /**
     * Layered Sprite
     */

    LayeredSprite* LayeredSprite::Create(const LayeredSpriteData* data, uint8_t animation, bool start) {
        LayeredSprite* sprite = MemoryPool<LayeredSprite>::Create();
        sprite->set(data, animation, start);
        return sprite;
    }

    void LayeredSprite::reset() {
        _supported = true;
        _stepU = 1;
        _stepV = 0;
        _lineU = 0;
        _lineV = 1;
        _startU = 0;
        _startV = 0;
        _data = nullptr;
        _anim = nullptr;
        _frame = nullptr;
        _playing = false;
        _framePos = 0;
        _frameIndex = 0;
        _animForward = true;
        _repeats = 0;
        _passes = 0;
        _finished = false;
    }

    void LayeredSprite::set(const LayeredSpriteData* data, uint8_t animation, bool start) {
        reset();
        if (data) {
            _data = data;
            width(_data->width);
            height(_data->height);
            this->animation(animation);
            if (start) this->resume();
        }
        dirty();
    }

    void LayeredSprite::animation(int index) {
        if (!_data || index < 0 || index >= _data->animCount) _anim = nullptr;
        else _anim = &_data->animData[index];
        _repeats = _anim ? _anim->repeats : 0;
        _rewind();
    }

    int LayeredSprite::animation(const char* name) {
        int index = animationIndex(name);
        if (index >= 0) animation(index);
        return index;
    }

    void LayeredSprite::_rewind() {
        const SpriteFrame* frame = _frame;
        _frame = nullptr;
        _frameIndex = 0;
        _framePos = 0;
        _animForward = true;
        _passes = 0;
        _finished = false;
        if (_anim && _anim->frameCount > 0) {
            if (_anim->direction == AnimationDirection::Reverse || _anim->direction == AnimationDirection::PingPongReverse) {
                _frameIndex = _anim->frameCount - 1;
                _animForward = false;
            }
            _frame = &_anim->frameData[_frameIndex];
        }
        if (_frame != frame) dirty();
    }

    void LayeredSprite::seek(float_t time) {
        _rewind();
        advance(time);
    }

    void LayeredSprite::advance(float_t dt) {
        if (!_frame || _finished) return;
        int16_t count = _anim->frameCount;
        int16_t index = _frameIndex;
        // The number of frames without a duration that were passed one after the other
        int16_t skipped = 0;
        while (dt > 0) {
            float_t left = _anim->frameData[index].duration - _framePos;
            if (dt < left) {
                _framePos += dt;
                break;
            }
            // The frame has been shown for its full duration
            if (left > 0) {
                dt -= left;
                skipped = 0;
            }
            // If no frame has a duration, a looping animation never uses up the time
            else if (_repeats == 0 && ++skipped > count * 2) break;

            int16_t next = index + (_animForward ? 1 : -1);
            if (next < 0 || next >= count) {
                // The end of a pass
                if (_repeats > 0 && ++_passes >= _repeats) {
                    _finished = true;
                    break;
                }
                if (_anim->direction == AnimationDirection::PingPong || _anim->direction == AnimationDirection::PingPongReverse) {
                    // Turn around. The frame at the turn is shown once
                    _animForward = !_animForward;
                    next = count > 1 ? index + (_animForward ? 1 : -1) : index;
                }
                else {
                    next = _animForward ? 0 : count - 1;
                }
            }
            index = next;
            _framePos = 0;
        }
        if (index != _frameIndex) {
            _frameIndex = index;
            _frame = &_anim->frameData[_frameIndex];
            dirty();
        }
    }

    void LayeredSprite::pause() {
        _playing = false;
    }

    void LayeredSprite::resume() {
        _playing = true;
    }

    uint8_t LayeredSprite::repeats() {
        return _repeats;
    }

    void LayeredSprite::repeats(uint8_t count) {
        _repeats = count;
    }

    bool LayeredSprite::isFinished() {
        return _finished;
    }

    void LayeredSprite::update(float_t dt, boolean isRenderUpdate) {
        // Update self
        if (isRenderUpdate) {
            if (_playing) advance(dt);
        }

        // Update children
        DisplayObject::update(dt, isRenderUpdate);
    }

    int LayeredSprite::animationIndex(const char* name) {
        if (!_data) return -1;
        // Each name is stored as one byte with the length, then the characters
        const char* stored = (const char*)_data->animNames;
        for (int a = 0; a < _data->animCount; a++) {
            uint8_t len = *stored++;
            // The name must also end where the stored name ends
            if (strncmp(name, stored, len) == 0 && name[len] == '\0') return a;
            stored += len;
        }
        return -1;
    }

    bool LayeredSprite::isTransformSupported() {
        return _supported;
    }

    void LayeredSprite::_transformed() {
        // With exact values, the corners of the bounds are whole pixels from the
        // position, and the children are placed by an exact matrix as well
        _supported = _transform->snapToRightAngles();
        DisplayObject::_transformed();

        // The pixel (rx, ry) of the bounds shows the pixel (u, v) of the sprite:
        //   u = a * rx + b * ry + u0
        //   v = c * rx + d * ry + v0
        // (the inverse of the transform; u0 and v0 make the lowest value 0)
        _stepU = 1;
        _stepV = 0;
        _lineU = 0;
        _lineV = 1;
        _startU = 0;
        _startV = 0;
        if (!_supported || !_data) return;
        _stepU = (int8_t)_transform->a;
        _lineU = (int8_t)_transform->b;
        _stepV = (int8_t)_transform->c;
        _lineV = (int8_t)_transform->d;
        if (_stepU + _lineU < 0) _startU = _data->width - 1;
        if (_stepV + _lineV < 0) _startV = _data->height - 1;
    }

    void LayeredSprite::beginLine(int16_t ry) {}

    void LayeredSprite::calcPixel(int16_t rx, int16_t ry) {
        renderSpan(rx, ry, 1, &_rc);
        _ra = alphaFloat(_rc >> 24);
    }

    void LayeredSprite::renderSpan(int16_t rx, int16_t ry, int16_t count, color8888* out) {
        for (int16_t i = 0; i < count; i++) out[i] = 0;
        if (!_frame) return;
        int32_t n = count;
        if (!_supported) {
            // The bounds are those of the transformed sprite, which can be larger than
            // the sprite. The sprite is drawn at their top left, and nothing elsewhere
            if (rx < 0 || ry < 0 || ry >= _data->height) return;
            n = min(n, (int32_t)_data->width - rx);
            if (n <= 0) return;
        }

        // The pixel of the sprite that the first pixel of the run shows. Each next
        // pixel of the run is one pixel along a row of the sprite (_stepU is 1 or -1),
        // or along a column if the sprite is turned on its side (_stepV is 1 or -1)
        int32_t u = _stepU * rx + _lineU * ry + _startU;
        int32_t v = _stepV * rx + _lineV * ry + _startV;

        // Draw each layer that the run crosses, from the lowest to the highest
        for (int i = 0; i < _frame->layerCount; i++) {
            const SpriteLayer* layer = &_frame->layerData[i];
            const SpritePart* part = &_data->partData[layer->partIndex];
            int32_t partWidth = part->width;
            int32_t partHeight = part->height;
            if (layer->orientation & Transform::Rotate90) {
                partWidth = part->height;
                partHeight = part->width;
            }
            // The first pixel of the run, from the corner of the layer
            int32_t lu = u - layer->x;
            int32_t lv = v - layer->y;
            // The position that changes along the run, its step, and the size of the layer in that direction
            int32_t moving, step, size;
            if (_stepU != 0) {
                if (lv < 0 || lv >= partHeight) continue;
                moving = lu;
                step = _stepU;
                size = partWidth;
            }
            else {
                if (lu < 0 || lu >= partWidth) continue;
                moving = lv;
                step = _stepV;
                size = partHeight;
            }
            // The first and last pixel of the run that are inside the layer
            int32_t first = (step > 0) ? -moving : moving - (size - 1);
            int32_t last = (step > 0) ? size - 1 - moving : moving;
            if (first < 0) first = 0;
            if (last > n - 1) last = n - 1;
            if (first > last) continue;

            int32_t dataStep = _stepU * layer->strideX + _stepV * layer->strideY;
            const uint8_t* p = part->partData + layer->start
                + (lv + first * _stepV) * layer->strideY
                + (lu + first * _stepU) * layer->strideX;
            color8888* o = out + first;
            for (int32_t k = first; k <= last; k++) {
                color8888 c = _data->paletteData[*p];
                if (c >> 24) *o = c | 0xff000000;
                p += dataStep;
                o++;
            }
        }
    }

} // namespace craft
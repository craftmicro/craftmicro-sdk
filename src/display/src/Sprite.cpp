#include "../Sprite.h"
#include "utils/Math.h"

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

    bool Sprite::_snapMatrix() {
        // The four values that rotate and scale, each as the nearest whole number.
        // Sine and cosine of a multiple of 90 degrees are not exactly 0, 1 or -1 in
        // floating point, so a small difference is accepted
        float_t values[4] = { _transform->a, _transform->b, _transform->c, _transform->d };
        int32_t m[4];
        for (int i = 0; i < 4; i++) {
            m[i] = (int32_t)floor(values[i] + (float_t)0.5);
            // A value that is not a number also fails
            if (!Math::approx(values[i], (float_t)m[i]) || m[i] < -1 || m[i] > 1) return false;
        }
        int32_t a = m[0], b = m[1], c = m[2], d = m[3];
        // Not turned or turned by 180 degrees (a and d), or turned by 90 or 270 degrees (b and c)
        bool upright = (a != 0) && (d != 0) && (b == 0) && (c == 0);
        bool sideways = (a == 0) && (d == 0) && (b != 0) && (c != 0);
        if (!upright && !sideways) return false;

        // With exact values, the corners of the bounds are whole pixels from the
        // position, and the children are placed by an exact matrix as well
        _transform->a = a;
        _transform->b = b;
        _transform->c = c;
        _transform->d = d;

        // A position that is a whole number of pixels can be slightly off after it was
        // turned with a parent whose values are not exact (4.999999 for 5). The bounds
        // are truncated to whole pixels, so such a position would be drawn 1 pixel off
        float_t tx = floor(_transform->tx + (float_t)0.5);
        float_t ty = floor(_transform->ty + (float_t)0.5);
        if (Math::approx(_transform->tx, tx)) _transform->tx = tx;
        if (Math::approx(_transform->ty, ty)) _transform->ty = ty;
        return true;
    }

    void Sprite::_transformed() {
        _resetOrientation();
        if (!_snapMatrix()) _supported = false;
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

    void LayeredSprite::beginLine(int16_t ry) {}

    void LayeredSprite::calcPixel(int16_t rx, int16_t ry) {
        if (!_frame) return;

        // Step through each layer
        _ra = 0.0;
        const SpriteLayer* layer;
        const SpritePart* part;
        color8888 c;
        uint8_t a;
        for (int i = 0; i < _frame->layerCount; i++) {
            layer = &_frame->layerData[i];
            part = &_data->partData[layer->partIndex];
            int partWidth = part->width;
            int partHeight = part->height;
            if (layer->orientation & Transform::Rotate90) {
                partWidth = part->height;
                partHeight = part->width;
            }
            // Check if part visible
            if (rx >= layer->x && rx < (layer->x + partWidth) && ry >= layer->y && ry < (layer->y + partHeight)) {
                // Draw pixel
                c = _data->paletteData[part->partData[layer->start + (ry - layer->y) * layer->strideY + (rx - layer->x) * layer->strideX]];
                a = c >> 24;
                if (a > 0) {
                    _rc = c;
                    _ra = 1.0; //(_rc >> 24) / 255.0;
                }
            }
        }
    }

    void LayeredSprite::renderSpan(int16_t rx, int16_t ry, int16_t count, color8888* out) {
        for (int16_t i = 0; i < count; i++) out[i] = 0;
        if (!_frame) return;
        int16_t rx2 = rx + count - 1;

        // Draw each layer that is on this line, from the lowest to the highest
        for (int i = 0; i < _frame->layerCount; i++) {
            const SpriteLayer* layer = &_frame->layerData[i];
            const SpritePart* part = &_data->partData[layer->partIndex];
            int partWidth = part->width;
            int partHeight = part->height;
            if (layer->orientation & Transform::Rotate90) {
                partWidth = part->height;
                partHeight = part->width;
            }
            if (ry < layer->y || ry >= (layer->y + partHeight)) continue;
            int16_t x = max((int)rx, (int)layer->x);
            int16_t x2 = min((int)rx2, layer->x + partWidth - 1);
            if (x > x2) continue;
            const uint8_t* p = part->partData + layer->start + (ry - layer->y) * layer->strideY + (x - layer->x) * layer->strideX;
            color8888* o = out + (x - rx);
            for (; x <= x2; x++) {
                color8888 c = _data->paletteData[*p];
                if (c >> 24) *o = c | 0xff000000;
                p += layer->strideX;
                o++;
            }
        }
    }

} // namespace craft
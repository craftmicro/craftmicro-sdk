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
        dirty();
    }

    void Sprite::update(float_t dt, boolean isRenderUpdate) {
        // Update self

        // Update children
        DisplayObject::update(dt, isRenderUpdate);
    }

    void Sprite::beginLine(int16_t ry) {
        switch (transform) {
            case Transform::FlipH:
                _dataOffset = (tileIndex * pixmapData->tileHeight + ry + 1) * pixmapData->tileWidth - renderBounds->x - 1;
                _dataStep = -1;
                break;
            case Transform::FlipV:
                _dataOffset = ((tileIndex + 1) * pixmapData->tileHeight - ry - 1) * pixmapData->tileWidth + renderBounds->x;
                _dataStep = 1;
                break;
            case Transform::FlipH | Transform::FlipV:
                _dataOffset = ((tileIndex + 1) * pixmapData->tileHeight - ry) * pixmapData->tileWidth - renderBounds->x - 1;
                _dataStep = -1;
                break;
            default:
                _dataOffset = (tileIndex * pixmapData->tileHeight + ry) * pixmapData->tileWidth + renderBounds->x;
                _dataStep = 1;
        }
    }

    void Sprite::calcPixel(int16_t rx, int16_t ry) {
        _rc = getPixel(_dataOffset);
        _dataOffset += _dataStep;
        switch (blendMode) {
            case BlendMode::Stamp:
                _ra = alphaFloat(_rc & 255);
                _rc = color;
                break;
            default:
                _ra = alphaFloat(_rc >> 24);
        }
    }

    void Sprite::renderSpan(int16_t rx, int16_t ry, int16_t count, color8888* out) {
        // Offset of the first pixel in the data, and the direction to step
        int32_t tw = pixmapData->tileWidth;
        int32_t th = pixmapData->tileHeight;
        int32_t offset;
        int32_t step = 1;
        switch (transform) {
            case Transform::FlipH:
                offset = (tileIndex * th + ry + 1) * tw - rx - 1;
                step = -1;
                break;
            case Transform::FlipV:
                offset = ((tileIndex + 1) * th - ry - 1) * tw + rx;
                break;
            case Transform::FlipH | Transform::FlipV:
                offset = ((tileIndex + 1) * th - ry) * tw - rx - 1;
                step = -1;
                break;
            default:
                offset = (tileIndex * th + ry) * tw + rx;
        }
        getPixels(offset, step, count, out);
        if (blendMode == BlendMode::Stamp) {
            // The blue channel of the pixmap is the alpha of the stamp color
            color8888 c = color & 0xffffff;
            while (count--) {
                *out = ((*out & 255) << 24) | c;
                out++;
            }
        }
    }

    void Sprite::skipPixel(int16_t rx, int16_t ry) {
        _dataOffset += _dataStep;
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
        if (index < 0 || index >= _data->animCount) {
            _anim = nullptr;
            _frame = nullptr;
            _frameIndex = 0;
            _animForward = true;
            return;
        }
        _anim = &_data->animData[index];
        if (_anim->direction == AnimationDirection::Reverse) {
            _frameIndex = _anim->frameCount - 1;
            _animForward = false;
        }
        else {
            _frameIndex = 0;
            _animForward = true;
        }
        _frame = &_anim->frameData[_frameIndex];
    }

    int LayeredSprite::animation(const char* name) {
        int index = getAnimationIndex(name);
        if (index >= 0) animation(index);
        return index;
    }

    void LayeredSprite::seek(float_t time) {
        // Go to the first frame of the animation, which is the last frame of the
        // data if the animation plays in reverse
        int8_t newIndex;
        _framePos = 0;
        if (_anim->direction == AnimationDirection::Reverse) {
            newIndex = _anim->frameCount - 1;
            _animForward = false;
        }
        else {
            newIndex = 0;
            _animForward = true;
        }
        if (newIndex != _frameIndex) {
            _frameIndex = newIndex;
            _frame = &_anim->frameData[_frameIndex];
            dirty();
        }
        advance(time);
    }

    void LayeredSprite::advance(float_t pos) {
        int8_t newIndex = _frameIndex;
        float_t r;
        while (pos > 0) {
            r = (_frame->duration - _framePos) - pos;
            if (r < 0) {
                if (_animForward) {
                    newIndex++;
                    if (newIndex >= _anim->frameCount) {
                        if (_anim->direction == AnimationDirection::PingPong) {
                            newIndex = _anim->frameCount - 2;
                            if (newIndex < 0) newIndex = 0;
                            _animForward = false;
                        }
                        else {
                            newIndex = 0;
                        }
                    }
                }
                else {
                    newIndex--;
                    if (newIndex < 0) {
                        if (_anim->direction == AnimationDirection::PingPong) {
                            newIndex = 1;
                            if (_anim->frameCount < 2) newIndex = 0;
                            _animForward = true;
                        }
                        else {
                            newIndex = _anim->frameCount - 1;
                        }
                    }
                }
                _frame = &_anim->frameData[newIndex];
                _framePos = 0;
                pos += r;
            }
            else {
                _framePos += pos;
                pos = -1.0f;
            }
        }
        if (newIndex != _frameIndex) {
            _frameIndex = newIndex;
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

    void LayeredSprite::update(float_t dt, boolean isRenderUpdate) {
        // Update self
        if (isRenderUpdate) {
            if (_playing) advance(dt);
        }

        // Update children
        DisplayObject::update(dt, isRenderUpdate);
    }

    int LayeredSprite::getAnimationIndex(const char* name) {
        int offset = 0;
        int len = 0;
        bool matched = true;
        for (int a = 0; a < _data->animCount; a++) {
            matched = true;
            len = _data->animNames[offset];
            for (int c = 0; c < len; c++) {
                if ((name[c] == '\0') || (_data->animNames[offset + 1 + c] != name[c])) {
                    offset += (len + 1);
                    matched = false;
                    break;
                }
            }
            if (matched) return a;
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
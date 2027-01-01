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
        _sampling = Sampling::bilinear;
    }

    void Sprite::sampling(Sampling value) {
        if (value == _sampling) return;
        _sampling = value;
        dirty();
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
        _drawMode = DrawMode::rightAngles;
        _dataStart = 0;
        _dataStepX = 1;
        _dataStepY = pixmapData ? pixmapData->tileWidth : 0;
    }

    void Sprite::_transformed() {
        _resetOrientation();
        // With exact values, the corners of the bounds are whole pixels from the
        // position, and the children are placed by an exact matrix as well
        if (_transform->snapToRightAngles()) {
            DisplayObject::_transformed();
            if (!pixmapData) return;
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
            return;
        }

        // Any other matrix. Nothing is drawn until every check has passed
        _drawMode = DrawMode::nothing;
        globalBounds->clear();
        if (!pixmapData) return;
        int32_t tw = pixmapData->tileWidth;
        int32_t th = pixmapData->tileHeight;
        if (tw >= AffineSpan::LIMIT || th >= AffineSpan::LIMIT) return;

        // The bounds are the pixels whose centres are in the bounding box of the
        // transformed tile. With bilinear sampling a pixel whose centre is up to half
        // a pixel of the tile outside the tile still has a part of an edge pixel
        bool bilinear = _sampling != Sampling::nearest;
        float_t margin = bilinear ? (float_t)0.5 : (float_t)0;
        Rect box = Rect(_ox - margin, _oy - margin, (float_t)tw + margin * 2, (float_t)th + margin * 2);
        box.transform(_transform);
        ClipRect bounds;
        if (!bounds.setPixelCentres(&box) || bounds.isEmpty()) return;

        // The inverse of the matrix gives the position in the object of a position
        // on the display, and the tile has its top left at (_ox, _oy) in the object.
        // With bilinear sampling the position is that of the top left of the 4
        // pixels, which is half a pixel less, plus 1 (Pixmap::getPixelsBilinear):
        // together the position from half a pixel before the tile
        Matrix inverse;
        inverse.copy(_transform);
        if (!inverse.invert()) return;
        if (!_span.set(&inverse, bounds.x, bounds.y, bounds.width, bounds.height, _ox - margin, _oy - margin)) return;
        globalBounds->set(&bounds);
        if (bilinear) _drawMode = DrawMode::bilinear;
        else _drawMode = _span.isRowAligned() ? DrawMode::scaled : DrawMode::affine;
    }

    void Sprite::_setLine(int32_t ry) {
        int32_t tw = pixmapData->tileWidth;
        int32_t th = pixmapData->tileHeight;
        // Positions from 0 to below the size plus 1 have at least one of their 4
        // pixels in the tile. Positions from 1 to below the size have all 4 in it
        _span.line(ry, globalBounds->width, tw + 1, th + 1);
        _insideFirst = _span.lineFirst;
        _insideLast = _span.lineLast;
        affineClip(_span.lineU - 65536, _span.duX, (tw - 1) << 16, _insideFirst, _insideLast);
        affineClip(_span.lineV - 65536, _span.dvX, (th - 1) << 16, _insideFirst, _insideLast);
    }

    void Sprite::beginLine(int16_t ry) {
        if (_drawMode == DrawMode::scaled || _drawMode == DrawMode::affine) _span.line(ry, globalBounds->width, pixmapData->tileWidth, pixmapData->tileHeight);
        else if (_drawMode == DrawMode::bilinear) _setLine(ry);
    }

    void Sprite::calcPixel(int16_t rx, int16_t ry) {
        renderSpan(rx, ry, 1, &_rc);
        _ra = alphaFloat(_rc >> 24);
    }

    void Sprite::renderSpan(int16_t rx, int16_t ry, int16_t count, color8888* out) {
        int32_t tw = pixmapData->tileWidth;
        int32_t th = pixmapData->tileHeight;
        if (_drawMode == DrawMode::rightAngles) {
            // Offset of the first pixel in the data. The step to the next pixel is 1 or -1
            // along a row of the tile, or one row up or down if the tile is turned on its side
            int32_t offset = tileIndex * th * tw + _dataStart + ry * _dataStepY + rx * _dataStepX;
            getPixels(offset, _dataStepX, count, out);
        }
        else {
            // The pixels of the run whose centre is in the tile. The others are transparent
            int32_t first = 0, last = -1;
            if (_drawMode != DrawMode::nothing) {
                // A caller can ask for a line without a call of beginLine
                if (ry != _span.lineY) {
                    if (_drawMode == DrawMode::bilinear) _setLine(ry);
                    else _span.line(ry, globalBounds->width, tw, th);
                }
                first = _span.lineFirst > rx ? _span.lineFirst : rx;
                last = _span.lineLast < rx + count - 1 ? _span.lineLast : rx + count - 1;
            }
            if (last < first) {
                for (int32_t i = 0; i < count; i++) out[i] = 0;
                return;
            }
            int32_t before = first - rx;
            int32_t inside = last - first + 1;
            for (int32_t i = 0; i < before; i++) out[i] = 0;
            for (int32_t i = before + inside; i < count; i++) out[i] = 0;
            out += before;
            count = (int16_t)inside;
            // The position is calculated from the start of the line, so that a pixel
            // is the same in a run that starts anywhere
            int32_t u = _span.lineU + first * _span.duX;
            int32_t tile = tileIndex * th * tw;
            const bool fine = _sampling == Sampling::bilinearFine;
            if (_drawMode == DrawMode::bilinear && _span.isRowAligned() && _span.duX >= -65536 && _span.duX <= 65536) {
                // A scale of 1 or more without rotation: the whole run mixes the same
                // two rows, and most pixels need at most one column of the tile that
                // the pixel before did not need. (At a smaller scale every pixel needs
                // two new columns, and the code for any transform is faster)
                getPixelsBilinearScaled(tile, tw, th, u, _span.lineV, _span.duX, inside, fine, out);
            }
            else if (_drawMode == DrawMode::bilinear) {
                // Up to three runs: pixels at the edge of the tile, pixels whose 4
                // pixels are all inside the tile, and pixels at the other edge
                int32_t du = _span.duX, dv = _span.dvX;
                int32_t lineU = _span.lineU, lineV = _span.lineV;
                int32_t from = _insideFirst > first ? _insideFirst : first;
                int32_t to = _insideLast < last ? _insideLast : last;
                if (to < from) {
                    getPixelsBilinear(tile, tw, th, u, lineV + first * dv, du, dv, inside, false, fine, out);
                }
                else {
                    if (from > first) getPixelsBilinear(tile, tw, th, u, lineV + first * dv, du, dv, from - first, false, fine, out);
                    getPixelsBilinear(tile, tw, th, lineU + from * du, lineV + from * dv, du, dv, to - from + 1, true, fine, out + (from - first));
                    if (to < last) getPixelsBilinear(tile, tw, th, lineU + (to + 1) * du, lineV + (to + 1) * dv, du, dv, last - to, false, fine, out + (to + 1 - first));
                }
            }
            else if (_drawMode == DrawMode::scaled) {
                getPixelsScaled(tile + (_span.lineV >> 16) * tw, u, _span.duX, inside, out);
            }
            else {
                getPixelsAffine(tile, tw, u, _span.lineV + first * _span.dvX, _span.duX, _span.dvX, inside, out);
            }
        }
        if (blendMode == BlendMode::Stamp) {
            // The blue channel of the pixmap is the alpha of the stamp color
            color8888 c = color & 0xffffff;
            if (_drawMode == DrawMode::bilinear) {
                // The mixed pixel also has an alpha below 255 where the tile is mixed
                // with the transparent pixels around it
                while (count--) {
                    uint32_t p = *out;
                    *out++ = ((((p & 255) * ((p >> 24) + 1)) >> 8) << 24) | c;
                }
            }
            else {
                while (count--) {
                    *out = ((*out & 255) << 24) | c;
                    out++;
                }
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
        _drawMode = DrawMode::rightAngles;
        _orientation = 0;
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
        _applyAnchor();
        _rewind();
    }

    void LayeredSprite::_applyAnchor() {
        if (!_anchorOrigin || !_anim) return;
        // The origin is stored as the offset of the top left corner from it
        if (_ox == -_anim->anchorX && _oy == -_anim->anchorY) return;
        _ox = -_anim->anchorX;
        _oy = -_anim->anchorY;
        dirty();
    }

    void LayeredSprite::originX(float_t value) {
        _anchorOrigin = false;
        DisplayObject::originX(value);
    }

    void LayeredSprite::originY(float_t value) {
        _anchorOrigin = false;
        DisplayObject::originY(value);
    }

    void LayeredSprite::origin(OriginType position, bool roundToInt) {
        _anchorOrigin = false;
        DisplayObject::origin(position, roundToInt);
    }

    void LayeredSprite::anchorOrigin(bool use) {
        _anchorOrigin = use;
        _applyAnchor();
    }

    bool LayeredSprite::anchorOrigin() {
        return _anchorOrigin;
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

    void LayeredSprite::_transformed() {
        _orientation = 0;
        _startU = 0;
        _startV = 0;
        _drawMode = DrawMode::rightAngles;
        // With exact values, the corners of the bounds are whole pixels from the
        // position, and the children are placed by an exact matrix as well
        if (_transform->snapToRightAngles()) {
            DisplayObject::_transformed();

            // The pixel (rx, ry) of the bounds shows the pixel (u, v) of the sprite:
            //   u = a * rx + b * ry + u0
            //   v = c * rx + d * ry + v0
            // (the inverse of the transform; u0 and v0 make the lowest value 0).
            // The 8 orientations are numbered here, once for each render, so that
            // renderSpan can use code in which a, b, c and d are constants
            if (!_data) return;
            int32_t a = (int32_t)_transform->a, b = (int32_t)_transform->b;
            int32_t c = (int32_t)_transform->c, d = (int32_t)_transform->d;
            if (a != 0) _orientation = (a < 0 ? 1 : 0) | (d < 0 ? 2 : 0);
            else _orientation = 4 | (b < 0 ? 1 : 0) | (c < 0 ? 2 : 0);
            if (a + b < 0) _startU = _data->width - 1;
            if (c + d < 0) _startV = _data->height - 1;
            return;
        }

        // Any other matrix. Nothing is drawn until every check has passed
        _drawMode = DrawMode::nothing;
        globalBounds->clear();
        if (!_data) return;
        if (_data->width >= AffineSpan::LIMIT || _data->height >= AffineSpan::LIMIT) return;

        // The bounds are the pixels whose centres are in the bounding box of the
        // transformed sprite
        Rect box = Rect(_ox, _oy, (float_t)_data->width, (float_t)_data->height);
        box.transform(_transform);
        ClipRect bounds;
        if (!bounds.setPixelCentres(&box) || bounds.isEmpty()) return;

        // The inverse of the matrix gives the position in the object of a position
        // on the display, and the sprite has its top left at (_ox, _oy) in the object
        Matrix inverse;
        inverse.copy(_transform);
        if (!inverse.invert()) return;
        if (!_span.set(&inverse, bounds.x, bounds.y, bounds.width, bounds.height, _ox, _oy)) return;
        globalBounds->set(&bounds);
        _drawMode = DrawMode::affine;
    }

    void LayeredSprite::beginLine(int16_t ry) {
        if (_drawMode == DrawMode::affine) _span.line(ry, globalBounds->width, _data->width, _data->height);
    }

    void LayeredSprite::calcPixel(int16_t rx, int16_t ry) {
        renderSpan(rx, ry, 1, &_rc);
        _ra = alphaFloat(_rc >> 24);
    }

    /**
     * Draw the layers of a frame onto a run of pixels, for one orientation.
     *
     * The orientation is given as template parameters, so the compiler makes one
     * copy of this code for each orientation, in which the multiplications by
     * these values and the tests of them are gone. For a sprite that is not
     * turned (1, 0, 0, 1) what is left is a test of the line, the first and last
     * pixel of the layer on the line, and the loop over the pixels.
     *
     * @tparam STEP_U Change of the x position in the sprite for each pixel to the right on the display (1, 0 or -1)
     * @tparam STEP_V Change of the y position in the sprite for each pixel to the right
     * @tparam LINE_U Change of the x position in the sprite for each line down on the display
     * @tparam LINE_V Change of the y position in the sprite for each line down
     * @param data   The data of the sprite
     * @param frame  The frame to draw
     * @param startU The x position in the sprite of the pixel at the top left of the bounds
     * @param startV The y position in the sprite of that pixel
     * @param rx     The x position of the first pixel of the run, from the left of the bounds
     * @param ry     The line, from the top of the bounds
     * @param n      The number of pixels
     * @param out    (out) The pixels, which the caller has set to 0
     */
    template <int STEP_U, int STEP_V, int LINE_U, int LINE_V>
    static inline void drawLayers(const LayeredSpriteData* data, const SpriteFrame* frame, int32_t startU, int32_t startV, int32_t rx, int32_t ry, int32_t n, color8888* out) {
        // The pixel of the sprite that the first pixel of the run shows. Each next
        // pixel of the run is one pixel along a row of the sprite (STEP_U is 1 or -1),
        // or along a column if the sprite is turned on its side (STEP_V is 1 or -1)
        int32_t u = STEP_U * rx + LINE_U * ry + startU;
        int32_t v = STEP_V * rx + LINE_V * ry + startV;

        // Draw each layer that the run crosses, from the lowest to the highest
        for (int i = 0; i < frame->layerCount; i++) {
            const SpriteLayer* layer = &frame->layerData[i];
            const SpritePart* part = &data->partData[layer->partIndex];
            int32_t partWidth = part->width;
            int32_t partHeight = part->height;
            if (layer->orientation & Transform::Rotate90) {
                partWidth = part->height;
                partHeight = part->width;
            }
            // The position that changes along the run (from the corner of the layer),
            // its step, and the size of the layer in that direction. The other
            // position is the same for the whole run, so test it first
            int32_t moving, size;
            const int32_t step = (STEP_U != 0) ? STEP_U : STEP_V;
            int32_t lu, lv;
            if (STEP_U != 0) {
                lv = v - layer->y;
                if (lv < 0 || lv >= partHeight) continue;
                lu = u - layer->x;
                moving = lu;
                size = partWidth;
            }
            else {
                lu = u - layer->x;
                if (lu < 0 || lu >= partWidth) continue;
                lv = v - layer->y;
                moving = lv;
                size = partHeight;
            }
            // The first and last pixel of the run that are inside the layer
            int32_t first = (step > 0) ? -moving : moving - (size - 1);
            int32_t last = (step > 0) ? size - 1 - moving : moving;
            if (first < 0) first = 0;
            if (last > n - 1) last = n - 1;
            if (first > last) continue;

            const int32_t dataStep = STEP_U * layer->strideX + STEP_V * layer->strideY;
            const uint8_t* p = part->partData + layer->start
                + (lv + first * STEP_V) * layer->strideY
                + (lu + first * STEP_U) * layer->strideX;
            const color8888* palette = data->paletteData;
            color8888* o = out + first;
            for (int32_t k = first; k <= last; k++) {
                color8888 c = palette[*p];
                if (c >> 24) *o = c | 0xff000000;
                p += dataStep;
                o++;
            }
        }
    }

    /**
     * Draw the layers of a frame onto a run of pixels of one line, for a sprite
     * with any scale and rotation.
     *
     * As in drawLayers, each layer is drawn in turn: the run is limited to the
     * pixels whose centre is in the rectangle of the layer, and the position in
     * the layer is then stepped in fixed point along those pixels.
     *
     * @param data  The data of the sprite
     * @param frame The frame to draw
     * @param span  The positions in the sprite, with line() called for this line
     * @param first The first pixel of the run, from the left of the bounds
     * @param last  The last pixel of the run
     * @param out   (out) The pixel of `first`. The caller has set the run to 0
     */
    static void drawLayersAffine(const LayeredSpriteData* data, const SpriteFrame* frame, const AffineSpan& span, int32_t first, int32_t last, color8888* out) {
        const color8888* palette = data->paletteData;
        const int32_t duX = span.duX, dvX = span.dvX;
        for (int i = 0; i < frame->layerCount; i++) {
            const SpriteLayer* layer = &frame->layerData[i];
            const SpritePart* part = &data->partData[layer->partIndex];
            int32_t partWidth = part->width;
            int32_t partHeight = part->height;
            if (layer->orientation & Transform::Rotate90) {
                partWidth = part->height;
                partHeight = part->width;
            }
            // The position in the layer of pixel 0 of the line, and the pixels of the
            // run that are inside the layer
            int32_t lu = span.lineU - ((int32_t)layer->x << 16);
            int32_t lv = span.lineV - ((int32_t)layer->y << 16);
            int32_t from = first, to = last;
            affineClip(lu, duX, partWidth << 16, from, to);
            if (from > to) continue;
            affineClip(lv, dvX, partHeight << 16, from, to);
            if (from > to) continue;

            // The data of the part is read through the orientation of the layer:
            // strideX and strideY are the steps in the data for one pixel of the layer
            const uint8_t* p = part->partData + layer->start;
            const int32_t strideX = layer->strideX, strideY = layer->strideY;
            lu += from * duX;
            lv += from * dvX;
            color8888* o = out + (from - first);
            for (int32_t k = from; k <= to; k++) {
                color8888 c = palette[p[(lv >> 16) * strideY + (lu >> 16) * strideX]];
                if (c >> 24) *o = c | 0xff000000;
                lu += duX;
                lv += dvX;
                o++;
            }
        }
    }

    void LayeredSprite::renderSpan(int16_t rx, int16_t ry, int16_t count, color8888* out) {
        for (int16_t i = 0; i < count; i++) out[i] = 0;
        if (!_frame) return;
        int32_t n = count;
        if (_drawMode != DrawMode::rightAngles) {
            if (_drawMode == DrawMode::nothing) return;
            // A caller can ask for a line without a call of beginLine
            if (ry != _span.lineY) _span.line(ry, globalBounds->width, _data->width, _data->height);
            // The pixels of the run whose centre is in the sprite
            int32_t first = _span.lineFirst > rx ? _span.lineFirst : rx;
            int32_t last = _span.lineLast < rx + n - 1 ? _span.lineLast : rx + n - 1;
            if (last >= first) drawLayersAffine(_data, _frame, _span, first, last, out + (first - rx));
            return;
        }
        // _orientation is set in _transformed: bit 2 is set if the sprite is on its
        // side, and bits 0 and 1 are the signs. Tests of one bit each and not a
        // switch: the compiler makes a jump table for a switch, and a jump through
        // a table took about 28 cycles more for each call on a Cortex-M7
        const uint8_t orientation = _orientation;
        if (orientation == 0) {
            drawLayers<1, 0, 0, 1>(_data, _frame, 0, 0, rx, ry, n, out);
        }
        else if (!(orientation & 4)) {
            if (!(orientation & 2)) drawLayers<-1, 0, 0, 1>(_data, _frame, _startU, _startV, rx, ry, n, out);
            else if (!(orientation & 1)) drawLayers<1, 0, 0, -1>(_data, _frame, _startU, _startV, rx, ry, n, out);
            else drawLayers<-1, 0, 0, -1>(_data, _frame, _startU, _startV, rx, ry, n, out);
        }
        else if (!(orientation & 2)) {
            if (!(orientation & 1)) drawLayers<0, 1, 1, 0>(_data, _frame, _startU, _startV, rx, ry, n, out);
            else drawLayers<0, 1, -1, 0>(_data, _frame, _startU, _startV, rx, ry, n, out);
        }
        else {
            if (!(orientation & 1)) drawLayers<0, -1, 1, 0>(_data, _frame, _startU, _startV, rx, ry, n, out);
            else drawLayers<0, -1, -1, 0>(_data, _frame, _startU, _startV, rx, ry, n, out);
        }
    }

} // namespace craft
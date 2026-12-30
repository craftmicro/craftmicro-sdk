#include "../Shape.h"
#include "utils/Math.h"

namespace craft {

    Shape* Shape::Create() {
        return MemoryPool<Shape>::Create();
    }

    Shape* Shape::Create(const ShapeData* data) {
        Shape* shape = MemoryPool<Shape>::Create();
        shape->set(data);
        return shape;
    }

    bool Shape::set(const ShapeData* data) {
        _hasMatrix = false;
        bool ok = _rasteriser.shape(data);
        if (data) {
            width((float_t)(data->x2 - data->x) / CRAFTMICRO_SHAPE_UNITS);
            height((float_t)(data->y2 - data->y) / CRAFTMICRO_SHAPE_UNITS);
        }
        else {
            width(0);
            height(0);
        }
        dirty();
        return ok;
    }

    const ShapeData* Shape::data() {
        return _rasteriser.shape();
    }

    bool Shape::isValid() {
        return _rasteriser.isValid();
    }

    void Shape::antialias(Antialias mode) {
        if (mode == _antialias) return;
        _antialias = mode;
        // With atRest the next render decides, from whether the drawing moved (see transform)
        if (mode == Antialias::atRest) return;
        bool on = (mode == Antialias::always);
        if (on == _rasteriser.antialias()) return;
        _rasteriser.antialias(on);
        dirty();
    }

    void Shape::origin(OriginType position, bool roundToInt) {
        const ShapeData* data = _rasteriser.shape();
        float_t left = 0, top = 0, right = 0, bottom = 0;
        if (data) {
            left = (float_t)data->x / CRAFTMICRO_SHAPE_UNITS;
            top = (float_t)data->y / CRAFTMICRO_SHAPE_UNITS;
            right = (float_t)data->x2 / CRAFTMICRO_SHAPE_UNITS;
            bottom = (float_t)data->y2 / CRAFTMICRO_SHAPE_UNITS;
        }
        float_t ox, oy;
        switch (position) {
            case OriginType::centerTop:
            case OriginType::center:
            case OriginType::centerBottom:
                ox = (left + right) / 2;
                break;
            case OriginType::rightTop:
            case OriginType::rightCenter:
            case OriginType::rightBottom:
                ox = right;
                break;
            default:
                ox = left;
                break;
        }
        switch (position) {
            case OriginType::leftCenter:
            case OriginType::center:
            case OriginType::rightCenter:
                oy = (top + bottom) / 2;
                break;
            case OriginType::leftBottom:
            case OriginType::centerBottom:
            case OriginType::rightBottom:
                oy = bottom;
                break;
            default:
                oy = top;
                break;
        }
        if (roundToInt) {
            ox = floor(ox);
            oy = floor(oy);
        }
        originX(ox);
        originY(oy);
    }

    void Shape::transform(Matrix* t) {
        // The transform of the object, which its children are placed in
        _transform->copy(t);
        _transform->apply(_sx, _sy, Math::degToRad(_rotation), _localBounds->p1.x, _localBounds->p1.y);
        globalBounds->clear();
        if (!_rasteriser.shape()) return;

        // The transform of the points: the origin of the object is moved to its position
        Matrix m;
        m.copy(_transform);
        m.tx += m.a * _ox + m.c * _oy;
        m.ty += m.b * _ox + m.d * _oy;

        // The rasteriser gets the translation without its whole pixels, which are added
        // to the coordinates when it draws. Its points are then calculated again only
        // if the scale, the rotation or the part of a pixel changes, and the limit on
        // its coordinates applies from the position of the object, not from the corner
        // of the stage. The translation is rounded to the units of the points, so that
        // two positions that differ by whole pixels give exactly the same matrix
        float_t tx = floor(m.tx * CRAFTMICRO_SHAPE_UNITS + (float_t)0.5);
        float_t ty = floor(m.ty * CRAFTMICRO_SHAPE_UNITS + (float_t)0.5);
        const float_t limit = (float_t)30000 * CRAFTMICRO_SHAPE_UNITS;
        // Written so that a value that is not a number also fails
        if (!(tx > -limit && tx < limit && ty > -limit && ty < limit)) return;
        int32_t unitsX = (int32_t)tx, unitsY = (int32_t)ty;
        int32_t pixelX = unitsX >> 4, pixelY = unitsY >> 4;
        m.tx = (float_t)(unitsX & (CRAFTMICRO_SHAPE_UNITS - 1)) / CRAFTMICRO_SHAPE_UNITS;
        m.ty = (float_t)(unitsY & (CRAFTMICRO_SHAPE_UNITS - 1)) / CRAFTMICRO_SHAPE_UNITS;

        bool moved = (pixelX != _pixelX || pixelY != _pixelY);
        _pixelX = pixelX;
        _pixelY = pixelY;
        if (!_hasMatrix || m.a != _matrix.a || m.b != _matrix.b || m.c != _matrix.c || m.d != _matrix.d || m.tx != _matrix.tx || m.ty != _matrix.ty) {
            _matrix.copy(&m);
            _hasMatrix = true;
            _rasteriser.transform(&m);
            moved = true;
        }
        if (_antialias == Antialias::atRest) {
            if (moved) {
                _rasteriser.antialias(false);
            }
            else if (!_rasteriser.antialias()) {
                // At rest since the last render: draw it once more, with antialiasing.
                // The stage reads the dirty flag after this call
                _rasteriser.antialias(true);
                dirty();
            }
        }
        if (!_rasteriser.isValid() || _rasteriser.x2() < _rasteriser.x() || _rasteriser.y2() < _rasteriser.y()) return;

        int32_t x = pixelX + _rasteriser.x(), y = pixelY + _rasteriser.y();
        int32_t x2 = pixelX + _rasteriser.x2(), y2 = pixelY + _rasteriser.y2();
        if (x < -32000 || y < -32000 || x2 > 32000 || y2 > 32000) return;
        globalBounds->set((int16_t)x, (int16_t)y, (int16_t)x2, (int16_t)y2);
        // A local coordinate is from the corner of the global bounds
        _dx = _rasteriser.x();
        _dy = _rasteriser.y();
    }

    uint8_t Shape::drawnAreas(ClipRect* areas, uint8_t capacity, bool clean) {
        if (!clean) {
            // Make the bands for where the drawing is now. They replace the bands of the
            // last render, which the stage has already asked for
            _bandCount = 0;
            if (filters || globalBounds->isEmpty() || !_rasteriser.isValid()) return 0;
            uint8_t most = capacity < MAX_BANDS ? capacity : MAX_BANDS;
            if (most < 2) return 0;
            // To make the bands takes time for every edge, and the bands save time for
            // every pixel that they leave out. For a small drawing, and for a drawing with
            // many edges for its size, the bounds are faster. Measured on an ESP32-S3: 1.2
            // microseconds for each edge, and 1.4 microseconds for each pixel that is left
            // out, which is 13% to 35% of the pixels of the bounds. The stage also merges
            // the bands of a small drawing into one area again
            int32_t pixels = (int32_t)globalBounds->width * globalBounds->height;
            if (pixels < BAND_MIN_PIXELS || pixels < (int32_t)BAND_PIXELS_PER_EDGE * _rasteriser.shape()->edgeCount) return 0;
            int16_t y = globalBounds->y, y2 = globalBounds->y2;
            // Bands of 8 lines, or of the next power of two that gives few enough bands
            uint8_t shift = 3;
            while (((y2 >> shift) - (y >> shift) + 1) > most) shift++;
            if (shift > 10) return 0;
            uint8_t count = (uint8_t)((y2 >> shift) - (y >> shift) + 1);
            int16_t top = (int16_t)((y >> shift) << shift);
            // The rasteriser has its own coordinates: see transform
            int16_t pixelX = globalBounds->x - _dx, pixelY = globalBounds->y - _dy;
            _rasteriser.bands(top - pixelY, shift, count, _bandLeft, _bandRight);
            for (uint8_t i = 0; i < count; i++) {
                if (_bandRight[i] < _bandLeft[i]) continue;
                _bandLeft[i] += pixelX;
                _bandRight[i] += pixelX;
            }
            _bandCount = count;
            _bandShift = shift;
            _bandTop = top;
            _bandY = y;
            _bandY2 = y2;
        }
        if (_bandCount > capacity) return 0;
        uint8_t n = 0;
        for (uint8_t i = 0; i < _bandCount; i++) {
            if (_bandRight[i] < _bandLeft[i]) continue;
            int32_t top = _bandTop + ((int32_t)i << _bandShift);
            int32_t bottom = top + (1 << _bandShift) - 1;
            if (top < _bandY) top = _bandY;
            if (bottom > _bandY2) bottom = _bandY2;
            if (bottom < top) continue;
            areas[n++].set(_bandLeft[i], (int16_t)top, _bandRight[i], (int16_t)bottom);
        }
        // With no areas the stage takes the whole bounds
        return n;
    }

    void Shape::beginLine(int16_t ry) {
        _rasteriser.beginLine(ry + _dy);
    }

    void Shape::renderSpan(int16_t rx, int16_t ry, int16_t count, color8888* out) {
        _rasteriser.renderSpan(rx + _dx, count, out);
    }

    void Shape::calcPixel(int16_t rx, int16_t ry) {
        color8888 c;
        _rasteriser.renderSpan(rx + _dx, 1, &c);
        _rc = c & 0xffffff;
        _ra = (float_t)(c >> 24) / 255;
    }

} // namespace craft

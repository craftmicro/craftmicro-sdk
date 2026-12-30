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

        if (!_hasMatrix || m.a != _matrix.a || m.b != _matrix.b || m.c != _matrix.c || m.d != _matrix.d || m.tx != _matrix.tx || m.ty != _matrix.ty) {
            _matrix.copy(&m);
            _hasMatrix = true;
            _rasteriser.transform(&m);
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

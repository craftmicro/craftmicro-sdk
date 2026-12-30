#include "../EllipticalGradient.h"
#include "graphics/GradientTable.h"

namespace craft {

    EllipticalGradient* EllipticalGradient::Create(uint8_t numStops) {
        EllipticalGradient* g = MemoryPool<EllipticalGradient>::Create();
        g->_setStops(numStops);
        return g;
    }

    void EllipticalGradient::recycle() {
        MemoryPool<EllipticalGradient>::recycle();
    }

    void EllipticalGradient::ellipse(float_t x, float_t y, float_t radiusX, float_t radiusY, float_t rotation) {
        float_t angle = rotation * (float_t)0.017453292519943295;
        position(x, y, x + radiusX * cosf(angle), y + radiusX * sinf(angle));
        // Without a first radius the ellipse has no area, whatever the second radius is
        ratio((radiusX != 0) ? (radiusY / radiusX) : 0);
    }

    float_t EllipticalGradient::ratio() {
        return _ratio;
    }

    void EllipticalGradient::ratio(float_t value) {
        _ratio = (value < 0) ? -value : value;
        _needsCalc = true;
    }

    void EllipticalGradient::beginRender(ClipRect* updateArea) {
        if (!_needsCalc) return;
        _needsCalc = false;
        _buildLut();

        // The first radius, and its length multiplied by itself
        float_t ux = _x2 - _x;
        float_t uy = _y2 - _y;
        float_t length2 = ux * ux + uy * uy;
        // A position in the gradient is the distance along each radius, as a part of that
        // radius. With a radius of 0 every pixel off the other radius is beyond the outer edge
        const float_t beyond = (float_t)1e9;
        if (length2 > 0) {
            _a = ux / length2;
            _c = uy / length2;
            // The second radius is the first turned by a quarter, with the length changed by the ratio
            if (_ratio > 0) {
                _b = -uy / (length2 * _ratio);
                _d = ux / (length2 * _ratio);
            }
            else {
                float_t length = sqrtf(length2);
                _b = -uy / length * beyond;
                _d = ux / length * beyond;
            }
        }
        else {
            _a = beyond;
            _b = 0;
            _c = 0;
            _d = beyond;
        }
    }

    void EllipticalGradient::renderSpan(int16_t rx, int16_t ry, int16_t count, color8888* out) {
        // The position in the gradient of pixel 0 of this line. A pixel is at its whole
        // coordinates, as in the other gradients
        float_t dy = ry - _y;
        float_t originX = _c * dy - _a * _x;
        float_t originY = _d * dy - _b * _x;
        gradientSpanRadial(_lut, originX, originY, _a, _b, rx, count, out);
    }

    void EllipticalGradient::calcPixel(int16_t rx, int16_t ry) {
        color8888 c;
        renderSpan(rx, ry, 1, &c);
        rc = c & 0xffffff;
        ra = (c >> 24) / (float_t)255.0;
    }

} // namespace craft

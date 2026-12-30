#include "../RadialGradient.h"
#include "graphics/GradientTable.h"

namespace craft {

    RadialGradient* RadialGradient::Create(uint8_t numStops) {
        RadialGradient* g = MemoryPool<RadialGradient>::Create();
        g->_setStops(numStops);
        return g;
    }

    void RadialGradient::recycle() {
        MemoryPool<RadialGradient>::recycle();
    }

    void RadialGradient::beginRender(ClipRect* updateArea) {
        if (!_needsCalc) return;
        _needsCalc = false;
        _buildLut();

        // The part of the radius that one pixel of distance is. With a radius of 0 every
        // pixel except the center is beyond the outer edge
        float_t dx = _x2 - _x;
        float_t dy = _y2 - _y;
        float_t radius = sqrtf(dx * dx + dy * dy);
        _scale = (radius > 0) ? (1 / radius) : (float_t)1e9;
    }

    void RadialGradient::renderSpan(int16_t rx, int16_t ry, int16_t count, color8888* out) {
        // The position of pixel 0 of this line, measured from the center in parts of the
        // radius. One pixel to the right changes only x
        gradientSpanRadial(_lut, -_x * _scale, (ry - _y) * _scale, _scale, 0, rx, count, out);
    }

    void RadialGradient::calcPixel(int16_t rx, int16_t ry) {
        color8888 c;
        renderSpan(rx, ry, 1, &c);
        rc = c & 0xffffff;
        ra = (c >> 24) / (float_t)255.0;
    }

} // namespace craft

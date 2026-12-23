#include "../RadialGradient.h"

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

        // Lookup table entries per pixel of distance. With a radius of 0 every pixel
        // except the center is beyond the outer edge
        float_t dx = _x2 - _x;
        float_t dy = _y2 - _y;
        float_t radius = sqrtf(dx * dx + dy * dy);
        _scale = (radius > 0) ? ((lutSize - 1) / radius) : (float_t)1e9;
    }

    void RadialGradient::renderSpan(int16_t rx, int16_t ry, int16_t count, color8888* out) {
        float_t dx = rx - _x;
        float_t dy = ry - _y;
        float_t dy2 = dy * dy;
        const float_t limit = lutSize - 1;
        const color8888 lastColor = _lut[lutSize - 1];
        while (count-- > 0) {
            // Distance from the center, as a position in the lookup table
            float_t p = sqrtf(dx * dx + dy2) * _scale + (float_t)0.5;
            *out++ = (p >= limit) ? lastColor : _lut[(int32_t)p];
            dx += 1;
        }
    }

    void RadialGradient::calcPixel(int16_t rx, int16_t ry) {
        color8888 c;
        renderSpan(rx, ry, 1, &c);
        rc = c & 0xffffff;
        ra = (c >> 24) / (float_t)255.0;
    }

} // namespace craft

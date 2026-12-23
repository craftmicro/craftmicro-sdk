#include "../ConicalGradient.h"

namespace craft {

    /**
     * The angle of the direction dx,dy in turns (0.0 to 1.0). 0.0 is towards positive x,
     * and 0.25 is towards positive y (clockwise on a display, where y increases downwards).
     * This is an approximation of atan2 with a maximum error of about 0.0006 turns
     * (0.22 degrees), which is less than one entry of the color lookup table.
     */
    static inline float_t angleInTurns(float_t dx, float_t dy) {
        float_t ax = (dx < 0) ? -dx : dx;
        float_t ay = (dy < 0) ? -dy : dy;
        if ((ax == 0) && (ay == 0)) return 0;
        // Angle within the first eighth of a turn, from the ratio of the shorter to the longer side
        float_t a = (ax > ay) ? (ay / ax) : (ax / ay);
        float_t t = a * ((float_t)0.125 + (float_t)0.04345 * (1 - a));
        // Unfold to the full turn
        if (ay > ax) t = (float_t)0.25 - t;
        if (dx < 0) t = (float_t)0.5 - t;
        if (dy < 0) t = 1 - t;
        return t;
    }

    ConicalGradient* ConicalGradient::Create(uint8_t numStops) {
        ConicalGradient* g = MemoryPool<ConicalGradient>::Create();
        g->_setStops(numStops);
        return g;
    }

    void ConicalGradient::recycle() {
        MemoryPool<ConicalGradient>::recycle();
    }

    void ConicalGradient::beginRender(ClipRect* updateArea) {
        if (!_needsCalc) return;
        _needsCalc = false;
        _buildLut();
        _start = angleInTurns(_x2 - _x, _y2 - _y);
    }

    void ConicalGradient::renderSpan(int16_t rx, int16_t ry, int16_t count, color8888* out) {
        float_t dx = rx - _x;
        float_t dy = ry - _y;
        const float_t scale = lutSize - 1;
        while (count-- > 0) {
            // Angle from the start direction, as a part of a full turn (0.0 to 1.0)
            float_t t = angleInTurns(dx, dy) - _start;
            if (t < 0) t += 1;
            *out++ = _lut[(int32_t)(t * scale + (float_t)0.5)];
            dx += 1;
        }
    }

    void ConicalGradient::calcPixel(int16_t rx, int16_t ry) {
        color8888 c;
        renderSpan(rx, ry, 1, &c);
        rc = c & 0xffffff;
        ra = (c >> 24) / (float_t)255.0;
    }

} // namespace craft

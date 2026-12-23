#include "../LinearGradient.h"

namespace craft {

    /**
     * Convert 16.16 fixed point to a byte, limited to 0 - 255
     */
    static inline uint32_t clampByte(int32_t fixed) {
        if (fixed < 0) return 0;
        if (fixed > 0xffffff) return 255;
        return fixed >> 16;
    }

    LinearGradient* LinearGradient::Create(uint8_t numStops) {
        LinearGradient* g = MemoryPool<LinearGradient>::Create();
        g->_numStops = numStops;
        g->_stops = new GradientStop * [numStops];
        while (numStops--) g->_stops[numStops] = GradientStop::Create();
        return g;
    }

    void LinearGradient::recycle() {
        MemoryPool<LinearGradient>::recycle();
    }

    void LinearGradient::beginRender(ClipRect* updateArea) {
        // Calculate all stop values
        if (_needsCalc) {
            _needsCalc = false;

            float_t dx = _x2 - _x;
            float_t dy = _y2 - _y;

            // Reverse stops if required
            if (dx < 0) {
                swap(_x, _x2);
                swap(_y, _y2);
                dx = -dx;
                dy = -dy;

                if (!_reverse) {
                    _reverse = true;
                    reverse();
                }
            }
            else if (_reverse) {
                _reverse = false;
                reverse();
            }

            // Calculate stops
            uint8_t i = 0;
            uint8_t n = 1;
            _stops[0]->update(0);
            while (i < _numStops - 1) {
                _stops[i]->distance = _stops[n]->position - _stops[i]->position;
                _stops[i]->step = 1.0 / _stops[i]->distance;
                _stops[n]->update(0);
                _stops[i]->dr = (_stops[n]->r - _stops[i]->r);
                _stops[i]->dg = (_stops[n]->g - _stops[i]->g);
                _stops[i]->db = (_stops[n]->b - _stops[i]->b);
                _stops[i]->da = (_stops[n]->a - _stops[i]->a);
                i++; n++;
            }

            // Screen area
            _y0 = updateArea->y;

            // vertical?

            if (dx == 0.0) {
                _dx = 0;
                _dy = 1.0 / dy;
                _pos0 = -_y * _dy;
            }
            else {
                // Calculate pos at origin (pos0)
                float_t m = dy / dx;
                float_t x3 = _x + m * _y;
                float_t x4 = _x2 + m * _y2;
                float_t d = (x4 - x3);
                _pos0 = -x3 / d;

                // Calculate steps to change gradient
                _dx = 1.0 / d;
                _dy = m * _dx;
            }
        }
    }

    void LinearGradient::beginLine(int16_t ry) {
        // Calculate pos offset based on pos0 and dy
        _pos = _pos0 + (ry - _y0) * _dy;

        // Calculate the first stop on this line
        _activeStop = 0;
        while (_activeStop < _numStops) {
            if (_activeStop == _numStops - 1) break;
            if (_stops[_activeStop + 1]->position >= _pos) {
                _stops[_activeStop]->update(_pos);
                break;
            }
            _activeStop++;
        }
    }

    void LinearGradient::calcPixel(int16_t rx, int16_t ry) {
        rc = (((uint8_t)_stops[_activeStop]->r) << 16) | (((uint8_t)_stops[_activeStop]->g) << 8) | (uint8_t)_stops[_activeStop]->b;
        ra = _stops[_activeStop]->a;
        if (_activeStop < (_numStops - 1)) {
            while ((_activeStop < (_numStops - 1)) && (_pos >= _stops[_activeStop + 1]->position)) {
                _activeStop++;
            }
            _stops[_activeStop]->update(_pos);
        }
        _pos += _dx;
    }

    bool LinearGradient::isOpaque() {
        for (uint8_t i = 0; i < _numStops; i++) {
            if (_stops[i]->alpha < 1) return false;
        }
        return true;
    }

    void LinearGradient::renderSpan(int16_t rx, int16_t ry, int16_t count, color8888* out) {
        // Position along the gradient (0.0 at the start point, 1.0 at the end point) of
        // the first pixel. _pos0 is the position at the local origin.
        float_t pos = _pos0 + ry * _dy + rx * _dx;
        uint8_t last = _numStops - 1;
        uint8_t s = 0;
        while (count > 0) {
            // Find the stop that this position is in
            while ((s < last) && (pos >= _stops[s + 1]->position)) s++;
            GradientStop* stop = _stops[s];

            // Color at this position, and the number of pixels until the next stop
            float_t r = (float_t)((stop->color >> 16) & 0xff);
            float_t g = (float_t)((stop->color >> 8) & 0xff);
            float_t b = (float_t)(stop->color & 0xff);
            float_t a = stop->alpha * 255.0f;
            float_t t = 0;
            int32_t run = count;
            bool inside = (s < last) && (pos > stop->position);
            if (inside) {
                t = (pos - stop->position) * stop->step;
                r += stop->dr * t;
                g += stop->dg * t;
                b += stop->db * t;
                a += stop->da * 255.0f * t;
            }
            // The run ends at the next change: the first stop if the position is before
            // it (the first stop's color is used up to there), otherwise the next stop
            bool before = pos < stop->position;
            if ((_dx > 0) && (before || (s < last))) {
                float_t n = ((before ? stop->position : _stops[s + 1]->position) - pos) / _dx;
                if (n < run) run = (int32_t)n + 1;
            }
            if (run > count) run = count;

            // Step the color along the run in 16.16 fixed point
            int32_t fr = (int32_t)(r * 65536.0f), fg = (int32_t)(g * 65536.0f), fb = (int32_t)(b * 65536.0f), fa = (int32_t)(a * 65536.0f);
            int32_t ir = 0, ig = 0, ib = 0, ia = 0;
            if ((s < last) && (pos >= stop->position)) {
                float_t k = stop->step * _dx * 65536.0f;
                ir = (int32_t)(stop->dr * k);
                ig = (int32_t)(stop->dg * k);
                ib = (int32_t)(stop->db * k);
                ia = (int32_t)(stop->da * 255.0f * k);
            }
            if ((ir | ig | ib | ia) == 0) {
                color8888 c = ((uint32_t)(fa >> 16) << 24) | ((uint32_t)(fr >> 16) << 16) | ((uint32_t)(fg >> 16) << 8) | (uint32_t)(fb >> 16);
                for (int32_t i = 0; i < run; i++) *out++ = c;
            }
            else {
                // The last pixel of a run can step slightly past the next stop. Clamp to the valid range
                for (int32_t i = 0; i < run; i++) {
                    *out++ = ((uint32_t)clampByte(fa) << 24) | ((uint32_t)clampByte(fr) << 16) | ((uint32_t)clampByte(fg) << 8) | (uint32_t)clampByte(fb);
                    fr += ir; fg += ig; fb += ib; fa += ia;
                }
            }
            pos += run * _dx;
            count -= run;
        }
    }

    void LinearGradient::skipPixel(int16_t rx, int16_t ry) {
        _pos += _dx;
    }

} // namespace craft
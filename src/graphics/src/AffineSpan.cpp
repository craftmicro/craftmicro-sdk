#include "../AffineSpan.h"
#include <math.h>

namespace craft {

    /**
     * @brief Check that a position or step in a source picture can be kept in 16.16 fixed point
     * @param value The value, in pixels of the source
     * @return false if it is too large or not a number
     */
    static inline bool affineFits(float_t value) {
        // Written so that a value that is not a number also fails
        return (value > -(float_t)AffineSpan::LIMIT) && (value < (float_t)AffineSpan::LIMIT);
    }

    /**
     * @brief Convert a position or step in a source picture to 16.16 fixed point, rounded to the nearest value
     * @param value The value, in pixels of the source. affineFits must be true for it
     * @return The value in 16.16 fixed point
     */
    static inline int32_t affineFixed(float_t value) {
        return (int32_t)floor(value * (float_t)65536 + (float_t)0.5);
    }

    bool AffineSpan::set(const Matrix* inverse, int32_t x, int32_t y, int32_t width, int32_t height, float_t sourceX, float_t sourceY) {
        lineY = NO_LINE;
        // The centre of the top left pixel of the area, as a position in the source
        float_t cx = (float_t)x + (float_t)0.5;
        float_t cy = (float_t)y + (float_t)0.5;
        float_t u = inverse->a * cx + inverse->c * cy + inverse->tx - sourceX;
        float_t v = inverse->b * cx + inverse->d * cy + inverse->ty - sourceY;

        // The position changes linearly over the area, so it fits in fixed point
        // everywhere if it fits at the four corners
        float_t w = (float_t)(width - 1), h = (float_t)(height - 1);
        if (!affineFits(inverse->a) || !affineFits(inverse->b) || !affineFits(inverse->c) || !affineFits(inverse->d)) return false;
        if (!affineFits(u) || !affineFits(u + w * inverse->a) || !affineFits(u + h * inverse->c) || !affineFits(u + w * inverse->a + h * inverse->c)) return false;
        if (!affineFits(v) || !affineFits(v + w * inverse->b) || !affineFits(v + h * inverse->d) || !affineFits(v + w * inverse->b + h * inverse->d)) return false;

        u0 = affineFixed(u);
        v0 = affineFixed(v);
        duX = affineFixed(inverse->a);
        dvX = affineFixed(inverse->b);
        duY = affineFixed(inverse->c);
        dvY = affineFixed(inverse->d);
        return true;
    }

} // namespace craft

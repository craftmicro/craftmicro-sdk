#pragma once

#include <math.h>

namespace craft {

    /**
     * @brief Math helper functions
     *
     */
    class Math {
    public:
        /**
         * @brief Pi
         *
         */
        constexpr static const double Pi = 3.14159265358979323846;

        /**
         * @brief Pi / 180
         *
         */
        constexpr static const double Pi_180 = Math::Pi / 180.0;

        /**
         * @brief 1 / Pi
         *
         */
        constexpr static const double iPi = 1.0 / Math::Pi;

        /**
         * @brief 180 / Pi
         *
         */
        constexpr static const double _180_Pi = 180.0 / Math::Pi;

        /**
         * @brief The largest difference at which approx() takes two values as equal, unless
         * the caller gives another: 1/1024
         *
         * It is far above the error of a calculation with float values near 1 (about
         * 0.0000001), and far below a difference that shows on a display (in a
         * position, 1/1024 of a pixel).
         */
        constexpr static const float_t Tolerance = (float_t)1 / 1024;

        /**
         * @brief Check if two values are equal or nearly equal
         *
         * Use it in place of == for values that were calculated, which are rarely
         * exactly equal: the sine of 90 degrees and 1, for example.
         *
         * @param a The first value
         * @param b The second value
         * @param tolerance The values are nearly equal if they differ by less than this
         * @return true if the values differ by less than the tolerance. false if a value is not a number
         */
        static inline bool approx(float_t a, float_t b, float_t tolerance = Tolerance) {
            float_t difference = a - b;
            // Written so that a value that is not a number gives false
            return (difference > -tolerance) && (difference < tolerance);
        }

        /**
         * @brief Linear interpolation between two values
         * Note: Does not check if k is in correct range
         * @param a Start value
         * @param b End value
         * @param k Position (0.0 - 1.0)
         */
        static inline float_t lerp(float_t a, float_t b, float_t k) {
            return a + k * (b - a);
        }

        /**
         * @brief Convert angle in radians to degrees
         *
         * @param r The angle in radians
         * @return double The angle in degrees
         */
        static inline double radToDeg(double r) {
            return r * _180_Pi;
        }

        /**
         * @brief Convert angle in degrees to radians
         *
         * @param r The angle in degrees
         * @return double The angle in radians
         */
        static inline double degToRad(double r) {
            return r * Pi_180;
        }

    };

} // craft
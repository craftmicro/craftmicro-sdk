#pragma once

/**
 * 2D Vector
 **/
namespace craft {

    /**
     * @brief A 2D vector with floating point values, stored both as x and y and as angle and magnitude
     */
    class Vector2F {

    public:

        /**
         * Construct a vector with x, y, angle and magnitude all 0
         */
        Vector2F();

        /**
         * Construct a vector from x and y. The angle and magnitude are calculated.
         * @param x The X value
         * @param y The Y value
         */
        Vector2F(float_t x, float_t y);

        /**
         * Angle in radians
         */
        float_t a;

        /**
         * Magnitude
         */
        float_t m;

        /**
         * Vector X
         */
        float_t x;

        /**
         * Vector y
         */
        float_t y;

        /**
         * Set the vector by x and y. The angle and magnitude are calculated.
         * @param x The X value
         * @param y The Y value
         */
        void set(float_t x, float_t y);

        /**
         * Calculate the angle and magnitude based on x and y. Note that this
         * is done automatically after any of the methods that adust x and y, and
         * should only be called if you have manually changed x or y.
         */
        void calc();

        /**
         * Calculate the x and y based on angle and magnitude. Note that this
         * is done automatically after any of the methods that adust the angle or
         * magnitude, and should only be called if you have manually changed these.
         */
        void calcXY();

        /**
         * Add a vector to this one
         * @param v The vector to add
         */
        void add(Vector2F* v);

        /**
         * Create a new vector that is this vector plus another. This vector is not changed.
         * @param v The vector to add
         * @return A new vector (allocated with new)
         */
        Vector2F* getAdded(Vector2F* v);

        /**
         * Subtract a vector from this one
         * @param v The vector to subtract
         */
        void subtract(Vector2F* v);

        /**
         * Create a new vector that is this vector minus another. This vector is not changed.
         * @param v The vector to subtract
         * @return A new vector (allocated with new)
         */
        Vector2F* getSubtracted(Vector2F* v);

        /**
         * Normalise the vector: set the magnitude to 1 and keep the angle
         */
        void normalize();

        /**
         * Create a new vector with the same angle as this one and a magnitude of 1. This vector is not changed.
         * @return A new vector (allocated with new)
         */
        Vector2F* getNormalized();

        /**
         * Rotate the vector. The resulting angle is kept in the range 0 to 2 * pi.
         * @param a The angle to add, in radians
         */
        void rotate(float_t a);

        /**
         * Create a new vector that is this vector rotated by an angle. This vector is not changed.
         * @param a The angle to add, in radians
         * @return A new vector (allocated with new)
         */
        Vector2F* getRotated(float_t a);

    };



} // namespace craft

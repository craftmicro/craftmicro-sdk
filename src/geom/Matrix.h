#pragma once

#include "geom/Point.h"

using namespace std;

/**
 * Transformation matrix
 **/
namespace craft {

    /**
     * @brief A class that describes a transformation matrix
     *
     */
    class Matrix {
    public:
        /**
         * @brief X scale/rotate factor
         */
        float_t a = 1.0;

        /**
         * @brief Y skew/rotate factor
         */
        float_t b = 0.0;

        /**
         * @brief X skew/rotate factor
         */
        float_t c = 0.0;

        /**
         * @brief Y scale/rotate factor
         */
        float_t d = 1.0;

        /**
         * @brief X translate amount
         */
        float_t tx = 0.0;

        /**
         * @brief Y translate amount
         */
        float_t ty = 0.0;

        /**
         * @brief Construct a new identity Matrix object
         *
         */
        Matrix();

        /**
         * @brief Construct a new Matrix object with the specified transformations
         *
         * A point is scaled first, then rotated, then translated, so the scale is
         * along the axes of what is transformed, at every rotation.
         *
         * @param scaleX Scale along the X axis, before the rotation
         * @param scaleY Scale along the Y axis, before the rotation
         * @param rotation Rotation in radians
         * @param tx Translation along the X axis
         * @param ty Translation along the Y axis
         * @param ox Origin X coordinate
         * @param oy Origin Y coordinate
         */
        Matrix(float_t scaleX, float_t scaleY, float_t rotation, float_t tx, float_t ty, float_t ox = 0.0, float_t oy = 0.0);

        /**
         * @brief Destroy the Point object
         *
         */
        virtual ~Matrix() {}

        /**
         * @brief Apply the transformations to the current matrix
         *
         * As in the constructor, the scale is applied before the rotation.
         *
         * @param scaleX Scale along the X axis, before the rotation
         * @param scaleY Scale along the Y axis, before the rotation
         * @param rotation Rotation in radians
         * @param tx Translation along the X axis
         * @param ty Translation along the Y axis
         * @param ox Origin X coordinate
         * @param oy Origin Y coordinate
         */
        void apply(float_t scaleX, float_t scaleY, float_t rotation, float_t tx, float_t ty, float_t ox = 0.0, float_t oy = 0.0);

        /**
         * @brief Transform a point using the matrix
         *
         * @param p (out) The point to transform
         */
        void transform(Point* p);

        /**
         * @brief Transform an offset point using the matrix
         *
         * The origin is subtracted from the point, the point is transformed, and the
         * origin is added back.
         *
         * @param p (out) The point to transform
         * @param originX X coordinate of the origin
         * @param originY Y coordinate of the origin
         */
        void transform(Point* p, float_t originX, float_t originY);

        /**
         * @brief Transform a point using the matrix
         *
         * @param from The point to transform
         * @param to (out) The transformed point
         */
        void transform(Point* from, Point* to);

        /**
         * @brief Transform a point using the matrix and return a Point with the new values
         *
         * @param x The X coordinate
         * @param y The Y coordinate
         * @return Point* A new Point (allocated with new) with the transformed coordinates
         */
        Point* transform(float_t x, float_t y);

        /**
         * @brief Transform a point using the inverse matrix
         *
         * @param p (out) The point to transform
         */
        void inverseTransform(Point* p);

        /**
         * @brief Transform an offset point using the inverse matrix
         *
         * The matrix is translated by (ox, oy), the point is transformed by the inverse
         * of that matrix, and the matrix is translated back by (-ox, -oy).
         *
         * @param p (out) The point to transform
         * @param ox X offset added to the matrix translation during the transform
         * @param oy Y offset added to the matrix translation during the transform
         */
        void inverseTransform(Point* p, float_t ox, float_t oy);

        /**
         * @brief Transform a point using the inverse matrix
         *
         * @param from The point to transform
         * @param to (out) The transformed point
         */
        void inverseTransform(Point* from, Point* to);

        /**
         * @brief Transform the point using the inverse matrix and return a Point with the new values
         *
         * @param x The X coordinate
         * @param y The Y coordinate
         * @return Point* A new Point (allocated with new) with the transformed coordinates
         */
        Point* inverseTransform(float_t x, float_t y);

        /**
         * @brief Set the matrix to the identity matrix
         *
         */
        void identity();

        /**
         * @brief Concatenate a matrix to this one (combine)
         *
         * @param m The matrix to concatenate
         */
        void concat(Matrix* m);

        /**
         * @brief Invert the matrix
         *
         * The inverse of a matrix that transforms a point of an object to a point of
         * the display transforms a point of the display to a point of the object.
         *
         * @return false if the matrix has no inverse (its determinant is 0, as with a
         *         scale of 0, or is not a number). The matrix is then not changed
         */
        bool invert();

        /**
         * @brief Make the values exact if the matrix turns by a multiple of 90 degrees
         *
         * The matrix must be a rotation by 0, 90, 180 or 270 degrees with a scale of 1
         * or -1 in each direction (8 orientations), with each of a, b, c and d within
         * Math::Tolerance of 0, 1 or -1. Those four values are then set to exactly 0,
         * 1 or -1, and a translation (tx, ty) that is within Math::Tolerance of a
         * whole number is set to that number.
         *
         * The sine and cosine of a multiple of 90 degrees are not exactly 0, 1 or -1
         * in floating point, so a position that such a matrix transforms can be
         * slightly below a whole number (4.999999 for 5). An object that draws whole
         * pixels by the matrix calls this first.
         *
         * @return true if the matrix is one of the 8 orientations. false if not; the matrix is then not changed
         */
        bool snapToRightAngles();

        /**
         * @brief Rotate the matrix
         *
         * @param angle The angle in radians
         */
        void rotate(float_t angle);

        /**
         * @brief Rotate the matrix about a point
         *
         * @param angle The angle in radians
         * @param ox The rotation point X coordinate
         * @param oy The rotation point Y coordinate
         */
        void rotate(float_t angle, float_t ox, float_t oy);

        /**
         * @brief Scale the matrix
         *
         * @param sx
         * @param sy
         */
        void scale(float_t sx, float_t sy);

        /**
         * @brief Translatet the matrix
         *
         * @param dx The distance along the X axis
         * @param dy The distance along the Y axis
         */
        void translate(float_t dx, float_t dy);

        /**
         * @brief Copy the details from the supplied matrix to this one
         *
         * @param from The matrix to copy from
         */
        void copy(Matrix* from);

        /**
         * @brief Return a clone of this matrix
         *
         * @return Matrix* The new matrix that clones this one
         */
        Matrix* clone();

    };

} // namespace craft

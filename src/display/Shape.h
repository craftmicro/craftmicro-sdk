#pragma once

#include "display/DisplayObject.h"
#include "data/ShapeData.h"
#include "graphics/Rasteriser.h"

namespace craft {

    /**
     * @brief A display object that draws a vector drawing (a ShapeData)
     *
     * The drawing is made by extras/scripts/vector/svg_to_h.py from an SVG file. It is
     * drawn with anti-aliased edges and can be moved, scaled, rotated and mirrored
     * (a negative scale): the position, scale and rotation of the display object are
     * applied to the points of the drawing, and the edges are drawn from the points,
     * so the drawing is sharp at every size.
     *
     * The position of the object is where the origin of the drawing is placed (the
     * importer's option o-topleft or o-centre). The drawing is scaled and rotated
     * about that point. originX, originY and origin choose another point.
     *
     * Limits: every point of the drawing must be less than 2048 pixels from the
     * position of the object after the scale and rotation, or the object is not drawn
     * (see isValid). A change of scale or rotation, or a move by a part of a pixel,
     * calculates every point again; a move by whole pixels does not.
     *
     * Memory is allocated when the drawing is set and freed when the object is
     * recycled: see Rasteriser.
     */
    class Shape : public DisplayObject, public MemoryPool<Shape> {

    public:

        /**
         * Create a new object or take one from the pool
         * @return The new or recycled object
         */
        static Shape* Create();

        /**
         * Create a new object or take one from the pool, and set the drawing
         * @param data The drawing. It is not copied and must stay valid
         * @return The new or recycled object
         */
        static Shape* Create(const ShapeData* data);

        /**
         * @brief Set the drawing
         *
         * Sets the width and height of the object to the size of the drawing in pixels,
         * before the scale.
         * @param data The drawing, or nullptr for none. It is not copied and must stay valid
         * @return false if there was not enough memory, or the drawing cannot be drawn. The object then draws nothing
         */
        bool set(const ShapeData* data);

        /**
         * @return The drawing, or nullptr
         */
        const ShapeData* data();

        /**
         * @brief Whether the drawing can be drawn where the object is
         *
         * The value is from the last render of the stage, or from set if the object has
         * not been rendered since.
         * @return false if there is no drawing, there was not enough memory, or a point of the drawing is too far from the position of the object
         */
        bool isValid();

        /**
         * @brief Set the point of the drawing that is placed at the position of the object
         *
         * The drawing is scaled and rotated about this point. It is calculated from the
         * bounds of the points of the drawing.
         * @param position The position of the origin
         * @param roundToInt If true, the origin is rounded down to whole pixels
         */
        void origin(OriginType position, bool roundToInt = false) override;

        /**
         * @brief Set the global transform of the display object, and its bounds on the stage
         * @param t The parent transformation matrix
         */
        void transform(Matrix* t) override;

        /**
         * Prepare to render the next line
         * @param ry The y position in local coordinates
         */
        void beginLine(int16_t ry) override;

        /**
         * @brief Calculate a run of pixels on the current line
         * @param rx    The X position of the first pixel in local coordinates
         * @param ry    The Y position in local coordinates
         * @param count The number of pixels
         * @param out   (out) The pixels
         */
        void renderSpan(int16_t rx, int16_t ry, int16_t count, color8888* out) override;

        /**
         * @brief Calculate one pixel of the current line. The stage uses renderSpan
         * @param rx The x position in local coordinates
         * @param ry The y position in local coordinates
         */
        void calcPixel(int16_t rx, int16_t ry) override;

    protected:

        /**
         * @brief Draws the drawing. It holds the points after the transform
         */
        Rasteriser _rasteriser;

        /**
         * @brief The matrix that the rasteriser has now: the global transform without
         * the whole pixels of its translation
         */
        Matrix _matrix;

        /**
         * @brief false until the rasteriser has been given a matrix for the current drawing
         */
        bool _hasMatrix = false;

        /**
         * @brief Added to a local x coordinate to give the x coordinate of the rasteriser
         */
        int16_t _dx = 0;

        /**
         * @brief Added to a local y coordinate to give the y coordinate of the rasteriser
         */
        int16_t _dy = 0;

    };

} // namespace craft

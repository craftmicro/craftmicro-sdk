#pragma once

#include "display/DisplayObject.h"
#include "data/ShapeData.h"
#include "graphics/Rasteriser.h"

namespace craft {

    /**
     * @brief When a Shape is drawn with antialiasing (Shape::antialias)
     */
    enum class Antialias : uint8_t {
        /// Never. Every pixel has the color that the drawing has at the centre of the pixel
        none,
        /// Not in a render in which the drawing moved. It is drawn once more, with antialiasing, in the first render in which it did not move
        atRest,
        /// In every render
        always,
    };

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
         * @brief Set when the drawing is drawn with antialiasing
         *
         * Without antialiasing a render takes less time, and every edge has steps of
         * one pixel. With Antialias::atRest the drawing is drawn without antialiasing in
         * a render in which it moved, and once more with antialiasing in the first
         * render in which it did not move.
         * @param mode When to draw with antialiasing. Antialias::always by default
         */
        void antialias(Antialias mode);

        /**
         * @brief When the drawing is drawn with antialiasing
         * @return The setting
         */
        Antialias antialias() { return _antialias; }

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
         * @brief The areas of the stage that hold every pixel of the drawing
         *
         * The lines of the drawing are divided into at most 8 bands, and each band is
         * as wide as the drawing is on the lines of the band. For a drawing that is
         * turned, or that is not a rectangle, the bands hold fewer pixels than the
         * bounds, so the stage redraws and sends fewer pixels when the object changes.
         * An object with a filter gives no areas, because a filter can change a pixel
         * that the drawing leaves empty.
         * @param areas    (out) The areas, in the coordinates of the stage
         * @param capacity The number of areas that there is room for
         * @param clean    true for the areas that were given at the last call with clean false
         * @return The number of areas. 0 means all of the bounds
         */
        uint8_t drawnAreas(ClipRect* areas, uint8_t capacity, bool clean) override;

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
         * @brief When the drawing is drawn with antialiasing
         */
        Antialias _antialias = Antialias::always;

        /**
         * @brief The whole pixels of the position at the last call of transform
         */
        int32_t _pixelX = 0;

        /**
         * @brief The whole pixels of the position at the last call of transform
         */
        int32_t _pixelY = 0;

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

        /**
         * @brief The most bands that drawnAreas divides the drawing into
         */
        static const uint8_t MAX_BANDS = 8;

        /**
         * @brief drawnAreas gives bands only if the bounds have at least this many pixels
         * for each edge of the drawing
         */
        static const uint8_t BAND_PIXELS_PER_EDGE = 8;

        /**
         * @brief drawnAreas gives bands only if the bounds have at least this many pixels
         */
        static const int16_t BAND_MIN_PIXELS = 2048;

        /**
         * @brief The number of bands that drawnAreas gave last for the current place of
         * the drawing. 0 if it gave the whole bounds
         */
        uint8_t _bandCount = 0;

        /**
         * @brief Each of those bands has 1 << _bandShift lines. A band starts on a line of
         * the stage that is a multiple of that number, so that the bands of two renders
         * cover the same lines and the stage can merge them
         */
        uint8_t _bandShift = 0;

        /**
         * @brief The first line of the first band, in the coordinates of the stage
         */
        int16_t _bandTop = 0;

        /**
         * @brief The first line of the bounds that the bands were made for. The first band is cut off above it
         */
        int16_t _bandY = 0;

        /**
         * @brief The last line of those bounds. The last band is cut off below it
         */
        int16_t _bandY2 = 0;

        /**
         * @brief The first column of each band, in the coordinates of the stage
         */
        int16_t _bandLeft[MAX_BANDS];

        /**
         * @brief The last column of each band. Less than the first column if the band is empty
         */
        int16_t _bandRight[MAX_BANDS];

    };

} // namespace craft

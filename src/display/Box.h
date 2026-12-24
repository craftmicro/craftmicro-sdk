#pragma once

#include "display/DisplayObject.h"
#include "display/Gradient.h"
#include "display/LinearGradient.h"
#include "display/Borders.h"

namespace craft {

    /**
     * @brief A display object that draws a rectangle filled with a color or a gradient.
     */
    class Box : public DisplayObject, public MemoryPool<Box> {
    public:

        /**
         * Create a new object or take one from the pool
         * @return The new or recycled object
         */
        static Box* Create();

        /**
         * Create a new object or take one from the pool, and set its position and size
         * @param x The x coordinate
         * @param y The y coordinate
         * @param w The width
         * @param h The height
         * @return The new or recycled object
         */
        static Box* Create(int16_t x, int16_t y, int16_t w, int16_t h);

        /**
         * Create a new object or take one from the pool, and set its position and size
         * @param rect The position and size are copied from this rectangle
         * @return The new or recycled object
         */
        static Box* Create(ClipRect* rect);

        /**
         * @brief Construct a new Box object
         */
        Box();

        /**
         * @brief Destroy the Box object
         */
        ~Box();

        /**
         * Reset the object back to default settings
         */
        void reset();

        /**
         * @brief Set the position and size of the box
         *
         * @param x The x coordinate
         * @param y The y coordinate
         * @param w The width
         * @param h The height
         */
        void set(int16_t x, int16_t y, int16_t w, int16_t h);

        /**
         * Color. Note that if a gradient is set, it will be used instead
         */
        color888 color;

        /**
         * Gradient. If set, will be used instead of color
         */
        Gradient* gradient = nullptr;

        /**
         * @brief Borders of the box
         */
        Borders* borders = nullptr;

        /**
         * @brief Begin the render sweep for the current frame
         * @param updateArea The area of the display being updated
         */
        void beginRender(ClipRect* updateArea) override;

        /**
         * prepare to render the next line
         * @param ry The y position in local coordinates
         */
        void beginLine(int16_t ry) override;

        /**
         * Read a pixel
         * @param rx The x position in local coordinates
         * @param ry The y position in local coordinates
         */
        void calcPixel(int16_t rx, int16_t ry) override;

        /**
         * Calculate a run of pixels on the current line
         * @param rx    The X position of the first pixel in local coordinates
         * @param ry    The Y position in local coordinates
         * @param count The number of pixels
         * @param out   (out) The ARGB pixels
         */
        void renderSpan(int16_t rx, int16_t ry, int16_t count, color8888* out) override;

        /**
         * True if the box has no transparent pixels
         */
        bool isOpaque() override;

        /**
         * Skip a pixel
         * @param rx The x position in local coordinates
         * @param ry The y position in local coordinates
         */
        void skipPixel(int16_t rx, int16_t ry) override;

    };

} // namespace craft

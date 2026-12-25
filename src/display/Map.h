#pragma once

#include "data/TileMap.h"
#include "display/DisplayObject.h"

namespace craft {

    /**
     * @brief A display object that draws a TileMap (a tiled level). This class is incomplete: it has no implementation.
     *
     * A TileMap is the data of the level. A Map is the object on the stage that draws the
     * part of one TileMap that is inside its viewport.
     */
    class Map extends DisplayObject {
    public:
        /**
         * @brief The tile map that is drawn
         */
        const TileMap* tileMap;

        /**
         * @brief Construct a new Map object
         * @param tileMap The tile map to draw
         */
        Map(const TileMap* tileMap);

        /**
         * @brief Destroy the Map object
         */
        ~Map();

        /**
         * @brief Set the viewport
         * @param viewport The viewport
         */
        void setViewport(Rect* viewport);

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
         * Read a pixel from the sprite and advance position
         * @param rx The x position in local coordinates
         * @param ry The y position in local coordinates
         */
        void calcPixel(int16_t rx, int16_t ry) override;

        /**
         * @brief Advance position without calculating pixel
         * @param rx The x position in local coordinates
         * @param ry The y position in local coordinates
         */
        void skipPixel(int16_t rx, int16_t ry) override;

        /**
         * @brief End the render sweep for the current frame
         * @see beginRender
         */
        void endRender() override;

    }


}
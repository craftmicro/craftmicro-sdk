#pragma once

#include "data/Map.h"
#include "display/DisplayObject.h"

namespace craft {

    /**
     * @brief A display object for a tiled level stored in a Map. This class is incomplete: it has no implementation.
     */
    class World extends DisplayObject {
    public:
        /**
         * @brief The map
         */
        const Map* map;

        /**
         * @brief Construct a new World object
         * @param map The map
         */
        World(const Map* map);

        /**
         * @brief Destroy the World object
         */
        ~World();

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
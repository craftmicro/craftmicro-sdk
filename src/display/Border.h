#pragma once

#include "graphics/Color8888.h"

namespace craft {

    /**
     * @brief The size, color and alpha of the border on one edge of a box.
     */
    class Border {

    public:

        /**
         * Constructor
         */
        Border();

        /**
         * @brief Construct a border with a size, color and alpha
         *
         * @param size The border size. A negative size is changed to 0
         * @param color The border color
         * @param alpha The alpha. It is limited to the range 0.0 to 1.0
         */
        Border(float_t size, color888 color, float_t alpha);

        /**
         * @brief Set size, color and alpha in one go
         *
         * @param size The border size
         * @param color The border color
         * @param alpha The alpha
         */
        void set(float_t size, color888 color, float_t alpha);

        /**
         * Border size
         */
        float_t size = 0;

        /**
         * Border color
         */
        color888 color = 0;

        /**
         * Alpha
         */
        float_t alpha = 1.0;

    };



} // namespace craft

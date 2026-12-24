#pragma once

#include "display/Border.h"

namespace craft {

    /**
     * @brief The four borders of a box: top, bottom, left and right.
     */
    class Borders {
    public:

        /**
         * Constructor. Creates the four borders with size 0
         */
        Borders();

        /**
         * @brief Construct four borders that all have the same size, color and alpha
         *
         * @param size The border size
         * @param color The border color
         * @param alpha The alpha
         */
        Borders(float_t size, color888 color, float_t alpha);

        /**
         * Destructor. Deletes the four borders
         */
        ~Borders();

        /**
         * The border on the top edge
         */
        Border* top;

        /**
         * The border on the bottom edge
         */
        Border* bottom;

        /**
         * The border on the left edge
         */
        Border* left;

        /**
         * The border on the right edge
         */
        Border* right;

        /**
         * Inset flag. Default false. No SDK code reads this value
         */
        bool inset = false;

    };

} // namespace craft

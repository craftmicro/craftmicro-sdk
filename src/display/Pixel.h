#pragma once

#include "Common.h"
#include "graphics/Color.h"
#include "utils/LinkedList.h"
#include "utils/MemoryPool.h"

namespace craft {

    /**
     * @brief A list of colors with alpha values for one pixel, which can be blended into one color.
     * Colors are added with `push` and blended with `flatten`.
     */
    class PixelStack {
    public:
        /**
         * @brief The number of entries in the stack
         */
        uint16_t length = 0;
        /**
         * @brief The number of entries that the arrays `c` and `a` can hold
         */
        uint16_t capacity = 0;
        /**
         * @brief The color of each entry
         */
        color888* c;
        /**
         * @brief The alpha of each entry (0.0 - 1.0)
         */
        float_t* a;
        /**
         * @brief True if an entry with an alpha of 1.0 has been pushed since the last flatten
         */
        bool solid = false;

        /**
         * @brief Construct a new PixelStack object with a capacity of 16 entries
         */
        PixelStack();

        /**
         * @brief Destroy the PixelStack object
         */
        ~PixelStack();

        /**
         * @brief Add an entry to the end of the stack.
         * The capacity increases by 16 entries when the stack is full.
         * @param color The color
         * @param alpha The alpha (0.0 - 1.0)
         * @return bool The value of `solid`: true if an entry with an alpha of 1.0 has been pushed
         */
        bool push(color888 color, float_t alpha);

        /**
         * @brief Blend all entries into one color and empty the stack.
         * If `solid` is true, the last entry replaces the base color. The other entries
         * are then blended onto the result one at a time, from the last pushed to the
         * first pushed, each with its alpha.
         * @param base The color to blend onto
         * @return color888 The blended color
         */
        color888 flatten(color888 base);
    };

} // namespace craft

#pragma once

#include "Common.h"

namespace craft {

    /**
     * @brief How a picture is read when it is drawn with a scale or a rotation
     *
     * A pixel of the display is then not exactly one pixel of the picture.
     */
    enum class Sampling : uint8_t {
        nearest,    ///< Each pixel of the display takes the color of the one pixel of the picture that its centre is in. Fastest, with hard pixel edges
        bilinear,   ///< Each pixel of the display blends the 4 pixels of the picture that are nearest to its centre. Slower, with smooth edges
    };

} // namespace craft

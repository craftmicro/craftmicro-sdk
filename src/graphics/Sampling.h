#pragma once

#include "Common.h"

namespace craft {

    /**
     * @brief How a picture is read when it is drawn with a scale or a rotation
     *
     * A pixel of the display is then not exactly one pixel of the picture.
     */
    enum class Sampling : uint8_t {
        nearest,        ///< Each pixel of the display takes the color of the one pixel of the picture that its centre is in. Fastest, with hard pixel edges
        bilinear,       ///< Each pixel of the display blends the 4 pixels of the picture that are nearest to its centre, with 4 steps from one pixel of the picture to the next. Slower than nearest, with smooth edges
        bilinearFine,   ///< As bilinear, with 256 steps from one pixel of the picture to the next. Slower than bilinear. The difference shows in a picture with soft gradients that is enlarged many times, where bilinear has bands
    };

} // namespace craft

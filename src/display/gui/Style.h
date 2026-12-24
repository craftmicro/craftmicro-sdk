#pragma once

#include "Common.h"

namespace craft {

    /**
     * @brief Colors for a text element
     */
    class TextStyle {
        color888 color = 0xecf0f1;
        color888 inactiveColor = 0x95a5a6;
    };

    /**
     * @brief Colors for a panel element
     */
    class PanelStyle {
        color888 backgroundColor = 0x1c1d1e;
        color888 borderColor = 0x121314;
        color888 highlightColor = 0x202122;
    };

    /**
     * @brief The colors, fonts and icon images that GUI widgets use
     */
    class Style {
    public:
        /**
         * Screen color
         */
        color888 screenColor = 0x151617;

        /**
         * Panel background colors (two values). Window uses the first value for its background
         */
        color888 panelBackgroundColor[2] = {0x1c1d1e, 0x222324};
        /**
         * Panel border colors (two values)
         */
        color888 panelBorderColor[2] = {0x121314, 0x18191a};
        /**
         * Panel highlight colors (two values)
         */
        color888 panelHighlightColor[2] = {0x202122, 0x262728};

        /**
         * Font for text
         */
        packedbdf_t* font = nullptr;
        /**
         * Font for labels. Widget uses it for its title
         */
        packedbdf_t* labelFont = nullptr;

        /**
         * Text color
         */
        color888 textColor = 0xecf0f1;
        /**
         * Text color for inactive text
         */
        color888 textInactiveColor = 0x95a5a6;

        /**
         * Label color
         */
        color888 labelColor = 0x7f8c8d;
        /**
         * Label color for inactive labels
         */
        color888 labelInactiveColor = 0x454646;

        /**
         * Pixmap with the images of the controls
         */
        const PixmapData* controls = nullptr;
        /**
         * Pixmap with the icons, one icon per tile. Widget uses it for its icon
         */
        const PixmapData* icons = nullptr;

        /**
         * Icon color
         */
        color888 iconColor = 0xecf0f1;
        /**
         * Text color of a badge
         */
        color888 badgeTextColor = 0xecf0f1;
        /**
         * Background color of a badge
         */
        color888 badgeColor = 0xe94b35;
    };

} // namespace craft

#pragma once

#include "display/DisplayList.h"
#include "display/Display.h"
// Display object types
#include "display/DisplayObject.h"
#include "display/Sprite.h"
#include "display/Text.h"
#include "display/Shape.h"
#include "display/Box.h"
// Gradients
#include "display/LinearGradient.h"
#include "display/RadialGradient.h"
#include "display/EllipticalGradient.h"
#include "display/ConicalGradient.h"
// Filters
#include "display/filters/TintFilter.h"
#include "display/filters/ColorMaskFilter.h"
#include "display/filters/FuzzyColorMaskFilter.h"
#include "display/filters/HSVFilter.h"
#include "display/filters/ShadeFilter.h"
#include "display/filters/BumpFilter.h"

namespace craft {

    /**
     * @brief The root display object. It holds the tree of display objects and renders the changed areas to the display.
     */
    class Stage : public DisplayObject {
    public:
        /**
         * Construct a new Stage object
         */
        Stage();

        /**
         * Destroy the Stage objectD
         */
        ~Stage();

        /**
         * Create a new object or take one from the pool
         * @return The new or recycled object
         */
        static Stage* Create();

        /**
         * Update all objects on the stage. This will advance animations, messages etc but
         * will not update the objects to the display.
         * @param	dt 			Time since last update in seconds
         * @param   isRenderUpdate      True if this update is during the render phase, false otherwise
         */
        void update(float_t dt, boolean isRenderUpdate = false) override;

        /**
         * Render the objects to the display
         */
        void render(Display* display);

        /**
         * Set the background color
         * @param bgColor The background color
         */
        void backgroundColor(color888 bgColor);

        /**
         * Get the background color
         * @return color The background color
         */
        color888 backgroundColor();

        /**
         * @brief Enable visual debugging of update area
         */
        bool debug = false;

        /**
         * @brief Color for visual debugging
         */
        color888 debugColor = Color8888::IndianRed;

    protected:
        /**
         * Stage color
         */
        color888 _backgroundColor = 0;

        /**
         * The areas of the display that are dirty. They can overlap.
         */
        ClipRect _dirtyAreas[CRAFTMICRO_DIRTY_AREAS];

        /**
         * The number of entries of _dirtyAreas that are in use
         */
        uint8_t _dirtyCount = 0;

        /**
         * The area of the display, in stage pixels, during a render
         */
        ClipRect _displayRect;

        /**
         * @brief Add an area to the dirty areas. Merges it with areas that are close to it
         * @param area The area in stage pixels. Can extend past the display
         */
        void _addDirty(ClipRect* area);

        /**
         * @brief Add the areas that an object draws on to the dirty areas
         *
         * Adds the areas that the object gives (DisplayObject::drawnAreas). If it gives
         * none, adds its bounds.
         * @param object The object
         * @param clean  true for where the object was drawn last, false for where it is now
         */
        void _addDirtyAreas(DisplayObject* object, bool clean);

        /**
         * Increments as the display list is traversed. Used to calculate
         * relative depth of all children
         */
        uint32_t _displayListDepth;

        /**
         * Ordered list of all visible display objects in the order that they
         * are added to the render list.
         */
        DisplayList* _displayList;

        /**
         * The display objects on the current line, ordered from the bottom to the top
         */
        DisplayObject** _active = nullptr;

        /**
         * The number of objects in _active
         */
        uint16_t _activeCount = 0;

        /**
         * The number of objects that the memory allocated for _active can hold
         */
        uint16_t _activeCapacity = 0;

        /**
         * Line buffer: the colors of the line being composited. The line buffers are each
         * the width of the stage. They are allocated when first needed.
         */
        color8888* _line = nullptr;

        /**
         * Line buffer: the pixels of one object on the line
         */
        color8888* _span = nullptr;

        /**
         * Line buffer: the pixels of one mask on the line
         */
        color8888* _maskSpan = nullptr;

        /**
         * Line buffer: the combined alpha of all masks of one object on the line
         */
        uint8_t* _maskAlpha = nullptr;

        /**
         * The number of pixels that each allocated line buffer can hold
         */
        uint16_t _lineCapacity = 0;

        /**
         * @brief Render one rectangular area of the stage to the display
         * @param display The display
         * @param area    The area, in stage pixels
         */
        void _renderArea(Display* display, ClipRect* area);

        /**
         * @brief Check whether every pixel of an object is drawn fully opaque
         * @param object The object
         * @return true if the object is opaque and has no alpha, filters or masks
         */
        bool _isSolid(DisplayObject* object);

        /**
         * @brief Apply the masks of an object to a run of its pixels
         * @param object The object that has masks
         * @param x      The global x coordinate of the first pixel
         * @param y      The global y coordinate
         * @param count  The number of pixels
         * @param px     (in/out) The pixels of the object
         */
        void _applyMasks(DisplayObject* object, int16_t x, int16_t y, int16_t count, color8888* px);

        /**
         * @brief Traverse through display objects and insert into display list
         *
         * @param display 		The display (for accessing display size)
         * @param child 		The display object to process
         * @param forceDirty	True to force the child to be redrawn
         * @param t				The global transform of the parent of the child
         * @param isMask		True to force the child to be processed as a mask
         * @param hidden		True if a parent is not visible. The child is not drawn
         */
        void _traverse(Display* display, DisplayObject* child, bool forceDirty, Matrix* t, bool isMask, bool hidden = false);

        /**
         * Clear a DisplayList
         * @param list The list to recycle
         */
        void _recycleList(DisplayList* list);

        /**
         * @brief Helper to begin rendering an object
         * @param object The display object
         */
        void _beginRender(DisplayObject* object);

        /**
         * @brief Helper to begin rendering a line on an object
         * @param object The display object
         * @param y		 The y-coordinate of the line in global space
         */
        void _beginLine(DisplayObject* object, uint16_t y);

        /**
         * @brief Helper to end rendering an object
         * @param object The display object
         */
        void _endRender(DisplayObject* object);

    };

} // namespace craft

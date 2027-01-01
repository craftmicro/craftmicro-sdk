#pragma once

#include "utils/MemoryPool.h"
#include "geom/ClipRect.h"
#include "geom/Matrix.h"
#include "geom/Rect.h"
#include "display/filters/Filter.h"
#include "display/IDrawable.h"
#include "core/Messenger.h"
#include "core/Tween.h"
#include "graphics/Color8888.h"

namespace craft {

    /**
     * @brief Origin position type
     */
    enum class OriginType {
        leftTop,
        centerTop,
        rightTop,
        leftCenter,
        center,
        rightCenter,
        leftBottom,
        centerBottom,
        rightBottom,
    };

    /**
     * @brief Type of masking
     */
    enum class MaskType {
        none,
        mask,
        inverse,
    };

    /**
     * @brief The base class for all display objects. A display object has a position, a size and child objects, and is drawn by the Stage.
     */
    class DisplayObject : public Listener, public IDrawable {
        friend class Stage;
    public:
        /**
         * Constructor
         */
        DisplayObject();

        /**
         * Destructor
         */
        virtual ~DisplayObject();

        /**
         * @brief type (for RTTI)
         */
        int type = 0;

        /**
         * Reset back to default settings
         */
        virtual void reset();

        /**
         * ID of the object. Implementation specific.
         */
        uint32_t id = 0;

        /**
         * Listener for events
         */
        Messenger* messenger = nullptr;

        /**
         * Tween object for animations
         */
        Tween* tweens = nullptr;

        /**
         * @brief Rect describing the bounds in global space (relative to stage)
         * This is calculated automatically from the origin and the local bounds during the rendering
         * sweep.
         */
        ClipRect* globalBounds = nullptr;

        /**
         * @brief Rect describing the part of this object being rendered in the current cycle, in local space
         * This is calculated when beginRender is called
         */
        ClipRect* renderBounds = nullptr;

        /**
         * @brief Rect describing the last dirty area in global space (relative to stage)
         */
        ClipRect* cleanBounds = nullptr;

        /**
         * @brief Set the alpha of the entire object
         *
         * The object is redrawn on the next render if the value changed.
         * @param value The alpha, from 0.0 (not drawn) to 1.0 (fully visible). Other values are limited to this range
         */
        virtual void alpha(float_t value);

        /**
         * @return float_t The alpha of the entire object (0.0 to 1.0)
         */
        virtual float_t alpha();

        /**
         * Display depth
         */
        uint32_t depth = 0;

        /**
         * @brief Use this object as a mask of its parent
         *
         * A mask is not drawn itself. With MaskType::mask, only the part of the parent
         * that is under the mask is drawn. With MaskType::inverse, only the part of the
         * parent that is not under the mask is drawn. The mask affects what the parent
         * draws itself, not the other children of the parent. The stage draws nothing
         * itself, so a mask that is a child of the stage has no effect.
         *
         * The object and its parent are redrawn on the next render if the value changed.
         * @param value The type of mask, or MaskType::none to draw the object normally
         */
        virtual void mask(MaskType value);

        /**
         * @return MaskType The type of mask that this object is (MaskType::none if it is not a mask)
         */
        virtual MaskType mask();

        /**
         * Set the Visibility of the object
         * @param v 	The visibility
         */
        void visible(bool v);

        /**
         * Get the visibility of an object
         * @return bool The visibility
         */
        bool visible();

        /**
         * @brief Return parent
         * @return DisplayObject* The parent display object, or null
         */
        DisplayObject* parent();

        /**
         * Return true if there is a parent
         */
        bool hasParent();

        /**
         * @brief Add a display object to the top of the list of children
         *
         * The child is drawn in front of the other children. Only the area of the child
         * is redrawn.
         *
         * @param child The object to add. It must not have a parent
         * @param redraw If false, the area of the child is not redrawn. Pass false only if adding the child changes no pixel
         */
        void addChild(DisplayObject* child, bool redraw = true);

        /**
         * @brief Add a display object before another child, so that it is drawn behind it
         *
         * @param child The object to add. It must not have a parent
         * @param sibling The child to add it before. If it is not a child of this object, the object is added to the top of the list
         * @param redraw If false, the area of the child is not redrawn. Pass false only if adding the child changes no pixel
         */
        void addChildBefore(DisplayObject* child, DisplayObject* sibling, bool redraw = true);

        /**
         * @brief Move a child to another place in the list of children
         *
         * @param child The child to move
         * @param sibling The child to move it before. If it is not a child of this object, the child is moved to the top of the list
         * @param redraw If false, the area of the child is not redrawn. Pass false only if every pixel that the new order changes is redrawn for another reason
         */
        void moveChildBefore(DisplayObject* child, DisplayObject* sibling, bool redraw = true);

        /**
         * @brief Remove a child from the list. It is not deleted
         *
         * The areas where the child and its children were drawn are redrawn. The other
         * children are not redrawn outside those areas.
         *
         * @param child The object to remove
         * @param redraw If false, nothing is redrawn. Pass false only if removing the child changes no pixel
         */
        void removeChild(DisplayObject* child, bool redraw = true);

        /**
         * Remove a child from the list by ID
         * @param 	id 		The ID of the object
         */
        void removeChild(uint32_t id);

        /**
         * Remove all children from the list
         * @param 	free		If true, will delete the objects from memory.
         */
        void removeAllChildren(bool free = true);

        /**
         * Return the first child
         */
        DisplayObject* firstChild();

        /**
         * Return the last child
         */
        DisplayObject* lastChild();

        /**
         * Return a child from the list by ID
         * @param 	id 		The ID of the object
         */
        DisplayObject* getChild(uint32_t id);

        /**
         * Return the number of children
         */
        uint32_t numChildren();

        /**
         * Return true if there are children
         */
        bool hasChildren();

        /**
         * Get next sibling in the list
         */
        DisplayObject* next(void);

        /**
         * Get previous sibling in the list
         */
        DisplayObject* prev(void);

        /**
         * @brief Set the origin x coordinate within the object
         * @param value The origin x coordinate
         */
        virtual void originX(float_t value);

        /**
         * @return float_t The origin x coordinate
         */
        virtual float_t originX();

        /**
         * @brief Set the origin y coordinate within the object
         * @param value The origin y coordinate
         */
        virtual void originY(float_t value);

        /**
         * @return float_t The origin y coordinate
         */
        virtual float_t originY();

        /**
         * @brief Set the origin within the object to predefined position
         * @param position The position of the origin
         * @param roundToInt If true, will round the x and y cooridnates using floor
         */
        virtual void origin(OriginType position, bool roundToInt = false);

        /**
         * @brief Set the x coordinate
         * @param value The x coordinate
         */
        virtual void x(float_t value);

        /**
         * @return float_t The x coordinate
         */
        virtual float_t x();

        /**
         * @brief Set the y coordinate
         * @param value The y coordinate
         */
        virtual void y(float_t value);

        /**
         * @return float_t The y coordinate
         */
        virtual float_t y();

        /**
         * @brief Set the x and y coordinates
         * @param x The x coordinate
         * @param y The y coordinate
         */
        virtual void position(float_t x, float_t y);

        /**
         * @brief Set the width
         * @param value The new width
         */
        virtual void width(float_t value);

        /**
         * @return float_t The width
         */
        virtual float_t width();

        /**
         * @brief Set the height
         * @param value The new height
         */
        virtual void height(float_t value);

        /**
         * @return float_t The height
         */
        virtual float_t height();

        /**
         * @brief Set the scale
         * @param s The new scale
         */
        virtual void scale(float_t s);

        /**
         * @brief Set the scale
         *
         * The scale is along the axes of the object itself, so it is applied before
         * the rotation: sx changes the width of the object and sy its height at
         * every rotation. A negative value flips the object in that direction.
         *
         * @param sx The new scale in the x direction of the object
         * @param sy The new scale in the y direction of the object
         */
        virtual void scale(float_t sx, float_t sy);

        /**
         * @return float_t The scale in the x direction
         */
        virtual float_t scaleX();

        /**
         * @return float_t The scale in the y direction
         */
        virtual float_t scaleY();

        /**
         * @brief Set the rotation, in degrees
         * @param r The new rotation, in degrees
         */
        virtual void rotation(float_t r);

        /**
         * @brief Adjust the rotation by a value in degrees
         * @param r The adjustment, in degrees
         */
        virtual void rotate(float_t r);

        /**
         * @return float_t The rotation, in degrees
         */
        virtual float_t rotation();

        /**
         * Update the display object.
         * @param	dt 			    Time since last update in seconds
         * @param   isRenderUpdate  True if this update is during the render phase, false otherwise
         */
        virtual void update(float_t dt, boolean isRenderUpdate = false);

        /**
         * @brief Calculate the global matrix and the global bounds of the display object
         *
         * The stage calls this for every object before it renders. The global matrix is
         * the matrix of the parent with the position, rotation and scale of this
         * object applied. A class that draws by the matrix, or whose global bounds are
         * not the transformed local bounds, overrides _transformed().
         *
         * @param parent The global matrix of the parent
         */
        void transform(Matrix* parent);

        /**
         * @brief The global matrix of the display object
         *
         * It converts a position in the object, from the position of the object (the
         * coordinates in which its children are placed), to a position on the stage.
         * The stage calculates it before each render, so a change of a position,
         * rotation or scale (of this object or a parent) shows in it after the next
         * render.
         *
         * @return The matrix. It cannot be changed: set the position, rotation and scale
         */
        const Matrix* transform();

        /**
         * @brief The areas of the stage that hold every pixel that the object draws
         *
         * The stage calls this for an object that has changed, to find what to redraw.
         * An object whose pixels fill only a part of its global bounds (a Shape that is
         * turned, for example) can give smaller areas here. The stage then redraws those
         * areas and not the whole bounds. The default gives no areas.
         *
         * In one render the stage asks for the areas where the object was drawn last
         * (clean is true) before it asks for the areas where the object is now (clean is
         * false, after transform), so an object needs to keep one list only.
         * @param areas    (out) The areas, in the coordinates of the stage
         * @param capacity The number of areas that there is room for
         * @param clean    true for the areas that were given at the last call with clean false
         * @return The number of areas. 0 means all of globalBounds (all of cleanBounds if clean is true)
         */
        virtual uint8_t drawnAreas(ClipRect* areas, uint8_t capacity, bool clean) { return 0; }

        /**
         * @brief Convert a global X coordinate to a local coord
         *
         * @param x The global X coordinate
         * @return float_t The local X coordinate
         */
        float_t globalToLocalX(float_t x);

        /**
         * @brief Convert a global Y coordinate to a local coord
         *
         * @param y The global Y coordinate
         * @return float_t The local Y coordinate
         */
        float_t globalToLocalY(float_t y);

        /**
         * @brief Convert a rect in global coordinates to local coordinates
         *
         * @param rect (out) The rext with global coordinate
         */
        void globalToLocal(ClipRect* rect);

        /**
         * @brief Redraw the whole object and its children
         */
        void dirty();

        /**
         * @brief Redraw one area of the object
         *
         * The stage redraws the area with every object that is drawn there, which
         * includes the children of this object. Nothing outside the area is redrawn. If
         * this is called more than once before a render, the smallest rectangle that
         * holds all the areas is redrawn. If the whole object is already to be redrawn
         * (see dirty()), the call changes nothing.
         *
         * The area is not limited to the width and height of the object, so an object
         * can ask for the redraw of an area where only its children are drawn.
         *
         * @param x The x position of the area, from the position of the object (the coordinates in which its children are placed)
         * @param y The y position of the area
         * @param w The width of the area
         * @param h The height of the area
         */
        void dirty(int16_t x, int16_t y, int16_t w, int16_t h);

        /**
         * @return true if the object, or an area of it, is redrawn at the next render
         */
        bool isDirty();

        /**
         * @brief Filters to apply during rendering
         */
        Filter* filters = nullptr;

        /**
         * @brief Clear all filters
         */
        void clearFilters();

        /**
         * @brief Begin the render sweep for the current frame
         * @param updateArea The area of the display being updated
         */
        virtual void beginRender(ClipRect* updateArea);

    protected:

        /**
         * Add a sibling as the next one in the list
         */
        void _add(DisplayObject* sibling);

        /**
         * @brief Called whenever a child is added to this display object
         * Override this to perform actions on display objects added using
         * any of the 'add' methods.
         * @see addChild
         * @see addChildBefore
         * @see _removed
         * @param child The display object that was added
         */
        virtual void _added(DisplayObject* child) {}

        /**
         * @brief Called whenever a child is removed from this display object
         * Override this to perform actions on display objects removed using
         * any of the 'remove' methods.
         * @see removeChild
         * @see removeAllChildren
         * @see _added
         * @param child The display object that was removed
         */
        virtual void _removed(DisplayObject* child) {}

        /**
         * Flag to indicate that the object needs to be redrawn. If the dirty area (see
         * _partialDirty) is not empty, only that area is redrawn. Otherwise the whole
         * object and its children are redrawn.
         */
        bool _dirty = true;

        /**
         * Areas to redraw that are not the whole object
         */
        struct PartialDirty {
            /// The area given to dirty(x, y, w, h), in the coordinates of the object
            ClipRect area;
            /// The area where children that were removed were drawn, in the coordinates of the stage
            ClipRect vacated;
        };

        /**
         * Allocated when the object first needs it, and then kept. Most objects never do
         */
        PartialDirty* _partialDirty = nullptr;

        /**
         * @return true if only an area of the object is to be redrawn
         */
        bool _isPartlyDirty() {
            return _dirty && _partialDirty && !_partialDirty->area.isEmpty();
        }

        /**
         * Set the object to be redrawn completely, whether it is visible or not
         */
        void _setDirty() {
            _dirty = true;
            if (_partialDirty) _partialDirty->area.clear();
        }

        /**
         * Set the object as not to be redrawn
         */
        void _setClean() {
            _dirty = false;
            if (_partialDirty) _partialDirty->area.clear();
        }

        /**
         * Add the areas where an object and its children were last drawn to the
         * vacated area of this object, and forget them in those objects
         */
        void _vacate(DisplayObject* object);

        /**
         * Put a child in the list before a sibling, or at the end
         */
        void _link(DisplayObject* child, DisplayObject* sibling);

        /**
         * Take a child out of the list
         */
        void _unlink(DisplayObject* child);

        /**
         * Remove all children
         */
        void _removeAllChildren(bool free, bool redraw);

        /**
         * Visibility of the object. If false, object is updated but not rendered.
         */
        bool _visible = true;

        /**
         * Active flag. If false, object does not accept input.
         */
        bool _active = true;

        /**
         * Animation flag. If false, object does not animate.
         */
        bool _animate = false;

        /**
         * Masked flag. If true, this display object is masked.
         */
        bool _hasMask = false;

        /**
         * Alpha of the entire object (0.0 to 1.0)
         */
        float_t _alpha = 1.0;

        /**
         * The type of mask that this object is
         */
        MaskType _mask = MaskType::none;

        /**
         * X offset of origin
         */
        float_t _ox = 0;

        /**
         * Y offset of origin
         */
        float_t _oy = 0;

        /**
         * X scale
         */
        float_t _sx = 1.0;

        /**
         * Y scale
         */
        float_t _sy = 1.0;

        /**
         * @brief Rotation, in degrees
         */
        float_t _rotation = 0;

        /**
         * @brief Rect describing the bounds in local space
         *
         * The width and height must contain the pixels completely. The x and y values are the
         * position of the object (relative to the parent).
         */
        Rect* _localBounds;

        /**
         * @brief The global matrix
         * Calculated by transform() before each render.
         */
        Matrix* _transform;

        /**
         * @brief Called by transform() after it has calculated the global matrix (_transform)
         *
         * Sets globalBounds. The default sets it to the local bounds transformed by
         * the global matrix. Override this to draw by the matrix, to set other
         * bounds, or to change the matrix that the children are placed by.
         */
        virtual void _transformed();

        /**
         * The parent object, or 0 if this object has no parent
         **/
        DisplayObject* _parent = 0;

        /**
         * The first child in the list of children, or 0 if there are no children
         */
        DisplayObject* _children = 0;

        /**
         * The last child in the list of children. addChild adds a child after this one
         */
        DisplayObject* _childrenTop = 0;

        /**
         * The next object in the parent's list of children
         */
        DisplayObject* _next = 0;

        /**
         * The previous object in the parent's list of children
         */
        DisplayObject* _prev = 0;

    }; // class

} // namespace craft

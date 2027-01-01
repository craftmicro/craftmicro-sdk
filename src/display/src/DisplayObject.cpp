#include "../DisplayObject.h"

namespace craft {

    /**
     * Constructor
     */
    DisplayObject::DisplayObject() {
        globalBounds = new ClipRect();
        cleanBounds = new ClipRect();
        renderBounds = new ClipRect();
        _localBounds = new Rect();
        _transform = new Matrix();
    }

    /**
     * Destructor
     **/
    DisplayObject::~DisplayObject() {
        reset();
        delete _partialDirty;
        delete renderBounds;
        delete cleanBounds;
        delete globalBounds;
        delete _localBounds;
        delete _transform;
    }

    /**
     * Reset the object back to default settings
     */
    void DisplayObject::reset() {
        clearFilters();
        // The areas of the children are not redrawn: the object is being destroyed, or
        // it is set dirty below
        _removeAllChildren(true, false);
        id = 0;
        _ox = 0.0;
        _oy = 0.0;
        _setDirty();
        if (_partialDirty) _partialDirty->vacated.clear();
        _visible = true;
        _active = true;
        _mask = MaskType::none;
        _hasMask = false;
        width(0);
        height(0);
        globalBounds->clear();
        _localBounds->clear();
        cleanBounds->clear();
        renderBounds->clear();
    }

    void DisplayObject::visible(bool v) {
        _visible = v;
        _setDirty();
    }

    /**
     * Get the visibility of an object
     * @return bool The visibility
     */
    bool DisplayObject::visible() {
        return _visible;
    }

    void DisplayObject::alpha(float_t value) {
        if (value < 0) value = 0;
        else if (value > 1) value = 1;
        if (value == _alpha) return;
        _alpha = value;
        dirty();
    }

    float_t DisplayObject::alpha() {
        return _alpha;
    }

    void DisplayObject::mask(MaskType value) {
        if (value == _mask) return;
        _mask = value;
        dirty();
        // The mask changes which part of the parent is drawn
        if (_parent) _parent->dirty();
    }

    MaskType DisplayObject::mask() {
        return _mask;
    }

    /**
     * @brief Return parent
     * @return DisplayObject* The parent display object, or null
     */
    DisplayObject* DisplayObject::parent() {
        return _parent;
    }

    /**
     * Return true if there is a parent
     */
    bool DisplayObject::hasParent() {
        return (_parent != 0);
    }

    void DisplayObject::_link(DisplayObject* child, DisplayObject* sibling) {
        if (sibling && (sibling->_parent != this)) sibling = nullptr;
        child->_parent = this;
        child->_next = sibling;
        child->_prev = sibling ? sibling->_prev : _childrenTop;
        if (child->_prev) child->_prev->_next = child;
        else _children = child;
        if (sibling) sibling->_prev = child;
        else _childrenTop = child;
    }

    void DisplayObject::_unlink(DisplayObject* child) {
        if (child->_next) child->_next->_prev = child->_prev;
        else _childrenTop = child->_prev;
        if (child->_prev) child->_prev->_next = child->_next;
        else _children = child->_next;
        child->_parent = 0;
        child->_next = 0;
        child->_prev = 0;
    }

    void DisplayObject::_vacate(DisplayObject* object) {
        if (!object->cleanBounds->isEmpty()) {
            if (!_partialDirty) _partialDirty = new PartialDirty();
            _partialDirty->vacated.grow(object->cleanBounds);
            object->cleanBounds->clear();
        }
        if (object->_partialDirty && !object->_partialDirty->vacated.isEmpty()) {
            if (!_partialDirty) _partialDirty = new PartialDirty();
            _partialDirty->vacated.grow(&object->_partialDirty->vacated);
            object->_partialDirty->vacated.clear();
        }
        DisplayObject* child = object->_children;
        while (child) {
            _vacate(child);
            child = child->_next;
        }
    }

    void DisplayObject::addChild(DisplayObject* child, bool redraw) {
        addChildBefore(child, nullptr, redraw);
    }

    void DisplayObject::addChildBefore(DisplayObject* child, DisplayObject* sibling, bool redraw) {
        _link(child, sibling);
        // Only the child needs to be drawn. A child that is a mask makes the stage
        // redraw this object as well
        if (redraw) child->dirty();
        else child->_setClean();
        _added(child);
    }

    void DisplayObject::moveChildBefore(DisplayObject* child, DisplayObject* sibling, bool redraw) {
        if ((child->_parent != this) || (child == sibling)) return;
        _unlink(child);
        _link(child, sibling);
        if (redraw) child->dirty();
    }

    void DisplayObject::removeChild(DisplayObject* child, bool redraw) {
        if (!child || (child->_parent != this)) return;
        _unlink(child);
        if (redraw) {
            // Redraw where the child and its children were. A mask changes how this
            // whole object is drawn
            _vacate(child);
            if (child->_mask != MaskType::none) dirty();
        }
        _removed(child);
    }

    /*
     * Remove a child from the list by ID
     * @param 	id 		The ID of the widget to remove
     */
    void DisplayObject::removeChild(uint32_t id) {
        DisplayObject* displayObject = _children;
        while (displayObject) {
            if (displayObject->id == id) {
                removeChild(displayObject);
                break;
            }
            displayObject = displayObject->next();
        }
    }

    /**
     * Remove all children from the list
     */
    void DisplayObject::removeAllChildren(bool free) {
        _removeAllChildren(free, true);
    }

    void DisplayObject::_removeAllChildren(bool free, bool redraw) {
        DisplayObject* displayObject = _children;
        DisplayObject* nextDisplayObject;
        _children = 0;
        _childrenTop = 0;
        while (displayObject) {
            nextDisplayObject = displayObject->next();
            if (redraw) {
                _vacate(displayObject);
                if (displayObject->_mask != MaskType::none) dirty();
            }
            _removed(displayObject);
            displayObject->_parent = 0;
            displayObject->_next = 0;
            displayObject->_prev = 0;
            if (free) delete displayObject;
            displayObject = nextDisplayObject;
        }
    }

    /**
     * Return the first child
     */
    DisplayObject* DisplayObject::firstChild() {
        return _children;
    }

    /**
     * Return the first child
     */
    DisplayObject* DisplayObject::lastChild() {
        DisplayObject* displayObject = _children;
        DisplayObject* nextDisplayObject;
        while (displayObject) {
            nextDisplayObject = displayObject->next();
            if (!nextDisplayObject) return displayObject;
            displayObject = nextDisplayObject;
        }
        return 0;
    }

    /*
     * Return a child from the list by ID
     * @param 	id 		The ID of the widget
     */
    DisplayObject* DisplayObject::getChild(uint32_t id) {
        if (!_children) return 0;
        DisplayObject* displayObject = _children;
        while (displayObject) {
            if (displayObject->id == id) return displayObject;
            displayObject = displayObject->next();
        }
        return 0;
    }

    /**
     * Return the number of children
     */
    uint32_t DisplayObject::numChildren() {
        uint32_t count = 0;
        DisplayObject* displayObject = _children;
        while (displayObject) {
            count++;
            displayObject = displayObject->next();
        }
        return count;
    }

    /**
     * Return true if there are children
     */
    bool DisplayObject::hasChildren() {
        return (bool)_children;
    }

    /**
     * Get next sibling in the list
     */
    DisplayObject* DisplayObject::next(void) {
        return _next;
    }

    /**
     * Get previous sibling in the list
     */
    DisplayObject* DisplayObject::prev(void) {
        return _prev;
    }

    /**
     * Add or insert a sibling after this one
     */
    void DisplayObject::_add(DisplayObject* sibling) {
        if (_next) {
            _next->_prev = sibling;
            sibling->_next = _next;
        }
        else {
            sibling->_next = 0;
        }
        _next = sibling;
        sibling->_prev = this;
        sibling->_parent = _parent;
    }

    /**
     * Update and render the display object
     */
    void DisplayObject::update(float_t dt, boolean isRenderUpdate) {
        if (!_children) return;
        DisplayObject* displayObject = _children;
        while (displayObject) {
            displayObject->update(dt, isRenderUpdate);
            displayObject = displayObject->next();
        }
    }

    /**
     * @brief Set the origin x coordinate within the object
     * @param value The origin x coordinate
     */
    void DisplayObject::originX(float_t value) {
        _ox = -value;
        dirty();
    }

    /**
     * @return float_t The origin x coordinate
     */
    float_t DisplayObject::originX() {
        return -_ox;
    }

    /**
     * @brief Set the origin y coordinate within the object
     * @param value The origin y coordinate
     */
    void DisplayObject::originY(float_t value) {
        _oy = -value;
        dirty();
    }

    /**
     * @return float_t The origin y coordinate
     */
    float_t DisplayObject::originY() {
        return -_oy;
    }

    /**
     * @brief Set the origin within the object to predefined position
     * @param position The position of the origin
     * @param roundToInt If true, will round the x and y cooridnates using floor
     */
    void DisplayObject::origin(OriginType position, bool roundToInt) {
        switch (position) {
            case OriginType::centerTop:
            case OriginType::center:
            case OriginType::centerBottom:
                _ox = -width() / 2;
                break;
            case OriginType::rightTop:
            case OriginType::rightCenter:
            case OriginType::rightBottom:
                _ox = -width();
                break;
            case OriginType::leftTop:
            case OriginType::leftCenter:
            case OriginType::leftBottom:
            default:
                _ox = 0;
                break;
        }
        switch (position) {
            case OriginType::leftCenter:
            case OriginType::center:
            case OriginType::rightCenter:
                _oy = -height() / 2;
                break;
            case OriginType::leftBottom:
            case OriginType::centerBottom:
            case OriginType::rightBottom:
                _oy = -height();
                break;
            case OriginType::leftTop:
            case OriginType::centerTop:
            case OriginType::rightTop:
            default:
                _oy = 0;
                break;
        }
        if (roundToInt) {
            _ox = floor(_ox);
            _oy = floor(_oy);
        }
        _setDirty();
    }

    /*
     * @brief Set the x coordinate
     * @param value The x coordinate
     */
    void DisplayObject::x(float_t value) {
        _localBounds->setPos(value, _localBounds->p1.y);
        dirty();
    }

    /**
     * @return float_t The x coordinate
     */
    float_t DisplayObject::x() {
        return _localBounds->p1.x;
    }

    /*
     * @brief Set the y coordinate
     * @param value The y coordinate
     */
    void DisplayObject::y(float_t value) {
        _localBounds->setPos(_localBounds->p1.x, value);
        dirty();
    }

    /**
     * @return float_t The y coordinate
     */
    float_t DisplayObject::y() {
        return _localBounds->p1.y;
    }

    /*
     * @brief Set the rotation, in degrees
     * @param s The new rotation, in degrees
     */
    void DisplayObject::rotation(float_t r) {
        _rotation = r;
        dirty();
    }

    /*
     * @brief Adjust the rotation by a value in degrees
     * @param s The adjustment, in degrees
     */
    void DisplayObject::rotate(float_t r) {
        _rotation += r;
        dirty();
    }

    /**
     * @return float_t The rotation, in degrees
     */
    float_t DisplayObject::rotation() {
        return _rotation;
    }

    /**
     * @brief Set the x and y coordinates
     * @param x The x coordinate
     * @param y The y coordinate
     */
    void DisplayObject::position(float_t x, float_t y) {
        _localBounds->setPos(x, y);
        dirty();
    }

    /**
     * @brief Set the width
     * @param value The new width
     */
    void DisplayObject::width(float_t value) {
        _localBounds->width((value > 0) ? value : 0);
        dirty();
    }

    /**
     * @return float_t The width
     */
    float_t DisplayObject::width() {
        return _localBounds->width();
    }

    /**
     * @brief Set the height
     * @param value The new height
     */
    void DisplayObject::height(float_t value) {
        _localBounds->height((value > 0) ? value : 0);
        dirty();
    }

    /**
     * @return float_t The height
     */
    float_t DisplayObject::height() {
        return _localBounds->height();
    }

    /**
     * @brief Set the scale
     * @param s The new scale
     */
    void DisplayObject::scale(float_t s) {
        _sx = _sy = s;
        dirty();
    }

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
    void DisplayObject::scale(float_t sx, float_t sy) {
        _sx = sx;
        _sy = sy;
        dirty();
    }

    /**
     * @return float_t The scale in the x direction
     */
    float_t DisplayObject::scaleX() {
        return _sx;
    }

    /**
     * @return float_t The scale in the y direction
     */
    float_t DisplayObject::scaleY() {
        return _sy;
    }

    /**
     * Set self to dirty
     */
    void DisplayObject::dirty() {
        if (_visible) _setDirty();
    }

    void DisplayObject::dirty(int16_t x, int16_t y, int16_t w, int16_t h) {
        if (!_visible || (w <= 0) || (h <= 0)) return;
        // The whole object is redrawn already
        if (_dirty && !_isPartlyDirty()) return;
        if (!_partialDirty) _partialDirty = new PartialDirty();
        ClipRect area(x, y, w, h);
        _partialDirty->area.grow(&area);
        _dirty = true;
    }

    /**
     * Check if object is dirty
     */
    bool DisplayObject::isDirty() {
        return _dirty;
    }

    void DisplayObject::transform(Matrix* parent) {
        _transform->copy(parent);
        _transform->apply(_sx, _sy, Math::degToRad(_rotation), _localBounds->p1.x, _localBounds->p1.y);
        _transformed();
    }

    const Matrix* DisplayObject::transform() {
        return _transform;
    }

    void DisplayObject::_transformed() {
        Rect temp = Rect(_ox, _oy, _localBounds->width(), _localBounds->height());
        temp.transform(_transform);
        globalBounds->set(&temp);
    }

    /**
     * @brief Convert a global X coordinate to a local coord
     *
     * @param x The global X coordinate
     * @return float_t The local X coordinate
     */
    float_t DisplayObject::globalToLocalX(float_t x) {
        return x - (float_t)(globalBounds->x);
    }

    /*
     * @brief Convert a global Y coordinate to a local coord
     *
     * @param x The global Y coordinate
     * @return float_t The local Y coordinate
     */
    float_t DisplayObject::globalToLocalY(float_t y) {
        return y - (float_t)(globalBounds->y);
    }

    /**
     * @brief Convert a rect in global coordinates to local coordinates
     *
     * @param rect (out) The rext with global coordinate
     */
    void DisplayObject::globalToLocal(ClipRect* rect) {
        rect->translate(-globalBounds->x, -globalBounds->y);
    }

    void DisplayObject::clearFilters() {
        Filter* f;
        while (this->filters) {
            f = this->filters->next();
            this->filters->recycle();
            this->filters = f;
        }
    }

    /**
     * @brief Begin the render sweep for the current frame
    * @param updateArea The area of the display being updated
    */
    void DisplayObject::beginRender(ClipRect* updateArea) {
        _dirty = false;
        renderBounds->set(updateArea);
        renderBounds->clip(globalBounds);
        globalToLocal(renderBounds);
    }

} // namespace craft
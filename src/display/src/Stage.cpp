#include "../Stage.h"

namespace craft {

    Stage::Stage() {
        id = 0;
    }

    Stage::~Stage() {
        delete[] _active;
        delete[] _line;
        delete[] _span;
        delete[] _maskSpan;
        delete[] _maskAlpha;
    }

    void Stage::update(float_t dt, boolean isRenderUpdate) {
        // Update self

        // Update children
        DisplayObject::update(dt, isRenderUpdate);
    }

    void Stage::render(Display* display) {
        #if CRAFTMICRO_BENCHMARK
        uint32_t start = micros();
        #endif

        // Init stage to match display
        _localBounds->setSize(display->_rect.width, display->_rect.height);

        // Build display list. At the same time, determine the areas of the display that are dirty.
        // The display list is a list of all visible display objects (both with 'visibility' flag
        // set to true, and at least partially visible on the display) ordered from top to bottom
        // and left to right.
        _displayRect.set(&display->_rect);
        _dirtyCount = 0;
        // The stage is redrawn completely, or only an area of it (see
        // DisplayObject::dirty). The coordinates of the stage are those of the display
        bool partlyDirty = _isPartlyDirty();
        if (partlyDirty) _addDirty(&_partialDirty->area);
        else if (_dirty) _addDirty(&_displayRect);
        if (_partialDirty && !_partialDirty->vacated.isEmpty()) {
            _addDirty(&_partialDirty->vacated);
            _partialDirty->vacated.clear();
        }
        _displayListDepth = 0;
        _displayList = DisplayList::Create(this);
        if (_children) _traverse(display, _children, _dirty && !partlyDirty, _transform, false);

        if (_dirtyCount) {
            // Allocate the line buffers
            if (_lineCapacity < display->_rect.width) {
                delete[] _line;
                delete[] _span;
                delete[] _maskSpan;
                delete[] _maskAlpha;
                _maskSpan = nullptr;
                _maskAlpha = nullptr;
                _lineCapacity = display->_rect.width;
                _line = new color8888[_lineCapacity];
                _span = new color8888[_lineCapacity];
            }
            // Order the areas from the top of the display down. An object that is in several
            // areas below each other (the bands of a Shape) is then drawn line after line,
            // which a Shape does faster than a start at a line in its middle
            for (uint8_t i = 1; i < _dirtyCount; i++) {
                ClipRect area(&_dirtyAreas[i]);
                uint8_t j = i;
                while (j > 0 && ((_dirtyAreas[j - 1].y > area.y) || (_dirtyAreas[j - 1].y == area.y && _dirtyAreas[j - 1].x > area.x))) {
                    _dirtyAreas[j].set(&_dirtyAreas[j - 1]);
                    j--;
                }
                _dirtyAreas[j].set(&area);
            }
            // Render each dirty area
            for (uint8_t i = 0; i < _dirtyCount; i++) {
                renderBounds->set(&_dirtyAreas[i]);
                _renderArea(display, renderBounds);
            }
        }

        _recycleList(_displayList);
        _displayList = 0;
        _setClean();

        #if CRAFTMICRO_BENCHMARK
        Serial.printf("Stage render time: %d\n", micros() - start);
        #endif
    }

    bool Stage::_isSolid(DisplayObject* object) {
        return !object->filters && !object->_hasMask && (object->_alpha >= 1) && object->isOpaque();
    }

    void Stage::_renderArea(Display* display, ClipRect* area) {
        display->_drawBegin(area);

        DisplayList* head = _displayList->next();
        _activeCount = 0;
        for (int16_t y = area->y; y <= area->y2; y++) {

            // Add the display objects that start on or before this line to the active
            // list, which is ordered by depth (the lowest object first)
            while (head && (head->object->globalBounds->y <= y)) {
                DisplayObject* object = head->object;
                head = head->next();
                // Skip objects that are not in this area
                ClipRect* bounds = object->globalBounds;
                if ((bounds->y2 < y) || (bounds->x > area->x2) || (bounds->x2 < area->x)) continue;
                if (_activeCount == _activeCapacity) {
                    _activeCapacity += 16;
                    DisplayObject** grown = new DisplayObject * [_activeCapacity];
                    for (uint16_t i = 0; i < _activeCount; i++) grown[i] = _active[i];
                    delete[] _active;
                    _active = grown;
                }
                uint16_t i = _activeCount++;
                while ((i > 0) && (_active[i - 1]->depth > object->depth)) {
                    _active[i] = _active[i - 1];
                    i--;
                }
                _active[i] = object;
                _beginRender(object);
            }

            // Remove the display objects that are complete
            uint16_t kept = 0;
            for (uint16_t i = 0; i < _activeCount; i++) {
                if (y > _active[i]->globalBounds->y2) _endRender(_active[i]);
                else _active[kept++] = _active[i];
            }
            _activeCount = kept;

            // Find the highest opaque object that covers the whole line. Everything below
            // it is hidden, so drawing starts from it
            color8888* line = _line;
            uint16_t first = 0;
            bool covered = false;
            for (uint16_t i = _activeCount; i > 0; i--) {
                DisplayObject* object = _active[i - 1];
                ClipRect* bounds = object->globalBounds;
                if ((bounds->x <= area->x) && (bounds->x2 >= area->x2) && _isSolid(object)) {
                    first = i - 1;
                    covered = true;
                    break;
                }
            }

            // Otherwise start the line with the background color
            if (!covered) {
                for (int16_t i = 0; i < area->width; i++) line[i] = _backgroundColor;
            }

            // Draw each object over the line, from the lowest to the highest
            for (uint16_t i = 0; i < _activeCount; i++) {
                DisplayObject* object = _active[i];
                ClipRect* bounds = object->globalBounds;
                int16_t x = max(area->x, bounds->x);
                int16_t x2 = min(area->x2, bounds->x2);
                // Hidden objects still need to know that the line has changed
                _beginLine(object, y);
                if ((x > x2) || (i < first)) continue;
                int16_t count = x2 - x + 1;
                int16_t lx = x - bounds->x;
                int16_t ly = y - bounds->y;

                // An opaque object with no effects replaces the line. No blending is needed
                if (_isSolid(object)) {
                    object->renderSpan(lx, ly, count, line + (x - area->x));
                    continue;
                }

                // Get the pixels of the object
                object->renderSpan(lx, ly, count, _span);

                // Apply the alpha of the object
                if (object->_alpha < 1) {
                    uint8_t alpha = alpha8bit(object->_alpha);
                    for (int16_t n = 0; n < count; n++) _span[n] = multiplyAlpha(_span[n], alpha);
                }

                // Apply filters
                Filter* filter = object->filters;
                while (filter) {
                    filter->filterSpan(lx, ly, count, _span);
                    filter = filter->next();
                }

                // Apply masks
                if (object->_hasMask) _applyMasks(object, x, y, count, _span);

                blendSpanOver888(line + (x - area->x), _span, count);
            }

            // Debug the render bounds
            if (debug) {
                color8888 c = (debugColor & 0xffffff) | 0x80000000;
                if ((y == area->y) || (y == area->y2)) {
                    for (int16_t i = 0; i < area->width; i++) blendSpanOver888(line + i, &c, 1);
                }
                else {
                    blendSpanOver888(line, &c, 1);
                    blendSpanOver888(line + area->width - 1, &c, 1);
                }
            }

            display->_drawLine(y, line, area->width);
        }
        display->_drawEnd();

        // End the objects that reach the bottom of the area, and those below it
        for (uint16_t i = 0; i < _activeCount; i++) _endRender(_active[i]);
        _activeCount = 0;
    }

    void Stage::_applyMasks(DisplayObject* object, int16_t x, int16_t y, int16_t count, color8888* px) {
        if (!_maskSpan) {
            _maskSpan = new color8888[_lineCapacity];
            _maskAlpha = new uint8_t[_lineCapacity];
        }
        // Combine the alpha of all the masks. Starts with nothing visible
        uint8_t* ma = _maskAlpha;
        for (int16_t i = 0; i < count; i++) ma[i] = 0;
        int16_t x2 = x + count - 1;
        DisplayObject* child = object->firstChild();
        while (child) {
            if (child->_mask != MaskType::none && child->visible()) {
                bool inverse = child->_mask == MaskType::inverse;
                ClipRect* bounds = child->globalBounds;
                int16_t cx = max(x, bounds->x);
                int16_t cx2 = min(x2, bounds->x2);
                if ((child->_alpha > 0) && bounds->containsY(y) && (cx <= cx2)) {
                    int16_t n = cx2 - cx + 1;
                    child->renderSpan(cx - bounds->x, y - bounds->y, n, _maskSpan);
                    uint8_t alpha = alpha8bit(child->_alpha);
                    uint8_t* m = ma + (cx - x);
                    for (int16_t i = 0; i < n; i++) {
                        uint8_t a = _maskSpan[i] >> 24;
                        if (inverse) a = 255 - a;
                        m[i] = alphaUnion(alphaMultiply(a, alpha), m[i]);
                    }
                    // Outside an inverse mask, everything is visible
                    if (inverse) {
                        for (int16_t i = 0; i < (cx - x); i++) ma[i] = 255;
                        for (int16_t i = cx2 - x + 1; i < count; i++) ma[i] = 255;
                    }
                }
                else if (inverse) {
                    for (int16_t i = 0; i < count; i++) ma[i] = 255;
                }
            }
            child = child->next();
        }
        for (int16_t i = 0; i < count; i++) {
            if (ma[i] != 255) px[i] = multiplyAlpha(px[i], ma[i]);
        }
    }

    void Stage::_beginRender(DisplayObject* object) {
        // Process object
        object->beginRender(renderBounds);
        // Process filters
        Filter* filter = object->filters;
        while (filter) {
            filter->beginRender(renderBounds);
            filter = filter->next();
        }
        // Process masks
        if (object->_hasMask) {
            DisplayObject* child = object->firstChild();
            while (child) {
                if (child->_mask != MaskType::none && child->visible()) {
                    _beginRender(child);
                }
                child = child->next();
            }
        }
    }

    void Stage::_beginLine(DisplayObject* object, uint16_t y) {
        // Process object
        float_t ly = object->globalToLocalY(y);
        object->beginLine(ly);
        // Process filters
        Filter* filter = object->filters;
        while (filter) {
            filter->beginLine(ly);
            filter = filter->next();
        }
        // Process masks
        if (object->_hasMask) {
            DisplayObject* child = object->firstChild();
            while (child) {
                if (child->_mask != MaskType::none && child->visible()) {
                    _beginLine(child, y);
                }
                child = child->next();
            }
        }
    }

    void Stage::_endRender(DisplayObject* object) {
        // Process object
        object->endRender();
        // Process filters
        Filter* filter = object->filters;
        while (filter) {
            filter->endRender();
            filter = filter->next();
        }
        // Process masks
        if (object->_hasMask) {
            DisplayObject* child = object->firstChild();
            while (child) {
                if (child->_mask != MaskType::none && child->visible()) {
                    _endRender(child);
                }
                child = child->next();
            }
        }
    }

    void Stage::backgroundColor(color888 bgColor) {
        _backgroundColor = bgColor;
    }

    color888 Stage::backgroundColor() {
        return _backgroundColor;
    }

    void Stage::_addDirty(ClipRect* area) {
        ClipRect n(area);
        n.clip(&_displayRect);
        if (n.isEmpty()) return;

        while (true) {
            // Merge with any area where that adds few pixels. The merged area is larger, so
            // check the remaining areas again.
            bool merged = true;
            while (merged) {
                merged = false;
                for (uint8_t i = 0; i < _dirtyCount; i++) {
                    ClipRect u(&n);
                    u.grow(&_dirtyAreas[i]);
                    int32_t extra = (int32_t)u.width * u.height
                        - (int32_t)n.width * n.height
                        - (int32_t)_dirtyAreas[i].width * _dirtyAreas[i].height;
                    if (extra <= CRAFTMICRO_DIRTY_MERGE_PIXELS) {
                        n.set(&u);
                        _dirtyAreas[i].set(&_dirtyAreas[--_dirtyCount]);
                        merged = true;
                        break;
                    }
                }
            }
            if (_dirtyCount < CRAFTMICRO_DIRTY_AREAS) break;

            // No space left. Merge with the area that adds the fewest pixels
            uint8_t best = 0;
            int32_t bestExtra = INT32_MAX;
            for (uint8_t i = 0; i < _dirtyCount; i++) {
                ClipRect u(&n);
                u.grow(&_dirtyAreas[i]);
                int32_t extra = (int32_t)u.width * u.height - (int32_t)_dirtyAreas[i].width * _dirtyAreas[i].height;
                if (extra < bestExtra) {
                    bestExtra = extra;
                    best = i;
                }
            }
            n.grow(&_dirtyAreas[best]);
            _dirtyAreas[best].set(&_dirtyAreas[--_dirtyCount]);
        }
        _dirtyAreas[_dirtyCount++].set(&n);
    }

    void Stage::_addDirtyAreas(DisplayObject* object, bool clean) {
        ClipRect areas[CRAFTMICRO_DIRTY_AREAS];
        uint8_t count = object->drawnAreas(areas, CRAFTMICRO_DIRTY_AREAS, clean);
        if (!count) _addDirty(clean ? object->cleanBounds : object->globalBounds);
        for (uint8_t i = 0; i < count; i++) _addDirty(&areas[i]);
    }

    void Stage::_traverse(Display* display, DisplayObject* child, bool forceDirty, Matrix* t, bool isMask, bool hidden) {
        // Step all children
        while (child) {

            // Redraw the areas where children that were removed from this object were drawn
            if (child->_partialDirty && !child->_partialDirty->vacated.isEmpty()) {
                _addDirty(&child->_partialDirty->vacated);
                child->_partialDirty->vacated.clear();
            }

            // An object that is not visible, or is inside one that is not visible, is not drawn.
            // If it was drawn before, redraw the area where it was.
            if (hidden || !child->visible() || (child->_alpha <= 0)) {
                if (!child->cleanBounds->isEmpty()) {
                    _addDirty(child->cleanBounds);
                    child->cleanBounds->clear();
                }
                // A mask that is hidden changes how its parent is drawn
                if ((child->_mask != MaskType::none) && child->isDirty() && child->parent() && !hidden) {
                    _addDirty(child->parent()->globalBounds);
                }
                child->_setClean();
                if (child->hasChildren()) _traverse(display, child->firstChild(), false, t, isMask, true);
                child = child->next();
                continue;
            }

            // Mask
            if (child->_mask != MaskType::none) {
                child->parent()->_hasMask = true;
            }

            // Force dirty?
            if (forceDirty) child->dirty();

            // Get child to calculate global bounds
            child->transform(t);

            // If only an area of the child is dirty, redraw that area and nothing else of
            // the child. Its children are redrawn inside the area, because every object
            // that is in a dirty area is drawn there, and they are not forced dirty
            bool partlyDirty = child->_isPartlyDirty();
            if (partlyDirty) {
                ClipRect* a = &child->_partialDirty->area;
                Rect area(a->x, a->y, a->width, a->height);
                area.transform(child->_transform);
                ClipRect global(&area);
                _addDirty(&global);
            }

            // If child is dirty, include it's old position
            else if (child->isDirty() && !child->cleanBounds->isEmpty()) {
                _addDirtyAreas(child, true);
                child->cleanBounds->clear();
            }

            // A mask is not drawn itself. If it changed, its parent must be redrawn
            if (child->_mask != MaskType::none) {
                if (child->isDirty()) _addDirty(child->parent()->globalBounds);
            }

            // Check if on the display and is not a mask
            else if (child->globalBounds->overlaps(&display->_rect) && !isMask) {

                // Calculate depth
                child->depth = ++_displayListDepth;

                // Add to display list
                _displayList->insertByPosition(child);

                // Add current position to screen dirty area
                if (child->isDirty() && !partlyDirty) _addDirtyAreas(child, false);
                child->cleanBounds->set(child->globalBounds);
            }

            // Recurse. The dirty flag is used here, then cleared
            bool wasDirty = child->isDirty() && !partlyDirty;
            child->_setClean();
            if (child->hasChildren()) _traverse(display, child->firstChild(), wasDirty, child->_transform, isMask || child->_mask != MaskType::none);

            // Next sibling
            child = child->next();
        }
    }

    void Stage::_recycleList(DisplayList* list) {
        DisplayList* next = list;
        while (list) {
            next = list->next();
            list->object->_hasMask = false;
            list->recycle();
            list = next;
        }
    }

} // namespace craft
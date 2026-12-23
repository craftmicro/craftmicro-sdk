#include "../DisplayList.h"

namespace craft {

    /**
     * Compare two display objects by position
     * @param a First display object
     * @param b Second display object
     * @return int8_t >0 if a is first, <0 if b is first, 0 if equal
     */
    int compareDisplayObjectByPosition(DisplayObject* a, DisplayObject* b) {
        if ((int)a->globalBounds->y < (int)b->globalBounds->y) return 1;	// Y is lower
        if ((int)a->globalBounds->y > (int)b->globalBounds->y) return -1;	// y is higher
        return (int)b->globalBounds->x - (int)a->globalBounds->x;
    }

    /**
     * Compare two display objects by depth
     * @param a First display object
     * @param b Second display object
     * @return int8_t >0 if a is first, <0 if b is first, 0 if equal
     */
    int compareDisplayObjectByDepth(DisplayObject* a, DisplayObject* b) {
        return (int)a->depth - (int)b->depth;
    }

    /**
     * Inserts an object into the list into sorted order by depth
     * Assumes object is visible and on the display.
     * @param object The object to insert
     */
    void DisplayList::insertByDepth(DisplayObject* object) {
        this->_insert(object, &compareDisplayObjectByDepth);
    }

    /**
     * Inserts an object into the list into sorted order by position
     * Assumes object is visible and on the display.
     * @param object The object to insert
     */
    void DisplayList::insertByPosition(DisplayObject* object) {
        this->_insert(object, &compareDisplayObjectByPosition);
    }

    /**
     * The internal function that inserts the object into the list using the
     * specified compare function for sorting.
     * @param object The object to insert
     * @param compare The compare function
     */
    void DisplayList::_insert(DisplayObject* object, displayObjectCompareFunc compare) {
        // Walk down the list while the object sorts lower than the next item.
        // This is a loop, not recursion, so that a long list cannot overflow the stack.
        DisplayList* at = this;
        while (at->_next && (compare(object, at->next()->object) < 0)) {
            at = at->next();
        }
        at->after(DisplayList::Create(object));
    }

} // namespace craft
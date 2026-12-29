#include "../Tween.h"

namespace craft {

    /*
     * Create the Tween item
     */
    TweenItem::TweenItem(float_t* property, float_t from, float_t to, float_t seconds, EasingFunction ease, TweenCallback callback, void* callbackData) {
        this->property = property;

        this->from = from;
        this->change = to - from;
        this->current = 0;
        this->seconds = seconds;
        this->seconds_inv = 1 / seconds;
        this->ease = ease;

        this->callback = callback;
        this->callbackData = callbackData;

        *property = from;
    }

    TweenItem* TweenItem::remove() {
        TweenItem* next = LinkedList<TweenItem>::next();
        LinkedList<TweenItem>::remove();
        _next = nullptr;
        _prev = nullptr;
        return next;
    }

    /*
     * Add an Tween
     */
    void Tween::addTween(float_t* property, float_t from, float_t to, float_t seconds, EasingFunction ease, TweenCallback callback, void* callbackData) {
        TweenItem* item = new TweenItem(property, from, to, seconds, ease, callback, callbackData);
        if (_tweens) _tweens->before(item);
        _tweens = item;
    }

    Tween::~Tween() {
        while (_tweens) {
            TweenItem* item = _tweens;
            _tweens = item->remove();
            delete item;
        }
    }

    /*
     * Remove all tweens for a property
     */
    void Tween::removeTween(float_t* property) {
        TweenItem* item = _tweens;
        while (item) {
            if (item->property != property) {
                item = item->next();
                continue;
            }
            if (_updating) {
                // Called from the callback of a tween. The update loop may be about to move
                // to this item, so only mark it. The update deletes it
                item->removed = true;
                item = item->next();
                continue;
            }
            TweenItem* removedItem = item;
            item = removedItem->remove();
            if (removedItem == _tweens) _tweens = item;
            delete removedItem;
        }
    }

    /*
     * Update all tweens
     */
    void Tween::update(float_t dt) {
        // A callback can add and remove tweens, and could call this function. Only the outermost call deletes items
        bool outermost = !_updating;
        _updating = true;
        for (TweenItem* item = _tweens; item; item = item->next()) {
            if (item->removed) continue;
            // Progress the tween
            item->current += dt;
            if (item->current > item->seconds) item->current = item->seconds;
            // Calculate value
            *(item->property) = item->from + item->change * item->ease(item->current * item->seconds_inv);
            // If the tween is done, it is removed and then its callback is called
            if (item->current == item->seconds) {
                item->removed = true;
                if (item->callback) item->callback(item->callbackData);
            }
        }
        if (!outermost) return;
        _updating = false;

        // Delete the tweens that are done and those that a callback removed
        TweenItem* item = _tweens;
        while (item) {
            if (!item->removed) {
                item = item->next();
                continue;
            }
            TweenItem* removedItem = item;
            item = removedItem->remove();
            if (removedItem == _tweens) _tweens = item;
            delete removedItem;
        }
    }

} // namespace craft

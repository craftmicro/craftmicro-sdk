#include "../Messenger.h"

namespace craft {

    /**
     * Create the listener item
     */
    ListenerItem::ListenerItem(uint32_t event, Listener* listener, void* messageData) {
        this->event = event;
        this->listener = listener;
        this->messageData = messageData;
    }

    /**
     * Create the timer item
     */
    TimerItem::TimerItem(uint32_t event, float_t triggerTime, Listener* listener, void* messageData) : ListenerItem(event, listener, messageData) {
        this->triggerTime = triggerTime;
        this->currentTime = 0;
    }

    // Take an item out of its list and delete it. head is the pointer to the first item of the list
    template <class T> static void deleteItem(T*& head, T* item) {
        if (item == head) head = (T*)item->next();
        item->remove();
        delete item;
    }

    // Remove the items of a list that match. Without a listener, all items for the event match.
    // While listeners are being called, an item is only marked, because the loop that
    // calls the listeners may be at that item or about to move to it
    template <class T> static bool removeItems(T*& head, uint32_t event, Listener* listener, bool anyListener, bool busy) {
        bool marked = false;
        T* item = head;
        while (item) {
            T* next = (T*)item->next();
            if ((item->event == event) && (anyListener || (item->listener == listener)) && !item->removed) {
                if (busy) {
                    item->removed = true;
                    marked = true;
                }
                else deleteItem(head, item);
            }
            item = next;
        }
        return marked;
    }

    // Delete the items of a list that were marked while listeners were being called
    template <class T> static void deleteMarked(T*& head) {
        T* item = head;
        while (item) {
            T* next = (T*)item->next();
            if (item->removed) deleteItem(head, item);
            item = next;
        }
    }

    Messenger::~Messenger() {
        while (_listeners) deleteItem(_listeners, _listeners);
        while (_timers) deleteItem(_timers, _timers);
    }

    /**
     * Add an event listener
     */
    void Messenger::addListener(uint32_t event, Listener* listener, void* callbackData) {
        ListenerItem* item = new ListenerItem(event, listener, callbackData);
        if (_listeners) _listeners->before(item);
        _listeners = item;
    }

    /**
     * Remove an event listener
     */
    void Messenger::removeListener(uint32_t event, Listener* listener) {
        if (removeItems(_listeners, event, listener, false, _busy > 0)) _marked = true;
    }

    /**
     * Remove all listeners for a specific event
     */
    void Messenger::removeListenersForEvent(uint32_t event) {
        if (removeItems(_listeners, event, (Listener*)0, true, _busy > 0)) _marked = true;
    }

    /**
     * Add a timer
     */
    void Messenger::addTimer(uint32_t event, float_t triggerTime, Listener* listener, void* callbackData) {
        TimerItem* item = new TimerItem(event, triggerTime, listener, callbackData);
        if (_timers) _timers->before(item);
        _timers = item;
    }

    /**
     * Remove a timer
     */
    void Messenger::removeTimer(uint32_t event, Listener* listener) {
        if (removeItems(_timers, event, listener, false, _busy > 0)) _marked = true;
    }

    /**
     * Remove all timers for a specific event
     */
    void Messenger::removeTimersForEvent(uint32_t event) {
        if (removeItems(_timers, event, (Listener*)0, true, _busy > 0)) _marked = true;
    }

    void Messenger::_endCalls() {
        _busy--;
        if (_busy || !_marked) return;
        _marked = false;
        deleteMarked(_listeners);
        deleteMarked(_timers);
    }

    /**
     * Trigger an event
     */
    void Messenger::sendMessage(uint32_t event) {
        // A listener can add and remove listeners and timers, and send messages. Until the
        // outermost call has finished, removed items stay in the lists and are only marked
        _busy++;
        for (ListenerItem* item = _listeners; item; item = item->next()) {
            if ((item->event != event) || item->removed) continue;
            // A listener that returns false is removed
            if (!item->listener->listen(event, item->messageData)) {
                item->removed = true;
                _marked = true;
            }
        }
        _endCalls();
    }

    /**
     * Update timers
     */
    void Messenger::update(float_t dt) {
        _busy++;
        for (TimerItem* item = _timers; item; item = (TimerItem*)item->next()) {
            if (item->removed) continue;
            item->currentTime += dt;
            if (item->currentTime < item->triggerTime) continue;
            // A listener that returns false is removed
            if (!item->listener->listen(item->event, item->messageData)) {
                item->removed = true;
                _marked = true;
            }
            else item->currentTime -= item->triggerTime;
        }
        _endCalls();
    }

} // namespace craft

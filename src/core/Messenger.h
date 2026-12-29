#pragma once

#include "Common.h"
#include "utils/LinkedList.h"

namespace craft {

    /**
     * Common events. 0-255 are reserved. Define any user events from 256 onward.
     */
    typedef enum {
        input_next = 1,	// Core input events
        input_previous = 2,
        input_back = 3,
        input_action = 4,

        input_up = 5,	// Secondary input events for movement
        input_down = 6,
        input_left = 7,
        input_right = 8,

        input_action1 = 4,	// Secondary input events for buttons/actions
        input_action2 = 9,
        input_action3 = 10,
        input_action4 = 11,

        input_select = 12,	// Specialised input events
        input_start = 13,
        input_key = 14,
        input_close = 15,
        input_quit = 16,

        action_save = 30,	// Common actions
        action_load = 31,
        action_reset = 32,
        action_home = 33,
        action_end = 34,
        action_pgup = 35,
        action_pgdn = 36,

        action_play = 50,	// Media actions (also see action_home, action_end)
        action_stop = 51,
        action_pause = 51,
        action_rewind = 52,
        action_fastforward = 53,

        update_all = 60,	// Update events
        update_render = 61,

        gui_menuitem_selected = 70		// Gui events
    } Event;

    /**
     * @brief An object that listens for events sent by a Messenger.
     *
     * Inherit from this class to be able to listen for events.
     */
    class Listener {
    public:
        /**
         * Called when a message is sent to the listener. If the listen method
         * returns false, the listener is removed. If it returns true, the the
         * listener remains in place.
         * @param  event       The event of the message
         * @param  messageData Any user message data that was registered with the messenger
         * @return             Keep the listener?
         */
        virtual bool listen(uint32_t event, void* messageData) { return true; }
    };

    /**
     * @brief A Listener that calls a callback function when it receives an event.
     *
     * Example usage:
     * @code
     * // Define the callback function
     * bool handleTheEvent( uint32_t event, void* data ) {
     * 		// Do something
     * 		Serial.printf("Event received. The event is %l.\n", event );
     *
     * 		// Continue to listen to events
     * 		return true;
     * }
     *
     * // Create the listener
     * CallbackListener* listener = new CallbackListener( handleTheEvent );
     *
     * // Add the listener to listen for the "action_play" event
     * messenger->addListener( Event::action_play, listener );
     * @endcode
     */
    class CallbackListener : public Listener {
    public:
        /**
         * @brief Construct a new Callback Listener object
         *
         * @param callback The callback function to trigger when the event is received
         */
        CallbackListener(bool(*callback)(uint32_t event, void* data)) {
            this->callback = callback;
        }

        /**
         * The callback listener that is triggered when the event is received
         */
        bool(*callback)(uint32_t event, void* data);

        /**
         * @brief This method is called when the event is fired. It will trigger the callback.
         *
         * @param event The event that was received
         * @param messageData Any message data passed through with the event
         * @return bool True to continue to listen for events, false to remove this listener
         */
        bool listen(uint32_t event, void* messageData) {
            if (this->callback) return this->callback(event, messageData);
            return true;
        }
    };

    /**
     * @brief One entry in a Messenger's linked list of listeners: an event, a listener and its message data.
     */
    class ListenerItem : public LinkedList<ListenerItem> {
    public:
        /**
         * @brief Construct a new Listener Item object
         *
         * @param event The event that the listener is listening for
         * @param listener The listener
         * @param messageData The data to pass to the listener with the event
         */
        ListenerItem(uint32_t event, Listener* listener, void* messageData);

        /**
         * The event that the listener is listening for
         */
        uint32_t event;

        /**
         * The listener whose listen method is called
         */
        Listener* listener;

        /**
         * The data that is passed to the listen method
         */
        void* messageData;

        /**
         * True if the entry was removed while listeners were being called. Such an entry
         * is not called any more, and Messenger deletes it when the calls have finished
         */
        bool removed = false;
    };

    /**
     * @brief One entry in a Messenger's linked list of timers. Its listener is called each time the trigger time has passed.
     */
    class TimerItem : public ListenerItem {
    public:
        /**
         * @brief Construct a new Timer Item object
         *
         * @param event The event that is passed to the listener
         * @param triggerTime The time between calls to the listener, in the units of the time passed to Messenger::update (App passes seconds)
         * @param listener The listener
         * @param messageData The data to pass to the listener with the event
         */
        TimerItem(uint32_t event, float_t triggerTime, Listener* listener, void* messageData);

        /**
         * The time between calls to the listener
         */
        float_t triggerTime;

        /**
         * The time accumulated since the listener was last called
         */
        float_t currentTime;
    };

    /**
     * @brief Sends events to the listeners that are registered for them, and runs timers.
     *
     * The listen method is called on the Listener
     * when an event it is interested in is fired.
     *
     * A listener can call any method of the Messenger from its listen method:
     * it can add and remove listeners and timers, itself included, and send
     * messages. A listener or timer that is added during a message is first
     * called for the next message or update. One that is removed is not called
     * again, also not for the message that is being sent.
     *
     * The Messenger does not delete the Listener objects.
     */
    class Messenger {

    public:
        ~Messenger();

        /**
         * Add an event listener
         */
        void addListener(uint32_t event, Listener* listener, void* messageData = 0);

        /**
         * Remove an event listener
         */
        void removeListener(uint32_t event, Listener* listener);

        /**
         * Remove all listeners for a specific event
         */
        void removeListenersForEvent(uint32_t event);

        /**
         * Add a timer
         */
        void addTimer(uint32_t event, float_t triggerTime, Listener* listener, void* messageData = 0);

        /**
         * Remove a timer
         */
        void removeTimer(uint32_t event, Listener* listener);

        /**
         * Remove all timers for a specific event
         */
        void removeTimersForEvent(uint32_t event);

        /**
         * Trigger an message. This calls the Listener::listen method on the listener. If the method
         * returns true, the listener remains in place. If the method returns false, the listener
         * is removed.
         * Events 0-255 are reserved. Events >255 are user events
         */
        void sendMessage(uint32_t event);

        /**
         * Update the messenger to check for timers
         * @param dt Time since last call in seconds
         */
        void update(float_t dt);

    private:

        /**
         * List of listeners
         */
        ListenerItem* _listeners = 0;

        /**
         * List of timers
         */
        TimerItem* _timers = 0;

        /**
         * The number of sendMessage and update calls that are calling listeners now (a listener can send a message)
         */
        uint8_t _busy = 0;

        /**
         * Whether an entry was marked as removed while listeners were being called
         */
        bool _marked = false;

        /**
         * End a sendMessage or update call: after the outermost one, delete the entries that were marked
         */
        void _endCalls();

    };

} // namespace craft

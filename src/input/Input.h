#pragma once

#include "display/Messenger.h"

namespace craft {

    /**
     * @brief The preset input modes that can be passed to Input::setMode
     *
     * The description of each mode lists the pins (p1 to p6) that setMode expects.
     */
    enum class InputType {

        /**
         * ONE BUTTON mode
         * 		B1: p1
         * 			Click: Next/Down
         * 		  	Dbl-click: Select/Action
         * 		   	Long press: Back
         */
        button1 = 1,

        /**
         * THREE BUTTON mode
         * 		B1: p1
         * 			Click: Next/Down
         * 		B2: p2
         * 			Click: Previous/Up
         * 		B3: p3
         * 			Click: Select/Action
         * 			Long press: Back
         */
         button3 = 3,

         /**
          * D-PAD + ONE BUTTON mode
          * 		D1: p1
          * 			Click: Previous/Up
          * 			Long press: Repeat
          * 		D2: p2
          * 			Click: Next/Down
          * 			Long press: Repeat
          * 	  	D3: p3
          * 	  		Click: Left
          * 	  		Long press: Repeat
          * 	  	D4: p4
          * 	  		Click: Right
          * 	  		Long press: Repeat
          * 		B1: p5
          * 			Click: Select/Action
          * 			Long press: Back
          */
          dpad1 = 5,

          /**
           * D-PAD + TWO BUTTON mode
           * 		D1: p1
           * 			Click: Previous/Up
           * 			Long press: Repeat
           * 		D2: p2
           * 			Click: Next/Down
           * 			Long press: Repeat
           * 	  	D3: p3
           * 	  		Click: Left
           * 	  		Long press: Repeat
           * 	  	D4: p4
           * 	  		Click: Right
           * 	  		Long press: Repeat
           * 		B1: p5
           * 			Click: Select/Action
           * 		B2: p6
           * 			Click: Back
           */
           dpad2 = 6,

           /**
            * ANALOGUE JOY + ONE BUTTON mode (i.e. Joystick + 1 button)
            * This could be an analogue joystick and a seperate button, or a
            * stick that can also be depressed as a button.
            * 		J1: p1
            * 			Click: Previous/Up
            * 			Long press: Repeat
            * 		J2: p2
            * 			Click: Next/Down
            * 			Long press: Repeat
            * 	  	J3: p3
            * 	  		Click: Left
            * 	  		Long press: Repeat
            * 	  	J4: p4
            * 	  		Click: Right
            * 	  		Long press: Repeat
            * 		B1: p5
            * 			Click: Select/Action
            * 			Long press: Back
            */
            joy1 = 7,

            /**
             * ANALOGUE JOY + TWO BUTTON mode (i.e. Joystick + 2 button)
             * 		J1: p1
             * 			Click: Previous/Up
             * 			Long press: Repeat
             * 		J2: p2
             * 			Click: Next/Down
             * 			Long press: Repeat
             * 	  	J3: p3
             * 	  		Click: Left
             * 	  		Long press: Repeat
             * 	  	J4: p4
             * 	  		Click: Right
             * 	  		Long press: Repeat
             * 		B1: p5
             * 			Click: Select/Action
             * 		B2: p6
             * 			Click: Back
             */
             joy2 = 8

    };

    /**
     * @brief The actions of a button or analogue input that can be mapped to an event
     */
    enum class ClickType {
        none = 0, ///< No action. In Input::unmap this means all click types

        // Normal digital button actions
        click = 1, ///< Short click and release
        dbl_click = 2, ///< Two quick clicks in succession
        press = 3, ///< XXX A longer press and release (not common. See hold)
        hold = 4, ///< Hold down
        click_press = 5, ///< XXX A quick click then a longer press and release (not common. See click_hold)
        click_hold = 6, ///< A quick click, then hold down

        // Other digital button actions
        down = 10, ///< Any time a button goes from off to on
        up = 11, ///< Any time a button goes on to off

        // Normal analogue actions
        move = 20, ///< For analogue inputs, this is any movement over the threshhold
        move_positive = 21, ///< For analogue inputs, this is any positive movement over over the threshhold
        move_negative = 22, ///< For analogue inputs, this is any negative movement over over the threshhold

        // Other analogue actions
        release = 30  ///< For analogue inputs, this is a return to neutral

    };

    /**
     * @brief The electrical type of an input pin
     */
    enum class PinType {
        digital, ///< Digital. The button is down when the pin reads HIGH
        digitalNC, ///< Digital. The button is down when the pin reads LOW
        analog, ///< Analogue, 0=off, >0 is on
        analog_mid  ///< Analogue, middle=off, away from middle is on (+ve and -ve)
    };

    /**
     * @brief A pin number
     */
    typedef uint8_t pin;

    /**
     * @brief The states of a digital pin while Input::update detects clicks, presses and holds
     */
    enum class PinState {
        psRest, 					///< Resting state
        psDown1DB,					///< Button down, debounce period
        psDown1,					///< Down
        psUp1DB,					///< Button up, debounce period
        psUp1,						///< Up after debounce
        psPress1DB,					///< Button up after press, debounce period
        psDown2DB,					///< Button down second time, debounce period
        psDown2,					///< Down second time
        psUp2DB,					///< Button up, debounce period
        psPress2DB,					///< Button up after second press, debounce period
        psHold,						///< Hold button down (first or second click)
        psLastDB,					///< Button up, debounce period. Rest after
    };

    /**
     * @brief A mapping from one click type on a pin to an event
     */
    typedef struct InputMapS {
        ClickType clickType; ///< The click type that sends the event
        uint32_t event; ///< The event that is sent through the Messenger
        uint16_t threshhold; ///< Threshhold for an analogue pin, as passed to Input::map
        struct InputMapS* next; ///< The next mapping of the same pin, or null
    } InputMap;

    /**
     * @brief A pin that Input reads, with its current state and its mappings
     */
    typedef struct InputPinS {
        uint8_t pin; ///< The pin number
        PinType pinType; ///< The electrical type of the pin
        PinState state; ///< The current state of click detection
        float_t time; ///< Seconds counted in the current state
        float_t downTime;   ///< How long the button was down when a release was first read
        InputMap* mappings; ///< The first mapping of this pin, or null
        struct InputPinS* next; ///< The next pin, or null
    } InputPin;

    /**
     * @brief Reads input pins and sends an event when a mapped button action occurs
     *
     * Each mapped pin is read in update(). Clicks, double clicks, presses and holds
     * are detected from how long the pin stays in each state, and the event of each
     * matching mapping is sent through the Messenger.
     */
    class Input {

    public:

        /**
         * Seconds to wait after a pin changes before the pin is read again to confirm the change
         */
        static constexpr float_t TIME_DEBOUNCE = 0.03f;

        /**
         * Seconds. A button released after less than this time is a click. Otherwise it is a press
         */
        static constexpr float_t TIME_PRESS = 0.6f;

        /**
         * Seconds that a button must stay down to be a hold
         */
        static constexpr float_t TIME_HOLD = 0.6f;

        /**
         * Seconds after a button is released in which a second push starts a double click.
         * If there is no second push in this time, a click is sent
         */
        static constexpr float_t TIME_DBLCLICK = 0.2f;

        /**
         * Constructor
         * @param messenger The messenger that the input events are sent through
         */
        Input(Messenger* messenger);

        /**
         * Sets the input mode to one of the preset modes. Additional mappings can be added
         * as well, or instead of, setting the mode. See the definition for InputType for the
         * pins that should be specified when calling this method.
         * @param mode 		The input mode
         * @param p1 		First pin of the mode (see InputType)
         * @param p2 		Second pin of the mode, if the mode has one
         * @param p3 		Third pin of the mode, if the mode has one
         * @param p4 		Fourth pin of the mode, if the mode has one
         * @param p5 		Fifth pin of the mode, if the mode has one
         * @param p6 		Sixth pin of the mode, if the mode has one
         */
        void setMode(InputType mode, pin p1 = 0, pin p2 = 0, pin p3 = 0, pin p4 = 0, pin p5 = 0, pin p6 = 0);

        /**
         * Sets analogue joystick pins. These are mapped automatically to the events for
         * input_up, input_down, input_left and input_right with a thresshold of 50%.
         * @param up    Pin to use for up
         * @param down  Pin to use for down
         * @param left  Pin to use for left
         * @param right Pin to use for right
         */
        void setJoyPins(pin up, pin down, pin left, pin right);

        /**
         * Sets D-Pad pins. These are mapped automatically to the events for
         * input_up, input_down, input_left and input_right.
         * @param up    Pin to use for up
         * @param down  Pin to use for down
         * @param left  Pin to use for left
         * @param right Pin to use for right
         */
        void setDPadPins(pin up, pin down, pin left, pin right);

        /**
         * Map a specific pin to an input event. Multiple events can be mapped to the same pin, as long
         * as a different clickType is used for each. Examples:
         * 		map( 12, digital, click, input_select ); // Map a click on pin 12 to the 'select' event
         * 		map( 7, analog_mid, move, input_vaxis, 0.2 ); // Map analogue movement on pin 7 to the 'vertical axis' event after moving 20% from neutral
         * 		map( 16, digital, click, input_next );			// Map a click on pin 16 to 'next', AND
         * 		map( 16, digital, dbl_click, input_previous );	// Map a dbl-click on the same pin to 'previous'
         * @param  pin       	The pin to map
         * @param  pinType   	Digital or analogue pin type
         * @param  clickType 	The type of click
         * @param  event     	The event to fire
         * @param  threshhold   If the pin is analogue, the associated threshhold
         * @return           The input for chaining
         */
        Input* map(pin pin, PinType pinType, ClickType clickType, uint32_t event, uint16_t threshhold = 0);

        /**
         * Remove a pin mapping from a pin.
         * @param  	pin 		The pin to unmap
         * @param 	clickType 	The click type to unmap. If ClickType::none will unmap all clickTypes for pin
         * @return     The input for chaining
         */
        Input* unmap(pin pin, ClickType clickType = craft::ClickType::none);

        /**
         * Remove all pin mappings
         * @return     The input for chaining
         */
        Input* unmapAll();

        /**
         * Set the active state of the Input object. If false will not fire input events, but will
         * still process pins when update() is called.
         * @param 	state 	true if active, false if not active
         */
        void setActive(bool state);

        /**
         * Update inputs: read each mapped pin and send the events of the actions that are detected
         * @param dt Seconds since the previous call
         */
        void update(float_t dt);

    protected:

        /**
         * Active flag
         */
        bool _active = true;

        /**
         * This listener for firing input events
         */
        Messenger* _messenger = 0;

        /**
         * The current input mode
         */
        InputType _mode;

        /**
         * Listening pins
         */
        InputPin* _pins = 0;

    };

} // namespace craft

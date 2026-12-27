#pragma once

#include "display/Messenger.h"
#include "input/InputDevice.h"

namespace craft {

    /**
     * @brief The actions of a button or an axis that can be mapped to an event
     */
    enum class ClickType {
        none = 0, ///< No action. In Input::unmapEvent and unmapAxisEvent this means all click types

        // Normal button actions
        click = 1, ///< Short click and release
        dbl_click = 2, ///< Two quick clicks in succession
        press = 3, ///< XXX A longer press and release (not common. See hold)
        hold = 4, ///< Hold down
        click_press = 5, ///< XXX A quick click then a longer press and release (not common. See click_hold)
        click_hold = 6, ///< A quick click, then hold down

        // Other button actions
        down = 10, ///< Any time a button goes from off to on
        up = 11, ///< Any time a button goes on to off

        // Axis actions
        move = 20, ///< The axis moves further from its centre than the threshold, in either direction
        move_positive = 21, ///< The axis moves past the threshold in the positive direction
        move_negative = 22, ///< The axis moves past the threshold in the negative direction
        release = 30  ///< The axis returns to inside the threshold
    };

    /**
     * @brief The states of a button while Input::update detects clicks, presses and holds
     */
    enum class ButtonState {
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
     * @brief A mapping from one action of a button or axis to an event
     */
    struct InputEventMap {
        ClickType clickType; ///< The action that sends the event
        uint32_t event; ///< The event that is sent through the Messenger
        float_t threshold; ///< For an axis: the distance from the centre, 0.0 to 1.0
        bool past; ///< For an axis: whether the axis was past the threshold at the last update
        InputEventMap* next; ///< The next mapping of the same button or axis, or null
    };

    /**
     * @brief One output of a device that supplies a button, an axis or a motion input
     */
    struct InputSource {
        InputDevice* device; ///< The device
        uint8_t output; ///< The number of the output of the device
        InputSource* next; ///< The next source of the same identifier, or null
    };

    /**
     * @brief A button of Input, with its sources, its state and its event mappings
     */
    struct InputButton {
        InputSource* sources; ///< The device outputs that supply this button
        InputEventMap* events; ///< The first event mapping, or null
        ButtonState state; ///< The current state of click detection
        float_t time; ///< Seconds counted in the current state
        float_t downTime; ///< How long the button was down when a release was first read
        bool down; ///< Whether the button is down, after debouncing
    };

    /**
     * @brief An axis of Input, with its sources, its dead zone and its event mappings
     */
    struct InputAxis {
        InputSource* sources; ///< The device outputs that supply this axis
        InputEventMap* events; ///< The first event mapping, or null
        int16_t raw; ///< The value read at the last update: 0 at rest, -32767 and 32767 at the ends
        float_t deadZone; ///< Part of the travel around the centre that reads as 0
    };

    /**
     * @brief A motion input of Input, with its sources and the movement not yet cleared
     */
    struct InputMotion {
        InputSource* sources; ///< The device outputs that supply this motion input
        int32_t dx; ///< Counts moved in x since the last clear
        int32_t dy; ///< Counts moved in y since the last clear
    };

    /**
     * @brief Reads input devices and gives their values to the sketch
     *
     * Values come from devices (InputDevice): a button or a joystick on the
     * processor's pins (input/PinInput.h), or an adapter from
     * extras/adapters/input. A sketch adds each device with addDevice, and then
     * connects the device's outputs to identifiers that the sketch chooses, most
     * simply with an enum of its own:
     *
     *      enum Axes : uint8_t { moveX, moveY };
     *      enum Buttons : uint8_t { fire };
     *
     *      InputDevice* stick = app->input->addDevice(new PinJoystick(38, 39, 37));
     *      app->input->mapAxis(moveX, stick, 0);
     *      app->input->mapAxis(moveY, stick, 1);
     *      app->input->mapButton(fire, stick, 0);
     *
     * There are three kinds of identifier, each numbered separately from 0:
     *   - An axis is a position. axis() returns -1.0 to 1.0, and 0 at rest. The
     *     device corrects for its hardware (rest position, travel, direction);
     *     Input adds a dead zone around the rest position.
     *   - A motion input is a movement (a trackball, a mouse). motion() returns
     *     the counts moved since the movement was last cleared.
     *   - A button is down or up. Clicks, double clicks and holds are detected
     *     from how long it stays in each state.
     * The code that uses a value needs only the identifier, so the device behind
     * it can be exchanged without other changes.
     *
     * An action of a button or of an axis can also send an event through the
     * Messenger: see mapEvent and mapAxisEvent.
     */
    class Input {

    public:

        /**
         * Seconds to wait after a button changes before it is read again to confirm the change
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
         * Destructor. It does not delete the devices
         */
        ~Input();

        /**
         * @brief Add a device. Its begin() is called, and from then on its update() on every update
         *
         * Input does not delete the device.
         *
         * @param device The device
         * @return The same device, for the calls that map its outputs
         */
        InputDevice* addDevice(InputDevice* device);

        /**
         * @brief Remove a device and every mapping of its outputs
         * @param device The device. It is not deleted
         */
        void removeDevice(InputDevice* device);

        /**
         * @brief Connect an axis output of a device to an axis identifier
         *
         * More than one output can be mapped to one identifier (for example a
         * stick and a D-pad): the one that is furthest from its rest position is
         * used. Each device calibrates its own axes, so they need not agree.
         *
         * @param id        The identifier, 0 to CRAFTMICRO_INPUT_AXES - 1
         * @param device    A device that was added with addDevice
         * @param output    The number of the axis output of the device
         * @return false if the identifier is out of range
         */
        bool mapAxis(uint8_t id, InputDevice* device, uint8_t output = 0);

        /**
         * @brief Connect a motion output of a device to a motion identifier
         *
         * If more than one output is mapped to one identifier, their movements
         * are added.
         *
         * @param id        The identifier, 0 to CRAFTMICRO_INPUT_MOTIONS - 1
         * @param device    A device that was added with addDevice
         * @param output    The number of the motion output of the device
         * @return false if the identifier is out of range
         */
        bool mapMotion(uint8_t id, InputDevice* device, uint8_t output = 0);

        /**
         * @brief Connect a button output of a device to a button identifier
         *
         * If more than one output is mapped to one identifier, the button is
         * down while any of them is down.
         *
         * @param id        The identifier, 0 to CRAFTMICRO_INPUT_BUTTONS - 1
         * @param device    A device that was added with addDevice
         * @param output    The number of the button output of the device
         * @return false if the identifier is out of range
         */
        bool mapButton(uint8_t id, InputDevice* device, uint8_t output = 0);

        /**
         * @brief Remove the device outputs of an axis identifier. Its event mappings and dead zone stay
         */
        void unmapAxis(uint8_t id);

        /**
         * @brief Remove the device outputs of a motion identifier
         */
        void unmapMotion(uint8_t id);

        /**
         * @brief Remove the device outputs of a button identifier. Its event mappings stay
         */
        void unmapButton(uint8_t id);

        /**
         * @brief Send an event when a button does something
         *
         * More than one event can be mapped to a button, with a different click
         * type for each:
         *      mapEvent(fire, ClickType::click, Event::input_action);
         *      mapEvent(fire, ClickType::hold, Event::input_back);
         *
         * @param buttonId  The button identifier
         * @param clickType The action of the button
         * @param event     The event to send through the Messenger
         * @return false if the identifier is out of range
         */
        bool mapEvent(uint8_t buttonId, ClickType clickType, uint32_t event);

        /**
         * @brief Remove event mappings of a button
         * @param buttonId  The button identifier
         * @param clickType The action to remove. ClickType::none removes all of them
         */
        void unmapEvent(uint8_t buttonId, ClickType clickType = ClickType::none);

        /**
         * @brief Send an event when an axis passes a threshold
         *
         * This makes an axis usable as buttons, for example to step through a menu:
         *      mapAxisEvent(moveY, ClickType::move_negative, Event::input_up);
         *      mapAxisEvent(moveY, ClickType::move_positive, Event::input_down);
         * The event is sent once each time the axis passes the threshold. The
         * axis must return to four fifths of the threshold before it is sent again.
         *
         * @param axisId    The axis identifier
         * @param clickType ClickType::move, move_positive, move_negative or release
         * @param event     The event to send through the Messenger
         * @param threshold The distance from the centre, 0.0 to 1.0, as axis() returns it
         * @return false if the identifier is out of range
         */
        bool mapAxisEvent(uint8_t axisId, ClickType clickType, uint32_t event, float_t threshold = 0.5f);

        /**
         * @brief Remove event mappings of an axis
         * @param axisId    The axis identifier
         * @param clickType The action to remove. ClickType::none removes all of them
         */
        void unmapAxisEvent(uint8_t axisId, ClickType clickType = ClickType::none);

        /**
         * @brief Remove every mapping of device outputs and of events. The devices stay
         */
        void unmapAll();

        /**
         * @brief The position of an axis
         *
         * The dead zone is taken out and the rest of the travel is spread over
         * the whole range, so the value rises from 0 at the edge of the dead zone.
         *
         * @param id The axis identifier
         * @return float_t -1.0 to 1.0, and 0 at rest
         */
        float_t axis(uint8_t id);

        /**
         * @brief The position of an axis as its device gives it, before the dead zone
         * @param id The axis identifier
         * @return int16_t 0 at rest, -32767 at one end and 32767 at the other
         */
        int16_t axisRaw(uint8_t id);

        /**
         * @brief Set the dead zone of an axis. Without this call it is 0.1
         * @param id        The axis identifier
         * @param deadZone  Part of the travel around the rest position that reads as 0 (0.0 to 0.95)
         */
        void axisDeadZone(uint8_t id, float_t deadZone);

        /**
         * @brief The dead zone of an axis
         * @param id The axis identifier
         */
        float_t axisDeadZone(uint8_t id);

        /**
         * @brief The movement of a motion input since it was last cleared
         *
         * The movement is added up until it is cleared, so code that runs at any
         * rate receives all of it.
         *
         * @param id    The motion identifier
         * @param dx    (out) Counts moved in x. Right is positive
         * @param dy    (out) Counts moved in y. Down is positive
         * @param clear true to set the movement back to zero after it is read
         * @return true if there was any movement
         */
        bool motion(uint8_t id, int32_t& dx, int32_t& dy, bool clear = true);

        /**
         * @brief Set the movement of a motion input back to zero
         * @param id The motion identifier
         */
        void clearMotion(uint8_t id);

        /**
         * @brief Whether a button is down, after debouncing
         * @param id The button identifier
         */
        bool button(uint8_t id);

        /**
         * Set the active state of the Input object. If false will not fire input events, but will
         * still read the devices when update() is called.
         * @param 	state 	true if active, false if not active
         */
        void active(bool state);

        /**
         * @brief Whether the Input object sends input events
         */
        bool active();

        /**
         * Update inputs: read the devices and send the events of the actions that are detected
         * @param dt Seconds since the previous call
         */
        void update(float_t dt);

    protected:

        /**
         * An entry of the list of devices
         */
        struct DeviceNode {
            InputDevice* device;
            DeviceNode* next;
        };

        /**
         * Active flag
         */
        bool _active = true;

        /**
         * This listener for firing input events
         */
        Messenger* _messenger = 0;

        /**
         * The devices, in the order of their update
         */
        DeviceNode* _devices = 0;

        InputAxis _axes[CRAFTMICRO_INPUT_AXES];
        InputMotion _motions[CRAFTMICRO_INPUT_MOTIONS];
        InputButton _buttons[CRAFTMICRO_INPUT_BUTTONS];

        // Add a device output to a list of sources
        void _addSource(InputSource*& list, InputDevice* device, uint8_t output);
        // Remove the sources of one device from a list, or all of them if device is null
        void _removeSources(InputSource*& list, InputDevice* device);
        // Remove event mappings of one click type from a list, or all if clickType is none
        void _removeEvents(InputEventMap*& list, ClickType clickType);
        // Add an event mapping to a list, in place of one with the same click type
        void _addEvent(InputEventMap*& list, ClickType clickType, uint32_t event, float_t threshold);
        // Read the sources of an axis and return the value furthest from rest
        int16_t _readAxis(InputAxis* a);
        // The value of an axis from its last raw value, with the dead zone taken out
        float_t _axisValue(InputAxis* a);
        // Advance the click detection of a button. Returns the action detected, or none
        ClickType _updateButton(InputButton* b, bool down, float_t dt);

    };

} // namespace craft

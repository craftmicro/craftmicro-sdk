#pragma once

#include "core/Messenger.h"
#include "input/InputDevice.h"
#include "utils/LinkedList.h"

namespace craft {

    /**
     * @brief The actions of a button that can be mapped to an event
     */
    enum class ClickType {
        none = 0, ///< No action. In Input::unmapEvent this means all click types

        // Normal button actions
        click = 1, ///< Short click and release
        dbl_click = 2, ///< Two quick clicks in succession
        press = 3, ///< XXX A longer press and release (not common. See hold)
        hold = 4, ///< Hold down
        click_press = 5, ///< XXX A quick click then a longer press and release (not common. See click_hold)
        click_hold = 6, ///< A quick click, then hold down

        // Other button actions
        down = 10, ///< Any time a button goes from off to on
        up = 11 ///< Any time a button goes on to off
    };

    /**
     * @brief The actions of an axis or a motion input that can be mapped to an event
     *
     * For an axis the action is passing a threshold. For a motion input it is
     * moving a number of counts (Input::mapMotionEvent), and there is no release.
     */
    enum class MoveType {
        none = 0, ///< No action. In Input::unmapAxisEvent this means all move types
        move = 1, ///< The axis moves further from its centre than the threshold, in either direction
        move_positive = 2, ///< The axis moves past the threshold in the positive direction
        move_negative = 3, ///< The axis moves past the threshold in the negative direction
        release = 4 ///< The axis returns to inside the threshold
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
     * @brief A mapping from one action of a button to an event
     */
    struct InputEventMap {
        ClickType clickType; ///< The action that sends the event
        uint32_t event; ///< The event that is sent through the Messenger
        InputEventMap* next; ///< The next mapping of the same button, or null
    };

    /**
     * @brief A mapping from one action of an axis to an event
     */
    struct InputAxisEventMap {
        MoveType moveType; ///< The action that sends the event
        uint32_t event; ///< The event that is sent through the Messenger
        float_t threshold; ///< The distance from the centre, 0.0 to 1.0
        float_t repeatTime; ///< Seconds until the event is next repeated, while the axis is past the threshold
        bool past; ///< Whether the axis was past the threshold at the last update
        InputAxisEventMap* next; ///< The next mapping of the same axis, or null
    };

    /**
     * @brief A mapping from movement of a motion input to an event
     */
    struct InputMotionEventMap {
        MoveType moveType; ///< The direction that sends the event: move, move_positive or move_negative
        uint32_t event; ///< The event that is sent through the Messenger
        int32_t counts; ///< The counts of movement for one event, 1 or more
        int32_t moved; ///< Counts moved in the direction of the mapping that have not sent an event yet
        InputMotionEventMap* next; ///< The next mapping of the same motion input, or null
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
     *
     * Input keeps its buttons, axes and motion inputs in three linked lists,
     * and makes an entry when an identifier is first mapped.
     */
    class InputButton : public LinkedList<InputButton> {
    public:
        uint8_t id = 0; ///< The identifier that the sketch gave to the button
        InputSource* sources = 0; ///< The device outputs that supply this button
        InputEventMap* events = 0; ///< The first event mapping, or null
        ButtonState state = ButtonState::psRest; ///< The current state of click detection
        float_t time = 0; ///< Seconds counted in the current state
        float_t downTime = 0; ///< How long the button was down when a release was first read
        bool down = false; ///< Whether the button is down, after debouncing
        bool key = false; ///< Whether all sources are keys (InputDevice::buttonIsKey): only down, click and up are sent
    };

    /**
     * @brief An axis of Input, with its sources and its event mappings
     */
    class InputAxis : public LinkedList<InputAxis> {
    public:
        uint8_t id = 0; ///< The identifier that the sketch gave to the axis
        InputSource* sources = 0; ///< The device outputs that supply this axis
        InputAxisEventMap* events = 0; ///< The first event mapping, or null
        float_t repeatPeriod = 0; ///< Seconds between repeats of the events while the axis stays past a threshold. 0: no repeat
        float_t firstRepeatPeriod = 0; ///< Seconds from an event to its first repeat
        int16_t raw = 0; ///< The value read at the last update: 0 at rest, -32767 and 32767 at the ends
    };

    /**
     * @brief A motion input of Input, with its sources, its event mappings and the movement not yet cleared
     */
    class InputMotion : public LinkedList<InputMotion> {
    public:
        uint8_t id = 0; ///< The identifier that the sketch gave to the motion input
        InputSource* sources = 0; ///< The device outputs that supply this motion input
        InputMotionEventMap* events = 0; ///< The first event mapping, or null
        int32_t counts = 0; ///< Counts moved since the last clear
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
     * There are three kinds of identifier, each numbered separately. An identifier
     * is any number from 0 to 254, and there is no limit on how many are used:
     *   - An axis is a position. axis() returns -1.0 to 1.0, and 0 at rest. The
     *     device corrects for its hardware (rest position, travel, direction)
     *     and applies its dead zone and sensitivity.
     *   - A motion input is a movement along one line (a rotary encoder, one
     *     direction of a trackball or a mouse). motion() returns the counts
     *     moved since the movement was last cleared.
     *   - A button is down or up. Clicks, double clicks and holds are detected
     *     from how long it stays in each state.
     * The code that uses a value needs only the identifier, so the device behind
     * it can be exchanged without other changes.
     *
     * An action of a button, of an axis or of a motion input can also send an
     * event through the Messenger: see mapEvent, mapAxisEvent and mapMotionEvent.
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
         * Unless mapStandardEvents is false, the device also maps its outputs
         * to the built-in input events in the usual way for its kind of
         * control (InputDevice::mapStandardEvents). For example, a direction
         * pad then sends Event::input_up, input_down, input_left and
         * input_right, and a sketch only has to listen for them. The device
         * takes unused identifiers from the highest number down for this, so
         * the sketch can still map the same outputs to identifiers of its own.
         *
         * Pass false if the sketch does not use the built-in events: the
         * device then uses no identifiers, and a direction pad's directions
         * stay normal buttons.
         *
         * Input does not delete the device.
         *
         * @param device            The device
         * @param mapStandardEvents true to map the device to the built-in input events
         * @return The same device, for the calls that map its outputs
         */
        InputDevice* addDevice(InputDevice* device, bool mapStandardEvents = true);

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
         * @param id        The identifier, 0 to 254
         * @param device    A device that was added with addDevice
         * @param output    The number of the axis output of the device
         * @return false if the identifier is 255, which is not a valid identifier
         */
        bool mapAxis(uint8_t id, InputDevice* device, uint8_t output = 0);

        /**
         * @brief Connect a motion output of a device to a motion identifier
         *
         * A motion output is a movement along one line. A trackball or a mouse
         * has two outputs, which the sketch maps to two identifiers:
         *      mapMotion(ballX, ball, 0);
         *      mapMotion(ballY, ball, 1);
         *
         * If more than one output is mapped to one identifier, their movements
         * are added.
         * One output can be mapped to more than one identifier: each of them
         * receives the movement, and each is cleared separately.
         *
         * @param id        The identifier, 0 to 254
         * @param device    A device that was added with addDevice
         * @param output    The number of the motion output of the device
         * @return false if the identifier is 255, which is not a valid identifier
         */
        bool mapMotion(uint8_t id, InputDevice* device, uint8_t output = 0);

        /**
         * @brief Connect a button output of a device to a button identifier
         *
         * If more than one output is mapped to one identifier, the button is
         * down while any of them is down.
         *
         * If every output of the identifier is a key (for example a PinKey),
         * the identifier is a key: it has only the actions down, click and up,
         * and the click is sent when it goes down. See PinKey.
         *
         * @param id        The identifier, 0 to 254
         * @param device    A device that was added with addDevice
         * @param output    The number of the button output of the device
         * @return false if the identifier is 255, which is not a valid identifier
         */
        bool mapButton(uint8_t id, InputDevice* device, uint8_t output = 0);

        /**
         * @brief A button identifier that has no device outputs and no event mappings
         *
         * The highest free number is returned, so that it does not meet the
         * identifiers of a sketch that numbers its own from 0.
         * InputDevice::mapStandardEvents uses it.
         *
         * @return The identifier, or 255 if all are in use
         */
        uint8_t unusedButton();

        /**
         * @brief An axis identifier that has no device outputs and no event mappings
         * @return The highest free identifier, or 255 if all are in use
         */
        uint8_t unusedAxis();

        /**
         * @brief A motion identifier that has no device outputs and no event mappings
         * @return The highest free identifier, or 255 if all are in use
         */
        uint8_t unusedMotion();

        /**
         * @brief Remove the device outputs of an axis identifier. Its event mappings stay
         */
        void unmapAxis(uint8_t id);

        /**
         * @brief Remove the device outputs of a motion identifier. Its event mappings stay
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
         * @return false if the identifier is 255, which is not a valid identifier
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
         *      mapAxisEvent(moveY, MoveType::move_negative, Event::input_up);
         *      mapAxisEvent(moveY, MoveType::move_positive, Event::input_down);
         * The event is sent once each time the axis passes the threshold. The
         * axis must return to four fifths of the threshold before it is sent again,
         * unless the axis has a repeat.
         *
         * The two repeat parameters are a short way to call axisEventRepeat.
         * The repeat belongs to the axis and not to one mapping: if more than
         * one call for an axis gives a repeat period, the last one is used for
         * all events of the axis.
         *      mapAxisEvent(moveY, MoveType::move_negative, Event::input_up, 0.5f, 0.2f, 0.5f);
         *
         * @param axisId    The axis identifier
         * @param moveType  MoveType::move, move_positive, move_negative or release
         * @param event     The event to send through the Messenger
         * @param threshold The distance from the centre, 0.0 to 1.0, as axis() returns it
         * @param repeatPeriod      Seconds between repeats (see axisEventRepeat). 0 leaves the repeat of the axis as it is
         * @param firstRepeatPeriod Seconds to the first repeat. 0 is the same as repeatPeriod
         * @return false if the identifier is 255, which is not a valid identifier
         */
        bool mapAxisEvent(uint8_t axisId, MoveType moveType, uint32_t event, float_t threshold = 0.5f, float_t repeatPeriod = 0, float_t firstRepeatPeriod = 0);

        /**
         * @brief Remove event mappings of an axis. The repeat of the axis stays
         * @param axisId    The axis identifier
         * @param moveType  The action to remove. MoveType::none removes all of them
         */
        void unmapAxisEvent(uint8_t axisId, MoveType moveType = MoveType::none);

        /**
         * @brief Repeat the events of an axis while it stays past their threshold
         *
         * For example, a stick that is held up sends Event::input_up when it
         * passes the threshold, again after half a second, and then five times
         * per second:
         *      axisEventRepeat(moveY, 0.2f, 0.5f);
         * The repeat ends when the axis returns to four fifths of the
         * threshold. MoveType::release events are not repeated.
         *
         * @param axisId            The axis identifier
         * @param repeatPeriod      Seconds between repeats. 0 turns the repeat off
         * @param firstRepeatPeriod Seconds from the event to its first repeat. 0 is the same as repeatPeriod
         */
        void axisEventRepeat(uint8_t axisId, float_t repeatPeriod, float_t firstRepeatPeriod = 0);

        /**
         * @brief Send an event each time a motion input has moved a number of counts
         *
         * For example, a rotary encoder that steps through a menu, one item per detent:
         *      mapMotionEvent(dial, MoveType::move_positive, Event::input_next);
         *      mapMotionEvent(dial, MoveType::move_negative, Event::input_previous);
         * A trackball gives many counts for a small movement, so it needs a
         * larger number of counts per event:
         *      mapMotionEvent(ballY, MoveType::move_positive, Event::input_down, 40);
         *
         * The event is sent once for every `counts` moved, so more than once in
         * one update if the control moved that far. Movement of less than
         * `counts` is kept for the next update. With move_positive or
         * move_negative, movement in the other direction first takes away what
         * was kept, and is otherwise ignored. The events do not depend on
         * motion() and clearMotion(): reading or clearing the movement does not
         * change them.
         *
         * While the Input object is not active, movement sends no events and
         * is not kept for them.
         *
         * @param motionId  The motion identifier
         * @param moveType  MoveType::move (either direction), move_positive or move_negative
         * @param event     The event to send through the Messenger
         * @param counts    The counts of movement for one event. Less than 1 is taken as 1
         * @return false if the identifier is 255, or the move type is none or release
         */
        bool mapMotionEvent(uint8_t motionId, MoveType moveType, uint32_t event, int32_t counts = 1);

        /**
         * @brief Remove event mappings of a motion input
         * @param motionId  The motion identifier
         * @param moveType  The direction to remove. MoveType::none removes all of them
         */
        void unmapMotionEvent(uint8_t motionId, MoveType moveType = MoveType::none);

        /**
         * @brief Remove every mapping of device outputs and of events. The devices stay
         */
        void unmapAll();

        /**
         * @brief The position of an axis
         *
         * The device has already applied its calibration: rest position,
         * travel, dead zone, sensitivity and direction.
         *
         * @param id The axis identifier
         * @return float_t -1.0 to 1.0, and 0 at rest
         */
        float_t axis(uint8_t id);

        /**
         * @brief The position of an axis as its device gives it, as an integer
         * @param id The axis identifier
         * @return int16_t 0 at rest, -32767 at one end and 32767 at the other
         */
        int16_t axisRaw(uint8_t id);

        /**
         * @brief The movement of a motion input since it was last cleared
         *
         * The movement is added up until it is cleared, so code that runs at any
         * rate receives all of it.
         *
         * @param id    The motion identifier
         * @param clear true to set the movement back to zero after it is read
         * @return int32_t Counts moved, positive or negative. 0 if there was no movement
         */
        int32_t motion(uint8_t id, bool clear = true);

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
         * @brief An entry of the list of devices
         */
        struct DeviceNode {
            InputDevice* device; ///< The device
            DeviceNode* next; ///< The next entry, or null
        };

        /**
         * Whether events are sent. While false, update() still reads the devices and keeps the
         * values of axes, motion inputs and buttons current, but sends no events
         */
        bool _active = true;

        /**
         * The messenger that the mapped events are sent through
         */
        Messenger* _messenger = 0;

        /**
         * The devices, in the order in which they were added. They are updated in this order
         */
        DeviceNode* _devices = 0;

        /**
         * The axes that have been mapped, as a linked list. The entry made last is first
         */
        InputAxis* _axes = 0;

        /**
         * The motion inputs that have been mapped, as a linked list. The entry made last is first
         */
        InputMotion* _motions = 0;

        /**
         * The buttons that have been mapped, as a linked list. The entry made last is first
         */
        InputButton* _buttons = 0;

        /**
         * @brief Find the entry of an axis identifier
         * @param id        The identifier
         * @param create    true: if there is no entry, make one and put it first in the list
         * @return The entry, or null if there is none and create is false
         */
        InputAxis* _findAxis(uint8_t id, bool create);

        /**
         * @brief Find the entry of a motion identifier
         * @param id        The identifier
         * @param create    true: if there is no entry, make one and put it first in the list
         * @return The entry, or null if there is none and create is false
         */
        InputMotion* _findMotion(uint8_t id, bool create);

        /**
         * @brief Find the entry of a button identifier
         * @param id        The identifier
         * @param create    true: if there is no entry, make one and put it first in the list
         * @return The entry, or null if there is none and create is false
         */
        InputButton* _findButton(uint8_t id, bool create);

        /**
         * @brief Add a device output to the end of a list of sources
         *
         * Nothing is added if the list already has this output of this device.
         *
         * @param list      The first source of an axis, a motion input or a button. Changed if the list was empty
         * @param device    The device
         * @param output    The number of the output on the device
         */
        void _addSource(InputSource*& list, InputDevice* device, uint8_t output);

        /**
         * @brief Remove and delete the sources of one device from a list
         * @param list      The first source of an axis, a motion input or a button. Changed if the first source is removed
         * @param device    The device, or null to remove all sources
         */
        void _removeSources(InputSource*& list, InputDevice* device);

        /**
         * @brief Remove and delete the event mappings of one click type from the list of a button
         * @param list      The first event mapping of the button. Changed if the first mapping is removed
         * @param clickType The click type, or ClickType::none to remove all mappings
         */
        void _removeEvents(InputEventMap*& list, ClickType clickType);

        /**
         * @brief Add an event mapping at the start of the list of a button
         *
         * A mapping that the list already has for this click type is removed
         * first, so a click type sends one event.
         *
         * @param list      The first event mapping of the button. Changed to the new mapping
         * @param clickType The action of the button that sends the event
         * @param event     The event to send
         */
        void _addEvent(InputEventMap*& list, ClickType clickType, uint32_t event);

        /**
         * @brief Remove and delete the event mappings of one move type from the list of an axis
         * @param list      The first event mapping of the axis. Changed if the first mapping is removed
         * @param moveType  The move type, or MoveType::none to remove all mappings
         */
        void _removeAxisEvents(InputAxisEventMap*& list, MoveType moveType);

        /**
         * @brief Remove and delete the event mappings of one move type from the list of a motion input
         * @param list      The first event mapping of the motion input. Changed if the first mapping is removed
         * @param moveType  The move type, or MoveType::none to remove all mappings
         */
        void _removeMotionEvents(InputMotionEventMap*& list, MoveType moveType);

        /**
         * @brief Add an event mapping at the start of the list of an axis
         *
         * A mapping that the list already has for this move type is removed
         * first, so a move type sends one event. The new mapping starts as
         * not past its threshold.
         *
         * @param list      The first event mapping of the axis. Changed to the new mapping
         * @param moveType  The movement of the axis that sends the event
         * @param event     The event to send
         * @param threshold How far from rest the axis must be, 0.0 to 1.0
         */
        void _addAxisEvent(InputAxisEventMap*& list, MoveType moveType, uint32_t event, float_t threshold);

        /**
         * @brief Read all sources of an axis
         * @param a The axis
         * @return The value of the source that is furthest from rest (the first one, if several are equally far).
         *         The value that the axis had before, if it has no sources
         */
        int16_t _readAxis(InputAxis* a);

        /**
         * @brief Convert the raw value that an axis had at the last update
         * @param a The axis
         * @return -1.0 to 1.0, with 0 at rest
         */
        float_t _axisValue(InputAxis* a);

        /**
         * @brief Set InputButton::key from the sources of a button
         *
         * The button is a key if it has at least one source and all of its
         * sources are keys (InputDevice::buttonIsKey). It is called after
         * every change to the sources. If the button changes between key and
         * normal button, its click detection starts again from a released button.
         *
         * @param b The button
         */
        void _updateIsKey(InputButton* b);

        /**
         * @brief Advance the debouncing and click detection of a button by one update
         *
         * It is not used for a button that is a key.
         *
         * @param b     The button
         * @param down  Whether any source of the button reads as down now
         * @param dt    Seconds since the previous update
         * @return The action that was detected in this update, or ClickType::none
         */
        ClickType _updateButton(InputButton* b, bool down, float_t dt);

    };

} // namespace craft

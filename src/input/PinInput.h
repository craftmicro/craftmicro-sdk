#pragma once

#include "input/InputDevice.h"

namespace craft {

    /**
     * @brief A button or switch on a digital pin. It has one button output (0)
     */
    class PinButton : public InputDevice {
    public:
        /**
         * @brief Construct a new PinButton object
         *
         * The usual wiring is a switch between the pin and ground: the pin then
         * reads low while the button is down, and the processor's internal
         * pull-up resistor holds it high while the button is up.
         *
         * @param pin           The pin
         * @param downIsLow     true: the pin reads low while the button is down.
         *                      false: it reads high while the button is down
         * @param internalPull  true: switch on the processor's resistor that holds
         *                      the pin at the level of a released button (boards that
         *                      have no pull-down resistor ignore it if downIsLow is
         *                      false). false: the circuit has its own resistor
         */
        PinButton(uint8_t pin, bool downIsLow = true, bool internalPull = true);

        bool begin() override;
        bool button(uint8_t output) override;

        /**
         * @brief Map the button to the events that a control with one button usually sends
         *
         * A click sends Event::input_next, a double click Event::input_action
         * and a hold Event::input_previous.
         */
        bool mapStandardEvents(Input* input) override;

    protected:
        uint8_t _pin; ///< The digital pin of the switch
        bool _downIsLow; ///< true: the pin reads low while the button is down
        bool _internalPull; ///< true: the processor's resistor holds the pin at the level of a released button
    };

    /**
     * @brief The state of one key: its debouncing and its repeat while it is held
     *
     * The devices that have keys (PinKey, PinDPad) keep one of these per key.
     */
    struct KeyState {
        /**
         * Seconds after a change of the key in which further changes of the switch are ignored
         */
        static constexpr float_t TIME_DEBOUNCE = 0.03f;

        float_t repeatTime = 0; ///< Seconds until the next repeat
        float_t lockout = 0; ///< Seconds for which changes of the switch are still ignored
        bool held = false; ///< Whether the key is held down, after debouncing
        bool state = false; ///< What the device reports: held, except that it is false for one update at each repeat

        /**
         * @brief Advance the key by one update
         * @param down              Whether the switch is closed now
         * @param dt                Seconds since the previous call
         * @param repeatPeriod      Seconds between repeats. 0 for no repeat
         * @param firstRepeatPeriod Seconds from the key going down to its first repeat
         */
        void update(bool down, float_t dt, float_t repeatPeriod, float_t firstRepeatPeriod);
    };

    /**
     * @brief A key on a digital pin: a button whose click is sent when it goes down. It has one button output (0)
     *
     * A key is wired as a PinButton and mapped in the same way (Input::mapButton
     * and Input::mapEvent), but it has only three actions:
     *   - ClickType::down and then ClickType::click when the key goes down
     *   - ClickType::up when it comes up
     * A PinButton sends its click when the button comes up, because it must
     * first find out whether the push is a click, a double click or a hold. A
     * key does not detect those, so it answers without that delay.
     *
     * While the key is held it repeats, as the key of a keyboard does: it comes
     * up and goes down again, so the actions are
     *      down, click, (up, down, click) for each repeat, up
     * Code that reads Input::button() of a key sees it up for one update at each repeat.
     *
     *      InputDevice* next = app->input->addDevice(new PinKey(5));
     *      app->input->mapButton(nextKey, next);
     *      app->input->mapEvent(nextKey, ClickType::click, Event::input_next);
     *
     * Map a key and a PinButton to different button identifiers: an identifier
     * is treated as a key only if all of its device outputs are keys.
     */
    class PinKey : public PinButton {
    public:
        /**
         * @brief Construct a new PinKey object. The parameters are those of PinButton
         * @param pin           The pin
         * @param downIsLow     true: the pin reads low while the key is down
         * @param internalPull  true: switch on the processor's resistor that holds
         *                      the pin at the level of a released key
         */
        PinKey(uint8_t pin, bool downIsLow = true, bool internalPull = true);

        /**
         * @brief Set how the key repeats while it is held
         *
         * The default is a first repeat after 0.5 seconds and then one every 0.2 seconds.
         *
         * @param repeatPeriod      Seconds between repeats. 0 turns the repeat off
         * @param firstRepeatPeriod Seconds from the key going down to its first repeat. 0 is the same as repeatPeriod
         */
        void repeat(float_t repeatPeriod, float_t firstRepeatPeriod = 0);

        /**
         * @brief Seconds between repeats. 0 if the key does not repeat
         */
        float_t repeatPeriod() { return _repeatPeriod; }

        /**
         * @brief Seconds from the key going down to its first repeat
         */
        float_t firstRepeatPeriod() { return _firstRepeatPeriod; }

        void update(float_t dt) override;
        bool button(uint8_t output) override;
        bool buttonIsKey(uint8_t output) override { return true; }

        /**
         * @brief Map the click of the key to Event::input_action
         */
        bool mapStandardEvents(Input* input) override;

    protected:
        float_t _repeatPeriod = 0.2f; ///< Seconds between repeats. 0 for no repeat
        float_t _firstRepeatPeriod = 0.5f; ///< Seconds from the key going down to its first repeat
        KeyState _key; ///< The debounce and repeat of the key
    };

    /**
     * @brief A potentiometer or other voltage on an analogue pin. It has one axis output (0)
     */
    class PinAxis : public InputDevice {
    public:
        /**
         * @brief Construct a new PinAxis object
         *
         * @param pin       An analogue input pin
         * @param invert    true to reverse the direction: the highest voltage
         *                  then gives the lowest value
         * @param interval  Seconds between two readings of the pin. Reading an
         *                  analogue pin takes 10 to 100 microseconds, depending on
         *                  the board, so the pin is not read on every update
         */
        PinAxis(uint8_t pin, bool invert = false, float_t interval = 0.005f);

        /**
         * @brief Reverse the direction of the axis, or not
         */
        void invert(bool invert);

        /**
         * @brief Whether the direction of the axis is reversed
         */
        bool invert();

        /**
         * @brief Set the dead zone. Without this call it is 0.1
         * @param deadZone Part of the travel around the rest position that gives 0 (0.0 to 0.95)
         */
        void deadZone(float_t deadZone);

        /**
         * @brief The dead zone
         */
        float_t deadZone();

        /**
         * @brief Set the shape of the response. Without this call it is 0
         *
         * At 0 the value rises in a straight line from rest to the end. Above
         * 0 the control is more sensitive: the value rises quickly near rest
         * and flattens towards the end. Below 0 it is less sensitive: the value
         * stays low for longer and rises steeply towards the end.
         *
         * @param sensitivity -1.0 to 1.0
         */
        void sensitivity(float_t sensitivity);

        /**
         * @brief The shape of the response, -1.0 to 1.0
         */
        float_t sensitivity();

        /**
         * @brief Read the pin now and take that reading as the position at rest
         *
         * Call it after Input::addDevice, while the control is at rest. A thumb
         * stick seldom rests at exactly the middle of its range.
         */
        void calibrateCentre();

        /**
         * @brief Set the readings at the two ends and at rest
         *
         * Without this call the ends are the lowest and the highest voltage
         * that the pin can read. Use reading() to find the values of a control.
         *
         * @param min       The reading at the negative end
         * @param centre    The reading at rest
         * @param max       The reading at the positive end
         */
        void range(int16_t min, int16_t centre, int16_t max);

        /**
         * @brief The last reading of the pin, without calibration
         * @return int16_t -32768 (0 V) to 32767 (the highest voltage the pin can read)
         */
        int16_t reading();

        bool begin() override;
        void update(float_t dt) override;
        int16_t axisRaw(uint8_t output) override;

    protected:
        uint8_t _pin; ///< The analogue pin
        AxisCalibration _calibration; ///< Rest position, travel, dead zone, sensitivity and direction
        float_t _interval; ///< Seconds between two readings of the pin
        float_t _time = 0; ///< Seconds since the pin was last read
        int16_t _reading = 0; ///< The last reading of the pin, spread over the range of int16_t, before calibration
        int16_t _value = 0; ///< The last reading after calibration, which axisRaw returns

        /**
         * @brief Read the pin into _reading, spread over the range of int16_t, and set _value from it
         */
        void _read();
    };

    /**
     * @brief An analogue thumb stick: two axes and, optionally, the switch under the stick
     *
     * Outputs: axis 0 is x, axis 1 is y, button 0 is the switch.
     */
    class PinJoystick : public InputDevice {
    public:
        /**
         * @brief Construct a new PinJoystick object
         *
         * @param xPin          Analogue pin of the horizontal axis (often marked VRX)
         * @param yPin          Analogue pin of the vertical axis (often marked VRY)
         * @param buttonPin     Digital pin of the switch (often marked SW), which
         *                      connects the pin to ground. 255 if there is none
         * @param interval      Seconds between two readings of the analogue pins
         */
        PinJoystick(uint8_t xPin, uint8_t yPin, uint8_t buttonPin = 255, float_t interval = 0.005f);

        /**
         * @brief Reverse the direction of one or both axes, to suit how the stick is mounted
         *
         * Without it, the higher voltage is right on the x axis and down on the y axis.
         *
         * @param x true to reverse the x axis
         * @param y true to reverse the y axis
         */
        void invert(bool x, bool y);

        /**
         * @brief Set the dead zone of both axes. Without this call it is 0.1
         * @param deadZone Part of the travel around the rest position that gives 0 (0.0 to 0.95)
         */
        void deadZone(float_t deadZone);

        /**
         * @brief Set the shape of the response of both axes. Without this call it is 0
         *
         * At 0 the value rises in a straight line from rest to the end. Above
         * 0 the stick is more sensitive: the value rises quickly near rest and
         * flattens towards the end. Below 0 it is less sensitive: the value
         * stays low for longer and rises steeply towards the end.
         *
         * @param sensitivity -1.0 to 1.0
         */
        void sensitivity(float_t sensitivity);

        /**
         * @brief Set the shape of the response of each axis
         * @param x -1.0 to 1.0 for the x axis
         * @param y -1.0 to 1.0 for the y axis
         */
        void sensitivity(float_t x, float_t y);

        /**
         * @brief Read both axes now and take those readings as the position at rest
         *
         * Call it after Input::addDevice, while the stick is at rest. A stick
         * seldom rests at exactly the middle of its range.
         */
        void calibrateCentre();

        /**
         * @brief Set the readings of one axis at its two ends and at rest
         *
         * @param axis      0 for x, 1 for y
         * @param min       The reading at the negative end
         * @param centre    The reading at rest
         * @param max       The reading at the positive end
         */
        void range(uint8_t axis, int16_t min, int16_t centre, int16_t max);

        /**
         * @brief The last reading of one axis, without calibration
         * @param axis 0 for x, 1 for y
         * @return int16_t -32768 (0 V) to 32767 (the highest voltage the pin can read)
         */
        int16_t reading(uint8_t axis);

        bool begin() override;
        void update(float_t dt) override;
        int16_t axisRaw(uint8_t output) override;
        bool button(uint8_t output) override;

        /**
         * @brief Set how the events of mapStandardEvents repeat while the stick is held in a direction
         *
         * The default is a first repeat after 0.5 seconds and then one every
         * 0.2 seconds. It can be called before or after mapStandardEvents. It
         * has no effect on axis events that the sketch maps itself: set their
         * repeat with Input::axisEventRepeat.
         *
         * @param repeatPeriod      Seconds between repeats. 0 turns the repeat off
         * @param firstRepeatPeriod Seconds from an event to its first repeat. 0 is the same as repeatPeriod
         */
        void repeat(float_t repeatPeriod, float_t firstRepeatPeriod = 0);

        /**
         * @brief Seconds between repeats of the events of mapStandardEvents. 0 if they do not repeat
         */
        float_t repeatPeriod() { return _repeatPeriod; }

        /**
         * @brief Seconds from an event of mapStandardEvents to its first repeat
         */
        float_t firstRepeatPeriod() { return _firstRepeatPeriod; }

        /**
         * @brief Map the stick and its switch to the events that a joystick usually sends
         *
         * An axis that is pushed past half of its travel sends
         * Event::input_left, input_right, input_up or input_down, and repeats it
         * while the stick is held there (see repeat). A click of the switch
         * sends Event::input_action.
         */
        bool mapStandardEvents(Input* input) override;

    protected:
        PinAxis _x; ///< The x axis, output 0
        PinAxis _y; ///< The y axis, output 1
        PinButton _button; ///< The switch of the stick. Not used if _hasButton is false
        bool _hasButton; ///< Whether the joystick has a switch
        float_t _repeatPeriod = 0.2f; ///< Seconds between repeats of the standard events while the stick is held. 0 for no repeat
        float_t _firstRepeatPeriod = 0.5f; ///< Seconds from a standard event to its first repeat
        Input* _standardInput = 0; ///< The Input that mapStandardEvents mapped the axes on, or null
        uint8_t _standardAxis[2] = { 255, 255 }; ///< The axis identifiers that mapStandardEvents took, x then y. 255: none
    };

    /**
     * @brief A joystick or direction pad made of switches, on digital pins
     *
     * This is for a control with one switch per direction: a D-pad, a digital
     * (arcade) joystick or a five-way navigation switch. It gives the same
     * outputs as a PinJoystick, so either can be behind the same identifiers:
     *   - axis 0 is x: -32767 while left is down, 32767 while right is down, 0 otherwise
     *   - axis 1 is y: -32767 while up is down, 32767 while down is down, 0 otherwise
     *   - button 0 is the centre switch, if there is one
     * The four directions are also buttons, for code that wants them as such
     * (the names are in PinDPad::Button):
     *   - button 1 up, button 2 down, button 3 left, button 4 right
     *
     *      PinDPad* pad = new PinDPad(41, 40, 39, 38, 37);
     *      app->input->addDevice(pad);
     *      app->input->mapAxis(moveX, pad, 0);
     *      app->input->mapAxis(moveY, pad, 1);
     *      app->input->mapButton(fire, pad, PinDPad::centre);
     *
     * An axis is either at rest or at its end, so Input::mapAxisEvent sends
     * its events as soon as a direction is pushed, at any threshold.
     *
     * The four direction buttons can be keys (see PinKey): call keys(true).
     * Their click is then sent when a direction is pushed, and is repeated
     * while it is held. This suits a menu or movement in steps:
     *      pad->keys(true);
     *      app->input->mapButton(upKey, pad, PinDPad::up);
     *      app->input->mapEvent(upKey, ClickType::click, Event::input_up);
     * The centre switch stays a normal button, and the axes do not change.
     *
     * The usual wiring is a common pin of all switches to ground, and each
     * switch to its own pin.
     */
    class PinDPad : public InputDevice {
    public:
        /**
         * @brief The numbers of the button outputs
         */
        enum Button : uint8_t {
            centre = 0, ///< The centre switch
            up = 1,
            down = 2,
            left = 3,
            right = 4
        };

        /**
         * @brief Construct a new PinDPad object
         *
         * @param upPin         Digital pin of the switch for up
         * @param downPin       Digital pin of the switch for down
         * @param leftPin       Digital pin of the switch for left
         * @param rightPin      Digital pin of the switch for right
         * @param centrePin     Digital pin of the centre switch. 255 if there is none
         * @param downIsLow     true: a pin reads low while its switch is closed
         * @param internalPull  true: switch on the processor's resistors that hold
         *                      the pins at the level of an open switch (see PinButton)
         */
        PinDPad(uint8_t upPin, uint8_t downPin, uint8_t leftPin, uint8_t rightPin, uint8_t centrePin = 255, bool downIsLow = true, bool internalPull = true);

        /**
         * @brief Reverse the direction of one or both axes, to suit how the control is mounted
         *
         * It also exchanges the two direction buttons of that axis.
         *
         * @param x true to exchange left and right
         * @param y true to exchange up and down
         */
        void invert(bool x, bool y);

        /**
         * @brief Set whether the axes are reduced while two directions are pushed together
         *
         * Without it, a diagonal gives the full value on both axes, and an
         * object that is moved by the axes is 1.41 times as fast diagonally as
         * it is straight. With it, both axes give 0.707 on a diagonal, and the
         * speed is the same in all eight directions. It is on by default.
         *
         * @param scale true to reduce the axes on a diagonal
         */
        void scaleDiagonals(bool scale);

        /**
         * @brief Whether the axes are reduced while two directions are pushed together
         */
        bool scaleDiagonals() { return _scaleDiagonals; }

        /**
         * @brief Set whether the four direction buttons are keys
         *
         * A key has only the actions down, click and up. The click is sent
         * when the direction is pushed, not when it is released, and the key
         * repeats while it is held (see repeat). The device then debounces the
         * directions itself. Off by default: the directions are normal buttons,
         * with double click and hold and without a repeat.
         *
         * @param isKey true to make the direction buttons keys
         */
        void keys(bool isKey);

        /**
         * @brief Whether the four direction buttons are keys
         */
        bool keys() { return _keys; }

        /**
         * @brief Set how the direction keys repeat while they are held. It has an effect only after keys(true)
         *
         * The default is a first repeat after 0.5 seconds and then one every 0.2 seconds.
         *
         * @param repeatPeriod      Seconds between repeats. 0 turns the repeat off
         * @param firstRepeatPeriod Seconds from a key going down to its first repeat. 0 is the same as repeatPeriod
         */
        void repeat(float_t repeatPeriod, float_t firstRepeatPeriod = 0);

        /**
         * @brief Seconds between repeats of the direction keys. 0 if they do not repeat
         */
        float_t repeatPeriod() { return _repeatPeriod; }

        /**
         * @brief Seconds from a direction key going down to its first repeat
         */
        float_t firstRepeatPeriod() { return _firstRepeatPeriod; }

        bool begin() override;
        void update(float_t dt) override;
        int16_t axisRaw(uint8_t output) override;
        bool button(uint8_t output) override;
        bool buttonIsKey(uint8_t output) override;

        /**
         * @brief Map the directions and the centre switch to the events that a direction pad usually sends
         *
         * The four directions become keys (see keys), and their clicks send
         * Event::input_up, input_down, input_left and input_right, when a
         * direction is pushed and for each repeat (see repeat). A click of the
         * centre switch sends Event::input_action.
         */
        bool mapStandardEvents(Input* input) override;

    protected:
        uint8_t _pins[5]; ///< The digital pins of the switches, in the order of Button. 255: no switch
        bool _down[5] = { false, false, false, false, false }; ///< Whether each switch was closed at the last update, in the order of Button, after invert
        KeyState _key[4]; ///< The debounce and repeat of the four directions as keys: up, down, left, right
        float_t _repeatPeriod = 0.2f; ///< Seconds between repeats of the direction keys. 0 for no repeat
        float_t _firstRepeatPeriod = 0.5f; ///< Seconds from a direction key going down to its first repeat
        bool _keys = false; ///< Whether the four direction buttons are keys
        int16_t _axis[2] = { 0, 0 }; ///< The values of the x and y axes at the last update
        bool _downIsLow; ///< true: a pin reads low while its switch is closed
        bool _internalPull; ///< true: the processor's resistors hold the pins at the level of an open switch
        bool _invertX = false; ///< Whether left and right are exchanged
        bool _invertY = false; ///< Whether up and down are exchanged
        bool _scaleDiagonals = true; ///< Whether both axes are reduced to 0.707 while two directions are pushed together
    };

    /**
     * @brief A device for a matrix of switches on digital pins of the processor (a keypad or a block of buttons)
     *
     * In a matrix each switch connects one row line to one column line, so
     * that a block of rows x columns switches needs only rows + columns pins
     * and no ground connection: a 2 x 2 block has 4 pins, and a 4 x 4 keypad
     * has 8. Modules often label the lines R1, R2, ... and C1, C2, ... or
     * L1, L2, ...
     *
     * The device finds the closed switches by scanning: it holds the column
     * pins high with the processor's resistors, drives one row pin low at a
     * time, and reads the columns. A column that reads low has a closed switch
     * in that row. The rows that are not being read are not driven, so two
     * closed switches never connect two outputs. It scans at most every 2 ms.
     *
     * Each switch is one button output. The switch in row r and column c
     * (both counted from 0) is output r * columns + c, which output() returns.
     * The outputs are normal buttons, with click, double click and hold, or
     * keys after keys(true). The device has no standard events, because a
     * block of buttons has no usual meaning: the sketch maps each output.
     *
     * In a matrix without diodes, three closed switches at the corners of a
     * rectangle of rows and columns make the switch at the fourth corner read
     * as closed too. The device cannot know which of the four are closed, so
     * it leaves all four as they were before. Any two switches at once are
     * always read correctly. If each switch of the matrix has a diode, call
     * diodes(true) to turn this off.
     */
    class PinMatrix : public InputDevice {
    public:
        /**
         * @brief Construct a new PinMatrix object
         *
         * The pin numbers are copied, so the arrays can be temporary.
         *
         * @param rowPins       The digital pins of the row lines
         * @param rows          The number of row lines
         * @param columnPins    The digital pins of the column lines
         * @param columns       The number of column lines
         * @param internalPull  true: switch on the processor's resistors that hold
         *                      the column pins high. false if the circuit has its own
         */
        PinMatrix(const uint8_t* rowPins, uint8_t rows, const uint8_t* columnPins, uint8_t columns, bool internalPull = true);

        ~PinMatrix();

        /**
         * @brief The number of row lines
         */
        uint8_t rows() { return _rows; }

        /**
         * @brief The number of column lines
         */
        uint8_t columns() { return _columns; }

        /**
         * @brief The number of the button output of a switch
         * @param row       The row of the switch, from 0
         * @param column    The column of the switch, from 0
         */
        uint8_t output(uint8_t row, uint8_t column) { return row * _columns + column; }

        /**
         * @brief Set whether each switch of the matrix has a diode
         *
         * With diodes, every combination of switches reads correctly, and the
         * device does not look for rectangles of closed switches.
         *
         * @param hasDiodes true if each switch has a diode
         */
        void diodes(bool hasDiodes) { _diodes = hasDiodes; }

        /**
         * @brief Whether each switch of the matrix has a diode
         */
        bool diodes() { return _diodes; }

        /**
         * @brief Set whether the buttons are keys
         *
         * A key has only the actions down, click and up. The click is sent
         * when the switch closes, not when it opens, and the key repeats
         * while it is held (see repeat). The device then debounces the
         * switches itself. Off by default: the outputs are normal buttons,
         * with double click and hold and without a repeat.
         *
         * @param isKey true to make all buttons keys
         */
        void keys(bool isKey);

        /**
         * @brief Whether the buttons are keys
         */
        bool keys() { return _keys; }

        /**
         * @brief Set how the keys repeat while they are held. It has an effect only after keys(true)
         *
         * The default is a first repeat after 0.5 seconds and then one every 0.2 seconds.
         *
         * @param repeatPeriod      Seconds between repeats. 0 turns the repeat off
         * @param firstRepeatPeriod Seconds from a key going down to its first repeat. 0 is the same as repeatPeriod
         */
        void repeat(float_t repeatPeriod, float_t firstRepeatPeriod = 0);

        /**
         * @brief Seconds between repeats of the keys. 0 if they do not repeat
         */
        float_t repeatPeriod() { return _repeatPeriod; }

        /**
         * @brief Seconds from a key going down to its first repeat
         */
        float_t firstRepeatPeriod() { return _firstRepeatPeriod; }

        bool begin() override;
        void update(float_t dt) override;
        bool button(uint8_t output) override;
        bool buttonIsKey(uint8_t output) override;

    protected:
        /**
         * Seconds between two scans of the matrix
         */
        static constexpr float_t SCAN_INTERVAL = 0.002f;

        /**
         * Microseconds from driving a row low to reading the columns
         */
        static const uint8_t SETTLE_MICROS = 2;

        /**
         * @brief Read all switches
         *
         * It drives each row low in turn and reads the columns into _read,
         * marks the rectangles whose four corners all read as closed (unless
         * the matrix has diodes), and copies the switches that are not marked
         * into _down.
         */
        void _scan();

        uint8_t* _rowPins = 0; ///< The digital pins of the row lines
        uint8_t* _columnPins = 0; ///< The digital pins of the column lines
        uint8_t* _read = 0; ///< One per switch, for a scan. Bit 0: reads as closed. Bit 1: a corner of a rectangle that all reads as closed
        bool* _down = 0; ///< One per switch: whether it was closed at the last scan
        KeyState* _key = 0; ///< The debounce and repeat of each switch while the buttons are keys. Null otherwise
        uint8_t _rows; ///< The number of row lines
        uint8_t _columns; ///< The number of column lines
        float_t _scanTime = SCAN_INTERVAL; ///< Seconds since the last scan
        float_t _repeatPeriod = 0.2f; ///< Seconds between repeats of the keys. 0 for no repeat
        float_t _firstRepeatPeriod = 0.5f; ///< Seconds from a key going down to its first repeat
        bool _internalPull; ///< true: the processor's resistors hold the column pins high
        bool _diodes = false; ///< Whether each switch has a diode, so that rectangles need no check
        bool _keys = false; ///< Whether the buttons are keys
    };

    /**
     * @brief A rotary encoder on two digital pins, with an optional push switch.
     * It has one motion output (0) and one button output (0)
     *
     * This is for an incremental encoder with two signals (named A and B, or
     * CLK and DT on many modules) that turns without end. The motion output
     * counts the detents (the positions that the knob clicks into): +1 for one
     * detent clockwise and -1 for one counter-clockwise, whatever number of
     * signal changes the encoder has per detent (stepsPerDetent). If the count
     * has the wrong sign, exchange the two pins or call invert(true).
     *
     * The signals change faster than a sketch calls Input::update while it
     * renders a frame, so the device reads them in an interrupt on both pins.
     * At most MAX_INTERRUPT_ENCODERS encoders can do so. A further one, one on
     * a pin without an interrupt, or one for which polled(true) was called, is
     * read only in update and loses counts when the knob turns fast.
     *
     * The contacts need no debouncing: a change that is taken back counts
     * forward and back again, and a detent is counted only when the signals
     * reach the state of a detent.
     *
     * The push switch is a normal button (clicks, double clicks and holds).
     *
     * Wiring: the common pin of the encoder and one side of the switch to
     * ground, and A, B and the switch to three pins. A module with resistors
     * (a "+" pin) needs its "+" on the processor's supply voltage.
     */
    class PinEncoder : public InputDevice {
    public:
        /**
         * The number of encoders that can be read in interrupts at the same time
         */
        static const uint8_t MAX_INTERRUPT_ENCODERS = 4;

        /**
         * @brief Construct a new PinEncoder object
         *
         * @param pinA          The pin of the first signal (A, or CLK)
         * @param pinB          The pin of the second signal (B, or DT)
         * @param switchPin     The pin of the push switch, which connects it to ground
         *                      while pushed. 255 if the encoder has no switch
         * @param internalPull  true: switch on the processor's pull-up resistors on
         *                      all pins. false: the circuit has its own resistors
         */
        PinEncoder(uint8_t pinA, uint8_t pinB, uint8_t switchPin = 255, bool internalPull = true);

        ~PinEncoder();

        /**
         * @brief Set the number of signal changes between two detents. Without this call it is 4
         *
         * Most encoders with detents have 4: both signals go through a full
         * cycle from one detent to the next. Some have 2 (a detent at every
         * half cycle). 1 counts every signal change, for an encoder without
         * detents.
         *
         * @param steps 4, 2 or 1. Other values are taken as 4
         */
        void stepsPerDetent(uint8_t steps);

        /**
         * @brief The number of signal changes between two detents
         */
        uint8_t stepsPerDetent();

        /**
         * @brief Reverse the direction of the count, or not
         */
        void invert(bool invert);

        /**
         * @brief Whether the direction of the count is reversed
         */
        bool invert();

        /**
         * @brief Read the pins in update only, without interrupts, or not
         *
         * Call it before Input::addDevice. Without interrupts the encoder loses
         * counts if the knob passes more than one signal change between two
         * updates.
         */
        void polled(bool polled);

        /**
         * @brief Whether the pins are read in update only. Also true after begin() found no interrupt to use
         */
        bool polled();

        bool begin() override;
        void update(float_t dt) override;
        int32_t motion(uint8_t output) override;
        bool button(uint8_t output) override;

        /**
         * @brief Map the encoder to the events that a knob with a push switch usually sends
         *
         * Each detent clockwise sends Event::input_next and each detent
         * counter-clockwise Event::input_previous. A click of the switch sends
         * Event::input_action and a hold Event::input_back.
         */
        bool mapStandardEvents(Input* input) override;

    protected:
        /**
         * @brief Read the two signals and count. Called from the interrupt, or from update if polled
         */
        void _read();

        /**
         * @brief The interrupt functions, one per encoder that is read in interrupts
         *
         * The framework's attachInterrupt takes a function without parameters,
         * so each of these calls _read of the encoder in one entry of _slots.
         */
        static void _interrupt0();
        static void _interrupt1(); ///< See _interrupt0
        static void _interrupt2(); ///< See _interrupt0
        static void _interrupt3(); ///< See _interrupt0

        static PinEncoder* _slots[MAX_INTERRUPT_ENCODERS]; ///< The encoders that are read in interrupts. Null: free

        uint8_t _pinA; ///< The pin of the first signal
        uint8_t _pinB; ///< The pin of the second signal
        uint8_t _switchPin; ///< The pin of the push switch. 255: none
        bool _internalPull; ///< true: the processor's pull-up resistors are on
        bool _polled = false; ///< true: the pins are read in update, not in interrupts
        bool _invert = false; ///< true: the direction of the count is reversed
        uint8_t _steps = 4; ///< Signal changes between two detents: 4, 2 or 1
        uint8_t _slot = 255; ///< The entry of _slots that this encoder has. 255: none
        uint8_t _rest = 3; ///< The state of the signals at a detent (bit 0: A is high, bit 1: B is high), read in begin
        volatile uint8_t _state = 3; ///< The state of the signals at the last reading
        volatile int8_t _changes = 0; ///< Signal changes since the last detent. Clockwise is positive
        volatile int32_t _count = 0; ///< Detents counted since the last update
        int32_t _moved = 0; ///< Detents counted between the last two updates, which motion() returns
    };

} // namespace craft

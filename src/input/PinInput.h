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

    protected:
        uint8_t _pin;
        bool _downIsLow;
        bool _internalPull;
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
         * Seconds after a change of the key in which further changes of the pin are ignored
         */
        static constexpr float_t TIME_DEBOUNCE = 0.03f;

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

    protected:
        float_t _repeatPeriod = 0.2f;
        float_t _firstRepeatPeriod = 0.5f;
        float_t _repeatTime = 0; // Seconds until the next repeat
        float_t _lockout = 0; // Seconds for which changes of the pin are still ignored
        bool _held = false; // Whether the key is held down, after debouncing
        bool _state = false; // What button() returns: _held, except that it is false for one update at each repeat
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
        uint8_t _pin;
        AxisCalibration _calibration;
        float_t _interval;
        float_t _time = 0;
        int16_t _reading = 0;
        // The calibrated value of the last reading
        int16_t _value = 0;

        // Read the pin and spread its range over that of int16_t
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

    protected:
        PinAxis _x;
        PinAxis _y;
        PinButton _button;
        bool _hasButton;
    };

} // namespace craft

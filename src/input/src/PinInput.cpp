#include "../PinInput.h"
#include "../Input.h"

namespace craft {

    // Number of bits that analogRead returns unless the sketch changes it
    static const uint8_t ANALOG_BITS = CRAFTMICRO_ANALOG_READ_BITS;

    PinButton::PinButton(uint8_t pin, bool downIsLow, bool internalPull) {
        _pin = pin;
        _downIsLow = downIsLow;
        _internalPull = internalPull;
    }

    // Set the mode of a pin that a switch is connected to
    static void switchPinMode(uint8_t pin, bool downIsLow, bool internalPull) {
        if (!internalPull) pinMode(pin, INPUT);
        else if (downIsLow) pinMode(pin, INPUT_PULLUP);
        else {
#if CRAFTMICRO_HAS_INPUT_PULLDOWN
            pinMode(pin, INPUT_PULLDOWN);
#else
            pinMode(pin, INPUT);
#endif
        }
    }

    bool PinButton::begin() {
        switchPinMode(_pin, _downIsLow, _internalPull);
        return true;
    }

    bool PinButton::button(uint8_t output) {
        return (digitalRead(_pin) == LOW) == _downIsLow;
    }

    PinKey::PinKey(uint8_t pin, bool downIsLow, bool internalPull) : PinButton(pin, downIsLow, internalPull) {}

    void PinKey::repeat(float_t repeatPeriod, float_t firstRepeatPeriod) {
        _repeatPeriod = (repeatPeriod > 0) ? repeatPeriod : 0;
        _firstRepeatPeriod = (firstRepeatPeriod > 0) ? firstRepeatPeriod : _repeatPeriod;
    }

    void KeyState::update(bool down, float_t dt, float_t repeatPeriod, float_t firstRepeatPeriod) {
        if (lockout > 0) lockout -= dt;
        if ((down != held) && (lockout <= 0)) {
            // The first reading of a change is used at once, so that the key answers
            // without delay. The contacts may bounce after it: ignore the switch for a while
            held = down;
            state = down;
            lockout = TIME_DEBOUNCE;
            repeatTime = firstRepeatPeriod;
            return;
        }
        if (!held) return;
        if (!state) {
            // The key was reported up for one update for a repeat: report it down again
            state = true;
            return;
        }
        if (repeatPeriod <= 0) return;
        repeatTime -= dt;
        if (repeatTime <= 0) {
            // After an update longer than the period, do not make up the repeats that were missed
            repeatTime += repeatPeriod;
            if (repeatTime <= 0) repeatTime = repeatPeriod;
            state = false;
        }
    }

    void PinKey::update(float_t dt) {
        _key.update(PinButton::button(0), dt, _repeatPeriod, _firstRepeatPeriod);
    }

    bool PinKey::button(uint8_t output) {
        return _key.state;
    }

    PinAxis::PinAxis(uint8_t pin, bool invert, float_t interval) {
        _pin = pin;
        _calibration.invert = invert;
        _interval = interval;
    }

    bool PinAxis::begin() {
#if CRAFTMICRO_HAS_INPUT_DISABLE
        // Switch off the pin's digital input (see Common.h)
        pinMode(_pin, INPUT_DISABLE);
#endif
        // A first value, so that the axis can be read before the first update
        _read();
        _time = 0;
        return true;
    }

    void PinAxis::update(float_t dt) {
        _time += dt;
        if (_time < _interval) return;
        _time = 0;
        _read();
    }

    void PinAxis::invert(bool invert) {
        _calibration.invert = invert;
        _value = _calibration.apply(_reading);
    }

    void PinAxis::deadZone(float_t deadZone) {
        if (deadZone < 0) deadZone = 0;
        if (deadZone > 0.95f) deadZone = 0.95f;
        _calibration.deadZone = deadZone;
        _value = _calibration.apply(_reading);
    }

    float_t PinAxis::deadZone() {
        return _calibration.deadZone;
    }

    void PinAxis::sensitivity(float_t sensitivity) {
        if (sensitivity < -1) sensitivity = -1;
        if (sensitivity > 1) sensitivity = 1;
        _calibration.sensitivity = sensitivity;
        _value = _calibration.apply(_reading);
    }

    float_t PinAxis::sensitivity() {
        return _calibration.sensitivity;
    }

    bool PinAxis::invert() {
        return _calibration.invert;
    }

    void PinAxis::calibrateCentre() {
        _read();
        _calibration.centre = _reading;
        _value = 0;
    }

    void PinAxis::range(int16_t min, int16_t centre, int16_t max) {
        _calibration.min = min;
        _calibration.centre = centre;
        _calibration.max = max;
        _value = _calibration.apply(_reading);
    }

    int16_t PinAxis::reading() {
        return _reading;
    }

    int16_t PinAxis::axisRaw(uint8_t output) {
        return _value;
    }

    void PinAxis::_read() {
        int32_t value = analogRead(_pin);
        const int32_t top = (1 << ANALOG_BITS) - 1;
        if (value < 0) value = 0;
        if (value > top) value = top;
        _reading = (int16_t)(((value * 65535) / top) - 32768);
        _value = _calibration.apply(_reading);
    }

    PinJoystick::PinJoystick(uint8_t xPin, uint8_t yPin, uint8_t buttonPin, float_t interval)
        : _x(xPin, false, interval), _y(yPin, false, interval), _button(buttonPin) {
        _hasButton = (buttonPin != 255);
    }

    void PinJoystick::invert(bool x, bool y) {
        _x.invert(x);
        _y.invert(y);
    }

    void PinJoystick::deadZone(float_t deadZone) {
        _x.deadZone(deadZone);
        _y.deadZone(deadZone);
    }

    void PinJoystick::sensitivity(float_t sensitivity) {
        _x.sensitivity(sensitivity);
        _y.sensitivity(sensitivity);
    }

    void PinJoystick::sensitivity(float_t x, float_t y) {
        _x.sensitivity(x);
        _y.sensitivity(y);
    }

    void PinJoystick::calibrateCentre() {
        _x.calibrateCentre();
        _y.calibrateCentre();
    }

    void PinJoystick::range(uint8_t axis, int16_t min, int16_t centre, int16_t max) {
        if (axis == 0) _x.range(min, centre, max);
        else _y.range(min, centre, max);
    }

    int16_t PinJoystick::reading(uint8_t axis) {
        return (axis == 0) ? _x.reading() : _y.reading();
    }

    bool PinJoystick::begin() {
        _x.begin();
        _y.begin();
        if (_hasButton) _button.begin();
        return true;
    }

    void PinJoystick::update(float_t dt) {
        _x.update(dt);
        _y.update(dt);
    }

    int16_t PinJoystick::axisRaw(uint8_t output) {
        return (output == 0) ? _x.axisRaw(0) : _y.axisRaw(0);
    }

    bool PinJoystick::button(uint8_t output) {
        return _hasButton && _button.button(0);
    }

    PinDPad::PinDPad(uint8_t upPin, uint8_t downPin, uint8_t leftPin, uint8_t rightPin, uint8_t centrePin, bool downIsLow, bool internalPull) {
        _pins[centre] = centrePin;
        _pins[up] = upPin;
        _pins[down] = downPin;
        _pins[left] = leftPin;
        _pins[right] = rightPin;
        _downIsLow = downIsLow;
        _internalPull = internalPull;
    }

    void PinDPad::invert(bool x, bool y) {
        _invertX = x;
        _invertY = y;
    }

    void PinDPad::scaleDiagonals(bool scale) {
        _scaleDiagonals = scale;
    }

    void PinDPad::keys(bool isKey) {
        if (_keys == isKey) return;
        _keys = isKey;
        // Start again from released keys
        for (uint8_t i = 0; i < 4; i++) _key[i] = KeyState();
    }

    void PinDPad::repeat(float_t repeatPeriod, float_t firstRepeatPeriod) {
        _repeatPeriod = (repeatPeriod > 0) ? repeatPeriod : 0;
        _firstRepeatPeriod = (firstRepeatPeriod > 0) ? firstRepeatPeriod : _repeatPeriod;
    }

    bool PinDPad::begin() {
        for (uint8_t i = 0; i < 5; i++) {
            if (_pins[i] != 255) switchPinMode(_pins[i], _downIsLow, _internalPull);
        }
        return true;
    }

    void PinDPad::update(float_t dt) {
        bool read[5];
        for (uint8_t i = 0; i < 5; i++) {
            read[i] = (_pins[i] != 255) && ((digitalRead(_pins[i]) == LOW) == _downIsLow);
        }
        _down[centre] = read[centre];
        _down[up] = read[_invertY ? down : up];
        _down[down] = read[_invertY ? up : down];
        _down[left] = read[_invertX ? right : left];
        _down[right] = read[_invertX ? left : right];

        // Two opposite switches together give 0
        int8_t x = (_down[right] ? 1 : 0) - (_down[left] ? 1 : 0);
        int8_t y = (_down[down] ? 1 : 0) - (_down[up] ? 1 : 0);
        // 23170 is 32767 divided by the square root of 2
        int16_t end = (_scaleDiagonals && x && y) ? 23170 : 32767;
        _axis[0] = x * end;
        _axis[1] = y * end;

        if (_keys) {
            for (uint8_t i = 0; i < 4; i++) _key[i].update(_down[i + 1], dt, _repeatPeriod, _firstRepeatPeriod);
        }
    }

    int16_t PinDPad::axisRaw(uint8_t output) {
        return (output < 2) ? _axis[output] : 0;
    }

    bool PinDPad::button(uint8_t output) {
        if (output >= 5) return false;
        if (_keys && (output != centre)) return _key[output - 1].state;
        return _down[output];
    }

    bool PinDPad::buttonIsKey(uint8_t output) {
        return _keys && (output >= 1) && (output < 5);
    }

    // Map one button output of a device to an unused identifier, and one of its actions to an event
    static bool mapStandardButton(Input* input, InputDevice* device, uint8_t output, ClickType clickType, uint32_t event) {
        uint8_t id = input->unusedButton();
        if (id == 255) return false;
        input->mapButton(id, device, output);
        input->mapEvent(id, clickType, event);
        return true;
    }

    bool PinButton::mapStandardEvents(Input* input) {
        uint8_t id = input->unusedButton();
        if (id == 255) return false;
        input->mapButton(id, this, 0);
        input->mapEvent(id, ClickType::click, Event::input_next);
        input->mapEvent(id, ClickType::dbl_click, Event::input_action);
        input->mapEvent(id, ClickType::hold, Event::input_previous);
        return true;
    }

    bool PinKey::mapStandardEvents(Input* input) {
        return mapStandardButton(input, this, 0, ClickType::click, Event::input_action);
    }

    void PinJoystick::repeat(float_t repeatPeriod, float_t firstRepeatPeriod) {
        _repeatPeriod = (repeatPeriod > 0) ? repeatPeriod : 0;
        _firstRepeatPeriod = (firstRepeatPeriod > 0) ? firstRepeatPeriod : _repeatPeriod;
        // If the standard events are mapped already, change their repeat
        if (!_standardInput) return;
        for (uint8_t i = 0; i < 2; i++) {
            if (_standardAxis[i] != 255) _standardInput->axisEventRepeat(_standardAxis[i], _repeatPeriod, _firstRepeatPeriod);
        }
    }

    bool PinJoystick::mapStandardEvents(Input* input) {
        uint8_t x = input->unusedAxis();
        if (x == 255) return false;
        input->mapAxis(x, this, 0);
        input->mapAxisEvent(x, MoveType::move_negative, Event::input_left);
        input->mapAxisEvent(x, MoveType::move_positive, Event::input_right);
        _standardInput = input;
        _standardAxis[0] = x;
        uint8_t y = input->unusedAxis();
        if (y != 255) {
            input->mapAxis(y, this, 1);
            input->mapAxisEvent(y, MoveType::move_negative, Event::input_up);
            input->mapAxisEvent(y, MoveType::move_positive, Event::input_down);
            _standardAxis[1] = y;
        }
        repeat(_repeatPeriod, _firstRepeatPeriod);
        if (y == 255) return false;
        if (!_hasButton) return true;
        return mapStandardButton(input, this, 0, ClickType::click, Event::input_action);
    }

    bool PinDPad::mapStandardEvents(Input* input) {
        keys(true);
        if (!mapStandardButton(input, this, up, ClickType::click, Event::input_up)) return false;
        if (!mapStandardButton(input, this, down, ClickType::click, Event::input_down)) return false;
        if (!mapStandardButton(input, this, left, ClickType::click, Event::input_left)) return false;
        if (!mapStandardButton(input, this, right, ClickType::click, Event::input_right)) return false;
        if (_pins[centre] == 255) return true;
        return mapStandardButton(input, this, centre, ClickType::click, Event::input_action);
    }

} // namespace craft

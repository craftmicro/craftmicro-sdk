#include "../PinInput.h"

namespace craft {

    // Number of bits that analogRead returns unless the sketch changes it
    static const uint8_t ANALOG_BITS = CRAFTMICRO_ANALOG_READ_BITS;

    PinButton::PinButton(uint8_t pin, bool downIsLow, bool internalPull) {
        _pin = pin;
        _downIsLow = downIsLow;
        _internalPull = internalPull;
    }

    bool PinButton::begin() {
        if (!_internalPull) pinMode(_pin, INPUT);
        else if (_downIsLow) pinMode(_pin, INPUT_PULLUP);
        else {
#if CRAFTMICRO_HAS_INPUT_PULLDOWN
            pinMode(_pin, INPUT_PULLDOWN);
#else
            pinMode(_pin, INPUT);
#endif
        }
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

    void PinKey::update(float_t dt) {
        if (_lockout > 0) _lockout -= dt;
        bool down = PinButton::button(0);
        if ((down != _held) && (_lockout <= 0)) {
            // The first reading of a change is used at once, so that the key answers
            // without delay. The contacts may bounce after it: ignore the pin for a while
            _held = down;
            _state = down;
            _lockout = TIME_DEBOUNCE;
            _repeatTime = _firstRepeatPeriod;
            return;
        }
        if (!_held) return;
        if (!_state) {
            // The key was reported up for one update for a repeat: report it down again
            _state = true;
            return;
        }
        if (_repeatPeriod <= 0) return;
        _repeatTime -= dt;
        if (_repeatTime <= 0) {
            // After an update longer than the period, do not make up the repeats that were missed
            _repeatTime += _repeatPeriod;
            if (_repeatTime <= 0) _repeatTime = _repeatPeriod;
            _state = false;
        }
    }

    bool PinKey::button(uint8_t output) {
        return _state;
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

} // namespace craft

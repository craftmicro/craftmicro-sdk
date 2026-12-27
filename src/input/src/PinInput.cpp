#include "../PinInput.h"

namespace craft {

    // Number of bits that analogRead returns unless the sketch changes it
#if defined(ARDUINO_ARCH_ESP32)
    static const uint8_t ANALOG_BITS = 12;
#else
    static const uint8_t ANALOG_BITS = 10;
#endif

    PinButton::PinButton(uint8_t pin, bool downIsLow, bool internalPull) {
        _pin = pin;
        _downIsLow = downIsLow;
        _internalPull = internalPull;
    }

    bool PinButton::begin() {
        if (!_internalPull) pinMode(_pin, INPUT);
        else if (_downIsLow) pinMode(_pin, INPUT_PULLUP);
        else {
#if defined(INPUT_PULLDOWN)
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

    PinAxis::PinAxis(uint8_t pin, bool invert, float_t interval) {
        _pin = pin;
        _calibration.invert = invert;
        _interval = interval;
    }

    bool PinAxis::begin() {
#if defined(INPUT_DISABLE)
        // Teensy: switch off the pin's digital input. On a Teensy 4 it has a
        // "keeper" that pulls the pin towards its last digital level, which
        // shifts the voltage of a potentiometer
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
    }

    bool PinAxis::invert() {
        return _calibration.invert;
    }

    void PinAxis::calibrateCentre() {
        _read();
        _calibration.centre = _reading;
    }

    void PinAxis::range(int16_t min, int16_t centre, int16_t max) {
        _calibration.min = min;
        _calibration.centre = centre;
        _calibration.max = max;
    }

    int16_t PinAxis::reading() {
        return _reading;
    }

    int16_t PinAxis::axisRaw(uint8_t output) {
        return _calibration.apply(_reading);
    }

    void PinAxis::_read() {
        int32_t value = analogRead(_pin);
        const int32_t top = (1 << ANALOG_BITS) - 1;
        if (value < 0) value = 0;
        if (value > top) value = top;
        _reading = (int16_t)(((value * 65535) / top) - 32768);
    }

    PinJoystick::PinJoystick(uint8_t xPin, uint8_t yPin, uint8_t buttonPin, float_t interval)
        : _x(xPin, false, interval), _y(yPin, false, interval), _button(buttonPin) {
        _hasButton = (buttonPin != 255);
    }

    void PinJoystick::invert(bool x, bool y) {
        _x.invert(x);
        _y.invert(y);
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

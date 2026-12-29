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

    PinMatrix::PinMatrix(const uint8_t* rowPins, uint8_t rows, const uint8_t* columnPins, uint8_t columns, bool internalPull) {
        // An output is numbered with a uint8_t, and 255 is not a valid number
        if (columns == 0) rows = 0;
        while (rows && ((uint16_t)rows * columns > 255)) rows--;
        _rows = rows;
        _columns = columns;
        _internalPull = internalPull;
        uint8_t count = rows * columns;
        _rowPins = new uint8_t[rows + 1];
        _columnPins = new uint8_t[columns + 1];
        _read = new uint8_t[count + 1];
        _down = new bool[count + 1];
        for (uint8_t i = 0; i < rows; i++) _rowPins[i] = rowPins[i];
        for (uint8_t i = 0; i < columns; i++) _columnPins[i] = columnPins[i];
        for (uint8_t i = 0; i < count; i++) {
            _read[i] = 0;
            _down[i] = false;
        }
    }

    PinMatrix::~PinMatrix() {
        delete[] _rowPins;
        delete[] _columnPins;
        delete[] _read;
        delete[] _down;
        delete[] _key;
    }

    void PinMatrix::keys(bool isKey) {
        if (isKey == _keys) return;
        _keys = isKey;
        delete[] _key;
        _key = 0;
        // Start from the released state, so that a switch that is closed now sends its down and click
        if (isKey) _key = new KeyState[_rows * _columns + 1];
    }

    void PinMatrix::repeat(float_t repeatPeriod, float_t firstRepeatPeriod) {
        _repeatPeriod = (repeatPeriod > 0) ? repeatPeriod : 0;
        _firstRepeatPeriod = (firstRepeatPeriod > 0) ? firstRepeatPeriod : _repeatPeriod;
    }

    bool PinMatrix::begin() {
        for (uint8_t c = 0; c < _columns; c++) switchPinMode(_columnPins[c], true, _internalPull);
        // A row is driven only while it is read
        for (uint8_t r = 0; r < _rows; r++) pinMode(_rowPins[r], INPUT);
        return true;
    }

    void PinMatrix::_scan() {
        uint8_t closed = 0;
        for (uint8_t r = 0; r < _rows; r++) {
            uint8_t* read = _read + r * _columns;
            pinMode(_rowPins[r], OUTPUT);
            digitalWrite(_rowPins[r], LOW);
            delayMicroseconds(SETTLE_MICROS);
            for (uint8_t c = 0; c < _columns; c++) {
                read[c] = (digitalRead(_columnPins[c]) == LOW) ? 1 : 0;
                closed += read[c];
            }
            // Drive the row high for a moment before it is released. This brings the columns
            // that it pulled low back to high at once, without waiting for the resistors
            digitalWrite(_rowPins[r], HIGH);
            pinMode(_rowPins[r], INPUT);
        }

        // Without diodes, three closed switches at the corners of a rectangle make the
        // fourth corner read as closed. Mark every rectangle whose four corners read as closed
        if (!_diodes && (closed >= 4)) {
            for (uint8_t r1 = 0; r1 + 1 < _rows; r1++) {
                uint8_t* a = _read + r1 * _columns;
                for (uint8_t r2 = r1 + 1; r2 < _rows; r2++) {
                    uint8_t* b = _read + r2 * _columns;
                    for (uint8_t c1 = 0; c1 + 1 < _columns; c1++) {
                        if (!(a[c1] & b[c1] & 1)) continue;
                        for (uint8_t c2 = c1 + 1; c2 < _columns; c2++) {
                            if (!(a[c2] & b[c2] & 1)) continue;
                            a[c1] |= 2;
                            a[c2] |= 2;
                            b[c1] |= 2;
                            b[c2] |= 2;
                        }
                    }
                }
            }
        }

        // A switch in a marked rectangle stays as it was
        uint8_t count = _rows * _columns;
        for (uint8_t i = 0; i < count; i++) {
            if (!(_read[i] & 2)) _down[i] = (_read[i] != 0);
        }
    }

    void PinMatrix::update(float_t dt) {
        _scanTime += dt;
        if (_scanTime >= SCAN_INTERVAL) {
            _scanTime = 0;
            _scan();
        }
        if (_key) {
            uint8_t count = _rows * _columns;
            for (uint8_t i = 0; i < count; i++) _key[i].update(_down[i], dt, _repeatPeriod, _firstRepeatPeriod);
        }
    }

    bool PinMatrix::button(uint8_t output) {
        if (output >= _rows * _columns) return false;
        return _key ? _key[output].state : _down[output];
    }

    bool PinMatrix::buttonIsKey(uint8_t output) {
        return _keys && (output < _rows * _columns);
    }

    PinEncoder* PinEncoder::_slots[PinEncoder::MAX_INTERRUPT_ENCODERS] = {};

    void PinEncoder::_interrupt0() { if (_slots[0]) _slots[0]->_read(); }
    void PinEncoder::_interrupt1() { if (_slots[1]) _slots[1]->_read(); }
    void PinEncoder::_interrupt2() { if (_slots[2]) _slots[2]->_read(); }
    void PinEncoder::_interrupt3() { if (_slots[3]) _slots[3]->_read(); }

    PinEncoder::PinEncoder(uint8_t pinA, uint8_t pinB, uint8_t switchPin, bool internalPull) {
        _pinA = pinA;
        _pinB = pinB;
        _switchPin = switchPin;
        _internalPull = internalPull;
    }

    PinEncoder::~PinEncoder() {
        if (_slot == 255) return;
        detachInterrupt(digitalPinToInterrupt(_pinA));
        detachInterrupt(digitalPinToInterrupt(_pinB));
        _slots[_slot] = 0;
    }

    void PinEncoder::stepsPerDetent(uint8_t steps) {
        _steps = ((steps == 1) || (steps == 2)) ? steps : 4;
    }

    uint8_t PinEncoder::stepsPerDetent() {
        return _steps;
    }

    void PinEncoder::invert(bool invert) {
        _invert = invert;
    }

    bool PinEncoder::invert() {
        return _invert;
    }

    void PinEncoder::polled(bool polled) {
        _polled = polled;
    }

    bool PinEncoder::polled() {
        return _polled;
    }

    bool PinEncoder::begin() {
        pinMode(_pinA, _internalPull ? INPUT_PULLUP : INPUT);
        pinMode(_pinB, _internalPull ? INPUT_PULLUP : INPUT);
        if (_switchPin != 255) pinMode(_switchPin, _internalPull ? INPUT_PULLUP : INPUT);

        // The knob rests at a detent, so the state of the signals now is the state of a detent
        _state = ((digitalRead(_pinA) == HIGH) ? 1 : 0) | ((digitalRead(_pinB) == HIGH) ? 2 : 0);
        _rest = _state;
        _changes = 0;
        _count = 0;
        _moved = 0;

        if (_polled || (_slot != 255)) return true;
        // Read the signals in an interrupt on both pins, if the pins have one and a function is free
        int interruptA = digitalPinToInterrupt(_pinA);
        int interruptB = digitalPinToInterrupt(_pinB);
        static void (* const functions[MAX_INTERRUPT_ENCODERS])() = { _interrupt0, _interrupt1, _interrupt2, _interrupt3 };
        if ((interruptA >= 0) && (interruptB >= 0)) {
            for (uint8_t i = 0; i < MAX_INTERRUPT_ENCODERS; i++) {
                if (_slots[i]) continue;
                _slots[i] = this;
                _slot = i;
                attachInterrupt(interruptA, functions[i], CHANGE);
                attachInterrupt(interruptB, functions[i], CHANGE);
                break;
            }
        }
        if (_slot == 255) _polled = true;
        return true;
    }

    void PinEncoder::_read() {
        uint8_t state = ((digitalRead(_pinA) == HIGH) ? 1 : 0) | ((digitalRead(_pinB) == HIGH) ? 2 : 0);
        if (state == _state) return;
        // The direction of each change from one state (row) to the next (column). The
        // signals change one at a time: 3, 2, 0, 1, 3 while turning clockwise (A changes
        // first). 0 is no change, or both signals changed, which has no direction
        static const int8_t direction[4][4] = {
            { 0, 1, -1, 0 },
            { -1, 0, 0, 1 },
            { 1, 0, 0, -1 },
            { 0, -1, 1, 0 }
        };
        _changes += direction[_state][state];
        _state = state;

        // Count a detent when the signals reach the state of one
        bool detent = (_steps == 1) || (state == _rest) || ((_steps == 2) && (state == (_rest ^ 3)));
        if (!detent) return;
        // With 4 changes per detent, 2 are enough: one change that was not seen (both
        // signals then change at once) does not lose the detent. A bounce at the detent
        // gives 0 changes and is not counted
        int8_t needed = (_steps == 4) ? 2 : 1;
        if (_changes >= needed) _count += _invert ? -1 : 1;
        else if (_changes <= -needed) _count += _invert ? 1 : -1;
        _changes = 0;
    }

    void PinEncoder::update(float_t dt) {
        if (_polled) {
            _read();
            _moved = _count;
            _count = 0;
            return;
        }
        // Take the count of the interrupt, with interrupts off for that moment
        noInterrupts();
        _moved = _count;
        _count = 0;
        interrupts();
    }

    int32_t PinEncoder::motion(uint8_t output) {
        return (output == 0) ? _moved : 0;
    }

    bool PinEncoder::button(uint8_t output) {
        if ((output != 0) || (_switchPin == 255)) return false;
        return digitalRead(_switchPin) == LOW;
    }

    bool PinEncoder::mapStandardEvents(Input* input) {
        uint8_t id = input->unusedMotion();
        if (id == 255) return false;
        input->mapMotion(id, this, 0);
        input->mapMotionEvent(id, MoveType::move_positive, Event::input_next);
        input->mapMotionEvent(id, MoveType::move_negative, Event::input_previous);
        if (_switchPin == 255) return true;
        id = input->unusedButton();
        if (id == 255) return false;
        input->mapButton(id, this, 0);
        input->mapEvent(id, ClickType::click, Event::input_action);
        input->mapEvent(id, ClickType::hold, Event::input_back);
        return true;
    }

} // namespace craft

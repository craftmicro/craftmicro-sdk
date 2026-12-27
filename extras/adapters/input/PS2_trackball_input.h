#pragma once

/**
 * Craft Micro input adapter for a trackball or mouse with a PS/2 interface,
 * for example the Logitech T-SBC12 trackball module. It needs no library and
 * does not use the rest of the SDK.
 *
 * A PS/2 device has four connections:
 *   - VCC: normally 5 V
 *   - GND
 *   - CLK (clock) and DTA (data): open-collector lines with pull-up resistors
 *     to VCC. The device produces the clock (10 to 17 kHz). Each line is high
 *     unless the device or the board pulls it low.
 *
 * With the device on 5 V the two lines idle at 5 V. Connect them directly
 * only to pins that tolerate 5 V. For a board with 3.3 V pins that do not
 * (Teensy 3.6, Teensy 4.x, ESP32), put a bidirectional level shifter of the
 * kind made for I2C (a MOSFET and two pull-up resistors per line) between the
 * device and the pins. A resistor divider does not work, because both lines
 * carry signals in both directions.
 *
 * The clock pin must be a pin that can call an interrupt. Each bit from the
 * device is read in an interrupt on the falling edge of the clock, so
 * movement is collected while the sketch does other work. Call read() once
 * per frame to get the movement since the last call.
 *
 * Only one PS2Trackball can be used at a time.
 *
 * On an ESP32 the interrupt code is in flash, not in RAM (IRAM_ATTR on
 * functions that are defined in a class does not link). The framework delays
 * such an interrupt while the sketch writes to flash, so a byte that arrives
 * during a flash write is lost and the movement in it with it.
 *
 * Tested on:
 *   - No board yet. It compiles for Teensy 3.6, Teensy 4.1 and ESP32-S3
 */

#include <Arduino.h>

namespace craft {

    /**
     * @brief Reads the movement of a PS/2 trackball or mouse
     */
    class PS2Trackball {
    public:
        /**
         * @brief Construct a new PS2Trackball object
         *
         * @param clockPin  Pin connected to the device's clock line. It must be
         *                  able to call an interrupt
         * @param dataPin   Pin connected to the device's data line
         * @param internalPullups   true: the pins use the processor's pull-up
         *                  resistors while they do not pull the line low. Use it
         *                  only when the lines have no other pull-up resistors,
         *                  never with a device on 5 V
         */
        PS2Trackball(uint8_t clockPin, uint8_t dataPin, bool internalPullups = false) {
            _clock = clockPin;
            _data = dataPin;
            _releaseMode = internalPullups ? INPUT_PULLUP : INPUT;
        }

        ~PS2Trackball() {
            end();
        }

        /**
         * @brief Reset the device and start it sending movement
         *
         * Takes about 0.5 s, because the device tests itself after a reset.
         *
         * @param sampleRate    Reports per second while the ball moves: 10, 20,
         *                      40, 60, 80, 100 or 200
         * @param resolution    0 to 3: counts per millimetre are 1, 2, 4 or 8
         *                      (the meaning for a trackball depends on the device)
         * @return true if the device answered every command
         */
        bool begin(uint8_t sampleRate = 100, uint8_t resolution = 3) {
            end();
            _release(_clock);
            _release(_data);
            _instance() = this;
            _commandMode = true;
            _sending = false;
            _bitCount = 0;
            attachInterrupt(digitalPinToInterrupt(_clock), _clockInterrupt, FALLING);
            _attached = true;

            // Reset. The device answers 0xFA at once, then 0xAA and its ID
            // (0x00) when its self-test has passed
            bool ok = false;
            for (uint8_t attempt = 0; attempt < 3 && !ok; attempt++) {
                uint8_t value = 0;
                ok = _command(0xFF) && _waitByte(value, 1500) && value == 0xAA && _waitByte(value, 100) && value == 0x00;
                if (!ok) delay(200);
            }
            ok = ok && _command(0xF3) && _command(sampleRate);  // Set sample rate
            ok = ok && _command(0xE8) && _command(resolution);  // Set resolution
            ok = ok && _command(0xF4);                          // Start sending movement

            noInterrupts();
            _dx = 0;
            _dy = 0;
            _buttons = 0;
            _packetIndex = 0;
            _wasReset = false;
            _commandMode = false;
            interrupts();
            _ready = ok;
            return ok;
        }

        /**
         * @brief Stop reading the device and release both pins
         */
        void end() {
            if (!_attached) return;
            detachInterrupt(digitalPinToInterrupt(_clock));
            _attached = false;
            _ready = false;
            if (_instance() == this) _instance() = nullptr;
        }

        /**
         * @brief Get the movement since the last call
         *
         * @param dx    Set to the movement to the right, in counts (negative is left)
         * @param dy    Set to the movement down, in counts (negative is up), so
         *              that it matches the y direction of the display. Which way
         *              is "right" and "down" depends on how the device is mounted
         * @return true if the ball moved
         */
        bool read(int16_t& dx, int16_t& dy) {
            noInterrupts();
            int32_t x = _dx;
            int32_t y = _dy;
            _dx = 0;
            _dy = 0;
            interrupts();
            dx = (int16_t)constrain(x, -32768, 32767);
            dy = (int16_t)constrain(y, -32768, 32767);
            return x != 0 || y != 0;
        }

        /**
         * @brief Get the buttons that are down, as the device last reported them
         *
         * The device reports its buttons only together with movement or when a
         * button changes.
         *
         * @return Bit 0: left button, bit 1: right button, bit 2: middle button
         */
        uint8_t buttons() {
            return _buttons;
        }

        /**
         * @brief Check that the device is started
         *
         * @return false if begin() failed, or if the device has announced a
         *         reset since then (it lost power). It then sends no movement
         *         until begin() is called again
         */
        bool isReady() {
            return _ready && !_wasReset;
        }

    protected:
        uint8_t _clock;
        uint8_t _data;
        uint8_t _releaseMode;
        bool _attached = false;
        bool _ready = false;

        // Changed in the interrupt
        volatile bool _sending = false;     // The board is sending a command: ignore clock edges
        volatile bool _commandMode = true;  // Received bytes are answers to commands, not movement
        volatile uint8_t _bitCount = 0;     // Bits of the current byte received so far
        volatile uint8_t _shift = 0;
        volatile uint8_t _ones = 0;
        volatile bool _parityOk = false;
        volatile uint32_t _lastBitTime = 0;
        volatile uint32_t _lastByteTime = 0;
        volatile uint8_t _answer[8];
        volatile uint8_t _answerHead = 0;
        uint8_t _answerTail = 0;
        volatile uint8_t _packetIndex = 0;
        volatile uint8_t _packet[2];
        volatile int32_t _dx = 0;
        volatile int32_t _dy = 0;
        volatile uint8_t _buttons = 0;
        volatile bool _wasReset = false;

        static PS2Trackball*& _instance() {
            static PS2Trackball* instance = nullptr;
            return instance;
        }

        static void _clockInterrupt() {
            PS2Trackball* o = _instance();
            if (o) o->_onClock();
        }

        /**
         * A byte from the device is 11 bits, each valid on the falling edge of
         * the clock: start (0), 8 data bits (lowest first), parity (odd), stop (1)
         */
        void _onClock() {
            if (_sending) return;
            uint32_t now = micros();
            // Bits of one byte are at most 100 microseconds apart. A longer gap
            // means that the previous byte was not completed
            if (now - _lastBitTime > 1000) _bitCount = 0;
            _lastBitTime = now;
            uint8_t bit = digitalRead(_data) ? 1 : 0;

            if (_bitCount == 0) {
                if (bit) return; // Not a start bit
                _shift = 0;
                _ones = 0;
                _bitCount = 1;
            }
            else if (_bitCount <= 8) {
                if (bit) {
                    _shift |= (uint8_t)(1 << (_bitCount - 1));
                    _ones = _ones + 1;
                }
                _bitCount = _bitCount + 1;
            }
            else if (_bitCount == 9) {
                _parityOk = ((_ones + bit) & 1) == 1;
                _bitCount = _bitCount + 1;
            }
            else {
                _bitCount = 0;
                if (bit && _parityOk) _onByte(_shift, now);
                else _packetIndex = 0;
            }
        }

        /**
         * Movement arrives as 3 bytes. Byte 0: bit 0 to 2 buttons, bit 3 always
         * 1, bit 4 x is negative, bit 5 y is negative, bit 6 and 7 overflow.
         * Byte 1: x. Byte 2: y, where up is positive
         */
        void _onByte(uint8_t value, uint32_t now) {
            if (_commandMode) {
                uint8_t next = (_answerHead + 1) & 7;
                _answer[_answerHead] = value;
                _answerHead = next;
                return;
            }
            // The 3 bytes follow each other directly. After a pause, this byte
            // is the first of a packet
            if (now - _lastByteTime > 20000) _packetIndex = 0;
            _lastByteTime = now;

            if (_packetIndex == 0) {
                if (!(value & 0x08)) return; // Not a first byte
                _packet[0] = value;
                _packetIndex = 1;
            }
            else if (_packetIndex == 1) {
                _packet[1] = value;
                _packetIndex = 2;
            }
            else {
                _packetIndex = 0;
                uint8_t flags = _packet[0];
                // After power-on the device sends 0xAA 0x00 and then nothing
                if (flags == 0xAA && _packet[1] == 0x00) {
                    _wasReset = true;
                    // This byte is the first byte of the next packet, if any
                    if (value & 0x08) {
                        _packet[0] = value;
                        _packetIndex = 1;
                    }
                    return;
                }
                if (flags & 0xC0) return; // Overflow: the counts are not valid
                _dx += (int32_t)_packet[1] - ((flags & 0x10) ? 256 : 0);
                _dy -= (int32_t)value - ((flags & 0x20) ? 256 : 0);
                _buttons = flags & 0x07;
            }
        }

        void _low(uint8_t pin) {
            digitalWrite(pin, LOW);
            pinMode(pin, OUTPUT);
            digitalWrite(pin, LOW);
        }

        void _release(uint8_t pin) {
            pinMode(pin, _releaseMode);
        }

        bool _waitPin(uint8_t pin, uint8_t level, uint32_t timeoutMicros) {
            uint32_t start = micros();
            while (digitalRead(pin) != level) {
                if (micros() - start > timeoutMicros) return false;
            }
            return true;
        }

        /**
         * Send one byte to the device. The board asks for the clock by holding
         * the clock line low for at least 100 microseconds and then the data
         * line low. The device then produces 11 clock pulses and reads the data
         * line on each rising edge
         */
        bool _write(uint8_t value) {
            _sending = true;
            _low(_clock);
            delayMicroseconds(150);
            _low(_data);
            delayMicroseconds(10);
            _release(_clock);

            bool ok = _waitPin(_clock, LOW, 20000); // The device reads the start bit
            uint8_t ones = 0;
            for (uint8_t i = 0; i < 9 && ok; i++) {
                uint8_t bit;
                if (i < 8) {
                    bit = (value >> i) & 1;
                    ones += bit;
                }
                else {
                    bit = (ones & 1) ? 0 : 1; // Odd parity
                }
                if (bit) _release(_data);
                else _low(_data);
                ok = _waitPin(_clock, HIGH, 2000) && _waitPin(_clock, LOW, 2000);
            }
            // Stop bit: the device reads it on the next rising edge. Waiting for
            // that edge also gives the data line time to rise
            _release(_data);
            ok = ok && _waitPin(_clock, HIGH, 2000);
            // The device acknowledges with data low for one clock pulse
            ok = ok && _waitPin(_data, LOW, 2000) && _waitPin(_clock, LOW, 2000);
            ok = ok && _waitPin(_clock, HIGH, 2000) && _waitPin(_data, HIGH, 2000);
            _release(_clock);
            _bitCount = 0;
            _sending = false;
            return ok;
        }

        /**
         * Wait for the next byte that the device sent in answer to a command
         */
        bool _waitByte(uint8_t& value, uint32_t timeoutMillis) {
            uint32_t start = millis();
            while (_answerTail == _answerHead) {
                if (millis() - start > timeoutMillis) return false;
            }
            value = _answer[_answerTail];
            _answerTail = (_answerTail + 1) & 7;
            return true;
        }

        /**
         * Send a command or its argument and wait for the device to
         * acknowledge it (0xFA). The device answers 0xFE to ask for it again
         */
        bool _command(uint8_t value) {
            for (uint8_t attempt = 0; attempt < 3; attempt++) {
                noInterrupts();
                _answerTail = _answerHead; // Discard older answers
                interrupts();
                uint8_t answer = 0;
                if (_write(value) && _waitByte(answer, 50) && answer == 0xFA) return true;
                delay(5);
            }
            return false;
        }
    };

} // namespace craft

#pragma once

/**
 * Minimal stand-in for the Arduino framework, so that the SDK can be compiled
 * and tested on the host computer. Only declares what the tested code uses.
 */

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

using std::max;
using std::min;

typedef bool boolean;

#define F(string_literal) (string_literal)
#define INPUT 0
#define OUTPUT 1
#define INPUT_PULLUP 2
#define INPUT_PULLDOWN 3
#define LOW 0
#define HIGH 1

uint32_t micros();
uint32_t millis();
void delay(uint32_t ms);
void pinMode(int pin, int mode);
int digitalRead(int pin);
void digitalWrite(int pin, int level);
void delayMicroseconds(uint32_t us);
int analogRead(int pin);

// Value that digitalRead returns for each pin. Tests set this to simulate a button
extern int testPinState[64];
// The mode that pinMode last set for each pin, and the level that digitalWrite last wrote
extern int testPinMode[64];
extern int testPinWrite[64];
// If set, digitalRead returns the result of this function instead of testPinState.
// Tests set it to simulate a circuit whose reading depends on what other pins drive
extern int (*testDigitalReadHook)(int pin);
// Value that analogRead returns for each pin, 0 to 1023
extern int testAnalogState[64];

struct SerialStub {
    void begin(int) {}
    operator bool() { return true; }
    template <class T> void print(T) {}
    template <class T> void println(T) {}
};
extern SerialStub Serial;

#include "Arduino.h"

SerialStub Serial;

// Each call advances the clock by 50ms, so every App::update renders a frame
uint32_t micros() {
    static uint32_t now = 0;
    return now += 50000;
}
uint32_t millis() { return micros() / 1000; }
void delay(uint32_t) {}
int testPinMode[64] = {};
int testPinWrite[64] = {};
int (*testDigitalReadHook)(int pin) = 0;
void pinMode(int pin, int mode) {
    if ((pin >= 0) && (pin < 64)) testPinMode[pin] = mode;
}
void digitalWrite(int pin, int level) {
    if ((pin >= 0) && (pin < 64)) testPinWrite[pin] = level;
}
void delayMicroseconds(uint32_t) {}
int testPinState[64] = {};
int digitalRead(int pin) {
    if (testDigitalReadHook) return testDigitalReadHook(pin);
    return ((pin >= 0) && (pin < 64)) ? testPinState[pin] : LOW;
}
int testAnalogState[64] = {};
int analogRead(int pin) { return ((pin >= 0) && (pin < 64)) ? testAnalogState[pin] : 0; }
void (*testInterruptFunction[64])() = {};
void attachInterrupt(int interrupt, void (*function)(), int) {
    if ((interrupt >= 0) && (interrupt < 64)) testInterruptFunction[interrupt] = function;
}
void detachInterrupt(int interrupt) {
    if ((interrupt >= 0) && (interrupt < 64)) testInterruptFunction[interrupt] = 0;
}
void noInterrupts() {}
void interrupts() {}

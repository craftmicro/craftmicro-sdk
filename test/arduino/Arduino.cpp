#include "Arduino.h"

SerialStub Serial;

// Each call advances the clock by 50ms, so every App::update renders a frame
uint32_t micros() {
    static uint32_t now = 0;
    return now += 50000;
}
uint32_t millis() { return micros() / 1000; }
void delay(uint32_t) {}
void pinMode(int, int) {}
int digitalRead(int) { return LOW; }

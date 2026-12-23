#include <CraftMicro.h>
#include "TFT_eSPI_display.h"
#include "BenchmarkScene.h"

using namespace craft;

// Pixel scale of the display. At 2, the stage is half the display size in each direction
// and the scene uses its compact layout
#ifndef BENCHMARK_PIXEL_SCALE
#define BENCHMARK_PIXEL_SCALE 1
#endif

// Number of frames to time in each mode
#define BENCHMARK_FRAMES 100

App* app;
BenchmarkScene* scene;

const BenchmarkMode modes[] = { BenchmarkMode::Idle, BenchmarkMode::Animated, BenchmarkMode::Full };
const char* modeNames[] = { "idle", "animated", "full" };
int modeIndex = 0;
uint32_t frames = 0;
uint32_t totalMicros = 0;

void setup() {
    // Create a new application
    app = new App(new TFTeSPIDisplay(1, BENCHMARK_PIXEL_SCALE));
    app->serialBegin(true);

    // Render on every update, so that each call to app->update() is one frame
    app->setRenderFPS(0);

    scene = new BenchmarkScene(app);
    scene->setMode(modes[modeIndex]);
}

void loop() {
    // Time one frame: update and render
    scene->step();
    uint32_t start = micros();
    app->update();
    totalMicros += micros() - start;

    // Print the average frame time, then change to the next mode
    if (++frames == BENCHMARK_FRAMES) {
        Serial.print(modeNames[modeIndex]);
        Serial.print(F(": microseconds per frame = "));
        Serial.println(totalMicros / frames);
        frames = 0;
        totalMicros = 0;
        modeIndex = (modeIndex + 1) % 3;
        scene->setMode(modes[modeIndex]);
    }
}

/**
 * Host benchmark for the renderer. Builds the scene from examples/012-benchmark and
 * renders it to a display that stores the pixels in memory.
 *
 * Measured: processor time per frame on the host (compositing only).
 * Counted: pixels sent, calls to the display, and address windows opened. On real
 * hardware the bus transfer is usually the slowest step, and the host cannot time it.
 * "bus" is a calculated time for the pixel data alone at BUS_HZ, with no per-call cost.
 *
 * Usage: craftBenchmark [output folder for .ppm images]
 */
#include <chrono>
#include <cstdio>
#include <string>
#include <vector>
#include "012-benchmark/BenchmarkScene.h"

using namespace craft;

#define BUS_HZ 40000000.0
#ifndef WIDTH
#define WIDTH 320
#define HEIGHT 240
#endif
#define WARMUP_FRAMES 5
#define TIMED_FRAMES 200
#define RUNS 5

class BenchDisplay : public Display {
public:
    std::vector<uint16_t> image;
    uint64_t pixels = 0;
    uint64_t calls = 0;
    uint64_t windows = 0;
    int wx = 0, wy = 0, ww = 0, wh = 0, cursor = 0;

    BenchDisplay() {
        pixelFormat = PixelFormat::RGB565;
        width = WIDTH;
        height = HEIGHT;
        pixelScale = 1;
        image.resize(WIDTH * HEIGHT);
    }
    void resetCounters() {
        pixels = calls = windows = 0;
    }
    void drawBegin(ClipRect* area) override {
        wx = area->x; wy = area->y; ww = area->width; wh = area->height;
        cursor = 0;
        windows++;
    }
    void drawPixels565(const uint16_t* data, int count) override {
        calls++;
        pixels += count;
        while (count--) {
            int x = wx + cursor % ww;
            int y = wy + cursor / ww;
            if (x < WIDTH && y < HEIGHT) image[y * WIDTH + x] = *data;
            data++;
            cursor++;
        }
    }
};

struct Result {
    double micros = 1e12;
    double pixels = 0, calls = 0, windows = 0;
    uint32_t hash = 0;
};

static void writePPM(const std::string& path, const std::vector<uint16_t>& image) {
    FILE* f = fopen(path.c_str(), "wb");
    if (!f) return;
    fprintf(f, "P6\n%d %d\n255\n", WIDTH, HEIGHT);
    for (uint16_t c : image) {
        uint8_t rgb[3] = {
            (uint8_t)(((c >> 11) & 0x1f) << 3),
            (uint8_t)(((c >> 5) & 0x3f) << 2),
            (uint8_t)((c & 0x1f) << 3)
        };
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
}

static Result run(BenchmarkMode mode, const char* name, const char* outDir) {
    Result best;
    for (int r = 0; r < RUNS; r++) {
        // The app and scene are not deleted: pooled objects are reused by the next run
        BenchDisplay* display = new BenchDisplay();
        App* app = new App(display);
        BenchmarkScene* scene = new BenchmarkScene(app);
        scene->setMode(mode);
        for (int i = 0; i < WARMUP_FRAMES; i++) {
            scene->step();
            app->update();
        }
        display->resetCounters();
        auto start = std::chrono::steady_clock::now();
        for (int i = 0; i < TIMED_FRAMES; i++) {
            scene->step();
            app->update();
        }
        auto end = std::chrono::steady_clock::now();
        double micros = std::chrono::duration<double, std::micro>(end - start).count() / TIMED_FRAMES;
        if (micros < best.micros) best.micros = micros;
        best.pixels = (double)display->pixels / TIMED_FRAMES;
        best.calls = (double)display->calls / TIMED_FRAMES;
        best.windows = (double)display->windows / TIMED_FRAMES;
        uint32_t hash = 2166136261u;
        for (uint16_t c : display->image) hash = (hash ^ c) * 16777619u;
        best.hash = hash;
        if (r == 0 && outDir) writePPM(std::string(outDir) + "/" + name + ".ppm", display->image);
    }
    printf("%-9s cpu %9.1f us/frame | pixels %8.1f | calls %8.1f | windows %5.2f | bus %8.1f us | hash %08x\n",
        name, best.micros, best.pixels, best.calls, best.windows, best.pixels * 16.0 / BUS_HZ * 1e6, best.hash);
    return best;
}

int main(int argc, char** argv) {
    const char* outDir = argc > 1 ? argv[1] : nullptr;
    run(BenchmarkMode::Idle, "idle", outDir);
    run(BenchmarkMode::Animated, "animated", outDir);
    run(BenchmarkMode::Full, "full", outDir);
    return 0;
}

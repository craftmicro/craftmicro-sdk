/**
 * Host benchmark for the renderer. Builds the scene from examples/012-benchmark and
 * renders it to a display that stores the pixels in memory. It then does the same
 * with the scene from examples/027-shape (a vector drawing that turns and changes
 * size), as three rows:
 *
 *   shape      the scene as the example runs it, one frame per 1/30 second
 *   shapestill the drawing stays as it is and is redrawn in every frame, so its
 *              points are not calculated again
 *   shapefull  as "shape", and the whole display is redrawn in every frame
 *
 * Four rows compare fills. Each redraws the whole display in every frame, and nothing
 * moves:
 *
 *   iconflat   the icon of examples/027-shape at its own size, over the background
 *              color of the stage
 *   icongrad   the same icon with its background, a radial gradient with rings that
 *              are ellipses (resources/craftmicro_icon.h): a Shape that covers the display
 *   boxradial  a Box that covers the display, filled with a RadialGradient
 *   boxellipse the same Box filled with an EllipticalGradient
 *
 * Two rows draw the Craft Micro logo (resources/craftmicro_logo.h: 254 edges, of which
 * 205 are curves, and up to 30 edges on one line) over the gradient background of
 * examples/027-shape:
 *
 *   logo       the logo at 0.8 of its size turns by 3 degrees per frame, so its points
 *              are calculated again in every frame and the area around it is redrawn
 *   logostill  the logo at its own size, not turned. The whole display is redrawn in
 *              every frame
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
#include <functional>
#include <string>
#include <vector>
#include "012-benchmark/BenchmarkScene.h"
#include "027-shape/ShapeScene.h"
#include "resources/craftmicro_icon.h"
#include "resources/craftmicro_logo.h"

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

/**
 * Time one scene
 * @param name The name of the row, and of the image
 * @param outDir The folder for the image of the last frame, or null
 * @param setup Builds the scene for an app and returns the function that changes the
 *        scene before each frame
 */
static Result run(const char* name, const char* outDir, const std::function<std::function<void()>(App*)>& setup) {
    Result best;
    for (int r = 0; r < RUNS; r++) {
        // The app and scene are not deleted: pooled objects are reused by the next run
        BenchDisplay* display = new BenchDisplay();
        App* app = new App(display);
        std::function<void()> step = setup(app);
        for (int i = 0; i < WARMUP_FRAMES; i++) {
            step();
            app->update();
        }
        display->resetCounters();
        auto start = std::chrono::steady_clock::now();
        for (int i = 0; i < TIMED_FRAMES; i++) {
            step();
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
    printf("%-10s cpu %9.1f us/frame | pixels %8.1f | calls %8.1f | windows %5.2f | bus %8.1f us | hash %08x\n",
        name, best.micros, best.pixels, best.calls, best.windows, best.pixels * 16.0 / BUS_HZ * 1e6, best.hash);
    return best;
}

/**
 * The scene of examples/012-benchmark in one of its modes
 */
static std::function<void()> benchmarkScene(App* app, BenchmarkMode mode) {
    BenchmarkScene* scene = new BenchmarkScene(app);
    scene->setMode(mode);
    return [scene]() { scene->step(); };
}

int main(int argc, char** argv) {
    const char* outDir = argc > 1 ? argv[1] : nullptr;
    run("idle", outDir, [](App* app) { return benchmarkScene(app, BenchmarkMode::Idle); });
    run("animated", outDir, [](App* app) { return benchmarkScene(app, BenchmarkMode::Animated); });
    run("full", outDir, [](App* app) { return benchmarkScene(app, BenchmarkMode::Full); });

    // 200 frames of 1/30 second are 6.7 seconds of the example: most of one cycle of
    // the size of the icon (8 seconds), from its middle size up to the largest and
    // down to the smallest
    run("shape", outDir, [](App* app) {
        ShapeScene* scene = new ShapeScene(app);
        return std::function<void()>([scene]() { scene->update((float_t)1 / 30); });
    });
    run("shapestill", outDir, [](App* app) {
        ShapeScene* scene = new ShapeScene(app);
        // The largest size of the icon
        scene->update(2);
        return std::function<void()>([scene]() { scene->icon->dirty(); });
    });
    run("shapefull", outDir, [](App* app) {
        ShapeScene* scene = new ShapeScene(app);
        return std::function<void()>([scene, app]() {
            scene->update((float_t)1 / 30);
            app->stage->dirty();
        });
    });

    // The icon in the middle of the stage at the size of the drawing (320 x 240)
    run("iconflat", outDir, [](App* app) {
        app->stage->backgroundColor(0x81776c);
        Shape* icon = Shape::Create(&craftmicro_icon_flat);
        icon->position(WIDTH / 2, HEIGHT / 2);
        app->stage->addChild(icon);
        return std::function<void()>([app]() { app->stage->dirty(); });
    });
    run("icongrad", outDir, [](App* app) {
        Shape* icon = Shape::Create(&craftmicro_icon);
        icon->position(WIDTH / 2, HEIGHT / 2);
        // The drawing is 320 x 240 pixels. On a stage of another size it still covers the stage
        float_t scaleX = (float_t)WIDTH / 320, scaleY = (float_t)HEIGHT / 240;
        icon->scale(scaleX > scaleY ? scaleX : scaleY);
        app->stage->addChild(icon);
        return std::function<void()>([app]() { app->stage->dirty(); });
    });
    // The stops of the gradient of the icon, in a gradient object on a Box
    auto gradientBox = [](App* app, Gradient* gradient) {
        gradient->stop(0, 0x81776c, 1.0, 0.0)->stop(1, 0x776e64, 1.0, 0.57)->stop(2, 0x625b52, 1.0, 0.8)->stop(3, 0x4e4841, 1.0, 1.0);
        Box* box = Box::Create(0, 0, WIDTH, HEIGHT);
        box->gradient = gradient;
        app->stage->addChild(box);
        return std::function<void()>([app]() { app->stage->dirty(); });
    };
    run("boxradial", outDir, [gradientBox](App* app) {
        RadialGradient* gradient = RadialGradient::Create(4);
        gradient->position(WIDTH / 2, HEIGHT / 2, WIDTH, HEIGHT / 2);
        return gradientBox(app, gradient);
    });
    run("boxellipse", outDir, [gradientBox](App* app) {
        EllipticalGradient* gradient = EllipticalGradient::Create(4);
        gradient->ellipse(WIDTH / 2, HEIGHT / 2, WIDTH / 2, HEIGHT / 2, 30);
        return gradientBox(app, gradient);
    });

    // The logo over the background of examples/027-shape
    auto logoScene = [](App* app) {
        Shape* background = Shape::Create(&craftmicro_background);
        background->position(WIDTH / 2, HEIGHT / 2);
        float_t scaleX = (float_t)WIDTH / 320, scaleY = (float_t)HEIGHT / 240;
        float_t cover = scaleX > scaleY ? scaleX : scaleY;
        background->scale(cover > 1 ? cover : 1);
        app->stage->addChild(background);
        Shape* logo = Shape::Create(&craftmicro_logo);
        logo->position(WIDTH / 2, HEIGHT / 2);
        app->stage->addChild(logo);
        return logo;
    };
    run("logo", outDir, [logoScene](App* app) {
        Shape* logo = logoScene(app);
        logo->scale((float_t)0.8);
        return std::function<void()>([logo]() { logo->rotation(logo->rotation() + 3); });
    });
    run("logostill", outDir, [logoScene](App* app) {
        logoScene(app);
        return std::function<void()>([app]() { app->stage->dirty(); });
    });
    return 0;
}

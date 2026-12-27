#include <CraftMicro.h>
#include "libxm_music.h"
#include "012-benchmark/BenchmarkScene.h"
#include "resources/napping_on_a_cloud.h"

// The display and the audio output depend on the board
#if defined(ARDUINO_ARCH_ESP32)
#include "TFT_eSPI_display.h"
#include "ESP32_USB_stream_audio.h"
#elif defined(__IMXRT1062__)
#include "ILI9341_t3_display.h"
#include "Teensy4_MQS_audio.h"
#else
#include "ILI9341_t3_display.h"
#include "Teensy3_DAC_audio.h"
#endif

using namespace craft;

/**
 * Draws the benchmark scene at 30 frames per second while music plays.
 *
 * It shows that audio does not depend on drawing: the audio output supplies
 * itself from an interrupt (Teensy) or a task on the other processor
 * core (ESP32), so the music does not stop or stutter during a slow frame.
 *
 * The music is "Napping on a Cloud" by congusbongus, released as CC0 (public
 * domain) at https://opengameart.org/content/napping-on-a-cloud. The file
 * contains no jump commands: it plays again from its start because XmMusic
 * repeats music by default (see setRepeat).
 *
 * This example needs craftmicro-libxm, and the sketch must be compiled with
 * -DXM_SAMPLE_TYPE=int8_t, because resources/napping_on_a_cloud.h was made
 * with that option. See extras/adapters/README.md.
 *
 * On an ESP32 the audio is sent over USB and the serial port carries nothing
 * else, so this sketch prints nothing there. Listen with usb_listen_macos.c
 * from craftmicro-libxm.
 */

// Pixel scale of the display. At 2, the stage is half the display size in each direction
// and the scene uses its compact layout
#ifndef BENCHMARK_PIXEL_SCALE
#define BENCHMARK_PIXEL_SCALE 1
#endif

// Frames per second of the audio on a Teensy 4
#ifndef MUSIC_SAMPLE_RATE
#define MUSIC_SAMPLE_RATE 24000
#endif

// Volume of the music, 0.0 to 1.0
#ifndef MUSIC_VOLUME
#define MUSIC_VOLUME 1.0f
#endif

App* app;
BenchmarkScene* scene;
XmMusic* music;

// ESP32: a display driven by TFT_eSPI, and audio over USB.
// Teensy 4.0 or 4.1: an ILI9341 display, and audio on the MQS pins 10 and 12.
// Teensy 3.5 or 3.6: an ILI9341 display, and audio on the DAC pins A21 and A22
#if defined(ARDUINO_ARCH_ESP32)
typedef TFTeSPIDisplay ExampleDisplay;
ESP32UsbStreamAudio audio;
#elif defined(__IMXRT1062__)
typedef ILI9341t3Display ExampleDisplay;
Teensy4MqsAudio audio(MUSIC_SAMPLE_RATE);
#else
typedef ILI9341t3Display ExampleDisplay;
// true: the DAC uses its internal 1.2 V reference, so that noise which the
// display puts on the 3.3 V supply does not reach the audio
Teensy3DacAudio audio(24000, true);
#endif

// Called once per rendered frame, before the frame is drawn
bool onRenderFrame(uint32_t event, void* data) {
    scene->step();

#if !defined(ARDUINO_ARCH_ESP32)
    // Once per 5 seconds, print how much processor time the music takes
    if (scene->frame % 150 == 0) {
        Serial.print(F("music: percent of processor time = "));
        Serial.print(audio.loadPermille / 10.0f);
        Serial.print(F(", times the audio ran out = "));
        Serial.println(audio.underruns);
    }
#endif
    return true;
}

void setup() {
    // Create a new application
#if defined(__IMXRT1062__)
    // The display's chip select is on pin 9 and its MISO is not connected,
    // because pins 10 and 12 are the MQS outputs
    app = new App(new ExampleDisplay(1, BENCHMARK_PIXEL_SCALE, 9, 15, 4, 11, 13, 255, 6));
#else
    app = new App(new ExampleDisplay(1, BENCHMARK_PIXEL_SCALE));
#endif
    Serial.begin(115200);

    // Draw 30 frames per second
    app->setRenderFPS(30);

    // Some objects change on every frame, and only the areas that changed are redrawn
    scene = new BenchmarkScene(app);
    scene->setMode(BenchmarkMode::Animated);
    app->messenger->addListener(Event::update_render, new CallbackListener(onRenderFrame));

    // Start the music. It repeats when it reaches its end
    music = new XmMusic(napping_on_a_cloud, napping_on_a_cloud_size);
    music->setRepeat(true);
    music->setVolume(MUSIC_VOLUME);
    if (music->isValid()) audio.begin(music);
}

void loop() {
    app->update();
}

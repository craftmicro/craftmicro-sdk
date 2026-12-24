#include <CraftMicro.h>
#include "libxm_music.h"
#include "015-adaptive-music/AdaptiveMusicView.h"
#include "resources/neon_techno.h"

// The display and the audio output depend on the board
#if defined(ARDUINO_ARCH_ESP32)
#include "TFT_eSPI_display.h"
#include "ESP32_USB_stream_audio.h"
#else
#include "ILI9341_t3_display.h"
#include "Teensy3_DAC_audio.h"
#endif

using namespace craft;

/**
 * Adaptive music: music that a game changes while it plays.
 *
 * The module has four sections. A section is a part of the song that repeats
 * until the game asks for another one. The last section, "main", is also
 * played in four mixes. A mix sets which layers (groups of channels) are
 * heard: "beat" has one layer and each next mix adds one.
 *
 * The sketch goes through them in a sequence that repeats every 64 seconds:
 *
 *    0 s  section "intro"
 *   10 s  section "build"
 *   20 s  section "solo"
 *   30 s  section "main" with mix "beat"
 *   38 s  mix "groove"
 *   46 s  mix "chords"
 *   54 s  mix "full"
 *
 * Every change is asked for at these times and happens at the start of the
 * next bar of the music (up to 1.9 seconds later), so that it is in time
 * with the music. A mix change also fades over one second.
 *
 * The display has a column for each section. The section that plays is
 * green. The column of "main" is divided into a row for each mix, and the
 * mix that plays is green. The picture shows what plays, not what was asked
 * for: it changes at the bar where the music changes.
 *
 * The sections, layers and mixes are described in
 * resources/adaptive_music/neon_techno.json. craftmicro-libxm's
 * pack.sh reads that file and adds the names used below to the header. See
 * the README in that folder and "Adaptive music" in extras/adapters/README.md.
 *
 * The music is "Neon Techno" by Drozerix, which is in the public domain. The
 * module is the artist's file, unchanged.
 *
 * This example needs craftmicro-libxm, and the sketch must be compiled with
 * -DXM_SAMPLE_TYPE=int8_t, because resources/neon_techno.h was made
 * with that option.
 *
 * On an ESP32 the audio is sent over USB and the serial port carries nothing
 * else, so this sketch prints nothing there. Listen with usb_listen_macos.c
 * from craftmicro-libxm.
 */

// Pixel scale of the display. At 2, the picture is half the display size in each direction
#ifndef ADAPTIVE_PIXEL_SCALE
#define ADAPTIVE_PIXEL_SCALE 1
#endif

// Volume of the music, 0.0 to 1.0
#ifndef MUSIC_VOLUME
#define MUSIC_VOLUME 1.0f
#endif

// ESP32: a display driven by TFT_eSPI, and audio over USB.
// Teensy 3.5 or 3.6: an ILI9341 display, and audio on the DAC pins A21 and A22
#if defined(ARDUINO_ARCH_ESP32)
typedef TFTeSPIDisplay ExampleDisplay;
ESP32UsbStreamAudio audio;
#else
typedef ILI9341t3Display ExampleDisplay;
// true: the DAC uses its internal 1.2 V reference, so that noise which the
// display puts on the 3.3 V supply does not reach the audio
Teensy3DacAudio audio(24000, true);
#endif

// The names shown on the display, in the order of the header's numbers
const char* const sectionNames[NEON_TECHNO_SECTION_COUNT] = { "intro", "build", "solo", "main" };
const char* const mixNames[NEON_TECHNO_MIX_COUNT] = { "beat", "groove", "chords", "full" };

// The sequence: at a time, ask for a section and a mix
struct Step {
    uint8_t seconds;
    uint8_t section;
    uint8_t mix;
};
const Step steps[] = {
    {  0, NEON_TECHNO_SECTION_INTRO, NEON_TECHNO_MIX_FULL },
    { 10, NEON_TECHNO_SECTION_BUILD, NEON_TECHNO_MIX_FULL },
    { 20, NEON_TECHNO_SECTION_SOLO,  NEON_TECHNO_MIX_FULL },
    { 30, NEON_TECHNO_SECTION_MAIN,  NEON_TECHNO_MIX_BEAT },
    { 38, NEON_TECHNO_SECTION_MAIN,  NEON_TECHNO_MIX_GROOVE },
    { 46, NEON_TECHNO_SECTION_MAIN,  NEON_TECHNO_MIX_CHORDS },
    { 54, NEON_TECHNO_SECTION_MAIN,  NEON_TECHNO_MIX_FULL },
};
const int stepCount = sizeof(steps) / sizeof(steps[0]);
const uint32_t sequenceSeconds = 64;

App* app;
AdaptiveMusicView* view;
XmMusic* music;
int nextStep = 0;
uint32_t sequenceStart = 0;

// Ask the music for a step of the sequence
void request(const Step& step) {
    if (step.section != music->getSection()) {
        // Another section: at the next bar, with the mix changing at the same bar and no fade.
        // fadeNotes: notes of the old section that still sound are faded out. Without it, a
        // looped sample would continue in every channel that the new section does not use
        music->setMix(step.mix, 0, XmMusic::nextBar);
        music->setSection(step.section, XmMusic::nextBar, XmMusic::fadeNotes);
    } else {
        // Another mix in the same section: at the next bar, with a fade of one second
        music->setMix(step.mix, 1.0f, XmMusic::nextBar);
    }
}

// The mix that plays now. XmMusic reports the volume of each channel, so the
// mix is found from one channel of each layer that the mixes add in turn
// (channel 0 is the first channel)
int playingMix() {
    if (music->getChannelVolume(3) > 0) return NEON_TECHNO_MIX_FULL;      // layer "lead"
    if (music->getChannelVolume(0) > 0) return NEON_TECHNO_MIX_CHORDS;    // layer "chords"
    if (music->getChannelVolume(2) > 0) return NEON_TECHNO_MIX_GROOVE;    // layer "bass"
    return NEON_TECHNO_MIX_BEAT;
}

// Called once per rendered frame, before the frame is drawn
bool onRenderFrame(uint32_t event, void* data) {
    uint32_t seconds = (millis() - sequenceStart) / 1000;
    if (seconds >= sequenceSeconds) {
        // Start the sequence again
        sequenceStart += sequenceSeconds * 1000;
        seconds -= sequenceSeconds;
        nextStep = 0;
    }
    if (nextStep < stepCount && seconds >= steps[nextStep].seconds) {
        request(steps[nextStep]);
        nextStep++;
    }
    view->show(music->getSection(), playingMix());

#if !defined(ARDUINO_ARCH_ESP32)
    // Once per second, print what plays and how much processor time the music takes
    static uint32_t printed = 0;
    if (millis() - printed >= 1000) {
        printed = millis();
        Serial.printf("time=%lu s  section=%s  mix=%s  audio load=%.1f%%  underruns=%lu\n",
            (unsigned long)seconds, sectionNames[music->getSection()], mixNames[playingMix()],
            audio.loadPermille / 10.0f, (unsigned long)audio.underruns);
    }
#endif
    return true;
}

void setup() {
    // Create a new application
    app = new App(new ExampleDisplay(1, ADAPTIVE_PIXEL_SCALE));
    Serial.begin(115200);
    app->setRenderFPS(30);

    view = new AdaptiveMusicView(app, sectionNames, NEON_TECHNO_SECTION_COUNT,
        NEON_TECHNO_SECTION_MAIN, mixNames, NEON_TECHNO_MIX_COUNT);

    // Start the music in its first section
    music = new XmMusic(neon_techno, neon_techno_size);
    music->setAdaptive(&neon_techno_adaptive);
    music->setVolume(MUSIC_VOLUME);
    music->setSection(steps[0].section, XmMusic::now);
    nextStep = 1;
    sequenceStart = millis();
    if (music->isValid()) audio.begin(music);

    app->messenger->addListener(Event::update_render, new CallbackListener(onRenderFrame));
}

void loop() {
    app->update();
}

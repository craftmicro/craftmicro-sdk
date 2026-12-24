#include <CraftMicro.h>
#include "libxm_music.h"
#include "libxm_sfx.h"
#include "resources/napping_on_a_cloud.h"
#include "resources/sfx.h"

// The audio output depends on the board
#if defined(ARDUINO_ARCH_ESP32)
#include "ESP32_USB_stream_audio.h"
#else
#include "Teensy3_DAC_audio.h"
#endif

using namespace craft;

/**
 * Plays sound effects while music plays. It has no display.
 *
 * The effects are in one flash image, resources/sfx.h, made from the WAV
 * files in resources/sfx. An XmSfx plays them and mixes them with the music
 * it was given. The sequence below repeats every 24 seconds:
 *
 *    0 s  Waves start. They loop for the whole sequence, quietly
 *    2 s  Eight water drops, each higher than the one before. They are
 *         played with the "single" flag, so each drop cuts the previous one
 *         and all eight use one slot
 *    5 s  An explosion that moves from the left to the right
 *   10 s  An engine that speeds up and slows down (its pitch is changed
 *         while it plays), and moves from the right to the left
 *   17 s  A tune
 *   23 s  The waves stop
 *
 * Every second time, at 17 s, the music is also replaced by a new copy of
 * itself, which starts from its beginning. This is how a game changes music
 * between levels while its effects continue.
 *
 * The effects are in the public domain (CC0), and so is the music, "Napping
 * on a Cloud" by congusbongus
 * (https://opengameart.org/content/napping-on-a-cloud).
 *
 * This example needs craftmicro-libxm, and the sketch must be compiled with
 * -DXM_SAMPLE_TYPE=int8_t, because both images were made with that option.
 * See extras/adapters/README.md.
 *
 * On an ESP32 the audio is sent over USB and the serial port carries nothing
 * else, so this sketch prints nothing there. Listen with usb_listen_macos.c
 * from craftmicro-libxm.
 */

// The number of effects that can sound at the same time. This sequence needs 3
#ifndef SFX_SLOTS
#define SFX_SLOTS 4
#endif

// Volume of the music, 0.0 to 1.0. It is lowered so that the effects are heard over it
#ifndef MUSIC_VOLUME
#define MUSIC_VOLUME 0.5f
#endif

#if defined(ARDUINO_ARCH_ESP32)
ESP32UsbStreamAudio audio;
#else
// true: the DAC's 1.2 V reference, which gives a line-level output
Teensy3DacAudio audio(24000, true);
#endif

XmSfx* effects;
XmMusic* song;
uint32_t waves = 0;
uint32_t explosion = 0;
uint32_t engine = 0;
uint32_t step = 0;

XmMusic* createMusic() {
    XmMusic* music = new XmMusic(napping_on_a_cloud, napping_on_a_cloud_size);
    music->setVolume(MUSIC_VOLUME);
    return music;
}

void setup() {
    Serial.begin(115200);
    effects = new XmSfx(sfx, sfx_size, SFX_SLOTS);
    song = createMusic();
    while (!effects->isValid() || !song->isValid()) {
        Serial.println("error: an image was rejected (other libxm options?) or there is not enough RAM");
        delay(1000);
    }
    effects->setMusic(song);
#if defined(ARDUINO_ARCH_ESP32)
    audio.ramBytes = song->ramBytes + effects->ramBytes;
#endif
    // The output plays the effects object, which plays the music
    audio.begin(effects);
}

void loop() {
    // One step is 50 ms, and the sequence is 480 steps
    delay(50);
    uint32_t t = step % 480;

    if (t == 0) waves = effects->play(SFX_WAVES, XmSfx::none, 0.6f);
    if (t == 460) effects->stop(waves);

    // Water drops: 8, every 150 ms, each 2 semitones higher
    if (t >= 40 && t < 64 && (t - 40) % 3 == 0) {
        effects->play(SFX_DROP, XmSfx::single, 1, 0, ((t - 40) / 3) * 2.0f);
    }

    // Explosion: starts on the left and moves to the right over 3 seconds
    if (t == 100) explosion = effects->play(SFX_EXPLOSION, XmSfx::priority, 1, -1);
    if (t > 100 && t <= 160) effects->setVolumePan(explosion, 1, -1 + (t - 100) / 30.0f);

    // Engine: 6 seconds. Its pitch rises by an octave and falls again
    if (t == 200) engine = effects->play(SFX_ENGINE, XmSfx::none, 0.3f, 0.8f, -5);
    if (t > 200 && t < 320) {
        float_t position = (t - 200) / 120.0f;                              // 0 to 1
        float_t rise = position < 0.5f ? position * 2 : (1 - position) * 2; // 0 to 1 to 0
        effects->setPitch(engine, -5 + rise * 12);
        // Louder in the middle, as if it passes by
        effects->setVolumePan(engine, 0.3f + rise * 0.7f, 0.8f - position * 1.6f);
    }
    if (t == 320) effects->stop(engine);

    // Tune, and every second time new music
    if (t == 340) {
        effects->play(SFX_SUCCESS, XmSfx::priority);
        if ((step / 480) % 2 == 1) {
            XmMusic* next = createMusic();
            effects->setMusic(next);    // when this returns, the old music is not used any more
            delete song;
            song = next;
        }
    }

#if !defined(ARDUINO_ARCH_ESP32)
    if (step % 20 == 0) {
        Serial.printf("time=%.0f s  effects playing=%u  audio load=%.1f%%  underruns=%lu  RAM: effects %lu, music %lu\n", t / 20.0f, effects->active(), audio.loadPermille / 10.0f, (unsigned long)audio.underruns, (unsigned long)effects->ramBytes, (unsigned long)song->ramBytes);
    }
#endif
    step++;
}

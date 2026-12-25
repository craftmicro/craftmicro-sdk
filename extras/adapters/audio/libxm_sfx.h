#pragma once

/**
 * Craft Micro audio source that plays sound effects with craftmicro-libxm,
 * together with music.
 * https://github.com/craftmicro/craftmicro-libxm
 *
 * The effects are in one flash image, made on a computer from a folder of WAV
 * files with the script in craftmicro-libxm:
 *
 *     SAMPLE_TYPE=int8_t sh fastmix/tools/sfx_pack.sh my_wav_folder sfx.h sfx
 *
 * The header it writes also has an enum with a name for each effect
 * (SFX_COIN for coin.wav). The script and the sketch must use the same libxm
 * options, as for music (see libxm_music.h), and music and effects use the
 * same options.
 *
 * The effects are independent of the music: give the output this object, and
 * give this object the music. The music can be replaced or removed at any
 * time while the effects continue.
 *
 *     XmSfx effects(sfx, sfx_size, 8);
 *     XmMusic* song = new XmMusic(level1, level1_size);
 *     effects.setMusic(song);
 *     audio.begin(&effects);
 *     ...
 *     effects.play(SFX_COIN);
 *     ...
 *     XmMusic* next = new XmMusic(level2, level2_size);
 *     effects.setMusic(next);     // returns when the old music is not used any more
 *     delete song;
 *
 * Or fade the old music out first, without waiting in the sketch:
 *
 *     effects.changeMusic(next, 1.5);      // fade out over 1.5 s, then start next
 *     ...
 *     if (!effects.isChangingMusic()) delete song;    // in a later loop()
 *
 * Needs craftmicro-libxm 0.4.0 or newer. Tested with 0.4.0 on:
 *   - Teensy 3.6
 *   - LilyGo T-Display S3 (ESP32-S3)
 */

#include <CraftMicro.h>
#include <atomic>
#include <stdlib.h>
// libxm's headers are C and use "restrict", which is not a C++ keyword
#define restrict __restrict
#include <xm.h>
#include <xm_flash.h>
#include <xm_sfx.h>
#undef restrict

namespace craft {

    /**
     * @brief Sound effects played from a flash image, mixed with music
     */
    class XmSfx : public AudioSource {
    public:
        /**
         * @brief Flags for play(). Combine them with |
         */
        enum Flags : uint8_t {
            /// No flags
            none = 0,
            /// The effect is not cut to make room for another effect, unless
            /// every slot plays a priority effect and the new one has priority too
            priority = XM_SFX_PRIORITY,
            /// If the same effect is already playing, it is cut and the new
            /// one takes its slot. An effect played many times in quick
            /// succession then uses one slot
            single = XM_SFX_SINGLE,
        };

        /**
         * @brief Construct a new XmSfx object
         *
         * @param image     A flash image made by craftmicro-libxm's
         *                  sfx_pack.sh. It must exist for as long as this
         *                  object does
         * @param size      The size of the image in bytes
         * @param slots     The number of effects that can sound at the same
         *                  time (1 to 64). Each slot uses RAM (see ramBytes)
         *                  and, while it plays, processor time. When all are
         *                  in use, a new effect cuts the one that started first
         * @param rampFrames    The number of frames over which a volume change
         *                  or a cut effect is faded, to avoid clicks. 0 (off)
         *                  or a power of two up to 4096
         */
        XmSfx(const void* image, uint32_t size, uint8_t slots = 4, uint16_t rampFrames = 256) {
            _rampFrames = rampFrames;
            _slots = slots;
            if (slots == 0 || slots > 64 || !xm_flash_check(image, size)) return;
            _image = image;
            ramBytes = xm_sfx_size(image, slots);
            _pool = malloc(ramBytes);
            if (!_pool) {
                ramBytes = 0;
                return;
            }
            setSampleRate(24000);
        }

        ~XmSfx() {
            free(_pool);
        }

        /**
         * @brief Check that the effects can be played
         *
         * @return false if the image was made with other libxm options than
         *         this sketch was compiled with, if it is damaged, or if
         *         there was not enough memory
         */
        bool isValid() {
            return _sfx != nullptr;
        }

        /**
         * @brief Called by the output before it starts. Effects that are
         * playing are stopped
         */
        void setSampleRate(uint32_t sampleRate) override {
            _sampleRate = sampleRate;
            AudioSource* music = _music.load();
            if (music) music->setSampleRate(sampleRate);
            if (!_pool) return;
            _sfx = xm_sfx_create(_pool, _image, _slots, (uint16_t)sampleRate, _rampFrames);
            xm_sfx_set_volume(_sfx, _volume);
        }

        /**
         * @brief Set the music that plays with the effects, or replace it
         *
         * Can be called while an output is playing. When it returns, the
         * previous music is not used any more and can be deleted. The new
         * music starts at the next audio the output asks for.
         *
         * @param music     Any audio source, for example an XmMusic, or
         *                  nullptr for effects only. It must exist until it
         *                  is replaced
         */
        void setMusic(AudioSource* music) {
            if (music) music->setSampleRate(_sampleRate);
            // Stop a change that changeMusic started, and let a generate()
            // that is in the middle of it finish
            _changing.store(false);
            while (_generating.load()) yield();
            _music.store(music);
            // generate() may be running in another task with the previous
            // music. (In an interrupt it cannot be: this code would not run.)
            while (_generating.load()) yield();
        }

        /**
         * @brief Fade out the music that is playing, then start other music
         *
         * It returns at once; the fade and the change happen while the
         * output plays. The effects are not faded. The previous music is
         * used until isChangingMusic returns false; do not delete it before.
         * Calling it again during a fade replaces the music that will start.
         *
         * @param music     The music to start, or nullptr for none. It plays
         *                  from where it is: a new XmMusic from its beginning,
         *                  one that played before from where it stopped
         *                  (call its restart() first to start it again)
         * @param fadeSeconds   The duration of the fade-out
         */
        void changeMusic(AudioSource* music, float_t fadeSeconds) {
            if (music) music->setSampleRate(_sampleRate);
            if (fadeSeconds < 0) fadeSeconds = 0;
            uint32_t frames = (uint32_t)(fadeSeconds * _sampleRate);
            _fadeStep = frames ? 65536 / frames + 1 : 65536;
            _nextMusic.store(music);
            _changing.store(true);
        }

        /**
         * @brief Check whether a change started by changeMusic is still in
         * progress. With no output playing it stays in progress
         */
        bool isChangingMusic() {
            return _changing.load();
        }

        /**
         * @brief The music set with setMusic
         */
        AudioSource* getMusic() {
            return _music.load();
        }

        /**
         * @brief The number of effects in the image
         */
        uint16_t count() {
            return _sfx ? xm_sfx_count(_sfx) : 0;
        }

        /**
         * @brief Play an effect
         *
         * @param effect    The number of the effect, 0 to count() - 1: use
         *                  the names in the image's header
         * @param flags     XmSfx::none, or XmSfx::priority and XmSfx::single
         *                  combined with |
         * @param volume    0.0 (silent) to 1.0 (the effect's own volume)
         * @param pan       -1.0 (left only) to 0.0 (as the effect is) to 1.0
         *                  (right only)
         * @param pitch     Change of pitch in semitones: 12 is one octave
         *                  higher. It also changes how long the effect lasts
         * @return A number that identifies this playing of the effect, for
         *         stop, isPlaying, setPitch and setVolumePan. 0 if it could
         *         not be played
         */
        uint32_t play(uint16_t effect, uint8_t flags = none, float_t volume = 1, float_t pan = 0, float_t pitch = 0) {
            if (!_sfx) return 0;
            return xm_sfx_play_ex(_sfx, effect, flags, toVolume(volume), toPan(pan), toPitch(pitch));
        }

        /**
         * @brief Stop one playing of an effect. Does nothing if it has ended
         *
         * @param id    The number that play() returned
         */
        void stop(uint32_t id) {
            if (_sfx) xm_sfx_stop(_sfx, id);
        }

        /**
         * @brief Stop every effect
         */
        void stopAll() {
            if (_sfx) xm_sfx_stop_all(_sfx);
        }

        /**
         * @brief Check whether one playing of an effect has not ended yet
         *
         * @param id    The number that play() returned
         */
        bool isPlaying(uint32_t id) {
            return _sfx && xm_sfx_is_playing(_sfx, id);
        }

        /**
         * @brief Change the pitch of an effect that is playing, for example
         * the sound of an engine
         *
         * @param id    The number that play() returned
         * @param pitch Change in semitones relative to the effect's own
         *              pitch. It replaces the pitch given to play()
         */
        void setPitch(uint32_t id, float_t pitch) {
            if (_sfx) xm_sfx_set_pitch(_sfx, id, toPitch(pitch));
        }

        /**
         * @brief Change the volume and position of an effect that is playing
         *
         * @param id        The number that play() returned
         * @param volume    0.0 to 1.0
         * @param pan       -1.0 (left only) to 1.0 (right only)
         */
        void setVolumePan(uint32_t id, float_t volume, float_t pan = 0) {
            if (_sfx) xm_sfx_set_volume_pan(_sfx, id, toVolume(volume), toPan(pan));
        }

        /**
         * @brief Set the volume of all effects, including those playing.
         * The music has its own volume (XmMusic::setVolume)
         *
         * @param volume    0.0 (silent) to 1.0 (full, the default)
         */
        void setVolume(float_t volume) {
            _volume = toVolume(volume);
            if (_sfx) xm_sfx_set_volume(_sfx, _volume);
        }

        /**
         * @brief Get the volume of all effects, 0.0 to 1.0
         */
        float_t getVolume() {
            return _volume / (float_t)256;
        }

        /**
         * @brief The number of effects playing now
         */
        uint8_t active() {
            return _sfx ? xm_sfx_active(_sfx) : 0;
        }

        void generate(int16_t* out, uint32_t frames) override {
            _generating.store(true);
            AudioSource* music = _music.load();
            if (music) {
                music->generate(out, frames);
            }
            else {
                memset(out, 0, frames * 2 * sizeof(int16_t));
            }
            if (_changing.load()) {
                // Fade the music out, one step per frame. When it is silent,
                // or if there is no music, the next music takes its place
                // and plays from the next call on
                const int32_t step = (int32_t)_fadeStep;
                uint32_t i = 0;
                if (music) {
                    for (; i < frames && _fade > 0; i++) {
                        _fade -= step;
                        if (_fade < 0) _fade = 0;
                        const int32_t gain = _fade >> 4;
                        out[i * 2] = (int16_t)((out[i * 2] * gain) >> 12);
                        out[i * 2 + 1] = (int16_t)((out[i * 2 + 1] * gain) >> 12);
                    }
                }
                if (!music || _fade == 0) {
                    memset(out + i * 2, 0, (frames - i) * 2 * sizeof(int16_t));
                    _music.store(_nextMusic.load());
                    _fade = 65536;
                    _changing.store(false);
                }
            }
            if (_sfx) xm_sfx_mix(_sfx, out, frames);
            _generating.store(false);
        }

        /**
         * @brief The RAM used by the effects, in bytes. The music's is not included
         */
        uint32_t ramBytes = 0;

    protected:
        static uint16_t toVolume(float_t volume) {
            if (volume < 0) volume = 0;
            if (volume > 1) volume = 1;
            return (uint16_t)(volume * 256 + 0.5f);
        }

        static int8_t toPan(float_t pan) {
            if (pan < -1) pan = -1;
            if (pan > 1) pan = 1;
            return (int8_t)(pan < 0 ? pan * 128 : pan * 127);
        }

        static int16_t toPitch(float_t semitones) {
            float_t cents = semitones * 100;
            if (cents < -32768) cents = -32768;
            if (cents > 32767) cents = 32767;
            return (int16_t)cents;
        }

        const void* _image = nullptr;
        void* _pool = nullptr;
        xm_sfx_t* _sfx = nullptr;
        uint32_t _sampleRate = 24000;
        uint16_t _rampFrames;
        uint16_t _volume = 256;
        uint8_t _slots;
        // Written by the sketch and read by generate(), which can run in an
        // interrupt or in another task
        std::atomic<AudioSource*> _music{ nullptr };
        std::atomic<bool> _generating{ false };
        // A change of music with a fade-out
        std::atomic<AudioSource*> _nextMusic{ nullptr };
        std::atomic<bool> _changing{ false };
        volatile uint32_t _fadeStep = 65536;    // Per frame, in 1/65536
        int32_t _fade = 65536;                  // Gain of the music; used by generate() only
    };

} // namespace craft

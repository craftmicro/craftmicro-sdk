#pragma once

/**
 * Craft Micro audio source that plays XM, MOD and S3M tracker music with
 * craftmicro-libxm.
 * https://github.com/craftmicro/craftmicro-libxm
 *
 * The music is played from flash: only the playback state is in RAM
 * (typically 3 kB to 40 kB). Convert a module to a flash image on a computer
 * with the script in craftmicro-libxm:
 *
 *     SAMPLE_TYPE=int8_t sh fastmix/tools/pack.sh song.xm song.h song
 *
 * The script and the sketch must use the same libxm options. With the command
 * above, add -DXM_SAMPLE_TYPE=int8_t to the sketch's build_flags. If they
 * differ, isValid() returns false.
 *
 * Adaptive music: the sketch can change the music while it plays, to follow
 * the game. If a file song.json is next to song.xm, pack.sh adds names and a
 * table (song_adaptive) to the header. The file describes layers (names for
 * channels), mixes (which layers are heard) and sections (parts of the song
 * that repeat until the sketch asks for another): see
 * fastmix/tools/adaptive_build.py in craftmicro-libxm.
 *
 *     XmMusic song(music, music_size);
 *     song.setAdaptive(&music_adaptive);
 *     song.setMix(MUSIC_MIX_CALM);
 *     song.setSection(MUSIC_SECTION_VILLAGE);
 *     audio.begin(&song);
 *     ...
 *     song.setMix(MUSIC_MIX_BATTLE, 0.5, XmMusic::nextBar);  // fade over 0.5 s
 *     song.setSection(MUSIC_SECTION_BATTLE, XmMusic::nextBar);
 *
 * craftmicro-libxm is written in C23 and needs GCC 14 or newer. On ESP32 that
 * is PlatformIO platform espressif32 9.0.0 or newer.
 *
 * Needs craftmicro-libxm 0.4.0 or newer. Tested with 0.4.0 on:
 *   - Teensy 3.6
 *   - LilyGo T-Display S3 (ESP32-S3)
 */

#include <CraftMicro.h>
#include <stdlib.h>
// libxm's headers are C and use "restrict", which is not a C++ keyword
#define restrict __restrict
#include <xm.h>
#include <xm_fastmix.h>
#include <xm_flash.h>
#include <xm_adaptive.h>
#undef restrict

namespace craft {

    /**
     * @brief Tracker music (XM, MOD or S3M) played from a flash image
     */
    class XmMusic : public AudioSource {
    public:
        /**
         * @brief When a change of the mix, of channel volumes or of the
         * section takes effect
         */
        enum Sync : uint8_t {
            now = XM_SYNC_NOW,              ///< Within one tick of the music (20 ms at 125 BPM)
            nextRow = XM_SYNC_ROW,          ///< When the next row starts
            nextBeat = XM_SYNC_BEAT,        ///< When the next beat starts
            nextBar = XM_SYNC_BAR,          ///< When the next bar starts
            nextPattern = XM_SYNC_PATTERN   ///< When the pattern that is playing ends
        };

        /**
         * @brief Options for setSection. Combine them with |
         */
        enum SectionFlags : uint8_t {
            none = 0,
            /// Start the new section at the row the music is at, not at its
            /// first row. For sections that are variations of the same music
            keepRow = XM_SECTION_KEEP_ROW,
            /// Fade out the notes that are sounding when the music jumps.
            /// Without it each continues until another note starts on its channel
            fadeNotes = XM_SECTION_FADE_NOTES
        };

        /**
         * @brief Construct a new XmMusic object
         *
         * @param image     A flash image made by craftmicro-libxm's pack.sh. It
         *                  must exist for as long as this object does
         * @param size      The size of the image in bytes
         * @param rampFrames    The number of frames over which a volume change
         *                  or a new note is faded, to avoid clicks. 0 (off) or
         *                  a power of two up to 4096
         */
        XmMusic(const void* image, uint32_t size, uint16_t rampFrames = 256) {
            _rampFrames = rampFrames;
            if (!xm_flash_check(image, size)) return;
            uint32_t bytes = xm_flash_size(image);
            _pool = (char*)malloc(bytes);
            if (!_pool) return;
            _ctx = xm_flash_create(_pool, image);
            _mixPool = malloc(xm_fastmix_size(_ctx));
            _adaptivePool = malloc(xm_adaptive_size(_ctx));
            if (!_mixPool || !_adaptivePool) {
                _ctx = nullptr;
                return;
            }
            ramBytes = bytes + xm_fastmix_size(_ctx) + xm_adaptive_size(_ctx);
            createMixer();
        }

        ~XmMusic() {
            free(_adaptivePool);
            free(_mixPool);
            free(_pool);
        }

        /**
         * @brief Check that the music can be played
         *
         * @return false if the image was made with other libxm options than
         *         this sketch was compiled with, if it is damaged, or if
         *         there was not enough memory
         */
        bool isValid() {
            return _ctx != nullptr;
        }

        /**
         * @brief Called by the output before it starts, with its sample rate
         *
         * If the rate is the one the music already has, nothing changes: the
         * music continues where it is, and a mix or section requested before
         * the output starts is kept. With another rate the music keeps its
         * position, but channel volumes go back to full and requests that
         * have not taken effect are lost, so make them again.
         */
        void setSampleRate(uint32_t sampleRate) override {
            if (!_ctx) return;
            if (_mix && sampleRate == _sampleRate) return;
            _sampleRate = sampleRate;
            createMixer();
        }

        /**
         * @brief Start the music again from its beginning
         *
         * Call it only while no output is playing this music (for example
         * before it is given to XmSfx::changeMusic). Channel volumes go back
         * to full and no section is selected.
         */
        void restart() {
            if (!_ctx) return;
            xm_reset_context(_ctx);
            if (!_repeat) xm_set_max_loop_count(_ctx, 1);
            createMixer();
        }

        /**
         * @brief Set the volume of this music
         *
         * This is separate from the volume that the music itself sets with
         * its own commands. Can be called while an output is playing.
         *
         * @param volume    0.0 (silent) to 1.0 (full, the default)
         * @param fadeSeconds   The time over which the volume moves to the
         *                  new value. 0: at once
         */
        void setVolume(float_t volume, float_t fadeSeconds = 0) {
            if (volume < 0) volume = 0;
            if (volume > 1) volume = 1;
            if (fadeSeconds < 0) fadeSeconds = 0;
            _fadeFrames = (uint32_t)(fadeSeconds * _sampleRate);
            _volume = (uint16_t)(volume * 256 + 0.5f);
            _volumeRequest = _volumeRequest + 1;
        }

        /**
         * @brief Get the volume of this music now, 0.0 to 1.0. During a fade
         * it is between the old and the new value
         */
        float_t getVolume() {
            return _volumeNow / (float_t)256;
        }

        /**
         * @brief Use the description of adaptive music that pack.sh wrote
         * into the music's header (for music.h it is music_adaptive)
         *
         * Call it before the output's begin(). If the description has
         * sections, the music has no end: setRepeat and
         * setResetVolumeOnRepeat have no effect and isFinished stays false.
         *
         * @param info      The description. It must exist for as long as
         *                  this object does
         */
        void setAdaptive(const xm_adaptive_info_t* info) {
            _info = info;
            if (_adaptive && info) xm_adaptive_configure(_adaptive, info);
        }

        /**
         * @brief Tell the music how it counts, for nextBeat and nextBar. A
         * description given to setAdaptive already sets this. Call it before
         * the output's begin()
         *
         * @param rowsPerBeat   Rows in a beat (default 4)
         * @param beatsPerBar   Beats in a bar (default 4)
         */
        void setMeter(uint8_t rowsPerBeat, uint8_t beatsPerBar) {
            _rowsPerBeat = rowsPerBeat;
            _beatsPerBar = beatsPerBar;
            if (_adaptive) xm_adaptive_set_meter(_adaptive, rowsPerBeat, beatsPerBar);
        }

        /**
         * @brief Change to a mix of the description: every layer gets the
         * volume it has in that mix
         *
         * This and the other functions below can be called while an output
         * is playing, from one task only. A layer that is off keeps playing
         * silently, so it is at the right place when it is switched on.
         *
         * @param mix       The mix, for example MUSIC_MIX_BATTLE
         * @param fadeSeconds   The time over which the volumes move to their
         *                  new values, starting at the sync point. 0: at once
         * @param sync      When the change starts
         * @return false if the mix does not exist or too many requests are
         *         waiting for the next audio (try again later)
         */
        bool setMix(uint8_t mix, float_t fadeSeconds = 0, Sync sync = now) {
            return _adaptive && xm_adaptive_set_mix(_adaptive, mix, toMs(fadeSeconds), sync);
        }

        /**
         * @brief Set the volume of some channels of the music
         *
         * @param channels  One bit per channel: bit 0 is channel 1. The
         *                  header has the channels of each layer, for example
         *                  music_layers[MUSIC_LAYER_DRUMS]
         * @param volume    0.0 (silent) to 1.0 (the channel's own volume)
         * @param fadeSeconds   The time over which the volume moves to the
         *                  new value, starting at the sync point. 0: at once
         * @param sync      When the change starts
         * @return false if too many requests are waiting for the next audio
         */
        bool setChannels(uint32_t channels, float_t volume, float_t fadeSeconds = 0, Sync sync = now) {
            if (volume < 0) volume = 0;
            if (volume > 1) volume = 1;
            return _adaptive && xm_adaptive_set_channels(_adaptive, channels,
                (uint16_t)(volume * 256 + 0.5f), toMs(fadeSeconds), sync);
        }

        /**
         * @brief Get the volume of one channel now, 0.0 to 1.0
         *
         * @param channel   0 is the first channel
         */
        float_t getChannelVolume(uint8_t channel) {
            return _adaptive ? xm_adaptive_get_channel_volume(_adaptive, channel) / (float_t)256 : 0;
        }

        /**
         * @brief Go to a section of the description. The music stays in a
         * section (it repeats, or continues with the section that the
         * description names) until this is called again
         *
         * @param section   The section, for example MUSIC_SECTION_BATTLE
         * @param sync      When the music jumps
         * @param flags     none, or keepRow and fadeNotes combined with |
         * @return false if the section does not exist or too many requests
         *         are waiting for the next audio
         */
        bool setSection(uint8_t section, Sync sync = nextPattern, uint8_t flags = none) {
            return _adaptive && xm_adaptive_set_section(_adaptive, section, sync, flags);
        }

        /**
         * @brief Get the section that is playing, or -1 if setSection has not
         * taken effect yet
         */
        int16_t getSection() {
            return _adaptive ? xm_adaptive_get_section(_adaptive) : -1;
        }

        /**
         * @brief Choose whether the music plays again when it reaches its end
         *
         * This is about the end of the song's pattern order. Jumps that the
         * composer put inside the music are always followed. With repeat off,
         * the music is silent after its first pass (see isFinished).
         * Call it before the output's begin().
         *
         * @param repeat    true (the default): play again. false: play once
         */
        void setRepeat(bool repeat) {
            _repeat = repeat;
            if (_ctx) xm_set_max_loop_count(_ctx, repeat ? 0 : 1);
        }

        /**
         * @brief Choose what happens to the music's own volume when it repeats
         *
         * Some music lowers its own volume at its end to fade out, and never
         * raises it again. Without a reset, such music is quiet or silent
         * from its second pass on. Call it before the output's begin().
         *
         * @param reset     true (the default): each new pass starts at the
         *                  music's initial volume. false: the volume stays as
         *                  the music left it, as in most tracker programs
         */
        void setResetVolumeOnRepeat(bool reset) {
            _resetVolumeOnRepeat = reset;
            if (_mix) xm_fastmix_reset_volume_on_loop(_mix, reset);
        }

        /**
         * @brief Check whether music with repeat off has played to its end
         */
        bool isFinished() {
            return _ctx && !_repeat && xm_get_loop_count(_ctx) > 0;
        }

        void generate(int16_t* out, uint32_t frames) override {
            if (_mix) {
                xm_adaptive_generate(_adaptive, out, frames);

                // The volume, in 1/65536. A request sets where it goes and
                // how many frames that takes
                const uint16_t request = _volumeRequest;
                if (request != _volumeSeen) {
                    _volumeSeen = request;
                    _target16 = (int32_t)_volume << 8;
                    const uint32_t fadeFrames = _fadeFrames;
                    if (fadeFrames == 0) {
                        _volume16 = _target16;
                    }
                    else {
                        _step16 = (_target16 - _volume16) / (int32_t)fadeFrames;
                        if (_step16 == 0) _step16 = _target16 > _volume16 ? 1 : -1;
                    }
                }
                if (_volume16 != _target16) {
                    // Fading: the volume changes with every frame
                    for (uint32_t i = 0; i < frames; i++) {
                        _volume16 += _step16;
                        if ((_step16 > 0) == (_volume16 > _target16)) _volume16 = _target16;
                        const int32_t volume = _volume16 >> 4;
                        out[i * 2] = (int16_t)((out[i * 2] * volume) >> 12);
                        out[i * 2 + 1] = (int16_t)((out[i * 2 + 1] * volume) >> 12);
                    }
                }
                else if (_volume16 != 65536) {
                    const int32_t volume = _volume16 >> 8;
                    for (uint32_t i = 0; i < frames * 2; i++) {
                        out[i] = (int16_t)((out[i] * volume) >> 8);
                    }
                }
                _volumeNow = (uint16_t)(_volume16 >> 8);
            }
            else {
                memset(out, 0, frames * 2 * sizeof(int16_t));
            }
        }

        /**
         * @brief Get the playback position
         *
         * @param position  Receives the index in the song's pattern order (can be nullptr)
         * @param pattern   Receives the pattern number (can be nullptr)
         * @param row       Receives the row in the pattern (can be nullptr)
         */
        void getPosition(uint8_t* position, uint8_t* pattern, uint8_t* row) {
            if (_ctx) xm_get_position(_ctx, position, pattern, row, nullptr);
        }

        /**
         * @brief The number of channels in the music (0 if not valid)
         */
        uint8_t channels() {
            return _ctx ? xm_get_number_of_channels(_ctx) : 0;
        }

        /**
         * @brief The libxm context, for calling libxm's own functions. Do not
         * call them while an output is playing this music
         */
        xm_context_t* context() {
            return _ctx;
        }

        /**
         * @brief The RAM used by this music, in bytes
         */
        uint32_t ramBytes = 0;

    protected:
        // Make the mixer and the adaptive music controller for the sample
        // rate. Not while an output is playing this music
        void createMixer() {
            xm_set_sample_rate(_ctx, (uint16_t)_sampleRate);
            _mix = xm_fastmix_create(_mixPool, _ctx, _rampFrames);
            xm_fastmix_reset_volume_on_loop(_mix, _resetVolumeOnRepeat);
            _adaptive = xm_adaptive_create(_adaptivePool, _ctx, _mix);
            if (_info) xm_adaptive_configure(_adaptive, _info);
            else xm_adaptive_set_meter(_adaptive, _rowsPerBeat, _beatsPerBar);
        }

        static uint32_t toMs(float_t seconds) {
            return seconds > 0 ? (uint32_t)(seconds * 1000 + 0.5f) : 0;
        }

        char* _pool = nullptr;
        void* _mixPool = nullptr;
        void* _adaptivePool = nullptr;
        xm_context_t* _ctx = nullptr;
        xm_fastmix_t* _mix = nullptr;
        xm_adaptive_t* _adaptive = nullptr;
        const xm_adaptive_info_t* _info = nullptr;
        uint32_t _sampleRate = 24000;
        uint16_t _rampFrames;
        uint8_t _rowsPerBeat = 4;
        uint8_t _beatsPerBar = 4;
        // A volume request. Written by the sketch and read by generate(),
        // which can run in an interrupt or another task. Each value is read
        // whole; _volumeRequest is written last, and generate() reads the
        // others only after it sees that it changed
        volatile uint16_t _volume = 256;    // 0 to 256: where the volume goes
        volatile uint32_t _fadeFrames = 0;  // Frames that takes
        volatile uint16_t _volumeRequest = 0;
        // Written by generate()
        volatile uint16_t _volumeNow = 256;
        uint16_t _volumeSeen = 0;
        int32_t _volume16 = 65536;
        int32_t _target16 = 65536;
        int32_t _step16 = 0;
        bool _repeat = true;
        bool _resetVolumeOnRepeat = true;
    };

} // namespace craft

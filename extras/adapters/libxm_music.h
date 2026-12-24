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
 * craftmicro-libxm is written in C23 and needs GCC 14 or newer. On ESP32 that
 * is PlatformIO platform espressif32 9.0.0 or newer.
 *
 * Tested with craftmicro-libxm 0.1.0 on:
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
#undef restrict

namespace craft {

    /**
     * @brief Tracker music (XM, MOD or S3M) played from a flash image
     */
    class XmMusic : public AudioSource {
    public:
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
            if (!_mixPool) {
                _ctx = nullptr;
                return;
            }
            ramBytes = bytes + xm_fastmix_size(_ctx);
            setSampleRate(24000);
        }

        ~XmMusic() {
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

        void setSampleRate(uint32_t sampleRate) override {
            if (!_ctx) return;
            xm_set_sample_rate(_ctx, (uint16_t)sampleRate);
            _mix = xm_fastmix_create(_mixPool, _ctx, _rampFrames);
            xm_fastmix_reset_volume_on_loop(_mix, _resetVolumeOnRepeat);
        }

        /**
         * @brief Set the volume of this music
         *
         * This is separate from the volume that the music itself sets with
         * its own commands. Can be called while an output is playing.
         *
         * @param volume    0.0 (silent) to 1.0 (full, the default)
         */
        void setVolume(float_t volume) {
            if (volume < 0) volume = 0;
            if (volume > 1) volume = 1;
            _volume = (uint16_t)(volume * 256 + 0.5f);
        }

        /**
         * @brief Get the volume of this music, 0.0 to 1.0
         */
        float_t getVolume() {
            return _volume / (float_t)256;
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
                xm_fastmix_generate(_mix, out, frames);
                const int32_t volume = _volume;
                if (volume != 256) {
                    for (uint32_t i = 0; i < frames * 2; i++) {
                        out[i] = (int16_t)((out[i] * volume) >> 8);
                    }
                }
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
        char* _pool = nullptr;
        void* _mixPool = nullptr;
        xm_context_t* _ctx = nullptr;
        xm_fastmix_t* _mix = nullptr;
        uint16_t _rampFrames;
        // 0 to 256. Written by the sketch and read by generate(), which can
        // run in an interrupt: one 16-bit value, so a read never sees half a change
        volatile uint16_t _volume = 256;
        bool _repeat = true;
        bool _resetVolumeOnRepeat = true;
    };

} // namespace craft

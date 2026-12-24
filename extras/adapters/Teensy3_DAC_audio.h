#pragma once

/**
 * Craft Micro audio adapter for the two built-in DACs of the Teensy 3.5 and
 * Teensy 3.6. Left is on pin A21 and right is on pin A22. The output is
 * 12-bit.
 *
 * It uses two IntervalTimers (the board has four): one writes a frame to the
 * DACs at the sample rate, and one asks the source for audio every 2 ms at
 * the lowest interrupt priority, so that audio continues while the sketch is
 * busy.
 *
 * Tested on:
 *   - Teensy 3.6
 */

#if !defined(__MK64FX512__) && !defined(__MK66FX1M0__)
#error "Teensy3_DAC_audio.h needs a Teensy 3.5 or 3.6: other boards do not have two DACs"
#endif

#include <CraftMicro.h>

namespace craft {

    /**
     * @brief Audio output on the DAC pins of a Teensy 3.5 or 3.6
     */
    class Teensy3DacAudio : public AudioOutput {
    public:
        /**
         * @brief Construct a new Teensy3DacAudio object
         *
         * Only one can be used at a time.
         *
         * @param sampleRate    Frames per second. 24000 is enough for a game and
         *                      takes about half the processor time of 48000
         * @param internalReference    false: the DAC uses the 3.3 V supply as
         *                      its reference. Its output is up to 3.3 V peak to
         *                      peak (1.2 V RMS), which is more than many
         *                      amplifier and line inputs accept, and it contains
         *                      any noise that is on the supply, for example from
         *                      a display. true: the DAC uses the processor's
         *                      1.2 V reference. Its output is up to 1.2 V peak
         *                      to peak (0.42 V RMS, a normal line level) and
         *                      does not follow the supply. With true, analogRead
         *                      also measures against 1.2 V instead of 3.3 V
         */
        Teensy3DacAudio(uint32_t sampleRate = 24000, bool internalReference = false) {
            _internalReference = internalReference;
            this->sampleRate = sampleRate;
        }

        ~Teensy3DacAudio() {
            end();
        }

        bool begin(AudioSource* source) override {
            end();
            _source = source;
            _source->setSampleRate(sampleRate);
            _head = _tail = 0;
            _instance() = this;
            analogWriteResolution(12);
            if (_internalReference) analogReference(INTERNAL);
            _fill();
            if (!_fillTimer.begin(_fillInterrupt, 2000)) return false;
            _fillTimer.priority(255);
            if (!_sampleTimer.begin(_sampleInterrupt, 1000000.0f / sampleRate)) {
                _fillTimer.end();
                return false;
            }
            _sampleTimer.priority(32);
            return true;
        }

        void end() override {
            if (!_source) return;
            _sampleTimer.end();
            _fillTimer.end();
            _source = nullptr;
            analogWrite(A21, 2048);
            analogWrite(A22, 2048);
        }

    protected:
        // Frames in the ring buffer. A power of two. 1024 frames is 43 ms at 24000
        static const uint16_t RING_FRAMES = 1024;

        // The ring buffer holds frames that were generated and not yet played.
        // _fill writes at _head, _sampleInterrupt reads at _tail, and each of
        // the two is changed by one side only.
        int16_t _ring[RING_FRAMES * 2];
        volatile uint16_t _head = 0;
        volatile uint16_t _tail = 0;
        AudioSource* _source = nullptr;
        bool _internalReference = false;
        IntervalTimer _sampleTimer;
        IntervalTimer _fillTimer;
        uint32_t _generateMicros = 0;
        uint32_t _generateFrames = 0;

        // Interrupt functions cannot have a "this", so the object in use is kept here
        static Teensy3DacAudio*& _instance() {
            static Teensy3DacAudio* instance = nullptr;
            return instance;
        }

        static void _sampleInterrupt() {
            static uint16_t left = 2048;
            static uint16_t right = 2048;
            Teensy3DacAudio* o = _instance();
            uint16_t t = o->_tail;
            if (t != o->_head) {
                // 16-bit signed to 12-bit unsigned
                left = (uint16_t)((o->_ring[t * 2] >> 4) + 2048);
                right = (uint16_t)((o->_ring[t * 2 + 1] >> 4) + 2048);
                o->_tail = (t + 1) & (RING_FRAMES - 1);
            }
            else {
                // Nothing to play: hold the last value
                o->underruns++;
            }
            analogWrite(A21, left);
            analogWrite(A22, right);
        }

        static void _fillInterrupt() {
            _instance()->_fill();
        }

        // Generate audio into the free space of the ring buffer, once a quarter
        // of it is free. Producing a few large blocks takes less processor time
        // than producing many small ones.
        void _fill() {
            uint16_t h = _head;
            uint16_t space = (uint16_t)((_tail - h - 1) & (RING_FRAMES - 1));
            if (space < RING_FRAMES / 4) return;
            uint32_t start = micros();
            _generateFrames += space;
            while (space) {
                // Frames up to the end of the array
                uint16_t n = RING_FRAMES - h;
                if (n > space) n = space;
                _source->generate(_ring + h * 2, n);
                h = (h + n) & (RING_FRAMES - 1);
                space -= n;
                _head = h;
            }
            _generateMicros += micros() - start;
            if (_generateFrames >= sampleRate) {
                // Once per second of audio
                loadPermille = (uint16_t)((uint64_t)_generateMicros * sampleRate / _generateFrames / 1000);
                _generateMicros = 0;
                _generateFrames = 0;
            }
        }
    };

} // namespace craft

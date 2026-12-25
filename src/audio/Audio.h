#pragma once

#include "Common.h"

namespace craft {

    /**
     * @brief Something that produces audio, for example a music player
     *
     * An AudioOutput asks its source for audio whenever it needs more. Audio is
     * 16-bit signed stereo: each frame is a left sample followed by a right
     * sample.
     */
    class AudioSource {
    public:
        virtual ~AudioSource() {}

        /**
         * @brief Set the sample rate that generate() must produce
         *
         * Called by the output before it starts, and not while it is running.
         *
         * @param sampleRate    Frames per second
         */
        virtual void setSampleRate(uint32_t sampleRate) = 0;

        /**
         * @brief Produce the next frames of audio
         *
         * This is called from an interrupt or from another task, at a time
         * the sketch does not control. It must not wait, allocate memory or
         * print. To change something that generate() uses, stop the output
         * first (AudioOutput::end).
         *
         * @param out       Receives frames * 2 samples (left, right, left, right...)
         * @param frames    The number of frames to produce
         */
        virtual void generate(int16_t* out, uint32_t frames) = 0;
    };

    /**
     * @brief Audio output base class
     *
     * Craft Micro does not drive audio hardware itself. An audio adapter is a
     * class derived from AudioOutput that sends the audio of an AudioSource
     * to a DAC, an I2S chip or another output. The adapters are in
     * `extras/adapters/audio` and are not compiled as part of the SDK.
     *
     * An output keeps itself supplied with audio (from a timer interrupt or a
     * task), so that it continues while the sketch draws a frame. The sketch
     * calls begin() once and does nothing else.
     */
    class AudioOutput {
    public:
        virtual ~AudioOutput() {}

        /**
         * @brief Start playing a source
         *
         * @param source    The source to play. It must exist until end() is called
         * @return false if the output could not start
         */
        virtual bool begin(AudioSource* source) = 0;

        /**
         * @brief Stop playing. The source is no longer used after this returns
         */
        virtual void end() = 0;

        /**
         * @brief The sample rate of the output, in frames per second
         */
        uint32_t sampleRate = 24000;

        /**
         * @brief The number of times the output needed audio and had none
         *
         * Each one is heard as a click or a gap. It stays 0 when the source
         * produces audio fast enough.
         */
        volatile uint32_t underruns = 0;

        /**
         * @brief Processor time spent producing audio during the last second,
         * in units of 0.1%. 50 means 5%
         */
        volatile uint16_t loadPermille = 0;
    };

} // namespace craft

#pragma once

/**
 * Craft Micro audio adapter for the MQS output of the Teensy 4.0 and 4.1.
 * Right is on pin 10 and left is on pin 12.
 *
 * MQS ("medium quality sound") is a part of the processor that turns 16-bit
 * audio into a 3.3 V digital signal that switches at several hundred kHz and
 * whose average is the audio. The pins are not analogue outputs. Between each
 * pin and an amplifier input, put a low-pass filter: 1 kOhm in series, then
 * 10 nF from the amplifier input to ground. The filtered signal is up to
 * 3.3 V peak to peak around 1.65 V.
 *
 * The audio is sent to MQS by the serial audio interface SAI3 with DMA from a
 * buffer of 512 frames that is played in a loop. Each time half of the buffer
 * has been played, an interrupt asks the source for audio for that half. It
 * uses one DMA channel, SAI3 and the audio PLL (PLL4), so it cannot be used
 * together with the Teensy Audio library. Pins 10 and 12 are also the chip
 * select and data-in pins of the SPI bus: use other pins for those.
 *
 * The setup of the clock and of SAI3 uses the same register values as
 * AudioOutputMQS in the Teensy Audio library (PJRC).
 *
 * Tested on:
 *   - Teensy 4.1 (music from libxm_music.h at 24000 frames per second:
 *     0.7% of the processor time)
 */

#if !defined(__IMXRT1062__)
#error "Teensy4_MQS_audio.h needs a Teensy 4.0 or 4.1: other boards do not have MQS"
#endif

#include <CraftMicro.h>
#include <DMAChannel.h>

namespace craft {

    /**
     * @brief Audio output on the MQS pins of a Teensy 4.0 or 4.1
     */
    class Teensy4MqsAudio : public AudioOutput {
    public:
        /**
         * @brief Construct a new Teensy4MqsAudio object
         *
         * Only one can be used at a time.
         *
         * @param sampleRate    Frames per second, 11025 to 48000. 24000 is
         *                      enough for a game
         */
        Teensy4MqsAudio(uint32_t sampleRate = 24000) {
            this->sampleRate = sampleRate;
        }

        ~Teensy4MqsAudio() {
            end();
        }

        bool begin(AudioSource* source) override {
            end();
            // The clock divider that the lowest rates need does not fit its register
            if (sampleRate < 11025 || sampleRate > 48000) return false;
            _source = source;
            _source->setSampleRate(sampleRate);
            _instance() = this;
            _generateMicros = 0;
            _generateFrames = 0;

            int16_t* buffer = _buffer();
            _source->generate(buffer, BUFFER_FRAMES);

            // The DMA channel is taken once and kept: DMAChannel releases it
            // only when the object is destroyed
            if (!_dmaAllocated) {
                _dma.begin(true);
                _dmaAllocated = true;
            }
            _startClock();

            CORE_PIN10_CONFIG = 2; // MQS right
            CORE_PIN12_CONFIG = 2; // MQS left

            // DMA: copy 16-bit samples from the buffer to the transmit register
            // of SAI3, and start again at the end of the buffer
            const uint32_t bytes = BUFFER_FRAMES * 4;
            _dma.TCD->SADDR = buffer;
            _dma.TCD->SOFF = 2;
            _dma.TCD->ATTR = DMA_TCD_ATTR_SSIZE(1) | DMA_TCD_ATTR_DSIZE(1);
            _dma.TCD->NBYTES_MLNO = 2;
            _dma.TCD->SLAST = -(int32_t)bytes;
            _dma.TCD->DOFF = 0;
            _dma.TCD->CITER_ELINKNO = bytes / 2;
            _dma.TCD->DLASTSGA = 0;
            _dma.TCD->BITER_ELINKNO = bytes / 2;
            _dma.TCD->CSR = DMA_TCD_CSR_INTHALF | DMA_TCD_CSR_INTMAJOR;
            _dma.TCD->DADDR = (void*)((uint32_t)&I2S3_TDR0);
            _dma.triggerAtHardwareEvent(DMAMUX_SOURCE_SAI3_TX);
            _dma.attachInterrupt(_interrupt);
            // A low priority: producing audio takes long for an interrupt, and
            // interrupts that must be fast (a timer, a pin) have to interrupt it
            NVIC_SET_PRIORITY(IRQ_DMA_CH0 + _dma.channel, 208);

            I2S3_TCSR |= I2S_TCSR_TE | I2S_TCSR_BCE | I2S_TCSR_FRDE;
            _dma.enable();
            _running = true;
            return true;
        }

        void end() override {
            if (!_running) return;
            _running = false;
            _dma.disable();
            _dma.detachInterrupt();
            I2S3_TCSR &= ~(I2S_TCSR_TE | I2S_TCSR_BCE | I2S_TCSR_FRDE);
            IOMUXC_GPR_GPR2 &= ~IOMUXC_GPR_GPR2_MQS_EN;
            _source = nullptr;
        }

    protected:
        // Frames in the buffer. The source is asked for half of this at a time:
        // 256 frames is 10.7 ms at 24000
        static const uint32_t BUFFER_FRAMES = 512;

        AudioSource* _source = nullptr;
        bool _running = false;
        bool _dmaAllocated = false;
        DMAChannel _dma{ false };
        uint32_t _generateMicros = 0;
        uint32_t _generateFrames = 0;

        // Interrupt functions cannot have a "this", so the object in use is kept here
        static Teensy4MqsAudio*& _instance() {
            static Teensy4MqsAudio* instance = nullptr;
            return instance;
        }

        // The buffer that DMA plays. It is a static array, not a member, so
        // that it is in the processor's RAM1, which has no cache. In memory
        // from new (RAM2) the DMA would read old data until the cache is written
        static int16_t* _buffer() {
            static int16_t buffer[BUFFER_FRAMES * 2] __attribute__((aligned(32)));
            return buffer;
        }

        // Called when DMA has played half of the buffer and when it has played
        // all of it
        static void _interrupt() {
            Teensy4MqsAudio* o = _instance();
            int16_t* buffer = _buffer();
            uint32_t position = (uint32_t)o->_dma.TCD->SADDR;
            o->_dma.clearInterrupt();
            if (!o->_source) return;
            // Fill the half that DMA is not playing
            int16_t* out = (position < (uint32_t)buffer + BUFFER_FRAMES * 2) ? buffer + BUFFER_FRAMES : buffer;

            uint32_t start = micros();
            o->_source->generate(out, BUFFER_FRAMES / 2);
            o->_generateMicros += micros() - start;
            o->_generateFrames += BUFFER_FRAMES / 2;
            if (o->_generateFrames >= o->sampleRate) {
                // Once per second of audio
                o->loadPermille = (uint16_t)((uint64_t)o->_generateMicros * o->sampleRate / o->_generateFrames / 1000);
                o->_generateMicros = 0;
                o->_generateFrames = 0;
            }
        }

        // Start the audio PLL, the clock of SAI3, MQS and the transmitter of SAI3
        void _startClock() {
            CCM_CCGR5 |= CCM_CCGR5_SAI3(CCM_CCGR_ON);
            CCM_CCGR0 |= CCM_CCGR0_MQS_HMCLK(CCM_CCGR_ON);

            // SAI3 needs a clock of 256 times the sample rate. It is the PLL's
            // frequency divided by n1 and n2. The PLL runs at 24 MHz times a
            // factor between 27 and 54
            uint32_t n1 = 4;
            uint32_t n2 = 1 + (24000000u * 27) / (sampleRate * 256 * n1);
            double factor = ((double)sampleRate * 256 * n1 * n2) / 24000000;
            uint32_t whole = (uint32_t)factor;
            uint32_t denominator = 10000;
            uint32_t numerator = (uint32_t)(factor * denominator - whole * denominator);

            CCM_ANALOG_PLL_AUDIO = CCM_ANALOG_PLL_AUDIO_BYPASS | CCM_ANALOG_PLL_AUDIO_ENABLE
                | CCM_ANALOG_PLL_AUDIO_POST_DIV_SELECT(2)
                | CCM_ANALOG_PLL_AUDIO_DIV_SELECT(whole);
            CCM_ANALOG_PLL_AUDIO_NUM = numerator & CCM_ANALOG_PLL_AUDIO_NUM_MASK;
            CCM_ANALOG_PLL_AUDIO_DENOM = denominator & CCM_ANALOG_PLL_AUDIO_DENOM_MASK;
            CCM_ANALOG_PLL_AUDIO &= ~CCM_ANALOG_PLL_AUDIO_POWERDOWN;
            while (!(CCM_ANALOG_PLL_AUDIO & CCM_ANALOG_PLL_AUDIO_LOCK)) {}
            CCM_ANALOG_MISC2 &= ~(CCM_ANALOG_MISC2_DIV_MSB | CCM_ANALOG_MISC2_DIV_LSB);
            CCM_ANALOG_PLL_AUDIO &= ~CCM_ANALOG_PLL_AUDIO_BYPASS;

            // SAI3 takes its clock from the audio PLL
            CCM_CSCMR1 = (CCM_CSCMR1 & ~(CCM_CSCMR1_SAI3_CLK_SEL_MASK)) | CCM_CSCMR1_SAI3_CLK_SEL(2);
            CCM_CS1CDR = (CCM_CS1CDR & ~(CCM_CS1CDR_SAI3_CLK_PRED_MASK | CCM_CS1CDR_SAI3_CLK_PODF_MASK))
                | CCM_CS1CDR_SAI3_CLK_PRED(n1 - 1)
                | CCM_CS1CDR_SAI3_CLK_PODF(n2 - 1);
            IOMUXC_GPR_GPR1 = (IOMUXC_GPR_GPR1 & ~(IOMUXC_GPR_GPR1_SAI3_MCLK3_SEL_MASK))
                | (IOMUXC_GPR_GPR1_SAI3_MCLK_DIR | IOMUXC_GPR_GPR1_SAI3_MCLK3_SEL(0));

            // Switch MQS on
            IOMUXC_GPR_GPR2 = (IOMUXC_GPR_GPR2 & ~(IOMUXC_GPR_GPR2_MQS_OVERSAMPLE | IOMUXC_GPR_GPR2_MQS_CLK_DIV_MASK))
                | IOMUXC_GPR_GPR2_MQS_EN | IOMUXC_GPR_GPR2_MQS_CLK_DIV(0);

            // Transmitter of SAI3: 2 words of 16 bits per frame, highest bit
            // first, bit clock of 32 times the sample rate made by SAI3 itself
            I2S3_TMR = 0;
            I2S3_TCR1 = I2S_TCR1_RFW(1);
            I2S3_TCR2 = I2S_TCR2_SYNC(0) | I2S_TCR2_BCD | I2S_TCR2_DIV(3) | I2S_TCR2_MSEL(1);
            I2S3_TCR3 = I2S_TCR3_TCE;
            I2S3_TCR4 = I2S_TCR4_FRSZ(2 - 1) | I2S_TCR4_SYWD(16 - 1) | I2S_TCR4_MF | I2S_TCR4_FSD;
            I2S3_TCR5 = I2S_TCR5_WNW(16 - 1) | I2S_TCR5_W0W(16 - 1) | I2S_TCR5_FBT(16 - 1);
        }
    };

} // namespace craft

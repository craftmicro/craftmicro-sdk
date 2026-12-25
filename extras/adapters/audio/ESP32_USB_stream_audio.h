#pragma once

/**
 * Craft Micro audio adapter that sends the audio of an ESP32 over its USB
 * serial port to a computer, which plays it. It is for hearing audio on a
 * board that has no audio hardware. It is a development tool: while it runs,
 * the serial port carries only audio, so the sketch must not print.
 *
 * On a Mac, play the stream with usb_listen_macos.c from craftmicro-libxm
 * (fastmix/tools). The stream is a sequence of packets:
 *
 *     char magic[4]            "XMP2"
 *     uint16_t frames          frames in this packet
 *     uint16_t loadPermille    processor time spent producing audio, in 0.1%
 *     uint32_t ramBytes        a number chosen by the sketch (see ramBytes)
 *     uint32_t sampleRate      frames per second
 *     int16_t samples[frames * 2]
 *
 * The audio is produced by a task on the other core than the Arduino loop.
 *
 * Tested on:
 *   - LilyGo T-Display S3 (ESP32-S3, USB serial/JTAG port)
 */

#if !defined(ARDUINO_ARCH_ESP32)
#error "ESP32_USB_stream_audio.h needs an ESP32"
#endif

#include <CraftMicro.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

namespace craft {

    /**
     * @brief Audio output that streams over the USB serial port of an ESP32
     */
    class ESP32UsbStreamAudio : public AudioOutput {
    public:
        /**
         * @brief Construct a new ESP32UsbStreamAudio object
         *
         * Serial.begin must be called before begin().
         *
         * @param sampleRate    Frames per second. 24000 is enough for a game and
         *                      takes about half the processor time of 48000
         */
        ESP32UsbStreamAudio(uint32_t sampleRate = 24000) {
            this->sampleRate = sampleRate;
        }

        ~ESP32UsbStreamAudio() {
            end();
        }

        bool begin(AudioSource* source) override {
            end();
            _source = source;
            _source->setSampleRate(sampleRate);
            _stop = false;
            // Core 0. On boards with two cores the Arduino loop runs on core 1
            BaseType_t core = 0;
            _running = true;
            if (xTaskCreatePinnedToCore(_taskFunction, "craft_audio", 4096, this, 5, nullptr, core) != pdPASS) {
                _running = false;
                _source = nullptr;
                return false;
            }
            return true;
        }

        void end() override {
            if (!_running) return;
            _stop = true;
            // The task deletes itself after its current packet
            while (_running) delay(1);
            _source = nullptr;
        }

        /**
         * @brief A number that is sent in every packet and printed by the
         * listening program, for example the RAM used by the music
         */
        uint32_t ramBytes = 0;

    protected:
        // Frames per packet
        static const uint16_t CHUNK = 256;

        struct Packet {
            char magic[4];
            uint16_t frames;
            uint16_t loadPermille;
            uint32_t ramBytes;
            uint32_t sampleRate;
            int16_t samples[CHUNK * 2];
        };

        AudioSource* _source = nullptr;
        volatile bool _running = false;
        volatile bool _stop = false;
        Packet _packet;

        static void _taskFunction(void* self) {
            ((ESP32UsbStreamAudio*)self)->_run();
        }

        void _run() {
            memcpy(_packet.magic, "XMP2", 4);
            _packet.frames = CHUNK;
            _packet.sampleRate = sampleRate;
            int64_t start = esp_timer_get_time();
            uint64_t sent = 0;
            uint32_t generateMicros = 0;
            uint32_t generateFrames = 0;
            while (!_stop) {
                // Send audio at the rate it is played: after t seconds, t * sampleRate frames
                uint64_t due = (uint64_t)(esp_timer_get_time() - start) * sampleRate / 1000000;
                if (due > sent + sampleRate / 10) {
                    // The computer was not reading for over 100 ms: skip ahead
                    sent = due;
                    underruns++;
                }
                while (sent + CHUNK <= due && !_stop) {
                    int64_t t = esp_timer_get_time();
                    _source->generate(_packet.samples, CHUNK);
                    generateMicros += (uint32_t)(esp_timer_get_time() - t);
                    generateFrames += CHUNK;
                    if (generateFrames >= sampleRate) {
                        loadPermille = (uint16_t)((uint64_t)generateMicros * sampleRate / generateFrames / 1000);
                        generateMicros = 0;
                        generateFrames = 0;
                    }
                    _packet.loadPermille = loadPermille;
                    _packet.ramBytes = ramBytes;
                    Serial.write((const uint8_t*)&_packet, sizeof(_packet));
                    sent += CHUNK;
                }
                vTaskDelay(1);
            }
            _running = false;
            vTaskDelete(nullptr);
        }
    };

} // namespace craft

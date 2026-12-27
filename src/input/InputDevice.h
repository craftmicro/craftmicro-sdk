#pragma once

#include "Common.h"

namespace craft {

    /**
     * @brief The calibration of one axis of a device
     *
     * It turns a reading of the hardware into the value that a device returns
     * from InputDevice::axisRaw: 0 at rest, -32767 at one end and 32767 at the
     * other. A device class that has an axis keeps one of these per axis, so
     * that every device has the same calibration without its own code for it.
     *
     * Readings are in the range of int16_t: the lowest value the hardware can
     * give is -32768 and the highest is 32767.
     */
    struct AxisCalibration {
        int16_t min = -32768; ///< The reading at the negative end
        int16_t centre = 0; ///< The reading at rest
        int16_t max = 32767; ///< The reading at the positive end
        bool invert = false; ///< true to reverse the direction, to suit how the control is mounted

        /**
         * @brief The calibrated value of a reading
         *
         * The travel on each side of the centre is spread over the whole
         * range separately, so a control that does not rest in the middle of
         * its range still reaches both ends.
         *
         * @param reading The reading of the hardware
         * @return int16_t -32767 to 32767, and 0 at the centre
         */
        int16_t apply(int16_t reading) const {
            int32_t d = (int32_t)reading - centre;
            int32_t span = (d >= 0) ? ((int32_t)max - centre) : ((int32_t)centre - min);
            if (span <= 0) return 0;
            int32_t v = (int32_t)(((int64_t)d * 32767) / span);
            if (v > 32767) v = 32767;
            if (v < -32767) v = -32767;
            return (int16_t)(invert ? -v : v);
        }
    };

    /**
     * @brief Base class of a source of input: something that Input reads values from
     *
     * A device has outputs of three kinds, each numbered from 0:
     *   - an axis is a position (a joystick direction, a slider, a trigger),
     *   - a motion is a movement in x and y (a trackball, a mouse, a wheel),
     *   - a button is down or up.
     * A device does not know what the sketch uses its outputs for. The sketch
     * adds the device with Input::addDevice and connects each output it wants to
     * one of its own identifiers with Input::mapAxis, mapMotion or mapButton.
     *
     * The devices that read the processor's pins are in input/PinInput.h. Devices
     * for a specific product or bus are adapters in extras/adapters/input.
     */
    class InputDevice {
    public:
        virtual ~InputDevice() {}

        /**
         * @brief Prepare the hardware. Input::addDevice calls it once
         * @return false if the hardware did not answer
         */
        virtual bool begin() { return true; }

        /**
         * @brief Read the hardware. Input::update calls it on every update
         * @param dt Seconds since the previous call
         */
        virtual void update(float_t dt) {}

        /**
         * @brief The position of an axis
         *
         * The device corrects for its own hardware: where the control rests,
         * how far it travels and which way it is mounted (see AxisCalibration).
         * Values therefore mean the same for every device and board.
         *
         * @param output The number of the axis, from 0
         * @return int16_t 0 at rest, -32767 at one end and 32767 at the other
         */
        virtual int16_t axisRaw(uint8_t output) { return 0; }

        /**
         * @brief The movement of a motion output since the previous call of this method
         *
         * The device sets its own count back to zero in this call.
         *
         * @param output The number of the motion output, from 0
         * @param dx (out) Counts moved in x. Right is positive
         * @param dy (out) Counts moved in y. Down is positive
         */
        virtual void motion(uint8_t output, int32_t& dx, int32_t& dy) {
            dx = 0;
            dy = 0;
        }

        /**
         * @brief Whether a button is down. The device does not need to debounce it
         * @param output The number of the button, from 0
         */
        virtual bool button(uint8_t output) { return false; }
    };

} // namespace craft

#pragma once

#include "Common.h"

namespace craft {

    class Input;

    /**
     * @brief The calibration of one axis of a device
     *
     * It turns a reading of the hardware into the value that a device returns
     * from InputDevice::axisRaw: 0 at rest, -32767 at one end and 32767 at the
     * other. A device class that has an axis keeps one of these per axis, so
     * that every device has the same calibration without its own code for it.
     *
     * The steps, in this order: the rest position and the travel, the dead
     * zone, the sensitivity curve, the direction.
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
         * Part of the travel around the rest position that gives 0 (0.0 to
         * 0.95). The rest of the travel is spread over the whole range, so the
         * value rises from 0 at the edge of the dead zone.
         */
        float_t deadZone = 0.1f;

        /**
         * The shape of the response, -1.0 to 1.0. At 0 the value rises in a
         * straight line from rest to the end. Above 0 the control is more
         * sensitive: the value rises quickly near rest and flattens towards
         * the end. Below 0 it is less sensitive: the value stays low for
         * longer and rises steeply towards the end. Rest and both ends give
         * the same values at every setting.
         */
        float_t sensitivity = 0;

        /**
         * @brief The calibrated value of a reading
         *
         * The travel on each side of the centre is spread over the whole
         * range separately, so a control that does not rest in the middle of
         * its range still reaches both ends.
         *
         * This does floating point arithmetic, so a device calls it when it
         * has a new reading and keeps the result, not in every axisRaw call.
         *
         * @param reading The reading of the hardware
         * @return int16_t -32767 to 32767, and 0 at the centre
         */
        int16_t apply(int16_t reading) const {
            int32_t d = (int32_t)reading - centre;
            int32_t span = (d >= 0) ? ((int32_t)max - centre) : ((int32_t)centre - min);
            if (span <= 0) return 0;
            bool negative = (d < 0);
            // The distance from rest, 0 to 1
            float_t t = (float_t)(negative ? -d : d) / (float_t)span;
            if (t <= deadZone) return 0;
            if (t > 1) t = 1;
            t = (t - deadZone) / (1 - deadZone);
            // The curve t(1+k)/(1+kt) rises steeply at first and flattens.
            // Its mirror image t/(1+k-kt) does the opposite. k = 0 is a straight line
            if (sensitivity > 0) {
                float_t k = sensitivity * 4;
                t = (t * (1 + k)) / (1 + k * t);
            }
            else if (sensitivity < 0) {
                float_t k = -sensitivity * 4;
                t = t / (1 + k - k * t);
            }
            int32_t v = (int32_t)(t * 32767 + 0.5f);
            if (negative != invert) v = -v;
            return (int16_t)v;
        }
    };

    /**
     * @brief Base class of a source of input: something that Input reads values from
     *
     * A device has outputs of three kinds, each numbered from 0:
     *   - an axis is a position (a joystick direction, a slider, a trigger),
     *   - a motion is a movement along one line, counted in steps (a rotary
     *     encoder, a wheel, one direction of a trackball or mouse),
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
         *
         * A device with a motion output takes the counts that it collected
         * since the previous call here, and keeps them for motion() to return.
         *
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
         * @brief The movement of a motion output between the last two calls of update()
         *
         * This method does not change anything in the device: every call
         * between two updates returns the same counts, as axisRaw() and
         * button() return the same state. Input calls it once for each
         * identifier that the output is mapped to, so all of them receive the
         * movement.
         *
         * A device that counts in an interrupt moves its count to a second
         * variable in update(), with interrupts off for that moment, sets the
         * count back to zero there, and returns the second variable here.
         *
         * A motion output has one direction. A control that moves in two (a
         * trackball, a mouse) has two outputs: by convention x first, where
         * right is positive, then y, where down is positive. A rotary encoder
         * has one, where clockwise is positive, and counts one per detent
         * whatever number of electrical steps a detent has.
         *
         * @param output The number of the motion output, from 0
         * @return int32_t Counts moved, positive or negative
         */
        virtual int32_t motion(uint8_t output) { return 0; }

        /**
         * @brief Whether a button is down. The device does not need to debounce it
         * @param output The number of the button, from 0
         */
        virtual bool button(uint8_t output) { return false; }

        /**
         * @brief Whether a button output is a key
         *
         * A key is a button with fewer actions. Input sends only
         * ClickType::down, ClickType::click and ClickType::up for it, and it
         * sends the click when the key goes down, not when it comes up. Input
         * does not debounce a key and does not detect double clicks or holds,
         * so the device must debounce it. A device repeats a key that is held
         * by returning false from button() for one update (see PinKey).
         *
         * @param output The number of the button, from 0
         */
        virtual bool buttonIsKey(uint8_t output) { return false; }

        /**
         * @brief Map the outputs of this device to the built-in input events, in the usual way for its kind of control
         *
         * This is a short way to make the calls of Input::mapButton,
         * Input::mapEvent and Input::mapAxisEvent that most sketches would make
         * for this device. For example, a direction pad sends Event::input_up,
         * input_down, input_left and input_right for its directions. The sketch
         * then only listens for the events.
         *
         * Input::addDevice calls it unless its second parameter is false, so a
         * sketch seldom calls it.
         *
         * The device takes identifiers that are not in use from the highest
         * number down (Input::unusedButton, Input::unusedAxis), so they do not
         * meet identifiers that the sketch numbers from 0. The mappings are
         * ordinary ones, and the sketch can change them afterwards.
         *
         * @param input The Input that the device was added to
         * @return false if the device has no standard mapping, or if there were not
         *         enough unused identifiers (some outputs may then be mapped already)
         */
        virtual bool mapStandardEvents(Input* input) { return false; }
    };

} // namespace craft

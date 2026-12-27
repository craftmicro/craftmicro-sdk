#pragma once

#include "display/Display.h"
#include "display/Stage.h"
#include "display/Messenger.h"
#include "physics/Tween.h"
#include "input/Input.h"

/**
 * Application
 **/
namespace craft {

    /**
     * @brief The application object. It owns the stage, input, messenger and tweens, and updates them.
     *
     * An app manages:
     * - Input (see Input.h)
     * - Messages (see Messenger.h)
     * - Tweens (see Tween.h)
     *
     * and can optionally manage:
     * - Graphics and display (see Stage.h and Display.h)
     */
    class App : public Listener {
    public:

        /**
         * Constructor with display
         * @param	display			A display. Can be nullptr for non-graphical apps.
         **/
        App(Display* display = nullptr);

        /**
         * Destructor
         **/
        ~App();

        /**
         * The display. Null for non-graphical apps.
         */
        Display* display = nullptr;

        /**
         * The stage for rendering graphics. Always exists, but has no size and is not
         * rendered if there is no display.
         */
        Stage* stage;

        /**
         * Input
         **/
        Input* input;

        /**
         * Listener for messages/events
         */
        Messenger* messenger;

        /**
         * Tween object for animations
         */
        Tween* tweens;

        /**
         * Set target FPS for rendering functions. This includes
         * tweening and updating the display.
         * @param 	fps 	Default 30
         */
        void renderFPS(uint16_t fps);

        /**
         * The target FPS for rendering functions, as set with renderFPS(fps).
         * @return 0 if a frame is rendered on every update
         */
        uint16_t renderFPS();

        /**
         * Update the app
         */
        void update();

        /**
         * Initialise serial for debugging messages
         * @param waitUntilReady If true, wait until serial object is ready (maximum of 2 seconds)
         */
        void serialBegin(bool waitUntilReady = false);

    protected:

        /**
         * Called from constructor
         */
        void _init();

        /**
         * The time between two renders, in microseconds. Set by renderFPS. 0 means render on every update.
         */
        uint32_t _renderDeltaMicrosMax = (1.0 / 30.0) * 1000000; // 30fps

        /**
         * The time accumulated since the last render, in microseconds
         */
        uint32_t renderDeltaMicros = 0;

        /**
         * The value of renderDeltaMicros at the start of the current render, in seconds
         */
        float_t renderDeltaSecs = 0;

        /**
         * The value of micros() at the start of the current update
         */
        uint32_t thisMicros;

        /**
         * The value of micros() at the start of the previous update
         */
        uint32_t lastMicros;

        /**
         * The time between the previous update and the current update, in microseconds
         */
        uint32_t deltaMicros;

        /**
         * The time between the previous update and the current update, in seconds
         */
        float_t deltaSecs;

    };

} // namespace craft

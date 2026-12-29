#pragma once

#include "Common.h"
#include "utils/LinkedList.h"
#include "physics/Easing.h"

namespace craft {

    /**
     * @brief Function that a tween calls when it finishes
     *
     * The argument is the callbackData pointer that was passed to Tween::addTween.
     */
    typedef void (*TweenCallback)(void*);

    /**
     * @brief Tween item. Holds details of a single tween in a linked list.
     */
    class TweenItem : public LinkedList<TweenItem> {
    public:
        /**
         * @brief Create the tween item and set the property to the start value
         *
         * @param property The value that the tween changes
         * @param from The value at the start of the tween
         * @param to The value at the end of the tween
         * @param seconds The duration of the tween
         * @param ease The easing function
         * @param callback Function to call when the tween finishes, or null
         * @param callbackData Pointer passed to the callback
         */
        TweenItem(float_t* property, float_t from, float_t to, float_t seconds, EasingFunction ease, TweenCallback callback, void* callbackData);

        /**
         * @brief Removes the tween item and returns the next one in the list
         * @return TweenItem* The next tween item
         */
        TweenItem* remove();

        float_t* property; ///< The value that the tween changes

        float_t from; ///< The value at the start of the tween
        float_t change; ///< The end value minus the start value
        float_t current; ///< Seconds since the tween started
        float_t seconds; ///< The duration of the tween in seconds
        float_t seconds_inv; ///< 1 / seconds
        EasingFunction ease; ///< The easing function
        TweenCallback callback; ///< Function to call when the tween finishes, or null
        void* callbackData; ///< Pointer passed to the callback
        bool removed = false; ///< True if the tween is done, or was removed from a callback during an update. Tween::update deletes it
    };

    /**
     * @brief Changes float_t values over time (tweening)
     *
     * Each tween changes one value from a start value to an end value over a number
     * of seconds, using an easing function. update() advances all tweens.
     */
    class Tween {
    public:
        ~Tween();

        /**
         * Add a tween. The property is set to the start value immediately.
         * @param property The value that the tween changes. It must exist until the tween finishes or is removed
         * @param from The value at the start of the tween
         * @param to The value at the end of the tween
         * @param seconds The duration of the tween
         * @param ease The easing function, for example easeNone
         * @param callback Function to call when the tween finishes, or null
         * @param callbackData Pointer passed to the callback
         */
        void addTween(float_t* property, float_t from, float_t to, float_t seconds, EasingFunction ease, TweenCallback callback, void* callbackData);

        /**
         * Remove all tweens of a property. The property keeps its current value and the callbacks are not called.
         * @param property The value that the tweens change
         */
        void removeTween(float_t* property);

        /**
         * Update all tweens. A tween that reaches its end is removed and then its callback is called.
         * The callback can add tweens (which start at the next update) and remove tweens.
         * @param dt Seconds since the previous call
         */
        void update(float_t dt);

    private:
        TweenItem* _tweens = nullptr;
        bool _updating = false; // True while update() is going through the tweens

    };

} // namespace craft

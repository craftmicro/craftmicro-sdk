#pragma once

namespace craft {

    /**
     * @brief Function pointer to allow specifying any easing function
     *
     * An easing function takes the progress of a tween (0 at the start, 1 at the end)
     * and returns the eased value (0 at the start, 1 at the end).
     **/
    typedef float_t(*EasingFunction)(float_t);

    // Linear interpolation (no easing)
    /**
     * @brief No easing: returns p unchanged, so the value changes at a constant rate
     * @param p Progress of the tween, from 0 (start) to 1 (end)
     * @return The eased value. It is 0 when p is 0 and 1 when p is 1
     */
    float_t easeNone(float_t p);

    // Quadratic easing; p^2
    /**
     * @brief Quadratic ease in: p^2. The change starts slowly and gets faster.
     * @param p Progress of the tween, from 0 (start) to 1 (end)
     * @return The eased value. It is 0 when p is 0 and 1 when p is 1
     */
    float_t quadraticEaseIn(float_t p);
    /**
     * @brief Quadratic ease out: -p^2 + 2p. The change starts fast and gets slower.
     * @param p Progress of the tween, from 0 (start) to 1 (end)
     * @return The eased value. It is 0 when p is 0 and 1 when p is 1
     */
    float_t quadraticEaseOut(float_t p);
    /**
     * @brief Quadratic ease in and out. The change starts slowly, is fastest at p = 0.5 and ends slowly.
     * @param p Progress of the tween, from 0 (start) to 1 (end)
     * @return The eased value. It is 0 when p is 0 and 1 when p is 1
     */
    float_t quadraticEaseInOut(float_t p);

    // Cubic easing; p^3
    /**
     * @brief Cubic ease in: p^3. The change starts slowly and gets faster.
     * @param p Progress of the tween, from 0 (start) to 1 (end)
     * @return The eased value. It is 0 when p is 0 and 1 when p is 1
     */
    float_t cubicEaseIn(float_t p);
    /**
     * @brief Cubic ease out: (p - 1)^3 + 1. The change starts fast and gets slower.
     * @param p Progress of the tween, from 0 (start) to 1 (end)
     * @return The eased value. It is 0 when p is 0 and 1 when p is 1
     */
    float_t cubicEaseOut(float_t p);
    /**
     * @brief Cubic ease in and out. The change starts slowly, is fastest at p = 0.5 and ends slowly.
     * @param p Progress of the tween, from 0 (start) to 1 (end)
     * @return The eased value. It is 0 when p is 0 and 1 when p is 1
     */
    float_t cubicEaseInOut(float_t p);

    // Quartic easing; p^4
    /**
     * @brief Quartic ease in: p^4. The change starts slowly and gets faster.
     * @param p Progress of the tween, from 0 (start) to 1 (end)
     * @return The eased value. It is 0 when p is 0 and 1 when p is 1
     */
    float_t quarticEaseIn(float_t p);
    /**
     * @brief Quartic ease out: 1 - (p - 1)^4. The change starts fast and gets slower.
     * @param p Progress of the tween, from 0 (start) to 1 (end)
     * @return The eased value. It is 0 when p is 0 and 1 when p is 1
     */
    float_t quarticEaseOut(float_t p);
    /**
     * @brief Quartic ease in and out. The change starts slowly, is fastest at p = 0.5 and ends slowly.
     * @param p Progress of the tween, from 0 (start) to 1 (end)
     * @return The eased value. It is 0 when p is 0 and 1 when p is 1
     */
    float_t quarticEaseInOut(float_t p);

    // Quintic easing; p^5
    /**
     * @brief Quintic ease in: p^5. The change starts slowly and gets faster.
     * @param p Progress of the tween, from 0 (start) to 1 (end)
     * @return The eased value. It is 0 when p is 0 and 1 when p is 1
     */
    float_t quinticEaseIn(float_t p);
    /**
     * @brief Quintic ease out: (p - 1)^5 + 1. The change starts fast and gets slower.
     * @param p Progress of the tween, from 0 (start) to 1 (end)
     * @return The eased value. It is 0 when p is 0 and 1 when p is 1
     */
    float_t quinticEaseOut(float_t p);
    /**
     * @brief Quintic ease in and out. The change starts slowly, is fastest at p = 0.5 and ends slowly.
     * @param p Progress of the tween, from 0 (start) to 1 (end)
     * @return The eased value. It is 0 when p is 0 and 1 when p is 1
     */
    float_t quinticEaseInOut(float_t p);

    // Sine wave easing; sin(p * PI/2)
    /**
     * @brief Sine ease in: sin((p - 1) * PI/2) + 1. The change starts slowly and gets faster.
     * @param p Progress of the tween, from 0 (start) to 1 (end)
     * @return The eased value. It is 0 when p is 0 and 1 when p is 1
     */
    float_t sineEaseIn(float_t p);
    /**
     * @brief Sine ease out: sin(p * PI/2). The change starts fast and gets slower.
     * @param p Progress of the tween, from 0 (start) to 1 (end)
     * @return The eased value. It is 0 when p is 0 and 1 when p is 1
     */
    float_t sineEaseOut(float_t p);
    /**
     * @brief Sine ease in and out: 0.5 * (1 - cos(p * PI)). The change starts slowly, is fastest at p = 0.5 and ends slowly.
     * @param p Progress of the tween, from 0 (start) to 1 (end)
     * @return The eased value. It is 0 when p is 0 and 1 when p is 1
     */
    float_t sineEaseInOut(float_t p);

    // Circular easing; sqrt(1 - p^2)
    /**
     * @brief Circular ease in: 1 - sqrt(1 - p^2). The change starts slowly and gets faster.
     * @param p Progress of the tween, from 0 (start) to 1 (end)
     * @return The eased value. It is 0 when p is 0 and 1 when p is 1
     */
    float_t circularEaseIn(float_t p);
    /**
     * @brief Circular ease out: sqrt((2 - p) * p). The change starts fast and gets slower.
     * @param p Progress of the tween, from 0 (start) to 1 (end)
     * @return The eased value. It is 0 when p is 0 and 1 when p is 1
     */
    float_t circularEaseOut(float_t p);
    /**
     * @brief Circular ease in and out. The change starts slowly, is fastest at p = 0.5 and ends slowly.
     * @param p Progress of the tween, from 0 (start) to 1 (end)
     * @return The eased value. It is 0 when p is 0 and 1 when p is 1
     */
    float_t circularEaseInOut(float_t p);

    // Exponential easing, base 2
    /**
     * @brief Exponential ease in: 2^(10 * (p - 1)), and 0 when p is 0. The change starts slowly and gets faster.
     * @param p Progress of the tween, from 0 (start) to 1 (end)
     * @return The eased value. It is 0 when p is 0 and 1 when p is 1
     */
    float_t exponentialEaseIn(float_t p);
    /**
     * @brief Exponential ease out: 1 - 2^(-10 * p), and 1 when p is 1. The change starts fast and gets slower.
     * @param p Progress of the tween, from 0 (start) to 1 (end)
     * @return The eased value. It is 0 when p is 0 and 1 when p is 1
     */
    float_t exponentialEaseOut(float_t p);
    /**
     * @brief Exponential ease in and out. The change starts slowly, is fastest at p = 0.5 and ends slowly.
     * @param p Progress of the tween, from 0 (start) to 1 (end)
     * @return The eased value. It is 0 when p is 0 and 1 when p is 1
     */
    float_t exponentialEaseInOut(float_t p);

    // Exponentially-damped sine wave easing
    /**
     * @brief Elastic ease in: sin(13 * PI/2 * p) * 2^(10 * (p - 1)). The value moves above and below 0 by an increasing amount, then goes to 1.
     * @param p Progress of the tween, from 0 (start) to 1 (end)
     * @return The eased value. It is 0 when p is 0 and 1 when p is 1
     */
    float_t elasticEaseIn(float_t p);
    /**
     * @brief Elastic ease out: sin(-13 * PI/2 * (p + 1)) * 2^(-10 * p) + 1. The value goes past 1, then moves above and below 1 by a decreasing amount.
     * @param p Progress of the tween, from 0 (start) to 1 (end)
     * @return The eased value. It is 0 when p is 0 and 1 when p is 1
     */
    float_t elasticEaseOut(float_t p);
    /**
     * @brief Elastic ease in and out. The value moves above and below 0 in the first half and above and below 1 in the second half.
     * @param p Progress of the tween, from 0 (start) to 1 (end)
     * @return The eased value. It is 0 when p is 0 and 1 when p is 1
     */
    float_t elasticEaseInOut(float_t p);

    // Overshooting cubic easing; 
    /**
     * @brief Back ease in: p^3 - p * sin(p * PI). The value first goes below 0, then rises to 1.
     * @param p Progress of the tween, from 0 (start) to 1 (end)
     * @return The eased value. It is 0 when p is 0 and 1 when p is 1
     */
    float_t backEaseIn(float_t p);
    /**
     * @brief Back ease out. The value rises above 1, then returns to 1.
     * @param p Progress of the tween, from 0 (start) to 1 (end)
     * @return The eased value. It is 0 when p is 0 and 1 when p is 1
     */
    float_t backEaseOut(float_t p);
    /**
     * @brief Back ease in and out. The value goes below 0 in the first half and above 1 in the second half.
     * @param p Progress of the tween, from 0 (start) to 1 (end)
     * @return The eased value. It is 0 when p is 0 and 1 when p is 1
     */
    float_t backEaseInOut(float_t p);

    // Exponentially-decaying bounce easing
    /**
     * @brief Bounce ease in: 1 - bounceEaseOut(1 - p). The value leaves 0 and returns to 0 three times, by a larger amount each time, then rises to 1.
     * @param p Progress of the tween, from 0 (start) to 1 (end)
     * @return The eased value. It is 0 when p is 0 and 1 when p is 1
     */
    float_t bounceEaseIn(float_t p);
    /**
     * @brief Bounce ease out, made of four parabola segments. The value reaches 1 four times. After each of the first three times it drops below 1 by a smaller amount.
     * @param p Progress of the tween, from 0 (start) to 1 (end)
     * @return The eased value. It is 0 when p is 0 and 1 when p is 1
     */
    float_t bounceEaseOut(float_t p);
    /**
     * @brief Bounce ease in and out: bounceEaseIn for the first half and bounceEaseOut for the second half, each scaled to half of the range
     * @param p Progress of the tween, from 0 (start) to 1 (end)
     * @return The eased value. It is 0 when p is 0 and 1 when p is 1
     */
    float_t bounceEaseInOut(float_t p);

} // namespace craft

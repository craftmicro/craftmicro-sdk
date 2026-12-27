#pragma once

#include <Arduino.h>

namespace craft {

	/**
	 * Calculate and output performance benchmark data to serial. Default is 0
	 **/
	#define CRAFTMICRO_BENCHMARK 0

	/**
	 * Use double-precision floating point. Default is 'float' (single precision)
	 */
	#define CRAFTMICRO_USE_DOUBLE 0

	/**
	 * Craft Micro makes extensive use of object pooling to recycle objects instead of
	 * creating new ones. This results in better performance, and less heap
	 * fragmentation, but does require more RAM. On low RAM systems, or for
	 * situations where you are using 1000s of simultaneous objects you may need
	 * to switch this off to use less RAM.
	 */
	#define CRAFTMICRO_OBJECT_REUSE 1

	/**
	 * The maximum number of separate areas of the display that are redrawn in one frame.
	 * Objects that change in different parts of the display are redrawn as separate areas,
	 * so that the unchanged pixels between them are not sent to the display. Areas that
	 * are close together are merged. Each area uses 12 bytes.
	 */
	#define CRAFTMICRO_DIRTY_AREAS 8

	/**
	 * Two dirty areas are merged into one if that adds this many pixels or fewer. Opening a
	 * separate area on the display has a fixed cost, so very close areas are faster as one.
	 */
	#define CRAFTMICRO_DIRTY_MERGE_PIXELS 128


	/**
	 * The number of axes, motion inputs and buttons that Input holds. A sketch
	 * gives each of them an identifier from 0 to one less than these numbers.
	 * An axis uses 12 bytes, a motion input 16 and a button 24.
	 */
	#define CRAFTMICRO_INPUT_AXES 8
	#define CRAFTMICRO_INPUT_MOTIONS 4
	#define CRAFTMICRO_INPUT_BUTTONS 16

	/**
	 * @brief Maximum title length for GUI widgets (default 32)
	 */
	#define CRAFTMICRO_GUI_MAX_TITLE_LEN 32

	/**
	 * @brief Maximum acronym length for GUI widgets (default 3)
	 */
	#define CRAFTMICRO_GUI_MAX_ACRONYM_LEN 3

	/**
	 * ######## ONLY MAKE CHANGES ABOVE THIS LINE ##########
	 */

	/**
	 * Define the floating point type to be used by the library
	 * Possible: float (default), double
	 */
	#if CRAFTMICRO_USE_DOUBLE
	typedef double float_t;
	#else
	typedef float float_t;
	#endif

	/**
	 * @brief Swap two values
	 **/
	template<typename T>
	inline void swap(T& a, T& b) {
		T t = a;
		a = b;
		b = t;
	}

	/**
	 * @brief Modified flash string helper
	 */
	#define S(string_literal) ((const char*)F(string_literal))

	/**
	 * @brief Inlining macro
	 */
	#if defined(_MSC_VER)
	#define ALWAYS_INLINE __forceinline inline
	#elif defined(__GNUC__)
	#define ALWAYS_INLINE inline
	#endif

} // ns::craft

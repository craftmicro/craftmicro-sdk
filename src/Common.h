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
	 * An axis uses 20 bytes, a motion input 16 and a button 24.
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
	 * The platform that the SDK is compiled for. Exactly one of these is 1.
	 * This is the only place in the SDK's source (the `src` folder) that tests
	 * the framework's or the compiler's own names for a processor family. The
	 * rest of the source uses the CRAFTMICRO_PLATFORM_* and CRAFTMICRO_HAS_*
	 * defines below, so support for a new platform is added here.
	 */
	#if defined(ARDUINO_ARCH_ESP32)
	#define CRAFTMICRO_PLATFORM_ESP32 1
	#else
	#define CRAFTMICRO_PLATFORM_ESP32 0
	#endif
	#if defined(TEENSYDUINO)
	#define CRAFTMICRO_PLATFORM_TEENSY 1
	#else
	#define CRAFTMICRO_PLATFORM_TEENSY 0
	#endif
	#if !CRAFTMICRO_PLATFORM_ESP32 && !CRAFTMICRO_PLATFORM_TEENSY
	#define CRAFTMICRO_PLATFORM_OTHER 1
	#else
	#define CRAFTMICRO_PLATFORM_OTHER 0
	#endif

	/**
	 * What the platform has. Each is set from the platform unless the build
	 * already defines it (for example with -D in the build flags), so a
	 * project can correct a value for a board that differs from its family.
	 */

	/**
	 * The number of bits that analogRead returns unless the sketch changes it
	 */
	#ifndef CRAFTMICRO_ANALOG_READ_BITS
	#if CRAFTMICRO_PLATFORM_ESP32
	#define CRAFTMICRO_ANALOG_READ_BITS 12
	#else
	#define CRAFTMICRO_ANALOG_READ_BITS 10
	#endif
	#endif

	/**
	 * 1 if memory for DMA has to be asked for separately from the normal heap.
	 * On an ESP32 the normal heap can give a block from external RAM (PSRAM),
	 * which the SPI hardware cannot send from with DMA. A display's transfer
	 * buffer is then allocated with heap_caps_malloc from internal RAM.
	 */
	#ifndef CRAFTMICRO_HAS_DMA_HEAP
	#define CRAFTMICRO_HAS_DMA_HEAP CRAFTMICRO_PLATFORM_ESP32
	#endif

	/**
	 * 1 if pinMode has INPUT_PULLDOWN (an internal resistor to ground).
	 * On a platform that is not named above, this is found from the
	 * framework's #define. Some frameworks have INPUT_PULLDOWN as an
	 * enumeration value, which the preprocessor cannot see: set this to 1 in
	 * the build flags for those.
	 */
	#ifndef CRAFTMICRO_HAS_INPUT_PULLDOWN
	#if CRAFTMICRO_PLATFORM_ESP32 || CRAFTMICRO_PLATFORM_TEENSY || defined(INPUT_PULLDOWN)
	#define CRAFTMICRO_HAS_INPUT_PULLDOWN 1
	#else
	#define CRAFTMICRO_HAS_INPUT_PULLDOWN 0
	#endif
	#endif

	/**
	 * 1 if pinMode has INPUT_DISABLE, which switches off the digital input of
	 * a pin that is read as an analogue voltage. Only a Teensy has it. On a Teensy 4
	 * the digital input has a "keeper" that pulls the pin towards its last
	 * digital level, which shifts the voltage of a potentiometer.
	 */
	#ifndef CRAFTMICRO_HAS_INPUT_DISABLE
	#define CRAFTMICRO_HAS_INPUT_DISABLE CRAFTMICRO_PLATFORM_TEENSY
	#endif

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

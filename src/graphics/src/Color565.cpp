#include "../Color565.h"

namespace craft {

    namespace {

        /**
         * The multipliers and the mask of green that the two functions below use. They
         * are read from volatile variables so that the compiler uses the multiply
         * instruction. It otherwise replaces each multiplication with a shift and an
         * addition, and makes the mask from two instructions, which is one instruction
         * more for every pixel on an ESP32
         */
        volatile uint32_t hiddenMultiplier = 33;
        volatile uint32_t hiddenSwappedMultiplier = 0x200001;
        volatile uint32_t hiddenGreenMultiplier = 0x10001;
        volatile uint32_t hiddenGreenMask = 0xFC00;

        /**
         * The red and the blue bits of a pixel that RGB565 keeps
         */
        const uint32_t RED_BLUE = 0xF800F8;

        // The two conversions of one pixel, as written out in convertSpan565 and
        // convertSpan565Swapped (which explain them). They are macros and not
        // functions, because with -Os the compiler calls a small function for every
        // pixel instead of putting its code into the loop
        #define CRAFT_TO_565(c) ((uint16_t)((((c & RED_BLUE) * multiplier) >> 8) | ((c >> 5) & 0x07E0)))
        #define CRAFT_TO_565_SWAPPED(c) ((uint16_t)((((c & RED_BLUE) * multiplier) >> 16) | (((c & greenMask) * greenMultiplier) >> 13)))

        /**
         * convertSpan565 for a display that draws every pixel Scale times, with the
         * scale as a constant. With a constant the compiler writes the stores of a
         * pixel one after the other. With a scale that is a variable it makes a loop
         * around the stores of each pixel, and the whole conversion then takes as long
         * as one pixel per pass does (MEASUREMENTS.md, "Conversion to RGB565 for a
         * scaled display"). It is never put into its caller, for the reason given for
         * convertSpan565 in the header.
         * @tparam	Scale		The number of times each pixel is stored
         * @param	dst			The RGB565 pixels to write (count x Scale)
         * @param	src			The ARGB 32-bit pixels
         * @param	count		The number of pixels to read
         */
        template <int Scale>
        __attribute__((noinline)) void scaledSpan565(color565* dst, const color8888* src, int32_t count) {
            const uint32_t multiplier = hiddenMultiplier;
            while (count >= 2) {
                uint32_t a = src[0], b = src[1];
                color565 ca = CRAFT_TO_565(a), cb = CRAFT_TO_565(b);
                for (int i = 0; i < Scale; i++) dst[i] = ca;
                for (int i = 0; i < Scale; i++) dst[Scale + i] = cb;
                src += 2;
                dst += 2 * Scale;
                count -= 2;
            }
            if (count > 0) {
                uint32_t a = src[0];
                color565 ca = CRAFT_TO_565(a);
                for (int i = 0; i < Scale; i++) dst[i] = ca;
            }
        }

        /**
         * convertSpan565Swapped for a display that draws every pixel Scale times. See
         * scaledSpan565.
         * @tparam	Scale		The number of times each pixel is stored
         * @param	dst			The pixels to write (count x Scale), each with red in the low byte
         * @param	src			The ARGB 32-bit pixels
         * @param	count		The number of pixels to read
         */
        template <int Scale>
        __attribute__((noinline)) void scaledSpan565Swapped(uint16_t* dst, const color8888* src, int32_t count) {
            const uint32_t multiplier = hiddenSwappedMultiplier;
            const uint32_t greenMultiplier = hiddenGreenMultiplier;
            const uint32_t greenMask = hiddenGreenMask;
            while (count >= 2) {
                uint32_t a = src[0], b = src[1];
                uint16_t ca = CRAFT_TO_565_SWAPPED(a), cb = CRAFT_TO_565_SWAPPED(b);
                for (int i = 0; i < Scale; i++) dst[i] = ca;
                for (int i = 0; i < Scale; i++) dst[Scale + i] = cb;
                src += 2;
                dst += 2 * Scale;
                count -= 2;
            }
            if (count > 0) {
                uint32_t a = src[0];
                uint16_t ca = CRAFT_TO_565_SWAPPED(a);
                for (int i = 0; i < Scale; i++) dst[i] = ca;
            }
        }

    } // namespace

    void convertSpan565(color565* dst, const color8888* src, int32_t count) {
        // Red and blue are converted with one multiplication. (c & RED_BLUE) has red at
        // bits 19 to 23 and blue at bits 3 to 7. Times 33 adds a copy that is 5 bits
        // higher. 8 bits lower, red is at bits 11 to 15 (from the first copy) and blue
        // at bits 0 to 4 (from the second). The bits above 15 are not stored.
        // Two pixels are converted in each pass, which needs one addition to each
        // pointer for two pixels
        const uint32_t multiplier = hiddenMultiplier;
        while (count >= 2) {
            uint32_t a = src[0], b = src[1];
            dst[0] = (color565)((((a & RED_BLUE) * multiplier) >> 8) | ((a >> 5) & 0x07E0));
            dst[1] = (color565)((((b & RED_BLUE) * multiplier) >> 8) | ((b >> 5) & 0x07E0));
            src += 2;
            dst += 2;
            count -= 2;
        }
        if (count > 0) {
            uint32_t a = src[0];
            dst[0] = (color565)((((a & RED_BLUE) * multiplier) >> 8) | ((a >> 5) & 0x07E0));
        }
    }

    void convertSpan565Swapped(uint16_t* dst, const color8888* src, int32_t count) {
        // Red and blue as in convertSpan565: times 0x200001 and 16 bits lower, red is
        // at bits 3 to 7 and blue at bits 8 to 12. The 6 bits of green (bits 10 to 15)
        // are converted with a second multiplication: times 0x10001 adds a copy that is
        // 16 bits higher. 13 bits lower, the high 3 bits of green are at bits 0 to 2
        // (from the first copy) and the low 3 bits at bits 13 to 15 (from the second).
        // The bits above 15 are not stored
        const uint32_t multiplier = hiddenSwappedMultiplier;
        const uint32_t greenMultiplier = hiddenGreenMultiplier;
        const uint32_t greenMask = hiddenGreenMask;
        while (count >= 2) {
            uint32_t a = src[0], b = src[1];
            dst[0] = (uint16_t)((((a & RED_BLUE) * multiplier) >> 16) | (((a & greenMask) * greenMultiplier) >> 13));
            dst[1] = (uint16_t)((((b & RED_BLUE) * multiplier) >> 16) | (((b & greenMask) * greenMultiplier) >> 13));
            src += 2;
            dst += 2;
            count -= 2;
        }
        if (count > 0) {
            uint32_t a = src[0];
            dst[0] = (uint16_t)((((a & RED_BLUE) * multiplier) >> 16) | (((a & greenMask) * greenMultiplier) >> 13));
        }
    }

    void convertSpan565Scaled(color565* dst, const color8888* src, int32_t count, int32_t scale) {
        switch (scale) {
            case 1: convertSpan565(dst, src, count); return;
            case 2: scaledSpan565<2>(dst, src, count); return;
            case 3: scaledSpan565<3>(dst, src, count); return;
            case 4: scaledSpan565<4>(dst, src, count); return;
        }
        // Any other scale: two pixels per pass, with a loop around the stores of each
        const uint32_t multiplier = hiddenMultiplier;
        while (count >= 2) {
            uint32_t a = src[0], b = src[1];
            color565 ca = CRAFT_TO_565(a), cb = CRAFT_TO_565(b);
            for (int32_t i = 0; i < scale; i++) *dst++ = ca;
            for (int32_t i = 0; i < scale; i++) *dst++ = cb;
            src += 2;
            count -= 2;
        }
        if (count > 0) {
            uint32_t a = src[0];
            color565 ca = CRAFT_TO_565(a);
            for (int32_t i = 0; i < scale; i++) *dst++ = ca;
        }
    }

    void convertSpan565SwappedScaled(uint16_t* dst, const color8888* src, int32_t count, int32_t scale) {
        switch (scale) {
            case 1: convertSpan565Swapped(dst, src, count); return;
            case 2: scaledSpan565Swapped<2>(dst, src, count); return;
            case 3: scaledSpan565Swapped<3>(dst, src, count); return;
            case 4: scaledSpan565Swapped<4>(dst, src, count); return;
        }
        const uint32_t multiplier = hiddenSwappedMultiplier;
        const uint32_t greenMultiplier = hiddenGreenMultiplier;
        const uint32_t greenMask = hiddenGreenMask;
        while (count >= 2) {
            uint32_t a = src[0], b = src[1];
            uint16_t ca = CRAFT_TO_565_SWAPPED(a), cb = CRAFT_TO_565_SWAPPED(b);
            for (int32_t i = 0; i < scale; i++) *dst++ = ca;
            for (int32_t i = 0; i < scale; i++) *dst++ = cb;
            src += 2;
            count -= 2;
        }
        if (count > 0) {
            uint32_t a = src[0];
            uint16_t ca = CRAFT_TO_565_SWAPPED(a);
            for (int32_t i = 0; i < scale; i++) *dst++ = ca;
        }
    }

    #undef CRAFT_TO_565
    #undef CRAFT_TO_565_SWAPPED

} // namespace craft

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

} // namespace craft

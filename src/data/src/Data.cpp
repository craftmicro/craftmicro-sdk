#include "../Data.h"

namespace craft {

    uint32_t get32bits(uint8_t* p, uint32_t i) {
        p += (i << 2);
        return (p[0] << 24) | (p[1] << 16) | (p[2] << 8) | p[3];
    }
    uint32_t get24bits(uint8_t* p, uint32_t i) {
        p += (i * 3);
        return (p[0] << 16) | (p[1] << 8) | p[2];
    }
    uint32_t get16bits(uint8_t* p, uint32_t i) {
        p += (i << 1);
        return (p[0] << 8) | p[1];
    }
    uint32_t get8bits(uint8_t* p, uint32_t i) {
        p += i;
        return p[0];
    }
    uint32_t get4bits(uint8_t* p, uint32_t i) {
        p += (i >> 1);
        i = i - ((i >> 1) << 1); // rem 0 or 1
        return (p[0] >> (1 - i) * 4) & 0b1111;
    }
    uint32_t get2bits(uint8_t* p, uint32_t i) {
        p += (i >> 2);
        i = i - ((i >> 2) << 2); // rem 0-3
        return (p[0] >> (3 - i) * 2) & 0b11;
    }
    uint32_t get1bits(uint8_t* p, uint32_t i) {
        p += (i >> 3);
        i = i - ((i >> 3) << 3); // rem 0-7
        return (p[0] >> (7 - i)) & 0b1;
    }

    accessBits getAccessorForBits(uint8_t bits) {
        switch (bits) {
            case 32: return get32bits;
            case 24: return get24bits;
            case 16: return get16bits;
            case 8: return get8bits;
            case 4: return get4bits;
            case 2: return get2bits;
            case 1: return get1bits;
            default:
                return 0;
        }
        return 0;
    }

}
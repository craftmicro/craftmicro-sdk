#pragma once

#include "Common.h"

/**
 * General functions for data access and manipulation
 */
namespace craft {

    // Accessor function type
    typedef uint32_t(*accessBits)(uint8_t*, uint32_t);

    /**
     * @brief Get the Accessor function for the required number of bits
     *
     * @param bits The number of bits to access
     * @return accessBits The accessor function
     */
    accessBits getAccessorForBits(uint8_t bits);

    // Accessor functions for various bit widths
    uint32_t get32bits(uint8_t* p, uint32_t i);
    uint32_t get24bits(uint8_t* p, uint32_t i);
    uint32_t get16bits(uint8_t* p, uint32_t i);
    uint32_t get8bits(uint8_t* p, uint32_t i);
    uint32_t get4bits(uint8_t* p, uint32_t i);
    uint32_t get2bits(uint8_t* p, uint32_t i);
    uint32_t get1bits(uint8_t* p, uint32_t i);

}
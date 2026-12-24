#pragma once

#include "Common.h"

/**
 * General functions for data access and manipulation
 */
namespace craft {

    /**
     * @brief Type of a function that reads one value from packed data
     *
     * The first argument is a pointer to the start of the data. The second argument is the
     * index of the value, counted in values (not in bytes). The function returns the value.
     */
    typedef uint32_t(*accessBits)(uint8_t*, uint32_t);

    /**
     * @brief Get the Accessor function for the required number of bits
     *
     * @param bits The number of bits to access
     * @return accessBits The accessor function
     */
    accessBits getAccessorForBits(uint8_t bits);

    // Accessor functions for various bit widths
    /**
     * @brief Read one 32-bit value from data in which each value uses 4 bytes
     *
     * The bytes of a value are stored most significant byte first.
     *
     * @param p Pointer to the start of the data
     * @param i The index of the value, counted in values
     * @return uint32_t The value
     */
    uint32_t get32bits(uint8_t* p, uint32_t i);

    /**
     * @brief Read one 24-bit value from data in which each value uses 3 bytes
     *
     * The bytes of a value are stored most significant byte first.
     *
     * @param p Pointer to the start of the data
     * @param i The index of the value, counted in values
     * @return uint32_t The value
     */
    uint32_t get24bits(uint8_t* p, uint32_t i);

    /**
     * @brief Read one 16-bit value from data in which each value uses 2 bytes
     *
     * The bytes of a value are stored most significant byte first.
     *
     * @param p Pointer to the start of the data
     * @param i The index of the value, counted in values
     * @return uint32_t The value
     */
    uint32_t get16bits(uint8_t* p, uint32_t i);

    /**
     * @brief Read one 8-bit value from data in which each value uses 1 byte
     *
     * @param p Pointer to the start of the data
     * @param i The index of the value, counted in values
     * @return uint32_t The value
     */
    uint32_t get8bits(uint8_t* p, uint32_t i);

    /**
     * @brief Read one 4-bit value from data in which each byte holds 2 values
     *
     * The first value in a byte is in the most significant bits.
     *
     * @param p Pointer to the start of the data
     * @param i The index of the value, counted in values
     * @return uint32_t The value (0-15)
     */
    uint32_t get4bits(uint8_t* p, uint32_t i);

    /**
     * @brief Read one 2-bit value from data in which each byte holds 4 values
     *
     * The first value in a byte is in the most significant bits.
     *
     * @param p Pointer to the start of the data
     * @param i The index of the value, counted in values
     * @return uint32_t The value (0-3)
     */
    uint32_t get2bits(uint8_t* p, uint32_t i);

    /**
     * @brief Read one 1-bit value from data in which each byte holds 8 values
     *
     * The first value in a byte is in the most significant bit.
     *
     * @param p Pointer to the start of the data
     * @param i The index of the value, counted in values
     * @return uint32_t The value (0-1)
     */
    uint32_t get1bits(uint8_t* p, uint32_t i);

}
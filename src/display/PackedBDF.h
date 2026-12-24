#pragma once

/**
 * This is the original ILI9341_t3_font_t data structure by Paul Stoffregen,
 * renamed as packedbdf_t. This is an attempt to make a generic name that
 * is not dependend on any specific display or any specific microprocessor.
 *
 * Documentation on the packedbdf_t font data format:
 * https://github.com/projectitis/packedbdf
 *
 * Original documentation on the ILI9341_t3 font data format:
 * https://forum.pjrc.com/threads/54316-ILI9341_t-font-structure-format
 *
 * The name ILI9341_t3_font_t is not declared here, because that would conflict with
 * the ILI9341_t3 library when a sketch uses both.
 */
namespace craft {

    /**
     * @brief A font in the packed BDF format.
     * The glyphs are stored as a stream of bits. Each glyph starts with a header
     * (3 bits of encoding, then width, height, x offset, y offset and delta), followed
     * by its pixels. The font can have two ranges of character codes. Font reads this struct.
     */
    typedef struct {
        const unsigned char* index;         ///< Table with the offset of each glyph in `data`. Each entry has `bits_index` bits
        const unsigned char* unicode;       ///< Unicode table. Font does not read it: a character outside both index ranges has no glyph
        const unsigned char* data;          ///< The glyph data (a header and the pixels for each glyph)
        unsigned char version;              ///< Format version. 23 is an anti-aliased font (more than 1 bit per pixel)
        unsigned char reserved;             ///< When `version` is 23, the lowest 2 bits plus 1 are the number of bits per pixel
        unsigned char index1_first;         ///< First character code of the first range
        unsigned char index1_last;          ///< Last character code of the first range
        unsigned char index2_first;         ///< First character code of the second range
        unsigned char index2_last;          ///< Last character code of the second range
        unsigned char bits_index;           ///< Number of bits in each entry of `index`
        unsigned char bits_width;           ///< Number of bits of the width in a glyph header
        unsigned char bits_height;          ///< Number of bits of the height in a glyph header
        unsigned char bits_xoffset;         ///< Number of bits of the x offset in a glyph header
        unsigned char bits_yoffset;         ///< Number of bits of the y offset in a glyph header
        unsigned char bits_delta;           ///< Number of bits of the delta (the distance to the next character) in a glyph header
        unsigned char line_space;           ///< Line height in pixels
        unsigned char cap_height;           ///< Height of a capital letter in pixels
    } packedbdf_t;

} // namespace craft

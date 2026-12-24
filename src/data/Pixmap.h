#pragma once

#include "graphics/Bitmap.h"
#include "data/Data.h"

namespace craft {

    #define CRAFTMICRO_PIXMAP_MAGIC 0xB57078
    #define CRAFTMICRO_PIXMAP_VERSION 0x01

    /**
     * @brief Holds details of a pixmap in flash memory
     **/
    typedef struct {
        /**
         * Upper 3 bytes are the magic number for the pixmap format "µpx" (0xB57078).
         * The lowest byte (header & 0xFF) is the version number (0x01)
         */
        uint32_t header;

        /**
         * This is a 32-bit field:
         *      - pixelFormat[0] reserved
         *      - pixelFormat[1] reserved
         *      - pixelFormat[2]
         *          - The size of the palette minus 1 (0-255)
         *      - pixelFormat[3]
         *          - The lowest 7 bits (pf & 0x7F) are the pixel color format (see PixelFormat)
         *          - If the MSB is set (pf & 0x80) the pixmap is indexed and uses a palette.
         *          - Grayscale pixel formats are never indexed.
         */
        uint32_t pixelFormat;

        /**
         * For non-alpha pixel formats, the color to treat as fully transparent. Usually fuchsia.
         * If the pixmap is indexed, this is the index of the transparent color in the palette.
         */
        uint32_t transparentColor;

        /**
         * Width of pixmap in pixels
         */
        uint16_t width;

        /**
         * height of pixmap in pixels
         */
        uint16_t height;

        /**
         * If tiled, the width of each tile in the map.
         * If not tiled should be the full width of the pixmap.
         */
        uint16_t tileWidth;

        /**
         * height of each tile in the map.
         * If not tiled should be the full height of the pixmap.
         */
        uint16_t tileHeight;

        /**
         * Palette data.
         * If the pixmap is indexed, the palette is stored here. The size of each entry is
         * determined by the pixel format. Otherwise this is a null pointer.
         */
        const uint8_t* palette;

        /**
         * Pixel data.
         * If the data is indexed, the pixels are stored as indexes. The bits for each index is
         * determined by the size of the palette. The possible bit lengths are:
         *     - 1 bit: up to 2 colors
         *     - 2 bits: up to 4 colors
         *     - 3 bits: up to 8 colors
         *     - ... and so on, to 8 bits: up to 256 colors
         * Indexes are packed from the most significant bit and can cross a byte boundary.
         * If the data is not indexed, the pixels are stored as raw pixel data. The format of the
         * pixel data is determined by the pixel format.
         */
        const uint8_t* data;

    } PixmapData;

    /**
     * @brief Type of the function that a Pixmap uses to read one pixel. Used internally by the pixmap
     *
     * The arguments, in order, are: pointer to the pixel data, the palette as color8888 values,
     * the function that converts a stored pixel to color8888, the width of a palette index in
     * bits, the bit mask of a palette index, the offset of the pixel in pixels, and (out) the
     * color of the pixel.
     */
    typedef void(*_pixmapGetPixel)(uint8_t*, color8888*, access8888, uint8_t, uint8_t, uint32_t, uint32_t&);

    /**
     * @brief Class for accessing a pixmap
     */
    class Pixmap {
    public:
        /**
         * @brief Construct a new Pixmap object
         *
         * @param pixmap The pixmap data to use. If it is not null, it is passed to set()
         */
        Pixmap(const PixmapData* pixmap = nullptr);

        /**
         * @brief Destroy the Pixmap object. Frees the palette
         */
        ~Pixmap();

        /**
         * The pixel format of the pixmap.
         */
        PixelFormat pixelFormat = PixelFormat::Unknown;

        /**
         * The pixmap that contains the pixel data.
         */
        const PixmapData* pixmapData = nullptr;

        /**
         * The size of the palette (up to 256)
         */
        uint16_t paletteLength = 0;

        /**
         * The palette for the pixmap.
         */
        color8888* palette = nullptr;

        /**
         * @brief Reset back to defaults. Frees the palette and sets the pixel format to Unknown
         */
        void reset();

        /**
         * @brief Set the pixmap to use
         *
         * Asserts that the header is valid and that the size is a multiple of the tile size.
         * If the pixmap is indexed, allocates a palette and converts each palette entry to
         * color8888.
         *
         * @param pixmapData The pixmap data
         */
        void set(const PixmapData* pixmapData);

        /**
         * @brief Get a pixel from the pixmap data by offset
         *
         * @param offset The offset of the pixel, in pixels, from the start of the pixel data
         * @return color8888 The color of the pixel
         */
        color8888 getPixel(uint32_t offset);

        /**
         * @brief Get a run of pixels from the pixmap data
         *
         * The offset of the first pixel is 'offset' and the offset changes by 'step' for each
         * pixel after it.
         *
         * @param offset The offset of the first pixel, in pixels, from the start of the pixel data
         * @param step The number of pixels to add to the offset after each pixel. Can be negative
         * @param count The number of pixels to get
         * @param out (out) The colors of the pixels. Must have space for 'count' colors
         */
        void getPixels(uint32_t offset, int32_t step, int32_t count, color8888* out);

    private:
        // Pixel accessor
        _pixmapGetPixel _getPixel;

        // Pixel accessor for correct pixel format
        access8888 _getPixelAs8888;

        // Data accessor for color index from palette
        uint8_t _paletteIndexWidth = 0;

        // Mask for palette index
        uint8_t _paletteIndexMask = 0;
    };

}
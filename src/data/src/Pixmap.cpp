#include "../Pixmap.h"
#include <assert.h>

namespace craft {

    /**
     * @brief Read one pixel of a pixmap that has no palette
     *
     * @param data Pointer to the pixel data
     * @param palette Not used
     * @param c_accessor The function that reads a stored pixel and converts it to color8888
     * @param bitWidth Not used
     * @param bitMask Not used
     * @param offset The offset of the pixel, in pixels, from the start of the pixel data
     * @param result (out) The color of the pixel
     */
    void _pixmapGetPixelFromData(uint8_t* data, color8888* palette, access8888 c_accessor, uint8_t bitWidth, uint8_t bitMask, uint32_t offset, uint32_t& result) {
        c_accessor(data, offset, result);
    }

    /**
     * @brief Read one pixel of a pixmap that has a palette
     *
     * Reads the palette index of the pixel and returns the palette color at that index.
     * Indexes are packed from the most significant bit and can cross a byte boundary.
     *
     * @param data Pointer to the pixel data (packed palette indexes)
     * @param palette The palette as color8888 values
     * @param c_accessor Not used
     * @param bitWidth The width of one palette index, in bits
     * @param bitMask The bit mask of one palette index
     * @param offset The offset of the pixel, in pixels, from the start of the pixel data
     * @param result (out) The color of the pixel
     */
    void _pixmapGetPixelFromPalette(uint8_t* data, color8888* palette, access8888 c_accessor, uint8_t bitWidth, uint8_t bitMask, uint32_t offset, uint32_t& result) {
        uint32_t bits = bitWidth * offset;
        uint32_t byteOffset = bits >> 3;
        int8_t bitOffset = 8 - (bits & 7) - bitWidth;
        uint32_t paletteIndex;
        if (bitOffset < 0) {
            paletteIndex = ((data[byteOffset] << -bitOffset) | (data[byteOffset + 1] >> 8 + bitOffset)) & bitMask;
        }
        else {
            paletteIndex = (data[byteOffset] >> bitOffset) & bitMask;
        }
        result = palette[paletteIndex];
    }

    Pixmap::Pixmap(const PixmapData* pixmap) {
        if (pixmap) set(pixmap);
    }

    Pixmap::~Pixmap() {
        reset();
    }

    void Pixmap::reset() {
        if (palette) {
            free(palette);
        }
        palette = nullptr;
        paletteLength = 0;
        pixelFormat = PixelFormat::Unknown;
    }

    void Pixmap::set(const PixmapData* pixmapData) {
        assert((pixmapData->header >> 8) == CRAFTMICRO_PIXMAP_MAGIC);
        assert((pixmapData->header & 0xff) == CRAFTMICRO_PIXMAP_VERSION);
        assert(pixmapData->width % pixmapData->tileWidth == 0);
        assert(pixmapData->height % pixmapData->tileHeight == 0);
        this->pixmapData = pixmapData;
        pixelFormat = (PixelFormat)(pixmapData->pixelFormat & 0x7F);
        if (pixmapData->pixelFormat & 0x80) {
            paletteLength = ((pixmapData->pixelFormat >> 8) & 0xFF) + 1;
            _getPixelAs8888 = getAccessor8888(pixelFormat);
            palette = (color8888*)malloc(paletteLength * 4);
            for (int i = 0; i < paletteLength; i++) {
                _getPixelAs8888((uint8_t*)pixmapData->palette, i, palette[i]);
            }
            _getPixel = _pixmapGetPixelFromPalette;
            _paletteIndexWidth = 1;
            while ((1 << _paletteIndexWidth) < paletteLength) _paletteIndexWidth += 1;
            _paletteIndexMask = (1 << _paletteIndexWidth) - 1;
        }
        else {
            _getPixel = _pixmapGetPixelFromData;
            _getPixelAs8888 = getAccessor8888(pixelFormat);
        }
    }

    void Pixmap::getPixels(uint32_t offset, int32_t step, int32_t count, color8888* out) {
        const uint8_t* data = (const uint8_t*)pixmapData->data;
        if (palette) {
            // Palette indexes are packed from the most significant bit and can cross a byte boundary
            uint32_t width = _paletteIndexWidth;
            uint32_t mask = _paletteIndexMask;
            int32_t bits = width * offset;
            int32_t bitStep = (int32_t)width * step;
            while (count--) {
                uint32_t byteOffset = bits >> 3;
                int32_t shift = 16 - (bits & 7) - width;
                // The second byte is read only if the index reaches into it, because it
                // can be past the end of the data
                uint32_t word = data[byteOffset] << 8;
                if (shift < 8) word |= data[byteOffset + 1];
                *out++ = palette[(word >> shift) & mask];
                bits += bitStep;
            }
        }
        else {
            while (count--) {
                _getPixelAs8888((uint8_t*)data, offset, *out++);
                offset += step;
            }
        }
    }

    void Pixmap::getPixelsScaled(uint32_t offset, int32_t u, int32_t du, int32_t count, color8888* out) {
        const uint8_t* data = (const uint8_t*)pixmapData->data;
        if (palette) {
            // As in getPixels, but the bit position is calculated for every pixel,
            // because the pixels are not at equal distances in the data
            uint32_t width = _paletteIndexWidth;
            uint32_t mask = _paletteIndexMask;
            uint32_t rowBits = width * offset;
            while (count--) {
                uint32_t bits = rowBits + width * (uint32_t)(u >> 16);
                uint32_t byteOffset = bits >> 3;
                int32_t shift = 16 - (bits & 7) - width;
                uint32_t word = data[byteOffset] << 8;
                if (shift < 8) word |= data[byteOffset + 1];
                *out++ = palette[(word >> shift) & mask];
                u += du;
            }
        }
        else {
            while (count--) {
                _getPixelAs8888((uint8_t*)data, offset + (uint32_t)(u >> 16), *out++);
                u += du;
            }
        }
    }

    void Pixmap::getPixelsAffine(uint32_t offset, int32_t stride, int32_t u, int32_t v, int32_t du, int32_t dv, int32_t count, color8888* out) {
        const uint8_t* data = (const uint8_t*)pixmapData->data;
        if (palette) {
            uint32_t width = _paletteIndexWidth;
            uint32_t mask = _paletteIndexMask;
            while (count--) {
                uint32_t bits = width * (offset + (uint32_t)((v >> 16) * stride + (u >> 16)));
                uint32_t byteOffset = bits >> 3;
                int32_t shift = 16 - (bits & 7) - width;
                uint32_t word = data[byteOffset] << 8;
                if (shift < 8) word |= data[byteOffset + 1];
                *out++ = palette[(word >> shift) & mask];
                u += du;
                v += dv;
            }
        }
        else {
            while (count--) {
                _getPixelAs8888((uint8_t*)data, offset + (uint32_t)((v >> 16) * stride + (u >> 16)), *out++);
                u += du;
                v += dv;
            }
        }
    }

    color8888 Pixmap::getPixel(uint32_t offset) {
        uint32_t result = 0;
        _getPixel((uint8_t*)pixmapData->data, palette, _getPixelAs8888, _paletteIndexWidth, _paletteIndexMask, offset, result);
        return result;
    }

}
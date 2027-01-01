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

    /**
     * Read a run of pixels with bilinear sampling (see Pixmap::getPixelsBilinear).
     * A template, so that the code that reads the data is compiled into the loop.
     *
     * @param fetch  A function that returns the color of the pixel at an offset in the data
     * @param quad   A function that reads the 4 pixels whose top left is at an offset in
     *               the data (all inside the area) and writes their colors: top left,
     *               top right, bottom left, bottom right. It returns true if the 4
     *               have the same color
     * @param offset The offset of the top left pixel of the area
     * @param width  The width of the area
     * @param height The height of the area
     * @param u      The column of the first pixel plus 1, in 16.16 fixed point
     * @param v      The row of the first pixel plus 1, in 16.16 fixed point
     * @param du     The change of the column for each pixel
     * @param dv     The change of the row for each pixel
     * @param count  The number of pixels
     * @param inside True if all 4 pixels of every pixel of the run are inside the area
     * @param out    (out) The colors
     */
    template <typename Fetch, typename Quad>
    static inline void bilinearRun(Fetch fetch, Quad quad, uint32_t offset, int32_t width, int32_t height, int32_t u, int32_t v, int32_t du, int32_t dv, int32_t count, bool inside, color8888* out) {
        if (inside) {
            // The offset of the pixel one column and one row before the area, which
            // the positions count from
            offset -= width + 1;
            while (count--) {
                color8888 c[4];
                // 4 pixels of one color need no mixing. Pictures with areas of one
                // color, and the transparent area around a figure, have many
                if (quad(offset + (uint32_t)((v >> 16) * width + (u >> 16)), c)) *out++ = c[0];
                else *out++ = bilinear8888(c[0], c[1], c[2], c[3], (u >> 8) & 255, (v >> 8) & 255);
                u += du;
                v += dv;
            }
            return;
        }
        while (count--) {
            int32_t x = (u >> 16) - 1;
            int32_t y = (v >> 16) - 1;
            bool left = x >= 0, right = x + 1 < width;
            bool top = y >= 0, bottom = y + 1 < height;
            uint32_t p = offset + (uint32_t)(y * width + x);
            color8888 c00 = (top && left) ? fetch(p) : 0;
            color8888 c01 = (top && right) ? fetch(p + 1) : 0;
            color8888 c10 = (bottom && left) ? fetch(p + width) : 0;
            color8888 c11 = (bottom && right) ? fetch(p + width + 1) : 0;
            *out++ = bilinear8888(c00, c01, c10, c11, (u >> 8) & 255, (v >> 8) & 255);
            u += du;
            v += dv;
        }
    }

    void Pixmap::getPixelsBilinear(uint32_t offset, int32_t width, int32_t height, int32_t u, int32_t v, int32_t du, int32_t dv, int32_t count, bool inside, color8888* out) {
        const uint8_t* data = (const uint8_t*)pixmapData->data;
        if (palette) {
            const color8888* colors = palette;
            const uint32_t indexWidth = _paletteIndexWidth;
            const uint32_t mask = _paletteIndexMask;
            const uint32_t rowBits = indexWidth * (uint32_t)width;
            // The indexes of two pixels that are next to each other in a row are
            // at most 16 bits, which start at any bit of a byte: they are in 3 bytes.
            // A byte is read only if it holds a part of the two indexes, because the
            // byte after the last index can be outside the data
            auto pair = [=](uint32_t bits, uint32_t& first, uint32_t& second) {
                const uint8_t* d = data + (bits >> 3);
                uint32_t end = (bits & 7) + 2 * indexWidth;
                uint32_t word = d[0] << 16;
                if (end > 8) word |= d[1] << 8;
                if (end > 16) word |= d[2];
                first = (word >> (24 - end + indexWidth)) & mask;
                second = (word >> (24 - end)) & mask;
            };
            bilinearRun([=](uint32_t p) -> color8888 {
                uint32_t bits = indexWidth * p;
                uint32_t byteOffset = bits >> 3;
                int32_t shift = 16 - (bits & 7) - indexWidth;
                uint32_t word = data[byteOffset] << 8;
                if (shift < 8) word |= data[byteOffset + 1];
                return colors[(word >> shift) & mask];
            }, [=](uint32_t p, color8888* c) -> bool {
                uint32_t bits = indexWidth * p;
                uint32_t i00, i01, i10, i11;
                pair(bits, i00, i01);
                pair(bits + rowBits, i10, i11);
                c[0] = colors[i00];
                c[1] = colors[i01];
                c[2] = colors[i10];
                c[3] = colors[i11];
                return i00 == i01 && i10 == i11 && i00 == i10;
            }, offset, width, height, u, v, du, dv, count, inside, out);
        }
        else if (pixelFormat == PixelFormat::RGB888) {
            // The two most used formats are read here, without a call through a pointer
            auto fetch = [=](uint32_t p) -> color8888 {
                const uint8_t* d = data + p * 3;
                return 0xff000000 | (d[0] << 16) | (d[1] << 8) | d[2];
            };
            bilinearRun(fetch, [=](uint32_t p, color8888* c) -> bool {
                c[0] = fetch(p);
                c[1] = fetch(p + 1);
                c[2] = fetch(p + width);
                c[3] = fetch(p + width + 1);
                return c[0] == c[1] && c[2] == c[3] && c[0] == c[2];
            }, offset, width, height, u, v, du, dv, count, inside, out);
        }
        else if (pixelFormat == PixelFormat::ARGB8888) {
            auto fetch = [=](uint32_t p) -> color8888 {
                const uint8_t* d = data + p * 4;
                return ((uint32_t)d[0] << 24) | (d[1] << 16) | (d[2] << 8) | d[3];
            };
            bilinearRun(fetch, [=](uint32_t p, color8888* c) -> bool {
                c[0] = fetch(p);
                c[1] = fetch(p + 1);
                c[2] = fetch(p + width);
                c[3] = fetch(p + width + 1);
                return c[0] == c[1] && c[2] == c[3] && c[0] == c[2];
            }, offset, width, height, u, v, du, dv, count, inside, out);
        }
        else {
            access8888 access = _getPixelAs8888;
            auto fetch = [=](uint32_t p) -> color8888 {
                color8888 c;
                access((uint8_t*)data, p, c);
                return c;
            };
            bilinearRun(fetch, [=](uint32_t p, color8888* c) -> bool {
                c[0] = fetch(p);
                c[1] = fetch(p + 1);
                c[2] = fetch(p + width);
                c[3] = fetch(p + width + 1);
                return c[0] == c[1] && c[2] == c[3] && c[0] == c[2];
            }, offset, width, height, u, v, du, dv, count, inside, out);
        }
    }

    color8888 Pixmap::getPixel(uint32_t offset) {
        uint32_t result = 0;
        _getPixel((uint8_t*)pixmapData->data, palette, _getPixelAs8888, _paletteIndexWidth, _paletteIndexMask, offset, result);
        return result;
    }

}
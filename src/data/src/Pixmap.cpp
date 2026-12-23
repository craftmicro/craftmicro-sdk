#include "../Pixmap.h"
#include <assert.h>

namespace craft {

    void _pixmapGetPixelFromData(uint8_t* data, color8888* palette, access8888 c_accessor, uint8_t bitWidth, uint8_t bitMask, uint32_t offset, uint32_t& result) {
        c_accessor(data, offset, result);
    }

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

    color8888 Pixmap::getPixel(uint32_t offset) {
        uint32_t result = 0;
        _getPixel((uint8_t*)pixmapData->data, palette, _getPixelAs8888, _paletteIndexWidth, _paletteIndexMask, offset, result);
        return result;
    }

}
#include "../Pixmap.h"

namespace craft {

    void _pixmapGetPixelFromData(uint8_t* data, color8888* palette, access8888 c_accessor, accessBits p_accessor, uint32_t offset, uint32_t& result) {
        c_accessor(data, offset, result);
    }

    void _pixmapGetPixelFromPalette(uint8_t* data, color8888* palette, access8888 c_accessor, accessBits p_accessor, uint32_t offset, uint32_t& result) {
        result = palette[p_accessor(data, offset)];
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
        pixelFormat = (PixelFormat)(pixmapData->pixelFormat & 0x7F);
        if (pixmapData->pixelFormat & 0x80) {
            paletteLength = (pixmapData->pixelFormat >> 8) & 0xFF;
            _getPixelAs8888 = getAccessor8888(pixelFormat);
            palette = (color8888*)malloc(paletteLength * 4);
            for (int i = 0; i < paletteLength; i++) {
                _getPixelAs8888((uint8_t*)pixmapData->palette, i, palette[i]);
            }
            _getPixel = _pixmapGetPixelFromPalette;
            uint8_t bits = 1;
            while ((1 << bits) < paletteLength) bits <<= 1;
            _getPaletteIndex = getAccessorForBits(bits);
        }
        else {
            _getPixel = _pixmapGetPixelFromData;
            _getPixelAs8888 = getAccessor8888(pixelFormat);
        }
    }

    color8888 Pixmap::getPixel(uint32_t offset) {
        uint32_t result;
        _getPixel((uint8_t*)pixmapData->data, palette, _getPixelAs8888, _getPaletteIndex, offset, result);
        return result;
    }

}
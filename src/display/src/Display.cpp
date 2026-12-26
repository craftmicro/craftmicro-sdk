#include "../Display.h"
#include <string.h>
#include <stdlib.h>
#if defined(ARDUINO_ARCH_ESP32)
#include <esp_heap_caps.h>
#endif

namespace craft {

    /**
     * Allocate a transfer buffer.
     *
     * On an ESP32 with external RAM (PSRAM), the heap gives a large block from the
     * external RAM. A transfer buffer must not be there: the SPI hardware cannot send
     * from external RAM with DMA, so an adapter that sends with DMA falls back to a
     * slower way, and external RAM is slower to write to than internal RAM. So the
     * buffer is asked for from internal RAM that DMA can use. If there is none, the
     * buffer comes from the heap as on other boards.
     */
    static void* allocateTransferBuffer(size_t bytes) {
        #if defined(ARDUINO_ARCH_ESP32)
        void* buffer = heap_caps_malloc(bytes, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
        if (buffer) return buffer;
        #endif
        return malloc(bytes);
    }

    Display::~Display() {
        for (int i = 0; i < 2; i++) free(_buffers[i]);
    }

    /**
     * Initialise after user-values have been defined
     */
    void Display::_mount() {
        _rect.setSize((int)(width / pixelScale), (int)(height / pixelScale));
        _hasFramebuffer = framebuffer != nullptr;
        if (!_hasFramebuffer) {
            // At least one stage line, which is pixelScale rows of the display
            _bufferCapacity = max(bufferPixels, width * pixelScale);
            for (int i = 0; i < (doubleBuffer ? 2 : 1); i++) {
                if (pixelFormat == PixelFormat::RGB565) _buffers[i] = allocateTransferBuffer(_bufferCapacity * sizeof(uint16_t));
                else if (pixelFormat == PixelFormat::RGB888) _buffers[i] = allocateTransferBuffer(_bufferCapacity * 3);
            }
            _buffer = _buffers[0];
        }
    }

    void Display::_drawBegin(ClipRect* area) {
        _x = area->x * pixelScale;
        _w = area->width * pixelScale;
        _bandCount = 0;
        _bandLines = 1;
        if (!_hasFramebuffer && (_w > 0)) {
            _bandLines = max(1, _bufferCapacity / (_w * pixelScale));
        }
        ClipRect scaled;
        scaled.setPosAndSize(_x, area->y * pixelScale, _w, area->height * pixelScale);
        drawBegin(&scaled);
    }

    void Display::_drawLine(int y, const color8888* line, int count) {
        // Rows are 'stride' pixels apart. In the transfer buffer the rows are packed
        // together so that the whole buffer can be sent as one block.
        int stride = _hasFramebuffer ? width : _w;
        int scale = pixelScale;
        if (pixelFormat == PixelFormat::RGB565) {
            uint16_t* row = _hasFramebuffer
                ? (uint16_t*)framebuffer + (y * scale * width + _x)
                : (uint16_t*)_buffer + (_bandCount * scale * _w);
            uint16_t* p = row;
            if (swapBytes && (scale == 1)) {
                while (count--) *p++ = to565Swapped(*line++);
            }
            else if (swapBytes) {
                while (count--) {
                    uint16_t c = to565Swapped(*line++);
                    for (int i = 0; i < scale; i++) *p++ = c;
                }
            }
            else if (scale == 1) {
                while (count--) *p++ = to565(*line++);
            }
            else {
                while (count--) {
                    uint16_t c = to565(*line++);
                    for (int i = 0; i < scale; i++) *p++ = c;
                }
            }
            for (int i = 1; i < scale; i++) memcpy(row + i * stride, row, _w * 2);
        }
        else if (pixelFormat == PixelFormat::RGB888) {
            uint8_t* row = _hasFramebuffer
                ? (uint8_t*)framebuffer + (y * scale * width + _x) * 3
                : (uint8_t*)_buffer + (_bandCount * scale * _w) * 3;
            uint8_t* p = row;
            while (count--) {
                color8888 c = *line++;
                for (int i = 0; i < scale; i++) {
                    *p++ = red(c);
                    *p++ = green(c);
                    *p++ = blue(c);
                }
            }
            for (int i = 1; i < scale; i++) memcpy(row + i * stride * 3, row, _w * 3);
        }
        if (!_hasFramebuffer && (++_bandCount >= _bandLines)) _flush();
    }

    void Display::_flush() {
        if (_hasFramebuffer || (_bandCount == 0)) return;
        int count = _bandCount * pixelScale * _w;
        if (pixelFormat == PixelFormat::RGB565) drawPixels565((uint16_t*)_buffer, count);
        else if (pixelFormat == PixelFormat::RGB888) drawPixels888((uint8_t*)_buffer, count);
        _bandCount = 0;
        // With two buffers, fill the other one next. The one just given to the
        // adapter is not written again until the adapter's next call has returned
        if (_buffers[1]) _buffer = (_buffer == _buffers[0]) ? _buffers[1] : _buffers[0];
    }

    void Display::_drawEnd() {
        _flush();
        drawEnd();
    }

} // namespace craft

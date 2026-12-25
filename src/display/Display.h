#pragma once

#include "Common.h"
#include "geom/ClipRect.h"
#include "graphics/Bitmap.h"
#include "graphics/Color8888.h"
#include "graphics/Color565.h"

namespace craft {

    /**
     * @brief Base class for a display adapter. A subclass sends the pixels to the display hardware.
     *
     * To use this class, you must subclass it and provide all properties:
     * - pixelFormat
     * - width
     * - height
     * - pixelScale
     * - framebuffer
     **/
    class Display {
    public:
        /**
         * @brief Destroy the Display object
         *
         * If a framebuffer is supplied, the user manages it's lifecycle.
         */
        ~Display();

        /**
         * @brief Currently only RGB565 (16bit) and RGB888 (24bit) are supported.
         */
        PixelFormat pixelFormat = PixelFormat::Unknown;

        /**
         * @brief The width of the display in pixels
         */
        int width = 0;

        /**
         * @brief The height of the display in pixels
         */
        int height = 0;

        /**
         * @brief The amount to scale pixels
         */
        int pixelScale = 1;

        /**
         * @brief Pointer to the framebuffer
         *
         * The framebuffer must be the size of the entire display, and the type must match the pixelFormat property.
         * If pixelFormat is RGB565, the framebuffer must be an array of uint16_t[width * height]
         * If pixelFormat is RGB888, the framebuffer must be an array of uint8_t[width * height * 3]
         *
         * If there is no framebuffer, implement drawBegin, drawEnd, and either drawPixel565 or drawPixel888.
         * If a framebuffer is provided these functions do not need to be implemented.
         */
        void* framebuffer = nullptr;

        /**
         * @brief The size of the transfer buffer, in display pixels. Not used if a framebuffer is supplied.
         *
         * The stage renders as many lines as fit in this buffer, then sends them to the display with
         * one call to drawPixels565 or drawPixels888. A larger buffer means fewer, larger transfers.
         * Memory used is 2 bytes per pixel for RGB565 and 3 bytes per pixel for RGB888. The buffer is
         * never smaller than one line (width * pixelScale pixels). Set this before the display is
         * passed to App.
         */
        int bufferPixels = 4096;

        /**
         * @brief Use two transfer buffers in turn. Not used if a framebuffer is supplied.
         *
         * With one buffer (the default), the pixels given to drawPixels565 or drawPixels888 are
         * overwritten as soon as that call returns, so the call must wait until they are sent.
         *
         * With two buffers, the pixels given to one call stay unchanged until the next call to
         * drawPixels565 or drawPixels888 returns. An adapter can then start a transfer that
         * continues after the call returns (for example with DMA), and the stage renders the next
         * lines into the other buffer during the transfer. The adapter must make sure that the
         * transfer of one call has ended before its next call returns, and before drawEnd returns.
         *
         * This uses twice the memory of bufferPixels. An adapter that supports it sets this in
         * its constructor. Set it before the display is passed to App.
         */
        bool doubleBuffer = false;

        /**
         * @brief For RGB565: store each pixel with its high byte first in memory.
         *
         * A uint16_t is normally stored in the processor's byte order, which on most
         * microcontrollers is the low byte first. Most displays expect the high byte first, so the
         * adapter or the display library must exchange the bytes of every pixel when it sends them.
         * With this set, the pixels given to drawPixels565 (or written to the framebuffer) already
         * have the high byte first on such a processor, and can be sent as they are. Set it before
         * the display is passed to App.
         */
        bool swapBytes = false;

        /**
         * @brief Called when drawing to an area of the display starts. Can be called more than once per frame
         *
         * @param area The area of the display that will be updated
         */
        virtual void drawBegin(ClipRect* area) {}

        /**
         * @brief Draw a pixel to the display. Should be implemented if framebuffer is not provided and color mode is RGB565.
         *
         * @param color The color to draw
         */
        virtual void draw565(uint16_t color) {}

        /**
         * @brief Draw a pixel to the display. Should be implemented if framebuffer is not provided and color mode is RGB888.
         *
         * @param color The color to draw
         */
        virtual void draw888(uint32_t color) {}

        /**
         * @brief Draw a run of pixels to the display, in RGB565.
         *
         * Override this if the display driver can send a block of pixels in one call
         * (this is much faster than one call per pixel). The default calls draw565
         * for each pixel.
         *
         * Each call holds one or more whole rows of the area given to drawBegin, in
         * order from the top.
         *
         * @param data  The pixels. Only valid during the call, unless doubleBuffer is set
         * @param count The number of pixels
         */
        virtual void drawPixels565(const uint16_t* data, int count) {
            while (count--) draw565(*data++);
        }

        /**
         * @brief Draw a run of pixels to the display, in RGB888.
         *
         * Override this if the display driver can send a block of pixels in one call.
         * The default calls draw888 for each pixel.
         *
         * @param data  The pixels, 3 bytes each in the order red, green, blue. Only valid during the call, unless doubleBuffer is set
         * @param count The number of pixels
         */
        virtual void drawPixels888(const uint8_t* data, int count) {
            while (count--) {
                draw888(to8888(data[0], data[1], data[2]));
                data += 3;
            }
        }

        /**
         * @brief Called at the end of a frame when drawing to the display
         */
        virtual void drawEnd() {}

    protected:
        friend class App;
        friend class Stage;

        /**
         * @brief The drawable size in scaled pixels
         */
        ClipRect _rect;

        /**
         * @brief Called automatically once to initialize the display when mounted
         */
        void _mount();

        /**
         * @brief Has a user-provided framebuffer
         */
        bool _hasFramebuffer = false;

        /**
         * @brief The transfer buffer that is being filled (if there is no framebuffer)
         */
        void* _buffer = nullptr;

        /**
         * @brief The allocated transfer buffers. The second is null unless doubleBuffer is set
         */
        void* _buffers[2] = { nullptr, nullptr };

        /**
         * @brief The number of display pixels that fit in the transfer buffer
         */
        int _bufferCapacity = 0;

        /**
         * @brief Left edge of the area being drawn, in display pixels
         */
        int _x = 0;

        /**
         * @brief Width of the area being drawn, in display pixels
         */
        int _w = 0;

        /**
         * @brief The number of stage lines that fit in the transfer buffer for the area being drawn
         */
        int _bandLines = 1;

        /**
         * @brief The number of stage lines currently in the transfer buffer
         */
        int _bandCount = 0;

        /**
         * @brief Called when rendering to an area of the display is about to start
         *
         * @param area The area of the display to update, in stage pixels
         */
        void _drawBegin(ClipRect* area);

        /**
         * @brief Write one line of the area being drawn
         *
         * Lines must be written in order from the top of the area. The line is converted to
         * the pixel format of the display and scaled by pixelScale.
         *
         * @param y     The line, in stage pixels
         * @param line  The pixels of the line, from the left edge of the area. Alpha is ignored
         * @param count The number of pixels (the width of the area in stage pixels)
         */
        void _drawLine(int y, const color8888* line, int count);

        /**
         * @brief Called when rendering to an area of the display has ended
         */
        void _drawEnd();

        /**
         * @brief Send the lines in the transfer buffer to the display
         */
        void _flush();
    };

} // namespace craft

#pragma once

#include "Common.h"
#include "graphics/Color.h"
#include "utils/Math.h"

/**
 * 32-bit color 8888 (ARGB)
 **/
namespace craft {

    /**
     * RGB888 colors
     */
    namespace Color8888 {
        enum {
            Transparent = 0x00000000,
            Pink = 0xffffc0cb,
            LightPink = 0xffffb6c1,
            HotPink = 0xffff69b4,
            DeepPink = 0xffff1493,
            PaleVioletRed = 0xffdb7093,
            MediumVioletRed = 0xffc71585,
            LightSalmon = 0xffffa07a,
            Salmon = 0xfffa8072,
            DarkSalmon = 0xffe9967a,
            LightCoral = 0xfff08080,
            IndianRed = 0xffcd5c5c,
            Crimson = 0xffdc143c,
            Firebrick = 0xffb22222,
            DarkRed = 0xff8b0000,
            Red = 0xffff0000,
            OrangeRed = 0xffff4500,
            Tomato = 0xffff6347,
            Coral = 0xffff7f50,
            DarkOrange = 0xffff8c00,
            Orange = 0xffffa500,
            Yellow = 0xffffff00,
            LightYellow = 0xffffffe0,
            LemonChiffon = 0xfffffacd,
            LightGoldenrodYellow = 0xfffafad2,
            PapayaWhip = 0xffffefd5,
            Moccasin = 0xffffe4b5,
            PeachPuff = 0xffffdab9,
            PaleGoldenrod = 0xffeee8aa,
            Khaki = 0xfff0e68c,
            DarkKhaki = 0xffbdb76b,
            Gold = 0xffffd700,
            Cornsilk = 0xfffff8dc,
            BlanchedAlmond = 0xffffebcd,
            Bisque = 0xffffe4c4,
            NavajoWhite = 0xffffdead,
            Wheat = 0xfff5deb3,
            Burlywood = 0xffdeb887,
            Tan = 0xffd2b48c,
            RosyBrown = 0xffbc8f8f,
            SandyBrown = 0xfff4a460,
            Goldenrod = 0xffdaa520,
            DarkGoldenrod = 0xffb8860b,
            Peru = 0xffcd853f,
            Chocolate = 0xffd2691e,
            SaddleBrown = 0xff8b4513,
            Sienna = 0xffa0522d,
            Brown = 0xffa52a2a,
            Maroon = 0xff800000,
            DarkOliveGreen = 0xff556b2f,
            Olive = 0xff808000,
            OliveDrab = 0xff6b8e23,
            YellowGreen = 0xff9acd32,
            LimeGreen = 0xff32cd32,
            Lime = 0xff00ff00,
            LawnGreen = 0xff7cfc00,
            Chartreuse = 0xff7fff00,
            GreenYellow = 0xffadff2f,
            SpringGreen = 0xff00ff7f,
            MediumSpringGreen = 0xff00fa9a,
            LightGreen = 0xff90ee90,
            PaleGreen = 0xff98fb98,
            DarkSeaGreen = 0xff8fbc8f,
            MediumAquamarine = 0xff66cdaa,
            MediumSeaGreen = 0xff3cb371,
            SeaGreen = 0xff2e8b57,
            ForestGreen = 0xff228b22,
            Green = 0xff008000,
            DarkGreen = 0xff006400,
            Aqua = 0xff00ffff,
            Cyan = 0xff00ffff,
            LightCyan = 0xffe0ffff,
            PaleTurquoise = 0xffafeeee,
            Aquamarine = 0xff7fffd4,
            Turquoise = 0xff40e0d0,
            MediumTurquoise = 0xff48d1cc,
            DarkTurquoise = 0xff00ced1,
            LightSeaGreen = 0xff20b2aa,
            CadetBlue = 0xff5f9ea0,
            DarkCyan = 0xff008b8b,
            Teal = 0xff008080,
            LightSteelBlue = 0xffb0c4de,
            PowderBlue = 0xffb0e0e6,
            LightBlue = 0xffadd8e6,
            SkyBlue = 0xff87ceeb,
            LightSkyBlue = 0xff87cefa,
            DeepSkyBlue = 0xff00bfff,
            DodgerBlue = 0xff1e90ff,
            CornflowerBlue = 0xff6495ed,
            SteelBlue = 0xff4682b4,
            RoyalBlue = 0xff4169e1,
            Blue = 0xff0000ff,
            MediumBlue = 0xff0000cd,
            DarkBlue = 0xff00008b,
            Navy = 0xff000080,
            MidnightBlue = 0xff191970,
            Lavender = 0xffe6e6fa,
            Thistle = 0xffd8bfd8,
            Plum = 0xffdda0dd,
            Violet = 0xffee82ee,
            Orchid = 0xffda70d6,
            Fuchsia = 0xffff00ff,
            Magenta = 0xffff00ff,
            MediumOrchid = 0xffba55d3,
            MediumPurple = 0xff9370db,
            BlueViolet = 0xff8a2be2,
            DarkViolet = 0xff9400d3,
            DarkOrchid = 0xff9932cc,
            DarkMagenta = 0xff8b008b,
            Purple = 0xff800080,
            Indigo = 0xff4b0082,
            DarkSlateBlue = 0xff483d8b,
            SlateBlue = 0xff6a5acd,
            MediumSlateBlue = 0xff7b68ee,
            White = 0xffffffff,
            Snow = 0xfffffafa,
            Honeydew = 0xfff0fff0,
            MintCream = 0xfff5fffa,
            Azure = 0xfff0ffff,
            AliceBlue = 0xfff0f8ff,
            GhostWhite = 0xfff8f8ff,
            WhiteSmoke = 0xfff5f5f5,
            Seashell = 0xfffff5ee,
            Beige = 0xfff5f5dc,
            OldLace = 0xfffdf5e6,
            FloralWhite = 0xfffffaf0,
            Ivory = 0xfffffff0,
            AntiqueWhite = 0xfffaebd7,
            Linen = 0xfffaf0e6,
            LavenderBlush = 0xfffff0f5,
            MistyRose = 0xffffe4e1,
            Gainsboro = 0xffdcdcdc,
            LightGray = 0xffd3d3d3,
            Silver = 0xffc0c0c0,
            DarkGray = 0xffa9a9a9,
            Gray = 0xff808080,
            DimGray = 0xff696969,
            LightSlateGray = 0xff778899,
            SlateGray = 0xff708090,
            DarkSlateGray = 0xff2f4f4f,
            Black = 0xff000000
        }; // enum
    }; // namespace

    /**
     * @brief Extract the alpha value from a 32bit color8888 (ARGB) value
     *
     * @param c The color
     * @return uint8_t The 8-bit alpha (0-255)
     */
    inline uint8_t alpha(color8888 c) {
        return c >> 24;
    }

    /**
     * @brief Extract the red channel value from a 32bit color8888 (ARGB) value
     *
     * @param c The color
     * @return uint8_t The 8-bit red value (0-255)
     */
    inline uint8_t red(color8888 c) {
        return (c >> 16) & 0xff;
    }

    /**
     * @brief Extract the green channel value from a 32bit color8888 (ARGB) value
     *
     * @param c The color
     * @return uint8_t The 8-bit green value (0-255)
     */
    inline uint8_t green(color8888 c) {
        return (c >> 8) & 0xff;
    }

    /**
     * @brief Extract the blue channel value from a 32bit color8888 (ARGB) value
     *
     * @param c The color
     * @return uint8_t The 8-bit blue value (0-255)
     */
    inline uint8_t blue(color8888 c) {
        return c & 0xff;
    }

    /**
     * Convert individual RGB values and alpha to RGB8888 32bit format
     * @param	r		Red component
     * @param	g		Green component
     * @param	b		Blue component
     * @param	a		Alpha 0.0 - 1.0
     * @return		The RGB888 color
     **/
    inline color8888 to8888(
        uint8_t r,
        uint8_t g,
        uint8_t b,
        float_t a
    ) {
        return (alpha8bit(a) << 24) | (r << 16) | (g << 8) | b;
    }

    /**
     * Convert individual RGB values to RGB8888 32bit format
     * @param	r		Red component
     * @param	g		Green component
     * @param	b		Blue component
     * @return		The RGB888 color
     **/
    inline color8888 to8888(
        uint8_t r,
        uint8_t g,
        uint8_t b
    ) {
        return (r << 16) | (g << 8) | b;
    }

    /**
     * Converts RGB565 format to RGB8888 32bit format
     * @param	c		The RGB565 color to convert
     * @return		The RGB888 color
     **/
    inline color8888 to8888(uint16_t c) {
        return ((c & 0b1111100000000000) << 8) | ((c & 0b11100000000) << 3)
            | ((c & 0b11111100000) << 5) | ((c & 0b11000000000) >> 1)
            | ((c & 0b11111) << 3) | ((c & 0b11100) >> 2);
    }

    /**
     * Converts grayscale (8-bit) to RGB8888 32bit format
     * @param  c 	The grayscale value (0-255)
     * @return		The RGB888 color
     */
    inline color8888 to8888(uint8_t c) {
        return (c << 16) | (c << 8) | c;
    }

    /**
     * Converts mono (1-bit) to RGB8888 32bit format
     * @param  c 	The mono value (0-1)
     * @param  lo 	The color to return when the mono value is 0
     * @param  hi 	The color to return when the mono value is 1
     * @return		The RGB888 color
     */
    inline color8888 monoTo8888(uint8_t c, color8888 lo = Color8888::Black, color8888 hi = Color8888::White) {
        return (c & 0b1) ? hi : lo;
    }

    /**
     * Convert HSV to an RGB color value
     * @param  h 	Hue component (0.0 - 360.0)
     * @param  s  	Saturation component (0.0 - 1.0)
     * @param  v 	Value component (0.0 - 1.0)
     * @return color8888 The resulting color
     */
    inline color8888 to8888(float_t h, float_t s, float_t v) {
        int i;
        float f, p, q, t;
        float r, g, b;
        v = alphaClamp(v);
        s = alphaClamp(s);
        h = fmod(h, 360.0f);
        if (h < 0) h = 360.0f + h;
        if (s == 0) {
            // achromatic (grey)
            r = g = b = v;
            return ((uint8_t)(r * 255.0f) << 16) | ((uint8_t)(g * 255.0f) << 8) | (uint8_t)(b * 255.0f);
        }
        h /= 60;			// sector 0 to 5
        i = floor(h);
        f = h - i;			// factorial part of h
        p = v * (1.0f - s);
        q = v * (1.0f - s * f);
        t = v * (1.0f - s * (1.0f - f));
        switch (i) {
            case 0:
                r = v;
                g = t;
                b = p;
                break;
            case 1:
                r = q;
                g = v;
                b = p;
                break;
            case 2:
                r = p;
                g = v;
                b = t;
                break;
            case 3:
                r = p;
                g = q;
                b = v;
                break;
            case 4:
                r = t;
                g = p;
                b = v;
                break;
            default:		// case 5:
                r = v;
                g = p;
                b = q;
                break;
        }

        return ((uint8_t)(r * 255.0f) << 16) | ((uint8_t)(g * 255.0f) << 8) | (uint8_t)(b * 255.0f);
    }

    /**
     * @brief Convert an 8888 color value to HSV
     *
     * @param c The color
     * @param h (out) Hue
     * @param s (out) Saturation
     * @param v (out) Value
     */
    inline void toHSV(color8888 c, float_t& h, float_t& s, float_t& v) {
        float_t cmin, cmax, delta;
        float_t r = red(c) / 255.0f;
        float_t g = green(c) / 255.0f;
        float_t b = blue(c) / 255.0f;
        cmin = min(min(r, g), b);
        cmax = max(max(r, g), b);
        v = cmax;
        delta = cmax - cmin;
        if (cmax != 0) s = delta / cmax;
        else {
            // r = g = b = 0		// s = 0, v is undefined
            v = 0;
            s = 0;
            h = 0;
            return;
        }
        if (r == cmax)
            h = delta == 0 ? 0 : (g - b) / delta;		// between yellow & magenta
        else if (g == cmax)
            h = delta == 0 ? 0 : 2 + (b - r) / delta;	// between cyan & yellow
        else
            h = delta == 0 ? 0 : 4 + (r - g) / delta;	// between magenta & cyan
        h *= 60;						// degrees
        if (h < 0) h += 360;
    }

    /**
     * Calculate the pre-multiplied value of a 32-bit RGB color to the two
     * split components required for 888 fast blending.
     * @param c  	RGB888 color
     * @param rb  	(out) RB split component
     * @param g  	(out) G split component
     */
    inline void prepare888(color888 c, uint32_t& rb, uint32_t& g) {
        rb = c & 0xff00ff;
        g = c & 0x00ff00;
    }

    /**
     * Calculate the pre-multiplied value of RGB color components to the two
     * split components required for 888 fast blending.
     * @param r  		Red color component
     * @param g  		Green color component
     * @param b  		Blue color component
     * @param orb  	(out) RB split component
     * @param og  	(out) G split component
     */
    inline void prepareRGB(uint8_t r, uint8_t g, uint8_t b, uint32_t& orb, uint32_t& og) {
        orb = (r << 16) | b;
        og = g << 8;
    }

    /**
     * Blend two RGB888 pixels
     * @param  preparedRB 	Pre-prepared RB split color components (@see colorPrepare888)
     * @param  preparedG 	Pre-prepared G split color components (@see colorPrepare888)
     * @param	bg			Color to draw over in RGB 8-bit (24 bit)
     * @param	alpha		Alpha 0-255: the amount of the prepared color in the result (@see alpha8bit if using 0.0 - 1.0)
     * @return       Blended color
     */
    inline color888 blendPrepared888(uint32_t preparedRB, uint32_t preparedG, color888 bg, uint8_t alpha) {
        // Scale alpha to 0 - 256 so that the divide is a shift
        uint32_t a = alpha + (alpha >> 7);
        uint32_t ia = 256 - a;
        uint32_t rb = ((preparedRB * a + (bg & 0xff00ff) * ia) >> 8) & 0xff00ff;
        uint32_t g = ((preparedG * a + (bg & 0x00ff00) * ia) >> 8) & 0x00ff00;
        return rb | g;
    }

    /**
     * Multiply the alpha of an ARGB pixel by an 8-bit alpha
     * @param	c		Color in ARGB 32-bit
     * @param	alpha	Alpha 0-255 (@see alpha8bit if using 0.0 - 1.0)
     * @return       The color with its alpha multiplied
     */
    inline color8888 multiplyAlpha(color8888 c, uint8_t alpha) {
        return ((uint32_t)alphaMultiply(c >> 24, alpha) << 24) | (c & 0xffffff);
    }

    /**
     * @brief Convert a color with straight alpha to a color with premultiplied alpha
     *
     * @param c The color, with red, green and blue not multiplied by the alpha
     * @return The color with red, green and blue multiplied by the alpha
     */
    inline color8888 premultiply8888(color8888 c) {
        uint32_t a = c >> 24;
        if (a == 255) return c;
        // (a + 1) / 256 in place of a / 255: exact for an alpha of 0 and of 255
        uint32_t m = a + 1;
        uint32_t rb = (((c & 0xff00ff) * m) >> 8) & 0xff00ff;
        uint32_t g = (((c & 0x00ff00) * m) >> 8) & 0x00ff00;
        return (a << 24) | rb | g;
    }

    /**
     * @brief Convert a color with premultiplied alpha to a color with straight alpha
     *
     * @param c The color, with red, green and blue multiplied by the alpha
     * @return The color with red, green and blue not multiplied by the alpha. 0 if the alpha is 0
     */
    inline color8888 unpremultiply8888(color8888 c) {
        uint32_t a = c >> 24;
        if (a == 255) return c;
        if (a == 0) return 0;
        // One division for the three channels
        uint32_t inverse = (255 << 16) / a;
        uint32_t r = (((c >> 16) & 255) * inverse + 32768) >> 16;
        uint32_t g = (((c >> 8) & 255) * inverse + 32768) >> 16;
        uint32_t b = ((c & 255) * inverse + 32768) >> 16;
        if (r > 255) r = 255;
        if (g > 255) g = 255;
        if (b > 255) b = 255;
        return (a << 24) | (r << 16) | (g << 8) | b;
    }

    /**
     * @brief Mix two colors, alpha included, by a fraction of 256
     *
     * Each of the four channels is mixed on its own, so to mix colors that are
     * partly transparent give colors with premultiplied alpha.
     *
     * @param a The color at a fraction of 0
     * @param b The other color
     * @param f The fraction of b, 0 to 256 (256 = all b)
     * @return The mixed color
     */
    inline color8888 mix8888(color8888 a, color8888 b, uint32_t f) {
        // Two channels in one multiplication. a * (256 - f) + b * f is calculated as
        // a * 256 + (b - a) * f. The difference can be negative in either channel;
        // the sum is the same in unsigned arithmetic, and each channel of the sum
        // fits in its 16 bits
        uint32_t arb = a & 0xff00ff;
        uint32_t aag = (a >> 8) & 0xff00ff;
        uint32_t rb = (((arb << 8) + ((b & 0xff00ff) - arb) * f) >> 8) & 0xff00ff;
        uint32_t ag = ((aag << 8) + (((b >> 8) & 0xff00ff) - aag) * f) & 0xff00ff00;
        return ag | rb;
    }

    /**
     * @brief Mix the 4 pixels around a position in 256 steps (Sampling::bilinearFine)
     *
     * The colors have straight alpha. They are mixed with premultiplied alpha, so
     * that the color of a transparent pixel does not change the result.
     *
     * @param c00 The top left pixel
     * @param c01 The top right pixel
     * @param c10 The bottom left pixel
     * @param c11 The bottom right pixel
     * @param fx  The position between left (0) and right (256), 0 to 255
     * @param fy  The position between top (0) and bottom (256), 0 to 255
     * @return The mixed color, with straight alpha
     */
    inline color8888 bilinearFine8888(color8888 c00, color8888 c01, color8888 c10, color8888 c11, uint32_t fx, uint32_t fy) {
        if ((c00 & c01 & c10 & c11) >> 24 == 255) {
            // All opaque: the alpha stays 255 and no channel needs the alpha
            return mix8888(mix8888(c00, c01, fx), mix8888(c10, c11, fx), fy);
        }
        if ((c00 | c01 | c10 | c11) >> 24 == 0) return 0;
        color8888 top = mix8888(premultiply8888(c00), premultiply8888(c01), fx);
        color8888 bottom = mix8888(premultiply8888(c10), premultiply8888(c11), fx);
        return unpremultiply8888(mix8888(top, bottom, fy));
    }

    /**
     * The number of bits of a position between two pixels that bilinear
     * sampling uses (Sampling::bilinear): 2 bits are 4 steps from one pixel
     * to the next.
     */
    const uint32_t BILINEAR_BITS = 2;

    /**
     * @brief Mix two colors, alpha included, in steps of a quarter
     *
     * Each of the four channels is mixed on its own, so to mix colors that are
     * partly transparent give colors with premultiplied alpha.
     *
     * @param a The color at a fraction of 0
     * @param b The other color
     * @param f The fraction of b in quarters, 0 to 3
     * @return The mixed color
     */
    inline color8888 mixQuarters8888(color8888 a, color8888 b, uint32_t f) {
        uint32_t arb = a & 0xff00ff, aag = (a >> 8) & 0xff00ff;
        uint32_t rb = (((arb << BILINEAR_BITS) + ((b & 0xff00ff) - arb) * f) >> BILINEAR_BITS) & 0xff00ff;
        uint32_t ag = (((aag << BILINEAR_BITS) + (((b >> 8) & 0xff00ff) - aag) * f) >> BILINEAR_BITS) & 0xff00ff;
        return (ag << 8) | rb;
    }

    /**
     * @brief Mix 4 colors, alpha included, in steps of a quarter in each direction
     *
     * A channel that is mixed twice in quarters still fits in 16 bits, so the
     * result of the first mix is not divided before the second mix. Each of the
     * four channels is mixed on its own, as in mixQuarters8888.
     *
     * @param c00 The top left color
     * @param c01 The top right color
     * @param c10 The bottom left color
     * @param c11 The bottom right color
     * @param fx  The fraction between left and right in quarters, 0 to 3
     * @param fy  The fraction between top and bottom in quarters, 0 to 3
     * @return The mixed color
     */
    inline color8888 mixQuarters8888(color8888 c00, color8888 c01, color8888 c10, color8888 c11, uint32_t fx, uint32_t fy) {
        const uint32_t bits = BILINEAR_BITS;
        uint32_t a = c00 & 0xff00ff, b = c10 & 0xff00ff;
        uint32_t top = (a << bits) + ((c01 & 0xff00ff) - a) * fx;
        uint32_t bottom = (b << bits) + ((c11 & 0xff00ff) - b) * fx;
        uint32_t rb = (((top << bits) + (bottom - top) * fy) >> (bits * 2)) & 0xff00ff;
        a = (c00 >> 8) & 0xff00ff;
        b = (c10 >> 8) & 0xff00ff;
        top = (a << bits) + (((c01 >> 8) & 0xff00ff) - a) * fx;
        bottom = (b << bits) + (((c11 >> 8) & 0xff00ff) - b) * fx;
        uint32_t ag = (((top << bits) + (bottom - top) * fy) >> (bits * 2)) & 0xff00ff;
        return (ag << 8) | rb;
    }

    /**
     * @brief Mix the 4 pixels around a position in steps of a quarter (Sampling::bilinear)
     *
     * As bilinearFine8888, with fractions of 2 bits.
     *
     * @param c00 The top left pixel
     * @param c01 The top right pixel
     * @param c10 The bottom left pixel
     * @param c11 The bottom right pixel
     * @param fx  The position between left and right in quarters, 0 to 3
     * @param fy  The position between top and bottom in quarters, 0 to 3
     * @return The mixed color, with straight alpha
     */
    inline color8888 bilinear8888(color8888 c00, color8888 c01, color8888 c10, color8888 c11, uint32_t fx, uint32_t fy) {
        if ((c00 & c01 & c10 & c11) >> 24 == 255) return mixQuarters8888(c00, c01, c10, c11, fx, fy);
        if ((c00 | c01 | c10 | c11) >> 24 == 0) return 0;
        return unpremultiply8888(mixQuarters8888(premultiply8888(c00), premultiply8888(c01), premultiply8888(c10), premultiply8888(c11), fx, fy));
    }

    /**
     * @brief Mix 2 pixels in steps of a quarter (Sampling::bilinear at a position that is on a row or a column of pixels)
     *
     * @param a The pixel at a fraction of 0
     * @param b The other pixel
     * @param f The fraction of b in quarters, 0 to 3
     * @return The mixed color, with straight alpha
     */
    inline color8888 bilinear8888(color8888 a, color8888 b, uint32_t f) {
        if ((a & b) >> 24 == 255) return mixQuarters8888(a, b, f);
        if ((a | b) >> 24 == 0) return 0;
        return unpremultiply8888(mixQuarters8888(premultiply8888(a), premultiply8888(b), f));
    }

    /**
     * Draw an ARGB pixel over an opaque pixel. The alpha of the ARGB pixel is the
     * amount of it in the result. Uses integers only.
     * @param	fg		Color to draw in ARGB 32-bit
     * @param	bg		Color to draw over. Its alpha byte is not used (the pixel is taken as opaque)
     * @return       Blended color. Its alpha byte has no meaning
     */
    inline color888 blendOver888(color8888 fg, color888 bg) {
        uint32_t a = fg >> 24;
        if (a == 255) return fg;
        if (a == 0) return bg;
        // Scale alpha to 0 - 256 so that the divide is a shift
        a += a >> 7;
        uint32_t ia = 256 - a;
        uint32_t rb = (((fg & 0xff00ff) * a + (bg & 0xff00ff) * ia) >> 8) & 0xff00ff;
        uint32_t g = (((fg & 0x00ff00) * a + (bg & 0x00ff00) * ia) >> 8) & 0x00ff00;
        return rb | g;
    }

    /**
     * Draw an ARGB pixel over an ARGB pixel that can be transparent. Uses integers only.
     * Over a pixel with alpha 0 the result is fg. Otherwise the colors are mixed by the
     * alpha of fg, and the alpha of the result is the part covered by either pixel.
     * @param	fg		Color to draw in ARGB 32-bit
     * @param	bg		Color to draw over in ARGB 32-bit
     * @return       Blended color in ARGB 32-bit
     */
    inline color8888 blendOver8888(color8888 fg, color8888 bg) {
        uint32_t a = fg >> 24;
        if (a == 255) return fg;
        if (a == 0) return bg;
        uint32_t ba = bg >> 24;
        if (ba == 0) return fg;
        // Scale alpha to 0 - 256 so that the divide is a shift
        uint32_t a256 = a + (a >> 7);
        uint32_t ia = 256 - a256;
        uint32_t rb = (((fg & 0xff00ff) * a256 + (bg & 0xff00ff) * ia) >> 8) & 0xff00ff;
        uint32_t g = (((fg & 0x00ff00) * a256 + (bg & 0x00ff00) * ia) >> 8) & 0x00ff00;
        // The result is opaque where the pixel under it is opaque
        uint32_t outAlpha = (ba == 255) ? 255 : alphaUnion(a, ba);
        return (outAlpha << 24) | rb | g;
    }

    /**
     * Draw a run of ARGB pixels over a run of opaque pixels (@see blendOver888)
     * @param	dst		(in/out) The pixels to draw over
     * @param	src		The ARGB pixels to draw
     * @param	count	The number of pixels
     */
    inline void blendSpanOver888(color888* dst, const color8888* src, int32_t count) {
        while (count--) {
            color8888 s = *src++;
            uint32_t a = s >> 24;
            if (a == 255) *dst = s;
            else if (a) *dst = blendOver888(s, *dst);
            dst++;
        }
    }

    /**
     * Draw a run of ARGB pixels over a run of ARGB pixels that can be transparent
     * (@see blendOver8888)
     * @param	dst		(in/out) The pixels to draw over
     * @param	src		The ARGB pixels to draw
     * @param	count	The number of pixels
     */
    inline void blendSpanOver8888(color8888* dst, const color8888* src, int32_t count) {
        while (count--) {
            color8888 s = *src++;
            uint32_t a = s >> 24;
            if (a == 255) *dst = s;
            else if (a) *dst = blendOver8888(s, *dst);
            dst++;
        }
    }

    /**
     * Draw an RGB pixel over another RGB pixel with an alpha
     * @param	fg		Color to draw in RGB 8-bit (24 bit). Its top byte is not used
     * @param	bg		Color to draw over in RGB 8-bit (24 bit). Its top byte is not used
     * @param	alpha	Alpha 0.0 - 1.0: the amount of fg in the result. The result is bg at 0.0 and fg at 1.0
     * @return       Blended color. Its top byte is 0
     */
    inline color888 blend888(color888 fg, color888 bg, alpha_t alpha) {
        return blendOver888(((uint32_t)alpha8bit(alpha) << 24) | (fg & 0xffffff), bg) & 0xffffff;
    }

    /**
     * Draw an ARGB pixel over another ARGB pixel with an alpha. The alpha of fg is
     * multiplied by alpha, and the result is then the same as blendOver8888.
     * @param	fg		Color to draw in ARGB 32-bit
     * @param	bg		Color to draw over in ARGB 32-bit
     * @param	alpha	Alpha 0.0 - 1.0, which the alpha of fg is multiplied by. The result is bg at 0.0
     * @return       Blended color in ARGB 32-bit
     */
    inline color8888 blend8888(color8888 fg, color8888 bg, alpha_t alpha) {
        return blendOver8888(multiplyAlpha(fg, alpha8bit(alpha)), bg);
    }

    /**
     * Interpolate between two RGB colors, channel by channel
     * @param	a		First color in RGB 8-bit (24 bit)
     * @param	b		Second color in RGB 8-bit (24 bit)
     * @param	t		Position 0.0 - 1.0. The result is a at 0.0 and b at 1.0
     * @return       The color between the two. Its top byte is 0
     */
    inline color888 lerp888(color888 a, color888 b, float_t t) {
        float_t u = 1 - t;
        uint32_t r = (uint32_t)(((a >> 16) & 0xff) * u + ((b >> 16) & 0xff) * t + 0.5);
        uint32_t g = (uint32_t)(((a >> 8) & 0xff) * u + ((b >> 8) & 0xff) * t + 0.5);
        uint32_t bl = (uint32_t)((a & 0xff) * u + (b & 0xff) * t + 0.5);
        return (r << 16) | (g << 8) | bl;
    }

    /**
     * Interpolate between two ARGB colors, channel by channel. The alpha is interpolated
     * as the colors are, and the colors are not multiplied by their alpha
     * @param	a		First color in ARGB 32-bit
     * @param	b		Second color in ARGB 32-bit
     * @param	t		Position 0.0 - 1.0. The result is a at 0.0 and b at 1.0
     * @return       The color between the two in ARGB 32-bit
     */
    inline color8888 lerp8888(color8888 a, color8888 b, float_t t) {
        float_t u = 1 - t;
        uint32_t al = (uint32_t)((a >> 24) * u + (b >> 24) * t + 0.5);
        return (al << 24) | lerp888(a & 0xffffff, b & 0xffffff, t);
    }

    /**
     * Tint a color with another color, with integers only. The alpha of the original
     * color is preserved.
     * @param	c		The color to tint in ARGB 32-bit
     * @param	t		The color to tint with. Its top byte is not used
     * @param	amount	The amount to tint, 0-255. The color is c at 0 and t at 255
     * @return       The tinted color in ARGB 32-bit
     */
    inline color8888 tintA8(color8888 c, color888 t, uint8_t amount) {
        return (c & 0xff000000) | (blendOver888(((uint32_t)amount << 24) | (t & 0xffffff), c) & 0xffffff);
    }

    /**
     * Replace the color of a pixel and keep its alpha. Drawing every pixel of an image
     * this way gives the shape of the image in one color.
     * @param	c		The pixel in ARGB 32-bit
     * @param	s		The color to give it. Its top byte is not used
     * @return       The color s with the alpha of c
     */
    inline color8888 stamp(color8888 c, color888 s) {
        return (c & 0xff000000) | (s & 0xffffff);
    }

    /**
     * @brief Tint a color with another color
     * The alpha of the orginal color is preserved
     * @param c The color to tint
     * @param t The color to tint with
     * @param amount The amount to tint (0.0 - 1.0)
     * @return color8888 The resulting color
     */
    inline color8888 tint(color8888 c, color8888 t, float_t amount) {
        amount = alphaClamp(amount);
        uint8_t R = floor(Math::lerp(red(c), red(t), amount));
        uint8_t G = floor(Math::lerp(green(c), green(t), amount));
        uint8_t B = floor(Math::lerp(blue(c), blue(t), amount));
        return to8888(R, G, B, c >> 24);
    }

    /**
     * @brief Darken a colour
     * The alpha of the orginal color is preserved
     * @param c The color to darken
     * @param amount The amount to darken (0.0 - 1.0)
     * @return color8888 The resulting color
     */
    inline color8888 darken(color8888 c, float_t amount) {
        amount = 1.0 - alphaClamp(amount);
        uint8_t R = floor(red(c) * amount);
        uint8_t G = floor(green(c) * amount);
        uint8_t B = floor(blue(c) * amount);
        return to8888(R, G, B, c >> 24);
    }

    /**
     * @brief Lighten a colour
     * The alpha of the orginal color is preserved
     * @param c The color to lighten
     * @param amount The amount to lighten (0.0 - 1.0)
     * @return color8888 The resulting color
     */
    inline color8888 lighten(color8888 c, float_t amount) {
        amount = alphaClamp(amount);
        uint8_t R = floor(Math::lerp(red(c), 255, amount));
        uint8_t G = floor(Math::lerp(green(c), 255, amount));
        uint8_t B = floor(Math::lerp(blue(c), 255, amount));
        return to8888(R, G, B, c >> 24);
    }

} // namespace craft

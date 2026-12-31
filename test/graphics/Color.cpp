#include "catch.hpp"
#include "graphics/Color.h"
#include "graphics/Color565.h"
#include "graphics/Color8888.h"

using namespace craft;

TEST_CASE("Alpha conversion and arithmetic") {
    SECTION("0.0 - 1.0 to 0 - 255 is rounded and clamped") {
        CHECK(alpha8bit(0) == 0);
        CHECK(alpha8bit(1) == 255);
        CHECK(alpha8bit(-1) == 0);
        CHECK(alpha8bit(2) == 255);
        CHECK(alpha8bit(0.5) == 128);
        CHECK(alpha8bit(0.999) == 255);
        CHECK(alpha8bit(0.001) == 0);
    }
    SECTION("Every 8-bit value survives the conversion to a float and back") {
        bool same = true;
        for (int a = 0; a < 256; a++) same = same && (alpha8bit(alphaFloat(a)) == a);
        CHECK(same);
        CHECK(alphaFloat(0) == 0);
        CHECK(alphaFloat(255) == Approx(1.0));
    }
    SECTION("Multiply") {
        bool identity = true;
        for (int a = 0; a < 256; a++) {
            identity = identity && (alphaMultiply(a, 255) == a) && (alphaMultiply(a, 0) == 0) && (alphaMultiply(0, a) == 0);
        }
        CHECK(identity);
        CHECK(alphaMultiply(128, 128) == 64);
        CHECK(multiplyAlpha(0x80123456, 128) == 0x40123456);
        CHECK(multiplyAlpha(0xff123456, 255) == 0xff123456);
        CHECK(multiplyAlpha(0xff123456, 0) == 0x00123456);
    }
    SECTION("Union") {
        bool correct = true;
        for (int a = 0; a < 256; a++) {
            correct = correct && (alphaUnion(a, 0) == a) && (alphaUnion(0, a) == a)
                && (alphaUnion(a, 255) == 255) && (alphaUnion(255, a) == 255);
        }
        CHECK(correct);
        // 0.5 + 0.5 - 0.25
        CHECK(alphaUnion(128, 128) == 192);
    }
}

TEST_CASE("ARGB pixel over an opaque pixel") {
    CHECK(blendOver888(0xff112233, 0x445566) == 0xff112233);
    CHECK(blendOver888(0x00112233, 0x445566) == 0x445566);
    // Half of each. The alpha of 128 is used as 129 of 256
    CHECK(blendOver888(0x80ffffff, 0x000000) == 0x808080);
    CHECK(blendOver888(0x80000000, 0xffffff) == 0x7e7e7e);
    // The alpha of the pixel under it is not used
    CHECK(blendOver888(0x80ffffff, 0xff000000) == 0x808080);
    // The same color stays within one step of itself at every alpha
    bool close = true;
    for (uint32_t a = 0; a < 256; a++) {
        uint32_t c = blendOver888((a << 24) | 0xc86432, 0xc86432) & 0xffffff;
        close = close && ((c == 0xc86432) || (c == 0xc76331));
    }
    CHECK(close);

    SECTION("Run of pixels") {
        color888 dst[] = { 0x445566, 0x445566, 0x000000, 0x445566 };
        const color8888 src[] = { 0xff112233, 0x00112233, 0x80ffffff, 0xffffffff };
        blendSpanOver888(dst, src, 3);
        CHECK(dst[0] == 0xff112233);
        CHECK(dst[1] == 0x445566);
        CHECK(dst[2] == 0x808080);
        CHECK(dst[3] == 0x445566);
    }
}

TEST_CASE("ARGB pixel over an ARGB pixel") {
    CHECK(blendOver8888(0xff112233, 0x80445566) == 0xff112233);
    CHECK(blendOver8888(0x00112233, 0x80445566) == 0x80445566);
    // Over a transparent pixel, the color under it has no effect
    CHECK(blendOver8888(0x80112233, 0x00ffffff) == 0x80112233);
    // Over an opaque pixel the result is opaque, with the colors of blendOver888
    CHECK(blendOver8888(0x80ffffff, 0xff000000) == 0xff808080);
    // Half over half covers three quarters
    CHECK((blendOver8888(0x80ffffff, 0x80ffffff) >> 24) == 0xc0);

    SECTION("Run of pixels") {
        color8888 dst[] = { 0x80445566, 0x80445566, 0x00ffffff, 0xff000000, 0x12345678 };
        const color8888 src[] = { 0xff112233, 0x00112233, 0x80112233, 0x80ffffff, 0xffffffff };
        blendSpanOver8888(dst, src, 4);
        CHECK(dst[0] == 0xff112233);
        CHECK(dst[1] == 0x80445566);
        CHECK(dst[2] == 0x80112233);
        CHECK(dst[3] == 0xff808080);
        CHECK(dst[4] == 0x12345678);
    }
}

TEST_CASE("Blend with a separate alpha") {
    SECTION("RGB") {
        CHECK(blend888(0x112233, 0x445566, 1) == 0x112233);
        CHECK(blend888(0x112233, 0x445566, 0) == 0x445566);
        CHECK(blend888(0xffffff, 0x000000, 0.5) == 0x808080);
        // The top byte of the colors is not used and the top byte of the result is 0
        CHECK(blend888(0x00112233, 0xff445566, 1) == 0x112233);
        CHECK(blend888(0xff112233, 0xff445566, 0) == 0x445566);
    }
    SECTION("RGB565") {
        // Full alpha gives the color to draw and no alpha gives the color under it,
        // whichever of the two is larger in each channel
        const color565 colors[] = { 0x0000, 0xffff, 0xf800, 0x07e0, 0x001f, 0x1234, 0xedcb, 0x8410 };
        bool ends = true;
        for (color565 fg : colors) {
            for (color565 bg : colors) {
                ends = ends && (blend565a5(fg, bg, 31) == fg) && (blend565a5(fg, bg, 0) == bg)
                    && (blend565a8(fg, bg, 255) == fg) && (blend565a8(fg, bg, 0) == bg)
                    && (blendPrepared5565(prepare565(fg), bg, 31) == fg) && (blendPrepared5565(prepare565(fg), bg, 0) == bg);
            }
        }
        CHECK(ends);
        // Half: an alpha of 16 is used as 17 of 32, so red and blue are 16 of 31 and green is 33 of 63
        CHECK(blend565a5(0xffff, 0x0000, 16) == 0x8430);
        CHECK(blend565a8(0xffff, 0x0000, 128) == 0x8430);
        CHECK(blendPrepared5565(prepare565((color565)0xffff), 0x0000, 16) == 0x8430);
    }
    SECTION("RGB with a prepared color") {
        uint32_t rb, g;
        prepare888(0x112233, rb, g);
        CHECK(blendPrepared888(rb, g, 0x445566, 255) == 0x112233);
        CHECK(blendPrepared888(rb, g, 0x445566, 0) == 0x445566);
        prepare888(0xffffff, rb, g);
        CHECK(blendPrepared888(rb, g, 0x000000, 128) == blend888(0xffffff, 0x000000, 0.5));
    }
    SECTION("ARGB") {
        // The alpha of the result is not 0
        CHECK(blend8888(0xff112233, 0xff445566, 1) == 0xff112233);
        CHECK(blend8888(0xff112233, 0xff445566, 0) == 0xff445566);
        CHECK(blend8888(0xffffffff, 0xff000000, 0.5) == 0xff808080);
        // The alpha of the color that is drawn is used
        CHECK(blend8888(0x00112233, 0xff445566, 1) == 0xff445566);
        CHECK(blend8888(0x80ffffff, 0xff000000, 1) == 0xff808080);
        // Over a transparent pixel, the result has the alpha of the color that is drawn
        CHECK(blend8888(0xff112233, 0x00445566, 0.5) == 0x80112233);
    }
}

TEST_CASE("Tint and stamp with integers") {
    // The alpha of the pixel is kept, and the top byte of the other color is not used
    CHECK(tintA8(0x80112233, 0xff445566, 0) == 0x80112233);
    CHECK(tintA8(0x80112233, 0x00445566, 255) == 0x80445566);
    CHECK(tintA8(0xffffffff, 0x000000, 128) == 0xff7e7e7e);
    CHECK(tintA8(0x00ff0000, 0x000000, 128) == 0x007e0000);
    CHECK(stamp(0x80112233, 0xff445566) == 0x80445566);
    CHECK(stamp(0x00112233, 0x445566) == 0x00445566);
}

TEST_CASE("Color between two RGB colors") {
    CHECK(lerp888(0x102030, 0xf0e0d0, 0) == 0x102030);
    CHECK(lerp888(0x102030, 0xf0e0d0, 1) == 0xf0e0d0);
    CHECK(lerp888(0x000000, 0xffffff, 0.5) == 0x808080);
    CHECK(lerp888(0xff0000, 0x0000ff, 0.25) == 0xbf0040);
    // The top byte of the colors is not used
    CHECK(lerp888(0xff102030, 0xfff0e0d0, 0) == 0x102030);
}

TEST_CASE("32-bit ARGB to RGB565 with the bytes exchanged") {
    bool same = true;
    for (uint32_t i = 0; i < 0x1000000; i += 0x10305) {
        uint16_t c = to565(i);
        same = same && (to565Swapped(i) == (uint16_t)((c << 8) | (c >> 8)));
    }
    CHECK(same);
    CHECK(to565Swapped(0xffff0000) == 0x00f8);
    CHECK(to565Swapped(0xff0000ff) == 0x1f00);
}

TEST_CASE("A run of 32-bit ARGB to RGB565 gives the values of to565 and to565Swapped") {
    // Every color, in runs of 4096 pixels, with four values of the alpha byte
    const int RUN = 4096;
    std::vector<color8888> src(RUN);
    std::vector<uint16_t> plain(RUN), swapped(RUN);
    uint32_t wrongPlain = 0, wrongSwapped = 0;
    const uint32_t alphas[4] = { 0x00000000, 0xff000000, 0xa5000000, 0x5a000000 };
    for (uint32_t first = 0; first < 0x1000000; first += RUN) {
        uint32_t alpha = alphas[(first / RUN) & 3];
        for (int i = 0; i < RUN; i++) src[i] = (first + i) | alpha;
        convertSpan565(plain.data(), src.data(), RUN);
        convertSpan565Swapped(swapped.data(), src.data(), RUN);
        for (int i = 0; i < RUN; i++) {
            if (plain[i] != to565(src[i])) wrongPlain++;
            if (swapped[i] != to565Swapped(src[i])) wrongSwapped++;
        }
    }
    CHECK(wrongPlain == 0);
    CHECK(wrongSwapped == 0);

    // Every count from 0 to 9: the pixels of the run are written and no other
    for (int count = 0; count <= 9; count++) {
        CAPTURE(count);
        color8888 in[9];
        for (int i = 0; i < 9; i++) in[i] = 0xff000000 | (0x123457u * (i + 3));
        uint16_t outPlain[11], outSwapped[11];
        for (int i = 0; i < 11; i++) outPlain[i] = outSwapped[i] = 0xaaaa;
        convertSpan565(outPlain + 1, in, count);
        convertSpan565Swapped(outSwapped + 1, in, count);
        bool same = true;
        for (int i = 0; i < count; i++) {
            same = same && (outPlain[i + 1] == to565(in[i])) && (outSwapped[i + 1] == to565Swapped(in[i]));
        }
        CHECK(same);
        bool untouched = (outPlain[0] == 0xaaaa) && (outSwapped[0] == 0xaaaa);
        for (int i = count + 1; i < 11; i++) untouched = untouched && (outPlain[i] == 0xaaaa) && (outSwapped[i] == 0xaaaa);
        CHECK(untouched);
    }
}

TEST_CASE("A run of 32-bit ARGB to RGB565 for a scaled display stores each pixel scale times") {
    // Every scale from 1 to 6 (2, 3 and 4 have code of their own) and every count
    // from 0 to 9: each pixel has the value of to565 or to565Swapped, scale times,
    // and nothing else is written
    const int MAX = 9 * 6;
    for (int scale = 1; scale <= 6; scale++) {
        for (int count = 0; count <= 9; count++) {
            CAPTURE(scale, count);
            color8888 in[9];
            for (int i = 0; i < 9; i++) in[i] = 0xff000000 | (0x123457u * (i + 3));
            uint16_t outPlain[MAX + 2], outSwapped[MAX + 2];
            for (int i = 0; i < MAX + 2; i++) outPlain[i] = outSwapped[i] = 0xaaaa;
            convertSpan565Scaled(outPlain + 1, in, count, scale);
            convertSpan565SwappedScaled(outSwapped + 1, in, count, scale);
            bool same = true;
            for (int i = 0; i < count * scale; i++) {
                same = same && (outPlain[i + 1] == to565(in[i / scale])) && (outSwapped[i + 1] == to565Swapped(in[i / scale]));
            }
            CHECK(same);
            bool untouched = (outPlain[0] == 0xaaaa) && (outSwapped[0] == 0xaaaa);
            for (int i = count * scale + 1; i < MAX + 2; i++) untouched = untouched && (outPlain[i] == 0xaaaa) && (outSwapped[i] == 0xaaaa);
            CHECK(untouched);
        }
    }

    // Every color at scale 2 and 3, in runs of 4096 pixels
    const int RUN = 4096;
    std::vector<color8888> src(RUN);
    std::vector<uint16_t> plain(RUN * 3), swapped(RUN * 3);
    uint32_t wrong = 0;
    for (uint32_t first = 0; first < 0x1000000; first += RUN) {
        int scale = 2 + ((first / RUN) & 1);
        for (int i = 0; i < RUN; i++) src[i] = (first + i) | 0xff000000;
        convertSpan565Scaled(plain.data(), src.data(), RUN, scale);
        convertSpan565SwappedScaled(swapped.data(), src.data(), RUN, scale);
        for (int i = 0; i < RUN * scale; i++) {
            if (plain[i] != to565(src[i / scale])) wrong++;
            if (swapped[i] != to565Swapped(src[i / scale])) wrong++;
        }
    }
    CHECK(wrong == 0);
}

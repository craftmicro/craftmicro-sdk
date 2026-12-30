#pragma once

#include <cstdlib>
#include <vector>
#include "graphics/Color8888.h"
#include "ShapeReferences.h"

// Shared by the tests of the rasteriser and of the Shape display object

// The pixels of a reference picture, as ARGB
inline std::vector<craft::color8888> shapeReferencePixels(const ShapeReference& reference) {
    std::vector<craft::color8888> pixels;
    pixels.reserve(reference.width * reference.height);
    for (uint32_t i = 0; i < reference.runCount; i++) {
        pixels.insert(pixels.end(), reference.runs[2 * i], reference.runs[2 * i + 1]);
    }
    return pixels;
}

// How far two pictures of ARGB pixels are apart
struct ShapeDifference {
    int largest = 0;    // the largest difference of one channel of one pixel, of 255
    int x = 0, y = 0;   // where that is
    int over8 = 0;      // the number of pixels with a channel that differs by more than 8
};

// Each color channel is multiplied by its alpha first, so that the color of a pixel
// that is nearly transparent does not count
inline ShapeDifference shapeDifference(const std::vector<craft::color8888>& a, const std::vector<craft::color8888>& b, int width) {
    ShapeDifference result;
    for (size_t i = 0; i < a.size() && i < b.size(); i++) {
        int worst = 0;
        int alphaA = a[i] >> 24, alphaB = b[i] >> 24;
        worst = abs(alphaA - alphaB);
        for (int shift = 0; shift < 24; shift += 8) {
            int ca = (int)((a[i] >> shift) & 0xff) * alphaA / 255;
            int cb = (int)((b[i] >> shift) & 0xff) * alphaB / 255;
            if (abs(ca - cb) > worst) worst = abs(ca - cb);
        }
        if (worst > 8) result.over8++;
        if (worst > result.largest) {
            result.largest = worst;
            result.x = (int)(i % width);
            result.y = (int)(i / width);
        }
    }
    return result;
}

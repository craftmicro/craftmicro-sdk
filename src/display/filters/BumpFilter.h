#pragma once

#include "Filter.h"
#include "display/Sprite.h"
#include "display/Light.h"

namespace craft {

    /**
     * @brief A filter that lightens and darkens pixels using a normal map and a light source.
     */
    class BumpFilter : public Filter, public MemoryPool<BumpFilter> {
    public:

        /**
         * @brief Construct a new Bump Filter object or grab one from, the pool
         *
         * @param pixmapData The pixmap that contains the normal map
         * @param tileIndex The index of the active tile
         * @param lightSource The light source
         * @return BumpFilter* The new bunmp filter object
         */
        static BumpFilter* Create(const PixmapData* pixmapData, uint16_t tileIndex, Light* lightSource) {
            BumpFilter* f = MemoryPool<BumpFilter>::Create();
            f->map->set(pixmapData, tileIndex);
            f->light = lightSource;
            return f;
        }

        /**
         * @brief Construct a new Bump Filter object
         */
        BumpFilter() {
            map = MemoryPool<Sprite>::Create();
        }

        /**
         * @brief Destroy the bump Filter object
         */
        ~BumpFilter() {
            map->recycle();
        }

        /**
         * @brief Reset filter back to defaults for recycling
         */
        virtual void reset() override {
            map->reset();
            light = nullptr;
        }

        /**
         * @brief Start the render process for the given line
         *
         * @param ry The line
         */
        void beginLine(int16_t ry) override {
            map->beginLine(ry + map->y());
        }

        /**
         * @brief Apply the filter to the specified pixel
         *
         * @param rx The current X position in local coordinates
         * @param ry The current Y position in local coordinates
         * @param a (in/out) The alpha value of the pixel being filtered
         * @param c (in/out) The color value of the pixel being filtered
         */
        void filterPixel(int16_t rx, int16_t ry, float_t& a, color888& c) override {
            map->calcPixel(rx, ry);
            color8888 fc = map->getCalcColor();
            float_t s, dx, dy;
            light->calc(rx, ry, s, dx, dy);
            // Horizontal (R)
            float_t r = red(fc) / 255.0 - 0.5;
            r *= dx;

            // Vertical (G)
            float_t g = green(fc) / 255.0 - 0.5;
            g *= dy;

            // Amount of brightness
            float_t fa = r * s + g * s;
            if (fa < 0) c = darken(c, -fa);
            else c = lighten(c, fa);

            // XXX: light->color is currently unused
        }

        /**
         * @brief Apply the filter to a run of pixels
         *
         * The position in the normal map is calculated from rx and ry, so the run can
         * start anywhere on the line.
         *
         * @param rx    The X position of the first pixel in local coordinates
         * @param ry    The Y position in local coordinates
         * @param count The number of pixels
         * @param px    (in/out) The ARGB pixels
         */
        void filterSpan(int16_t rx, int16_t ry, int16_t count, color8888* px) override {
            if (!light || !map->pixmapData) return;

            // Only the part of the run that is inside the normal map is changed
            int16_t mapWidth = map->pixmapData->tileWidth;
            if ((ry < 0) || (ry >= map->pixmapData->tileHeight)) return;
            if (rx < 0) {
                px -= rx;
                count += rx;
                rx = 0;
            }
            if (count > (mapWidth - rx)) count = mapWidth - rx;

            // Light strength in each direction, scaled so that the result of the sum
            // below is the amount to lighten or darken by, where 65536 is 1.0. Each
            // normal component is doubled and centered: -255 to 255.
            bool directional = light->type == LightType::Directional;
            float_t s, dx, dy;
            light->calc(rx, ry, s, dx, dy);
            int32_t kx = (int32_t)(dx * s * (65536.0f / 510.0f));
            int32_t ky = (int32_t)(dy * s * (65536.0f / 510.0f));

            // Read the normal map in small blocks, so that no large buffer is needed
            color8888 normals[32];
            while (count > 0) {
                int16_t n = (count < 32) ? count : 32;
                map->renderSpan(rx, ry, n, normals);
                for (int16_t i = 0; i < n; i++) {
                    color8888 c = px[i];
                    // The filter has no effect on a transparent pixel
                    if ((c >> 24) == 0) continue;
                    if (!directional) {
                        light->calc(rx + i, ry, s, dx, dy);
                        kx = (int32_t)(dx * s * (65536.0f / 510.0f));
                        ky = (int32_t)(dy * s * (65536.0f / 510.0f));
                    }
                    // Horizontal slope is in red, vertical slope is in green
                    int32_t nx = 2 * (int32_t)red(normals[i]) - 255;
                    int32_t ny = 2 * (int32_t)green(normals[i]) - 255;
                    int32_t amount = (nx * kx + ny * ky) / 256;
                    uint32_t r = red(c), g = green(c), b = blue(c);
                    if (amount < 0) {
                        // Darken: move each component towards 0
                        uint32_t keep = (amount < -256) ? 0 : (256 + amount);
                        r = (r * keep) >> 8;
                        g = (g * keep) >> 8;
                        b = (b * keep) >> 8;
                    }
                    else if (amount > 0) {
                        // Lighten: move each component towards 255
                        if (amount > 256) amount = 256;
                        r += ((255 - r) * amount) >> 8;
                        g += ((255 - g) * amount) >> 8;
                        b += ((255 - b) * amount) >> 8;
                    }
                    px[i] = (c & 0xff000000) | (r << 16) | (g << 8) | b;
                }
                px += n;
                rx += n;
                count -= n;
            }

            // XXX: light->color is currently unused
        }

        /**
         * @brief The light source
         * The caller must ensure that the light is destroyed (it is not owned by the filter)
         */
        Light* light = nullptr;

        /**
         * @brief The normal map
         */
        Sprite* map = nullptr;

    };

} // namespace craft

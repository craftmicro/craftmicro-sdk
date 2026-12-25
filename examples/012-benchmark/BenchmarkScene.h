#pragma once

#include <CraftMicro.h>
#include "resources/font_PixelSix.h"
#include "resources/asterix.h"
#include "resources/obelix.h"
#include "resources/dogmatix.h"
#include "resources/ninja.h"
#include "resources/normalmap.h"

/**
 * @brief What changes between frames while the benchmark runs
 */
enum class BenchmarkMode {
    Idle,       // Nothing changes. Measures the cost of a frame with no drawing
    Animated,   // A few objects change. Measures dirty-area handling
    Full,       // The whole stage is redrawn every frame. Measures compositing
};

/**
 * @brief A scene that combines the text, sprite, gradient, filter, mask, tween, bump map
 * and layered-sprite examples, for measuring render performance.
 *
 * All animation is driven by a frame counter, not by time, so that every run draws
 * the same frames.
 *
 * There are two layouts. A stage less than 120 pixels high (for example a 320x170
 * display at pixel scale 2) gets the compact layout, which has smaller boxes, shorter
 * text and no row of plain sprites. Times from the two layouts are not comparable.
 */
class BenchmarkScene {
public:
    craft::App* app;
    BenchmarkMode mode = BenchmarkMode::Animated;
    uint32_t frame = 0;

    craft::Box* background;
    craft::LinearGradient* gradient;
    craft::Text* text;
    craft::Sprite* filtered[5];
    craft::HSVFilter* hsvFilter;
    craft::TintFilter* tintFilter;
    craft::Box* maskBox;
    craft::Box* inverseMaskBox;
    craft::LayeredSprite* ninjaSprite;
    craft::Box* movingBox;
    craft::Box* bumpBox;
    craft::Light* light;

    // Centre and radius of the circle that the half-transparent box moves around
    int boxCx, boxCy, boxRx, boxRy;

    /**
     * @brief Build the scene on the stage of the given app
     */
    BenchmarkScene(craft::App* app) {
        using namespace craft;
        this->app = app;
        Stage* stage = app->stage;
        int w = stage->width();
        int h = stage->height();
        bool compact = h < 120;
        stage->backgroundColor(Color8888::SaddleBrown);

        // Gradient background that covers most of the stage (example 006)
        background = Box::Create(4, 4, w - 8, h - 8);
        gradient = LinearGradient::Create(6);
        gradient->stop(0, Color8888::Red, 1.0, 0.0)
            ->stop(1, Color8888::Orange, 1.0, 0.2)
            ->stop(2, Color8888::Yellow, 1.0, 0.4)
            ->stop(3, Color8888::Green, 1.0, 0.6)
            ->stop(4, Color8888::Indigo, 1.0, 0.8)
            ->stop(5, Color8888::Violet, 1.0, 1.0);
        gradient->position(0, 0, w - 8, h - 8);
        background->gradient = gradient;
        stage->addChild(background);

        // Paragraph of text (example 002)
        text = Text::Create(&PixelSix);
        if (compact) text->text(S("All children, except one, grow up."));
        else text->text(S("All children, except one, grow up. They soon know that they will grow up, and the way Wendy knew was this. One day when she was two years old she was playing in a garden."));
        text->width(compact ? 72 : w - 20);
        text->x(compact ? 8 : 10);
        text->y(compact ? 6 : 8);
        text->color(Color8888::White);
        stage->addChild(text);

        // Row of sprites with filters (example 007)
        int rowY = compact ? h - 5 : h / 2 + 20;
        for (int i = 0; i < 5; i++) {
            filtered[i] = Sprite::Create(&asterix, 0);
            stage->addChild(filtered[i]);
            filtered[i]->origin(OriginType::centerBottom, true);
            filtered[i]->x(compact ? 14 + i * 16 : 20 + i * 24);
            filtered[i]->y(rowY);
        }
        hsvFilter = new HSVFilter(0, 0, 0);
        filtered[0]->filters = hsvFilter;
        tintFilter = new TintFilter(Color8888::DarkOrange, 0);
        filtered[1]->filters = tintFilter;
        filtered[2]->filters = new ColorMaskFilter(0xffb496);
        filtered[3]->filters = new FuzzyColorMaskFilter(0xffb496, 0.25);
        filtered[4]->filters = new FuzzyColorMaskFilter(0xffb496, 0.25);
        filtered[4]->filters->add(new ShadeFilter(0.5));

        // Masked and inverse-masked boxes (example 008)
        if (compact) maskBox = Box::Create(92, rowY - 44, 23, 44);
        else maskBox = Box::Create(w - 150, rowY - 70, 60, 70);
        maskBox->color = Color8888::Orange;
        stage->addChild(maskBox);
        Sprite* mask = Sprite::Create(&asterix, 0);
        maskBox->addChild(mask);
        mask->origin(OriginType::centerBottom, true);
        mask->x(compact ? 11 : 30);
        mask->y(compact ? 44 : 60);
        mask->mask(MaskType::mask);

        if (compact) inverseMaskBox = Box::Create(118, rowY - 57, 38, 57);
        else inverseMaskBox = Box::Create(w - 80, rowY - 70, 70, 70);
        inverseMaskBox->color = Color8888::IndianRed;
        stage->addChild(inverseMaskBox);
        Sprite* inverseMask = Sprite::Create(&obelix, 0);
        inverseMaskBox->addChild(inverseMask);
        inverseMask->origin(OriginType::centerBottom, true);
        inverseMask->x(compact ? 19 : 40);
        inverseMask->y(compact ? 56 : 65);
        inverseMask->mask(MaskType::inverse);
        Sprite* dog = Sprite::Create(&dogmatix, 0);
        inverseMaskBox->addChild(dog);
        dog->origin(OriginType::centerBottom, true);
        dog->x(compact ? 7 : 8);
        dog->y(compact ? 56 : 65);

        // Box with a bump map that is lit by a rotating light (example 009)
        if (compact) bumpBox = Box::Create(84, 4, 32, 32);
        else bumpBox = Box::Create(w / 2 - 36, rowY - 62, 32, 32);
        bumpBox->color = Color8888::Orange;
        stage->addChild(bumpBox);
        light = Light::Create(LightType::Directional);
        light->strength = 0.5;
        light->update();
        bumpBox->filters = BumpFilter::Create(&normalmap, 0, light);

        // Plain sprites along the bottom (example 003). The compact layout has no room for them
        for (int i = 0; i < (compact ? 0 : 6); i++) {
            Sprite* s = Sprite::Create((i & 1) ? &obelix : &asterix, 0);
            stage->addChild(s);
            s->origin(OriginType::centerBottom, true);
            s->x(30 + i * (w - 60) / 5);
            s->y(h - 6);
            if (i & 2) s->transform = Transform::FlipH;
        }

        // Animated layered sprite that walks across the stage (example 011)
        ninjaSprite = LayeredSprite::Create(&ninja, 0, true);
        stage->addChild(ninjaSprite);
        ninjaSprite->origin(OriginType::center, true);
        ninjaSprite->x(20);
        ninjaSprite->y(compact ? 24 : h - 70);
        ninjaSprite->animation(S("Walk"));

        // Half-transparent box that moves over the text (example 005)
        int boxSize = compact ? 16 : 30;
        boxCx = compact ? w - 32 : w - 60;
        boxCy = compact ? 10 : 24;
        boxRx = compact ? 14 : 20;
        boxRy = compact ? 5 : 14;
        movingBox = Box::Create(boxCx + boxRx, boxCy, boxSize, boxSize);
        movingBox->color = Color8888::PaleGoldenrod;
        movingBox->alpha(0.5);
        stage->addChild(movingBox);

        setMode(mode);
    }

    /**
     * @brief Change what is animated
     */
    void setMode(BenchmarkMode m) {
        mode = m;
        if (mode == BenchmarkMode::Idle) ninjaSprite->pause();
        else ninjaSprite->resume();
    }

    /**
     * @brief Advance the animation by one frame. Call before each App::update
     */
    void step() {
        frame++;
        if (mode == BenchmarkMode::Idle) return;
        int w = app->stage->width();

        // Animate two of the filters
        hsvFilter->h = (float_t)((frame * 4) % 360);
        filtered[0]->dirty();
        uint32_t t = frame % 100;
        tintFilter->amount((t < 50 ? t : 100 - t) / 50.0f);
        filtered[1]->dirty();

        // Walk the ninja from left to right and back
        uint32_t span = w - 40;
        uint32_t p = (frame * 2) % (span * 2);
        ninjaSprite->x(20 + (p < span ? p : span * 2 - p));

        // Move the half-transparent box around a circle
        float_t a = frame * 0.08f;
        movingBox->x(boxCx + cosf(a) * boxRx);
        movingBox->y(boxCy + sinf(a) * boxRy);

        // Rotate the light on the bump map
        light->direction = frame * 0.05f;
        light->update();
        bumpBox->dirty();

        if (mode == BenchmarkMode::Full) app->stage->dirty();
    }
};

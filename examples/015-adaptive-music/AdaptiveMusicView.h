#pragma once

#include <CraftMicro.h>
#include "resources/font_PixelSix.h"

/**
 * The picture of example 015-adaptive-music: one column per section of the
 * music, with the section's name above it. One section, the one whose mixes
 * are shown, has its column divided into one row per mix.
 *
 * The column of the section that plays is green and the others are grey. In
 * the divided column only the row of the mix that plays is green.
 */
class AdaptiveMusicView {
public:
    static const int maxSections = 8;
    static const int maxMixes = 8;

    /**
     * @param app           The application whose stage the picture is added to
     * @param sectionNames  One name per section
     * @param sections      The number of sections (at most maxSections)
     * @param mixSection    The section whose column is divided into mixes
     * @param mixNames      One name per mix
     * @param mixes         The number of mixes (at most maxMixes)
     */
    AdaptiveMusicView(craft::App* app, const char* const* sectionNames, int sections,
        int mixSection, const char* const* mixNames, int mixes) {
        using namespace craft;
        _sections = sections > maxSections ? maxSections : sections;
        _mixes = mixes > maxMixes ? maxMixes : mixes;
        _mixSection = mixSection;
        app->stage->backgroundColor(Color8888::Black);

        const int margin = 4;
        const int gap = 3;
        const int labelHeight = 12;
        const int stageWidth = (int)app->stage->width();
        const int stageHeight = (int)app->stage->height();
        const int columnWidth = (stageWidth - 2 * margin - (_sections - 1) * gap) / _sections;
        const int top = margin + labelHeight;
        const int columnHeight = stageHeight - margin - top;

        for (int s = 0; s < _sections; s++) {
            const int x = margin + s * (columnWidth + gap);
            app->stage->addChild(label(sectionNames[s], x, margin, columnWidth, Color8888::White));
            if (s != _mixSection) {
                _sectionBox[s] = Box::Create(x, top, columnWidth, columnHeight);
                _sectionBox[s]->color = inactive;
                app->stage->addChild(_sectionBox[s]);
                continue;
            }
            _sectionBox[s] = nullptr;
            const int rowHeight = (columnHeight - (_mixes - 1) * gap) / _mixes;
            for (int m = 0; m < _mixes; m++) {
                const int y = top + m * (rowHeight + gap);
                _mixBox[m] = Box::Create(x, y, columnWidth, rowHeight);
                _mixBox[m]->color = inactive;
                app->stage->addChild(_mixBox[m]);
                app->stage->addChild(label(mixNames[m], x, y + rowHeight / 2 - 4, columnWidth, Color8888::Black));
            }
        }
    }

    /**
     * @brief Show which section and which mix play
     *
     * @param section   The section that plays, or -1 for none
     * @param mix       The mix that plays. It is shown only while the
     *                  section with the divided column plays
     */
    void show(int section, int mix) {
        for (int s = 0; s < _sections; s++) {
            if (_sectionBox[s]) paint(_sectionBox[s], s == section);
        }
        for (int m = 0; m < _mixes; m++) {
            paint(_mixBox[m], section == _mixSection && m == mix);
        }
    }

private:
    const craft::color888 active = craft::Color8888::LimeGreen;
    const craft::color888 inactive = craft::Color8888::DimGray;

    craft::Box* _sectionBox[maxSections];
    craft::Box* _mixBox[maxMixes];
    int _sections;
    int _mixes;
    int _mixSection;

    // Text centred in a width
    craft::Text* label(const char* name, int x, int y, int width, craft::color888 color) {
        craft::Text* text = craft::Text::Create(&PixelSix);
        text->text(name);
        text->width(width);
        text->align(craft::TextAlign::center);
        text->wrap(craft::TextWrap::none);
        text->color(color);
        text->x(x);
        text->y(y);
        return text;
    }

    // Change a box's colour. Only a box that changes is drawn again
    void paint(craft::Box* box, bool on) {
        const craft::color888 color = on ? active : inactive;
        if (box->color == color) return;
        box->color = color;
        box->dirty();
    }
};

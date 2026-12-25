#include <CraftMicro.h>
#include "TFT_eSPI_display.h"
#include "resources/ninja.h"

using namespace craft;

App* app;
LayeredSprite* ninjaSprite;

void setup() {
    // Create a new application. Scale all pixels to 2x2
    app = new App(new TFTeSPIDisplay(0, 2));

    // Set background color
    app->stage->backgroundColor(Color8888::SaddleBrown);

    // Add animated layered sprite to center of the stage
    ninjaSprite = LayeredSprite::Create(&ninja, 0, true);
    app->stage->addChild(ninjaSprite);
    ninjaSprite->origin(OriginType::center, true);
    ninjaSprite->x(app->stage->width() / 2);
    ninjaSprite->y(app->stage->height() / 2);
    ninjaSprite->animation(S("Walk"));
}

void loop() {
    // Call update as often as possible
    app->update();
}

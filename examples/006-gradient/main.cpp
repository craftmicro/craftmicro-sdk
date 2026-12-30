#include <CraftMicro.h>
#include "TFT_eSPI_display.h"

using namespace craft;

App* app;
Box* box;

// One gradient of each type. The box shows one at a time
LinearGradient* linear;
RadialGradient* radial;
EllipticalGradient* elliptical;
ConicalGradient* conical;
Gradient* gradients[4];
int current = 0;
uint32_t nextChange = 0;

// Time that each gradient type is shown for, in milliseconds
const uint32_t SHOW_TIME = 5000;

float_t angle = 0;
float_t center_x = 0;
float_t center_y = 0;

// Add 7 stops for a rainbow effect. The first and last stops are the same
// color, so that the conical gradient has no hard edge where the turn ends.
void addStops(Gradient* gradient) {
    gradient->stop(0, Color8888::Red, 1.0, 0.0)
        ->stop(1, Color8888::Orange, 1.0, 0.17)
        ->stop(2, Color8888::Yellow, 1.0, 0.33)
        ->stop(3, Color8888::Green, 1.0, 0.5)
        ->stop(4, Color8888::Indigo, 1.0, 0.67)
        ->stop(5, Color8888::Violet, 1.0, 0.83)
        ->stop(6, Color8888::Red, 1.0, 1.0);
}

// Runs on every render cycle. Spins the gradient around
// in a circle and changes it's size.
bool onRenderFrame(uint32_t event, void* data) {
    // Switch to the next type of gradient after a period of time
    if (millis() >= nextChange) {
        nextChange = millis() + SHOW_TIME;
        current = (current + 1) % 4;
        box->gradient = gradients[current];
    }

    angle += 0.05;
    if (angle > (M_PI * 2)) angle -= M_PI * 2;
    float_t r = center_x + center_x * 0.5 * cosf(angle * 5);
    float_t c = cosf(angle) * r;
    float_t s = sinf(angle) * r;
    // Linear: from one side of the circle to the other
    linear->position(
        center_x - c, center_y + s,
        center_x + c, center_y - s
    );
    // Radial: the outer edge is at the point on the circle, so the size changes
    radial->position(center_x, center_y, center_x + c, center_y - s);
    // Elliptical: the first radius ends at the point on the circle, so the ellipse turns
    // and changes size. Its second radius is half as long (set once, in setup)
    elliptical->position(center_x, center_y, center_x + c, center_y - s);
    // Conical: the first stop points at the point on the circle, so it turns
    conical->position(center_x, center_y, center_x + c, center_y - s);
    box->dirty();

    return true;
}

void setup() {
    // Create a new application. Scale all pixels to 2x2
    app = new App(new TFTeSPIDisplay(0, 2));

    // Set background color
    app->stage->backgroundColor(Color8888::SaddleBrown);

    // Create a box
    box = Box::Create();
    app->stage->addChild(box);
    box->id = 22;
    box->x(10);
    box->y(10);
    box->width(app->stage->width() - 20);
    box->height(app->stage->height() - 20);

    // Create a linear, a radial, an elliptical and a conical gradient with the same stops.
    // The linear gradient is applied to the box first.
    center_x = (app->stage->width() - 20) / 2;
    center_y = (app->stage->height() - 20) / 2;
    gradients[0] = linear = LinearGradient::Create(7);
    gradients[1] = radial = RadialGradient::Create(7);
    gradients[2] = elliptical = EllipticalGradient::Create(7);
    gradients[3] = conical = ConicalGradient::Create(7);
    for (int i = 0; i < 4; i++) addStops(gradients[i]);
    elliptical->ratio(0.5);
    box->gradient = linear;
    nextChange = millis() + SHOW_TIME;

    // Listen for the update_render event. This runs the 'onRenderFrame' function on
    // every render cycle. We use this to animate the gradients.
    app->messenger->addListener(Event::update_render, new CallbackListener(onRenderFrame));
}

void loop() {
    app->update();
}

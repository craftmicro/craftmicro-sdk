# Craft Micro SDK - Display adapters

Craft Micro does not drive a display itself. A display adapter is a small class, derived from `craft::Display`, that passes the pixels that Craft Micro produces to a display library.

The adapters in this folder are not compiled as part of the SDK, so the SDK does not depend on any display library. Use one by including its header in your sketch.

| Adapter | Class | Display library | Tested on |
|---|---|---|---|
| `TFT_eSPI_display.h` | `craft::TFTeSPIDisplay` | [TFT_eSPI](https://github.com/Bodmer/TFT_eSPI) | LilyGo T-Display S3 |
| `ILI9341_t3_display.h` | `craft::ILI9341t3Display` | [ILI9341_t3](https://github.com/PaulStoffregen/ILI9341_t3) | Teensy 3.6 with a 320x240 ILI9341 |

## Using an adapter

**PlatformIO.** Add this folder to the include path, and add the display library to `lib_deps`:

```ini
build_flags = -I"<path to craftmicro-sdk>/extras/adapters"
lib_deps = TFT_eSPI
```

**Arduino IDE.** Copy the adapter's header into your sketch folder.

Then create the display and pass it to the app:

```cpp
#include <CraftMicro.h>
#include "TFT_eSPI_display.h"

using namespace craft;

App* app;

void setup() {
    // Rotation 0, pixels scaled to 2x2
    app = new App(new TFTeSPIDisplay(0, 2));
}

void loop() {
    app->update();
}
```

## Writing an adapter

Derive a class from `craft::Display` and, in its constructor, set `width`, `height`, `pixelFormat` (RGB565 or RGB888) and `pixelScale`. Then do one of these:

- **Display library with its own framebuffer:** set `framebuffer` to point to it. Nothing else is required.
- **No framebuffer:** implement these three methods.
  - `drawBegin(ClipRect* rect)`: start a transfer to the given area of the display, in display pixels.
  - `drawPixels565(const uint16_t* data, int count)` (or `drawPixels888`): send a block of pixels. Each call holds one or more whole rows of the area, in order from the top.
  - `drawEnd()`: end the transfer.

`drawBegin` and `drawEnd` are called once for each area of the display that changed, so more than once per frame.

Pixels in RGB565 are `uint16_t` values in the processor's byte order. Most displays expect the high byte first, so check whether the display library swaps the bytes of a pixel block, or must be told to.

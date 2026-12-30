# Craft Micro SDK

![Craft Micro logo](logo.png?raw=true "Craft Micro")

The Craft Micro SDK is a code library for rapid development of graphical apps for microprocessor-based systems. The various individual libraries that make up this library (such as display and drawing libraries) might also be useful in other projects.

Craft Micro maintains an open-source software library and set of plans to craft your own microprocessor-based handheld gaming console.

Craft Micro is based on the Arduino Framework. We recommend the [PlatformIO](https://platformio.org/) plugin for VSCode for cross-platform microprocessor development.

## Status

Although it is usable, the Craft Micro SDK is pre-alpha and is not recommended for release. Feel free to try it out and use it for your own projects, but expect to find bugs, and expect parts of the codebase to change without warning.

## Examples and Documentation

A good place to begin with Craft Micro is to check out the [SDK examples](https://github.com/craftmicro/craftmicro-sdk/tree/main/examples).

Refer to the [documentation](https://craftmicro.io/docs/) for more detail. The docs are also included in the repo.

## Dependencies

Craft Micro itself has no dependencies. However, it's likely that the hardware you are using, such as a TFT display, will require additional libraries - for example SPI or I2C.

The examples use [Bodmer's TFT_eSPI library](https://github.com/Bodmer/TFT_eSPI).

## Compiler optimization on ESP32

Compile ESP32 projects with `-O2`. The ESP32 platform compiles for small code (`-Os`) unless the project replaces the flag, and the SDK is then considerably slower. In `platformio.ini`:

```ini
build_unflags = -Os
build_flags =
	-O2
```

Measured on a TTGO T-Display S3 (`espressif32@9.0.0`), composing a frame took 26% longer with `-Os` for the scene of `examples/027-shape` and 44% longer for a full redraw of `examples/012-benchmark`. The firmware was 14 kB larger with `-O2`. The measurements are in `MEASUREMENTS.md`.

Teensy projects need no change: the Teensy platform compiles with `-O2` by default.

## Minimum requirements

Tested on:
- [Teensy 3.6](https://www.pjrc.com/store/teensy36.html)
- [ESP32](https://www.espressif.com/en/products/socs/esp32)
    - ([TTGO T-Display](https://www.lilygo.cc/products/lilygo%C2%AE-ttgo-t-display-1-14-inch-lcd-esp32-control-board))
    - ([TTGO T-Display S3](https://www.lilygo.cc/products/t-display-s3))
    - ([Smart Panlee Round Display with Rotary Switch - ZX2D10GE01R-V4848](https://device.report/manual/10028569))

[See examples for some of these platforms](https://github.com/craftmicro/craftmicro-examples). 

Recommend at least:

 1. 16kB RAM
 2. 128kB of Flash (Storage for music and graphics etc)

_Minimum requirements are as-yet untested. This section will be updated as new devices are tested._

To keep memory usage low, this SDK does not need a full framebuffer. It composes the picture one line at a time and collects lines in a transfer buffer, which it sends to the display when full. The transfer buffer holds 4096 pixels by default (8 kB for a 16-bit display) and can be as small as one line of the display. A display adapter that sends with DMA uses two transfer buffers.

## License

The software components of this project are released under the **[MIT license](https://en.wikipedia.org/wiki/MIT_License)**.

## Acknowledgements

Code from many authors has contributed to Craft Micro. This project would not be possible without them. There are too many people to thank, but a special shout-out goes to [Adafruit industries](https://www.adafruit.com/) for their amazing, comprehensive and well-written [software libraries](https://github.com/adafruit).

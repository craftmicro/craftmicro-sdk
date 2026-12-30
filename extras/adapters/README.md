# Craft Micro SDK - Adapters

An adapter connects Craft Micro to hardware or to another library. The adapters are not compiled as part of the SDK, so the SDK does not depend on any other library. Use one by including its header in your sketch. They are in three folders: `display`, `audio` and `input`.

- [Display adapters](#display-adapters)
- [Audio adapters](#audio-adapters)
- [Input adapters](#input-adapters)

## Display adapters

Craft Micro does not drive a display itself. A display adapter is a small class, derived from `craft::Display`, that passes the pixels that Craft Micro produces to a display library.

| Adapter | Class | Display library | Tested on |
|---|---|---|---|
| `TFT_eSPI_display.h` | `craft::TFTeSPIDisplay` | [TFT_eSPI](https://github.com/Bodmer/TFT_eSPI) | LilyGo T-Display S3, Waveshare ESP32-S3-LCD-1.28-B, ESP32-WROVER-B (ESP32-DevKitC V4) with a 320x240 ILI9341 |
| `ILI9341_t3_display.h` | `craft::ILI9341t3Display` | [ILI9341_t3](https://github.com/PaulStoffregen/ILI9341_t3) | Teensy 3.6 and Teensy 4.1 with a 320x240 ILI9341 |
| `Adafruit_SPITFT_display.h` | `craft::AdafruitSPITFTDisplay` | [Adafruit GFX](https://github.com/adafruit/Adafruit-GFX-Library) with one of Adafruit's display drivers (for example Adafruit_GC9A01A, Adafruit_ILI9341, Adafruit_ST7789) | Waveshare ESP32-S3-LCD-1.28-B, ESP32-WROVER-B (ESP32-DevKitC V4) with a 320x240 ILI9341 |
| `LovyanGFX_display.h` | `craft::LovyanGFXDisplay` | [LovyanGFX](https://github.com/lovyan03/LovyanGFX) | Waveshare ESP32-S3-LCD-1.28-B, ESP32-WROVER-B (ESP32-DevKitC V4) with a 320x240 ILI9341, ZX2D10GE01R-V4848 (ST7701S on an RGB interface) |
| `GC9A01_SPI_display.h` | `craft::GC9A01Display` | None (uses the framework's SPI library). For a 240x240 GC9A01 display on SPI; the default pins are those of the Waveshare ESP32-S3-LCD-1.28 | Waveshare ESP32-S3-LCD-1.28-B |
| `ILI9341_SPI_display.h` | `craft::ILI9341Display` | None (uses the framework's SPI library). For a 240x320 ILI9341 display on SPI; the default pins are those of the wiring it was tested with (see the top of the file) | ESP32-WROVER-B (ESP32-DevKitC V4) |
| `ST7701_RGB_display.h` | `craft::ST7701RGBDisplay` | None (uses the LCD driver of the ESP32 Arduino framework). For an ST7701S on a 16-bit RGB interface of an ESP32-S3 with PSRAM. The display has no memory, so the adapter supplies a framebuffer of the whole display. The default pins and start-up commands are those of the ZX2D10GE01R-V4848 | ZX2D10GE01R-V4848 (round 480x480) |
| `Discard_display.h` | `craft::DiscardDisplay` | None. It takes the pixels, counts them and discards them, and needs no display. Use it to measure how long a frame takes without the time to send the pixels | Teensy 4.1, LilyGo T-Display S3 |

### Choosing a display adapter

The four adapters that can drive a GC9A01 were compared on the Waveshare ESP32-S3-LCD-1.28-B (240x240, SPI at 80 MHz, `-O2`) with `examples/012-benchmark`. The times are for one frame:

| Adapter | Small changes (animated) | Every pixel redrawn | Flash used by the build |
|---|---|---|---|
| `LovyanGFX_display.h` with DMA (its default) | 9.5 to 9.8 ms | 28.5 ms | 434,403 bytes |
| `Adafruit_SPITFT_display.h` with DMA (`-DUSE_SPI_DMA`) | 10.2 to 10.3 ms | 29.4 ms | 397,149 bytes |
| `LovyanGFX_display.h` without DMA | 9.4 to 9.8 ms | 37.3 ms | 434,403 bytes |
| `TFT_eSPI_display.h` | 9.2 to 9.6 ms | 40.9 ms | 373,093 bytes |
| `Adafruit_SPITFT_display.h` without DMA | 9.5 to 9.8 ms | 42.5 ms | 373,289 bytes |
| `GC9A01_SPI_display.h` with DMA (its default on an ESP32) | 10.1 ms | 29.8 ms | 391,097 bytes |
| `GC9A01_SPI_display.h` without DMA | 9.6 ms | 43.1 ms | 391,097 bytes |

About 11.5 ms of a full redraw is the time the pixels take on the SPI bus at 80 MHz. Most of the rest is Craft Micro composing the picture, which is the same for every adapter. With DMA, a block of pixels is sent while Craft Micro composes the next block, which is why that row is faster. It uses a second transfer buffer (8,192 bytes more RAM at the default buffer size).

The same comparison on the original ESP32: an ESP32-WROVER-B (ESP32-DevKitC V4) with a 320x240 ILI9341, SPI at 40 MHz, `-O2`, PSRAM enabled (`-DBOARD_HAS_PSRAM`):

| Adapter | Small changes (animated) | Every pixel redrawn |
|---|---|---|
| `LovyanGFX_display.h` with DMA | 11.9 ms (84 fps) | 45.6 ms (21.9 fps) |
| `TFT_eSPI_display.h` | 11.7 ms (86 fps) | 73.7 ms (13.6 fps) |
| `Adafruit_SPITFT_display.h` | 11.2 ms (89 fps) | 74.3 ms (13.5 fps) |
| `ILI9341_SPI_display.h` with DMA (its default on an ESP32) | 12.2 ms (82 fps) | 45.8 ms (21.8 fps) |
| `ILI9341_SPI_display.h` without DMA | 11.5 ms (87 fps) | 74.8 ms (13.4 fps) |

About 30.7 ms of a full redraw is the time the pixels take on the SPI bus at 40 MHz. LovyanGFX and `ILI9341_SPI_display.h` send with DMA on the original ESP32. The Adafruit GFX library has DMA for the ESP32-S2 and ESP32-S3 but not for this chip, so `-DUSE_SPI_DMA` changes nothing there. On the original ESP32, set `cfg.dma_channel = SPI_DMA_CH_AUTO` in the configuration of the LovyanGFX bus, or it does not send with DMA. For this panel, rotation 3 of LovyanGFX shows the picture the same way as rotation 1 of TFT_eSPI.

On the ZX2D10GE01R-V4848 (ESP32-S3, 480x480 ST7701S on an RGB interface, pixel clock 12 MHz) the display has no memory and the ESP32-S3 sends a framebuffer in PSRAM continuously, so no time is spent on a bus transfer:

| Adapter | Small changes (animated) | Every pixel redrawn | Flash used by the build |
|---|---|---|---|
| `ST7701_RGB_display.h` | 6.6 ms (152 fps) | 72.3 ms (13.8 fps) | 380,586 bytes |
| `LovyanGFX_display.h` (`Panel_ST7701` with `Bus_RGB`) | 7.0 ms (143 fps) | 86.6 ms (11.6 fps) | 419,859 bytes |

With LovyanGFX, Craft Micro composes into its transfer buffer and LovyanGFX copies each block into its framebuffer, which is why it is slower here. LovyanGFX's `Panel_ST7701` class sends the start-up commands of another panel, and this display then shows only blue. The sketch must derive a class from `lgfx::Panel_ST7701_Base` whose `getInitCommands` returns the commands of this panel (the list `ST7701_ZX2D10GE01R_INIT` in `ST7701_RGB_display.h`, followed by `0x11, CMD_INIT_DELAY, 120, 0x29, 0, 0xFF, 0xFF`), and set `cfg.pclk_active_neg = 0` in the configuration of the `Bus_RGB`. `TFT_eSPI_display.h` and `Adafruit_SPITFT_display.h` cannot drive a display on an RGB interface.

`MEASUREMENTS.md` in the root of the repository has all measurements, including the idle times, the builds without PSRAM and a framebuffer of the whole display in PSRAM.

On an ESP32 with PSRAM, the heap gives large blocks from the PSRAM, and the SPI hardware cannot send from PSRAM with DMA. Craft Micro therefore takes its transfer buffers from internal RAM. A framebuffer that the adapter or the sketch allocates itself is not affected by this.

- **LovyanGFX** is configured in the sketch, with a class that names the panel, the bus and the pins. It supports many display chips and buses, and has ready-made configurations for many boards.
- **Adafruit GFX** is configured in the sketch: the sketch creates the driver object for its display chip with the pins, and passes it to the adapter. Adafruit has a separate driver library for each display chip. It sends with DMA only if the library is compiled with `USE_SPI_DMA` (in PlatformIO, `-DUSE_SPI_DMA` in `build_flags`), which it supports on the ESP32-S2, ESP32-S3, SAMD21 and SAMD51. With DMA, a frame with small changes took about 0.5 ms longer in this test than without.
- **TFT_eSPI** is configured with compile-time definitions (`build_flags` in PlatformIO, or its `User_Setup.h`). On the ESP32-S3 with SPI, add `-DUSE_HSPI_PORT=1`. Version 2.5.43 does not compile for the original ESP32 on Arduino core 3 without `-DVSPI_HOST=SPI3_HOST -DHSPI_HOST=SPI2_HOST`.
- **`GC9A01_SPI_display.h`** and **`ILI9341_SPI_display.h`** need no display library, so a sketch that uses one of them depends only on Craft Micro and the framework. The pins and the SPI clock are constructor arguments. Their limits:
  - Each drives one display chip (GC9A01, 240x240, or ILI9341, 240x320) on the board's first SPI bus only.
  - Both send with DMA on an ESP32 by default, through the SPI driver of the ESP32 framework on the bus `SPI2_HOST`. Frames with small changes are then about 0.7 ms slower than through the `SPI` class, which its last constructor argument selects.
  - On boards that are not an ESP32 they use the default pins of the board's SPI library, and that code path was compiled (Teensy 3.6) but not run.
  - They have no drawing functions, touch, backlight dimming or display sleep. The backlight pin is only set high.

### Using a display adapter

**PlatformIO.** Add the `display` folder to the include path, and add the display library to `lib_deps`:

```ini
build_flags = -I"<path to craftmicro-sdk>/extras/adapters/display"
lib_deps = TFT_eSPI
```

**Arduino IDE.** Copy the adapter's header into your sketch folder.

With LovyanGFX, the sketch defines the device and passes it to the adapter. This is the configuration for the Waveshare ESP32-S3-LCD-1.28-B:

```cpp
#include <CraftMicro.h>
#include "LovyanGFX_display.h"

class LGFX : public lgfx::LGFX_Device {
    lgfx::Panel_GC9A01 _panel;
    lgfx::Bus_SPI _bus;
    lgfx::Light_PWM _light;
public:
    LGFX() {
        auto bus = _bus.config();
        bus.spi_host = SPI2_HOST;
        bus.freq_write = 80000000;
        bus.pin_sclk = 10;
        bus.pin_mosi = 11;
        bus.pin_miso = -1;
        bus.pin_dc = 8;
        _bus.config(bus);
        _panel.setBus(&_bus);

        auto panel = _panel.config();
        panel.pin_cs = 9;
        panel.pin_rst = 12;
        panel.invert = true;
        panel.readable = false;
        _panel.config(panel);

        auto light = _light.config();
        light.pin_bl = 40;
        _light.config(light);
        _panel.setLight(&_light);

        setPanel(&_panel);
    }
};
LGFX lgfxDevice;

// In setup():
app = new App(new LovyanGFXDisplay(&lgfxDevice));
```

With Adafruit GFX, the sketch creates the driver and passes it to the adapter. For the same board:

```cpp
#include <CraftMicro.h>
#include <SPI.h>
#include <Adafruit_GC9A01A.h>
#include "Adafruit_SPITFT_display.h"

Adafruit_GC9A01A tft(&SPI, 8, 9, 12);   // SPI bus, DC, CS, reset

// In setup():
SPI.begin(10, -1, 11, -1);              // ESP32: clock, data in, data out, chip select
// Rotation 0, pixel scale 1, 80 MHz, backlight on pin 40
app = new App(new AdafruitSPITFTDisplay(&tft, 0, 1, 80000000, 40));
```

With TFT_eSPI, create the display and pass it to the app:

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

### Writing a display adapter

Derive a class from `craft::Display` and, in its constructor, set `width`, `height`, `pixelFormat` (RGB565 or RGB888) and `pixelScale`. Then do one of these:

- **Display library with its own framebuffer:** set `framebuffer` to point to it. Nothing else is required.
- **No framebuffer:** implement these three methods.
  - `drawBegin(ClipRect* rect)`: start a transfer to the given area of the display, in display pixels.
  - `drawPixels565(const uint16_t* data, int count)` (or `drawPixels888`): send a block of pixels. Each call holds one or more whole rows of the area, in order from the top.
  - `drawEnd()`: end the transfer.

`drawBegin` and `drawEnd` are called once for each area of the display that changed, so more than once per frame.

**Sending during rendering (DMA).** By default the pixels given to `drawPixels565` are overwritten as soon as the call returns, so the call must wait until they are sent. If the adapter sets `doubleBuffer = true` in its constructor, Craft Micro uses two transfer buffers in turn, and the pixels of one call stay unchanged until the next call to `drawPixels565` returns. The adapter can then start a transfer and return, and Craft Micro composes the next block during the transfer. The adapter must make sure the transfer of one call has ended before its next call returns and before `drawEnd` returns; in practice it waits for the previous transfer at the start of each call and in `drawEnd`. Two buffers use twice the memory of `bufferPixels`. An adapter that waits for each transfer also works with `doubleBuffer` set, but gains nothing.

Set `swapBytes = true` to receive RGB565 pixels with the high byte first in memory. A DMA transfer sends memory as it is, so it normally needs this.

Pixels in RGB565 are `uint16_t` values in the processor's byte order unless `swapBytes` is set. Most displays expect the high byte first, so check whether the display library swaps the bytes of a pixel block, or must be told to.

## Audio adapters

Audio has two sides, and each is a small class:

- An **audio output**, derived from `craft::AudioOutput`, sends audio to hardware.
- An **audio source**, derived from `craft::AudioSource`, produces the audio. The output asks its source for more whenever it needs it.

| Adapter | Class | Kind | Needs | Tested on |
|---|---|---|---|---|
| `Teensy3_DAC_audio.h` | `craft::Teensy3DacAudio` | Output: the two DAC pins (A21 left, A22 right), 12-bit | Teensy 3.5 or 3.6 | Teensy 3.6 |
| `Teensy4_MQS_audio.h` | `craft::Teensy4MqsAudio` | Output: the two MQS pins (10 right, 12 left). Each pin needs a low-pass filter (1 kΩ in series, 10 nF to ground) before an amplifier | Teensy 4.0 or 4.1 | Teensy 4.1 |
| `ESP32_USB_stream_audio.h` | `craft::ESP32UsbStreamAudio` | Output: sends the audio over the USB serial port to a computer, which plays it. For development on boards without audio hardware | ESP32 | LilyGo T-Display S3 |
| `libxm_music.h` | `craft::XmMusic` | Source: XM, MOD and S3M tracker music, played from flash | [craftmicro-libxm](https://github.com/craftmicro/craftmicro-libxm) 0.4.0 | Teensy 3.6, LilyGo T-Display S3 |

| `libxm_sfx.h` | `craft::XmSfx` | Source: sound effects made from WAV files, played from flash and mixed with music | [craftmicro-libxm](https://github.com/craftmicro/craftmicro-libxm) 0.4.0 | Teensy 3.6, LilyGo T-Display S3 |

The ESP32-S3 has no analogue output pins and no Bluetooth Classic, so it cannot send audio to ordinary Bluetooth speakers. There is no adapter yet for an I2S amplifier or DAC board, which is the usual audio hardware for an ESP32.

### Using the audio adapters

**PlatformIO.** Add the `audio` folder to the include path, and add craftmicro-libxm to `lib_deps`:

```ini
build_flags =
    -I"<path to craftmicro-sdk>/extras/adapters/audio"
    -DXM_SAMPLE_TYPE=int8_t
lib_deps = https://github.com/craftmicro/craftmicro-libxm.git
```

craftmicro-libxm is written in C23 and needs GCC 14 or newer. On ESP32 use `platform = espressif32@9.0.0` or newer.

Convert the music to a flash image on a computer, with the script in craftmicro-libxm. The options given to the script must match the sketch's `build_flags` (here, 8-bit samples):

```bash
SAMPLE_TYPE=int8_t sh fastmix/tools/pack.sh song.xm song.h song
```

Then create the music and the output:

```cpp
#include <CraftMicro.h>
#include "libxm_music.h"
#include "Teensy3_DAC_audio.h"
#include "song.h"

using namespace craft;

Teensy3DacAudio audio;  // 24000 frames per second; pass 48000 for a music player
XmMusic* music;

void setup() {
    music = new XmMusic(song, song_size);
    if (music->isValid()) audio.begin(music);
}

void loop() {
    // The audio continues by itself, also while the sketch draws
}
```

`isValid()` is false if the image was made with other libxm options than the sketch was compiled with, or if there is not enough memory. An image made with a craftmicro-libxm older than 0.3.0 is also rejected, because the library's default options changed in that version: make the image again.

`audio.underruns` counts the times the output had no audio to play (each is a click or a gap), and `audio.loadPermille` is the processor time spent producing audio in units of 0.1%.

`XmMusic` has these settings:

- `volume(0.0 to 1.0, fadeSeconds)`: the volume of this music. It is separate from the volume that the music sets with its own commands, and can be changed while the music plays. The optional second argument is the time over which the volume moves to the new value.
- `repeat(false)`: play the music once. By default it plays again when it reaches its end. Jumps that the composer put in the music are always followed. `isFinished()` tells when music with repeat off has ended.
- `resetVolumeOnRepeat(false)`: keep the music's own volume when it repeats. Some music lowers its own volume at its end to fade out and never raises it again, so by default each new pass starts at the music's initial volume.

Call `repeat` and `resetVolumeOnRepeat` before the output's `begin`.

`restart()` starts the music again from its beginning. Call it only while no output is playing that music.

### Adaptive music

Adaptive music changes while it plays, to follow the game, without changing to another module. `XmMusic` supports two ways, which can be combined:

- **Layers.** The composer keeps each part of the music (for example bass, melody, drums) in channels of its own. The sketch switches parts on and off, or sets their volume. A part that is off keeps playing silently, so it is at the right place when it is switched on.
- **Sections.** The song is divided into parts of its pattern order (for example village, travelling, battle). The music repeats the section it is in until the sketch asks for another one.

`examples/015-adaptive-music` is a complete sketch that uses both, and `examples/resources/adaptive_music` is the folder its music was made from.

Describe the layers, the mixes (which layers are heard) and the sections in a JSON file with the module's name, next to the module (`song.xm` and `song.json`). `pack.sh` then adds names and a table to the header. Channels are numbered from 1 and positions of the pattern order from 0, as a tracker shows them:

```json
{
  "rows_per_beat": 4,
  "beats_per_bar": 4,
  "layers":   { "bass": [1], "lead": [2], "drums": [4, 7], "brass": [5, 6] },
  "mixes":    { "calm":   ["bass", "lead"],
                "battle": { "bass": 1, "lead": 0.5, "drums": 1, "brass": 1 } },
  "sections": { "intro":   { "positions": [0, 1], "next": "village" },
                "village": [2, 5],
                "battle":  [6, 9] }
}
```

```c++
#include "song.h"   // made by pack.sh with the name "song"

XmMusic music(song, song_size);
music.adaptive(&song_adaptive);
music.mix(SONG_MIX_CALM);
music.section(SONG_SECTION_INTRO);
audio.begin(&music);
...
// A battle starts: more layers over half a second, and the battle section
// from the next bar
music.mix(SONG_MIX_BATTLE, 0.5, XmMusic::nextBar);
music.section(SONG_SECTION_BATTLE, XmMusic::nextBar);
...
// One layer directly
music.channelVolumes(song_layers[SONG_LAYER_DRUMS], 0.0, 2.0);   // fade out over 2 s
```

A change takes effect at `XmMusic::now`, `nextRow`, `nextBeat`, `nextBar` or `nextPattern`. A file does not say how many rows a beat or a bar has, so the description does (`rows_per_beat`, `beats_per_bar`; a section can have its own). Bars are counted from the start of each pattern. `section` takes two options, combined with `|`: `XmMusic::keepRow` starts the new section at the row the music is at, for sections that are variations of the same music, and `XmMusic::fadeNotes` fades out the notes that are sounding at the jump.

For the composer:

- Keep each layer in the same channels for the whole song.
- When a section starts, its tempo, BPM and global volume are set to the values they have at that place when the song is played from its start, so a section sounds the same whichever section came before it. Other state is not set: `pack.sh` prints a warning for a note with no instrument number that depends on what was played before its section. Give such a note its instrument number.
- A section can end with a jump back to its own start, so that it also repeats in the tracker.

With sections, the music has no end: `repeat` and `resetVolumeOnRepeat` have no effect and `isFinished()` stays false. Only the first 32 channels can be controlled. The functions can be called while the music plays, from one task. Each call waits in a queue of 15 until the next audio is produced; a function returns `false` when the queue is full.

The outputs play 24000 frames per second unless the sketch passes another rate to the constructor. That is enough for a game, and producing the audio takes about half the processor time of 48000. Pass 48000 where sound quality matters more, such as in a music player. At 24000 an analogue output needs a low-pass filter (around 10 kHz) after the DAC pins, or it adds noise above 12 kHz.

`Teensy3DacAudio` takes a second argument, `internalReference`. With `false` (the default) the DAC uses the 3.3 V supply as its reference: its output is up to 3.3 V peak to peak (1.2 V RMS), which overdrives many amplifier and line inputs and sounds distorted, and it contains any noise on the supply, for example a repeating thump from a display that is redrawn. With `true` the DAC uses the processor's 1.2 V reference: its output is up to 1.2 V peak to peak (0.42 V RMS, a normal line level) and does not follow the supply. Use `true` when the sketch also drives a display. Its cost is that `analogRead` then also measures against 1.2 V.

To hear `ESP32UsbStreamAudio` on a Mac, build and run `fastmix/tools/usb_listen_macos.c` from craftmicro-libxm (the command is at the top of that file). The stream carries its sample rate, and the listener plays at that rate. The sketch must call `Serial.begin` and must not print while the output runs.

### Sound effects

`XmSfx` plays sound effects, and mixes them with music. Put the effects as WAV files in one folder and convert the folder to a flash image with the script in craftmicro-libxm, using the same options as for the music:

```bash
SAMPLE_TYPE=int8_t sh fastmix/tools/sfx_pack.sh my_wav_folder src/sfx.h sfx
```

The effects are numbered in alphabetical order of the file names, and the header has a name for each number: `SFX_COIN` for `coin.wav`. An optional `sfx.json` in the folder sets the volume, loop, sample rate and other properties of each effect; the top of `fastmix/tools/sfx_build.py` in craftmicro-libxm describes it.

The output plays the `XmSfx`, and the `XmSfx` plays the music:

```cpp
#include "libxm_music.h"
#include "libxm_sfx.h"
#include "sfx.h"

XmSfx effects(sfx, sfx_size, 8);   // up to 8 effects at the same time
XmMusic* song = new XmMusic(level1, level1_size);
effects.music(song);
audio.begin(&effects);

effects.play(SFX_COIN, XmSfx::single);             // a repeat cuts the previous coin
effects.play(SFX_ALARM, XmSfx::priority);          // not cut by other effects
uint32_t engine = effects.play(SFX_ENGINE, XmSfx::none, 0.8, -0.5);   // volume, pan
effects.pitch(engine, 7);                       // 7 semitones higher, while it plays
effects.stop(engine);

// Other music, while the effects continue
XmMusic* next = new XmMusic(level2, level2_size);
effects.music(next);
delete song;
```

`music` changes the music at once. `changeMusic(next, seconds)` fades the playing music out over that time and then starts the other music; the effects are not faded. It returns immediately, and the previous music is in use until `isChangingMusic()` returns false, so delete it only after that.

The third constructor argument is the number of slots: the number of effects that can sound at the same time. It is an ordinary argument, so one effects image can be used with fewer slots on a slower board. Each slot uses about 0.9 kB of RAM (`ramBytes` gives the total). When every slot is in use, a new effect cuts the one that started first, but an effect played with `XmSfx::priority` is cut only when every slot plays a priority effect and the new one has priority too.

`examples/014-sound-effects` is a complete sketch, and `examples/resources/sfx` is the folder its effects image was made from.

An effect ends when its sample ends. An effect whose sample loops (`"loop": true` in `sfx.json`) plays until the sketch stops it. `play`, `stop`, `pitch` and `volumePan` can be called while the output runs; call them from one task only. Up to 15 of these calls are held between two blocks of audio; `play` returns 0 if there is no room.

### Writing an audio adapter

**An output.** Derive a class from `craft::AudioOutput`, set `sampleRate`, and implement:

- `begin(AudioSource* source)`: call `source->sampleRate(sampleRate)`, then start the hardware. Return false if it could not start.
- `end()`: stop the hardware. The source must not be used after this returns.

While it runs, the output calls `source->generate(buffer, frames)` to get audio: 16-bit signed stereo, left sample then right sample for each frame. The output must keep itself supplied from a timer interrupt or a task, and not rely on the sketch's `loop`, because drawing a frame can take longer than the audio it has buffered. Ask for blocks of a few hundred frames: many small blocks take more processor time. Count missing audio in `underruns`.

**A source.** Derive a class from `craft::AudioSource` and implement `sampleRate` and `generate`. `generate` is called from an interrupt or another task: it must not wait, allocate memory or print.

## Input adapters

An input adapter reads a control that the SDK's `Input` class does not cover. It does not use the rest of the SDK.

| Adapter | Class | Library | Tested on |
|---|---|---|---|
| `PS2_trackball_input.h` | `craft::PS2Trackball` | None. For a trackball or mouse with a PS/2 interface, for example the Logitech T-SBC12 trackball module | No board yet (it compiles for Teensy 3.6, Teensy 4.1 and ESP32-S3) |

Add the folder to the include path:

```ini
build_flags =
    -I"<path to craftmicro-sdk>/extras/adapters/input"
```

### PS/2 trackball

The device has four connections: VCC (normally 5 V), GND, CLK and DTA. CLK and DTA are open-collector lines with pull-up resistors to VCC, so with the device on 5 V they idle at 5 V. Connect them directly only to pins that tolerate 5 V. For a Teensy 3.6, Teensy 4.x or ESP32, put a bidirectional level shifter of the kind made for I2C between the device and the pins; a resistor divider does not work, because both lines carry signals in both directions. The clock pin must be able to call an interrupt.

```cpp
#include "PS2_trackball_input.h"

craft::PS2Trackball trackball(2, 3); // Clock pin, data pin

void setup() {
    trackball.begin(); // Takes about 0.5 s. Returns false if the device does not answer
}

void loop() {
    int16_t dx, dy;
    if (trackball.read(dx, dy)) {
        // The ball moved dx counts to the right and dy counts down since the last call
    }
}
```

`read` gives the movement since the previous call, collected in an interrupt, so call it once per frame. `buttons()` gives the buttons that the device reports. `isReady()` is false after the device lost power; call `begin()` again.

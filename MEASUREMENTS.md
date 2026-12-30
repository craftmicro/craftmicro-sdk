# Craft Micro SDK - display measurements

Measured frame times of the SDK on real boards, with different display
adapters and different ways of buffering the pixels (one transfer buffer, two
transfer buffers with DMA, a framebuffer of the whole display). Add new
measurements here, not to `WIP.md`.

## How the times are measured

All times are for the scene of `examples/012-benchmark` unless a row says
otherwise, built with `-O2`. The sketch renders 100 frames in each of three
modes and prints the average time of one frame:

- **Idle:** nothing changes, so nothing is composed or sent.
- **Animated:** a few objects move. On a 320x240 display about 4,500 pixels
  are sent per frame, in 5 areas.
- **Full redraw:** every pixel is composed and sent.

`../sdk-testing/025-benchmark` builds this sketch for the boards below. Every
time is followed by the frames per second it corresponds to. The transfer
buffer has the default size (`Display::bufferPixels` = 4096 pixels, 8,192
bytes) in every row.

A frame time is the time to compose the pixels plus the time to send them,
unless the adapter sends with DMA: then a block is sent while the next block
is composed, and the two times overlap.

## ESP32-WROVER-B, ILI9341 320x240 on SPI

ESP32-DevKitC V4 (original ESP32, two cores at 240 MHz, 8 MB PSRAM), display
on a breadboard, `espressif32@9.0.0`. The bus time of a full redraw is 30.7 ms
at 40 MHz (153,600 bytes).

### Adapters, 40 MHz, PSRAM enabled (26 December 2026)

Built with `-DBOARD_HAS_PSRAM`. The transfer buffers are in internal RAM.

| Adapter | Idle | Animated | Full redraw |
|---|---|---|---|
| `LovyanGFX_display.h`, two buffers, DMA | 147 µs (6,803 fps) | 11,932 µs (83.8 fps) | 45,630 µs (21.9 fps) |
| `TFT_eSPI_display.h` | 245 µs (4,082 fps) | 11,660 µs (85.8 fps) | 73,715 µs (13.6 fps) |
| `Adafruit_SPITFT_display.h` | 110 µs (9,091 fps) | 11,197 µs (89.3 fps) | 74,323 µs (13.5 fps) |
| `Adafruit_SPITFT_display.h` with `-DUSE_SPI_DMA` | 110 µs (9,091 fps) | 11,204 µs (89.3 fps) | 74,332 µs (13.5 fps) |
| `ILI9341_SPI_display.h`, two buffers, DMA (its default) | 111 µs (9,009 fps) | 12,229 µs (81.8 fps) | 45,834 µs (21.8 fps) |
| `ILI9341_SPI_display.h` without DMA | 111 µs (9,009 fps) | 11,484 µs (87.1 fps) | 74,799 µs (13.4 fps) |

- The Adafruit GFX library has no DMA on the original ESP32, so
  `-DUSE_SPI_DMA` changes nothing there.
- With DMA, the full redraw takes as long as composing alone (45,550 µs, see
  the framebuffer table): the bus time is hidden completely.

### DMA in `ILI9341_SPI_display.h`: which blocks to send with DMA (26 December 2026)

One firmware changed the setting on every frame in turn, so that each setting
was measured on the same frames and with the same code in flash. The firmware
did extra work per frame, so only the differences between the rows count.
Average of three passes.

| Setting | Animated | Full redraw |
|---|---|---|
| No DMA (the adapter waits for each block) | 13,812 µs (72.4 fps) | 74,817 µs (13.4 fps) |
| DMA for every block | 14,499 µs (69.0 fps) | 48,541 µs (20.6 fps) |
| Last block of each area without DMA (implemented) | 13,907 µs (71.9 fps) | 48,565 µs (20.6 fps) |
| Last block rule, and no DMA below 1,024 bytes | 13,824 µs (72.3 fps) | 48,556 µs (20.6 fps) |
| Last block rule, and no DMA below 2,048 bytes | 13,837 µs (72.3 fps) | 48,578 µs (20.6 fps) |
| Last block rule, and no DMA below 4,096 bytes | 13,854 µs (72.2 fps) | 48,569 µs (20.6 fps) |

- DMA for every block adds 0.69 ms to an animated frame. `drawEnd` waits for
  the last block of an area, so DMA for that block only adds its start-up
  cost; sending it without DMA removes 0.59 ms.
- A limit on the size of a block adds nothing at the default buffer size: a
  block that is not the last of its area is at least half the transfer buffer
  (4,096 bytes), so the limits never applied, and the differences between the
  last four rows are measurement variation. With a small transfer buffer a
  limit is harmful (see the next table), so the adapter has none.
- These rows were measured when the adapter started each DMA transfer with
  `spi_device_queue_trans`. It now uses `spi_device_polling_start`, which is
  faster (see the Waveshare section); the adapter table above has the times
  of the current code.
- All rows used the SPI driver of the ESP32 framework. That driver is about
  0.7 ms per animated frame slower than the Arduino `SPI` class (12,229 µs
  against 11,484 µs in the adapter table above; one firmware measured both,
  with a restart between them),
  because each area needs five short transfers before its pixels.

### Size of the transfer buffer with DMA (26 December 2026)

`ILI9341_SPI_display.h` with DMA and `Display::bufferPixels` from one line to
51 lines of the 320 pixel wide display. One firmware measured a size,
restarted and measured the next, twice; the two passes agree within 15 µs.
"Every block" sends all blocks with DMA. "Last block without" is the adapter's
rule; in this test it also sent blocks under 1,024 bytes without DMA, which
only applies to the first row.

| `bufferPixels` | Lines per block | RAM for two buffers | Full redraw, every block with DMA | Full redraw, last block without | Animated, every block with DMA | Animated, last block without |
|---|---|---|---|---|---|---|
| 320 | 1 | 1,280 bytes | 67,183 µs (14.9 fps) | 83,841 µs (11.9 fps) | 12,945 µs (77.3 fps) | 12,782 µs (78.2 fps) |
| 640 | 2 | 2,560 bytes | 55,670 µs (18.0 fps) | 55,638 µs (18.0 fps) | 12,353 µs (81.0 fps) | 11,811 µs (84.7 fps) |
| 1,280 | 4 | 5,120 bytes | 49,906 µs (20.0 fps) | 49,880 µs (20.0 fps) | 13,069 µs (76.5 fps) | 12,320 µs (81.2 fps) |
| 2,560 | 8 | 10,240 bytes | 48,733 µs (20.5 fps) | 48,720 µs (20.5 fps) | 14,007 µs (71.4 fps) | 13,271 µs (75.4 fps) |
| 4,096 (default) | 12 | 16,384 bytes | 47,525 µs (21.0 fps) | 47,507 µs (21.0 fps) | 13,691 µs (73.0 fps) | 12,955 µs (77.2 fps) |
| 8,192 | 25 | 32,768 bytes | 46,090 µs (21.7 fps) | 46,060 µs (21.7 fps) | 12,896 µs (77.5 fps) | 12,174 µs (82.1 fps) |
| 16,384 | 51 | 65,536 bytes | 47,901 µs (20.9 fps) | 47,871 µs (20.9 fps) | 12,899 µs (77.5 fps) | 12,171 µs (82.2 fps) |

- Full redraw: each DMA transfer has a fixed cost, so small blocks are slow
  (a block of one line: 240 transfers per frame). From 8 lines per block the
  time changes little. 25 lines is the fastest; with 51 lines it is slower
  again, because nothing is sent while the first block is composed and
  nothing is composed while the last block is sent, and those two blocks are
  then 40% of the picture.
- With one line per block, a block is 640 bytes, under the limit of 1,024
  bytes that the adapter had in this test, so nothing was sent with DMA. That
  is slower (83.8 ms) than the Arduino `SPI` class without DMA (74.9 ms).
- Animated: the last-block rule saves 0.5 to 0.75 ms at every size from two
  lines up. The times do not follow the buffer size in order (11.8 to 13.3
  ms), although the changed areas fit in one block at most sizes. The cause is
  not known; it may be the same variation as between builds, here between
  starts with different memory addresses.

### Variation between builds

The frame times of two builds of the same code can differ by about 0.5 ms in
the animated mode, and the idle time takes values 128 µs apart (111, 239, 367,
495 µs were seen). The cause is not known. Compare settings inside one
firmware where a difference under 1 ms matters.

### Without PSRAM, 40 MHz (26 December 2026)

Built without `-DBOARD_HAS_PSRAM`. This is also what an ESP32-WROOM-32D should
give, because it has the same chip and no PSRAM (not measured on one).

| Adapter | Idle | Animated | Full redraw |
|---|---|---|---|
| `LovyanGFX_display.h`, two buffers, DMA | 210 µs (4,762 fps) | 12,612 µs (79.3 fps) | 46,578 µs (21.5 fps) |
| `TFT_eSPI_display.h` | 128 µs (7,813 fps) | 11,726 µs (85.3 fps) | 74,530 µs (13.4 fps) |

### Transfer buffers in PSRAM (the fault fixed in pull request #120)

Before the fix, a build with `-DBOARD_HAS_PSRAM` got its transfer buffers from
the PSRAM (addresses from `0x3F800000`), and the SPI hardware cannot send from
PSRAM with DMA. `Display` now takes them from internal RAM.

| Adapter | Transfer buffers | Idle | Animated | Full redraw |
|---|---|---|---|---|
| `LovyanGFX_display.h` | in PSRAM (before) | 144 µs (6,944 fps) | 11,008 µs (90.8 fps) | 71,482 µs (14.0 fps) |
| `LovyanGFX_display.h` | in internal RAM (after) | 147 µs (6,803 fps) | 11,932 µs (83.8 fps) | 45,630 µs (21.9 fps) |
| `TFT_eSPI_display.h` | in PSRAM (before) | 428 µs (2,336 fps) | 11,204 µs (89.3 fps) | 71,785 µs (13.9 fps) |
| `TFT_eSPI_display.h` | in internal RAM (after) | 245 µs (4,082 fps) | 11,660 µs (85.8 fps) | 73,715 µs (13.6 fps) |

- With LovyanGFX, small blocks were about 0.9 ms per frame faster when they
  were sent without DMA (the "before" row). The comment at the top of
  `drawPixels565` in `LovyanGFX_display.h` describes a possible change that
  uses this; it waits for measurements on more boards.
- The idle time is higher in builds with PSRAM enabled. The cause is not
  known.

### A framebuffer of the whole display (26 December 2026)

A test display in `../sdk-testing/025-benchmark` (`FramebufferDisplay`) sets
`Display::framebuffer` to 153,600 bytes. The stage composes each dirty area
into the framebuffer, and `drawEnd` then sends that area with LovyanGFX
without DMA. 40 MHz, PSRAM enabled.

| Configuration | Idle | Animated | Full redraw |
|---|---|---|---|
| Framebuffer in PSRAM, sent | 111 µs (9,009 fps) | 11,241 µs (89.0 fps) | 81,491 µs (12.3 fps) |
| Framebuffer in PSRAM, nothing sent | 111 µs (9,009 fps) | 8,726 µs (114.6 fps) | 49,197 µs (20.3 fps) |
| Transfer buffer in internal RAM, nothing sent | 111 µs (9,009 fps) | 9,956 µs (100.4 fps) | 45,550 µs (22.0 fps) |
| For comparison: two transfer buffers, DMA | 147 µs (6,803 fps) | 11,932 µs (83.8 fps) | 45,630 µs (21.9 fps) |

- Composing a full redraw into PSRAM takes 8% longer than into internal RAM
  (49.2 ms against 45.6 ms).
- Sending from the framebuffer adds 32.3 ms, because the area is composed
  first and sent afterwards.
- A framebuffer in internal RAM is not possible on this chip: the allocation
  of 153,600 bytes fails, because no single free block is that large.
- A framebuffer would only be faster than the transfer buffers with DMA if it
  were sent while the stage composes, for example from a task on the second
  core. That is not built.

### SPI clock at 80 MHz (26 December 2026)

| Adapter | Idle | Animated | Full redraw | Picture |
|---|---|---|---|---|
| `LovyanGFX_display.h`, two buffers, DMA | 147 µs (6,803 fps) | 11,032 µs (90.6 fps) | 42,670 µs (23.4 fps) | Garbled |
| `TFT_eSPI_display.h` | 309 µs (3,236 fps) | 10,857 µs (92.1 fps) | 58,099 µs (17.2 fps) | Not looked at |

80 MHz is not usable with this display on a breadboard. The ESP32 divides
80 MHz by a whole number, so the next clock below it is 40 MHz.

## ZX2D10GE01R-V4848, ST7701S 480x480 on a 16-bit RGB interface

ESP32-S3R8 (two cores at 240 MHz, 8 MB octal PSRAM), `espressif32@9.0.0`,
built by `../sdk-testing/026-zx2d10-display` (26 December 2026). The display
has no memory: the LCD hardware of the ESP32-S3 sends a framebuffer of 460,800
bytes in PSRAM to the display continuously, at a pixel clock of 12 MHz (46
times per second). There is no bus transfer in the frame time. A full redraw
is 230,400 pixels, three times the pixels of a 320x240 display.

| Adapter | Idle | Animated | Full redraw | Flash used |
|---|---|---|---|---|
| GFX Library for Arduino 1.7.0, stage composes into its framebuffer | 88 µs (11,364 fps) | 6,264 µs (159.6 fps) | 71,867 µs (13.9 fps) | 404,982 bytes |
| `ST7701_RGB_display.h`, stage composes into the framebuffer | 88 µs (11,364 fps) | 6,572 µs (152.2 fps) | 72,276 µs (13.8 fps) | 380,586 bytes |
| `LovyanGFX_display.h` (LovyanGFX copies each block into its framebuffer) | 88 µs (11,364 fps) | 7,004 µs (142.8 fps) | 86,571 µs (11.6 fps) | 419,859 bytes |

- The first row is the display class of
  `craftmicro-examples/ZX2D10GE01R-V4848-PIO`. It does not write the
  processor's cache to the PSRAM after an area is composed, which
  `ST7701_RGB_display.h` does in `drawEnd`; that is the 0.3 ms difference in
  the animated frame.
- LovyanGFX needs this panel's start-up commands and `pclk_active_neg = 0`
  (see the adapters README); with its own `Panel_ST7701` class the display
  shows only blue. The times are the same with both.
- With LovyanGFX the pixels are written twice (transfer buffer, then
  framebuffer), which costs 14.3 ms in a full redraw.

## Waveshare ESP32-S3-LCD-1.28-B, GC9A01 240x240 on SPI

ESP32-S3 (two cores at 240 MHz), SPI at 80 MHz, `espressif32@9.0.0`, built by
`../sdk-testing/022-gc9a01-display` (December 2026). The bus time of a full
redraw is 11.5 ms (115,200 bytes). The idle time was not recorded.

| Adapter | Animated | Full redraw | Flash used |
|---|---|---|---|
| `LovyanGFX_display.h`, two buffers, DMA | 9.5 to 9.8 ms (105 to 102 fps) | 28.5 ms (35.1 fps) | 434,403 bytes |
| `Adafruit_SPITFT_display.h`, two buffers, DMA (`-DUSE_SPI_DMA`) | 10.2 to 10.3 ms (98 to 97 fps) | 29.4 ms (34.0 fps) | 397,149 bytes |
| `LovyanGFX_display.h`, one buffer, no DMA | 9.4 to 9.8 ms (106 to 102 fps) | 37.3 ms (26.8 fps) | 434,403 bytes |
| `TFT_eSPI_display.h` | 9.2 to 9.6 ms (109 to 104 fps) | 40.9 ms (24.4 fps) | 373,093 bytes |
| `Adafruit_SPITFT_display.h`, one buffer, no DMA | 9.5 to 9.8 ms (105 to 102 fps) | 42.5 ms (23.5 fps) | 373,289 bytes |
| `GC9A01_SPI_display.h` (before it had DMA) | 9.5 to 9.8 ms (105 to 102 fps) | 42.6 ms (23.5 fps) | 365,213 bytes |

The second transfer buffer costs 8,192 bytes of RAM.

### DMA in `GC9A01_SPI_display.h` (26 December 2026)

One firmware measured both settings of the constructor argument `dma`, with a
restart between them. The build uses 391,097 bytes of flash.

| `GC9A01_SPI_display.h` | Idle | Animated | Full redraw |
|---|---|---|---|
| `dma = true` (its default): SPI driver of the ESP32 framework, two buffers, DMA | 88 µs (11,364 fps) | 10,098 µs (99.0 fps) | 29,776 µs (33.6 fps) |
| `dma = false`: Arduino `SPI` class, one buffer | 88 µs (11,364 fps) | 9,622 µs (103.9 fps) | 43,088 µs (23.2 fps) |

### How the DMA transfers are started (26 December 2026)

The SPI driver of the ESP32 framework can start a DMA transfer in two ways.
`spi_device_queue_trans` passes the transfer through a queue and reports its
end with an interrupt. `spi_device_polling_start` starts it and returns, and
`spi_device_polling_end` waits in a loop, without an interrupt. "Bus held"
means `spi_device_acquire_bus` for each area, so that the driver does not take
and release the bus for every transfer. One firmware changed the setting on
every frame in turn; the firmware did extra work per frame, so only the
differences between the rows count. Average of two passes (three for
animated).

| Setting | Animated | Full redraw |
|---|---|---|
| Queue | 10,490 µs (95.3 fps) | 30,580 µs (32.7 fps) |
| Polling | 10,462 µs (95.6 fps) | 29,996 µs (33.3 fps) |
| Queue, bus held | 10,393 µs (96.2 fps) | 30,580 µs (32.7 fps) |
| Polling, bus held (implemented in both direct adapters) | 10,390 µs (96.2 fps) | 29,894 µs (33.5 fps) |

On the ESP32-WROVER-B the same change took a full redraw from 47,382 µs
(21.1 fps) to 45,834 µs (21.8 fps), measured in two builds.

## LilyGO T-Display S3, ST7789 320x170, 8-bit parallel

ESP32-S3, `TFT_eSPI_display.h`, `espressif32@9.0.0`, SDK at `9899a91`
(26 December 2026).

| Adapter | Idle | Animated | Full redraw |
|---|---|---|---|
| `TFT_eSPI_display.h` | 135 µs (7,407 fps) | 14,553 µs (68.7 fps) | 78,799 µs (12.7 fps) |

### Vector drawing: `examples/027-shape` (30 December 2026)

The same scene and method as for the Teensy 4.1 below ("Vector drawing"):
`../sdk-testing/040-shape` environments `t-display-s3-measure` and
`t-display-s3-nodisplay` (`espressif32@9.0.0`, `-O2`), SDK at `4e02645` plus
the work of 30 December 2026 that is not committed yet. The display is
320x170, so the icon is 0.73 times the size it has on a 320x240 display. Each
build ran for 24 seconds from 4 seconds after a reset (725 and 730 renders).

| Of the renders | With the display | Pixels discarded | Difference: sending | Pixels |
|---|---|---|---|---|
| Shortest | 3,841 µs (260.3 fps) | 2,953 µs (338.6 fps) | 888 µs | 1,176 |
| Median | 13,172 µs (75.9 fps) | 7,294 µs (137.1 fps) | 5,878 µs | 7,728 |
| Mean | 13,242 µs (75.5 fps) | 7,221 µs (138.5 fps) | 6,021 µs | 8,059 |
| Longest | 25,214 µs (39.7 fps) | 12,064 µs (82.9 fps) | 13,150 µs | 18,144 |

No render was longer than a frame period of 33,333 µs, so the example held 30
frames per second. The first render after the reset draws the whole display
(54,400 pixels, the background and both icons) and took 52,174 µs (19.2 fps)
with the display.

Composing (the rasteriser and the stage) is 55% of the mean render with the
display, 77% of the shortest and 48% of the longest. Sending costs 0.73 to
0.76 µs per pixel with `TFT_eSPI_display.h` on the 8-bit parallel bus.
Composing costs 0.90 µs per pixel at the mean. The table of the Teensy 4.1
below gives 0.13 µs per pixel, but the two numbers are not for the same work:
that display is 320x240, so the icon has twice the area there, and the work
that the rasteriser does per line is divided over more pixels. With the same
scene at the same size on both boards, this board composes 5.0 times slower
than the Teensy 4.1, and 7.3 times slower for the scene of
`examples/012-benchmark`: see "Composing compared" at the end of this file,
which also gives the cause. For the scene of `examples/012-benchmark` the full
redraw in the table above agrees with that measurement: 78,799 µs minus
54,400 pixels at 0.74 µs leaves 38.5 ms for composing, and 39.2 ms was
measured with the pixels discarded.

## Teensy 4.1, ILI9341 320x240 on SPI

600 MHz, SPI at 30 MHz (the default clock of ILI9341_t3), `ILI9341_t3_display.h`
with chip select on pin 9 and no MISO wire, SDK at `c99dcf0` plus the Teensy 4
audio adapter (27 December 2026), `../sdk-testing/025-benchmark` environment
`teensy41`. The same display and wiring as the Teensy 3.6 below. The bus time
of a full redraw is 41.0 ms, so about 6.8 ms of the full redraw is rendering
and the adapter (41.4 ms on the Teensy 3.6).

| Adapter | Idle | Animated | Full redraw |
|---|---|---|---|
| `ILI9341_t3_display.h` | 30 µs (33,333 fps) | 3,926 µs (254.7 fps) | 47,782 µs (20.9 fps) |

The animated time is the mean of four runs (3,905 to 3,946 µs).

### SPI clock (27 December 2026)

The clock set with `tft.setClock` of ILI9341_t3, on a breadboard with wires of
about 10 cm. One firmware that changes the clock after each pass of the three
modes gave the times at 30, 40, 60 and 80 MHz (`-DCLOCK_SWEEP`); the 50 MHz
time and the check of the picture are from builds with one fixed clock
(`-DILI9341_T3_HZ`). Animated times are the mean of two or three runs.

| SPI clock | Idle | Animated | Full redraw | Picture |
|---|---|---|---|---|
| 30 MHz | 30 µs (33,333 fps) | 3,919 µs (255.2 fps) | 47,784 µs (20.9 fps) | Correct |
| 40 MHz | 30 µs (33,333 fps) | 3,313 µs (301.8 fps) | 37,509 µs (26.7 fps) | Correct |
| 50 MHz | 30 µs (33,333 fps) | 3,015 µs (331.7 fps) | 32,356 µs (30.9 fps) | Correct |
| 60 MHz | 30 µs (33,333 fps) | 2,702 µs (370.1 fps) | 27,233 µs (36.7 fps) | Nothing shown |
| 80 MHz | 30 µs (33,333 fps) | 2,407 µs (415.5 fps) | 22,093 µs (45.3 fps) | Not checked alone |

The Teensy sends at every one of these clocks, so the times at 60 and 80 MHz
are valid as bus times, but the display did not receive the data correctly at
60 MHz. In the sweep the display turned white after some passes and stayed
white. The limit is the display and the wiring, not the processor.

The 50 MHz build then ran for 5 to 6 hours with a correct picture.

### Vector drawing: `examples/027-shape` (30 December 2026)

The scene of `examples/027-shape`: the Craft Micro icon as a `Shape` (115
points, 69 edges of which 49 are curves) that turns and changes size in every
frame, and a small copy that does not change. SPI at 30 MHz, built with the
default optimisation of the Teensy platform (`-O2`), SDK at `4e02645` plus the
work of 30 December 2026 that is not committed yet.

`../sdk-testing/040-shape` has two builds of the scene. `teensy41-measure`
is the example with the display. `teensy41-nodisplay` uses
`Discard_display.h`, an adapter of the same size that takes the pixels and
discards them, so its render time is the time to compose a frame (the
rasteriser and the stage) without the time to send it. `ILI9341_t3_display.h`
does not use DMA, so a render with the display is composing plus sending, and
the difference between the two builds is the sending. Both print the render
time of `CRAFTMICRO_BENCHMARK` on serial, and the second also prints the
number of pixels of each render. Each build ran for 24 seconds, three cycles
of the size of the icon (725 and 731 renders). The app renders 30 times per
second, so the frames per second here are what each time would allow, not
what was displayed.

| Of the renders | With the display | Pixels discarded | Difference: sending | Pixels |
|---|---|---|---|---|
| Shortest | 2,057 µs (486.1 fps) | 792 µs (1,262.6 fps) | 1,265 µs | 2,320 |
| Median | 10,502 µs (95.2 fps) | 2,142 µs (466.9 fps) | 8,360 µs | 15,812 |
| Mean | 10,757 µs (93.0 fps) | 2,099 µs (476.4 fps) | 8,658 µs | 16,683 |
| Longest | 22,681 µs (44.1 fps) | 3,632 µs (275.3 fps) | 19,049 µs | 37,430 |

The two builds are separate runs, so a row compares renders of the same rank
(the shortest of each, and so on), not the same render. The stage redraws the
box around the icon at its old and its new place, so the number of pixels
depends on the size and the angle of the icon. The shortest and the longest
render of the build without the display were the renders with the fewest and
the most pixels.

Composing is 20% of the mean render with the display, 38% of the shortest and
16% of the longest. Sending costs 0.51 to 0.55 µs per pixel, which agrees
with the bus time of a full redraw above (0.534 µs per pixel). Composing costs
0.13 µs per pixel at the mean and 0.34 µs at the shortest render, where the
icon is small and more of its pixels are on an edge.

## Teensy 3.6, ILI9341 320x240 on SPI

180 MHz, SPI at 30 MHz (the highest clock without overclocking the bus),
`ILI9341_t3_display.h`, SDK at `9899a91` (26 December 2026). The bus time of a
full redraw is 41.0 ms.

| Adapter | Idle | Animated | Full redraw |
|---|---|---|---|
| `ILI9341_t3_display.h` | 129 µs (7,752 fps) | 9,733 µs (102.7 fps) | 82,424 µs (12.1 fps) |

## Composing compared: Teensy 4.1 and T-Display S3 (30 December 2026)

Why the T-Display S3 (ESP32-S3 at 240 MHz) composes a frame several times
slower than the Teensy 4.1 (Cortex-M7 at 600 MHz). One profiling sketch ran on
both boards: the same scenes on a `DiscardDisplay` (`Discard_display.h`) of
320x170 pixels, so nothing is sent and both boards compose the same pixels.
Both builds use `-O2` (`teensy` platform; `espressif32@9.0.0`). SDK at
`4e02645` plus the work of 30 December 2026 that is not committed yet. The
sketch is not in the repository. It measures with the cycle counter of the
processor, which was checked against `micros()` on both boards (600.00 and
240.00 million counts per second). A time is the mean of 20 renders, 240 for
`examples/027-shape` and 10 for each row of the table of objects.

### Result

The cause is the processor, not a setting or a fault in the SDK. The clock of
the ESP32-S3 is 2.5 times lower. The ESP32-S3 also needs 1.5 to 1.7 clock
cycles per instruction in the loops that were measured, and the Teensy 4.1
needs 0.5 to 0.9, while the compiled loops have about the same number of
instructions per pixel on both. The two factors together give 5.9 to 7.5 times
for the SDK's functions that handle one pixel (`to565`, `multiplyAlpha`,
`blendSpanOver888`), and the scenes are 4.5 to 7.3 times slower. The 1.5
cycles per instruction hold for loads, stores and arithmetic in registers
alike, so the cause is not the memory. The Cortex-M7 can execute two
instructions in one cycle. Why the ESP32-S3 needs more than one cycle for an
instruction that only uses registers was not found out.

### Scenes

| Scene (320x170, pixels discarded) | Teensy 4.1 | T-Display S3 | Ratio |
|---|---|---|---|
| Empty stage, whole display | 1,019 µs (981.4 fps) | 4,891 µs (204.5 fps) | 4.8 |
| Opaque `Box` over the whole display | 1,082 µs (924.2 fps) | 4,868 µs (205.4 fps) | 4.5 |
| `Box` with alpha 0.5 over the whole display | 3,401 µs (294.0 fps) | 24,487 µs (40.8 fps) | 7.2 |
| Icon of `examples/027-shape`, redrawn unchanged (17,202 pixels) | 2,184 µs (457.9 fps) | 11,129 µs (89.9 fps) | 5.1 |
| The same icon, turned by 1 degree per render (18,465 pixels) | 2,330 µs (429.2 fps) | 11,885 µs (84.1 fps) | 5.1 |
| `Box` with alpha 0.5 in the bounds of the icon (18,906 pixels) | 1,223 µs (817.7 fps) | 8,738 µs (114.4 fps) | 7.1 |
| `examples/027-shape`, 240 frames of 1/30 s (8,380 pixels on average) | 1,406 µs (711.2 fps) | 6,989 µs (143.1 fps) | 5.0 |
| `examples/012-benchmark`, full redraw | 5,400 µs (185.2 fps) | 39,157 µs (25.5 fps) | 7.3 |

The full redraw of `examples/012-benchmark` took 38,935, 39,573 and 39,157 µs
in three runs on the T-Display S3 (ratio 7.2 to 7.3). The times of the Teensy
4.1 differed by at most 2 µs between runs.

The parts of the render of the unchanged icon, from a subclass of `Shape` that
reads the cycle counter around each call (the reads add a little to the last
row):

| Part | Teensy 4.1 | T-Display S3 | Ratio |
|---|---|---|---|
| `Shape::transform` (nothing to recalculate) | 1 µs | 9 µs | |
| `Shape::beginLine`, 122 lines | 287 µs (13%) | 1,516 µs (14%) | 5.3 |
| `Shape::renderSpan`, 17,202 pixels | 1,281 µs (59%) | 5,496 µs (49%) | 4.3 |
| The rest: the stage (blending onto the line, conversion to RGB565, traverse) | 615 µs (28%) | 4,108 µs (37%) | 6.7 |

`Rasteriser::transform` of the icon (all points and pieces recalculated) takes
37 µs on the Teensy 4.1 and 167 µs on the T-Display S3.

The time that the full redraw of `examples/012-benchmark` (nothing moving)
gets shorter when one object is hidden. On the T-Display S3 these differences
changed by up to 0.3 ms between three runs, so the table gives the median and
the ratio of a small object is approximate:

| Object hidden | Pixels | Teensy 4.1 | T-Display S3 | Ratio |
|---|---|---|---|---|
| Background `Box` with a `LinearGradient` | 50,544 | 1,799 µs | 13,066 µs | 7.3 |
| `Text` | 9,000 | 597 µs | 7,411 µs | 12.4 |
| `Sprite` with `HSVFilter` | 836 | 321 µs | 2,433 µs | 7.6 |
| `Sprite` with `TintFilter` | 836 | 113 µs | 1,056 µs | 9.3 |
| `Sprite` with `ColorMaskFilter` | 836 | 56 µs | 592 µs | about 11 |
| `Sprite` with `FuzzyColorMaskFilter` | 836 | 100 µs | 711 µs | 7.1 |
| `Sprite` with `FuzzyColorMaskFilter` and `ShadeFilter` | 836 | 160 µs | 1,526 µs | 9.5 |
| `Box` with a mask | 4,200 | 253 µs | 1,577 µs | 6.2 |
| `Box` with an inverse mask | 4,900 | 339 µs | 1,957 µs | 5.8 |
| `Box` with `BumpFilter` | 1,024 | 141 µs | 852 µs | 6.0 |
| Three small sprites, together | 2,508 | 131 µs | 906 µs | 6.9 |
| Three large sprites, together | 6,105 | 243 µs | 1,807 µs | 7.4 |
| `LayeredSprite` | 768 | 39 µs | 300 µs | 7.7 |
| `Box` with alpha 0.5 | 900 | 55 µs | 375 µs | 6.8 |
| All objects hidden | | 1,021 µs | 4,901 µs | 4.8 |

`Text` has the highest ratio. Why was not investigated.

### Loops

Each loop does one thing 320 times, on arrays in internal RAM. "Instructions"
is the number of instructions of the compiled loop for one step, where it was
counted. The loops whose names start with `to565`, `multiplyAlpha` or
`blendSpanOver888` call the SDK's own functions.

| Loop, per step | Teensy 4.1: instructions | Teensy 4.1: cycles | ESP32-S3: instructions | ESP32-S3: cycles | Ratio of the times |
|---|---|---|---|---|---|
| Arithmetic in registers only | 10 | 7.08 | 9 | 13.67 | 4.8 |
| One load | 4 | 2.06 | 3 | 4.73 | 5.7 |
| One 32-bit store | 5 | 2.56 | 5 | 7.72 | 7.5 |
| One load and one store | 4 | 2.57 | 5 | 7.73 | 7.5 |
| Two multiplies | 8 | 7.08 | 7 | 12.11 | 4.3 |
| `to565` | 10 | 7.09 | 11 | 16.72 | 5.9 |
| `multiplyAlpha` | | 6.06 | | 16.71 | 6.9 |
| Blend of two pixels by an amount, written in the sketch | 18 | 12.08 | 23 | 34.61 | 7.2 |
| `blendSpanOver888`, every pixel with alpha 128 | | 16.08 | | 47.94 | 7.5 |
| `memcpy`, per 4 bytes | | 1.17 | | 4.11 | 8.8 |
| Call of a virtual function | | 8.08 | | 33.24 | 10.3 |
| 32-bit division | | 17.08 | | 21.28 | 3.1 |
| 64-bit by 32-bit division | | 123.10 | | 247.57 | 5.0 |
| Multiply to a 64-bit result | | 8.09 | | 16.73 | 5.2 |
| `float` multiply and add | | 9.05 | | 9.16 | 2.5 |
| `float` to `int` | | 14.06 | | 15.17 | 2.7 |
| `double` multiply and add | | 14.06 | | 226.98 | 40.3 |
| `floor` of a `float` | | 16.06 | | 98.40 | 15.3 |
| `sinf` | | 124.30 | | 344.37 | 6.9 |

The ESP32-S3 has no hardware for `double`, so the compiler calls library
functions for it. `floor` takes a `double`, so `floor` of a `float` is
calculated as a `double`.

### What is not the cause

- **Code that runs from flash:** the blend loop took 43.43 cycles per step
  from RAM (`IRAM_ATTR`) and 43.45 from flash.
- **PSRAM:** the display, the apps and the scenes took 76,336 bytes of
  internal RAM and 0 bytes of PSRAM. (On this board `malloc` takes a block of
  8,192 bytes or more from PSRAM and a block of 1,280 bytes from internal RAM;
  the SDK's transfer buffer is allocated from internal RAM explicitly.)
- **The optimisation level:** `-O2` on both. The ESP32 platform's default is
  `-Os`, which the builds here replace. With `-Os` the T-Display S3 is slower
  still: see the next section.
- **`double` arithmetic:** in the firmware of the ESP32-S3 the SDK calls the
  library functions for `double` only from `DisplayObject::transform` and
  `Shape::transform` (one multiplication per call), the constructor of `Font`
  and `BumpFilter::filterPixel`.
- **64-bit divisions in the rasteriser:** one drawing of the icon (121 lines)
  makes 308 of them in `beginLine` (counted on the host), which is 63 µs of
  285 µs on the Teensy 4.1 and 318 µs of 1,459 µs on the T-Display S3: 22% on
  both.

### Optimisation level on the T-Display S3: `-Os` against `-O2`

The ESP32 platform compiles with `-Os` unless the project replaces it
(`build_unflags = -Os` and `build_flags = -O2` in `platformio.ini`). The same
profiling sketch was built both ways for the T-Display S3; the flag applies to
the sketch, the SDK and the framework's sources. Each build was uploaded twice,
in turn, and the two runs of a build agree within 0.1%. Pixels are discarded,
so the time to send is not included. With `-O2` the firmware is 14,284 bytes
larger (348,821 against 334,537 bytes of flash).

| Scene (320x170, pixels discarded) | `-Os` | `-O2` | `-Os` is slower by |
|---|---|---|---|
| Empty stage, whole display | 13,432 µs (74.4 fps) | 4,895 µs (204.3 fps) | 174% |
| Opaque `Box` over the whole display | 13,149 µs (76.1 fps) | 4,871 µs (205.3 fps) | 170% |
| `Box` with alpha 0.5 over the whole display | 37,552 µs (26.6 fps) | 24,484 µs (40.8 fps) | 53% |
| Icon of `examples/027-shape`, redrawn unchanged (17,202 pixels) | 14,662 µs (68.2 fps) | 11,134 µs (89.8 fps) | 32% |
| The same icon, turned by 1 degree per render (18,465 pixels) | 15,614 µs (64.0 fps) | 11,877 µs (84.2 fps) | 31% |
| `Box` with alpha 0.5 in the bounds of the icon (18,906 pixels) | 13,329 µs (75.0 fps) | 8,730 µs (114.5 fps) | 53% |
| `examples/027-shape`, 240 frames of 1/30 s (8,380 pixels on average) | 8,826 µs (113.3 fps) | 7,014 µs (142.6 fps) | 26% |
| `examples/012-benchmark`, full redraw | 56,183 µs (17.8 fps) | 38,954 µs (25.7 fps) | 44% |

Most of the difference is one function call for every pixel that is sent.
With `-Os` the compiler does not put the code of `to565` and `to565Swapped`
into the loop of `Display::_drawLine`: it calls them as functions, once per
pixel. A function call costs 33 to 36 cycles on this processor (the loop
"Call of a virtual function" above). The empty stage takes 8,537 µs longer for
54,400 pixels, which is 38 cycles per pixel. With `-O2` the conversion is in
the loop and `_drawLine` makes no call per pixel. `alpha8bit` is also a
separate function with `-Os`.

Other parts with `-Os` against `-O2`: `blendSpanOver888` with alpha 128 on
every pixel takes 63.0 cycles per pixel against 48.0 (31% more); for one
drawing of the icon `Rasteriser::renderSpan` takes 6,509 µs against 5,445 µs
(20% more), `Rasteriser::beginLine` 1,574 µs against 1,461 µs (7% more) and
`Rasteriser::transform` 187 µs against 166 µs (13% more).

Not measured: the frame time with a display. The display library is compiled
with the same flag, so the time to send can change as well.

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

#### With a gradient background (30 December 2026)

The example now draws the icons over a `Shape` with a radial gradient
(`examples/resources/craftmicro_background.h`) in place of one stage color.
The same two builds and the same method (24 seconds from 4 seconds after the
first line on serial; 717 and 719 renders), with the SDK's uncommitted work of
that day, including `gradientRoot`.

| Of the renders | With the display | Pixels discarded | Difference: sending | Pixels |
|---|---|---|---|---|
| Shortest | 4,807 µs (208.0 fps) | 3,844 µs (260.1 fps) | 963 µs | 1,176 |
| Median | 17,161 µs (58.3 fps) | 11,370 µs (88.0 fps) | 5,791 µs | 7,676 |
| Mean | 17,447 µs (57.3 fps) | 11,483 µs (87.1 fps) | 5,964 µs | 8,060 |
| Longest | 34,380 µs (29.1 fps) | 21,261 µs (47.0 fps) | 13,119 µs | 18,144 |

22 of the 717 renders with the display were longer than a frame period of
33,333 µs (33,393 to 34,380 µs), so at the largest size of the icon the
example does not hold 30 frames per second on this board (it does with the
bands that were added later that day: "With bands"). The build printed
30.1 renders per second over the 24 seconds, because the app shortens the
wait after a late render. The first render after the reset (54,400 pixels)
took 77,541 µs (12.9 fps) with the display and 37,892 µs (26.4 fps) with the
pixels discarded. Composing takes 4,262 µs more at the mean than without the
gradient (7,221 µs before), which is 0.53 µs or 127 processor cycles for each
pixel of a dirty area. Sending is unchanged.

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
`Null_display.h`, an adapter of the same size that takes the pixels and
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

#### With a gradient background (30 December 2026)

The example now draws the icons over a `Shape` with a radial gradient
(`examples/resources/craftmicro_background.h`) in place of one stage color.
The same two builds and the same method (24 seconds from 4 seconds after the
first line on serial; 721 and 720 renders), with the SDK's uncommitted work of
that day.

| Of the renders | With the display | Pixels discarded | Difference: sending | Pixels |
|---|---|---|---|---|
| Shortest | 2,445 µs (409.0 fps) | 1,165 µs (858.4 fps) | 1,280 µs | 2,320 |
| Median | 11,917 µs (83.9 fps) | 3,865 µs (258.7 fps) | 8,052 µs | 15,017 |
| Mean | 12,489 µs (80.1 fps) | 3,917 µs (255.3 fps) | 8,572 µs | 15,969 |
| Longest | 26,704 µs (37.4 fps) | 7,494 µs (133.4 fps) | 19,210 µs | 35,800 |

No render was longer than a frame period of 33,333 µs. The first render (the
whole display, 76,800 pixels) took 52,845 µs (18.9 fps) with the display and
11,601 µs (86.2 fps) with the pixels discarded. Composing takes 1,818 µs more
at the mean than without the gradient (2,099 µs before), which is 0.11 µs or
68 processor cycles for each pixel of a dirty area. Composing is now 31% of
the mean render with the display.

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
both boards: the same scenes on a `NullDisplay` (`Null_display.h`) of
320x170 pixels, so nothing is sent and both boards compose the same pixels.
Both builds use `-O2` (`teensy` platform; `espressif32@9.0.0`). SDK as
merged in `f030df7`. The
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

## Gradients: Teensy 4.1 and T-Display S3 (30 December 2026)

Gradient fills of a vector shape (`Rasteriser`), the new `EllipticalGradient`,
and the existing gradients, on both boards. One sketch (not in the repository)
ran on both: each scene covers a `NullDisplay` of 320x170 pixels (54,400
pixels) and is redrawn whole, so nothing is sent. Both builds use `-O2`
(`teensy` platform; `espressif32@9.0.0`). A time is the mean of 20 renders,
measured with the cycle counter of the processor. The gradient has the four
stops of the background of the Craft Micro icon.

| Scene (320x170, pixels discarded) | Teensy 4.1 | T-Display S3 |
|---|---|---|
| Empty stage | 1,020 µs (980.7 fps) | 4,880 µs (204.9 fps) |
| Opaque `Box` | 1,081 µs (925.0 fps) | 4,864 µs (205.6 fps) |
| `Box` with a `LinearGradient` | 2,707 µs (369.4 fps) | 17,348 µs (57.6 fps) |
| `Box` with a `RadialGradient` | 5,570 µs (179.5 fps) | 21,788 µs (45.9 fps) |
| `Box` with an `EllipticalGradient`, turned by 30 degrees | 4,941 µs (202.4 fps) | 19,444 µs (51.4 fps) |
| Flat icon (`craftmicro_icon_flat.h`) at its own size over the stage color | 3,358 µs (297.8 fps) | 16,978 µs (58.9 fps) |
| Icon with its gradient background (`craftmicro_icon.h`), one `Shape` over the whole display | 7,472 µs (133.8 fps) | 34,126 µs (29.3 fps) |
| The same shape with one color in place of the gradient | 4,032 µs (248.0 fps) | 21,482 µs (46.5 fps) |

The radial gradient of the icon adds 3.4 ms on the Teensy 4.1 and 12.6 ms on
the T-Display S3 to the same shape with one color. A shape that covers the
display costs more than a stage color behind a smaller shape (rows 6 and 8),
because the stage blends every pixel of a shape onto the line and writes a
stage color directly.

### The square root

A radial gradient needs one square root per pixel inside its outer edge. With
`sqrtf` the scenes of the T-Display S3 took 39,187 µs (25.5 fps) for the
`RadialGradient`, 33,757 µs (29.6 fps) for the `EllipticalGradient` and
49,071 µs (20.4 fps) for the icon with its gradient. `gradientRoot`
(`graphics/GradientTable.h`) replaces it: an approximation with an error of at
most 0.44 entries of the table of 256 colors. The table above is with it.

| 320 pixels in a loop, cycles per pixel | Teensy 4.1 | T-Display S3 |
|---|---|---|
| `sqrtf` alone | 34.1 | 128.3 |
| `gradientRoot` alone | 32.0 | 40.6 |
| Radial run inside the gradient, with `sqrtf` | 51.1 | 173.6 |
| Radial run inside the gradient, with `gradientRoot` | 52.1 | 79.1 |
| The same run with no root (the table read by the square of the distance) | 37.1 | 44.9 |
| Radial run beyond the outer edge | 25.1 | 39.0 |
| Linear run inside the gradient | 6.6 | 16.2 |
| Linear run before the start | 2.6 | 4.1 |

On the Teensy 4.1 the two roots take the same time, because the processor has
an instruction for the square root. `RadialGradient` now uses the same run as
the elliptical gradient and the rasteriser. That made it 44% faster on the
T-Display S3 (39,187 to 21,788 µs) and 15% slower on the Teensy 4.1 (4,837 to
5,570 µs), where the earlier code needed one multiplication less per pixel.
The existing `LinearGradient` takes 55 cycles per pixel more than an opaque
`Box` on the T-Display S3, where the linear run of `GradientTable.h` takes 16;
`LinearGradient` was not changed.

## The logo: Teensy 4.1 and T-Display S3 (30 December 2026)

The Craft Micro logo as a `Shape`: 254 edges, of which 205 are curves, where
the icon of `examples/027-shape` has 69. `RASTERISER.md` ("The logo") has the
times of the logo at five simplification tolerances, from a timing sketch on a
`NullDisplay` of 320x240 pixels; the tolerance changes the time of a render by
5% at most.

`../sdk-testing/041-logo` draws `examples/resources/craftmicro_logo.h`
(tolerance 0.1 pixel) over `examples/resources/craftmicro_background.h` (a
rectangle with a radial gradient). The logo turns once in 18 seconds and its
scale goes between 0.3 and 1.0 of the size that fits the stage in a cycle of
8 seconds, as the icon of `examples/027-shape` does. The `-measure` and
`-nodisplay` environments are as in `../sdk-testing/040-shape`, and the method
is the same (24 seconds from 4 seconds after the first line on serial, about
720 renders per build). `-O2` on both boards, SDK with the uncommitted work of
that day.

Teensy 4.1, ILI9341 320x240 on SPI at 30 MHz:

| Of the renders | With the display | Pixels discarded | Difference: sending | Pixels |
|---|---|---|---|---|
| Shortest | 2,811 µs (355.7 fps) | 1,766 µs (566.3 fps) | 1,045 µs | 1,914 |
| Median | 10,508 µs (95.2 fps) | 4,329 µs (231.0 fps) | 6,179 µs | 11,420 |
| Mean | 10,778 µs (92.8 fps) | 4,333 µs (230.8 fps) | 6,445 µs | 11,981 |
| Longest | 21,442 µs (46.6 fps) | 7,411 µs (134.9 fps) | 14,031 µs | 26,208 |

T-Display S3, ST7789 320x170, 8-bit parallel:

| Of the renders | With the display | Pixels discarded | Difference: sending | Pixels |
|---|---|---|---|---|
| Shortest | 7,446 µs (134.3 fps) | 6,715 µs (148.9 fps) | 731 µs | 960 |
| Median | 18,654 µs (53.6 fps) | 14,299 µs (69.9 fps) | 4,355 µs | 5,772 |
| Mean | 18,877 µs (53.0 fps) | 14,420 µs (69.3 fps) | 4,457 µs | 6,051 |
| Longest | 32,858 µs (30.4 fps) | 23,292 µs (42.9 fps) | 9,566 µs | 13,248 |

No render was longer than a frame period of 33,333 µs on either board. The
first render (the whole display) took 53,327 µs (18.8 fps) on the Teensy 4.1
and 80,399 µs (12.4 fps) on the T-Display S3 with the display, and 12,086 µs
(82.7 fps) and 40,889 µs (24.5 fps) with the pixels discarded.

Composing is 40% of the mean render on the Teensy 4.1 and 76% on the
T-Display S3. Per pixel of a dirty area it costs 0.36 µs on the Teensy 4.1
and 2.4 µs on the T-Display S3; the icon over the same background costs 0.25
µs and 1.4 µs. The logo sends fewer pixels than the icon, because its
bounding box is smaller. Why a pixel costs more was not measured; the logo
has up to 30 edges on one line.

## With bands: the logo and the icons on both boards (30 December 2026)

A `Shape` that changes is now redrawn in up to 8 horizontal bands that follow
its outline, and no longer in its whole bounding box (`RASTERISER.md`,
"Bands"). The same projects, environments and method as in the sections
before (`../sdk-testing/041-logo` and `../sdk-testing/040-shape`; 24 seconds
from 4 seconds after the first line on serial, 717 to 720 renders per build;
`-O2`). "Box" is the measurement from those sections, made earlier that day
without the bands. The two are separate builds, and the times of two builds
for an ESP32 differ by up to about 500 µs without a change of the code.

The logo (`041-logo`), Teensy 4.1:

| Of the renders | With the display, box | With the display, bands | Pixels discarded, box | Pixels discarded, bands | Pixels, box | Pixels, bands |
|---|---|---|---|---|---|---|
| Shortest | 2,811 µs (355.7 fps) | 2,676 µs (373.7 fps) | 1,766 µs (566.3 fps) | 1,772 µs (564.3 fps) | 1,914 | 1,516 |
| Median | 10,508 µs (95.2 fps) | 7,621 µs (131.2 fps) | 4,329 µs (231.0 fps) | 3,798 µs (263.3 fps) | 11,420 | 6,903 |
| Mean | 10,778 µs (92.8 fps) | 8,146 µs (122.8 fps) | 4,333 µs (230.8 fps) | 3,873 µs (258.2 fps) | 11,981 | 7,906 |
| Longest | 21,442 µs (46.6 fps) | 17,713 µs (56.5 fps) | 7,411 µs (134.9 fps) | 7,192 µs (139.0 fps) | 26,208 | 19,418 |

The logo (`041-logo`), T-Display S3:

| Of the renders | With the display, box | With the display, bands | Pixels discarded, box | Pixels discarded, bands | Pixels, box | Pixels, bands |
|---|---|---|---|---|---|---|
| Shortest | 7,446 µs (134.3 fps) | 7,532 µs (132.8 fps) | 6,715 µs (148.9 fps) | 6,759 µs (148.0 fps) | 960 | 960 |
| Median | 18,654 µs (53.6 fps) | 15,761 µs (63.4 fps) | 14,299 µs (69.9 fps) | 13,179 µs (75.9 fps) | 5,772 | 3,518 |
| Mean | 18,877 µs (53.0 fps) | 16,479 µs (60.7 fps) | 14,420 µs (69.3 fps) | 13,438 µs (74.4 fps) | 6,051 | 4,132 |
| Longest | 32,858 µs (30.4 fps) | 27,421 µs (36.5 fps) | 23,292 µs (42.9 fps) | 20,930 µs (47.8 fps) | 13,248 | 9,190 |

The icons of `examples/027-shape` (`040-shape`), Teensy 4.1:

| Of the renders | With the display, box | With the display, bands | Pixels discarded, box | Pixels discarded, bands | Pixels, box | Pixels, bands |
|---|---|---|---|---|---|---|
| Shortest | 2,445 µs (409.0 fps) | 2,471 µs (404.7 fps) | 1,165 µs (858.4 fps) | 1,191 µs (839.6 fps) | 2,320 | 2,320 |
| Median | 11,917 µs (83.9 fps) | 10,191 µs (98.1 fps) | 3,865 µs (258.7 fps) | 3,583 µs (279.1 fps) | 15,017 | 12,255 |
| Mean | 12,489 µs (80.1 fps) | 10,853 µs (92.1 fps) | 3,917 µs (255.3 fps) | 3,610 µs (277.0 fps) | 15,969 | 13,443 |
| Longest | 26,704 µs (37.4 fps) | 21,505 µs (46.5 fps) | 7,494 µs (133.4 fps) | 6,466 µs (154.7 fps) | 35,800 | 28,064 |

The icons of `examples/027-shape` (`040-shape`), T-Display S3:

| Of the renders | With the display, box | With the display, bands | Pixels discarded, box | Pixels discarded, bands | Pixels, box | Pixels, bands |
|---|---|---|---|---|---|---|
| Shortest | 4,807 µs (208.0 fps) | 4,848 µs (206.3 fps) | 3,844 µs (260.1 fps) | 3,844 µs (260.1 fps) | 1,176 | 1,176 |
| Median | 17,161 µs (58.3 fps) | 15,203 µs (65.8 fps) | 11,370 µs (88.0 fps) | 10,677 µs (93.7 fps) | 7,676 | 6,121 |
| Mean | 17,447 µs (57.3 fps) | 15,893 µs (62.9 fps) | 11,483 µs (87.1 fps) | 10,850 µs (92.2 fps) | 8,060 | 6,816 |
| Longest | 34,380 µs (29.1 fps) | 29,641 µs (33.7 fps) | 21,261 µs (47.0 fps) | 18,969 µs (52.7 fps) | 18,144 | 14,707 |

Mean of the renders, bands against box:

| Scene | Board | With the display | Pixels discarded (composing) | Pixels | Difference: sending |
|---|---|---|---|---|---|
| Logo | Teensy 4.1 | -24% (92.8 to 122.8 fps) | -11% | -34% | 6,445 to 4,273 µs |
| Logo | T-Display S3 | -13% (53.0 to 60.7 fps) | -7% | -32% | 4,457 to 3,041 µs |
| Icons | Teensy 4.1 | -13% (80.1 to 92.1 fps) | -8% | -16% | 8,572 to 7,243 µs |
| Icons | T-Display S3 | -9% (57.3 to 62.9 fps) | -5% | -15% | 5,964 to 5,043 µs |

With the display, no render of either scene was longer than a frame period of
33,333 µs on either board. The icons on the T-Display S3 had 22 of 717
renders over a frame period with the box, and their longest render is now
29,641 µs (33.7 fps).

The gain is larger for the logo, which fills less of its box than the icon
does. It is larger on the Teensy 4.1 than on the T-Display S3, because the
Teensy spends more of a render on sending, and the time to send is in
proportion to the pixels. Composing falls less than the pixels: the
rasteriser's work for the edges of each line does not depend on the width of
an area. The shortest renders change by less than the variation between
builds: near its smallest size a drawing has fewer than 2,048 pixels in its
box, and a shape of that size gives no bands.

## The fixed cost of a dirty area (30 December 2026)

A timing sketch (not kept) with 8 boxes of 8x8 pixels that are too far apart
for the stage to merge their areas, and one box of 64x8 pixels. Each render
changes the color of the 8 small boxes (8 dirty areas of 64 pixels) or of the
wide box (1 dirty area of 512 pixels), so both send 512 pixels. A seventh of
the difference is the fixed cost of one more area. The same firmware renders
to the display and to a `NullDisplay`; behind the boxes is the stage color or
a `Shape` with the radial gradient of `examples/resources/craftmicro_background.h`.
Mean of 200 renders, `-O2`, `CRAFTMICRO_DIRTY_AREAS` 8.

| Board | Behind the boxes | 8 areas, display | 1 area, display | 8 areas, no display | 1 area, no display | One area, with display | Of that, in the stage |
|---|---|---|---|---|---|---|---|
| Teensy 4.1, ILI9341 on SPI at 30 MHz | Stage color | 400.1 µs (2,499 fps) | 303.8 µs (3,292 fps) | 71.7 µs (13,947 fps) | 26.0 µs (38,462 fps) | 13.8 µs | 6.5 µs |
| Teensy 4.1, ILI9341 on SPI at 30 MHz | Gradient `Shape` | 467.7 µs (2,138 fps) | 313.5 µs (3,190 fps) | 139.2 µs (7,184 fps) | 35.7 µs (28,011 fps) | 22.0 µs | 14.8 µs |
| T-Display S3, ST7789, 8-bit parallel | Stage color | 736.5 µs (1,358 fps) | 493.3 µs (2,027 fps) | 317.4 µs (3,151 fps) | 115.5 µs (8,658 fps) | 34.7 µs | 28.8 µs |
| T-Display S3, ST7789, 8-bit parallel | Gradient `Shape` | 994.3 µs (1,006 fps) | 533.5 µs (1,874 fps) | 565.4 µs (1,769 fps) | 152.7 µs (6,549 fps) | 65.8 µs | 59.0 µs |

The display's part of one area (the window commands, `drawBegin` and
`drawEnd`) is 6 to 7 µs on both boards. The larger part is in the stage: for
each area it goes through the display list and starts every object in the
area, and a `Shape` that is drawn from a line below its top goes through its
pieces from the first one. With the display, one pixel more in an area cost
0.55 µs on the Teensy 4.1 and 0.81 µs on the T-Display S3 in this sketch, so
one area costs as much as 25 to 40 pixels on the Teensy 4.1 and 43 to 81
pixels on the T-Display S3. `CRAFTMICRO_DIRTY_MERGE_PIXELS` is 128.

With `CRAFTMICRO_DIRTY_AREAS` at 16 the host benchmark gives the same pixels
and the same areas per frame in every row, because no frame of its scenes
has more than 8 areas.

## Quality settings of a `Shape` (30 December 2026)

Plan step 9 of `RASTERISER.md` ("Quality settings" there has the
conclusions). Three settings of the prototype were timed: no antialiasing
(`Shape::antialias(false)`), curves drawn with straight parts that are within
1/4 or 1/2 pixel of the curve instead of 1/32 (`Shape::curveTolerance(8)` and
`(16)`), and a radial gradient with one color for each square of 2x2 or 4x4
pixels (`Shape::gradientBlock(1)` and `(2)`). All builds use `-O2`.

These are times of the prototype, in which curves were within 1/32 pixel.
Of its settings the SDK kept one, as `Shape::antialias(Antialias)`;
`curveTolerance`, `gradientBlock` and `antialiasAtRest` were removed and
curves are now within a fixed 1/8 pixel. "After the decision" at the end of
this section has the times of the code as it is.

### Composing only

A timing sketch (not kept) with a display that discards the pixels
(`Null_display.h`, 320x170 on both boards, so both compose the same pixels):
the logo (254 edges) or the flat icon (69 edges) over the background `Shape`
with a radial gradient. The shape turns by 3 degrees per render for 120
renders. One firmware runs every setting, in two passes in opposite order;
the tables give the mean of the two passes, which differed by at most 0.1% on
the Teensy 4.1 and 1.8% on the T-Display S3. The sizes are parts of the size
of the drawing: 0.63 is the largest that fits 170 lines at every angle. A
percentage is of the time at full quality. The settings do not change the
number of pixels.

### Teensy 4.1, composing only

| Scene | Pixels per render | Full quality | No antialiasing | Curves within 1/4 pixel | Curves within 1/2 pixel | Gradient in squares of 2x2 | Gradient in squares of 4x4 | No antialiasing, gradient 2x2 | All: no antialiasing, 1/2 pixel, 4x4 |
|---|---|---|---|---|---|---|---|---|---|
| Logo, 0.19 of its size, turning | 1,216 | 1,367 µs (731.5 fps) | 953 µs (1,049.3 fps), 70% | 1,207 µs (828.5 fps), 88% | 1,186 µs (843.2 fps), 87% | 1,342 µs (745.4 fps), 98% | 1,305 µs (766.3 fps), 95% | 927 µs (1,078.7 fps), 68% | 834 µs (1,199.0 fps), 61% |
| Logo, 0.63 of its size, turning | 8,418 | 4,177 µs (239.4 fps) | 2,779 µs (359.8 fps), 67% | 3,806 µs (262.7 fps), 91% | 3,738 µs (267.5 fps), 89% | 3,990 µs (250.6 fps), 96% | 3,735 µs (267.7 fps), 89% | 2,591 µs (386.0 fps), 62% | 2,173 µs (460.2 fps), 52% |
| Logo, turning, size as in the example (0.19 to 0.63) | 4,340 | 2,746 µs (364.2 fps) | 1,833 µs (545.6 fps), 67% | 2,474 µs (404.2 fps), 90% | 2,426 µs (412.2 fps), 88% | 2,650 µs (377.4 fps), 97% | 2,519 µs (397.0 fps), 92% | 1,738 µs (575.4 fps), 63% | 1,495 µs (668.9 fps), 54% |
| Icon, 0.19 of its size, turning | 1,171 | 784 µs (1,275.5 fps) | 512 µs (1,953.1 fps), 65% | 733 µs (1,364.3 fps), 93% | 732 µs (1,366.1 fps), 93% | 759 µs (1,317.5 fps), 97% | 724 µs (1,381.2 fps), 92% | 487 µs (2,053.4 fps), 62% | 434 µs (2,304.1 fps), 55% |
| Icon, 0.63 of its size, turning | 10,325 | 3,145 µs (318.0 fps) | 2,286 µs (437.4 fps), 73% | 3,041 µs (328.8 fps), 97% | 3,025 µs (330.6 fps), 96% | 2,912 µs (343.4 fps), 93% | 2,598 µs (384.9 fps), 83% | 2,053 µs (487.1 fps), 65% | 1,686 µs (593.1 fps), 54% |
| Icon, turning, size as in the example | 5,224 | 1,909 µs (523.8 fps) | 1,343 µs (744.6 fps), 70% | 1,834 µs (545.3 fps), 96% | 1,820 µs (549.5 fps), 95% | 1,793 µs (557.7 fps), 94% | 1,634 µs (612.0 fps), 86% | 1,227 µs (815.0 fps), 64% | 1,031 µs (969.9 fps), 54% |
| Whole display redrawn: the background alone | 54,400 | 6,714 µs (148.9 fps) | 6,638 µs (150.6 fps), 99% | 6,714 µs (148.9 fps), 100% | 6,714 µs (148.9 fps), 100% | 5,479 µs (182.5 fps), 82% | 3,802 µs (263.0 fps), 57% | 5,372 µs (186.2 fps), 80% | 3,695 µs (270.6 fps), 55% |
| Whole display redrawn: the background and the icon at 0.63 | 54,400 | 8,304 µs (120.4 fps) | 7,399 µs (135.2 fps), 89% | 8,203 µs (121.9 fps), 99% | 8,186 µs (122.2 fps), 99% | 7,069 µs (141.5 fps), 85% | 5,392 µs (185.5 fps), 65% | 6,133 µs (163.1 fps), 74% | 4,405 µs (227.0 fps), 53% |

The longest render of the rows with the size of the example:

| Scene | Full quality | No antialiasing | Curves within 1/4 pixel | Curves within 1/2 pixel | Gradient in squares of 2x2 | Gradient in squares of 4x4 | No antialiasing, gradient 2x2 | All: no antialiasing, 1/2 pixel, 4x4 |
|---|---|---|---|---|---|---|---|---|
| Logo, turning, size as in the example (0.19 to 0.63) | 4,351 µs (229.8 fps) | 2,971 µs (336.6 fps), 68% | 3,989 µs (250.7 fps), 92% | 3,919 µs (255.2 fps), 90% | 4,150 µs (241.0 fps), 95% | 3,874 µs (258.1 fps), 89% | 2,770 µs (361.0 fps), 64% | 2,322 µs (430.7 fps), 53% |
| Icon, turning, size as in the example | 3,171 µs (315.4 fps) | 2,321 µs (430.8 fps), 73% | 3,070 µs (325.7 fps), 97% | 3,054 µs (327.4 fps), 96% | 2,946 µs (339.4 fps), 93% | 2,638 µs (379.1 fps), 83% | 2,094 µs (477.6 fps), 66% | 1,731 µs (577.7 fps), 55% |

### T-Display S3, composing only

| Scene | Pixels per render | Full quality | No antialiasing | Curves within 1/4 pixel | Curves within 1/2 pixel | Gradient in squares of 2x2 | Gradient in squares of 4x4 | No antialiasing, gradient 2x2 | All: no antialiasing, 1/2 pixel, 4x4 |
|---|---|---|---|---|---|---|---|---|---|
| Logo, 0.19 of its size, turning | 1,216 | 7,114 µs (140.6 fps) | 5,400 µs (185.2 fps), 76% | 6,377 µs (156.8 fps), 90% | 6,294 µs (158.9 fps), 88% | 6,998 µs (142.9 fps), 98% | 6,864 µs (145.7 fps), 96% | 5,274 µs (189.6 fps), 74% | 4,871 µs (205.3 fps), 68% |
| Logo, 0.63 of its size, turning | 8,418 | 19,619 µs (51.0 fps) | 14,374 µs (69.6 fps), 73% | 17,974 µs (55.6 fps), 92% | 17,722 µs (56.4 fps), 90% | 18,879 µs (53.0 fps), 96% | 17,934 µs (55.8 fps), 91% | 13,600 µs (73.5 fps), 69% | 11,832 µs (84.5 fps), 60% |
| Logo, turning, size as in the example (0.19 to 0.63) | 4,340 | 13,387 µs (74.7 fps) | 9,825 µs (101.8 fps), 73% | 12,158 µs (82.3 fps), 91% | 11,966 µs (83.6 fps), 89% | 12,953 µs (77.2 fps), 97% | 12,464 µs (80.2 fps), 93% | 9,376 µs (106.7 fps), 70% | 8,329 µs (120.1 fps), 62% |
| Icon, 0.19 of its size, turning | 1,171 | 3,596 µs (278.1 fps) | 2,562 µs (390.2 fps), 71% | 3,376 µs (296.3 fps), 94% | 3,360 µs (297.7 fps), 93% | 3,476 µs (287.7 fps), 97% | 3,348 µs (298.6 fps), 93% | 2,441 µs (409.7 fps), 68% | 2,216 µs (451.4 fps), 62% |
| Icon, 0.63 of its size, turning | 10,325 | 14,632 µs (68.3 fps) | 11,450 µs (87.3 fps), 78% | 14,195 µs (70.4 fps), 97% | 14,128 µs (70.8 fps), 97% | 13,554 µs (73.8 fps), 93% | 12,398 µs (80.7 fps), 85% | 10,355 µs (96.6 fps), 71% | 8,938 µs (111.9 fps), 61% |
| Icon, turning, size as in the example | 5,224 | 8,888 µs (112.5 fps) | 6,752 µs (148.1 fps), 76% | 8,566 µs (116.7 fps), 96% | 8,496 µs (117.7 fps), 96% | 8,356 µs (119.7 fps), 94% | 7,756 µs (128.9 fps), 87% | 6,207 µs (161.1 fps), 70% | 5,448 µs (183.6 fps), 61% |
| Whole display redrawn: the background alone | 54,400 | 30,222 µs (33.1 fps) | 29,878 µs (33.5 fps), 99% | 30,232 µs (33.1 fps), 100% | 30,238 µs (33.1 fps), 100% | 24,418 µs (41.0 fps), 81% | 18,260 µs (54.8 fps), 60% | 24,016 µs (41.6 fps), 79% | 17,839 µs (56.1 fps), 59% |
| Whole display redrawn: the background and the icon at 0.63 | 54,400 | 38,186 µs (26.2 fps) | 34,664 µs (28.8 fps), 91% | 37,722 µs (26.5 fps), 99% | 37,658 µs (26.6 fps), 99% | 32,388 µs (30.9 fps), 85% | 26,201 µs (38.2 fps), 69% | 28,719 µs (34.8 fps), 75% | 22,352 µs (44.7 fps), 59% |

The longest render of the rows with the size of the example:

| Scene | Full quality | No antialiasing | Curves within 1/4 pixel | Curves within 1/2 pixel | Gradient in squares of 2x2 | Gradient in squares of 4x4 | No antialiasing, gradient 2x2 | All: no antialiasing, 1/2 pixel, 4x4 |
|---|---|---|---|---|---|---|---|---|
| Logo, turning, size as in the example (0.19 to 0.63) | 20,369 µs (49.1 fps) | 15,273 µs (65.5 fps), 75% | 18,797 µs (53.2 fps), 92% | 18,518 µs (54.0 fps), 91% | 19,481 µs (51.3 fps), 96% | 18,472 µs (54.1 fps), 91% | 14,361 µs (69.6 fps), 71% | 12,446 µs (80.3 fps), 61% |
| Icon, turning, size as in the example | 14,694 µs (68.1 fps) | 11,589 µs (86.3 fps), 79% | 14,229 µs (70.3 fps), 97% | 14,185 µs (70.5 fps), 97% | 13,641 µs (73.3 fps), 93% | 12,443 µs (80.4 fps), 85% | 10,539 µs (94.9 fps), 72% | 9,161 µs (109.2 fps), 62% |

The settings for curves and for the gradient change nothing in a row whose
scene has no such part: the curve tolerance does not change the time of the
background alone, and the antialiasing changes it by 1% (the background is a
rectangle with 4 edges).

### With the display

`../sdk-testing/041-logo`, environments `teensy41-quality` and
`t-display-s3-quality`: the logo over the gradient background, with each
setting for 12 seconds. In every setting the logo makes the same movements:
3 seconds of turning and changing size as in the example, then 1 second at
rest, three times. "Mean" and "longest" are of the renders that draw
(about 270 per setting); a render at rest that draws nothing takes 5 to 8 µs
on the Teensy 4.1 and 65 to 85 µs on the T-Display S3. The first render
after a change of setting is left out, because a change of the gradient
setting redraws the whole display. Each setting was captured two or three
times; the means differed by at most 0.2%.

| Board | Setting | Mean | Longest | The last render that draws before each of the three rests |
|---|---|---|---|---|
| Teensy 4.1, ILI9341 320x240 on SPI | 1: full quality | 8,367 µs (119.5 fps) | 14,848 µs (67.3 fps) | 12,139 µs (82.4 fps), 2,879 µs (347.3 fps), 11,788 µs (84.8 fps) |
| Teensy 4.1, ILI9341 320x240 on SPI | 2: no antialiasing | 7,071 µs (141.4 fps), 85% | 12,966 µs (77.1 fps), 87% | 10,403 µs (96.1 fps), 2,294 µs (435.9 fps), 10,103 µs (99.0 fps) |
| Teensy 4.1, ILI9341 320x240 on SPI | 3: no antialiasing while the logo moves, antialiasing at rest | 7,090 µs (141.0 fps), 85% | 12,966 µs (77.1 fps), 87% | 11,884 µs (84.1 fps), 2,672 µs (374.3 fps), 11,611 µs (86.1 fps) |
| Teensy 4.1, ILI9341 320x240 on SPI | 4: as 3, and curves within 1/4 pixel, and the gradient in squares of 2x2 | 6,789 µs (147.3 fps), 81% | 12,425 µs (80.5 fps), 84% | 11,200 µs (89.3 fps), 2,423 µs (412.7 fps), 10,884 µs (91.9 fps) |
| T-Display S3, ST7789 320x170, 8-bit parallel | 1: full quality | 16,751 µs (59.7 fps) | 25,802 µs (38.8 fps) | 22,478 µs (44.5 fps), 8,606 µs (116.2 fps), 22,125 µs (45.2 fps) |
| T-Display S3, ST7789 320x170, 8-bit parallel | 2: no antialiasing | 13,244 µs (75.5 fps), 79% | 20,377 µs (49.1 fps), 79% | 17,561 µs (56.9 fps), 7,016 µs (142.5 fps), 17,482 µs (57.2 fps) |
| T-Display S3, ST7789 320x170, 8-bit parallel | 3: no antialiasing while the logo moves, antialiasing at rest | 13,298 µs (75.2 fps), 79% | 21,634 µs (46.2 fps), 84% | 21,634 µs (46.2 fps), 7,819 µs (127.9 fps), 21,184 µs (47.2 fps) |
| T-Display S3, ST7789 320x170, 8-bit parallel | 4: as 3, and curves within 1/4 pixel, and the gradient in squares of 2x2 | 12,392 µs (80.7 fps), 74% | 19,429 µs (51.5 fps), 75% | 19,429 µs (51.5 fps), 7,003 µs (142.8 fps), 18,961 µs (52.7 fps) |

In settings 3 and 4 the last render before a rest is the one that draws the
logo again with antialiasing after it has stopped. In setting 3 it takes
nearly as long as the last render of setting 1 at the same place (the render
of setting 1 also redraws where the logo was before its last movement), and
on the T-Display S3 it is the longest render of setting 3. In settings 3 and
4 there are 3 more renders that draw than in settings 1 and 2: one after
each stop.

### Curves within 1/16 and 1/8 pixel

Measured after the tables above, with the same two sketches and a build of
its own, so the times at full quality differ a little from those tables.
Composing only (the timing sketch, mean of the two passes, which differed by
at most 0.1% on the Teensy 4.1 and 1.7% on the T-Display S3):

| Board | Scene | 1/32 pixel (as now) | 1/16 pixel | 1/8 pixel | 1/4 pixel | 1/2 pixel |
|---|---|---|---|---|---|---|
| Teensy 4.1 | Logo, 0.19 of its size | 1,368 µs (731.0 fps) | 1,296 µs (771.6 fps), 95% | 1,241 µs (805.8 fps), 91% | 1,207 µs (828.5 fps), 88% | 1,186 µs (843.2 fps), 87% |
| Teensy 4.1 | Logo, 0.63 of its size | 4,178 µs (239.3 fps) | 4,022 µs (248.6 fps), 96% | 3,900 µs (256.4 fps), 93% | 3,807 µs (262.7 fps), 91% | 3,738 µs (267.5 fps), 89% |
| Teensy 4.1 | Logo, size as in the example | 2,746 µs (364.2 fps) | 2,631 µs (380.1 fps), 96% | 2,540 µs (393.7 fps), 92% | 2,474 µs (404.2 fps), 90% | 2,426 µs (412.2 fps), 88% |
| Teensy 4.1 | Icon, 0.19 of its size | 784 µs (1,275.5 fps) | 759 µs (1,317.5 fps), 97% | 749 µs (1,335.1 fps), 96% | 733 µs (1,364.3 fps), 93% | 732 µs (1,366.1 fps), 93% |
| Teensy 4.1 | Icon, 0.63 of its size | 3,145 µs (318.0 fps) | 3,097 µs (322.9 fps), 98% | 3,070 µs (325.7 fps), 98% | 3,041 µs (328.8 fps), 97% | 3,026 µs (330.5 fps), 96% |
| Teensy 4.1 | Icon, size as in the example | 1,909 µs (523.8 fps) | 1,877 µs (532.8 fps), 98% | 1,853 µs (539.7 fps), 97% | 1,834 µs (545.3 fps), 96% | 1,820 µs (549.3 fps), 95% |
| T-Display S3 | Logo, 0.19 of its size | 7,110 µs (140.6 fps) | 6,764 µs (147.8 fps), 95% | 6,516 µs (153.5 fps), 92% | 6,376 µs (156.8 fps), 90% | 6,286 µs (159.1 fps), 88% |
| T-Display S3 | Logo, 0.63 of its size | 19,575 µs (51.1 fps) | 18,876 µs (53.0 fps), 96% | 18,324 µs (54.6 fps), 94% | 17,932 µs (55.8 fps), 92% | 17,646 µs (56.7 fps), 90% |
| T-Display S3 | Logo, size as in the example | 13,284 µs (75.3 fps) | 12,816 µs (78.0 fps), 96% | 12,402 µs (80.6 fps), 93% | 12,124 µs (82.5 fps), 91% | 11,922 µs (83.9 fps), 90% |
| T-Display S3 | Icon, 0.19 of its size | 3,598 µs (278.0 fps) | 3,484 µs (287.1 fps), 97% | 3,427 µs (291.8 fps), 95% | 3,368 µs (296.9 fps), 94% | 3,359 µs (297.7 fps), 93% |
| T-Display S3 | Icon, 0.63 of its size | 14,590 µs (68.5 fps) | 14,378 µs (69.6 fps), 99% | 14,262 µs (70.1 fps), 98% | 14,142 µs (70.7 fps), 97% | 14,074 µs (71.1 fps), 96% |
| T-Display S3 | Icon, size as in the example | 8,843 µs (113.1 fps) | 8,702 µs (114.9 fps), 98% | 8,602 µs (116.3 fps), 97% | 8,520 µs (117.4 fps), 96% | 8,462 µs (118.2 fps), 96% |

With the display (`../sdk-testing/041-logo`, the `-quality` environments,
which now have a setting 5: full quality with curves within 1/8 pixel; the
logo, about 270 renders that draw per setting, each setting captured two or
three times):

| Board | Curves within | Mean | Longest |
|---|---|---|---|
| Teensy 4.1, ILI9341 320x240 on SPI | 1/32 pixel (as now) | 8,365 µs (119.5 fps) | 14,847 µs (67.4 fps) |
| Teensy 4.1, ILI9341 320x240 on SPI | 1/8 pixel | 8,110 µs (123.3 fps), 97.0% | 14,511 µs (68.9 fps), 97.7% |
| T-Display S3, ST7789 320x170, 8-bit parallel | 1/32 pixel (as now) | 16,771 µs (59.6 fps) | 25,695 µs (38.9 fps) |
| T-Display S3, ST7789 320x170, 8-bit parallel | 1/8 pixel | 15,814 µs (63.2 fps), 94.3% | 24,599 µs (40.7 fps), 95.7% |

### After the decision

The code as it is after step 9: `Shape::antialias` with three settings, and
curves within a fixed 1/8 pixel. `../sdk-testing/041-logo`, environments
`teensy41-quality` and `t-display-s3-quality`: the logo over the background
with a radial gradient, moving for 3 seconds and at rest for 1 second, 12
seconds per setting. Mean and longest of the renders that draw (270 per
setting, 273 for `atRest`, each setting captured two or three times; the
T-Display S3's means differed by at most 0.3% between captures):

| Board | `Antialias::always` | `Antialias::none` | `Antialias::atRest` |
|---|---|---|---|
| Teensy 4.1, ILI9341 320x240 on SPI: mean | 8,077 µs (123.8 fps) | 7,016 µs (142.5 fps), 86.9% | 7,033 µs (142.2 fps), 87.1% |
| Teensy 4.1: longest | 14,455 µs (69.2 fps) | 12,892 µs (77.6 fps) | 12,893 µs (77.6 fps) |
| Teensy 4.1: the first render at rest | not a separate render | not a separate render | 11,529 µs (86.7 fps) |
| T-Display S3, ST7789 320x170, 8-bit parallel: mean | 15,849 µs (63.1 fps) | 12,940 µs (77.3 fps), 81.6% | 12,978 µs (77.1 fps), 81.9% |
| T-Display S3: longest | 24,514 µs (40.8 fps) | 20,030 µs (49.9 fps) | 20,557 µs (48.6 fps) |
| T-Display S3: the first render at rest | not a separate render | not a separate render | 20,557 µs (48.6 fps) |

With `atRest` the first render at rest draws the whole logo again with
antialiasing, where the two other settings draw nothing. On the T-Display S3
it is the longest render of that setting.

## Conversion to RGB565 (30 December 2026)

Plan step 10 of `RASTERISER.md`. `Display::_drawLine` converts every pixel
that is sent from 32 bits to RGB565, until this day with `to565` or
`to565Swapped` in a loop of its own. It now calls `convertSpan565` or
`convertSpan565Swapped` (`graphics/src/Color565.cpp`), which give the same
values. All builds use `-O2` unless a table says otherwise.

### The loop alone

A sketch (not kept) with each conversion as a function that is not inline,
called for a run of 320 pixels in internal RAM, 200 times, and measured with
the cycle counter. The sketch ran everything twice; the two passes differed
by at most 0.1% on the Teensy 4.1 (the table gives their mean) and 0.8% on
the T-Display S3 (the table gives the second pass, because a part of the
first was lost on the serial port). A percentage is of the time of the
conversion as it was. Every conversion gave the same pixels as the one as it
was, on both boards.

| Byte order | Conversion | Teensy 4.1: cycles per pixel | ESP32-S3: cycles per pixel |
|---|---|---|---|
| Low byte first | As before: one pixel per pass, three shifts and masks | 9.08 (100%) | 16.62 (100%) |
| Low byte first | As before, with the loop unrolled by the compiler (`unroll-loops`) | 5.84 (64%) | 18.87 (114%) |
| Low byte first | As before, two pixels per pass | 7.12 (78%) | 15.24 (92%) |
| Low byte first | As before, four pixels per pass | 7.39 (81%) | 21.11 (127%) |
| Low byte first | As before, two pixels per pass stored as one 32-bit word | 6.63 (73%) | 16.82 (101%) |
| Low byte first | Each channel taken out as a number, then put together | 9.08 (100%) | 16.66 (100%) |
| Low byte first | Red and blue with one multiplication by the constant 33 (the compiler makes a shift and an addition of it) | 7.06 (78%) | 16.67 (100%) |
| Low byte first | The same, two pixels per pass | 6.11 (67%) | 15.19 (91%) |
| Low byte first | Red and blue with a multiply instruction | 7.04 (78%) | 15.15 (91%) |
| Low byte first | **Red and blue with a multiply instruction, two pixels per pass (`convertSpan565`)** | 5.75 (63%) | 13.80 (83%) |
| Low byte first | The same, four pixels per pass | 5.86 (65%) | 14.50 (87%) |
| High byte first | As before: one pixel per pass, four shifts and masks | 9.08 (100%) | 24.17 (100%) |
| High byte first | As before, with the loop unrolled by the compiler | 7.35 (81%) | 31.22 (129%) |
| High byte first | As before, two pixels per pass | 7.58 (83%) | 22.64 (94%) |
| High byte first | Converted as for the low byte first, then the two bytes exchanged | 11.04 (122%) | 21.13 (87%) |
| High byte first | Red and blue with one multiplication by a constant, green with a shift, an OR and a shift | 8.07 (89%) | 21.11 (87%) |
| High byte first | The same, two pixels per pass | 7.08 (78%) | 19.81 (82%) |
| High byte first | Red and blue with a multiply instruction, green with a second one | 8.05 (89%) | 16.60 (69%) |
| High byte first | **Two multiply instructions, two pixels per pass (`convertSpan565Swapped`)** | 7.59 (84%) | 15.27 (63%) |
| High byte first | The same, four pixels per pass | 7.63 (84%) | 17.88 (74%) |

On the ESP32-S3 the time is 1.51 to 1.53 cycles for each instruction of the
loop, for every row: the loop as it was has 11 instructions per pixel (low
byte first) and 16 (high byte first), and the two chosen loops have 18 and 20
instructions for two pixels. A loop is faster there if it has fewer
instructions, and for no other reason. With four pixels per pass, and with
the loop unrolled by the compiler, the compiler runs out of registers on the
ESP32-S3 (16 in all), keeps values on the stack and does not use the
processor's loop instruction. On the Teensy 4.1 the loop unrolled by the
compiler is about as fast as the chosen one (5.84 against 5.75 cycles per
pixel with the low byte first, 7.35 against 7.59 with the high byte first),
but it cannot be used, because it is slower on the ESP32-S3.

The compiler replaces a multiplication by a constant with a shift and an
addition, which is one instruction more on the ESP32-S3. The functions read
their multipliers from volatile variables, so that the compiler uses the
multiply instruction.

One multiplication can convert red and blue together. A search of every
multiplier with up to 4 set bits, every shift, and products of 32 and 64 bits
found none that converts green together with red or blue, or all three, for
either byte order.

Short runs, where the part of the function outside the loop counts for more:

| Function | Pixels in the run | Teensy 4.1 | ESP32-S3 |
|---|---|---|---|
| `convertSpan565` | 320 | 5.75 cycles per pixel, before 9.08 (63%) | 13.80 cycles per pixel, before 16.62 (83%) |
| `convertSpan565` | 24 | 6.83 cycles per pixel, before 10.00 (68%) | 16.20 cycles per pixel, before 18.28 (89%) |
| `convertSpan565` | 7 | 9.72 cycles per pixel, before 12.43 (78%) | 23.35 cycles per pixel, before 22.04 (106%) |
| `convertSpan565Swapped` | 320 | 7.59 cycles per pixel, before 9.08 (84%) | 15.27 cycles per pixel, before 24.17 (63%) |
| `convertSpan565Swapped` | 24 | 8.75 cycles per pixel, before 10.08 (87%) | 18.72 cycles per pixel, before 25.85 (72%) |
| `convertSpan565Swapped` | 7 | 11.72 cycles per pixel, before 12.72 (92%) | 27.96 cycles per pixel, before 29.50 (95%) |

### Whole renders

One firmware with a copy of the SDK that has a switch between the conversion
as it was (the loop in `_drawLine`) and the new functions. `Null_display.h`,
320x170, so no time to send. Mean of 20 renders (120 for the turning logo),
two passes in opposite order, which differed by at most 0.2%.

Teensy 4.1:

| Scene | Pixels sent | Byte order | Before | Now | Change |
|---|---|---|---|---|---|
| Empty stage, whole display | 54,400 | Low byte first | 1,021 µs (979.4 fps) | 728 µs (1,373.6 fps) | -28.7% |
| Empty stage, whole display | 54,400 | High byte first | 1,022 µs (978.5 fps) | 896 µs (1,116.1 fps) | -12.3% |
| `examples/012-benchmark`, whole display | 54,400 | Low byte first | 5,394 µs (185.4 fps) | 5,106 µs (195.8 fps) | -5.3% |
| `examples/012-benchmark`, whole display | 54,400 | High byte first | 5,401 µs (185.2 fps) | 5,277 µs (189.5 fps) | -2.3% |
| Logo over the gradient background, turning by 3 degrees per render | 4,291 | Low byte first | 2,524 µs (396.2 fps) | 2,505 µs (399.2 fps) | -0.8% |
| Logo over the gradient background, turning by 3 degrees per render | 4,291 | High byte first | 2,527 µs (395.7 fps) | 2,521 µs (396.7 fps) | -0.2% |
| Logo over the gradient background, whole display | 54,400 | Low byte first | 8,375 µs (119.4 fps) | 8,084 µs (123.7 fps) | -3.5% |
| Logo over the gradient background, whole display | 54,400 | High byte first | 8,381 µs (119.3 fps) | 8,256 µs (121.1 fps) | -1.5% |

T-Display S3:

| Scene | Pixels sent | Byte order | Before | Now | Change |
|---|---|---|---|---|---|
| Empty stage, whole display | 54,400 | Low byte first | 4,900 µs (204.1 fps) | 4,286 µs (233.3 fps) | -12.5% |
| Empty stage, whole display | 54,400 | High byte first | 6,592 µs (151.7 fps) | 4,649 µs (215.1 fps) | -29.5% |
| `examples/012-benchmark`, whole display | 54,400 | Low byte first | 38,636 µs (25.9 fps) | 38,040 µs (26.3 fps) | -1.5% |
| `examples/012-benchmark`, whole display | 54,400 | High byte first | 40,336 µs (24.8 fps) | 38,396 µs (26.0 fps) | -4.8% |
| Logo over the gradient background, turning by 3 degrees per render | 4,291 | Low byte first | 12,368 µs (80.9 fps) | 12,341 µs (81.0 fps) | -0.2% |
| Logo over the gradient background, turning by 3 degrees per render | 4,291 | High byte first | 12,521 µs (79.9 fps) | 12,406 µs (80.6 fps) | -0.9% |
| Logo over the gradient background, whole display | 54,400 | Low byte first | 38,993 µs (25.6 fps) | 38,346 µs (26.1 fps) | -1.7% |
| Logo over the gradient background, whole display | 54,400 | High byte first | 40,682 µs (24.6 fps) | 38,728 µs (25.8 fps) | -4.8% |

T-Display S3 with `-Os`, the default of the ESP32 platform. Before, the
compiler did not put `to565` into the loop and called it once for every
pixel ("Optimisation level on the T-Display S3" above); the new functions
have no call per pixel:

| Scene | Pixels sent | Byte order | Before | Now | Change |
|---|---|---|---|---|---|
| Empty stage, whole display | 54,400 | Low byte first | 13,398 µs (74.6 fps) | 8,134 µs (122.9 fps) | -39.3% |
| Empty stage, whole display | 54,400 | High byte first | 15,424 µs (64.8 fps) | 8,824 µs (113.3 fps) | -42.8% |
| `examples/012-benchmark`, whole display | 54,400 | Low byte first | 55,770 µs (17.9 fps) | 50,550 µs (19.8 fps) | -9.4% |
| `examples/012-benchmark`, whole display | 54,400 | High byte first | 57,843 µs (17.3 fps) | 51,232 µs (19.5 fps) | -11.4% |
| Logo over the gradient background, turning by 3 degrees per render | 4,291 | Low byte first | 13,962 µs (71.6 fps) | 13,555 µs (73.8 fps) | -2.9% |
| Logo over the gradient background, turning by 3 degrees per render | 4,291 | High byte first | 14,118 µs (70.8 fps) | 13,617 µs (73.4 fps) | -3.6% |
| Logo over the gradient background, whole display | 54,400 | Low byte first | 49,358 µs (20.3 fps) | 44,106 µs (22.7 fps) | -10.6% |
| Logo over the gradient background, whole display | 54,400 | High byte first | 51,383 µs (19.5 fps) | 44,772 µs (22.3 fps) | -12.9% |

With the functions written as inline functions in the header, the compiler
put them into `_drawLine` and did not use the loop instruction of the
ESP32-S3 there: the empty stage with the low byte first then took 5,077 µs
(197.0 fps), 4% longer than before, where the separate function takes 4,287
µs (233.3 fps). That is why they are in a source file.

With the displays (`../sdk-testing/041-logo`, the `-quality` environments,
`Antialias::always`, a build of its own): 8,037 µs (124.4 fps) on the Teensy
4.1, where the build before the change took 8,077 µs (123.8 fps), and 15,859
µs (63.1 fps) on the T-Display S3, where it took 15,849 µs (63.1 fps). The
scene sends about 13,000 pixels per render, so the conversion is a small
part of its time, and two builds for the ESP32 differ by more than the
change. Both displays take the low byte first; the function for the high
byte first ran on the boards in the two sketches above only.

### `examples/012-benchmark` with the displays

`../sdk-testing/025-benchmark`, built with the SDK of the commit before the
change (`e69e048`) and with the SDK after it, uploaded in turn, twice each.
Each value is the mean of 100 frames; a full redraw differed by at most 1 µs
between cycles and between the two uploads on the Teensy 4.1, and by at most
57 µs on the T-Display S3. The frame time of the animated mode depends on the
cycle of the animation, so the table gives its shortest and its longest
cycle. Both displays take the low byte first.

| Board | Mode | Before | Now | Change |
|---|---|---|---|---|
| Teensy 4.1, ILI9341 320x240 on SPI (`ILI9341_t3_display.h`) | Idle | 30 µs (33,333.3 fps) | 30 µs (33,333.3 fps) | +0.0% |
| Teensy 4.1 | Animated, shortest of the cycles | 3,896 µs (256.7 fps) | 3,886 µs (257.3 fps) | -0.3% |
| Teensy 4.1 | Animated, longest of the cycles | 3,956 µs (252.8 fps) | 3,946 µs (253.4 fps) | -0.3% |
| Teensy 4.1 | Full redraw (76,800 pixels) | 47,808 µs (20.9 fps) | 47,401 µs (21.1 fps) | -0.9% |
| T-Display S3, ST7789 320x170, 8-bit parallel (`TFT_eSPI_display.h`) | Idle | 136 µs (7,352.9 fps) | 136 µs (7,352.9 fps) | +0.0% |
| T-Display S3 | Animated, shortest of the cycles | 14,534 µs (68.8 fps) | 14,463 µs (69.1 fps) | -0.5% |
| T-Display S3 | Animated, longest of the cycles | 15,350 µs (65.1 fps) | 15,282 µs (65.4 fps) | -0.4% |
| T-Display S3 | Full redraw (54,400 pixels) | 78,714 µs (12.7 fps) | 78,078 µs (12.8 fps) | -0.8% |

A full redraw is 407 µs shorter on the Teensy 4.1 (3.2 cycles for each pixel)
and 636 µs shorter on the T-Display S3 (2.8 cycles for each pixel), which is
what the loop alone saves. It is less than 1% of the frame, because most of
the frame is the time to send: these two adapters do not send with DMA, so
the processor waits while a block is sent.

Not done: a display with `pixelScale` above 1 still converts with `to565` and
`to565Swapped`, one pixel per pass. The vector instructions of the ESP32-S3
were not tried.

## Sprites turned and flipped by the transform (31 December 2026)

`Sprite` and `LayeredSprite` are turned by a multiple of 90 degrees and flipped
by the transform of the display object (issues 163 and 92). Measured with
`../sdk-testing/043-sprite-benchmark`, which composes a stage of 320x240
pixels (RGB565) into a display that discards the pixels (`Null_display.h`),
so the times have no time to send. The whole stage is redrawn in every
render (76,800 pixels), and a time is the mean of 50 renders; the shortest
render was at most 0.5% below the mean. Before is the SDK at commit `23c064e`,
after is commit `4ffd74e`, each in its own firmware.

The sets, one shown at a time, each sprite with its origin at its centre:

- Obelix: 20 `Sprite`s of 37x55 pixels, a Pixmap with a palette (4 bits for each pixel)
- Normal map: 48 `Sprite`s of 32x32 pixels, a Pixmap without a palette (RGB888)
- Ninja: 63 `LayeredSprite`s of 24x32 pixels (the first frame of "Walk")

Before, a `Sprite` was flipped with the field `Sprite::transform` and could
not be turned by 90 degrees, and a `LayeredSprite` could not be flipped or
turned: those cells are empty.

### Teensy 4.1

| Set | Orientation | Before | After | Change |
|---|---|---|---|---|
| No sprites (background only) | Not turned or flipped | 1,012 µs (988.1 fps) | 1,034 µs (967.1 fps) | +2.2% |
| Obelix | Not turned or flipped | 2,655 µs (376.6 fps) | 2,653 µs (376.9 fps) | -0.1% |
| Obelix | Flipped horizontally | 2,662 µs (375.7 fps) | 2,652 µs (377.1 fps) | -0.4% |
| Obelix | Flipped vertically | 2,655 µs (376.6 fps) | 2,653 µs (376.9 fps) | -0.1% |
| Obelix | Turned by 180 degrees | 2,655 µs (376.6 fps) | 2,661 µs (375.8 fps) | +0.2% |
| Obelix | Turned by 90 degrees |  | 2,531 µs (395.1 fps) |  |
| Obelix | Turned by 270 degrees |  | 2,531 µs (395.1 fps) |  |
| Obelix | Turned by 90 degrees and flipped |  | 2,531 µs (395.1 fps) |  |
| Normal map | Not turned or flipped | 3,284 µs (304.5 fps) | 3,274 µs (305.4 fps) | -0.3% |
| Normal map | Flipped horizontally | 3,284 µs (304.5 fps) | 3,273 µs (305.5 fps) | -0.3% |
| Normal map | Flipped vertically | 3,269 µs (305.9 fps) | 3,275 µs (305.3 fps) | +0.2% |
| Normal map | Turned by 180 degrees | 3,269 µs (305.9 fps) | 3,294 µs (303.6 fps) | +0.8% |
| Normal map | Turned by 90 degrees |  | 3,297 µs (303.3 fps) |  |
| Normal map | Turned by 270 degrees |  | 3,296 µs (303.4 fps) |  |
| Normal map | Turned by 90 degrees and flipped |  | 3,295 µs (303.5 fps) |  |
| Ninja | Not turned or flipped | 3,335 µs (299.9 fps) | 3,525 µs (283.7 fps) | +5.7% |
| Ninja | Flipped horizontally |  | 3,530 µs (283.3 fps) |  |
| Ninja | Flipped vertically |  | 3,525 µs (283.7 fps) |  |
| Ninja | Turned by 180 degrees |  | 3,557 µs (281.1 fps) |  |
| Ninja | Turned by 90 degrees |  | 3,244 µs (308.3 fps) |  |
| Ninja | Turned by 270 degrees |  | 3,241 µs (308.5 fps) |  |
| Ninja | Turned by 90 degrees and flipped |  | 3,241 µs (308.5 fps) |  |

### T-Display S3

| Set | Orientation | Before | After | Change |
|---|---|---|---|---|
| No sprites (background only) | Not turned or flipped | 6,086 µs (164.3 fps) | 6,100 µs (163.9 fps) | +0.2% |
| Obelix | Not turned or flipped | 18,652 µs (53.6 fps) | 18,518 µs (54.0 fps) | -0.7% |
| Obelix | Flipped horizontally | 18,601 µs (53.8 fps) | 18,517 µs (54.0 fps) | -0.5% |
| Obelix | Flipped vertically | 18,637 µs (53.7 fps) | 18,513 µs (54.0 fps) | -0.7% |
| Obelix | Turned by 180 degrees | 18,637 µs (53.7 fps) | 18,595 µs (53.8 fps) | -0.2% |
| Obelix | Turned by 90 degrees |  | 18,007 µs (55.5 fps) |  |
| Obelix | Turned by 270 degrees |  | 18,038 µs (55.4 fps) |  |
| Obelix | Turned by 90 degrees and flipped |  | 18,009 µs (55.5 fps) |  |
| Normal map | Not turned or flipped | 23,591 µs (42.4 fps) | 23,514 µs (42.5 fps) | -0.3% |
| Normal map | Flipped horizontally | 23,538 µs (42.5 fps) | 23,514 µs (42.5 fps) | -0.1% |
| Normal map | Flipped vertically | 23,552 µs (42.5 fps) | 23,512 µs (42.5 fps) | -0.2% |
| Normal map | Turned by 180 degrees | 23,586 µs (42.4 fps) | 23,692 µs (42.2 fps) | +0.4% |
| Normal map | Turned by 90 degrees |  | 23,649 µs (42.3 fps) |  |
| Normal map | Turned by 270 degrees |  | 23,660 µs (42.3 fps) |  |
| Normal map | Turned by 90 degrees and flipped |  | 23,609 µs (42.4 fps) |  |
| Ninja | Not turned or flipped | 20,916 µs (47.8 fps) | 22,035 µs (45.4 fps) | +5.3% |
| Ninja | Flipped horizontally |  | 22,057 µs (45.3 fps) |  |
| Ninja | Flipped vertically |  | 22,033 µs (45.4 fps) |  |
| Ninja | Turned by 180 degrees |  | 22,297 µs (44.8 fps) |  |
| Ninja | Turned by 90 degrees |  | 20,778 µs (48.1 fps) |  |
| Ninja | Turned by 270 degrees |  | 20,887 µs (47.9 fps) |  |
| Ninja | Turned by 90 degrees and flipped |  | 20,780 µs (48.1 fps) |  |

### What the numbers show

- A `Sprite` takes the same time as before, not turned and flipped (within
  0.8% on both boards, which is in the range that two builds differ by).
- A `Sprite` turned by 90 or 270 degrees takes no longer than one that is not
  turned. With the palette it is 3% to 5% shorter: Obelix is taller than wide
  (37x55), so on its side it has 37 lines and not 55, and each line of a
  sprite has a fixed cost. The normal map is square and shows no such gain.
- A `LayeredSprite` that is not turned takes 5.7% longer on the Teensy 4.1 and
  5.3% longer on the T-Display S3 than before. Without the time of the
  empty stage, the sprites themselves take 7.2% and 7.5% longer. `renderSpan`
  now finds the pixels of each layer for any orientation, with more
  calculation for each layer on each line. The next section has where the
  time goes, and the section after it the times after a change for this.
- A `LayeredSprite` turned by 90 or 270 degrees is 6% to 8% shorter than one that
  is not turned: the ninja is taller than wide, so turned on its side it has
  fewer lines, and each line of a layer has a fixed cost.

### Where the added time of a `LayeredSprite` goes

Measured on the T-Display S3 with an experimental copy of the SDK (not kept),
in which a variable selects a variant of `LayeredSprite::renderSpan` and
`_transformed` at run time, so that all variants are in one firmware. Each
variant replaces one part of the new code with the code from before the
change. The scene is the 63 ninjas, not turned; a time is the mean of two
passes of 50 renders in opposite order, which differed by at most 0.1%. In
one render `renderSpan` is called 2,016 times (63 sprites of 32 lines), looks
at 8,064 layers, draws 2,520 of them and writes 30,492 pixels.

| Variant | Time of a render | Difference |
|---|---|---|
| All as before the change | 21,200 µs (47.2 fps) | |
| New `_transformed`, old `renderSpan` | 21,418 µs (46.7 fps) | +218 µs |
| The same, with a write to a volatile variable for each call (a control for the next row) | 21,446 µs (46.6 fps) | +28 µs |
| New start of `renderSpan`, old code for each layer | 21,822 µs (45.8 fps) | +376 µs |
| New code, with the old test that a layer is on the line first | 22,180 µs (45.1 fps) | +358 µs |
| All new | 22,353 µs (44.7 fps) | +173 µs |

The whole difference is 1,153 µs in this firmware (1,119 µs between the two
separate builds above). Its parts:

| Part of the new code | Added time | Share | For each |
|---|---|---|---|
| The start of `renderSpan`: the test of `_supported`, and the position in the sprite of the first pixel of the run (4 multiplications of `int8_t` members) | 376 µs | 33% | 186 ns (45 cycles) for each call |
| A layer that is drawn: which of the two directions changes along the run, the first and the last pixel, the step in the data (2 multiplications) and the position in the data (4 multiplications, 2 before) | 358 µs | 31% | 142 ns (34 cycles) for each layer drawn |
| `_transformed`: `Matrix::snapToRightAngles` for each sprite in each render | 218 µs | 19% | 3.4 µs for each sprite |
| A layer that is not on the line: its position is calculated in both directions before the test | 173 µs | 15% | 31 ns (7.5 cycles) for each such layer |

`Matrix::snapToRightAngles` alone, in a loop of 20,000 calls: 3.36 µs for
each call on the T-Display S3 (63 sprites: 212 µs, which agrees with the
218 µs above) and 0.37 µs on the Teensy 4.1 (63 sprites: 24 µs). On the
ESP32-S3 it calls `floorf`, which is a function of the C library there (no
instruction), 6 times. A `Sprite` calls it as well, once for each sprite in
each render.

On the Teensy 4.1 only the part of `snapToRightAngles` could be measured (24 µs
of the 190 µs). The times of the variants there depend on the build: with one
more variant in the `switch`, which no measured variant runs, the times of
three variants changed by about 160 µs, and the whole difference was 157 µs
in one build and 320 µs in the next. So the parts of `renderSpan` on the
Teensy 4.1 are not known, and the 190 µs itself is within the range that the
arrangement of the code changes the time by.

### After one path for each orientation

`LayeredSprite::renderSpan` now has the code for the layers once for each of
the 8 orientations (a template with the orientation as parameters), in which
the multiplications by the values of the matrix and the tests of them are
gone, and `_transformed` chooses the path once for each render.
`Matrix::snapToRightAngles` no longer calls `floorf`. The same sketch and
scenes as above; "first version" is commit `4ffd74e`.

T-Display S3, one build of each version:

| Scene | Before (`23c064e`) | First version | Now | Now against the first version |
|---|---|---|---|---|
| Ninja, not turned or flipped | 20,916 µs (47.8 fps) | 22,035 µs (45.4 fps) | 21,016 µs (47.6 fps) | -4.6% |
| Ninja, flipped horizontally |  | 22,057 µs (45.3 fps) | 21,231 µs (47.1 fps) | -3.7% |
| Ninja, flipped vertically |  | 22,033 µs (45.4 fps) | 21,183 µs (47.2 fps) | -3.9% |
| Ninja, turned by 180 degrees |  | 22,297 µs (44.8 fps) | 21,480 µs (46.6 fps) | -3.7% |
| Ninja, turned by 90 degrees |  | 20,778 µs (48.1 fps) | 20,024 µs (49.9 fps) | -3.6% |
| Ninja, turned by 270 degrees |  | 20,887 µs (47.9 fps) | 20,140 µs (49.7 fps) | -3.6% |
| Obelix, not turned or flipped | 18,652 µs (53.6 fps) | 18,518 µs (54.0 fps) | 18,449 µs (54.2 fps) | -0.4% |
| Obelix, turned by 90 degrees |  | 18,007 µs (55.5 fps) | 17,950 µs (55.7 fps) | -0.3% |
| Normal map, not turned or flipped | 23,591 µs (42.4 fps) | 23,514 µs (42.5 fps) | 23,426 µs (42.7 fps) | -0.4% |
| Normal map, turned by 90 degrees |  | 23,649 µs (42.3 fps) | 23,552 µs (42.5 fps) | -0.4% |

On the T-Display S3 the ninja that is not turned now takes 0.5% longer than
before the transform was used (100 µs), which is within the 0.5 ms that two
builds differ by, and every orientation of it takes 3.6% to 4.6% less than in
the first version. `snapToRightAngles` alone takes about 1.3 µs for each call
there (3.4 µs with `floorf`), which is 84 µs for 63 sprites.

Not done: `snapToRightAngles` does not keep its last result. Without
`floorf`, what is left of it is comparisons of `float` values, and a kept
result would replace about 12 of them with 4. That is at most about 50 µs of
the 21,016 µs on the T-Display S3 and 15 µs on the Teensy 4.1, for 16 bytes
more in each sprite.

### Teensy 4.1: the position of the code changes the time

On the Teensy 4.1 the time of this scene depends on where the compiler and
the linker place the code, so one build of each version does not compare two
versions. Each version was therefore built 8 times, with 0 to 7 `nop`
instructions at the start of `LayeredSprite::renderSpan`, which moves the
code after them by 2 bytes for each instruction (environments `teensy41-pad-old`
and `teensy41-pad-new` of the sketch, ninjas only). The 63 ninjas, not turned:

| Version | Shortest of 8 builds | Median | Longest |
|---|---|---|---|
| Before (`23c064e`) | 3,327 µs (300.6 fps) | 3,346 µs (298.9 fps) | 3,362 µs (297.4 fps) |
| One path for each orientation, chosen with a `switch` | 3,494 µs (286.2 fps) | 3,499 µs (285.8 fps) | 3,664 µs (272.9 fps) |
| Now: the path chosen with tests of one bit each | 3,439 µs (290.8 fps) | 3,464 µs (288.7 fps) | 3,491 µs (286.5 fps) |

The other orientations now (median of the 8 builds): flipped horizontally
3,484 µs (287.0 fps), turned by 180 degrees 3,516 µs (284.4 fps), turned by
90 degrees 3,215 µs (311.0 fps). In single builds, two paths with nearly the
same instructions differed by up to 190 µs. The first version (`4ffd74e`) was
not built 8 times: its single builds gave 3,525 µs, 3,744 µs and 3,747 µs.

So on the Teensy 4.1 the ninja that is not turned still takes 118 µs (3.5%)
longer than before the transform was used. What is known of the 118 µs:

- 24 µs is `snapToRightAngles` (0.38 µs for each call, 63 calls).
- The `switch` took 35 µs at the median, and 93 µs in the one build that
  compared it with no choice of a path at all. The compiler makes a jump
  table for it; tests of one bit each replaced it.
- The rest, about 90 µs (27 cycles for each call of `renderSpan`), has no
  known cause. The compiled path for a sprite that is not turned has no more
  instructions than the code from before the change (9 in the loop over the
  pixels, 11 before), and with aligned loops and functions
  (`-falign-loops=16 -falign-functions=16 -falign-jumps=16`) the difference
  was larger, not smaller (3,388 µs before, 3,747 µs with the `switch`).

A `Sprite` is unchanged on the Teensy 4.1: Obelix 2,657 µs (376.4 fps) and
the normal map 3,288 µs (304.1 fps), not turned.

## Conversion to RGB565 for a scaled display (31 December 2026)

Issue 151. For a display with a `pixelScale` above 1, `Display::_drawLine`
converted one pixel per pass with `to565` or `to565Swapped` and stored it in
a loop of `pixelScale` passes. It now calls `convertSpan565Scaled` or
`convertSpan565SwappedScaled` (`graphics/src/Color565.cpp`), which convert two
pixels per pass as `convertSpan565` does and have one copy of the loop for
each of the scales 2, 3 and 4, with the scale as a constant. Measured with
`../sdk-testing/044-scaled-conversion` and copies of the SDK that select the
conversion at run time (the copies are not kept). All builds use `-O2` unless
a table says otherwise.

### The conversion alone

Each conversion as a function that is not inline, called 200 times for the
pixels of one display line of 320 pixels (320 / scale pixels of the stage, in
internal RAM), measured with the cycle counter with interrupts off. The values
are cycles for each pixel stored, so for each pixel of the display. The
sketch ran everything twice in opposite order; the two passes differed by at
most 0.5% and the table gives their mean. A percentage is of the time of the
conversion as it was. Every conversion gave the same pixels as the one as it
was, on both boards.

| Byte order | Scale | Conversion | Teensy 4.1 | ESP32-S3, `-O2` | ESP32-S3, `-Os` |
|---|---|---|---|---|---|
| Low byte first | 2 | As before: one pixel per pass, stored in a loop of `scale` passes | 9.63 (100%) | 12.18 (100%) | 25.71 (100%) |
| Low byte first | 2 | First method: `convertSpan565` or `convertSpan565Swapped` into the start of the row, then spread out from the last pixel | 9.55 (99%) | 13.81 (113%) | 22.54 (88%) |
| Low byte first | 2 | First method, with a loop of its own for scale 2 that spreads two pixels per pass | 6.09 (63%) | 6.84 (56%) | 10.49 (41%) |
| Low byte first | 2 | Second method: two pixels per pass, each stored in a loop of `scale` passes | 9.19 (95%) | 11.27 (93%) | 16.46 (64%) |
| Low byte first | 2 | As before, with one copy of the loop for each scale, the scale a constant | 6.87 (71%) | 8.66 (71%) | 15.66 (61%) |
| Low byte first | 2 | **Second method, with one copy of the loop for each scale, the scale a constant (chosen)** | 3.41 (35%) | 5.23 (43%) | 6.95 (27%) |
| Low byte first | 3 | As before: one pixel per pass, stored in a loop of `scale` passes | 6.79 (100%) | 8.82 (100%) | 20.52 (100%) |
| Low byte first | 3 | First method: `convertSpan565` or `convertSpan565Swapped` into the start of the row, then spread out from the last pixel | 7.11 (105%) | 9.96 (113%) | 18.10 (88%) |
| Low byte first | 3 | Second method: two pixels per pass, each stored in a loop of `scale` passes | 6.69 (99%) | 8.25 (94%) | 14.03 (68%) |
| Low byte first | 3 | As before, with one copy of the loop for each scale, the scale a constant | 4.47 (66%) | 4.54 (52%) | 10.84 (53%) |
| Low byte first | 3 | **Second method, with one copy of the loop for each scale, the scale a constant (chosen)** | 2.51 (37%) | 3.92 (44%) | 5.04 (25%) |
| Low byte first | 4 | As before: one pixel per pass, stored in a loop of `scale` passes | 5.63 (100%) | 7.16 (100%) | 17.93 (100%) |
| Low byte first | 4 | First method: `convertSpan565` or `convertSpan565Swapped` into the start of the row, then spread out from the last pixel | 5.88 (104%) | 8.04 (112%) | 15.89 (89%) |
| Low byte first | 4 | Second method: two pixels per pass, each stored in a loop of `scale` passes | 5.57 (99%) | 6.75 (94%) | 12.82 (72%) |
| Low byte first | 4 | As before, with one copy of the loop for each scale, the scale a constant | 3.87 (69%) | 4.92 (69%) | 8.43 (47%) |
| Low byte first | 4 | **Second method, with one copy of the loop for each scale, the scale a constant (chosen)** | 2.29 (41%) | 3.23 (45%) | 4.21 (24%) |
| High byte first | 2 | As before: one pixel per pass, stored in a loop of `scale` passes | 8.63 (100%) | 14.65 (100%) | 27.67 (100%) |
| High byte first | 2 | First method: `convertSpan565` or `convertSpan565Swapped` into the start of the row, then spread out from the last pixel | 10.48 (121%) | 14.34 (98%) | 23.52 (85%) |
| High byte first | 2 | First method, with a loop of its own for scale 2 that spreads two pixels per pass | 7.02 (81%) | 7.36 (50%) | 11.48 (41%) |
| High byte first | 2 | Second method: two pixels per pass, each stored in a loop of `scale` passes | 9.46 (110%) | 12.02 (82%) | 17.71 (64%) |
| High byte first | 2 | As before, with one copy of the loop for each scale, the scale a constant | 7.61 (88%) | 10.64 (73%) | 17.66 (64%) |
| High byte first | 2 | **Second method, with one copy of the loop for each scale, the scale a constant (chosen)** | 3.93 (46%) | 5.75 (39%) | 7.70 (28%) |
| High byte first | 3 | As before: one pixel per pass, stored in a loop of `scale` passes | 6.13 (100%) | 10.48 (100%) | 21.83 (100%) |
| High byte first | 3 | First method: `convertSpan565` or `convertSpan565Swapped` into the start of the row, then spread out from the last pixel | 7.73 (126%) | 10.32 (98%) | 18.76 (86%) |
| High byte first | 3 | Second method: two pixels per pass, each stored in a loop of `scale` passes | 6.88 (112%) | 8.77 (84%) | 15.20 (70%) |
| High byte first | 3 | As before, with one copy of the loop for each scale, the scale a constant | 4.47 (73%) | 6.20 (59%) | 12.16 (56%) |
| High byte first | 3 | **Second method, with one copy of the loop for each scale, the scale a constant (chosen)** | 3.19 (52%) | 4.29 (41%) | 5.54 (25%) |
| High byte first | 4 | As before: one pixel per pass, stored in a loop of `scale` passes | 5.13 (100%) | 8.39 (100%) | 18.91 (100%) |
| High byte first | 4 | First method: `convertSpan565` or `convertSpan565Swapped` into the start of the row, then spread out from the last pixel | 6.35 (124%) | 8.32 (99%) | 16.38 (87%) |
| High byte first | 4 | Second method: two pixels per pass, each stored in a loop of `scale` passes | 5.71 (111%) | 7.13 (85%) | 13.95 (74%) |
| High byte first | 4 | As before, with one copy of the loop for each scale, the scale a constant | 4.37 (85%) | 4.92 (59%) | 9.42 (50%) |
| High byte first | 4 | **Second method, with one copy of the loop for each scale, the scale a constant (chosen)** | 2.56 (50%) | 3.50 (42%) | 4.48 (24%) |

The issue names two methods. Neither is faster than the code as it was when
the scale is a variable: on the Teensy 4.1 the first takes 99% to 126% of
the time and the second 95% to 112%. The reason is the loop of `scale` passes
around the stores of each pixel, which both keep (the first method in the
function that spreads the pixels out). That loop, and not the conversion, is
the larger part of the time: the code as it was, with the scale as a
constant, takes 66% to 88% of its time on the Teensy 4.1 and 52% to 73% on
the ESP32-S3. With a constant scale the compiler writes the stores one after
the other.

The chosen functions therefore have one copy of the loop for each of the
scales 2, 3 and 4 (a template with the scale as its parameter, in
`Color565.cpp`). They take 35% to 52% of the time on the Teensy 4.1, 39% to
45% on the ESP32-S3 with `-O2` and 24% to 28% with `-Os`. The first method
with a loop of its own for scale 2 is slower than that (63% to 81% on the
Teensy 4.1), because it reads and writes every pixel twice. A scale of 5 or
more uses the second method with the scale as a variable; it was measured at
the scales 2 to 4 only (the rows "Second method: two pixels per pass, each
stored in a loop"), where it is up to 12% slower than the code as it was on
the Teensy 4.1 with the high byte first and 6% to 36% faster on the
ESP32-S3.

### Whole renders

One firmware with a copy of the SDK after the change that has a switch back
to the conversion as it was (the loop in `_drawLine`). `Null_display.h`,
320x240, so no time to send. The whole stage is redrawn; mean of 20 renders,
two passes in opposite order, which differed by at most 0.4% for
`examples/012-benchmark` and by at most 5.8% (22 µs) for the empty stage on
the Teensy 4.1. A firmware for each scale. At the scales 3 and 4 the stage is
less than 120 pixels high, so `examples/012-benchmark` has its compact
layout, and its times are not comparable with those at scale 2.

Teensy 4.1:

| Scene | Scale | Stage | Pixels sent | Byte order | Before | Now | Change |
|---|---|---|---|---|---|---|---|
| Empty stage | 2 | 160x120 | 76,800 | Low byte first | 800 µs (1,250.0 fps) | 410 µs (2,436.1 fps) | -48.7% |
| Empty stage | 2 | 160x120 | 76,800 | High byte first | 758 µs (1,320.1 fps) | 432 µs (2,317.5 fps) | -43.0% |
| Empty stage | 3 | 106x80 | 76,320 | Low byte first | 480 µs (2,081.2 fps) | 302 µs (3,305.8 fps) | -37.0% |
| Empty stage | 3 | 106x80 | 76,320 | High byte first | 464 µs (2,157.5 fps) | 314 µs (3,189.8 fps) | -32.4% |
| Empty stage | 4 | 80x60 | 76,800 | Low byte first | 378 µs (2,645.5 fps) | 274 µs (3,649.6 fps) | -27.5% |
| Empty stage | 4 | 80x60 | 76,800 | High byte first | 356 µs (2,812.9 fps) | 262 µs (3,824.1 fps) | -26.4% |
| `examples/012-benchmark` | 2 | 160x120 | 76,800 | Low byte first | 4,062 µs (246.2 fps) | 3,674 µs (272.2 fps) | -9.6% |
| `examples/012-benchmark` | 2 | 160x120 | 76,800 | High byte first | 4,023 µs (248.6 fps) | 3,698 µs (270.5 fps) | -8.1% |
| `examples/012-benchmark` | 3 | 106x80 | 76,320 | Low byte first | 1,963 µs (509.4 fps) | 1,788 µs (559.4 fps) | -8.9% |
| `examples/012-benchmark` | 3 | 106x80 | 76,320 | High byte first | 1,956 µs (511.4 fps) | 1,807 µs (553.4 fps) | -7.6% |
| `examples/012-benchmark` | 4 | 80x60 | 76,800 | Low byte first | 1,476 µs (677.7 fps) | 1,374 µs (727.8 fps) | -6.9% |
| `examples/012-benchmark` | 4 | 80x60 | 76,800 | High byte first | 1,469 µs (680.7 fps) | 1,375 µs (727.3 fps) | -6.4% |

T-Display S3, `-O2`:

| Scene | Scale | Stage | Pixels sent | Byte order | Before | Now | Change |
|---|---|---|---|---|---|---|---|
| Empty stage | 2 | 160x120 | 76,800 | Low byte first | 4,263 µs (234.6 fps) | 2,086 µs (479.3 fps) | -51.1% |
| Empty stage | 2 | 160x120 | 76,800 | High byte first | 4,628 µs (216.1 fps) | 2,210 µs (452.4 fps) | -52.2% |
| Empty stage | 3 | 106x80 | 76,320 | Low byte first | 2,322 µs (430.8 fps) | 1,324 µs (755.3 fps) | -43.0% |
| Empty stage | 3 | 106x80 | 76,320 | High byte first | 2,486 µs (402.3 fps) | 1,385 µs (722.0 fps) | -44.3% |
| Empty stage | 4 | 80x60 | 76,800 | Low byte first | 1,636 µs (611.1 fps) | 1,050 µs (951.9 fps) | -35.8% |
| Empty stage | 4 | 80x60 | 76,800 | High byte first | 1,730 µs (578.2 fps) | 1,080 µs (925.5 fps) | -37.5% |
| `examples/012-benchmark` | 2 | 160x120 | 76,800 | Low byte first | 30,119 µs (33.2 fps) | 28,080 µs (35.6 fps) | -6.8% |
| `examples/012-benchmark` | 2 | 160x120 | 76,800 | High byte first | 30,538 µs (32.7 fps) | 28,060 µs (35.6 fps) | -8.1% |
| `examples/012-benchmark` | 3 | 106x80 | 76,320 | Low byte first | 13,566 µs (73.7 fps) | 12,658 µs (79.0 fps) | -6.7% |
| `examples/012-benchmark` | 3 | 106x80 | 76,320 | High byte first | 13,735 µs (72.8 fps) | 12,708 µs (78.7 fps) | -7.5% |
| `examples/012-benchmark` | 4 | 80x60 | 76,800 | Low byte first | 10,519 µs (95.1 fps) | 9,968 µs (100.3 fps) | -5.2% |
| `examples/012-benchmark` | 4 | 80x60 | 76,800 | High byte first | 10,606 µs (94.3 fps) | 10,060 µs (99.4 fps) | -5.2% |

T-Display S3, `-Os`:

| Scene | Scale | Stage | Pixels sent | Byte order | Before | Now | Change |
|---|---|---|---|---|---|---|---|
| Empty stage | 2 | 160x120 | 76,800 | Low byte first | 4,622 µs (216.4 fps) | 3,448 µs (290.0 fps) | -25.4% |
| Empty stage | 2 | 160x120 | 76,800 | High byte first | 5,332 µs (187.5 fps) | 3,628 µs (275.6 fps) | -31.9% |
| Empty stage | 3 | 106x80 | 76,320 | Low byte first | 2,486 µs (402.3 fps) | 1,928 µs (518.8 fps) | -22.5% |
| Empty stage | 3 | 106x80 | 76,320 | High byte first | 2,800 µs (357.1 fps) | 2,008 µs (498.1 fps) | -28.3% |
| Empty stage | 4 | 80x60 | 76,800 | Low byte first | 1,731 µs (577.7 fps) | 1,410 µs (709.2 fps) | -18.5% |
| Empty stage | 4 | 80x60 | 76,800 | High byte first | 1,909 µs (523.8 fps) | 1,442 µs (693.2 fps) | -24.4% |
| `examples/012-benchmark` | 2 | 160x120 | 76,800 | Low byte first | 35,105 µs (28.5 fps) | 33,855 µs (29.5 fps) | -3.6% |
| `examples/012-benchmark` | 2 | 160x120 | 76,800 | High byte first | 35,776 µs (28.0 fps) | 34,144 µs (29.3 fps) | -4.6% |
| `examples/012-benchmark` | 3 | 106x80 | 76,320 | Low byte first | 15,349 µs (65.2 fps) | 14,794 µs (67.6 fps) | -3.6% |
| `examples/012-benchmark` | 3 | 106x80 | 76,320 | High byte first | 15,658 µs (63.9 fps) | 14,928 µs (67.0 fps) | -4.7% |
| `examples/012-benchmark` | 4 | 80x60 | 76,800 | Low byte first | 11,549 µs (86.6 fps) | 11,248 µs (88.9 fps) | -2.6% |
| `examples/012-benchmark` | 4 | 80x60 | 76,800 | High byte first | 11,754 µs (85.1 fps) | 11,284 µs (88.6 fps) | -4.0% |

With `-Os` the time before depends on the build: in the first copy of the
SDK (the one with all the conversions of the table above) the compiler
called `to565` once for every pixel, and the empty stage at scale 2 with the
low byte first took 6,424 µs (155.7 fps). In the copy of this table it put
`to565` into the loop, and the same render took 4,622 µs (216.4 fps). The
time after the change was 3,453 µs (289.6 fps) and 3,449 µs (289.9 fps) in
the two copies.

The SDK itself (no switch), scale 2, a build of its own: the empty stage
takes 414 µs (2,415.5 fps) with the low byte first and 436 µs (2,293.6 fps)
with the high byte first on the Teensy 4.1, and 2,074 µs (482.2 fps) and
2,198 µs (455.0 fps) on the T-Display S3. `examples/012-benchmark` takes
3,683 µs (271.5 fps) and 3,711 µs (269.5 fps) on the Teensy 4.1, and 28,071
µs (35.6 fps) and 28,205 µs (35.5 fps) on the T-Display S3.

Not measured: a display with a framebuffer, and a scale above 4.

### Whole renders on the displays of the boards

The same firmware and copy of the SDK as above, with the display of the
board in place of `Null_display.h` (`REAL_DISPLAY` in
`../sdk-testing/044-scaled-conversion`), so the times include the time to
send. Both adapters take the pixels with the low byte first. Mean of 20
renders of the whole stage, two passes in opposite order, which differed by
at most 0.1%. Both displays showed the scene at scale 2 (seen by the
maintainer; the scales 3 and 4 were not looked at).

Teensy 4.1, ILI9341 (320x240) on SPI at 30 MHz with `ILI9341_t3_display.h`:

| Scene | Scale | Stage | Before | Now | Change |
|---|---|---|---|---|---|
| Empty stage | 2 | 160x120 | 41,935 µs (23.8 fps) | 41,608 µs (24.0 fps) | -0.8% |
| Empty stage | 3 | 106x80 | 41,369 µs (24.2 fps) | 41,220 µs (24.3 fps) | -0.4% |
| Empty stage | 4 | 80x60 | 41,527 µs (24.1 fps) | 41,440 µs (24.1 fps) | -0.2% |
| `examples/012-benchmark` | 2 | 160x120 | 45,224 µs (22.1 fps) | 44,900 µs (22.3 fps) | -0.7% |
| `examples/012-benchmark` | 3 | 106x80 | 42,889 µs (23.3 fps) | 42,742 µs (23.4 fps) | -0.3% |
| `examples/012-benchmark` | 4 | 80x60 | 42,665 µs (23.4 fps) | 42,579 µs (23.5 fps) | -0.2% |

T-Display S3, ST7789 (320x170) on the 8-bit parallel bus with
`TFT_eSPI_display.h`, `-O2`:

| Scene | Scale | Stage | Before | Now | Change |
|---|---|---|---|---|---|
| Empty stage | 2 | 160x85 | 42,576 µs (23.5 fps) | 41,036 µs (24.4 fps) | -3.6% |
| Empty stage | 3 | 106x56 | 40,478 µs (24.7 fps) | 39,764 µs (25.1 fps) | -1.8% |
| Empty stage | 4 | 80x42 | 40,241 µs (24.9 fps) | 39,820 µs (25.1 fps) | -1.0% |
| `examples/012-benchmark` | 2 | 160x85 | 56,828 µs (17.6 fps) | 55,330 µs (18.1 fps) | -2.6% |
| `examples/012-benchmark` | 3 | 106x56 | 51,915 µs (19.3 fps) | 51,167 µs (19.5 fps) | -1.4% |
| `examples/012-benchmark` | 4 | 80x42 | 48,288 µs (20.7 fps) | 48,082 µs (20.8 fps) | -0.4% |

The time to send is 41 ms on the Teensy 4.1 and 38 ms to 39 ms on the
T-Display S3, so the change is at most 0.8% and 3.6% of the time of a render.
In microseconds the gain is close to the one without a display on the Teensy
4.1 (327 µs and 390 µs for the empty stage at scale 2), and smaller on the
T-Display S3 (1,540 µs and 2,177 µs). On the T-Display S3 the stage is less
than 120 pixels high at every scale, so `examples/012-benchmark` has its
compact layout.

The SDK itself (no switch), scale 2, a build of its own:
`examples/012-benchmark` takes 44,904 µs (22.3 fps) on the Teensy 4.1 and
54,412 µs (18.4 fps) on the T-Display S3, and the empty stage takes 40,476 µs
(24.7 fps) on the T-Display S3 (not measured on the Teensy 4.1). The times of
the T-Display S3 are 1.4% and 1.7% shorter than in the build with the switch.

### Scale 1 before and after

At a `pixelScale` of 1 the change adds no code to the path of a line:
`_drawLine` calls `convertSpan565` or `convertSpan565Swapped` as before. The
old and the new SDK are therefore two builds (`main` at `ce14cd3` and the
branch of the change), each built and measured twice, in the order `main`,
branch, branch, `main`; the two runs of a build differed by at most 0.1%.
Mean of 20 renders of the whole stage (320x240 without a display and on the
ILI9341, 320x170 on the ST7789). T-Display S3 with `-O2`.

| Board | Display | Scene | Byte order | `main` | Branch | Change |
|---|---|---|---|---|---|---|
| Teensy 4.1 | None | Empty stage | Low byte first | 1,003 µs (997.0 fps) | 1,024 µs (976.6 fps) | +2.1% |
| Teensy 4.1 | None | Empty stage | High byte first | 1,262 µs (792.4 fps) | 1,261 µs (793.0 fps) | -0.1% |
| Teensy 4.1 | None | `examples/012-benchmark` | Low byte first | 6,090 µs (164.2 fps) | 6,132 µs (163.1 fps) | +0.7% |
| Teensy 4.1 | None | `examples/012-benchmark` | High byte first | 6,352 µs (157.4 fps) | 6,367 µs (157.1 fps) | +0.2% |
| Teensy 4.1 | ILI9341 | Empty stage | Low byte first | 42,248 µs (23.7 fps) | 42,269 µs (23.7 fps) | +0.0% |
| Teensy 4.1 | ILI9341 | `examples/012-benchmark` | Low byte first | 47,359 µs (21.1 fps) | 47,379 µs (21.1 fps) | +0.0% |
| T-Display S3 | None | Empty stage | Low byte first | 6,046 µs (165.4 fps) | 6,045 µs (165.4 fps) | -0.0% |
| T-Display S3 | None | Empty stage | High byte first | 6,552 µs (152.6 fps) | 6,543 µs (152.8 fps) | -0.1% |
| T-Display S3 | None | `examples/012-benchmark` | Low byte first | 46,545 µs (21.5 fps) | 45,440 µs (22.0 fps) | -2.4% |
| T-Display S3 | None | `examples/012-benchmark` | High byte first | 46,767 µs (21.4 fps) | 45,938 µs (21.8 fps) | -1.8% |
| T-Display S3 | ST7789 | Empty stage | Low byte first | 43,838 µs (22.8 fps) | 43,840 µs (22.8 fps) | +0.0% |
| T-Display S3 | ST7789 | `examples/012-benchmark` | Low byte first | 78,313 µs (12.8 fps) | 77,845 µs (12.8 fps) | -0.6% |

The differences are those of two builds, not of the conversion. On the
T-Display S3 the empty stage, which is the conversion and little else, takes
the same time, and `examples/012-benchmark` takes 1.8% to 2.4% less without a
display, in code that the change did not touch. On the Teensy 4.1 the branch
takes 20 µs to 42 µs more with the low byte first and -1 µs to 15 µs more with
the high byte first; the time of a render there changes with the position of
the code ("Teensy 4.1: the position of the code changes the time").

## Sprites with any scale and rotation (1 January 2027)

A `Sprite` is drawn with any scale and rotation of its global transform, with
nearest neighbour sampling (issue 51). Measured with
`../sdk-testing/043-sprite-benchmark`, as in "Sprites turned and flipped by
the transform": a stage of 320x240 pixels (RGB565) composed into a display
that discards the pixels (`Null_display.h`), the whole stage redrawn in every
render (76,800 pixels), each time the mean of 50 renders. Before is the SDK at
commit `960a66d`, after is the code of issue 51, each in its own firmware.

The sets are the same: Obelix is 20 `Sprite`s of 37x55 pixels with a palette
(4 bits for each pixel), Normal map is 48 `Sprite`s of 32x32 pixels without a
palette (RGB888), and Ninja is 63 `LayeredSprite`s, which this change does not
touch. Each sprite has its origin at its centre.

A sprite is drawn by one of three pieces of code:

- Right angles (a rotation by a multiple of 90 degrees with a scale of 1 or -1): as before.
- A scale without rotation: each line of the display shows one row of the tile
  (`Pixmap::getPixelsScaled`). "Scale 1.01" measures it on nearly the same pixels
  as a sprite that is not scaled.
- Any other transform: each line of the display crosses rows of the tile
  (`Pixmap::getPixelsAffine`). "Turned by 1 degree" measures it on nearly the
  same pixels as a sprite that is not turned.

In the second tables, "Render minus background" is the time of the render
minus the time of the render without sprites in the same firmware, so it is the
time that the sprites add. At a scale of 2 and at 45 degrees the bounds of
neighbouring sprites overlap and reach past the edge of the stage, so those
rows do not cover 4 times or 1 times the pixels of the first row: they show the
time of a stage that is full of such sprites, not a time for each pixel.

### Teensy 4.1: right angles, before and after

| Set | Orientation | Before | After | Change |
|---|---|---|---|---|
| No sprites (background only) | Not turned or flipped | 1,011 µs (989.1 fps) | 1,011 µs (989.1 fps) | +0.0% |
| Obelix | Not turned or flipped | 2,655 µs (376.6 fps) | 2,673 µs (374.1 fps) | +0.7% |
| Obelix | Flipped horizontally | 2,654 µs (376.8 fps) | 2,672 µs (374.3 fps) | +0.7% |
| Obelix | Flipped vertically | 2,655 µs (376.6 fps) | 2,673 µs (374.1 fps) | +0.7% |
| Obelix | Turned by 180 degrees | 2,662 µs (375.7 fps) | 2,681 µs (373.0 fps) | +0.7% |
| Obelix | Turned by 90 degrees | 2,525 µs (396.0 fps) | 2,537 µs (394.2 fps) | +0.5% |
| Obelix | Turned by 270 degrees | 2,524 µs (396.2 fps) | 2,537 µs (394.2 fps) | +0.5% |
| Obelix | Turned by 90 degrees and flipped | 2,524 µs (396.2 fps) | 2,536 µs (394.3 fps) | +0.5% |
| Normal map | Not turned or flipped | 3,292 µs (303.8 fps) | 3,300 µs (303.0 fps) | +0.2% |
| Normal map | Flipped horizontally | 3,289 µs (304.0 fps) | 3,298 µs (303.2 fps) | +0.3% |
| Normal map | Flipped vertically | 3,289 µs (304.0 fps) | 3,300 µs (303.0 fps) | +0.3% |
| Normal map | Turned by 180 degrees | 3,309 µs (302.2 fps) | 3,318 µs (301.4 fps) | +0.3% |
| Normal map | Turned by 90 degrees | 3,311 µs (302.0 fps) | 3,319 µs (301.3 fps) | +0.2% |
| Normal map | Turned by 270 degrees | 3,310 µs (302.1 fps) | 3,319 µs (301.3 fps) | +0.3% |
| Normal map | Turned by 90 degrees and flipped | 3,309 µs (302.2 fps) | 3,318 µs (301.4 fps) | +0.3% |
| Ninja | Not turned or flipped | 3,489 µs (286.6 fps) | 3,473 µs (287.9 fps) | -0.5% |
| Ninja | Flipped horizontally | 3,507 µs (285.1 fps) | 3,478 µs (287.5 fps) | -0.8% |
| Ninja | Flipped vertically | 3,492 µs (286.4 fps) | 3,479 µs (287.4 fps) | -0.4% |
| Ninja | Turned by 180 degrees | 3,517 µs (284.3 fps) | 3,496 µs (286.0 fps) | -0.6% |
| Ninja | Turned by 90 degrees | 3,216 µs (310.9 fps) | 3,193 µs (313.2 fps) | -0.7% |
| Ninja | Turned by 270 degrees | 3,227 µs (309.9 fps) | 3,210 µs (311.5 fps) | -0.5% |
| Ninja | Turned by 90 degrees and flipped | 3,218 µs (310.8 fps) | 3,198 µs (312.7 fps) | -0.6% |

### Teensy 4.1: any scale and rotation

| Set | Transform | Render | Render minus background | Compared with not turned |
|---|---|---|---|---|
| Obelix | Not turned or scaled (the code for right angles) | 2,673 µs (374.1 fps) | 1,662 µs | 1.00 times |
| Obelix | Scale 1.01 | 2,972 µs (336.5 fps) | 1,961 µs | 1.18 times |
| Obelix | Turned by 1 degree | 3,456 µs (289.4 fps) | 2,445 µs | 1.47 times |
| Obelix | Turned by 45 degrees | 4,386 µs (228.0 fps) | 3,375 µs | 2.03 times |
| Obelix | Scale 0.5 | 1,708 µs (585.5 fps) | 697 µs | 0.42 times |
| Obelix | Scale 2 | 6,518 µs (153.4 fps) | 5,507 µs | 3.31 times |
| Obelix | Turned by 30 degrees, scale 2 | 10,269 µs (97.4 fps) | 9,258 µs | 5.57 times |
| Normal map | Not turned or scaled (the code for right angles) | 3,300 µs (303.0 fps) | 2,289 µs | 1.00 times |
| Normal map | Scale 1.01 | 3,541 µs (282.4 fps) | 2,530 µs | 1.11 times |
| Normal map | Turned by 1 degree | 4,057 µs (246.5 fps) | 3,046 µs | 1.33 times |
| Normal map | Turned by 45 degrees | 5,494 µs (182.0 fps) | 4,483 µs | 1.96 times |
| Normal map | Scale 0.5 | 1,979 µs (505.3 fps) | 968 µs | 0.42 times |
| Normal map | Scale 2 | 8,191 µs (122.1 fps) | 7,180 µs | 3.14 times |
| Normal map | Turned by 30 degrees, scale 2 | 13,180 µs (75.9 fps) | 12,169 µs | 5.32 times |

### T-Display S3: right angles, before and after

| Set | Orientation | Before | After | Change |
|---|---|---|---|---|
| No sprites (background only) | Not turned or flipped | 6,075 µs (164.6 fps) | 6,068 µs (164.8 fps) | -0.1% |
| Obelix | Not turned or flipped | 18,390 µs (54.4 fps) | 18,482 µs (54.1 fps) | +0.5% |
| Obelix | Flipped horizontally | 18,386 µs (54.4 fps) | 18,474 µs (54.1 fps) | +0.5% |
| Obelix | Flipped vertically | 18,381 µs (54.4 fps) | 18,491 µs (54.1 fps) | +0.6% |
| Obelix | Turned by 180 degrees | 18,493 µs (54.1 fps) | 18,574 µs (53.8 fps) | +0.4% |
| Obelix | Turned by 90 degrees | 17,907 µs (55.8 fps) | 17,966 µs (55.7 fps) | +0.3% |
| Obelix | Turned by 270 degrees | 17,949 µs (55.7 fps) | 17,998 µs (55.6 fps) | +0.3% |
| Obelix | Turned by 90 degrees and flipped | 17,906 µs (55.8 fps) | 17,962 µs (55.7 fps) | +0.3% |
| Normal map | Not turned or flipped | 23,321 µs (42.9 fps) | 23,399 µs (42.7 fps) | +0.3% |
| Normal map | Flipped horizontally | 23,308 µs (42.9 fps) | 23,392 µs (42.7 fps) | +0.4% |
| Normal map | Flipped vertically | 23,294 µs (42.9 fps) | 23,413 µs (42.7 fps) | +0.5% |
| Normal map | Turned by 180 degrees | 23,517 µs (42.5 fps) | 23,614 µs (42.3 fps) | +0.4% |
| Normal map | Turned by 90 degrees | 23,466 µs (42.6 fps) | 23,541 µs (42.5 fps) | +0.3% |
| Normal map | Turned by 270 degrees | 23,512 µs (42.5 fps) | 23,632 µs (42.3 fps) | +0.5% |
| Normal map | Turned by 90 degrees and flipped | 23,470 µs (42.6 fps) | 23,520 µs (42.5 fps) | +0.2% |
| Ninja | Not turned or flipped | 20,851 µs (48.0 fps) | 20,914 µs (47.8 fps) | +0.3% |
| Ninja | Flipped horizontally | 21,129 µs (47.3 fps) | 21,151 µs (47.3 fps) | +0.1% |
| Ninja | Flipped vertically | 21,031 µs (47.5 fps) | 21,050 µs (47.5 fps) | +0.1% |
| Ninja | Turned by 180 degrees | 21,400 µs (46.7 fps) | 21,409 µs (46.7 fps) | +0.0% |
| Ninja | Turned by 90 degrees | 19,973 µs (50.1 fps) | 19,960 µs (50.1 fps) | -0.1% |
| Ninja | Turned by 270 degrees | 20,089 µs (49.8 fps) | 20,067 µs (49.8 fps) | -0.1% |
| Ninja | Turned by 90 degrees and flipped | 19,893 µs (50.3 fps) | 19,913 µs (50.2 fps) | +0.1% |

### T-Display S3: any scale and rotation

| Set | Transform | Render | Render minus background | Compared with not turned |
|---|---|---|---|---|
| Obelix | Not turned or scaled (the code for right angles) | 18,482 µs (54.1 fps) | 12,414 µs | 1.00 times |
| Obelix | Scale 1.01 | 20,504 µs (48.8 fps) | 14,436 µs | 1.16 times |
| Obelix | Turned by 1 degree | 21,115 µs (47.4 fps) | 15,047 µs | 1.21 times |
| Obelix | Turned by 45 degrees | 29,221 µs (34.2 fps) | 23,153 µs | 1.87 times |
| Obelix | Scale 0.5 | 10,711 µs (93.4 fps) | 4,643 µs | 0.37 times |
| Obelix | Scale 2 | 49,901 µs (20.0 fps) | 43,833 µs | 3.53 times |
| Obelix | Turned by 30 degrees, scale 2 | 72,236 µs (13.8 fps) | 66,168 µs | 5.33 times |
| Normal map | Not turned or scaled (the code for right angles) | 23,399 µs (42.7 fps) | 17,331 µs | 1.00 times |
| Normal map | Scale 1.01 | 25,876 µs (38.6 fps) | 19,808 µs | 1.14 times |
| Normal map | Turned by 1 degree | 28,261 µs (35.4 fps) | 22,193 µs | 1.28 times |
| Normal map | Turned by 45 degrees | 38,774 µs (25.8 fps) | 32,706 µs | 1.89 times |
| Normal map | Scale 0.5 | 12,776 µs (78.3 fps) | 6,708 µs | 0.39 times |
| Normal map | Scale 2 | 67,036 µs (14.9 fps) | 60,968 µs | 3.52 times |
| Normal map | Turned by 30 degrees, scale 2 | 102,164 µs (9.8 fps) | 96,096 µs | 5.54 times |

### What the numbers show

- The code for right angles takes the same time as before: the changes are at
  most 0.8%, which is inside the difference between two builds (see "Teensy 4.1:
  the position of the code changes the time" and the 0.5 ms between two ESP32
  builds). The Ninja rows, whose code did not change, move by as much.
- A scale without rotation adds 11% to 18% to the time of the sprites on the
  Teensy 4.1 and 14% to 17% on the T-Display S3 (Scale 1.01 against not scaled).
- Any other transform adds 33% to 47% on the Teensy 4.1 and 22% to 28% on the
  T-Display S3 (Turned by 1 degree against not turned). The palette pixmap has
  the larger increase on the Teensy 4.1: the position of every pixel in the
  packed data is calculated with a multiplication by the width of the tile and
  one by the width of an index.
- A sprite that is turned by 45 degrees has bounds of about twice the pixels of
  the tile, and the pixels of the bounds outside the tile are still blended as
  transparent pixels: about 2 times the time of the sprite that is not turned.
  Bands (`DisplayObject::drawnAreas`), which a `Shape` has, are not written
  for a `Sprite`; they would reduce the pixels that are redrawn and sent, not
  the time to compose a line inside the bounds.

## LayeredSprite with any scale and rotation (1 January 2027)

A `LayeredSprite` is drawn with any scale and rotation of its global transform,
with nearest neighbour sampling (issue 171). The code that a `Sprite` had for
this was moved into `Matrix::invert`, `ClipRect::setPixelCentres` and
`AffineSpan`, which both classes now use, so the `Sprite` was measured again.
Measured with `../sdk-testing/043-sprite-benchmark` as in "Sprites with any
scale and rotation": a stage of 320x240 pixels composed into a display that
discards the pixels, the whole stage redrawn in every render, each time the
mean of 50 renders. Before is the SDK at commit `b734a59`, after is the code of
issue 171, each in its own firmware. Ninja is 63 `LayeredSprite`s of 24x32
pixels with their origin at their centre.

On the Teensy 4.1 each version was built twice (the environments `teensy41-new`
and `teensy41-new-align`, which place the code differently), because the
position of the code changes the time there. The tables give the mean of the
two builds.

The firmware of the SDK before the change was built with
`-DLAYERED_RIGHT_ANGLES`, which leaves out the transforms of the Ninja set
that are not right angles. After the upload of that firmware without the flag
the Teensy 4.1 did not start: the red LED flashed 9 times, which the
bootloader chip shows for a processor that it cannot take control of, and the
board needed its program button for the next upload. The flag is not proven
to be the remedy: the same happened once more on the same day after an upload
of the firmware for the measurements of issue 170, built in the environment
`teensy41-new` from source that had run on the board some hours before (see
"Sprites with bilinear sampling"). The cause is not known.

### Teensy 4.1: right angles, before and after

| Set | Orientation | Before | After | Change |
|---|---|---|---|---|
| Obelix | Not turned | 2,685 µs (372.4 fps) | 2,716 µs (368.2 fps) | +1.2% |
| Obelix | Flipped horizontally | 2,684 µs (372.5 fps) | 2,716 µs (368.3 fps) | +1.2% |
| Obelix | Flipped vertically | 2,685 µs (372.4 fps) | 2,716 µs (368.2 fps) | +1.2% |
| Obelix | Turned by 180 degrees | 2,694 µs (371.3 fps) | 2,724 µs (367.1 fps) | +1.1% |
| Obelix | Turned by 90 degrees | 2,548 µs (392.5 fps) | 2,572 µs (388.8 fps) | +0.9% |
| Obelix | Turned by 270 degrees | 2,548 µs (392.4 fps) | 2,572 µs (388.8 fps) | +0.9% |
| Obelix | Turned by 90 degrees and flipped | 2,549 µs (392.3 fps) | 2,572 µs (388.8 fps) | +0.9% |
| Normal map | Not turned | 3,332 µs (300.1 fps) | 3,372 µs (296.6 fps) | +1.2% |
| Normal map | Flipped horizontally | 3,330 µs (300.3 fps) | 3,370 µs (296.8 fps) | +1.2% |
| Normal map | Flipped vertically | 3,332 µs (300.1 fps) | 3,370 µs (296.7 fps) | +1.2% |
| Normal map | Turned by 180 degrees | 3,350 µs (298.5 fps) | 3,389 µs (295.1 fps) | +1.2% |
| Normal map | Turned by 90 degrees | 3,352 µs (298.4 fps) | 3,390 µs (294.9 fps) | +1.2% |
| Normal map | Turned by 270 degrees | 3,351 µs (298.4 fps) | 3,390 µs (295.0 fps) | +1.1% |
| Normal map | Turned by 90 degrees and flipped | 3,351 µs (298.4 fps) | 3,390 µs (295.0 fps) | +1.1% |
| Ninja | Not turned | 3,480 µs (287.3 fps) | 3,540 µs (282.5 fps) | +1.7% |
| Ninja | Flipped horizontally | 3,486 µs (286.9 fps) | 3,510 µs (284.9 fps) | +0.7% |
| Ninja | Flipped vertically | 3,502 µs (285.6 fps) | 3,546 µs (282.0 fps) | +1.2% |
| Ninja | Turned by 180 degrees | 3,508 µs (285.1 fps) | 3,594 µs (278.3 fps) | +2.5% |
| Ninja | Turned by 90 degrees | 3,200 µs (312.5 fps) | 3,284 µs (304.5 fps) | +2.7% |
| Ninja | Turned by 270 degrees | 3,231 µs (309.5 fps) | 3,332 µs (300.2 fps) | +3.1% |
| Ninja | Turned by 90 degrees and flipped | 3,290 µs (303.9 fps) | 3,278 µs (305.1 fps) | -0.4% |

The largest difference between the two builds of one version was 27 µs for
Obelix, 65 µs for Normal map and 167 µs for Ninja.

### T-Display S3: right angles, before and after

| Set | Orientation | Before | After | Change |
|---|---|---|---|---|
| Obelix | Not turned | 18,454 µs (54.2 fps) | 18,518 µs (54.0 fps) | +0.3% |
| Obelix | Flipped horizontally | 18,472 µs (54.1 fps) | 18,506 µs (54.0 fps) | +0.2% |
| Obelix | Flipped vertically | 18,459 µs (54.2 fps) | 18,515 µs (54.0 fps) | +0.3% |
| Obelix | Turned by 180 degrees | 18,578 µs (53.8 fps) | 18,620 µs (53.7 fps) | +0.2% |
| Obelix | Turned by 90 degrees | 17,935 µs (55.8 fps) | 17,980 µs (55.6 fps) | +0.3% |
| Obelix | Turned by 270 degrees | 18,005 µs (55.5 fps) | 18,047 µs (55.4 fps) | +0.2% |
| Obelix | Turned by 90 degrees and flipped | 17,927 µs (55.8 fps) | 17,976 µs (55.6 fps) | +0.3% |
| Normal map | Not turned | 23,389 µs (42.8 fps) | 23,469 µs (42.6 fps) | +0.3% |
| Normal map | Flipped horizontally | 23,396 µs (42.7 fps) | 23,454 µs (42.6 fps) | +0.2% |
| Normal map | Flipped vertically | 23,406 µs (42.7 fps) | 23,470 µs (42.6 fps) | +0.3% |
| Normal map | Turned by 180 degrees | 23,600 µs (42.4 fps) | 23,678 µs (42.2 fps) | +0.3% |
| Normal map | Turned by 90 degrees | 23,555 µs (42.5 fps) | 23,589 µs (42.4 fps) | +0.1% |
| Normal map | Turned by 270 degrees | 23,657 µs (42.3 fps) | 23,688 µs (42.2 fps) | +0.1% |
| Normal map | Turned by 90 degrees and flipped | 23,538 µs (42.5 fps) | 23,598 µs (42.4 fps) | +0.3% |
| Ninja | Not turned | 20,865 µs (47.9 fps) | 20,956 µs (47.7 fps) | +0.4% |
| Ninja | Flipped horizontally | 21,125 µs (47.3 fps) | 21,215 µs (47.1 fps) | +0.4% |
| Ninja | Flipped vertically | 21,047 µs (47.5 fps) | 21,141 µs (47.3 fps) | +0.4% |
| Ninja | Turned by 180 degrees | 21,391 µs (46.7 fps) | 21,488 µs (46.5 fps) | +0.5% |
| Ninja | Turned by 90 degrees | 19,959 µs (50.1 fps) | 20,040 µs (49.9 fps) | +0.4% |
| Ninja | Turned by 270 degrees | 20,059 µs (49.9 fps) | 20,144 µs (49.6 fps) | +0.4% |
| Ninja | Turned by 90 degrees and flipped | 19,948 µs (50.1 fps) | 19,985 µs (50.0 fps) | +0.2% |

### Sprite with any scale and rotation, before and after

| Board | Set | Transform | Before | After | Change |
|---|---|---|---|---|---|
| Teensy 4.1 | Obelix | Scale 1.01 | 2,990 µs (334.5 fps) | 3,042 µs (328.7 fps) | +1.8% |
| Teensy 4.1 | Obelix | Turned by 1 degree | 3,476 µs (287.7 fps) | 3,506 µs (285.3 fps) | +0.9% |
| Teensy 4.1 | Obelix | Turned by 45 degrees | 4,420 µs (226.3 fps) | 4,430 µs (225.7 fps) | +0.2% |
| Teensy 4.1 | Obelix | Scale 0.5 | 1,722 µs (580.6 fps) | 1,757 µs (569.2 fps) | +2.0% |
| Teensy 4.1 | Obelix | Scale 2 | 6,542 µs (152.8 fps) | 6,627 µs (150.9 fps) | +1.3% |
| Teensy 4.1 | Obelix | Turned by 30 degrees, scale 2 | 10,334 µs (96.8 fps) | 10,335 µs (96.8 fps) | +0.0% |
| Teensy 4.1 | Normal map | Scale 1.01 | 3,598 µs (278.0 fps) | 3,654 µs (273.7 fps) | +1.6% |
| Teensy 4.1 | Normal map | Turned by 1 degree | 4,081 µs (245.0 fps) | 4,132 µs (242.0 fps) | +1.3% |
| Teensy 4.1 | Normal map | Turned by 45 degrees | 5,553 µs (180.1 fps) | 5,556 µs (180.0 fps) | +0.1% |
| Teensy 4.1 | Normal map | Scale 0.5 | 2,012 µs (497.0 fps) | 2,054 µs (487.0 fps) | +2.1% |
| Teensy 4.1 | Normal map | Scale 2 | 8,296 µs (120.5 fps) | 8,380 µs (119.3 fps) | +1.0% |
| Teensy 4.1 | Normal map | Turned by 30 degrees, scale 2 | 13,278 µs (75.3 fps) | 13,257 µs (75.4 fps) | -0.2% |
| T-Display S3 | Obelix | Scale 1.01 | 20,528 µs (48.7 fps) | 20,599 µs (48.5 fps) | +0.3% |
| T-Display S3 | Obelix | Turned by 1 degree | 21,140 µs (47.3 fps) | 21,189 µs (47.2 fps) | +0.2% |
| T-Display S3 | Obelix | Turned by 45 degrees | 29,229 µs (34.2 fps) | 29,315 µs (34.1 fps) | +0.3% |
| T-Display S3 | Obelix | Scale 0.5 | 10,705 µs (93.4 fps) | 10,732 µs (93.2 fps) | +0.3% |
| T-Display S3 | Obelix | Scale 2 | 49,943 µs (20.0 fps) | 50,064 µs (20.0 fps) | +0.2% |
| T-Display S3 | Obelix | Turned by 30 degrees, scale 2 | 72,220 µs (13.8 fps) | 72,409 µs (13.8 fps) | +0.3% |
| T-Display S3 | Normal map | Scale 1.01 | 25,889 µs (38.6 fps) | 25,953 µs (38.5 fps) | +0.2% |
| T-Display S3 | Normal map | Turned by 1 degree | 28,282 µs (35.4 fps) | 28,354 µs (35.3 fps) | +0.3% |
| T-Display S3 | Normal map | Turned by 45 degrees | 38,793 µs (25.8 fps) | 38,894 µs (25.7 fps) | +0.3% |
| T-Display S3 | Normal map | Scale 0.5 | 12,788 µs (78.2 fps) | 12,854 µs (77.8 fps) | +0.5% |
| T-Display S3 | Normal map | Scale 2 | 67,075 µs (14.9 fps) | 67,288 µs (14.9 fps) | +0.3% |
| T-Display S3 | Normal map | Turned by 30 degrees, scale 2 | 102,202 µs (9.8 fps) | 102,664 µs (9.7 fps) | +0.5% |

### LayeredSprite with any scale and rotation

"Render minus background" is the time of the render minus the time of the
render without sprites in the same firmware. At a scale of 2 and at 45 degrees
the bounds of neighbouring sprites overlap and reach past the edge of the
stage, as for the `Sprite` sets.

| Board | Transform | Render | Render minus background | Compared with not turned |
|---|---|---|---|---|
| Teensy 4.1 | Not turned or scaled (the code for right angles) | 3,540 µs (282.5 fps) | 2,506 µs | 1.00 times |
| Teensy 4.1 | Scale 1.01 | 4,804 µs (208.1 fps) | 3,772 µs | 1.50 times |
| Teensy 4.1 | Turned by 1 degree | 5,312 µs (188.3 fps) | 4,278 µs | 1.71 times |
| Teensy 4.1 | Turned by 45 degrees | 6,258 µs (159.8 fps) | 5,224 µs | 2.08 times |
| Teensy 4.1 | Scale 0.5 | 2,703 µs (370.0 fps) | 1,670 µs | 0.67 times |
| Teensy 4.1 | Scale 2 | 10,512 µs (95.1 fps) | 9,480 µs | 3.78 times |
| Teensy 4.1 | Turned by 30 degrees, scale 2 | 14,494 µs (69.0 fps) | 13,461 µs | 5.37 times |
| T-Display S3 | Not turned or scaled (the code for right angles) | 20,956 µs (47.7 fps) | 14,870 µs | 1.00 times |
| T-Display S3 | Scale 1.01 | 21,662 µs (46.2 fps) | 15,576 µs | 1.05 times |
| T-Display S3 | Turned by 1 degree | 21,769 µs (45.9 fps) | 15,683 µs | 1.05 times |
| T-Display S3 | Turned by 45 degrees | 29,228 µs (34.2 fps) | 23,142 µs | 1.56 times |
| T-Display S3 | Scale 0.5 | 11,675 µs (85.7 fps) | 5,589 µs | 0.38 times |
| T-Display S3 | Scale 2 | 45,081 µs (22.2 fps) | 38,995 µs | 2.62 times |
| T-Display S3 | Turned by 30 degrees, scale 2 | 70,003 µs (14.3 fps) | 63,917 µs | 4.30 times |

### What the numbers show

- The code for right angles takes the same time as before. On the T-Display S3
  the changes are +0.1% to +0.5%. On the Teensy 4.1 they are -0.4% to
  +3.1% in the mean of two builds. The largest changes are in the Ninja set
  (+0.7% to +3.1%, at most 100 µs), whose `renderSpan` now tests the draw mode
  first. That is less than the difference between the two builds of one
  version (167 µs), so these measurements do not show whether the code for
  right angles of a `LayeredSprite` is slower on the Teensy 4.1 or not.
- A `Sprite` with a scale or a rotation takes the same time through `AffineSpan`
  as with the code it had of its own: -0.2% to +2.1% on the Teensy 4.1 and
  +0.2% to +0.5% on the T-Display S3.
- A `LayeredSprite` with a transform that is not a right angle takes 1.50
  times (scale 1.01) and 1.71 times (turned by 1 degree) the time of one that
  is not turned on the Teensy 4.1, and 1.05 and 1.05 times on the T-Display S3.
  On the Teensy 4.1 that is a larger increase than for a `Sprite` (1.11 to 1.47 times): each
  layer is clipped with divisions for each line, and each pixel takes two
  multiplications by the strides of the layer. A scale without rotation has no
  code of its own in a `LayeredSprite`, and it is not faster than a rotation by
  1 degree on the T-Display S3.

## Sprites with bilinear sampling (1 January 2027)

`Sprite::sampling(Sampling::bilinear)` mixes the 4 pixels of the tile that are
nearest to the centre of each display pixel (issue 170). Measured with
`../sdk-testing/043-sprite-benchmark` built with `-DBILINEAR`, as in "Sprites
with any scale and rotation": a stage of 320x240 pixels composed into a display
that discards the pixels, the whole stage redrawn in every render, each time
the mean of 50 renders. Obelix is 20 `Sprite`s of 37x55 pixels with a palette
(4 bits for each pixel, with transparent pixels around the figure), Normal map
is 48 `Sprite`s of 32x32 pixels without a palette (RGB888, all opaque).

Before is the SDK at commit `f6dd4c3`, after is the code of issue 170, each in
its own firmware. On the Teensy 4.1 each version was built twice
(`teensy41-new` and `teensy41-new-align`) and the tables give the mean. The
"before" times of the Teensy 4.1 are those of "LayeredSprite with any scale
and rotation", which measured the same source. A second measurement of that
source in `teensy41-new-align` gave the same times within 1 µs. The upload
of its `teensy41-new` build left the Teensy 4.1 with 9 flashes of the red LED
(the processor did not start), so that build was not measured again.

### Nearest sampling and right angles, before and after

| Board | Set | Transform | Before | After | Change |
|---|---|---|---|---|---|
| Teensy 4.1 | Obelix | Not turned or scaled | 2,716 µs (368.2 fps) | 2,687 µs (372.2 fps) | -1.1% |
| Teensy 4.1 | Obelix | Flipped horizontally | 2,716 µs (368.3 fps) | 2,686 µs (372.4 fps) | -1.1% |
| Teensy 4.1 | Obelix | Turned by 90 degrees | 2,572 µs (388.8 fps) | 2,548 µs (392.4 fps) | -0.9% |
| Teensy 4.1 | Obelix | Scale 1.01 | 3,042 µs (328.7 fps) | 3,025 µs (330.6 fps) | -0.6% |
| Teensy 4.1 | Obelix | Turned by 1 degree | 3,506 µs (285.3 fps) | 3,497 µs (286.0 fps) | -0.2% |
| Teensy 4.1 | Obelix | Turned by 45 degrees | 4,430 µs (225.7 fps) | 4,441 µs (225.2 fps) | +0.2% |
| Teensy 4.1 | Obelix | Scale 0.5 | 1,757 µs (569.2 fps) | 1,743 µs (573.7 fps) | -0.8% |
| Teensy 4.1 | Obelix | Scale 2 | 6,627 µs (150.9 fps) | 6,592 µs (151.7 fps) | -0.5% |
| Teensy 4.1 | Obelix | Turned by 30 degrees, scale 2 | 10,335 µs (96.8 fps) | 10,365 µs (96.5 fps) | +0.3% |
| Teensy 4.1 | Normal map | Not turned or scaled | 3,372 µs (296.6 fps) | 3,344 µs (299.1 fps) | -0.8% |
| Teensy 4.1 | Normal map | Flipped horizontally | 3,370 µs (296.8 fps) | 3,342 µs (299.3 fps) | -0.8% |
| Teensy 4.1 | Normal map | Turned by 90 degrees | 3,390 µs (294.9 fps) | 3,362 µs (297.4 fps) | -0.8% |
| Teensy 4.1 | Normal map | Scale 1.01 | 3,654 µs (273.7 fps) | 3,602 µs (277.6 fps) | -1.4% |
| Teensy 4.1 | Normal map | Turned by 1 degree | 4,132 µs (242.0 fps) | 4,126 µs (242.4 fps) | -0.2% |
| Teensy 4.1 | Normal map | Turned by 45 degrees | 5,556 µs (180.0 fps) | 5,578 µs (179.3 fps) | +0.4% |
| Teensy 4.1 | Normal map | Scale 0.5 | 2,054 µs (487.0 fps) | 2,024 µs (494.1 fps) | -1.4% |
| Teensy 4.1 | Normal map | Scale 2 | 8,380 µs (119.3 fps) | 8,288 µs (120.6 fps) | -1.1% |
| Teensy 4.1 | Normal map | Turned by 30 degrees, scale 2 | 13,257 µs (75.4 fps) | 13,354 µs (74.9 fps) | +0.7% |
| T-Display S3 | Obelix | Not turned or scaled | 18,505 µs (54.0 fps) | 18,544 µs (53.9 fps) | +0.2% |
| T-Display S3 | Obelix | Flipped horizontally | 18,520 µs (54.0 fps) | 18,545 µs (53.9 fps) | +0.1% |
| T-Display S3 | Obelix | Turned by 90 degrees | 18,006 µs (55.5 fps) | 18,018 µs (55.5 fps) | +0.1% |
| T-Display S3 | Obelix | Scale 1.01 | 20,539 µs (48.7 fps) | 20,584 µs (48.6 fps) | +0.2% |
| T-Display S3 | Obelix | Turned by 1 degree | 21,092 µs (47.4 fps) | 21,117 µs (47.4 fps) | +0.1% |
| T-Display S3 | Obelix | Turned by 45 degrees | 29,157 µs (34.3 fps) | 29,207 µs (34.2 fps) | +0.2% |
| T-Display S3 | Obelix | Scale 0.5 | 10,691 µs (93.5 fps) | 10,717 µs (93.3 fps) | +0.2% |
| T-Display S3 | Obelix | Scale 2 | 50,019 µs (20.0 fps) | 50,104 µs (20.0 fps) | +0.2% |
| T-Display S3 | Obelix | Turned by 30 degrees, scale 2 | 72,152 µs (13.9 fps) | 72,223 µs (13.8 fps) | +0.1% |
| T-Display S3 | Normal map | Not turned or scaled | 23,451 µs (42.6 fps) | 23,509 µs (42.5 fps) | +0.2% |
| T-Display S3 | Normal map | Flipped horizontally | 23,454 µs (42.6 fps) | 23,515 µs (42.5 fps) | +0.3% |
| T-Display S3 | Normal map | Turned by 90 degrees | 23,600 µs (42.4 fps) | 23,652 µs (42.3 fps) | +0.2% |
| T-Display S3 | Normal map | Scale 1.01 | 25,913 µs (38.6 fps) | 25,991 µs (38.5 fps) | +0.3% |
| T-Display S3 | Normal map | Turned by 1 degree | 28,212 µs (35.4 fps) | 28,264 µs (35.4 fps) | +0.2% |
| T-Display S3 | Normal map | Turned by 45 degrees | 38,664 µs (25.9 fps) | 38,757 µs (25.8 fps) | +0.2% |
| T-Display S3 | Normal map | Scale 0.5 | 12,784 µs (78.2 fps) | 12,810 µs (78.1 fps) | +0.2% |
| T-Display S3 | Normal map | Scale 2 | 67,206 µs (14.9 fps) | 67,348 µs (14.8 fps) | +0.2% |
| T-Display S3 | Normal map | Turned by 30 degrees, scale 2 | 102,028 µs (9.8 fps) | 102,192 µs (9.8 fps) | +0.2% |

### Bilinear sampling against nearest sampling

"Sprites" is the time of the render minus the time of the render without
sprites in the same firmware, so it is the time that the sprites add. At a
scale of 2 and at 45 degrees the bounds of neighbouring sprites overlap and
reach past the edge of the stage.

| Board | Set | Transform | Nearest | Bilinear | Sprites, nearest | Sprites, bilinear | Bilinear against nearest |
|---|---|---|---|---|---|---|---|
| Teensy 4.1 | Obelix | Scale 1.01 | 3,025 µs (330.6 fps) | 9,479 µs (105.5 fps) | 2,002 µs | 8,456 µs | 4.22 times |
| Teensy 4.1 | Obelix | Turned by 1 degree | 3,497 µs (286.0 fps) | 9,398 µs (106.4 fps) | 2,474 µs | 8,376 µs | 3.38 times |
| Teensy 4.1 | Obelix | Turned by 45 degrees | 4,441 µs (225.2 fps) | 10,198 µs (98.1 fps) | 3,418 µs | 9,176 µs | 2.68 times |
| Teensy 4.1 | Obelix | Scale 0.5 | 1,743 µs (573.7 fps) | 3,316 µs (301.6 fps) | 720 µs | 2,293 µs | 3.18 times |
| Teensy 4.1 | Obelix | Scale 2 | 6,592 µs (151.7 fps) | 26,905 µs (37.2 fps) | 5,570 µs | 25,882 µs | 4.65 times |
| Teensy 4.1 | Obelix | Turned by 30 degrees, scale 2 | 10,365 µs (96.5 fps) | 28,782 µs (34.7 fps) | 9,342 µs | 27,760 µs | 2.97 times |
| Teensy 4.1 | Normal map | Scale 1.01 | 3,602 µs (277.6 fps) | 11,532 µs (86.7 fps) | 2,580 µs | 10,509 µs | 4.07 times |
| Teensy 4.1 | Normal map | Turned by 1 degree | 4,126 µs (242.4 fps) | 11,468 µs (87.2 fps) | 3,104 µs | 10,446 µs | 3.37 times |
| Teensy 4.1 | Normal map | Turned by 45 degrees | 5,578 µs (179.3 fps) | 13,450 µs (74.4 fps) | 4,556 µs | 12,427 µs | 2.73 times |
| Teensy 4.1 | Normal map | Scale 0.5 | 2,024 µs (494.1 fps) | 3,438 µs (290.8 fps) | 1,002 µs | 2,416 µs | 2.41 times |
| Teensy 4.1 | Normal map | Scale 2 | 8,288 µs (120.6 fps) | 32,550 µs (30.7 fps) | 7,266 µs | 31,528 µs | 4.34 times |
| Teensy 4.1 | Normal map | Turned by 30 degrees, scale 2 | 13,354 µs (74.9 fps) | 37,143 µs (26.9 fps) | 12,332 µs | 36,120 µs | 2.93 times |
| T-Display S3 | Obelix | Scale 1.01 | 20,584 µs (48.6 fps) | 61,413 µs (16.3 fps) | 14,499 µs | 55,328 µs | 3.82 times |
| T-Display S3 | Obelix | Turned by 1 degree | 21,117 µs (47.4 fps) | 60,245 µs (16.6 fps) | 15,032 µs | 54,160 µs | 3.60 times |
| T-Display S3 | Obelix | Turned by 45 degrees | 29,207 µs (34.2 fps) | 68,068 µs (14.7 fps) | 23,122 µs | 61,983 µs | 2.68 times |
| T-Display S3 | Obelix | Scale 0.5 | 10,717 µs (93.3 fps) | 20,915 µs (47.8 fps) | 4,632 µs | 14,830 µs | 3.20 times |
| T-Display S3 | Obelix | Scale 2 | 50,104 µs (20.0 fps) | 177,798 µs (5.6 fps) | 44,019 µs | 171,713 µs | 3.90 times |
| T-Display S3 | Obelix | Turned by 30 degrees, scale 2 | 72,223 µs (13.8 fps) | 202,147 µs (4.9 fps) | 66,138 µs | 196,062 µs | 2.96 times |
| T-Display S3 | Normal map | Scale 1.01 | 25,991 µs (38.5 fps) | 76,796 µs (13.0 fps) | 19,906 µs | 70,711 µs | 3.55 times |
| T-Display S3 | Normal map | Turned by 1 degree | 28,264 µs (35.4 fps) | 74,720 µs (13.4 fps) | 22,179 µs | 68,635 µs | 3.09 times |
| T-Display S3 | Normal map | Turned by 45 degrees | 38,757 µs (25.8 fps) | 87,425 µs (11.4 fps) | 32,672 µs | 81,340 µs | 2.49 times |
| T-Display S3 | Normal map | Scale 0.5 | 12,810 µs (78.1 fps) | 22,400 µs (44.6 fps) | 6,725 µs | 16,315 µs | 2.43 times |
| T-Display S3 | Normal map | Scale 2 | 67,348 µs (14.8 fps) | 227,917 µs (4.4 fps) | 61,263 µs | 221,832 µs | 3.62 times |
| T-Display S3 | Normal map | Turned by 30 degrees, scale 2 | 102,192 µs (9.8 fps) | 261,413 µs (3.8 fps) | 96,107 µs | 255,328 µs | 2.66 times |

### What the numbers show

- Nearest sampling and right angles take the same time as before: the changes
  are -1.4% to +0.7% on the Teensy 4.1 and +0.1% to +0.3% on the
  T-Display S3, inside the difference between two builds. A first version
  set up each line of a sprite with nearest sampling through the function
  that bilinear sampling uses (`Sprite::_setLine`); sprites that were turned
  by 45 degrees, which have many short lines, then took up to 3.1% longer on
  the Teensy 4.1, so nearest sampling calls `AffineSpan::line` directly again.
- With bilinear sampling the sprites take 3.4 to 4.2 times the time of
  nearest sampling on the Teensy 4.1 and 3.1 to 3.8 times on the T-Display S3
  (scale 1.01 and turned by 1 degree, which cover nearly the pixels of the
  tile). For the Normal map set that is about 149 ns more for each pixel of a
  sprite on the Teensy 4.1 (about 90 processor cycles at 600 MHz) and 945 ns
  on the T-Display S3 (about 227 cycles at 240 MHz).
- At a scale of 2 the ratio is 2.9 to 4.6 times on the Teensy 4.1 and
  2.7 to 3.9 times on the T-Display S3. A scale without rotation has no
  code of its own with bilinear sampling.
- Three changes were measured on the Teensy 4.1 while the code was written
  (Obelix and Normal map, turned by 1 degree, first version 10,152 µs and
  14,866 µs):
  - The two colors of a mix in one multiplication (`mix8888`), and RGB888 and
    ARGB8888 read in the loop instead of through the function pointer of the
    format: 10,376 µs and 12,264 µs. Kept for the Normal map set.
  - The two palette indexes of a row read from one group of bytes, and no
    mixing when the 4 pixels have the same color: 9,538 µs and 11,559 µs. Kept.
  - The 4 pixels of the display pixel before kept, to read only the 2 new
    ones: 9,399 µs and 12,418 µs. Not kept: it was slower for the Normal map
    set, and its test for "the next column" was wrong at the end of a row.
- The time is in the number of instructions for each pixel (4 reads, 3 mixes of
  4 channels), not in one slow step. Ways to reduce it further that were not
  tried: a fraction of 4 bits with a table, a loop of its own for a scale
  without rotation (the row and its fraction are then the same along a line),
  and mixing only where the 4 pixels differ by more than a threshold.

## Bilinear sampling in 4 steps (1 January 2027)

After issue 170 three changes were made to the code that reads a tile for a
`Sprite`, measured as in "Sprites with bilinear sampling" (the same stage, sets
and benchmark, `../sdk-testing/043-sprite-benchmark` with `-DBILINEAR`):

- A loop of its own for bilinear sampling at a scale of 1 or more without
  rotation (`Pixmap::getPixelsBilinearScaled`): every pixel of a line mixes
  the same two rows of the tile, so each column of the tile is read and mixed
  once and used for all display pixels that it is part of.
- `Sampling::bilinear` has 4 steps from one pixel of the tile to the next and
  does not read the pixels with a share of 0 (a position on a row or a column
  of pixels). It is the default of a `Sprite`. The sampling with 256 steps, which
  was `Sampling::bilinear` in issue 170, is `Sampling::bilinearFine`.
- The loops for nearest sampling read RGB888 and ARGB8888 data directly, not
  through a function pointer for every pixel.

Before is the SDK at commit `3f9fc4e`, after is the code with these changes,
each in its own firmware. On the Teensy 4.1 each version was built twice
(`teensy41-new` and `teensy41-new-align`) and the tables give the mean.

### Nearest sampling and right angles, before and after

| Board | Set | Transform | Before | After | Change |
|---|---|---|---|---|---|
| Teensy 4.1 | Obelix | Not turned or scaled | 2,687 µs (372.2 fps) | 2,634 µs (379.7 fps) | -2.0% |
| Teensy 4.1 | Obelix | Turned by 90 degrees | 2,548 µs (392.4 fps) | 2,492 µs (401.4 fps) | -2.2% |
| Teensy 4.1 | Obelix | Scale 1.01 | 3,025 µs (330.6 fps) | 3,034 µs (329.7 fps) | +0.3% |
| Teensy 4.1 | Obelix | Turned by 1 degree | 3,497 µs (286.0 fps) | 3,506 µs (285.2 fps) | +0.3% |
| Teensy 4.1 | Obelix | Turned by 45 degrees | 4,441 µs (225.2 fps) | 4,442 µs (225.1 fps) | +0.0% |
| Teensy 4.1 | Obelix | Scale 2 | 6,592 µs (151.7 fps) | 6,602 µs (151.5 fps) | +0.1% |
| Teensy 4.1 | Obelix | Scale 0.5 | 1,743 µs (573.7 fps) | 1,753 µs (570.5 fps) | +0.6% |
| Teensy 4.1 | Obelix | Turned by 30 degrees, scale 2 | 10,365 µs (96.5 fps) | 10,237 µs (97.7 fps) | -1.2% |
| Teensy 4.1 | Normal map | Not turned or scaled | 3,344 µs (299.1 fps) | 2,862 µs (349.4 fps) | -14.4% |
| Teensy 4.1 | Normal map | Turned by 90 degrees | 3,362 µs (297.4 fps) | 2,882 µs (346.9 fps) | -14.3% |
| Teensy 4.1 | Normal map | Scale 1.01 | 3,602 µs (277.6 fps) | 3,383 µs (295.6 fps) | -6.1% |
| Teensy 4.1 | Normal map | Turned by 1 degree | 4,126 µs (242.4 fps) | 3,948 µs (253.3 fps) | -4.3% |
| Teensy 4.1 | Normal map | Turned by 45 degrees | 5,578 µs (179.3 fps) | 5,464 µs (183.0 fps) | -2.0% |
| Teensy 4.1 | Normal map | Scale 2 | 8,288 µs (120.6 fps) | 7,446 µs (134.3 fps) | -10.2% |
| Teensy 4.1 | Normal map | Scale 0.5 | 2,024 µs (494.1 fps) | 1,980 µs (504.9 fps) | -2.1% |
| Teensy 4.1 | Normal map | Turned by 30 degrees, scale 2 | 13,354 µs (74.9 fps) | 12,664 µs (79.0 fps) | -5.2% |
| T-Display S3 | Obelix | Not turned or scaled | 18,544 µs (53.9 fps) | 18,525 µs (54.0 fps) | -0.1% |
| T-Display S3 | Obelix | Turned by 90 degrees | 18,018 µs (55.5 fps) | 17,986 µs (55.6 fps) | -0.2% |
| T-Display S3 | Obelix | Scale 1.01 | 20,584 µs (48.6 fps) | 20,555 µs (48.6 fps) | -0.1% |
| T-Display S3 | Obelix | Turned by 1 degree | 21,117 µs (47.4 fps) | 21,684 µs (46.1 fps) | +2.7% |
| T-Display S3 | Obelix | Turned by 45 degrees | 29,207 µs (34.2 fps) | 29,759 µs (33.6 fps) | +1.9% |
| T-Display S3 | Obelix | Scale 2 | 50,104 µs (20.0 fps) | 50,026 µs (20.0 fps) | -0.2% |
| T-Display S3 | Obelix | Scale 0.5 | 10,717 µs (93.3 fps) | 10,729 µs (93.2 fps) | +0.1% |
| T-Display S3 | Obelix | Turned by 30 degrees, scale 2 | 72,223 µs (13.8 fps) | 73,658 µs (13.6 fps) | +2.0% |
| T-Display S3 | Normal map | Not turned or scaled | 23,509 µs (42.5 fps) | 18,733 µs (53.4 fps) | -20.3% |
| T-Display S3 | Normal map | Turned by 90 degrees | 23,652 µs (42.3 fps) | 18,882 µs (53.0 fps) | -20.2% |
| T-Display S3 | Normal map | Scale 1.01 | 25,991 µs (38.5 fps) | 21,149 µs (47.3 fps) | -18.6% |
| T-Display S3 | Normal map | Turned by 1 degree | 28,264 µs (35.4 fps) | 21,975 µs (45.5 fps) | -22.3% |
| T-Display S3 | Normal map | Turned by 45 degrees | 38,757 µs (25.8 fps) | 32,856 µs (30.4 fps) | -15.2% |
| T-Display S3 | Normal map | Scale 2 | 67,348 µs (14.8 fps) | 51,461 µs (19.4 fps) | -23.6% |
| T-Display S3 | Normal map | Scale 0.5 | 12,810 µs (78.1 fps) | 11,628 µs (86.0 fps) | -9.2% |
| T-Display S3 | Normal map | Turned by 30 degrees, scale 2 | 102,192 µs (9.8 fps) | 80,325 µs (12.4 fps) | -21.4% |

The Normal map set (RGB888) is faster in every row, because of the third
change. The Obelix set (a palette) is unchanged on the Teensy 4.1. On the
T-Display S3 its turned rows are 1.9% to 2.7% slower: the loop for a palette in
`Pixmap::getPixelsAffine` did not change, but its time there changes with the
code around it. With the loops for RGB888 and ARGB8888 inside that function the
Obelix rows were 5% slower, with those two as functions of their own 5% as
well, and with all three loops as functions of their own that are not inlined
(the code now) 3%.

### Bilinear sampling: 256 steps before, 4 steps and 256 steps after

| Board | Set | Transform | Before (256 steps) | `bilinear` (4 steps) | Change | `bilinearFine` (256 steps) | Change | Nearest | `bilinear` against nearest |
|---|---|---|---|---|---|---|---|---|---|
| Teensy 4.1 | Obelix | Scale 1.01 | 9,479 µs (105.5 fps) | 9,135 µs (109.5 fps) | -3.6% | 10,034 µs (99.7 fps) | +5.9% | 3,034 µs (329.7 fps) | 3.0 times |
| Teensy 4.1 | Obelix | Turned by 1 degree | 9,398 µs (106.4 fps) | 7,800 µs (128.2 fps) | -17.0% | 9,718 µs (102.9 fps) | +3.4% | 3,506 µs (285.2 fps) | 2.2 times |
| Teensy 4.1 | Obelix | Turned by 45 degrees | 10,198 µs (98.1 fps) | 9,170 µs (109.0 fps) | -10.1% | 10,507 µs (95.2 fps) | +3.0% | 4,442 µs (225.1 fps) | 2.1 times |
| Teensy 4.1 | Obelix | Scale 2 | 26,905 µs (37.2 fps) | 19,624 µs (51.0 fps) | -27.1% | 19,929 µs (50.2 fps) | -25.9% | 6,602 µs (151.5 fps) | 3.0 times |
| Teensy 4.1 | Obelix | Scale 0.5 | 3,316 µs (301.6 fps) | 3,249 µs (307.8 fps) | -2.0% | 3,404 µs (293.7 fps) | +2.7% | 1,753 µs (570.5 fps) | 1.9 times |
| Teensy 4.1 | Obelix | Turned by 30 degrees, scale 2 | 28,782 µs (34.7 fps) | 25,342 µs (39.5 fps) | -12.0% | 29,681 µs (33.7 fps) | +3.1% | 10,237 µs (97.7 fps) | 2.5 times |
| Teensy 4.1 | Normal map | Scale 1.01 | 11,532 µs (86.7 fps) | 8,438 µs (118.5 fps) | -26.8% | 9,158 µs (109.2 fps) | -20.6% | 3,383 µs (295.6 fps) | 2.5 times |
| Teensy 4.1 | Normal map | Turned by 1 degree | 11,468 µs (87.2 fps) | 9,740 µs (102.7 fps) | -15.1% | 12,218 µs (81.8 fps) | +6.5% | 3,948 µs (253.3 fps) | 2.5 times |
| Teensy 4.1 | Normal map | Turned by 45 degrees | 13,450 µs (74.4 fps) | 12,920 µs (77.4 fps) | -3.9% | 14,285 µs (70.0 fps) | +6.2% | 5,464 µs (183.0 fps) | 2.4 times |
| Teensy 4.1 | Normal map | Scale 2 | 32,550 µs (30.7 fps) | 20,122 µs (49.7 fps) | -38.2% | 20,194 µs (49.5 fps) | -38.0% | 7,446 µs (134.3 fps) | 2.7 times |
| Teensy 4.1 | Normal map | Scale 0.5 | 3,438 µs (290.8 fps) | 3,704 µs (270.0 fps) | +7.7% | 3,642 µs (274.6 fps) | +5.9% | 1,980 µs (504.9 fps) | 1.9 times |
| Teensy 4.1 | Normal map | Turned by 30 degrees, scale 2 | 37,143 µs (26.9 fps) | 35,693 µs (28.0 fps) | -3.9% | 39,892 µs (25.1 fps) | +7.4% | 12,664 µs (79.0 fps) | 2.8 times |
| T-Display S3 | Obelix | Scale 1.01 | 61,413 µs (16.3 fps) | 54,647 µs (18.3 fps) | -11.0% | 59,777 µs (16.7 fps) | -2.7% | 20,555 µs (48.6 fps) | 2.7 times |
| T-Display S3 | Obelix | Turned by 1 degree | 60,245 µs (16.6 fps) | 48,554 µs (20.6 fps) | -19.4% | 60,371 µs (16.6 fps) | +0.2% | 21,684 µs (46.1 fps) | 2.2 times |
| T-Display S3 | Obelix | Turned by 45 degrees | 68,068 µs (14.7 fps) | 58,774 µs (17.0 fps) | -13.7% | 68,239 µs (14.7 fps) | +0.3% | 29,759 µs (33.6 fps) | 2.0 times |
| T-Display S3 | Obelix | Scale 2 | 177,798 µs (5.6 fps) | 122,360 µs (8.2 fps) | -31.2% | 123,785 µs (8.1 fps) | -30.4% | 50,026 µs (20.0 fps) | 2.4 times |
| T-Display S3 | Obelix | Scale 0.5 | 20,915 µs (47.8 fps) | 20,094 µs (49.8 fps) | -3.9% | 21,001 µs (47.6 fps) | +0.4% | 10,729 µs (93.2 fps) | 1.9 times |
| T-Display S3 | Obelix | Turned by 30 degrees, scale 2 | 202,147 µs (4.9 fps) | 169,829 µs (5.9 fps) | -16.0% | 202,067 µs (4.9 fps) | -0.0% | 73,658 µs (13.6 fps) | 2.3 times |
| T-Display S3 | Normal map | Scale 1.01 | 76,796 µs (13.0 fps) | 56,587 µs (17.7 fps) | -26.3% | 59,303 µs (16.9 fps) | -22.8% | 21,149 µs (47.3 fps) | 2.7 times |
| T-Display S3 | Normal map | Turned by 1 degree | 74,720 µs (13.4 fps) | 60,265 µs (16.6 fps) | -19.3% | 74,868 µs (13.4 fps) | +0.2% | 21,975 µs (45.5 fps) | 2.7 times |
| T-Display S3 | Normal map | Turned by 45 degrees | 87,425 µs (11.4 fps) | 78,718 µs (12.7 fps) | -10.0% | 87,530 µs (11.4 fps) | +0.1% | 32,856 µs (30.4 fps) | 2.4 times |
| T-Display S3 | Normal map | Scale 2 | 227,917 µs (4.4 fps) | 134,152 µs (7.5 fps) | -41.1% | 131,673 µs (7.6 fps) | -42.2% | 51,461 µs (19.4 fps) | 2.6 times |
| T-Display S3 | Normal map | Scale 0.5 | 22,400 µs (44.6 fps) | 22,418 µs (44.6 fps) | +0.1% | 22,392 µs (44.7 fps) | -0.0% | 11,628 µs (86.0 fps) | 1.9 times |
| T-Display S3 | Normal map | Turned by 30 degrees, scale 2 | 261,413 µs (3.8 fps) | 231,313 µs (4.3 fps) | -11.5% | 260,760 µs (3.8 fps) | -0.2% | 80,325 µs (12.4 fps) | 2.9 times |

### What the numbers show

- A scale of 2 without rotation takes 27% to 41% less time than before with
  either sampling, because of the loop for a scale without rotation. The two
  samplings take the same time there (within 2%): each column is read once for
  two display pixels, so there are few reads left to leave out.
- `Sampling::bilinear` takes less time than the sampling of issue 170 in every
  row but one: 10% to 19% less for a sprite that is turned, except the Normal
  map set on the Teensy 4.1 turned by 45 degrees or by 30 degrees at scale 2
  (4% less), and 4% to 27% less at scale 1.01. The exception is the Normal map
  set at scale 0.5 on the Teensy 4.1 (8% more; the T-Display S3 has no change).
- `Sampling::bilinearFine` on the Teensy 4.1 takes 3% to 7% more time than the
  same sampling took before for a sprite that is turned and at scale 0.5, and
  6% more for the Obelix set at scale 1.01. The T-Display S3 has no such
  change (at most +0.4%). The cause and a change that removes most of it are
  in "The loops of each number of steps in their own function".
- A stage of sprites with `Sampling::bilinear` takes 1.9 to 3.0 times as long
  to compose as with nearest sampling.

### The loops of each number of steps in their own function (2 January 2027)

The cause of the longer times of `Sampling::bilinearFine` on the Teensy 4.1 was
looked for with `-DBILINEAR -DBILINEAR_ONLY`, one build for each variant.
Normal map set turned by 1 degree, `bilinearFine`: 11,450 µs (87.3 fps) with
the SDK at commit `3f9fc4e`, 12,266 µs (81.5 fps) with the code above.

- The instructions are the same. The function that mixes 4 pixels in 256 steps
  is the same instruction for instruction in both, and so are the loops for
  RGB888 and ARGB8888 with all 4 pixels inside the tile, with other registers.
- The position of the code is not the cause. With all code of the SDK moved by
  8, 16, 24 and 32 bytes no time changed by more than 2 µs, in either version.
  With the loops moved by 2, 4 and 6 bytes inside `Pixmap::getPixelsBilinear`
  the times of the Normal map set changed by 0.5% at most.
- The other code in the function is the cause. With the loops for 4 steps
  left out of `Pixmap::getPixelsBilinear` (8 loops, not 16) the time was
  11,515 µs (86.8 fps), 0.6% more than at commit `3f9fc4e`. With every loop as a
  function of its own that is not inlined it was 11,870 µs (84.2 fps), and the
  Obelix set with 4 steps took 4.6% longer than with the code above. With one
  function for each number of steps, each with the loops for all formats, it
  was 11,744 µs (85.2 fps) and no row with 4 steps took longer.
- Why the time of the same instructions changes with the other code in the
  function was not found. Padding between the function that mixes and the
  loops changed the times of the Obelix set by 1.8%, which fits a branch
  prediction that depends on the addresses of the branches; no measurement
  shows it.

`Pixmap::getPixelsBilinear` now calls `Pixmap::_getPixelsBilinearAs<Mix>`, one
function for each number of steps, not inlined. Before is the code above,
after is that change, measured as the tables above (the Teensy 4.1 as the mean
of two builds, the T-Display S3 with one build). Rows with nearest sampling and
right angles changed by 0.4% at most on both boards.

| Board | Set | Transform | `bilinear` before | `bilinear` after | Change | `bilinearFine` before | `bilinearFine` after | Change |
|---|---|---|---|---|---|---|---|---|
| Teensy 4.1 | Obelix | Scale 1.01 | 9,135 µs (109.5 fps) | 9,160 µs (109.2 fps) | +0.3% | 10,034 µs (99.7 fps) | 10,066 µs (99.3 fps) | +0.3% |
| Teensy 4.1 | Obelix | Turned by 1 degree | 7,800 µs (128.2 fps) | 7,713 µs (129.7 fps) | -1.1% | 9,718 µs (102.9 fps) | 9,607 µs (104.1 fps) | -1.1% |
| Teensy 4.1 | Obelix | Turned by 45 degrees | 9,170 µs (109.0 fps) | 9,153 µs (109.3 fps) | -0.2% | 10,507 µs (95.2 fps) | 10,410 µs (96.1 fps) | -0.9% |
| Teensy 4.1 | Obelix | Scale 2 | 19,624 µs (51.0 fps) | 19,666 µs (50.8 fps) | +0.2% | 19,929 µs (50.2 fps) | 19,984 µs (50.0 fps) | +0.3% |
| Teensy 4.1 | Obelix | Scale 0.5 | 3,249 µs (307.8 fps) | 3,220 µs (310.5 fps) | -0.9% | 3,404 µs (293.7 fps) | 3,387 µs (295.2 fps) | -0.5% |
| Teensy 4.1 | Obelix | Turned by 30 degrees, scale 2 | 25,342 µs (39.5 fps) | 24,851 µs (40.2 fps) | -1.9% | 29,681 µs (33.7 fps) | 29,122 µs (34.3 fps) | -1.9% |
| Teensy 4.1 | Normal map | Scale 1.01 | 8,438 µs (118.5 fps) | 8,478 µs (117.9 fps) | +0.5% | 9,158 µs (109.2 fps) | 9,140 µs (109.4 fps) | -0.2% |
| Teensy 4.1 | Normal map | Turned by 1 degree | 9,740 µs (102.7 fps) | 9,620 µs (103.9 fps) | -1.2% | 12,218 µs (81.8 fps) | 11,738 µs (85.2 fps) | -3.9% |
| Teensy 4.1 | Normal map | Turned by 45 degrees | 12,920 µs (77.4 fps) | 12,700 µs (78.7 fps) | -1.7% | 14,285 µs (70.0 fps) | 13,804 µs (72.4 fps) | -3.4% |
| Teensy 4.1 | Normal map | Scale 2 | 20,122 µs (49.7 fps) | 20,195 µs (49.5 fps) | +0.4% | 20,194 µs (49.5 fps) | 20,156 µs (49.6 fps) | -0.2% |
| Teensy 4.1 | Normal map | Scale 0.5 | 3,704 µs (270.0 fps) | 3,598 µs (277.9 fps) | -2.8% | 3,642 µs (274.6 fps) | 3,515 µs (284.5 fps) | -3.5% |
| Teensy 4.1 | Normal map | Turned by 30 degrees, scale 2 | 35,693 µs (28.0 fps) | 34,569 µs (28.9 fps) | -3.1% | 39,892 µs (25.1 fps) | 37,742 µs (26.5 fps) | -5.4% |
| T-Display S3 | Obelix | Scale 1.01 | 54,647 µs (18.3 fps) | 54,718 µs (18.3 fps) | +0.1% | 59,777 µs (16.7 fps) | 59,828 µs (16.7 fps) | +0.1% |
| T-Display S3 | Obelix | Turned by 1 degree | 48,554 µs (20.6 fps) | 48,687 µs (20.5 fps) | +0.3% | 60,371 µs (16.6 fps) | 61,125 µs (16.4 fps) | +1.2% |
| T-Display S3 | Obelix | Turned by 45 degrees | 58,774 µs (17.0 fps) | 59,055 µs (16.9 fps) | +0.5% | 68,239 µs (14.7 fps) | 69,006 µs (14.5 fps) | +1.1% |
| T-Display S3 | Obelix | Scale 2 | 122,360 µs (8.2 fps) | 122,455 µs (8.2 fps) | +0.1% | 123,785 µs (8.1 fps) | 123,846 µs (8.1 fps) | +0.0% |
| T-Display S3 | Obelix | Scale 0.5 | 20,094 µs (49.8 fps) | 20,290 µs (49.3 fps) | +1.0% | 21,001 µs (47.6 fps) | 21,339 µs (46.9 fps) | +1.6% |
| T-Display S3 | Obelix | Turned by 30 degrees, scale 2 | 169,829 µs (5.9 fps) | 169,511 µs (5.9 fps) | -0.2% | 202,067 µs (4.9 fps) | 203,660 µs (4.9 fps) | +0.8% |
| T-Display S3 | Normal map | Scale 1.01 | 56,587 µs (17.7 fps) | 56,658 µs (17.6 fps) | +0.1% | 59,303 µs (16.9 fps) | 59,288 µs (16.9 fps) | -0.0% |
| T-Display S3 | Normal map | Turned by 1 degree | 60,265 µs (16.6 fps) | 59,112 µs (16.9 fps) | -1.9% | 74,868 µs (13.4 fps) | 76,026 µs (13.2 fps) | +1.5% |
| T-Display S3 | Normal map | Turned by 45 degrees | 78,718 µs (12.7 fps) | 77,551 µs (12.9 fps) | -1.5% | 87,530 µs (11.4 fps) | 89,158 µs (11.2 fps) | +1.9% |
| T-Display S3 | Normal map | Scale 2 | 134,152 µs (7.5 fps) | 134,181 µs (7.5 fps) | +0.0% | 131,673 µs (7.6 fps) | 131,666 µs (7.6 fps) | -0.0% |
| T-Display S3 | Normal map | Scale 0.5 | 22,418 µs (44.6 fps) | 22,082 µs (45.3 fps) | -1.5% | 22,392 µs (44.7 fps) | 22,782 µs (43.9 fps) | +1.7% |
| T-Display S3 | Normal map | Turned by 30 degrees, scale 2 | 231,313 µs (4.3 fps) | 226,230 µs (4.4 fps) | -2.2% | 260,760 µs (3.8 fps) | 264,399 µs (3.8 fps) | +1.4% |

- Teensy 4.1: `bilinearFine` takes 1% to 5% less time for a sprite that is
  turned or at scale 0.5, and is then 1% to 3% slower than the 256 steps of
  commit `3f9fc4e` (before the change: 3% to 7%). `bilinear` takes up to 3%
  less time and is slower in no row by more than 0.5%.
- T-Display S3: `bilinearFine` takes 1% to 2% more time for a sprite that is
  turned or at scale 0.5. `bilinear` takes 2% less time for the Normal map set
  turned, and up to 1% more for the Obelix set.
- The rows at scale 1.01 and 2 use `Pixmap::getPixelsBilinearScaled`, which
  did not change. Its loops for both numbers of steps are still in one
  function; whether it has the same effect was not measured. The Obelix set at
  scale 1.01 with `bilinearFine` on the Teensy 4.1 is 6% slower than at commit
  `3f9fc4e`, which drew that scale with the loop for any transform.

### Other numbers of steps, and mixing without multiplication

Measured before the decision for 4 steps, with the number of steps as a
compile-time setting (one build of `teensy41-new-align` and one of the
T-Display S3 for each variant, so differences under 1% say nothing). "Skip"
is the test for a fraction of 0 that leaves out the pixels with a share of 0.
"No multiplication" mixes with shifts, masks and additions, which is possible
with 4 steps.

| Board | Set | Transform | 256 steps | 256, skip | 16 steps | 16, skip | 4 steps | 4, no multiplication | 4, skip | 4, skip, no multiplication |
|---|---|---|---|---|---|---|---|---|---|---|
| Teensy 4.1 | Obelix | Scale 1.01 | 9,954 µs (100.5 fps) | 9,964 µs (100.4 fps) | 9,922 µs (100.8 fps) | 9,800 µs (102.0 fps) | 9,777 µs (102.3 fps) | 9,936 µs (100.6 fps) | 9,133 µs (109.5 fps) | 9,395 µs (106.4 fps) |
| Teensy 4.1 | Obelix | Turned by 1 degree | 8,883 µs (112.6 fps) | 9,334 µs (107.1 fps) | 8,843 µs (113.1 fps) | 8,641 µs (115.7 fps) | 8,649 µs (115.6 fps) | 9,319 µs (107.3 fps) | 7,762 µs (128.8 fps) | 8,104 µs (123.4 fps) |
| Teensy 4.1 | Obelix | Scale 2 | 19,599 µs (51.0 fps) | 19,616 µs (51.0 fps) | 19,638 µs (50.9 fps) | 19,640 µs (50.9 fps) | 19,724 µs (50.7 fps) | 20,142 µs (49.6 fps) | 19,640 µs (50.9 fps) | 20,147 µs (49.6 fps) |
| Teensy 4.1 | Obelix | Turned by 30 degrees, scale 2 | 26,940 µs (37.1 fps) | 28,471 µs (35.1 fps) | 26,857 µs (37.2 fps) | 26,497 µs (37.7 fps) | 26,275 µs (38.1 fps) | 28,578 µs (35.0 fps) | 25,255 µs (39.6 fps) | 26,757 µs (37.4 fps) |
| Teensy 4.1 | Normal map | Scale 1.01 | 9,021 µs (110.9 fps) | 8,840 µs (113.1 fps) | 9,122 µs (109.6 fps) | 8,773 µs (114.0 fps) | 9,033 µs (110.7 fps) | 9,335 µs (107.1 fps) | 8,306 µs (120.4 fps) | 8,825 µs (113.3 fps) |
| Teensy 4.1 | Normal map | Turned by 1 degree | 11,710 µs (85.4 fps) | 11,033 µs (90.6 fps) | 10,549 µs (94.8 fps) | 10,494 µs (95.3 fps) | 10,326 µs (96.8 fps) | 11,923 µs (83.9 fps) | 9,603 µs (104.1 fps) | 10,210 µs (97.9 fps) |
| Teensy 4.1 | Normal map | Scale 2 | 19,832 µs (50.4 fps) | 19,520 µs (51.2 fps) | 20,059 µs (49.9 fps) | 19,709 µs (50.7 fps) | 20,209 µs (49.5 fps) | 21,387 µs (46.8 fps) | 19,692 µs (50.8 fps) | 21,501 µs (46.5 fps) |
| Teensy 4.1 | Normal map | Turned by 30 degrees, scale 2 | 37,936 µs (26.4 fps) | 35,496 µs (28.2 fps) | 33,805 µs (29.6 fps) | 33,648 µs (29.7 fps) | 33,292 µs (30.0 fps) | 39,244 µs (25.5 fps) | 33,446 µs (29.9 fps) | 38,156 µs (26.2 fps) |
| T-Display S3 | Obelix | Scale 1.01 | 59,700 µs (16.8 fps) | 59,791 µs (16.7 fps) | 59,680 µs (16.8 fps) | 59,102 µs (16.9 fps) | 58,813 µs (17.0 fps) | 59,895 µs (16.7 fps) | 55,256 µs (18.1 fps) | 57,124 µs (17.5 fps) |
| T-Display S3 | Obelix | Turned by 1 degree | 59,589 µs (16.8 fps) | 60,946 µs (16.4 fps) | 57,230 µs (17.5 fps) | 55,029 µs (18.2 fps) | 56,348 µs (17.7 fps) | 61,053 µs (16.4 fps) | 48,162 µs (20.8 fps) | 50,327 µs (19.9 fps) |
| T-Display S3 | Obelix | Scale 2 | 123,352 µs (8.1 fps) | 122,999 µs (8.1 fps) | 124,212 µs (8.1 fps) | 123,636 µs (8.1 fps) | 123,611 µs (8.1 fps) | 127,679 µs (7.8 fps) | 123,358 µs (8.1 fps) | 127,620 µs (7.8 fps) |
| T-Display S3 | Obelix | Turned by 30 degrees, scale 2 | 199,507 µs (5.0 fps) | 204,052 µs (4.9 fps) | 191,890 µs (5.2 fps) | 176,134 µs (5.7 fps) | 189,025 µs (5.3 fps) | 205,367 µs (4.9 fps) | 168,349 µs (5.9 fps) | 178,745 µs (5.6 fps) |
| T-Display S3 | Normal map | Scale 1.01 | 59,488 µs (16.8 fps) | 59,288 µs (16.9 fps) | 59,576 µs (16.8 fps) | 58,740 µs (17.0 fps) | 60,743 µs (16.5 fps) | 65,605 µs (15.2 fps) | 55,774 µs (17.9 fps) | 63,054 µs (15.9 fps) |
| T-Display S3 | Normal map | Turned by 1 degree | 71,539 µs (14.0 fps) | 75,923 µs (13.2 fps) | 73,213 µs (13.7 fps) | 68,720 µs (14.6 fps) | 68,664 µs (14.6 fps) | 75,319 µs (13.3 fps) | 59,614 µs (16.8 fps) | 62,027 µs (16.1 fps) |
| T-Display S3 | Normal map | Scale 2 | 133,798 µs (7.5 fps) | 132,982 µs (7.5 fps) | 134,989 µs (7.4 fps) | 136,012 µs (7.4 fps) | 141,756 µs (7.1 fps) | 155,751 µs (6.4 fps) | 134,768 µs (7.4 fps) | 155,475 µs (6.4 fps) |
| T-Display S3 | Normal map | Turned by 30 degrees, scale 2 | 249,114 µs (4.0 fps) | 265,077 µs (3.8 fps) | 255,802 µs (3.9 fps) | 244,019 µs (4.1 fps) | 240,389 µs (4.2 fps) | 265,889 µs (3.8 fps) | 225,243 µs (4.4 fps) | 244,390 µs (4.1 fps) |

- Mixing without multiplication is slower in every row (1% to 18%): a
  multiplication takes 1 cycle on the Teensy 4.1 and about 2 on the ESP32-S3,
  and the operations that replace it take more.
- The skip is a gain with 4 steps (a fraction is 0 for one pixel in 4), a
  small gain with 16 steps and a loss in most rows with 256 steps, where the
  test costs more than the rare skip saves. So `bilinearFine` has no skip.
- 4 steps with the skip are faster than 16 steps with the skip in every row
  of a turned sprite.

Pictures of sprites at their own size (scale 1.1, 1.3 x 0.8, turned by 30
degrees) on an RGB565 display, rendered on the host with 256, 32, 16, 8 and 4
steps: the largest difference from 256 steps in a color channel was 17 of 255
with 32 steps, 25 with 16, 33 with 8 and 74 with 4, on 3% to 21% of the pixels
of the stage, and the maintainer saw almost no difference between 256 and 4
steps. A picture with soft gradients at scale 16 shows bands with 8 and 4
steps.

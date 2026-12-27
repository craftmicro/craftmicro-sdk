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

## Teensy 3.6, ILI9341 320x240 on SPI

180 MHz, SPI at 30 MHz (the highest clock without overclocking the bus),
`ILI9341_t3_display.h`, SDK at `9899a91` (26 December 2026). The bus time of a
full redraw is 41.0 ms.

| Adapter | Idle | Animated | Full redraw |
|---|---|---|---|
| `ILI9341_t3_display.h` | 129 µs (7,752 fps) | 9,733 µs (102.7 fps) | 82,424 µs (12.1 fps) |

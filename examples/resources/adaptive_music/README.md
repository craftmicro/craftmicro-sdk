# Adaptive music of the examples

The files in this folder are the source of `../neon_techno.h`, the music that
`examples/015-adaptive-music` plays.

| File | Content |
| --- | --- |
| `neon_techno.xm` | The module: "Neon Techno" by Drozerix, which is in the public domain. It is the artist's file, unchanged: 4 channels, 20 patterns, 9 instruments, 53.5 kB |
| `neon_techno.json` | The description of its adaptive music: layers, mixes and sections |

## Sections, layers and mixes

The song's pattern order has 31 positions. The sections use six of them:

| Section | Positions | Content |
| --- | --- | --- |
| `intro` | 2 and 3 | Drums and bass, with a long quiet note |
| `build` | 7 | Adds the chords |
| `solo` | 14 and 15 | Every channel, with a melody that uses vibrato |
| `main` | 9 and 10 | Every channel, with a note of the melody in every row |

The module has one part of the music in each channel, so each layer is one
channel: `chords` (channel 1), `drums` (2), `bass` (3) and `lead` (4).

The mixes are made for the section `main`. Each adds a layer to the one
before: `beat` (drums), `groove` (adds bass), `chords` (adds chords) and
`full` (every layer).

A beat is 4 rows and a bar is 4 beats, so a bar is 16 rows (1.9 seconds) and a
pattern is 4 bars.

## Making the header again

To make `../neon_techno.h` again after changing the description, run this in a
checkout of [craftmicro-libxm](https://github.com/craftmicro/craftmicro-libxm).
`pack.sh` finds the description because it has the module's name:

```bash
SAMPLE_TYPE=int8_t sh fastmix/tools/pack.sh <this folder>/neon_techno.xm <this folder>/../neon_techno.h neon_techno
```

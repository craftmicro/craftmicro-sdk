#!/usr/bin/env python3
"""Generates engine.wav: a short engine sound that loops without a step and
is meant to be played at a changing pitch.

Usage: python3 make_engine.py [output.wav]

The sound is 0.4 seconds at 16000 Hz. Every part of it is a sine wave whose
frequency is a multiple of 2.5 Hz, so each part completes a whole number of
cycles in 0.4 seconds and the end joins the start exactly.

  - The firing of the cylinders: 80 Hz and its harmonics. The harmonics
    between 300 Hz and 1500 Hz are made stronger, as the resonance of an
    exhaust pipe does. Most of the sound's energy is there and not at the
    bottom, because small loudspeakers do not reproduce tones below about
    150 Hz.
  - Unevenness: weaker tones half way between those harmonics, as an engine
    whose cylinders do not fire equally has.
  - Mechanical and exhaust noise: 300 tones with random phases between 300 Hz
    and 4000 Hz, made louder and quieter 80 times per second.
"""
import math
import random
import struct
import sys
import wave

RATE = 16000
FRAMES = 6400  # 0.4 s
FIRING = 80.0  # Hz


def resonance(frequency):
    """Gain of the exhaust resonance: up to 4 around 700 Hz."""
    return 1.0 + 3.0 * math.exp(-((math.log2(frequency / 700.0)) ** 2) / 1.2)


random.seed(7)
parts = []  # (frequency, amplitude, phase)
for h in range(1, 40):
    f = FIRING * h
    parts.append((f, resonance(f) / h ** 0.8, random.uniform(0, 2 * math.pi)))
for h in range(1, 40):
    f = FIRING * h - 40.0
    parts.append((f, 0.4 * resonance(f) / h ** 0.8, random.uniform(0, 2 * math.pi)))
noise = [(2.5 * random.randint(120, 1600), random.uniform(0, 2 * math.pi))
         for _ in range(300)]

values = []
for i in range(FRAMES):
    t = i / RATE
    v = sum(a * math.sin(2 * math.pi * f * t + p) for f, a, p in parts)
    n = sum(math.sin(2 * math.pi * f * t + p) for f, p in noise) / 40.0
    # The noise is loudest just after each firing
    burst = math.exp(-6.0 * ((t * FIRING) % 1.0))
    values.append(v + n * burst * 1.5)

peak = max(abs(v) for v in values)
out = sys.argv[1] if len(sys.argv) > 1 else "engine.wav"
with wave.open(out, "wb") as w:
    w.setnchannels(1)
    w.setsampwidth(2)
    w.setframerate(RATE)
    w.writeframes(b"".join(struct.pack("<h", int(v / peak * 30000)) for v in values))

"""The medpack's sounds (weapon 49, Strategy's Medic), made from nothing but arithmetic (no recording, nothing to credit or license).

  h9/medpack/open.wav     the medpack readied (its draw, and a heal starting): a latch click and a soft rising charge
  h9/medpack/channel.wav  the heal channel: a warm low hum that rises a little, a slow shimmer over it and a pulse four times a
                          second, 1.6 seconds with soft ends (st_medpack_channel's 1.5 and a tail); the client stops it on the
                          weapon channel when a heal is broken off
  h9/medpack/done.wav     a heal completed: a soft three-note rising chime (a major arpeggio), bell-like partials
  h9/medpack/denied.wav   refused (nobody to heal, full health, an enemy, cooling down, no charges): two short low buzzes, falling

These are played by the client (reTS/cl_dll/ev_ts.cpp EV_H9StWork) at their own speed. 22050 Hz, mono, 16 bit. Plain Python (no
numpy): sines and biquad band filters on seeded noise, so every run writes the same bytes.

usage: py -3 make_sounds.py <out dir>      (writes <out dir>/h9/medpack/{open,channel,done,denied}.wav)
"""
import math
import os
import random
import struct
import sys
import wave

out = sys.argv[1]
SR = 22050
rng = random.Random(4949)


def biquad(x, kind, f, q=0.707):
    """An RBJ low-pass or high-pass filter over the samples."""
    w = 2 * math.pi * f / SR
    a = math.sin(w) / (2 * q)
    c = math.cos(w)
    if kind == "lp":
        b0, b1, b2 = (1 - c) / 2, 1 - c, (1 - c) / 2
    else:
        b0, b1, b2 = (1 + c) / 2, -(1 + c), (1 + c) / 2
    a0, a1, a2 = 1 + a, -2 * c, 1 - a
    y, x1, x2, y1, y2 = [], 0.0, 0.0, 0.0, 0.0
    for v in x:
        o = (b0 * v + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2) / a0
        x2, x1, y2, y1 = x1, v, y1, o
        y.append(o)
    return y


def band(x, lo, hi):
    for _ in range(2):
        x = biquad(biquad(x, "hp", lo), "lp", hi)
    return x


def norm(x):
    m = max(abs(v) for v in x) or 1.0
    return [v / m for v in x]


def ends(x, in_ms, out_ms):
    a, b, n = int(SR * in_ms / 1000), int(SR * out_ms / 1000), len(x)
    return [v * (min(1.0, i / a) ** 2 if a else 1.0) * (min(1.0, (n - 1 - i) / b) ** 2 if b else 1.0) for i, v in enumerate(x)]


def save(rel, x, peak_db):
    k = (10 ** (peak_db / 20)) / (max(abs(v) for v in x) or 1.0)
    path = f"{out}/{rel}"
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(SR)
        w.writeframes(b"".join(struct.pack("<h", int(round(max(-1.0, min(1.0, v * k)) * 32767))) for v in x))


def click(n, at=0, length=70, lo=1200, hi=7000):
    y = [0.0] * n
    for k in range(length):
        if at + k < n:
            y[at + k] = math.exp(-k / 9.0) * rng.gauss(0, 1)
    return norm(band(y, lo, hi))


def sweep(n, f0, f1, start, dur, shape=2):
    """A sine gliding from f0 to f1, a sine-power swell over its length."""
    y, ph = [0.0] * n, 0.0
    a, b = int(start * SR), min(n, int((start + dur) * SR))
    for i in range(a, b):
        u = (i - a) / max(1, b - a)
        ph += 2 * math.pi * (f0 + (f1 - f0) * u) / SR
        y[i] = math.sin(ph) * math.sin(math.pi * u) ** shape
    return y


def bell(n, f, start, dur):
    """A soft bell: a few inharmonic partials, a quick attack and a long fall."""
    y = [0.0] * n
    a = int(start * SR)
    for i in range(a, min(n, a + int(dur * SR))):
        t = (i - a) / SR
        env = min(1.0, t / 0.004) * math.exp(-t / (dur * 0.35))
        y[i] = env * (math.sin(2 * math.pi * f * t) + 0.35 * math.sin(2 * math.pi * f * 2.0 * t) + 0.12 * math.sin(2 * math.pi * f * 3.01 * t))
    return y


# open: a latch click, then a soft charge rising from 300 to 900 Hz with a breath of filtered noise
n = int(SR * 0.32)
c = click(n)
rise = sweep(n, 300, 900, 0.03, 0.27, 1)
air = norm(band([rng.gauss(0, 1) for _ in range(n)], 2500, 6000))
opened = [0.7 * c[i] + 0.6 * rise[i] + 0.12 * air[i] * math.sin(math.pi * i / n) for i in range(n)]
save("h9/medpack/open.wav", ends(opened, 1, 30), -6.0)

# channel: 1.6 s; a hum on 110 Hz with its 2nd and 3rd harmonics, rising 8 %; a shimmer (two close high sines beating); a pulse at 4 Hz
n = int(SR * 1.6)
chan, ph = [], 0.0
shimmer = norm(band([rng.gauss(0, 1) for _ in range(n)], 3000, 7000))
for i in range(n):
    t = i / SR
    f = 110.0 * (1.0 + 0.08 * t / 1.6)
    ph += 2 * math.pi * f / SR
    hum = math.sin(ph) + 0.45 * math.sin(2 * ph) + 0.2 * math.sin(3 * ph + 0.4)
    pulse = 0.75 + 0.25 * math.sin(2 * math.pi * 4 * t) ** 2
    high = 0.18 * (math.sin(2 * math.pi * 1320 * t) * math.sin(2 * math.pi * 1327 * t)) + 0.05 * shimmer[i]
    chan.append((0.55 * hum + high) * pulse)
save("h9/medpack/channel.wav", ends(chan, 60, 220), -7.0)

# done: three bell notes rising, C6 E6 G6 (1046.5, 1318.5, 1568 Hz), 90 ms apart
n = int(SR * 0.9)
notes = [bell(n, f, 0.09 * k, 0.75) for k, f in enumerate((1046.5, 1318.5, 1568.0))]
done = [0.8 * notes[0][i] + 0.8 * notes[1][i] + 0.9 * notes[2][i] for i in range(n)]
save("h9/medpack/done.wav", ends(done, 1, 120), -6.0)

# denied: two short low buzzes, the second lower (a square-ish wave through a low-pass)
n = int(SR * 0.36)
buzz = [0.0] * n
for k, (f, start) in enumerate(((220.0, 0.0), (165.0, 0.18))):
    a, b = int(start * SR), int((start + 0.14) * SR)
    for i in range(a, min(n, b)):
        t = (i - a) / SR
        u = (i - a) / (b - a)
        s = math.sin(2 * math.pi * f * t)
        buzz[i] += (1 if s >= 0 else -1) * 0.6 * math.sin(math.pi * u) ** 0.5
buzz = biquad(biquad(buzz, "lp", 1400), "lp", 1400)
save("h9/medpack/denied.wav", ends(buzz, 2, 20), -8.0)

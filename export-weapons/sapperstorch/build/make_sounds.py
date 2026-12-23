"""Strategy's two tools' sounds, made from nothing but arithmetic (no recording, nothing to credit or license).

  h9/sapperstorch/work.wav  a stroke of the Sapper's Torch: the roar and hiss of a cutting flame with a few crackles of slag,
                            0.3 seconds with soft ends, so that one every 0.2 seconds (TS_STWORK_TORCH_RATE, each cutting the
                            last on the weapon channel) is heard as one steady flame while the trigger is held
  h9/buildkit/open.wav      the construction kit's chirp as its build menu opens: a soft click and two rising tones

These are played by the client (reTS/cl_dll/ev_ts.cpp EV_H9StWork) at their own speed: not stored slow as a TS fire sound is.
22050 Hz, mono, 16 bit. Plain Python (no numpy): biquad band filters on seeded noise.

usage: py -3 make_sounds.py <out dir>      (writes <out dir>/h9/sapperstorch/work.wav and <out dir>/h9/buildkit/open.wav; deterministic)
"""
import math
import os
import random
import struct
import sys
import wave

out = sys.argv[1]
SR = 22050
rng = random.Random(4747)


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


# the torch: a low roar (brown noise), a bright hiss (band noise with a slow flutter) and slag crackles (short clicks)
n = int(SR * 0.3)
brown, acc = [], 0.0
for _ in range(n):
    acc = acc * 0.995 + rng.gauss(0, 1)
    brown.append(acc)
roar = norm(band(brown, 60, 900))
hiss = norm(band([rng.gauss(0, 1) for _ in range(n)], 2200, 7500))
crack = [0.0] * n
for _ in range(9):
    at, amp = rng.randrange(int(0.02 * SR), n - 200), rng.uniform(0.4, 1.0)
    for k in range(160):
        crack[at + k] += amp * math.exp(-k / 18.0) * rng.gauss(0, 1)
crack = norm(band(crack, 1500, 9000))
torch = []
for i in range(n):
    t = i / SR
    flutter = 1.0 + 0.25 * math.sin(2 * math.pi * 23 * t) + 0.15 * math.sin(2 * math.pi * 37 * t + 1.3)
    torch.append(0.55 * roar[i] + 0.5 * hiss[i] * flutter + 0.35 * crack[i])
save("h9/sapperstorch/work.wav", ends(torch, 15, 60), -4.0)

# the kit: a click, then two rising tones
n = int(SR * 0.22)
click = [0.0] * n
for k in range(60):
    click[k] = math.exp(-k / 8.0) * rng.gauss(0, 1)
click = norm(band(click, 1500, 8000))


def tone(f0, f1, start, dur):
    y, ph = [0.0] * n, 0.0
    a, b = int(start * SR), int((start + dur) * SR)
    for i in range(a, b):
        u = (i - a) / (b - a)
        ph += 2 * math.pi * (f0 + (f1 - f0) * u) / SR
        y[i] = math.sin(ph) * math.sin(math.pi * u) ** 2
    return y


t1, t2 = tone(1180, 1320, 0.02, 0.07), tone(1760, 1980, 0.1, 0.1)
chirp = [0.6 * click[i] + 0.7 * t1[i] + 0.8 * t2[i] for i in range(n)]
save("h9/buildkit/open.wav", ends(chirp, 2, 20), -6.0)

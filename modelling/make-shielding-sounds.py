"""The sounds of combat shielding, made here from tones and noise (nothing to license, no speech): 22050 Hz, 16-bit mono.

    python modelling/make-shielding-sounds.py [output folder, default sound/h9_shield]

  on.wav           a field that comes up: a tone that climbs an octave and a half, a shimmer over it, a soft thump as it closes
  off.wav          the same the other way, shorter
  hit1..3.wav      a blow on it: a dull knock, a ring like thick glass and a crackle
  low.wav          a hit that leaves little: the knock, and two falling tones as a warning
  break.wav        it breaks: the crack, glass that falls apart for a second, and the field's tone that dies
  recharge.wav     blue comes back: a quiet breath with a slow chord in it
h9_shielding.cpp (reTS dlls) plays them at the player; its colours differ in pitch.
"""
import math
import os
import random
import struct
import sys
import wave

RATE = 22050
OUT = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "sound", "h9_shield")
TAU = 2 * math.pi


def silence(secs):
    return [0.0] * int(RATE * secs)


def smooth(x):
    x = max(0.0, min(1.0, x))
    return x * x * (3 - 2 * x)


def tone(out, at, secs, pitch, level, wobble=0.0, rate=0.0):
    """A sine whose pitch and level are functions of 0 to 1 over its length."""
    ph = 0.0
    first, n = int(at * RATE), int(secs * RATE)
    for i in range(n):
        if first + i >= len(out):
            break
        x = i / n
        ph += TAU * pitch(x) * (1 + wobble * math.sin(TAU * rate * i / RATE)) / RATE
        out[first + i] += math.sin(ph) * level(x)


def noise(out, rnd, at, secs, lo, hi, level):
    """Noise between two frequencies, its level a function of 0 to 1."""
    a, b = 1 - math.exp(-TAU * hi / RATE), 1 - math.exp(-TAU * lo / RATE)
    y = z = y2 = 0.0
    first, n = int(at * RATE), int(secs * RATE)
    for i in range(n):
        if first + i >= len(out):
            break
        y += a * (rnd.uniform(-1, 1) - y)
        y2 += a * (y - y2)
        z += b * (y2 - z)
        out[first + i] += (y2 - z) * 2.2 * level(i / n)


def ring(out, at, pitch, level, fall, parts=((1, 1.0), (2.76, 0.55), (5.40, 0.30), (8.93, 0.16))):
    """Glass that is struck: the uneven overtones of a plate, the high ones gone first."""
    first = int(at * RATE)
    for mul, part in parts:
        f = pitch * mul
        if f > RATE * 0.45:
            continue
        for i in range(first, len(out)):
            t = (i - first) / RATE
            e = math.exp(-t * fall * (0.7 + 0.3 * mul))
            if e < 0.001:
                break
            out[i] += math.sin(TAU * f * t) * e * part * level * min(1, t * 900)


def crackle(out, rnd, at, secs, count, level):
    """Short sparks, fewer toward the end."""
    for _ in range(count):
        t = at + secs * rnd.random() ** 1.8
        first, f, n = int(t * RATE), rnd.uniform(2500, 7000), int(RATE * rnd.uniform(0.002, 0.007))
        k = level * rnd.uniform(0.3, 1.0) * (1 - 0.6 * (t - at) / secs)
        for i in range(n):
            if first + i < len(out):
                out[first + i] += math.sin(TAU * f * i / RATE) * rnd.uniform(0.4, 1) * k * (1 - i / n)


def write(name, x, peak):
    high = max(abs(v) for v in x) or 1.0
    n = len(x)
    tail = int(RATE * 0.02)
    data = b"".join(struct.pack("<h", int(v / high * peak * min(1.0, (n - i) / tail) * 32767)) for i, v in enumerate(x))
    with wave.open(os.path.join(OUT, name), "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes(data)
    rms = math.sqrt(sum(v * v for v in x) / n) / high * peak
    print("%-13s %5.2f s  %6d bytes  peak %.2f  rms %.3f" % (name, n / RATE, len(data) + 44, peak, rms))


def main():
    os.makedirs(OUT, exist_ok=True)
    rnd = random.Random(13)

    x = silence(0.85)
    swell = lambda k: smooth(k / 0.55) * (1 - smooth((k - 0.62) / 0.38))
    tone(x, 0, 0.80, lambda k: 130 * 2 ** (1.5 * smooth(k / 0.7)), lambda k: 0.60 * swell(k))
    tone(x, 0, 0.80, lambda k: 196 * 2 ** (1.5 * smooth(k / 0.7)), lambda k: 0.30 * swell(k), 0.012, 9)
    tone(x, 0.10, 0.70, lambda k: 1050 + 900 * k, lambda k: 0.09 * swell(k), 0.03, 17)
    noise(x, rnd, 0, 0.60, 500, 3200, lambda k: 0.30 * k * k * (1 - smooth((k - 0.85) / 0.15)))
    tone(x, 0.50, 0.30, lambda k: 120 - 55 * k, lambda k: 0.70 * (1 - k) ** 2)
    ring(x, 0.52, 1180, 0.10, 9)
    write("on.wav", x, 0.62)

    x = silence(0.60)
    fall = lambda k: smooth(k / 0.05) * (1 - smooth(k))
    tone(x, 0, 0.55, lambda k: 370 * 2 ** (-1.7 * smooth(k)), lambda k: 0.60 * fall(k))
    tone(x, 0, 0.55, lambda k: 555 * 2 ** (-1.7 * smooth(k)), lambda k: 0.28 * fall(k), 0.012, 9)
    noise(x, rnd, 0, 0.45, 400, 2600, lambda k: 0.26 * (1 - k) ** 2)
    write("off.wav", x, 0.50)

    for i, (pitch, knock) in enumerate(((720, 150), (810, 135), (655, 165))):
        x = silence(0.42)
        tone(x, 0, 0.12, lambda k, p=knock: p * (1.5 - 0.8 * k), lambda k: 0.80 * (1 - k) ** 2)
        ring(x, 0.002, pitch, 0.34, 11)
        noise(x, rnd, 0, 0.05, 900, 5000, lambda k: 0.70 * (1 - k) ** 2)
        crackle(x, rnd, 0.01, 0.26, 16, 0.26)
        write("hit%d.wav" % (i + 1), x, 0.68)

    x = silence(0.75)
    tone(x, 0, 0.12, lambda k: 220 - 110 * k, lambda k: 0.75 * (1 - k) ** 2)
    ring(x, 0.002, 690, 0.26, 12)
    for at, p in ((0.12, 880), (0.36, 660)):
        tone(x, at, 0.20, lambda k, p=p: p * (1 - 0.05 * k), lambda k: 0.36 * smooth(k / 0.08) * (1 - smooth((k - 0.4) / 0.6)))
        tone(x, at, 0.20, lambda k, p=p: p * 2.01, lambda k: 0.10 * smooth(k / 0.08) * (1 - smooth((k - 0.4) / 0.6)))
    crackle(x, rnd, 0.02, 0.60, 30, 0.24)
    write("low.wav", x, 0.66)

    x = silence(1.55)
    noise(x, rnd, 0, 0.09, 600, 7000, lambda k: 1.3 * (1 - k) ** 2)
    tone(x, 0, 0.28, lambda k: 150 - 100 * k, lambda k: 1.0 * (1 - k) ** 2)
    for _ in range(46):  # the pieces
        t = 1.15 * rnd.random() ** 2.1
        ring(x, 0.01 + t, rnd.uniform(1100, 3600), 0.22 * (1 - 0.65 * t / 1.15) * rnd.uniform(0.4, 1.0), rnd.uniform(10, 24), ((1, 1.0), (2.76, 0.5)))
    tone(x, 0.03, 0.95, lambda k: 420 * 2 ** (-2.6 * smooth(k)), lambda k: 0.40 * (1 - k) ** 1.5, 0.05, 23)
    crackle(x, rnd, 0.02, 0.9, 50, 0.30)
    write("break.wav", x, 0.86)

    x = silence(1.60)
    breath = lambda k: math.sin(math.pi * k) ** 1.4
    for p, part in ((196, 0.5), (294, 0.35), (392, 0.28), (588, 0.12)):
        tone(x, 0, 1.58, lambda k, p=p: p * (1 + 0.06 * k), lambda k, part=part: part * breath(k), 0.006, 5)
    noise(x, rnd, 0, 1.58, 700, 2400, lambda k: 0.12 * breath(k))
    write("recharge.wav", x, 0.36)


if __name__ == "__main__":
    main()

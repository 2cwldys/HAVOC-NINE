#!/usr/bin/env python3
"""The weather's pictures and sounds (cl_dll/h9_weather.cpp), made from numbers: no file of any game or person is read.

  python make-weather-art.py <the game's folder, e.g. H9XASH/ts>

writes sprites/h9/wx_*.spr and sound/h9/weather/*.wav there. The same output every time (fixed seeds). Needs numpy.

The sprites are white with their shape in the alpha (index-alpha sprites): the game gives them the light of the place.
The loops repeat without a seam (they are made in the frequency domain, so the end runs into the start) and carry the
cue chunk the engine loops by.
"""
import os
import struct
import sys

import numpy as np

RATE = 22050


# ---- sprites -------------------------------------------------------------------------------------------------------------

def grid(w, h):
    y, x = np.mgrid[0:h, 0:w]
    return (x + 0.5) / w * 2 - 1, (y + 0.5) / h * 2 - 1


def smooth(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def write_spr(path, frames):
    """frames: arrays 0..1 (alpha), all of one size."""
    h, w = frames[0].shape
    out = [struct.pack("<4siiifiiifi", b"IDSP", 2, 2, 2, 0.5 * float(np.hypot(w, h)), w, h, len(frames), 0.0, 1)]
    out.append(struct.pack("<h", 256) + b"\xff" * 768)
    for f in frames:
        out.append(struct.pack("<iiiii", 0, -(w // 2), h // 2, w, h))
        out.append((np.clip(f, 0, 1) * 255 + 0.5).astype(np.uint8).tobytes())
    with open(path, "wb") as o:
        o.write(b"".join(out))


def streak():
    x, y = grid(16, 64)
    along = smooth(-1.0, 0.55, y) * (1 - smooth(0.8, 1.0, y))
    return np.exp(-(x / 0.42) ** 2 * 2.0) * (1 - smooth(0.75, 0.98, np.abs(x))) * along


def sheet_rain(rng):
    """Many thin streaks: a patch of rain further away. Nothing touches the edge."""
    w, h = 128, 256
    img = np.zeros((h, w))
    y, x = np.mgrid[0:h, 0:w]
    for _ in range(26):
        cx, top, length = rng.uniform(5, w - 5), rng.uniform(3, h * 0.72), rng.uniform(28, 66)
        t = (y - top) / length
        img = np.maximum(img, np.exp(-((x - cx) / 0.75) ** 2) * smooth(0, 0.6, t) * (1 - smooth(0.85, 1.0, t)) * rng.uniform(0.35, 0.95))
    ex, ey = grid(w, h)
    return img * (1 - smooth(0.86, 0.99, np.abs(ex))) * (1 - smooth(0.9, 0.995, np.abs(ey)))


def sheet_snow(rng):
    w = h = 128
    img = np.zeros((h, w))
    y, x = np.mgrid[0:h, 0:w]
    for _ in range(34):
        cx, cy, r = rng.uniform(5, w - 5), rng.uniform(5, h - 5), rng.uniform(0.9, 2.0)
        img = np.maximum(img, np.exp(-((x - cx) ** 2 + (y - cy) ** 2) / (r * r)) * rng.uniform(0.45, 1.0))
    ex, ey = grid(w, h)
    return img * (1 - smooth(0.86, 0.99, np.maximum(np.abs(ex), np.abs(ey))))


def flake(rng):
    """A clump of snow: a few soft balls together."""
    x, y = grid(32, 32)
    f = np.zeros_like(x)
    for _ in range(6):
        a, d, r = rng.uniform(0, 6.283), rng.uniform(0, 0.34), rng.uniform(0.2, 0.42)
        f += np.exp(-((x - np.cos(a) * d) ** 2 + (y - np.sin(a) * d) ** 2) / (r * r)) * 0.6
    return np.clip(f, 0, 1) * (1 - smooth(0.7, 0.97, np.hypot(x, y)))


def splash(rng, t):
    """Seen from the side: drops thrown up from the middle of the bottom edge."""
    x, y = grid(32, 32)
    f = np.zeros_like(x)
    for k in range(9):
        a = np.pi * (0.16 + 0.68 * (k + 0.5) / 9) + rng.uniform(-0.1, 0.1)
        v = rng.uniform(0.75, 1.2)
        px = np.cos(a) * v * t * 0.85
        py = 0.86 - (np.sin(a) * v * t * 1.9 - 1.5 * t * t)
        r = 0.09 * (1.15 - 0.5 * t)
        f += np.exp(-((x - px) ** 2 + (y - py) ** 2) / (r * r))
    f += np.exp(-((x / (0.14 + 0.5 * t)) ** 2 + ((y - 0.88) / 0.07) ** 2)) * (1 - t)
    return np.clip(f, 0, 1) * (1 - 0.65 * t) * (1 - smooth(0.88, 0.99, np.abs(x))) * (1 - smooth(0.93, 1.0, y))


def ring(t):
    x, y = grid(64, 64)
    r = np.hypot(x, y)
    a = 0.12 + 0.74 * t
    f = np.exp(-((r - a) / 0.055) ** 2) + 0.5 * np.exp(-((r - a * 0.55) / 0.05) ** 2) * (t > 0.2)
    return np.clip(f, 0, 1) * (1 - t) * (1 - smooth(0.9, 0.99, r))


def puff(rng):
    """A breath: a soft cloud with some billow in it."""
    x, y = grid(64, 64)
    f = np.zeros_like(x)
    for _ in range(22):
        a, d, r = rng.uniform(0, 6.283), rng.uniform(0, 0.5), rng.uniform(0.16, 0.36)
        f += np.exp(-((x - np.cos(a) * d) ** 2 + (y - np.sin(a) * d) ** 2) / (r * r)) * rng.uniform(0.12, 0.3)
    return np.clip(f / f.max(), 0, 1) ** 1.15 * (1 - smooth(0.6, 0.97, np.hypot(x, y)))


def shoe():
    """The print of a right shoe, the toe up: the sole, the heel, a gap between them."""
    x, y = grid(32, 64)
    side = x - 0.10 * np.cos(y * 1.6)
    sole = smooth(1.0, 0.72, np.hypot(side / 0.74, (y + 0.36) / 0.60))
    heel = smooth(1.0, 0.70, np.hypot((side + 0.05) / 0.56, (y - 0.66) / 0.30))
    tread = 0.86 + 0.14 * np.cos(y * 34)
    return np.clip(np.maximum(sole, heel) * tread, 0, 1) * (1 - smooth(0.9, 0.99, np.abs(x))) * (1 - smooth(0.93, 1.0, np.abs(y)))


def paw():
    """A round foot, in a picture as large as the shoe's."""
    x, y = grid(32, 64)
    return smooth(0.92, 0.5, np.hypot(x, y))


def sheet_sand(rng):
    """Sand in the wind: long soft bands with finer streaks in them, ragged ends. Nothing touches the edge."""
    w, h = 128, 64
    fy, fx = np.fft.fftfreq(h)[:, None] * h, np.fft.fftfreq(w)[None, :] * w

    def bands(across, along):
        s = (rng.normal(size=(h, w)) + 1j * rng.normal(size=(h, w))) * np.exp(-(fx / along) ** 2 - (fy / across) ** 2)
        s[0, 0] = 0
        v = np.fft.ifft2(s).real
        return (v - v.min()) / (v.max() - v.min())
    img = smooth(0.16, 0.86, 0.62 * bands(3.5, 1.6) + 0.38 * bands(15, 2.6)) * (0.8 + 0.2 * bands(30, 12))
    x, y = grid(w, h)
    end = 0.34 * (bands(8, 2) - 0.5)
    img = img * (1 - smooth(0.35, 0.95, np.abs(x) + end)) * (1 - smooth(0.25, 0.95, np.abs(y) + end * 0.6))
    img = img / img.max()
    return img * (1 - smooth(0.9, 0.99, np.abs(x))) * (1 - smooth(0.88, 0.98, np.abs(y)))


def lens_light():
    """The glint in a bead: a tiny hard spot with a little soft light round it."""
    x, y = grid(64, 64)
    r = np.hypot(x, y)
    return np.clip(np.exp(-(r / 0.45) ** 2) * 0.35 + np.exp(-(r / 0.14) ** 2), 0, 1) * smooth(0.98, 0.8, r)


def lens_rim():
    """A bead's edge alone, thin and soft, a little heavier where the water hangs (for a game that cannot bend the picture)."""
    x, y = grid(64, 64)
    r = np.hypot(x, y)
    return np.exp(-((r - 0.8) / 0.08) ** 2) * (0.55 + 0.45 * smooth(-0.8, 0.9, y)) * smooth(0.99, 0.9, r)


def lens_crystal(rng):
    """A small snow crystal: six thin arms with side branches, soft."""
    x, y = grid(64, 64)
    r = np.hypot(x, y)
    a = np.arctan2(y, x)
    f = np.zeros_like(x)
    for k in range(6):
        t = k * np.pi / 3 + rng.uniform(-0.05, 0.05)
        along = x * np.cos(t) + y * np.sin(t)
        side = -x * np.sin(t) + y * np.cos(t)
        arm = np.exp(-(side / 0.045) ** 2) * smooth(0.85, 0.6, along) * (along > -0.02)
        f = np.maximum(f, arm)
        for b in (0.3, 0.52):
            for sgn in (-1, 1):
                bt = t + sgn * 0.9
                bx, by = x - np.cos(t) * b, y - np.sin(t) * b
                ba = bx * np.cos(bt) + by * np.sin(bt)
                bs = -bx * np.sin(bt) + by * np.cos(bt)
                f = np.maximum(f, np.exp(-(bs / 0.035) ** 2) * smooth(0.22, 0.08, ba) * (ba > -0.01) * 0.8)
    f = np.maximum(f, np.exp(-(r / 0.12) ** 2))
    return np.clip(f * 0.9, 0, 1) * smooth(0.98, 0.85, r) * (0.9 + 0.1 * np.cos(a * 6))


def lens_vignette():
    """Dust on the lens: nothing in the middle, more towards the edges and corners."""
    x, y = grid(64, 64)
    return smooth(0.55, 1.35, np.hypot(x, y))


def lens_speck():
    """One grain: a small soft dot."""
    x, y = grid(64, 64)
    return smooth(0.95, 0.35, np.hypot(x, y))


# ---- sounds --------------------------------------------------------------------------------------------------------------

def band_noise(rng, n, shape):
    """Noise that repeats after n samples; shape(f) is the level at each frequency."""
    f = np.fft.rfftfreq(n, 1.0 / RATE)
    s = (rng.normal(size=f.size) + 1j * rng.normal(size=f.size)) * shape(np.maximum(f, 1.0))
    s[0] = 0
    x = np.fft.irfft(s, n)
    return x / np.sqrt(np.mean(x * x))


def filter_loop(x, shape):
    f = np.fft.rfftfreq(x.size, 1.0 / RATE)
    return np.fft.irfft(np.fft.rfft(x) * shape(np.maximum(f, 1.0)), x.size)


def low(cut, order=2):
    return lambda f: 1.0 / np.sqrt(1.0 + (f / cut) ** (2 * order))


def high(cut, order=2):
    return lambda f: 1.0 / np.sqrt(1.0 + (cut / f) ** (2 * order))


def swell(rng, n, waves, depth):
    """A slow change of level that repeats after n samples: 1 +- depth."""
    t = np.arange(n) / n * 2 * np.pi
    s = sum(np.sin(t * k + rng.uniform(0, 6.283)) / np.sqrt(k) for k in waves)
    return 1 + depth * s / np.abs(s).max()


def drops(rng, n, rate, lo, hi):
    """Single drops on hard ground, laid round the loop."""
    out = np.zeros(n)
    for _ in range(int(rate * n / RATE)):
        m = int(RATE * rng.uniform(0.004, 0.018))
        t = np.arange(m) / RATE
        d = np.sin(2 * np.pi * rng.uniform(lo, hi) * t) * np.exp(-t * rng.uniform(250, 700)) * rng.uniform(0.2, 1.0) ** 2
        np.add.at(out, (rng.integers(n) + np.arange(m)) % n, d)
    return out / np.sqrt(np.mean(out * out))


def write_wav(path, x, peak, loop):
    x = x / np.abs(x).max() * peak
    data = (np.clip(x, -1, 1) * 32767).astype("<i2").tobytes()
    chunks = b"fmt " + struct.pack("<IHHIIHH", 16, 1, 1, RATE, RATE * 2, 2, 16)
    chunks += b"data" + struct.pack("<I", len(data)) + data
    if loop:
        chunks += b"cue " + struct.pack("<IIII4sIII", 28, 1, 1, 0, b"data", 0, 0, 0)
    with open(path, "wb") as o:
        o.write(b"RIFF" + struct.pack("<I", 4 + len(chunks)) + b"WAVE" + chunks)


def rain(rng, heavy):
    n = RATE * 9
    hiss = band_noise(rng, n, lambda f: f ** -0.35 * high(500)(f) * low(8500)(f)) * swell(rng, n, (1, 2, 3, 5), 0.10)
    x = hiss + drops(rng, n, 900 if heavy else 380, 900, 5200) * (0.45 if heavy else 0.75)
    if heavy:
        x += band_noise(rng, n, lambda f: f ** -0.8 * high(60)(f) * low(700)(f)) * 0.55
    return x


def wind(rng):
    n = RATE * 12
    x = band_noise(rng, n, lambda f: f ** -0.9 * high(50)(f) * low(900)(f)) * swell(rng, n, (1, 2, 3, 4, 7), 0.45)
    for centre in (310, 470, 640):
        whistle = band_noise(rng, n, lambda f, c=centre: np.exp(-((f - c) / (c * 0.07)) ** 2))
        x += whistle * np.maximum(swell(rng, n, (2, 3, 5, 8), 0.95) - 0.9, 0) * 0.45
    return x


def sand(rng):
    """A hard wind with grit in it: a low roar, and the hiss of grains that swells with the gusts."""
    n = RATE * 11
    gust = swell(rng, n, (1, 2, 3, 5, 8), 0.42)
    x = band_noise(rng, n, lambda f: f ** -0.9 * high(45)(f) * low(520)(f)) * gust * 0.9
    x += band_noise(rng, n, lambda f: f ** -0.1 * high(2400)(f) * low(9000)(f)) * gust ** 2 * 0.42
    grit = np.abs(band_noise(rng, n, low(34)))
    x += band_noise(rng, n, lambda f: high(3600)(f) * low(8000)(f)) * grit * gust ** 2 * 0.22
    return x


def thunder(rng, seconds, rolls):
    """Far away: no crack, a roll that comes and goes."""
    n = int(RATE * seconds)
    t = np.arange(n) / RATE
    level = np.zeros(n)
    for _ in range(rolls):
        at, width = rng.uniform(0.2, seconds * 0.55), rng.uniform(0.25, 0.9)
        level += rng.uniform(0.35, 1.0) * np.where(t < at, np.exp(-((t - at) / (width * 0.35)) ** 2), np.exp(-(t - at) / width))
    x = band_noise(rng, n, lambda f: f ** -1.0 * high(28)(f) * low(190)(f)) * level
    x += band_noise(rng, n, lambda f: f ** -1.0 * high(90)(f) * low(420)(f)) * level ** 2 * 0.25
    return x * np.minimum(1, t / 0.15) * np.minimum(1, (seconds - t) / 1.2)


def wet_step(rng):
    """A foot into shallow water: a slap, then the drops it throws."""
    n = int(RATE * 0.32)
    t = np.arange(n) / RATE
    x = band_noise(rng, n, lambda f: f ** -0.7 * high(180)(f) * low(3200)(f)) * np.exp(-t * 38) * np.minimum(1, t / 0.004)
    x += band_noise(rng, n, lambda f: f ** -0.2 * high(1400)(f) * low(7000)(f)) * np.exp(-((t - 0.07) / 0.045) ** 2) * 0.30
    for _ in range(7):
        m = int(RATE * 0.03)
        at, k = rng.integers(int(RATE * 0.05), n - m), np.arange(m) / RATE
        x[at:at + m] += np.sin(2 * np.pi * (rng.uniform(700, 1900) * k + 9000 * k * k)) * np.exp(-k * 160) * rng.uniform(0.1, 0.35)
    return x * np.minimum(1, (t[-1] - t) / 0.05)


def acid_hiss(rng):
    """Acid on skin: a short sharp hiss with a crackle in it."""
    n = int(RATE * 0.7)
    t = np.arange(n) / RATE
    env = np.minimum(1, t / 0.012) * np.exp(-t * 5.5)
    x = band_noise(rng, n, lambda f: f ** -0.1 * high(2600)(f) * low(9500)(f)) * env
    fizz = np.abs(band_noise(rng, n, low(60)))
    x += band_noise(rng, n, lambda f: high(4200)(f) * low(10000)(f)) * fizz * env * 0.5
    return x * np.minimum(1, (t[-1] - t) / 0.06)


def main():
    root = sys.argv[1]
    spr, snd = os.path.join(root, "sprites", "h9"), os.path.join(root, "sound", "h9", "weather")
    os.makedirs(spr, exist_ok=True)
    os.makedirs(snd, exist_ok=True)
    rng = np.random.default_rng(912)
    write_spr(os.path.join(spr, "wx_white.spr"), [np.ones((8, 8))])
    write_spr(os.path.join(spr, "wx_streak.spr"), [streak()])
    write_spr(os.path.join(spr, "wx_rain.spr"), [sheet_rain(rng) for _ in range(3)])
    write_spr(os.path.join(spr, "wx_snow.spr"), [sheet_snow(rng) for _ in range(3)])
    write_spr(os.path.join(spr, "wx_flake.spr"), [flake(rng) for _ in range(4)])
    write_spr(os.path.join(spr, "wx_splash.spr"), [splash(np.random.default_rng(77), t) for t in (0.12, 0.34, 0.6, 0.88)])
    write_spr(os.path.join(spr, "wx_ring.spr"), [ring(t) for t in (0.1, 0.35, 0.6, 0.85)])
    write_spr(os.path.join(spr, "wx_breath.spr"), [puff(rng) for _ in range(3)])

    r1, r2, w = rain(rng, False), rain(rng, True), wind(rng)
    write_wav(os.path.join(snd, "rain.wav"), r1, 0.5, True)
    write_wav(os.path.join(snd, "rain_heavy.wav"), r2, 0.6, True)
    write_wav(os.path.join(snd, "rain_inside.wav"), filter_loop(r2, lambda f: low(420)(f) * high(70)(f)), 0.45, True)
    write_wav(os.path.join(snd, "wind.wav"), w, 0.6, True)
    write_wav(os.path.join(snd, "wind_inside.wav"), filter_loop(w, low(260)), 0.45, True)
    for k, (seconds, rolls) in enumerate(((7.0, 5), (8.5, 7), (6.0, 3)), 1):
        write_wav(os.path.join(snd, "thunder%d.wav" % k), thunder(rng, seconds, rolls), 0.75, False)

    write_spr(os.path.join(spr, "wx_print.spr"), [shoe(), paw()])
    for k in (1, 2, 3):
        write_wav(os.path.join(snd, "step_wet%d.wav" % k), wet_step(rng), 0.6, False)

    rng = np.random.default_rng(1208)
    write_spr(os.path.join(spr, "wx_sand.spr"), [sheet_sand(rng) for _ in range(3)])
    s = sand(rng)
    write_wav(os.path.join(snd, "sand.wav"), s, 0.6, True)
    write_wav(os.path.join(snd, "sand_inside.wav"), filter_loop(s, low(300)), 0.45, True)

    # what lands on the screen (h9_weather_screen.inl) and the hiss of acid rain (h9_weather.sma)
    rng = np.random.default_rng(2611)
    rng.uniform(size=38)  # what the lens frames of 12-11 drew, so that the hiss stays as it was
    write_spr(os.path.join(spr, "wx_lens.spr"), [lens_light(), lens_rim(), lens_crystal(np.random.default_rng(2612)), lens_vignette(), lens_speck()])
    write_wav(os.path.join(snd, "acid_hiss.wav"), acid_hiss(rng), 0.7, False)


if __name__ == "__main__":
    main()

"""Rummaging in trash: rustle of paper and plastic, a can that knocks, made from noise. python make_trash_sounds.py <folder>"""
import sys, wave
import numpy as np
R = 22050
def band(x, lo, hi):
    f = np.fft.rfft(x); k = np.fft.rfftfreq(len(x), 1 / R)
    f *= np.exp(-np.maximum(0, (lo - k) / (lo * .4)) ** 2) * np.exp(-np.maximum(0, (k - hi) / (hi * .35)) ** 2)
    return np.fft.irfft(f, len(x))
def make(seed, secs):
    g = np.random.default_rng(seed); n = int(R * secs); out = np.zeros(n)
    # strokes of the hand: each a swell full of small crackles
    at = 0.03
    while at < secs - 0.35:
        d = g.uniform(.16, .42); m = int(d * R); a = int(at * R); m = min(m, n - a)
        crackle = (g.random(m) < g.uniform(.012, .04)) * g.exponential(1., m) * g.choice([-1, 1], m)
        x = band(crackle, g.uniform(700, 1500), g.uniform(4200, 7500)) * 5 + band(g.normal(0, 1, m), g.uniform(500, 1100), g.uniform(2500, 5000)) * .35
        env = np.sin(np.linspace(0, np.pi, m)) ** g.uniform(.7, 1.6)
        out[a:a + m] += x * env * g.uniform(.5, 1.)
        at += d * g.uniform(.55, 1.15)
    # a can or bottle that is pushed aside
    for _ in range(g.integers(1, 4)):
        a = int(g.uniform(.15, secs - .4) * R); m = min(int(.28 * R), n - a); t = np.arange(m) / R; f0 = g.uniform(620, 1500)
        x = sum(np.sin(2 * np.pi * f0 * k * t + g.uniform(0, 6)) * np.exp(-t * g.uniform(18, 46)) / (i + 1) for i, k in enumerate((1, 1.83, 2.71, 3.9)))
        out[a:a + m] += x * g.uniform(.25, .6)
    # the bag's low body
    out += band(g.normal(0, 1, n), 90, 260) * .25 * np.abs(band(g.normal(0, 1, n), 1, 5)) * 18
    e = int(.04 * R); out[:e] *= np.linspace(0, 1, e); out[-e * 2:] *= np.linspace(1, 0, e * 2)
    return out / np.abs(out).max() * .8
for i, (s, d) in enumerate(((11, 1.5), (23, 1.8), (37, 1.3)), 1):
    w = wave.open(f"{sys.argv[1]}/rummage{i}.wav", "wb"); w.setnchannels(1); w.setsampwidth(2); w.setframerate(R)
    w.writeframes((make(s, d) * 32767).astype("<i2").tobytes()); w.close()

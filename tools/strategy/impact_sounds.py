"""Makes the sounds of rounds striking earth, stone, metal and wood on a Strategy map, and of one that snaps past (H9's own, synthesised with
numpy: no third-party material; docs/STRATEGY.txt 10.2g):
    python tools/strategy/impact_sounds.py <out folder>   -> earth1-4 stone1-4 metal1-4 wood1-3 snap1-3 .wav (22050 Hz, 16-bit, mono)
Earth is a dull thump and a hiss of what it throws up, stone a hard crack and grit, metal a strike and a short ring, wood a knock. The client
plays them (h9_stimpact_calc.h). GPLv3."""
import os, sys, wave
import numpy as np

RATE = 22050


def t_of(dur):
    return np.arange(int(RATE * dur)) / RATE


def noise(rng, dur, lo, hi, decay, attack=0.0004):
    n = len(t_of(dur))
    f = np.fft.rfft(rng.standard_normal(n))
    hz = np.fft.rfftfreq(n, 1 / RATE)
    f *= 1 / (1 + (lo / np.maximum(hz, 1)) ** 4) / (1 + (hz / hi) ** 4)
    s = np.fft.irfft(f, n)
    t = t_of(dur)
    return s / np.abs(s).max() * np.exp(-decay * t) * np.minimum(1, t / attack)


def ring(dur, partials):
    t = t_of(dur)
    return sum(v * np.sin(2 * np.pi * f * t + p) * np.exp(-d * t) for f, v, d, p in partials)


def thump(dur, f0, f1, decay):
    t = t_of(dur)
    return np.sin(2 * np.pi * np.cumsum(f1 + (f0 - f1) * np.exp(-60 * t)) / RATE) * np.exp(-decay * t)


def mix(dur, *parts):
    out = np.zeros(int(RATE * dur))
    for at, gain, s in parts:
        i = int(at * RATE)
        n = min(len(s), len(out) - i)
        out[i:i + n] += gain * s[:n]
    return out


def grit(rng, dur, count, first, lo, hi):
    """small pieces falling: `count` ticks thinning out from `first` on"""
    out = np.zeros(int(RATE * dur))
    for k in range(count):
        at = first + (dur - first - 0.02) * rng.random() ** 1.6
        s = noise(rng, 0.012, lo, hi, 500)
        i = int(at * RATE)
        out[i:i + len(s)] += s * rng.uniform(0.2, 1) * (1 - at / dur)
    return out


def earth(r):
    k = r.uniform(0.9, 1.12)
    return mix(0.30, (0, 0.9, thump(0.16, 210 * k, 85 * k, 26)), (0, 0.55, noise(r, 0.10, 250, 1700, 42)), (0.012, 0.35, noise(r, 0.27, 900, 5200, 15, 0.012)),
               (0, 0.22, grit(r, 0.30, 9, 0.05, 1200, 5000)))


def stone(r):
    k = r.uniform(0.9, 1.15)
    return mix(0.28, (0, 1.0, noise(r, 0.05, 1500, 8000, 95)), (0, 0.6, thump(0.07, 700 * k, 330 * k, 60)), (0.004, 0.35, noise(r, 0.14, 700, 4200, 32)),
               (0, 0.4, grit(r, 0.28, 14, 0.03, 2200, 8500)))


def metal(r):
    k = r.uniform(0.82, 1.25)
    p = [(620, 0.5, 26), (1370, 0.55, 21), (2290, 0.4, 25), (3510, 0.3, 32), (4870, 0.2, 40), (6400, 0.12, 55)]
    return mix(0.32, (0, 0.8, noise(r, 0.03, 1500, 9000, 160)), (0, 0.7, ring(0.32, [(f * k * r.uniform(0.98, 1.02), v, d, r.uniform(0, 6)) for f, v, d in p])),
               (0, 0.4, thump(0.08, 380, 190, 50)))


def wood(r):
    k = r.uniform(0.9, 1.15)
    p = [(310, 0.8, 55), (560, 0.5, 65), (985, 0.3, 80)]
    return mix(0.2, (0, 0.7, noise(r, 0.03, 700, 5200, 140)), (0, 0.9, ring(0.16, [(f * k, v, d, 0) for f, v, d in p])), (0, 0.2, grit(r, 0.2, 5, 0.03, 1500, 5000)))


def snap(r):
    """the shock of a round faster than sound: two edges a millisecond apart, and the air closing behind it"""
    n = np.zeros(int(RATE * 0.16))
    i = int(0.001 * RATE)
    w = int(RATE * r.uniform(0.0008, 0.0012))
    n[i:i + w] = np.linspace(1, -1, w)
    tail = noise(r, 0.15, 900, 6500, 34, 0.002)
    return mix(0.16, (0, 1.0, n), (0.001, 0.42, tail))


SETS = {"earth": (earth, 4, 0.80), "stone": (stone, 4, 0.72), "metal": (metal, 4, 0.66), "wood": (wood, 3, 0.80), "snap": (snap, 3, 0.85)}


def main():
    out = sys.argv[1]
    os.makedirs(out, exist_ok=True)
    for name, (make, count, peak) in SETS.items():
        for i in range(count):
            s = make(np.random.default_rng([sum(map(ord, name)), i]))
            s = np.tanh(1.7 * s / np.abs(s).max())
            fade = int(0.01 * RATE)
            s[-fade:] *= np.linspace(1, 0, fade)
            s *= peak / np.abs(s).max()
            with wave.open(os.path.join(out, f"{name}{i + 1}.wav"), "wb") as w:
                w.setnchannels(1), w.setsampwidth(2), w.setframerate(RATE)
                w.writeframes((s * 32767).astype("<i2").tobytes())
            rms = 20 * np.log10(np.sqrt(np.mean(s[:int(0.1 * RATE)] ** 2)))
            hz = np.fft.rfftfreq(len(s), 1 / RATE)
            p = np.abs(np.fft.rfft(s)) ** 2
            print(f"{name}{i + 1}: {len(s) / RATE:.2f} s, first 0.1 s {rms:.1f} dB, middle of its spectrum {np.sum(hz * p) / np.sum(p):.0f} Hz")


main()

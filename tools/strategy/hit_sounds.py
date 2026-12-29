"""Makes the Strategy hit marker's five sounds (H9's own, synthesised with numpy: no third-party material; docs/STRATEGY.txt 10.2c):
    python hit_sounds.py <out folder>   -> hit_body hit_head hit_metal hit_dull hit_kill .wav (22050 Hz, 16-bit, mono)
Short and soft: each is over in 0.06 to 0.22 s. A body hit is a dry tick, the head a brighter two-note one, metal a small ring, the dull
one a low knock with no top, the kill two falling notes. The game plays them at cl_h9_st_hitmark_volume."""
import os, sys, wave
import numpy as np

RATE = 22050
rng = np.random.default_rng(54)


def t_of(dur):
    return np.arange(int(RATE * dur)) / RATE


def ring(dur, partials, attack=0.0008):
    """partials: (Hz, volume, decay a second)"""
    t = t_of(dur)
    s = sum(v * np.sin(2 * np.pi * f * t) * np.exp(-d * t) for f, v, d in partials)
    return s * np.minimum(1.0, t / attack)


def click(dur, lo, hi, decay):
    """a burst of noise between two frequencies"""
    n = len(t_of(dur))
    f = np.fft.rfft(rng.standard_normal(n))
    hz = np.fft.rfftfreq(n, 1 / RATE)
    f *= 1 / (1 + (lo / np.maximum(hz, 1)) ** 4) / (1 + (hz / hi) ** 4)
    s = np.fft.irfft(f, n)
    return s / np.abs(s).max() * np.exp(-decay * t_of(dur))


def put(parts, dur):
    out = np.zeros(int(RATE * dur))
    for at, s in parts:
        i = int(at * RATE)
        n = min(len(s), len(out) - i)
        out[i:i + n] += s[:n]
    return out


SOUNDS = {
    "hit_body": (0.85, lambda: put([(0, 0.8 * click(0.07, 1200, 5000, 70)), (0, ring(0.06, [(1480, 0.5, 60), (2960, 0.3, 80)]))], 0.08)),
    "hit_head": (0.62, lambda: put([(0, 0.6 * click(0.04, 1800, 6500, 120)), (0, ring(0.06, [(1760, 0.6, 60)])),
                                    (0.035, ring(0.11, [(2637, 0.6, 38), (5274, 0.15, 70)]))], 0.15)),
    "hit_metal": (0.75, lambda: put([(0, 0.6 * click(0.03, 1500, 6000, 140)),
                                     (0, ring(0.13, [(930, 0.5, 40), (2170, 0.4, 34), (3480, 0.25, 46), (5130, 0.12, 60)]))], 0.13)),
    "hit_dull": (0.80, lambda: put([(0, 0.7 * click(0.05, 150, 900, 80)), (0, ring(0.08, [(240, 0.8, 55), (410, 0.4, 70)]))], 0.09)),
    "hit_kill": (0.70, lambda: put([(0, 0.7 * click(0.05, 700, 3800, 90)), (0, ring(0.10, [(1318.5, 0.6, 34), (2637, 0.15, 60)])),
                                    (0.075, ring(0.15, [(880, 0.75, 22), (1760, 0.2, 40)]))], 0.24)),
}


def main():
    out = sys.argv[1]
    os.makedirs(out, exist_ok=True)
    for name, (peak, make) in SOUNDS.items():
        s = make()
        s = np.tanh(2.2 * s / np.abs(s).max())  # denser, so that it is heard through one's own gun without being loud
        s *= peak / np.abs(s).max()
        n = int(RATE * 0.006)
        s[-n:] *= np.linspace(1, 0, n)  # nothing clicks at the end
        with wave.open(os.path.join(out, name + ".wav"), "wb") as w:
            w.setnchannels(1)
            w.setsampwidth(2)
            w.setframerate(RATE)
            w.writeframes((s * 32767).astype("<i2").tobytes())
        f = np.abs(np.fft.rfft(s)) ** 2
        print(f"{name:10} {len(s) / RATE:.2f} s  peak {np.abs(s).max():.2f}  centre {int((f * np.fft.rfftfreq(len(s), 1 / RATE)).sum() / f.sum())} Hz")


if __name__ == "__main__":
    main()

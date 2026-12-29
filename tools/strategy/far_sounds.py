"""Makes the four shared far-away layers of Strategy's gunfire (H9's own, synthesised with numpy: no third-party material):
    python tools/strategy/far_sounds.py            -> H9XASH/ts and xash3d-h9-patches/overlay/ts sound/h9/far/{rifle,heavy,cannon,blast}.wav
What is left of a shot after a few hundred metres of air: no crack above a kilohertz or so, a dull report, and the ground's answer rolling
after it. client.dll (h9_farfire.cpp) plays one in place of, and blended with, the near sound by distance; docs/STRATEGY.txt 10.2d.
22050 Hz, 16-bit, mono, played at normal speed (not four times, as TS's fire sounds are)."""
import os, sys, wave
import numpy as np
from gunfire_master import loudness, lowpass

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "../.."))
RATE = 22050
# name: length s, thump Hz from, to, its fall s, the report's top Hz, its fall s, the roll's top Hz, its share, its fall s, echoes, loudness
FAR = {
    "rifle": (1.3, 190, 85, 0.045, 1300, 0.050, 620, 0.34, 0.33, ((0.09, 0.42), (0.21, 0.30), (0.38, 0.20), (0.61, 0.11)), -15.0),
    "heavy": (1.7, 150, 62, 0.070, 950, 0.080, 480, 0.40, 0.45, ((0.12, 0.46), (0.28, 0.34), (0.50, 0.22), (0.80, 0.13)), -14.0),
    "cannon": (2.8, 105, 38, 0.120, 950, 0.130, 430, 0.62, 0.75, ((0.17, 0.52), (0.41, 0.40), (0.78, 0.28), (1.25, 0.16)), -13.0),
    "blast": (3.4, 80, 30, 0.200, 750, 0.220, 360, 0.85, 0.95, ((0.14, 0.60), (0.37, 0.50), (0.71, 0.36), (1.20, 0.24), (1.80, 0.12)), -13.0),
}


def make(spec, seed):
    dur, f0, f1, thump_t, top, rep_t, roll_top, share, roll_t, echoes, want = spec
    n = int(RATE * dur)
    t = np.arange(n) / RATE
    rng = np.random.default_rng(seed)

    def noise(hz):
        x = lowpass(rng.standard_normal(n), hz, RATE)
        x -= x.mean()
        return x / np.abs(x).max()

    thump = np.sin(2 * np.pi * np.cumsum(f1 + (f0 - f1) * np.exp(-t / (thump_t * 0.4))) / RATE) * np.exp(-t / thump_t)
    s = 0.8 * thump + 0.9 * noise(top) * np.exp(-t / rep_t)
    s *= 1 - np.exp(-t / 0.003)  # no edge: the air has taken it
    dry = lowpass(s, roll_top, RATE)
    for at, g in echoes:
        d = int(at * RATE)
        s[d:] += dry[:n - d] * g
    swell = 1 + 0.4 * np.sin(2 * np.pi * (2.3 + rng.random()) * t + 6 * rng.random())
    s += share * noise(roll_top) * swell * np.exp(-t / roll_t) * (1 - np.exp(-t / 0.05))
    s *= np.minimum(1, (dur - t) / (dur * 0.35))
    lo, hi = 0.05, 40.0
    for _ in range(24):  # driven softly until it is as loud as asked
        k = (lo * hi) ** 0.5
        y = np.tanh(s * k) * 0.92
        lo, hi = (k, hi) if loudness(y, RATE) < want else (lo, k)
    return y


def main():
    for i, (name, spec) in enumerate(FAR.items()):
        y = make(spec, 900 + i)
        for base in ("H9XASH/ts", "xash3d-h9-patches/overlay/ts"):
            d = f"{ROOT}/{base}/sound/h9/far"
            os.makedirs(d, exist_ok=True)
            with wave.open(f"{d}/{name}.wav", "wb") as w:
                w.setnchannels(1)
                w.setsampwidth(2)
                w.setframerate(RATE)
                w.writeframes(np.round(y * 32767).astype("<i2").tobytes())
        f = np.abs(np.fft.rfft(y)) ** 2
        hz = np.fft.rfftfreq(len(y), 1 / RATE)
        print(f"{name:7} {len(y) / RATE:.1f} s  {loudness(y, RATE):.1f} LUFS  peak {np.abs(y).max():.2f}  energy above 1 kHz {f[hz > 1000].sum() / f.sum():.3f}  centre {(f * hz).sum() / f.sum():.0f} Hz")


if __name__ == "__main__":
    main()

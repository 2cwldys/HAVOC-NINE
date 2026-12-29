"""The KV-7 Ripsaw's fire sound, made from nothing but arithmetic (no recording, nothing to credit or license).

  h9/ripsaw/fire.wav   a big-bore rifle put together in a shed: a blunt boom with a hard low end, a dirty rasp in the
                       middle, loose plates that rattle after it and the bolt slamming home. Louder and lower than the Halcyon.

TS plays a shot at four times its speed, so it is stored four times too slow, as TS's own are and as the laser rifle's
make_sounds.py does: 22050 Hz, mono, 16 bit, the sound twice as many samples as it was made with.

usage: py -3 make_sounds.py <out dir>      (writes <out dir>/h9/ripsaw/fire.wav; deterministic)
"""
import os
import sys
import wave
import numpy as np

out = sys.argv[1]
os.makedirs(f"{out}/h9/ripsaw", exist_ok=True)
SR = 44100


def bandpass(x, lo, hi):
    X = np.fft.rfft(x)
    f = np.fft.rfftfreq(len(x), 1.0 / SR)
    X[(f < lo) | (f > hi)] = 0
    return np.fft.irfft(X, len(x))


def env_exp(t, tau, attack=0.0006):
    return np.exp(-t / tau) * (1.0 - np.exp(-t / attack))


def finish(x, tail_ms=40):
    x = x - x.mean() * np.linspace(1, 0, len(x))
    fade = int(SR * tail_ms / 1000)
    x[-fade:] *= np.linspace(1.0, 0.0, fade) ** 2
    x[-1] = 0.0
    return x * ((10 ** (-1 / 20)) / np.max(np.abs(x)))


def echo(x, taps):
    y = x.copy()
    for delay, gain in taps:
        d = int(SR * delay)
        y[d:] += x[:-d] * gain
    return y


def store_slow(x):
    taps = 129
    n = np.arange(taps) - taps // 2
    h = 2.0 * np.sinc(n / 2.0) * np.kaiser(taps, 8.6)
    z = np.zeros(len(x) * 2)
    z[::2] = x
    y = np.convolve(z, h, mode="full")[taps // 2: taps // 2 + len(z)]
    y[-1] = 0.0
    y *= (10 ** (-1 / 20)) / np.max(np.abs(y))
    return y


def write(path, y, rate):
    pcm = np.round(np.clip(y, -1, 1) * 32767).astype("<i2")
    w = wave.open(path, "wb")
    w.setnchannels(1)
    w.setsampwidth(2)
    w.setframerate(rate)
    w.writeframes(pcm.tobytes())
    w.close()
    print(f"{path}: {rate} Hz, {len(pcm) / rate:.2f} s, peak {np.max(np.abs(pcm)) / 32767:.3f}")


def report():
    r = np.random.default_rng(7117)
    n = int(SR * 0.40)
    t = np.arange(n) / SR
    crack = bandpass(r.normal(size=n), 1400, 8500) * env_exp(t, 0.012, 0.0002)
    rasp = bandpass(r.normal(size=n), 260, 1900) * env_exp(t, 0.052, 0.0005) * (1.0 + 0.45 * np.sin(2 * np.pi * 88 * t))
    chest = bandpass(r.normal(size=n), 45, 300) * env_exp(t, 0.080, 0.001)
    thump = np.sin(2 * np.pi * np.cumsum(50 + 135 * np.exp(-t / 0.020)) / SR) * env_exp(t, 0.080, 0.0008)
    # loose sheet metal: low, unmatched rings, then the bolt's slam at 52 ms
    metal = np.zeros(n)
    for at, f, g, tau in ((0.014, 1130, 0.6, 0.012), (0.026, 1710, 0.7, 0.009), (0.052, 840, 1.2, 0.014), (0.055, 2050, 0.8, 0.007)):
        u = np.maximum(t - at, 0)
        metal += g * (t >= at) * (np.sin(2 * np.pi * f * u) + 0.7 * np.sin(2 * np.pi * f * 2.31 * u)) * np.exp(-u / tau)
    tail = bandpass(r.normal(size=n), 120, 1100) * env_exp(t, 0.13, 0.02)
    mix = 0.55 * crack + 0.70 * rasp + 2.3 * chest + 1.15 * thump + 0.12 * metal + 0.13 * tail
    mix = np.tanh(2.6 * mix) / np.tanh(2.6)
    mix = echo(mix, [(0.023, 0.16), (0.057, 0.10), (0.101, 0.06)])
    return finish(mix, 70)


write(f"{out}/h9/ripsaw/fire.wav", store_slow(report()), SR // 2)

"""The HR-7 Halcyon's fire sound, made from nothing but arithmetic (no recording, nothing to credit or license).

  h9/halcyon/fire.wav   a modern army rifle, clean and controlled: a hard supersonic crack, a full chest of low end, the
                        bolt's metal click right behind it and a short open-air tail. No chirp: it fires bullets.

TS plays a shot at four times its speed, so it is stored four times too slow, as TS's own are and as the laser rifle's
make_sounds.py does: 22050 Hz, mono, 16 bit, the sound twice as many samples as it was made with.

usage: py -3 make_sounds.py <out dir>      (writes <out dir>/h9/halcyon/fire.wav; deterministic)
"""
import os
import sys
import wave
import numpy as np

out = sys.argv[1]
os.makedirs(f"{out}/h9/halcyon", exist_ok=True)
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
    r = np.random.default_rng(5401)
    n = int(SR * 0.34)
    t = np.arange(n) / SR
    crack = bandpass(r.normal(size=n), 2200, 13000) * env_exp(t, 0.009, 0.0001)
    body = bandpass(r.normal(size=n), 300, 2400) * env_exp(t, 0.038, 0.0004)
    chest = bandpass(r.normal(size=n), 70, 420) * env_exp(t, 0.055, 0.001)
    thump = np.sin(2 * np.pi * np.cumsum(72 + 150 * np.exp(-t / 0.014)) / SR) * env_exp(t, 0.05, 0.0008)
    # the bolt: two short rings of metal, 22 and 47 ms after the shot
    bolt = np.zeros(n)
    for at, f, g in ((0.022, 3150, 1.0), (0.047, 2380, 0.8)):
        u = np.maximum(t - at, 0)
        bolt += g * (t >= at) * (np.sin(2 * np.pi * f * u) + 0.6 * np.sin(2 * np.pi * f * 1.57 * u)) * np.exp(-u / 0.006)
    tail = bandpass(r.normal(size=n), 250, 1800) * env_exp(t, 0.11, 0.02)
    mix = 0.75 * crack + 0.62 * body + 0.85 * chest * 2.0 + 0.75 * thump + 0.10 * bolt + 0.10 * tail
    mix = np.tanh(1.9 * mix) / np.tanh(1.9)
    mix = echo(mix, [(0.017, 0.14), (0.041, 0.08), (0.083, 0.05)])
    return finish(mix, 60)


write(f"{out}/h9/halcyon/fire.wav", store_slow(report()), SR // 2)

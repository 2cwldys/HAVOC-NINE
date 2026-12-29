"""The S-9 Warden's fire sound, made from nothing but arithmetic (no recording, nothing to credit or license).

  h9/warden/fire.wav   a service pistol: one short dry snap with a hard mid-range bark, little low end, and the slide's
                       two clacks (back, then home) close behind it. Shorter and higher than the rifles and the shotgun.

TS plays a shot at four times its speed, so it is stored four times too slow, as TS's own are and as the laser rifle's
make_sounds.py does: 22050 Hz, mono, 16 bit, the sound twice as many samples as it was made with.

usage: py -3 make_sounds.py <out dir>      (writes <out dir>/h9/warden/fire.wav; deterministic)
"""
import os
import sys
import wave
import numpy as np

out = sys.argv[1]
os.makedirs(f"{out}/h9/warden", exist_ok=True)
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
    r = np.random.default_rng(9209)
    n = int(SR * 0.26)
    t = np.arange(n) / SR
    snap = bandpass(r.normal(size=n), 2800, 12000) * env_exp(t, 0.006, 0.0001)
    bark = bandpass(r.normal(size=n), 520, 2900) * env_exp(t, 0.026, 0.0003)
    chest = bandpass(r.normal(size=n), 130, 560) * env_exp(t, 0.032, 0.0008)
    thump = np.sin(2 * np.pi * np.cumsum(118 + 210 * np.exp(-t / 0.009)) / SR) * env_exp(t, 0.026, 0.0006)
    # the slide: back at 30 ms, home at 62 ms (the second lower and louder), each a ring and a scrape
    slide = np.zeros(n)
    for at, f, g in ((0.030, 3600, 0.7), (0.062, 2150, 1.0)):
        u = np.maximum(t - at, 0)
        on = t >= at
        slide += g * on * (np.sin(2 * np.pi * f * u) + 0.55 * np.sin(2 * np.pi * f * 1.73 * u)) * np.exp(-u / 0.005)
        slide += g * on * bandpass(r.normal(size=n), 1500, 6000) * np.exp(-u / 0.004) * 0.5
    tail = bandpass(r.normal(size=n), 400, 2200) * env_exp(t, 0.075, 0.015)
    mix = 0.80 * snap + 0.95 * bark + 1.0 * chest + 0.55 * thump + 0.16 * slide + 0.07 * tail
    mix = np.tanh(1.7 * mix) / np.tanh(1.7)
    mix = echo(mix, [(0.013, 0.12), (0.034, 0.07), (0.066, 0.035)])
    return finish(mix, 50)


write(f"{out}/h9/warden/fire.wav", store_slow(report()), SR // 2)

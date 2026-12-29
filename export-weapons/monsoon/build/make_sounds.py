"""The HR-9 Monsoon's fire sound, made from nothing but arithmetic (no recording, nothing to credit or license).

  h9/monsoon/fire.wav   a heavy machine gun held in check: a broad push of low end under a hard crack, the belt's rattle and a slow
                        heavy bolt after it, a short damped tail.

TS plays a shot at four times its speed, so it is stored four times too slow, as TS's own are and as the laser rifle's
make_sounds.py does: 22050 Hz, mono, 16 bit, the sound twice as many samples as it was made with.

usage: py -3 make_sounds.py <out dir>      (writes <out dir>/h9/monsoon/fire.wav; deterministic)
"""
import os
import sys
import wave
import numpy as np

out = sys.argv[1]
os.makedirs(f"{out}/h9/monsoon", exist_ok=True)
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
    r = np.random.default_rng(9091)
    n = int(SR * 0.38)
    t = np.arange(n) / SR
    crack = bandpass(r.normal(size=n), 1700, 10000) * env_exp(t, 0.010, 0.0001)
    body = bandpass(r.normal(size=n), 220, 1700) * env_exp(t, 0.048, 0.0005)
    chest = bandpass(r.normal(size=n), 55, 330) * env_exp(t, 0.075, 0.0012)
    thump = np.sin(2 * np.pi * np.cumsum(56 + 120 * np.exp(-t / 0.018)) / SR) * env_exp(t, 0.075, 0.0009)
    # the heavy bolt 30 and 62 ms after the shot, the belt's links between them
    metal = np.zeros(n)
    for at, f, g, d in ((0.030, 1950, 1.0, 0.009), (0.041, 5200, 0.35, 0.003), (0.049, 4700, 0.30, 0.003), (0.062, 1480, 0.9, 0.010)):
        u = np.maximum(t - at, 0)
        metal += g * (t >= at) * (np.sin(2 * np.pi * f * u) + 0.6 * np.sin(2 * np.pi * f * 1.61 * u)) * np.exp(-u / d)
    tail = bandpass(r.normal(size=n), 160, 1200) * env_exp(t, 0.10, 0.02)
    mix = 0.62 * crack + 0.75 * body + 2.1 * chest + 1.0 * thump + 0.12 * metal + 0.12 * tail
    mix = np.tanh(2.2 * mix) / np.tanh(2.2)
    mix = echo(mix, [(0.021, 0.15), (0.052, 0.08)])
    return finish(mix, 70)


write(f"{out}/h9/monsoon/fire.wav", store_slow(report()), SR // 2)

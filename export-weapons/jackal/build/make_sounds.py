"""The KV-3 Jackal's fire sound, made from nothing but arithmetic (no recording, nothing to credit or license).

  h9/jackal/fire.wav   a fast cheap submachine gun: a short flat bark, a tinny can of a receiver ringing round it, a clack
                       of the open bolt; still a low knock under it, and gone quickly, so that a burst stays separate shots.

TS plays a shot at four times its speed, so it is stored four times too slow, as TS's own are and as the laser rifle's
make_sounds.py does: 22050 Hz, mono, 16 bit, the sound twice as many samples as it was made with.

usage: py -3 make_sounds.py <out dir>      (writes <out dir>/h9/jackal/fire.wav; deterministic)
"""
import os
import sys
import wave
import numpy as np

out = sys.argv[1]
os.makedirs(f"{out}/h9/jackal", exist_ok=True)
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
    r = np.random.default_rng(3303)
    n = int(SR * 0.24)
    t = np.arange(n) / SR
    crack = bandpass(r.normal(size=n), 1800, 9500) * env_exp(t, 0.007, 0.0001)
    bark = bandpass(r.normal(size=n), 420, 2100) * env_exp(t, 0.024, 0.0003)
    chest = bandpass(r.normal(size=n), 80, 420) * env_exp(t, 0.034, 0.0008)
    knock = np.sin(2 * np.pi * np.cumsum(78 + 190 * np.exp(-t / 0.010)) / SR) * env_exp(t, 0.034, 0.0006)
    # the tube receiver rings like a can, the open bolt clacks at 18 and 36 ms
    can = sum(g * np.sin(2 * np.pi * f * t) for f, g in ((610, 1.0), (1470, 0.6), (2390, 0.35))) * env_exp(t, 0.020, 0.001)
    bolt = np.zeros(n)
    for at, f, g in ((0.018, 1900, 1.0), (0.036, 1320, 1.1)):
        u = np.maximum(t - at, 0)
        bolt += g * (t >= at) * (np.sin(2 * np.pi * f * u) + 0.6 * np.sin(2 * np.pi * f * 1.83 * u)) * np.exp(-u / 0.005)
    tail = bandpass(r.normal(size=n), 300, 1600) * env_exp(t, 0.06, 0.015)
    mix = 0.60 * crack + 0.85 * bark + 1.5 * chest + 0.85 * knock + 0.16 * can + 0.16 * bolt + 0.07 * tail
    mix = np.tanh(2.2 * mix) / np.tanh(2.2)
    mix = echo(mix, [(0.012, 0.16), (0.031, 0.07)])
    return finish(mix, 45)


write(f"{out}/h9/jackal/fire.wav", store_slow(report()), SR // 2)

"""The KV-12 Mauler's fire sound, made from nothing but arithmetic (no recording, nothing to credit or license).

  h9/mauler/fire.wav    a heavy, badly fitted machine gun: a blunt bang with a deep thud under it, overdriven, then the loose
                        works: two clanks of the bolt, the belt's rattle and the recoil spring's twang. Short, for full auto.

TS plays a shot at four times its speed, so it is stored four times too slow, as TS's own are and as the laser rifle's
make_sounds.py does: 22050 Hz, mono, 16 bit, the sound twice as many samples as it was made with.

usage: py -3 make_sounds.py <out dir>      (writes <out dir>/h9/mauler/fire.wav; deterministic)
"""
import os
import sys
import wave
import numpy as np

out = sys.argv[1]
os.makedirs(f"{out}/h9/mauler", exist_ok=True)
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
    r = np.random.default_rng(1207)
    n = int(SR * 0.30)
    t = np.arange(n) / SR
    crack = bandpass(r.normal(size=n), 1400, 9000) * env_exp(t, 0.011, 0.0002)
    body = bandpass(r.normal(size=n), 180, 1500) * env_exp(t, 0.046, 0.0006)
    chest = bandpass(r.normal(size=n), 45, 260) * env_exp(t, 0.070, 0.0015)
    thump = np.sin(2 * np.pi * np.cumsum(50 + 120 * np.exp(-t / 0.018)) / SR) * env_exp(t, 0.075, 0.001)
    # the works: the bolt home and back (dull, low clanks), the belt's links, the spring behind it
    works = np.zeros(n)
    for at, f, g, tau in ((0.026, 1240, 1.0, 0.012), (0.061, 890, 0.9, 0.015)):
        u = np.maximum(t - at, 0)
        works += g * (t >= at) * (np.sin(2 * np.pi * f * u) + 0.7 * np.sin(2 * np.pi * f * 1.41 * u) + 0.4 * np.sin(2 * np.pi * f * 2.77 * u)) * np.exp(-u / tau)
    for at in (0.036, 0.046, 0.071, 0.084):
        u = np.maximum(t - at, 0)
        works += 0.35 * (t >= at) * np.sin(2 * np.pi * (3300 + 9000 * at) * u) * np.exp(-u / 0.004)
    spring = np.sin(2 * np.pi * (310 * t + 9 * np.sin(2 * np.pi * 23 * t) / 23)) * env_exp(t, 0.09, 0.02)
    tail = bandpass(r.normal(size=n), 120, 900) * env_exp(t, 0.09, 0.02)
    mix = 0.85 * crack + 1.25 * body + 1.3 * chest + 0.62 * thump
    mix = np.tanh(2.8 * mix) / np.tanh(2.8)          # overdriven: loud and rough
    mix = mix + 0.13 * works + 0.05 * spring + 0.12 * tail
    mix = echo(mix, [(0.013, 0.18), (0.034, 0.10)])
    return finish(mix, 50)


write(f"{out}/h9/mauler/fire.wav", store_slow(report()), SR // 2)

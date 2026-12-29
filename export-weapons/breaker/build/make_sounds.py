"""The S-12 Breaker's fire sound, made from nothing but arithmetic (no recording, nothing to credit or license).

  h9/breaker/fire.wav   a pump shotgun: a wide, slow boom with a deep drop under it, a rough spread of shot in the middle
                        instead of a sharp crack, and a long rolling tail. No pump in it: the pump has its own sound.

TS plays a shot at four times its speed, so it is stored four times too slow, as TS's own are and as the laser rifle's
make_sounds.py does: 22050 Hz, mono, 16 bit, the sound twice as many samples as it was made with.

usage: py -3 make_sounds.py <out dir>      (writes <out dir>/h9/breaker/fire.wav; deterministic)
"""
import os
import sys
import wave
import numpy as np

out = sys.argv[1]
os.makedirs(f"{out}/h9/breaker", exist_ok=True)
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
    r = np.random.default_rng(12123)
    n = int(SR * 0.52)
    t = np.arange(n) / SR
    crack = bandpass(r.normal(size=n), 1600, 8500) * env_exp(t, 0.011, 0.0003)
    body = bandpass(r.normal(size=n), 220, 1700) * env_exp(t, 0.060, 0.0008)
    chest = bandpass(r.normal(size=n), 45, 300) * env_exp(t, 0.095, 0.0015)
    boom = np.sin(2 * np.pi * np.cumsum(46 + 120 * np.exp(-t / 0.024)) / SR) * env_exp(t, 0.095, 0.001)
    # the shot's spread: the mid noise broken up by a slow uneven flutter
    flutter = np.abs(bandpass(r.normal(size=n), 20, 110))
    flutter /= flutter.max()
    spread = bandpass(r.normal(size=n), 900, 4200) * flutter * env_exp(t, 0.045, 0.004)
    tail = bandpass(r.normal(size=n), 110, 1000) * env_exp(t, 0.17, 0.03)
    mix = 0.50 * crack + 0.85 * body + 2.3 * chest + 1.05 * boom + 0.60 * spread + 0.20 * tail
    mix = np.tanh(2.2 * mix) / np.tanh(2.2)
    mix = echo(mix, [(0.023, 0.18), (0.057, 0.11), (0.118, 0.07)])
    return finish(mix, 110)


write(f"{out}/h9/breaker/fire.wav", store_slow(report()), SR // 2)

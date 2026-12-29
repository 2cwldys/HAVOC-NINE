"""The KV-50 Vulture's fire sound, made from nothing but arithmetic (no recording, nothing to credit or license).

  h9/vulture/fire.wav   one huge shot from a long salvaged barrel: a whip of a crack, a wall of low end that falls away slowly,
                        the pipe of a barrel ringing after it, and the shot coming back off the rocks.

TS plays a shot at four times its speed, so it is stored four times too slow, as TS's own are and as the laser rifle's
make_sounds.py does: 22050 Hz, mono, 16 bit, the sound twice as many samples as it was made with.

usage: py -3 make_sounds.py <out dir>      (writes <out dir>/h9/vulture/fire.wav; deterministic)
"""
import os
import sys
import wave
import numpy as np

out = sys.argv[1]
os.makedirs(f"{out}/h9/vulture", exist_ok=True)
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
    r = np.random.default_rng(5093)
    n = int(SR * 0.85)
    t = np.arange(n) / SR
    crack = bandpass(r.normal(size=n), 1800, 14000) * env_exp(t, 0.014, 0.0001)
    snap = np.sin(2 * np.pi * np.cumsum(500 + 3800 * np.exp(-t / 0.006)) / SR) * env_exp(t, 0.010, 0.0002)
    body = bandpass(r.normal(size=n), 160, 1700) * env_exp(t, 0.085, 0.0008)
    chest = bandpass(r.normal(size=n), 32, 210) * env_exp(t, 0.170, 0.002)
    thump = np.sin(2 * np.pi * np.cumsum(38 + 135 * np.exp(-t / 0.030)) / SR) * env_exp(t, 0.160, 0.001)
    # the barrel rings like the pipe it is, a little off pitch, and the brake's plates with it
    ring = sum(g * np.sin(2 * np.pi * f * t) * np.exp(-t / tau) for f, g, tau in ((417, 1.0, 0.16), (1163, 0.6, 0.10), (2291, 0.35, 0.05)))
    ring *= 1.0 - np.exp(-t / 0.004)
    roll = bandpass(r.normal(size=n), 60, 520) * env_exp(t, 0.24, 0.05)
    mix = 1.15 * crack + 0.45 * snap + 1.15 * body + 1.5 * chest + 0.70 * thump
    mix = np.tanh(2.3 * mix) / np.tanh(2.3)
    mix = mix + 0.050 * ring + 0.55 * roll
    mix = echo(mix, [(0.061, 0.20), (0.137, 0.15), (0.243, 0.10), (0.391, 0.06)])
    return finish(mix, 160)


write(f"{out}/h9/vulture/fire.wav", store_slow(report()), SR // 2)

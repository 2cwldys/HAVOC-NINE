"""The Smart SMG's fire sound, made from nothing but arithmetic (no recording, nothing to credit or license).

  h9/smartsmg/fire.wav   a smart, slightly electronic report: a dry crack, a quick rising two-tone chirp (the targeting
                            chip), a tight low thump and a little comb of echo. Snappier and drier than the pistol's.

TS plays a shot at four times its speed, so it is stored four times too slow, as TS's own are and as the laser rifle's
make_sounds.py does: 22050 Hz, mono, 16 bit, the sound twice as many samples as it was made with.

usage: py -3 make_sounds.py <out dir>      (writes <out dir>/h9/smartsmg/fire.wav; deterministic)
"""
import os
import sys
import wave
import numpy as np

out = sys.argv[1]
os.makedirs(f"{out}/h9/smartsmg", exist_ok=True)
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
    r = np.random.default_rng(4402)
    n = int(SR * 0.22)
    t = np.arange(n) / SR
    crack = bandpass(r.normal(size=n), 1800, 11000) * env_exp(t, 0.014, 0.0002)
    body = bandpass(r.normal(size=n), 400, 3000) * env_exp(t, 0.03, 0.0004)
    thump = np.sin(2 * np.pi * (110 + 110 * np.exp(-t / 0.012)) * t) * env_exp(t, 0.035, 0.0008)
    # the chip: two short tones that climb a fifth, with a touch of vibrato
    f = np.where(t < 0.03, 2200 + 14000 * t, 2620 + 3500 * np.maximum(t - 0.03, 0))
    chirp = np.sin(2 * np.pi * np.cumsum(f) / SR + 0.6 * np.sin(2 * np.pi * 90 * t)) * env_exp(t, 0.04, 0.0008)
    ring = np.sin(2 * np.pi * 3000 * t) * np.sin(2 * np.pi * 47 * t) * env_exp(t, 0.05, 0.0008)
    mix = 0.60 * crack + 0.45 * body + 0.70 * thump + 0.28 * chirp + 0.12 * ring
    mix = np.tanh(1.7 * mix) / np.tanh(1.7)
    mix = echo(mix, [(0.013, 0.16), (0.031, 0.07)])
    return finish(mix, 35)


write(f"{out}/h9/smartsmg/fire.wav", store_slow(report()), SR // 2)

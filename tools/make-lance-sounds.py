"""HAVOC 9 Strategy: the Orbital Lance's sounds and the map's ping (docs/STRATEGY.txt 9, 15.6), synthesised by script from nothing but
numpy. Writes 16 bit mono WAV at 22050 Hz (the format of the repo's own sounds) into H9XASH/ts/sound/h9/strategy/ unless another folder is
given.

usage: python tools/make-lance-sounds.py [out_dir]

The files, and what each is for:
  lance_alarm.wav    1.0 s   the warning at the mark, played every second while the ring stands (st_lance.amxx): a two-tone klaxon,
                             a hard square-ish tone stepping 880 -> 660 Hz, with a short ring-off so the repeats pulse
  lance_charge.wav   2.0 s   the last two seconds of the warning: a charge-up that rises from 180 Hz to 1.6 kHz, its harmonics opening,
                             with a crackle of static growing under it, cut off at the top (the first beam lands then)
  lance_beam.wav     1.8 s   one beam landing: a falling zap (3 kHz down to 200 Hz) over a sizzle, then a deep thump and a roll of
                             blast, then a crackle of embers dying away
  lance_uplink.wav   0.5 s   the commander's confirmation as he fires: three quick rising data chirps
  lance_ready.wav    0.6 s   the commander's chime when the cooldown is over: two soft bell tones, a fifth apart
  st_ping.wav        0.35 s  a teammate's ping on the map: a clean high blip with a short echo

One-shots fade in over 1 ms and out over their last 20 to 60 ms. Every file is scaled so its loudest sample is -1 dBFS (0.891); nothing
clips. Deterministic: each sound has its own fixed seed. No third-party material is used.
"""
import os
import struct
import sys
import wave

import numpy as np

SR = 22050
PEAK = 10 ** (-1 / 20)
HERE = os.path.dirname(os.path.abspath(__file__))
DEFAULT_OUT = os.path.join(HERE, "..", "H9XASH", "ts", "sound", "h9", "strategy")


def times(n):
    return np.arange(n) / SR


def noise_band(n, lo, hi, rng):
    f = np.fft.rfftfreq(n, 1 / SR)
    spec = (rng.standard_normal(len(f)) + 1j * rng.standard_normal(len(f))) * ((f >= lo) & (f <= hi))
    x = np.fft.irfft(spec, n)
    return x / (np.max(np.abs(x)) + 1e-9)


def sweep(t, f0, f1, curve=1.0):
    """A tone whose pitch goes from f0 to f1 over the length of t (curve > 1: slow at first)."""
    T = t[-1] if len(t) else 1.0
    u = (t / T) ** curve
    freq = f0 + (f1 - f0) * u
    return np.sin(2 * np.pi * np.cumsum(freq) / SR), freq


def one_shot(x, release=0.03):
    n = len(x)
    a = min(n, int(0.001 * SR))
    r = min(n, int(release * SR))
    env = np.ones(n)
    env[:a] = np.linspace(0, 1, a)
    env[n - r:] *= np.linspace(1, 0, r)
    return x * env


def norm(x):
    return x / (np.max(np.abs(x)) + 1e-12) * PEAK


def write(path, x):
    x = np.clip(norm(x), -1, 1)
    data = (x * 32767).astype("<i2").tobytes()
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(SR)
        w.writeframes(data)
    rms = float(np.sqrt(np.mean(x * x)))
    print("wrote %-60s %.2f s  rms %.3f" % (path, len(x) / SR, rms))


def alarm(rng):
    t = times(int(1.0 * SR))
    out = np.zeros(len(t))
    for start, f in ((0.0, 880.0), (0.42, 660.0)):
        n = int(0.36 * SR)
        tt = times(n)
        tone = np.sin(2 * np.pi * f * tt) + 0.45 * np.sin(2 * np.pi * 2 * f * tt) + 0.25 * np.sin(2 * np.pi * 3 * f * tt)
        tone = np.tanh(2.2 * tone)   # the klaxon's hard edge
        env = np.minimum(1, tt / 0.01) * np.exp(-np.maximum(0, tt - 0.28) / 0.03)
        i = int(start * SR)
        out[i:i + n] += tone * env
    return one_shot(out, 0.05)


def charge(rng):
    t = times(int(2.0 * SR))
    s1, freq = sweep(t, 180.0, 1600.0, 1.6)
    s2 = np.sin(2 * np.pi * np.cumsum(freq * 2.01) / SR)
    s3 = np.sin(2 * np.pi * np.cumsum(freq * 3.03) / SR)
    open_ = (t / t[-1]) ** 1.5
    tone = s1 + open_ * (0.5 * s2 + 0.3 * s3)
    crack = noise_band(len(t), 2000, 8000, rng) * (rng.random(len(t)) < 0.02 + 0.2 * open_) * open_
    swell = 0.25 + 0.75 * open_
    return one_shot((tone * 0.7 + crack * 0.6) * swell, 0.01)


def beam(rng):
    t = times(int(1.8 * SR))
    out = np.zeros(len(t))
    # the zap: falling from 3 kHz to 200 Hz in a quarter second, with a sizzle on it
    n = int(0.3 * SR)
    tz = times(n)
    z, _ = sweep(tz, 3000.0, 200.0, 0.5)
    sizzle = noise_band(n, 3000, 9000, rng) * 0.5
    out[:n] += (z * 0.8 + sizzle) * np.exp(-tz / 0.18)
    # the thump and the blast's roll
    i = int(0.08 * SR)
    nb = len(t) - i
    tb = times(nb)
    phase = 2 * np.pi * (40 * tb + (110 - 40) * 0.06 * (1 - np.exp(-tb / 0.06)))
    thump = np.sin(phase) * np.exp(-tb / 0.35)
    roll = noise_band(nb, 40, 900, rng) * np.exp(-tb / 0.5) * 0.8
    out[i:] += thump * 1.2 + roll
    # embers: sparse crackle dying away
    crack = noise_band(len(t), 1500, 7000, rng) * (rng.random(len(t)) < 0.03) * np.exp(-t / 0.7) * 0.7
    out += crack
    return one_shot(np.tanh(1.4 * out), 0.06)


def uplink(rng):
    t = times(int(0.5 * SR))
    out = np.zeros(len(t))
    for k in range(3):
        n = int(0.09 * SR)
        tt = times(n)
        c, _ = sweep(tt, 900 + 300 * k, 1800 + 400 * k, 1.0)
        env = np.minimum(1, tt / 0.004) * np.exp(-tt / 0.05)
        i = int(k * 0.13 * SR)
        out[i:i + n] += c * env
    return one_shot(out, 0.03)


def ready(rng):
    t = times(int(0.6 * SR))
    out = np.zeros(len(t))
    for start, f in ((0.0, 784.0), (0.16, 1175.0)):
        i = int(start * SR)
        tt = times(len(t) - i)
        bell = (np.sin(2 * np.pi * f * tt) + 0.3 * np.sin(2 * np.pi * 2.76 * f * tt) * np.exp(-tt / 0.08)) * np.exp(-tt / 0.22)
        out[i:] += bell * np.minimum(1, tt / 0.003)
    return one_shot(out, 0.03)


def ping(rng):
    t = times(int(0.35 * SR))
    out = np.zeros(len(t))
    for start, level in ((0.0, 1.0), (0.12, 0.35)):
        i = int(start * SR)
        tt = times(len(t) - i)
        out[i:] += level * np.sin(2 * np.pi * 1760 * tt) * np.exp(-tt / 0.05) * np.minimum(1, tt / 0.002)
    return one_shot(out, 0.02)


SOUNDS = [("lance_alarm.wav", alarm, 901), ("lance_charge.wav", charge, 902), ("lance_beam.wav", beam, 903),
          ("lance_uplink.wav", uplink, 904), ("lance_ready.wav", ready, 905), ("st_ping.wav", ping, 906)]


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else DEFAULT_OUT
    os.makedirs(out, exist_ok=True)
    for name, fn, seed in SOUNDS:
        write(os.path.join(out, name), fn(np.random.default_rng(seed)))
    return 0


if __name__ == "__main__":
    sys.exit(main())

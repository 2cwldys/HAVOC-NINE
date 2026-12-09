"""The sound of a permanent death, heard by everybody in the server: a short breath that is cut off by a low, dissonant strike, which dies away.
22050 Hz mono, 16 bit, no outside material.
usage: python tools/make-ck-sound.py <outfile.wav>"""
import os
import sys
import wave

import numpy as np

SR = 22050
rng = np.random.default_rng(9)


def low(x, hz):
    """a one-pole low pass"""
    a = 1.0 - np.exp(-2 * np.pi * hz / SR)
    y = np.empty_like(x)
    s = 0.0
    for i, v in enumerate(x):
        s += a * (v - s)
        y[i] = s
    return y


n = int(SR * 2.4)
t = np.arange(n) / SR
out = np.zeros(n)

# the breath: noise that swells for a fifth of a second and stops dead
k = int(SR * 0.22)
swell = low(rng.standard_normal(k), 900) * (np.arange(k) / k) ** 3
out[:k] += swell / np.max(np.abs(swell)) * 0.35

# the strike: a low tone with its minor second and a tritone over it, each with a beat, and the knock of the hammer
h = t[: n - k]
strike = np.zeros(n - k)
for hz, amp, tau in ((55.0, 1.0, 0.70), (58.3, 0.8, 0.60), (77.8, 0.45, 0.45), (164.8, 0.30, 0.25), (233.1, 0.28, 0.20), (466.9, 0.12, 0.10)):
    strike += amp * np.sin(2 * np.pi * hz * h * (1 + 0.004 * np.exp(-h / 0.05))) * np.exp(-h / tau)
knock = low(rng.standard_normal(n - k), 1800) * np.exp(-h / 0.018)
strike = strike / np.max(np.abs(strike)) + 0.55 * knock / np.max(np.abs(knock))
strike[:33] *= np.linspace(0, 1, 33)
out[k:] += strike

# the room it stands in
wet = np.zeros(n)
for d, g in ((0.061, 0.30), (0.097, 0.24), (0.143, 0.18), (0.211, 0.13), (0.307, 0.09)):
    i = int(SR * d)
    wet[i:] += g * out[: n - i]
out += low(wet, 1200)
m = int(SR * 0.35)
out[n - m:] *= np.linspace(1, 0, m) ** 2
out = out / np.max(np.abs(out)) * 0.5

os.makedirs(os.path.dirname(os.path.abspath(sys.argv[1])), exist_ok=True)
with wave.open(sys.argv[1], "wb") as w:
    w.setnchannels(1)
    w.setsampwidth(2)
    w.setframerate(SR)
    w.writeframes(np.round(out * 32767).astype("<i2").tobytes())
print("%s: %.2f s, peak %.2f, rms %.3f" % (sys.argv[1], n / SR, np.max(np.abs(out)), np.sqrt(np.mean(out ** 2))))

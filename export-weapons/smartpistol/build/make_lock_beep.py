"""The Smart Link's lock beep, from arithmetic: two short soft tones a fifth apart, the second brighter.
Played by reTS/cl_dll/ms/smartlock.cpp when a lock completes. Stored as it is heard (no 4x slow form).
usage: py -3 make_lock_beep.py <out dir>   (writes <out dir>/h9/smartlink/lock.wav, 22050 Hz mono 16 bit)"""
import os
import sys
import wave
import numpy as np

out = sys.argv[1]
os.makedirs(f"{out}/h9/smartlink", exist_ok=True)
SR = 22050
n = int(SR * 0.22)
x = np.zeros(n)


def tone(at, f, dur, amp):
    i = int(SR * at)
    t = np.arange(int(SR * dur)) / SR
    y = (np.sin(2 * np.pi * f * t) + 0.3 * np.sin(4 * np.pi * f * t)) * np.minimum(t / 0.004, 1.0) * np.exp(-t / (dur * 0.35)) * amp
    x[i:i + len(y)] += y


tone(0.0, 1320, 0.09, 0.8)
tone(0.075, 1980, 0.14, 0.7)
x[-int(SR * 0.02):] *= np.linspace(1, 0, int(SR * 0.02))
x *= 0.7 / np.max(np.abs(x))
pcm = np.round(x * 32767).astype("<i2")
w = wave.open(f"{out}/h9/smartlink/lock.wav", "wb")
w.setnchannels(1)
w.setsampwidth(2)
w.setframerate(SR)
w.writeframes(pcm.tobytes())
w.close()
print(len(pcm) / SR, "s")

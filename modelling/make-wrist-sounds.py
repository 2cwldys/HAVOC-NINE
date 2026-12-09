"""The wrist menu's two sounds, made from sine waves and filtered noise alone: h9/ctx/wrist_up.wav and wrist_down.wav (22050 Hz, 16 bit, mono)."""
import sys, wave, os
import numpy as np
RATE = 22050
def tone(t, f0, f1, dur, at, vol, decay):
    x = t - at; on = (x >= 0) & (x < dur); u = np.clip(x / dur, 0, 1)
    ph = 2 * np.pi * (f0 * np.clip(x, 0, dur) + (f1 - f0) * np.clip(x, 0, dur) ** 2 / (2 * dur))
    return on * vol * np.sin(ph) * np.minimum(u / .06, 1) * np.exp(-decay * u) * np.minimum((1 - u) / .1, 1)
def cloth(t, at, dur, vol, seed):
    n = np.random.RandomState(seed).randn(len(t)); k = np.hanning(9); n = np.convolve(n, k / k.sum(), 'same'); n -= np.convolve(n, np.ones(61) / 61, 'same')
    return vol * n * np.sin(np.pi * np.clip((t - at) / dur, 0, 1)) ** 2
def up():
    t = np.arange(int(RATE * .42)) / RATE
    return cloth(t, 0, .20, .22, 7) + tone(t, 520, 780, .13, .12, .30, 1.5) + tone(t, 1170, 1175, .22, .20, .22, 4) + tone(t, 1755, 1760, .20, .21, .08, 5)
def down():
    t = np.arange(int(RATE * .32)) / RATE
    return tone(t, 1170, 1165, .10, 0, .16, 3) + tone(t, 780, 430, .16, .05, .28, 2) + cloth(t, .10, .20, .20, 11)
out = sys.argv[1]; os.makedirs(out, exist_ok=True)
for name, s in (('wrist_up', up()), ('wrist_down', down())):
    s = s / np.abs(s).max() * .5; pcm = (s * 32767).astype('<i2')
    with wave.open(os.path.join(out, name + '.wav'), 'wb') as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(RATE); w.writeframes(pcm.tobytes())
    print(name, '%.2f s' % (len(s) / RATE), 'peak %.2f' % np.abs(s).max(), 'rms %.3f' % np.sqrt((s ** 2).mean()), 'first/last sample', pcm[0], pcm[-1])

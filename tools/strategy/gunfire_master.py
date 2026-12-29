"""What Strategy's gunfire sounds share (gun_sounds.py, far_sounds.py, tools/make-vehicle-sounds.py): a tilt, a loudness meter and the
compressor and soft clip that bring a shot to a loudness with its peak still under full scale. numpy alone; `sr` is the rate it is heard at."""
import numpy as np


def lowpass(x, hz, sr, order=2):
    f = np.fft.rfftfreq(len(x), 1 / sr)
    return np.fft.irfft(np.fft.rfft(x) / (1 + (f / hz) ** (2 * order)), len(x))


def presence(x, db, sr):
    """db more above 500 Hz."""
    f = np.fft.rfftfreq(len(x), 1 / sr)
    g = (f / 500) ** 2
    return np.fft.irfft(np.fft.rfft(x) * (1 + g * 10 ** (db / 20)) / (1 + g), len(x))


def loudness(x, sr):
    """The loudest 400 ms, K weighted (ITU-R BS.1770's curve as gains)."""
    n = len(x) + sr
    f = np.maximum(np.fft.rfftfreq(n, 1 / sr), 1e-3)
    high = (f ** 2 / np.sqrt((f ** 2 - 38.13 ** 2) ** 2 + (f * 38.13 / 0.5003) ** 2)) ** 2
    shelf = 1 + (10 ** (4 / 10) - 1) / (1 + (1680 / f) ** 4)
    p = np.fft.irfft(np.fft.rfft(np.pad(x, (sr // 2, sr - sr // 2))) * np.sqrt(high * shelf), n) ** 2
    c = np.concatenate(([0], np.cumsum(p)))
    b = int(0.4 * sr)
    return -0.691 + 10 * np.log10(max((c[b:] - c[:-b]).max() / b, 1e-9))


def master(x, target, sr):
    """Compressed and softly clipped until a shot is as loud as asked."""
    x = x / np.abs(x).max()
    w = int(0.0015 * sr)
    peak = np.abs(np.pad(x, w))
    env = np.max(np.stack([np.roll(peak, s) for s in range(-w, w + 1, 11)]), axis=0)[w:-w]
    env = np.convolve(np.pad(env, w, mode="edge"), np.hanning(2 * w + 1) / np.hanning(2 * w + 1).sum(), mode="valid")
    best = None
    lo, hi = 0.0, 1.0
    ceiling = 10 ** (-0.6 / 20)
    for _ in range(18):
        k = (lo + hi) / 2  # one knob: how far the quiet parts come up, and how hard it is driven
        y = x * np.maximum(env, 0.02) ** (-0.55 * k)
        y = lowpass(np.tanh(y * (1 + 6 * k)), min(19000, sr * 0.45), sr, 4)
        y *= ceiling / np.abs(y).max()
        best = y
        if loudness(y, sr) < target:
            lo = k
        else:
            hi = k
    if loudness(best, sr) > target + 0.1:
        best = best * 10 ** ((target - loudness(best, sr)) / 20)
    return best

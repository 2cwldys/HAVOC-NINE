"""The match's own sounds for Strategy, synthesised (HAVOC 9's own, no third-party material; docs/STRATEGY.txt 10.2i). Writes 16 bit mono
WAV at 22050 Hz into both sound folders unless one is given:

  python tools/strategy/match_sounds.py [out_dir]

  collapse.wav        4.2 s  a building coming down: the charge, the frame giving way (steel groaning), slabs landing one after another, grit
  collapse_small.wav  1.4 s  a barricade: a crack, planks and plates, a short fall
  zone_tick1..4.wav   0.1 s  a zone being taken, one a second to those who take it: four steps up, by how far it has come
  zone_taken.wav      1.0 s  the zone is theirs: the four steps and the fifth held
  zone_lost.wav       0.9 s  a zone of theirs is lost: three steps down
  ticket_tick.wav     0.12 s a ticket lost while few are left: a dry, low knock

Loudness: BS.1770 over the loudest 400 ms (gunfire_master.loudness), in SOUNDS. GPLv3."""
import os
import sys
import wave

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from gunfire_master import loudness, lowpass, master, presence  # noqa: E402

SR = 22050
ROOT = os.path.join(HERE, "..", "..")
OUT = [os.path.join(ROOT, "H9XASH", "ts", "sound", "h9", "strategy"), os.path.join(ROOT, "xash3d-h9-patches", "overlay", "ts", "sound", "h9", "strategy")]


def t_of(sec):
    return np.arange(int(sec * SR)) / SR


def noise(r, sec, lo, hi):
    n = int(sec * SR)
    f = np.fft.rfftfreq(n, 1 / SR)
    x = np.fft.irfft((r.standard_normal(len(f)) + 1j * r.standard_normal(len(f))) * ((f >= lo) & (f <= hi)), n)
    return x / np.abs(x).max()


def put(x, at, s):
    i = int(at * SR)
    s = s[:max(0, len(x) - i)]
    x[i:i + len(s)] += s


def fall(t, f0, f1, tau, die):
    return np.exp(-t / die) * np.sin(2 * np.pi * (f1 * t + (f0 - f1) * tau * (1 - np.exp(-t / tau))))


def slab(r, size):
    """A slab or a girder landing: a thump lower the larger it is, its crunch, and the ring of the steel in it."""
    t = t_of(0.5)
    x = size * fall(t, 130 - 50 * size, 55 - 15 * size, 0.05, 0.08 + 0.09 * size)
    x += 0.8 * noise(r, 0.5, 150, 1800) * np.exp(-t / (0.03 + 0.05 * size)) * np.minimum(1, t / 0.002)
    for f in r.uniform(260, 1500, 4):
        x += 0.12 * r.random() * np.sin(2 * np.pi * f * t + r.random() * 6) * np.exp(-t / r.uniform(0.04, 0.16))
    return x


def groan(r, sec, f0, f1):
    """Steel under load: a rough tone that slips as it bends."""
    t = t_of(sec)
    f = f0 + (f1 - f0) * (t / sec) ** 1.6 + 9 * np.cumsum(r.standard_normal(len(t))) / np.sqrt(len(t))
    ph = 2 * np.pi * np.cumsum(f) / SR
    x = sum(np.sin(k * ph + r.random() * 6) / k ** 0.7 for k in (1, 2.13, 3.31, 4.72))
    grip = 0.5 + 0.5 * lowpass(noise(r, sec, 3, 40), 40, SR)
    return x * grip * np.sin(np.pi * t / sec) ** 0.7 / 3


def grit(r, x, a, b, count, loud):
    for _ in range(count):
        t = a + (b - a) * r.random() ** 1.5
        s = t_of(0.03)
        put(x, t, loud * r.uniform(0.2, 1) * (1 - 0.7 * (t - a) / (b - a)) * noise(r, 0.03, 700, 5200) * np.exp(-s / r.uniform(0.002, 0.009)))


def collapse(r):
    x = np.zeros(int(4.2 * SR))
    t = t_of(4.2)
    x += 1.3 * fall(t, 120, 34, 0.12, 0.35) + 1.1 * noise(r, 4.2, 300, 6000) * np.exp(-t / 0.03) + 0.7 * noise(r, 4.2, 60, 700) * np.exp(-t / 0.3)
    put(x, 0.25, 0.55 * groan(r, 1.1, 210, 95))
    put(x, 0.7, 0.4 * groan(r, 0.9, 330, 140))
    for i, at in enumerate(np.concatenate((0.55 + np.sort(r.uniform(0, 1.3, 9)), [1.75, 2.25, 2.7]))):  # the floors, faster and then the last pieces
        put(x, at, slab(r, r.uniform(0.35, 1.0) if i < 9 else r.uniform(0.3, 0.6)))
    x += 0.45 * noise(r, 4.2, 70, 900) * np.clip((t - 0.4) / 0.5, 0, 1) * np.exp(-np.maximum(t - 1.2, 0) / 0.7)  # the roar of it
    grit(r, x, 0.7, 4.0, 170, 0.3)
    x += 0.06 * noise(r, 4.2, 900, 5000) * np.clip((t - 1) / 0.6, 0, 1) * np.exp(-np.maximum(t - 1.8, 0) / 0.8)  # dust
    return x


def collapse_small(r):
    x = np.zeros(int(1.4 * SR))
    t = t_of(1.4)
    x += 0.7 * fall(t, 150, 60, 0.05, 0.12) + noise(r, 1.4, 400, 6000) * np.exp(-t / 0.02)
    for at in (0.12, 0.2, 0.31, 0.48, 0.62):
        put(x, at, slab(r, r.uniform(0.1, 0.4)))
    grit(r, x, 0.1, 1.3, 60, 0.3)
    return x


STEPS = [392.0, 440.0, 523.25, 587.33, 783.99]  # G A C D and the G above: open, neither glad nor sad until the last


def note(f, sec, die, bright=0.25):
    t = t_of(sec)
    return np.minimum(1, t / 0.003) * np.exp(-t / die) * (np.sin(2 * np.pi * f * t) + bright * np.sin(4 * np.pi * f * t) * np.exp(-t / (die / 2)) + 0.1 * np.sin(2 * np.pi * 3.01 * f * t) * np.exp(-t / (die / 4)))


def zone_taken(r):
    x = np.zeros(int(1.0 * SR))
    for i, f in enumerate(STEPS):
        put(x, 0.075 * i, (0.7 if i < 4 else 1.0) * note(f, 0.7, 0.05 if i < 4 else 0.22))
    put(x, 0.3, 0.5 * note(STEPS[2], 0.7, 0.22))
    return x


def zone_lost(r):
    x = np.zeros(int(0.9 * SR))
    for i, f in enumerate((523.25, 415.3, 311.13)):
        put(x, 0.13 * i, note(f, 0.6, 0.07 if i < 2 else 0.2, 0.45))
    put(x, 0.26, 0.6 * note(155.56, 0.6, 0.2, 0.5))
    return x


def ticket_tick(r):
    t = t_of(0.12)
    return note(196.0, 0.12, 0.022, 0.6) + 0.5 * noise(r, 0.12, 900, 3500) * np.exp(-t / 0.003)


# name, maker, loudness (LUFS), dB more above 500 Hz; the blasts are pressed to their loudness as the guns are, the rest only scaled
SOUNDS = [("collapse", collapse, -9.0, 3), ("collapse_small", collapse_small, -11.0, 2), ("zone_taken", zone_taken, -17.0, 0), ("zone_lost", zone_lost, -17.0, 0),
          ("ticket_tick", ticket_tick, -23.0, 0)] + [(f"zone_tick{i + 1}", lambda r, f=STEPS[i]: note(f, 0.1, 0.02), -25.0, 0) for i in range(4)]


def main():
    out = sys.argv[1:2] or OUT
    for i, (name, make, level, more) in enumerate(SOUNDS):
        x = make(np.random.default_rng(700 + i))
        x[:22] *= np.linspace(0, 1, 22)
        tail = min(len(x) // 4, int(0.15 * SR))
        x[-tail:] *= np.linspace(1, 0, tail) ** 2
        x = master(presence(lowpass(x, 3800, SR, 1), more, SR), level, SR) if more else x * min(0.9 / np.abs(x).max(), 10 ** ((level - loudness(x, SR)) / 20))
        for folder in out:
            os.makedirs(folder, exist_ok=True)
            with wave.open(os.path.join(folder, name + ".wav"), "wb") as w:
                w.setnchannels(1), w.setsampwidth(2), w.setframerate(SR)
                w.writeframes((np.clip(x, -1, 1) * 32767).astype("<i2").tobytes())
        print(f"{name:15s} {len(x) / SR:.2f} s  {loudness(x, SR):6.1f} LUFS  peak {np.abs(x).max():.2f}")


if __name__ == "__main__":
    main()

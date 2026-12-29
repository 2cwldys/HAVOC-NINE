"""Masters the fire sounds of Strategy's ten guns (weapon ids 54 to 63) as one family (docs/STRATEGY.txt 10.2a):
    python tools/strategy/gun_sounds.py [gun ...]
Each gun's own export-weapons/<gun>/build/make_sounds.py makes the report, its voice. This runs it into a temporary folder and adds what the
ten lacked beside TS's guns (tools/strategy/gun_loudness.mjs): an open-air tail (dark noise and a few late echoes, longer for a heavier gun)
and density: a compressor and a soft clip bring the shot to the loudness given here, its peak still under full scale.
Written to H9XASH/ts, xash3d-h9-patches/overlay/ts and export-weapons/<gun>/ts, stored four times too slow as TS plays it. Deterministic,
from arithmetic alone: nothing to credit. Run it after any change to a gun's make_sounds.py."""
import os, subprocess, sys, tempfile, wave
import numpy as np
from gunfire_master import loudness, lowpass, master, presence

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "../.."))
SR = 88200  # a stored sample's rate as it is heard: 22050 played at four times its speed
# gun: loudness of a shot (LUFS over its loudest 400 ms), presence (dB more above 500 Hz: the reports were nearly all below 200),
# the tail's share of the report, its fall (s), its top at the start (Hz), length (s)
GUNS = {
    "halcyon": (-8.0, 5, 0.10, 0.20, 2600, 0.75),
    "ripsaw": (-6.1, 9, 0.13, 0.24, 2000, 0.90),
    "kestrel": (-10.0, 1, 0.07, 0.13, 3000, 0.50),
    "jackal": (-8.0, 4, 0.09, 0.17, 1900, 0.60),
    "monsoon": (-7.0, 8, 0.12, 0.24, 2400, 0.90),
    "mauler": (-6.6, 5, 0.14, 0.27, 1700, 1.00),
    "meridian": (-7.0, 8, 0.16, 0.38, 2600, 1.50),
    "vulture": (-6.3, 5, 0.19, 0.46, 1700, 1.80),
    "warden": (-9.0, 0, 0.09, 0.16, 2600, 0.60),
    "breaker": (-6.3, 9, 0.15, 0.28, 1700, 1.05),
}

def read(path):
    with wave.open(path) as w:
        return np.frombuffer(w.readframes(w.getnframes()), "<i2") / 32768.0


def tail(x, share, tau, top, length, seed):
    """The report in the open: noise that falls and darkens, and four late, dull echoes of the report itself."""
    n = int(SR * length)
    y = np.zeros(n)
    y[:min(n, len(x))] = x[:n]
    t = np.arange(n) / SR
    rng = np.random.default_rng(seed)
    noise = rng.standard_normal(n)
    bright, dark = lowpass(noise, top, SR), lowpass(noise, top * 0.28, SR)
    bright /= np.abs(bright).max()
    dark /= np.abs(dark).max()
    k = np.exp(-t / (tau * 0.5))
    air = (bright * k + dark * (1 - k)) * np.exp(-t / tau) * np.minimum(1, t / 0.012)
    # a slow, uneven swell, as from ground that is not flat
    air *= 1 + 0.35 * np.sin(2 * np.pi * (3.1 + rng.random()) * t + rng.random() * 6)
    dull = lowpass(y, top * 0.6, SR)
    for at, g in ((0.071, 0.5), (0.133, 0.38), (0.211, 0.28), (0.337, 0.18)):
        d = int(at * (0.8 + tau) * SR)
        if d < n:
            y[d:] += dull[:n - d] * g * share * 2.2
    return y + air * share * 1.6 * np.abs(x).max()


def main():
    names = sys.argv[1:] or list(GUNS)
    for i, g in enumerate(GUNS):
        if g not in names:
            continue
        target, bright, share, tau, top, length = GUNS[g]
        with tempfile.TemporaryDirectory() as tmp:
            subprocess.run([sys.executable, f"{ROOT}/export-weapons/{g}/build/make_sounds.py", tmp], check=True, stdout=subprocess.DEVNULL)
            x = read(f"{tmp}/h9/{g}/fire.wav")
        y = tail(presence(x, bright, SR), share, tau, top, length, 540 + i)
        fade = int(0.12 * SR)
        y[-fade:] *= np.linspace(1, 0, fade) ** 2
        y = master(y, target, SR)
        y[-fade:] *= np.linspace(1, 0, fade)
        pcm = np.round(y * 32767).astype("<i2").tobytes()
        for base in ("H9XASH/ts", "xash3d-h9-patches/overlay/ts", f"export-weapons/{g}/ts"):
            with wave.open(f"{ROOT}/{base}/sound/h9/{g}/fire.wav", "wb") as w:
                w.setnchannels(1)
                w.setsampwidth(2)
                w.setframerate(SR // 4)
                w.writeframes(pcm)
        print(f"{g:9} {loudness(x / np.abs(x).max() * 0.89, SR):6.1f} -> {loudness(y, SR):6.1f} LUFS (asked {target})  {length:.2f} s")


if __name__ == "__main__":
    main()

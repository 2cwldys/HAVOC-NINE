#!/usr/bin/env python3
# The side's voice on the radio (docs/STRATEGY.txt 15.12): every line of the events in src/include/st_callouts.inc, in two voices.
#   python tools/strategy/radio_lines.py --helper <h9kokoro64.exe, in a whole ts/h9tts folder> [--work <folder>] [--only <name>]
# The helper is the one H9 ships (ts/h9tts/bin). Kokoro-82M and its voices are hexgrad's, Apache-2.0 (h9tts/NOTICE.txt). What it speaks goes
# through a radio made here: a narrow band, a compressor, a little clipping and hiss, a key click before and a squelch tail after.
# Writes ts/sound/h9/strategy/radio/<voice>_<event>_<letter>.wav or <voice>_<event><n>.wav, 11025 Hz 8 bits, into H9XASH and the overlay. GPLv3.
import argparse, subprocess, wave, zlib
from pathlib import Path
import numpy as np

ROOT = Path(__file__).resolve().parents[2]
OUT = [ROOT / "H9XASH/ts/sound/h9/strategy/radio", ROOT / "xash3d-h9-patches/overlay/ts/sound/h9/strategy/radio"]
RATE, LEVEL = 11025, -15.0  # LEVEL: every clip's loudness, LUFS
VOICES = {1: ("man", 9, 0.97), 2: ("woman", 1, 0.93)}  # the catalogue's variant (h9tts/voices.txt) and how fast it is played
LETTERS = "Alpha Bravo Charlie Delta Echo Foxtrot Golf Hotel India Juliett Kilo Lima".split()
LINES = {
    "taken": "Zone {} is ours.",
    "lost": "We lost zone {}.",
    "taken1": "The zone is ours.",
    "lost1": "One of our zones is lost.",
    "base1": "Our base is under attack.",
    "base2": "They are hitting our base! Get back and defend.",
    "edge1": "Our base will not hold much longer. Defend the barracks!",
    "low1": "We are running out of tickets. Make every life count.",
    "foelow1": "The enemy is almost out of tickets. Keep pushing.",
    "armour1": "Enemy armour nearby. Take cover!",
    "armour2": "Watch out, enemy armour near you.",
    "victory1": "It is over. The field is ours. Well done, everyone.",
    "defeat1": "We have lost this one. All units, fall back.",
}
# What speech recognition mishears in a voice is said otherwise by it: "Golf is lost" as "gulf is last", the woman's "lost zone Bravo" as "so in".
OTHERWISE = {(2, "lost", w): "Zone {} is lost." for w in LETTERS if w != "Golf"}


def band(x, lo, hi, rate):
    f = np.fft.rfft(x)
    hz = np.fft.rfftfreq(len(x), 1 / rate)
    gain = 1 / np.sqrt(1 + (lo / np.maximum(hz, 1)) ** 6) / np.sqrt(1 + (hz / hi) ** 10)
    return np.fft.irfft(f * gain, len(x))


def resample(x, src, dst):
    n = int(len(x) * dst / src)
    return np.interp(np.arange(n) * src / dst, np.arange(len(x)), x)


def radio(x, rate, rng):
    loud = np.flatnonzero(np.abs(x) > 0.02 * np.abs(x).max())
    x = x[max(loud[0] - rate // 50, 0):loud[-1] + rate // 20]
    head, tail = int(0.07 * rate), int(0.16 * rate)
    x = np.concatenate([np.zeros(head), x, np.zeros(tail)])
    x = band(x, 330, 3700, rate)
    env = np.sqrt(np.convolve(x * x, np.ones(rate // 60) / (rate // 60), "same"))
    x = x / np.maximum(env, 0.12 * env.max()) ** 0.55            # quiet syllables come up
    x = np.tanh(2.2 * x / np.abs(x).max()) + 0.12 * band(rng.standard_normal(len(x)), 500, 2600, rate) / 3
    t = np.arange(len(x)) / rate
    end = len(x) - tail
    gate = np.where(t < 0.015, 0, 1.0)
    burst = band(rng.standard_normal(len(x)), 700, 3200, rate) * 0.5
    x *= gate
    x[int(0.015 * rate):int(0.03 * rate)] += burst[int(0.015 * rate):int(0.03 * rate)]           # the key goes down
    k = np.arange(tail) / rate
    x[end:] = burst[end:] * np.exp(-k / 0.05) * 0.9 * (k < 0.12)  # and comes up: the squelch
    return x


def loudness(x, rate):
    """ITU-R BS.1770's: weighted as the ear hears, over blocks of 0.4 s, those 10 below the rest left out. LUFS."""
    hz = np.maximum(np.fft.rfftfreq(len(x), 1 / rate), 1)
    shelf = 1 + (10 ** (4 / 20) - 1) / (1 + (1500 / hz) ** 4)       # its two filters, by their gain
    y = np.fft.irfft(np.fft.rfft(x) * shelf / np.sqrt(1 + (38 / hz) ** 4), len(x))
    n = min(int(0.4 * rate), len(y))
    p = np.array([np.mean(y[i:i + n] ** 2) for i in range(0, len(y) - n + 1, n // 4)])
    p = p[p > 1e-7]
    return -0.691 + 10 * np.log10(np.mean(p[p > 0.1 * p.mean()]))


def write(path, x, rng):
    x = resample(band(x, 60, 4800, 24000), 24000, RATE)
    raw = x
    gain = 0.0
    for _ in range(6):                                            # the limiter takes a little of what is asked
        x = 0.97 * np.tanh(raw * 10 ** (gain / 20) / 0.97)
        gain += LEVEL - loudness(x, RATE)
    pcm = np.clip(np.round(128 + 127 * x + rng.random(len(x)) - rng.random(len(x))), 0, 255).astype(np.uint8)
    for folder in OUT:
        folder.mkdir(parents=True, exist_ok=True)
        with wave.open(str(folder / path), "wb") as w:
            w.setparams((1, 1, RATE, 0, "NONE", ""))
            w.writeframes(pcm.tobytes())
    return len(x) / RATE


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--helper", required=True)
    ap.add_argument("--work", default=str(ROOT / "build/radio"))
    ap.add_argument("--only", default="")
    a = ap.parse_args()
    work = Path(a.work)
    work.mkdir(parents=True, exist_ok=True)
    longest = {}
    for voice, (kind, number, pace) in VOICES.items():
        for name, text in LINES.items():
            each = [(f"_{w[0].lower()}", OTHERWISE.get((voice, name, w), text).format(w)) for w in LETTERS] if "{}" in text else [("", text)]
            for tail, line in each:
                file = f"{voice}_{name}{tail}.wav"
                if a.only and a.only not in file:
                    continue
                raw = work / f"{kind}{number}_{zlib.crc32(line.encode()):08x}.wav"  # spoken once, filtered as often as one likes
                if not raw.exists():
                    subprocess.run([a.helper, "--say", kind, str(number), str(raw), line, "--no-stream"], check=True, stdout=subprocess.DEVNULL)
                with wave.open(str(raw)) as w:
                    x = np.frombuffer(w.readframes(w.getnframes()), np.int16) / 32768.0
                    assert w.getframerate() == 24000 and w.getnchannels() == 1
                rng = np.random.default_rng(zlib.crc32(file.encode()))
                secs = write(file, radio(resample(x, 24000 * pace, 24000), 24000, rng), rng)
                longest[name] = max(longest.get(name, 0), secs)
    print(" ".join(f"{k} {v:.1f}" for k, v in longest.items()))


if __name__ == "__main__":
    main()

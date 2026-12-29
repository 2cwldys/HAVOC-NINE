"""Physical handling sounds for a gun: struck bodies (the Sound Design Toolkit's impact model, pysdt), scrapes, a hand's slap,
CC0 recordings laid in, and one way to finish and write a file.

ORIGIN AND LICENCE: modal, inertial and impacts are ported from FreeMSC's assets/src/sound/sdt/kit.py (the same author's game,
GPL-3.0; pysdt is GPL-3.0 too). GPL-3.0-or-later (tools/LICENSE-GPLV3.txt). Every random choice comes from a seeded numpy generator.
"""
import subprocess
import wave

import numpy as np
from pysdt import common, interactors, resonators

SR = 44100
common.set_samplerate(SR)


def modal(modes, weight=0.05):
    """A body that rings: modes [(Hz, decay s, gain)]."""
    r = resonators.Resonator(max(1, len(modes)), 1)
    for k, (f, d, g) in enumerate(modes):
        r.set_frequency(k, f)
        r.set_decay(k, d)
        r.set_weight(k, weight)
        r.set_gain(0, k, g)
    r.active_modes = len(modes)
    r.fragment_size = 1.0
    r.update()
    return r


def struck(n, modes, strikes, mass=0.02, stiffness=1e7, shape=1.6, dissipation=1.0, weight=0.05):
    """`modes` struck by a hammer of `mass` kg at each (second, velocity m/s): what the surface radiates (the pickup's velocity
    differentiated), its loudest sample 1. A stiffer contact is brighter."""
    body, ham = modal(modes, weight), modal([(0.0, 0.0, 1.0)], mass)
    hit = interactors.Impact()
    hit.stiffness, hit.shape, hit.dissipation = stiffness, shape, dissipation
    hit.first_resonator, hit.second_resonator = ham, body
    hit.first_point = hit.second_point = 0
    at = {int(t * SR): v for t, v in strikes}
    out = np.zeros(n)
    for i in range(n):
        if i in at:
            ham.set_position(0, at[i] * 1e-4)
            ham.set_velocity(0, -at[i])
        hit.dsp(0, 0, 0, 0, 0, 0)
        out[i] = body.get_velocity(0)
    d = np.diff(out, prepend=0.0)
    return d / max(1e-12, np.abs(d).max())


def body(rng, lo, hi, count, decay, centre, width=1.1):
    """The modes of a rigid thing of no simple shape (a bolt in its receiver, a full magazine): `count` of them spread by chance from
    lo to hi Hz, loudest about `centre` (`width` octaves), the high ones dying sooner. No one of them stands out as a note."""
    f = np.exp(np.linspace(np.log(lo), np.log(hi), count) + rng.normal(size=count) * 0.35 * np.log(hi / lo) / count)
    return [(float(x), float(decay * (lo / x) ** 0.45 * rng.uniform(0.7, 1.3)), float(np.exp(-0.5 * (np.log2(x / centre) / width) ** 2) * rng.uniform(0.6, 1.0))) for x in f]


def tick(n, rng, hits, tau=0.0016, lo=2500, hi=14000):
    """The edge of a hard contact: a noise burst of a millisecond or two at each (second, gain)."""
    t = np.arange(n) / SR
    x = sum(g * np.where(t < at, 0, np.exp(-np.maximum(t - at, 0) / tau)) for at, g in hits) * rng.normal(size=n)
    x = band(x, lo, hi)
    return x / max(1e-12, np.abs(x).max())


def band(x, lo, hi):
    """The part of x between lo and hi Hz, its edges a third of an octave wide (no ringing)."""
    X, f = np.fft.rfft(x), np.fft.rfftfreq(len(x), 1 / SR)
    lf = np.log2(np.maximum(f, 1))
    g = np.clip((lf - np.log2(lo)) * 3 + 0.5, 0, 1) * np.clip((np.log2(hi) - lf) * 3 + 0.5, 0, 1)
    return np.fft.irfft(X * g, len(x))


def scrape(n, rng, t0, t1, lo, hi, grain=900, peak=0.6):
    """One part sliding in another from t0 to t1 s: grains falling as fast as it moves (a hump, its top at `peak` of the way), their
    noise held to lo..hi Hz. Loudest sample 1."""
    t = np.arange(n) / SR
    u = np.clip((t - t0) / (t1 - t0), 0, 1)
    speed = np.where((t > t0) & (t < t1), np.interp(u, [0, 0.12, peak, 1], [0, 0.55, 1, 0]), 0)
    grains = (rng.random(n) < grain * speed / SR) * rng.uniform(0.3, 1, n) * rng.choice([-1, 1], n)
    tail = np.exp(-np.arange(200) / 35)
    x = band(np.convolve(grains, tail)[:n] + rng.normal(size=n) * 0.05 * speed, lo, hi)
    return x / max(1e-12, np.abs(x).max())


def slap(n, rng, at, tau=0.012, lo=250, hi=2600, body=150):
    """An open palm on a hard thing: a short burst and the hand's own weight."""
    t = np.arange(n) / SR - at
    e = np.where(t < 0, 0, np.exp(-t / tau) * (1 - np.exp(-np.maximum(t, 0) / 0.0004)))
    x = band(rng.normal(size=n) * e, lo, hi)
    x /= np.abs(x).max()
    return x + 0.8 * np.sin(2 * np.pi * body * np.maximum(t, 0)) * np.where(t < 0, 0, np.exp(-np.maximum(t, 0) / 0.02))


def recording(path, n, at=0.0, gain=1.0, start=0.0, length=None, fade=0.03, speed=1.0):
    """A recording laid in at `at` s: its loudest sample `gain`; `speed` plays it faster and higher."""
    raw = subprocess.run(["ffmpeg", "-v", "error", "-i", str(path), "-ac", "1", "-ar", str(int(SR / speed)), "-f", "f32le", "-"], capture_output=True, check=True).stdout
    x = np.frombuffer(raw, np.float32).astype(float)[int(start * SR):]
    if length:
        x = x[: int(length * SR)]
    k = min(len(x), int(fade * SR))
    x = x.copy()
    x[-k:] *= np.linspace(1, 0, k)
    x *= gain / np.abs(x).max()
    out = np.zeros(n)
    i = int(at * SR)
    x = x[: n - i]
    out[i: i + len(x)] = x
    return out


def write(path, x, peak_db, drive=1.0, rate=44100, air=0.0, near=0.0, seed=1):
    """`air`: this much more of what is over 1800 Hz (brightness). `near`: this much of the first 60 ms of a room round the gun, noise
    that breaks up a struck body's notes. Softly held together (tanh, `drive`), faded at the end, its loudest sample at peak_db, 16 bit mono."""
    x = x / np.abs(x).max()
    if near:
        r = np.random.default_rng(seed)
        m = int(0.06 * SR)
        room = band(r.normal(size=m) * np.exp(-np.arange(m) / (0.014 * SR)), 500, 9000)
        x = x + near * np.convolve(x, room / np.sqrt(np.sum(room ** 2)))[: len(x)]
    if air:
        x = x + air * band(x, 1800, 13000)
    x = np.tanh(drive * x / np.abs(x).max()) / np.tanh(drive)
    k = int(0.02 * SR)
    x[-k:] *= np.linspace(1, 0, k) ** 2
    x[:24] *= np.linspace(0, 1, 24)
    x *= 10 ** (peak_db / 20) / np.abs(x).max()
    pcm = np.round(x * 32767).astype("<i2")
    with wave.open(str(path), "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(rate)
        w.writeframes(pcm.tobytes())
    print(f"{path}: {len(pcm) / rate:.2f} s, peak {peak_db} dB")

"""What a player hears in Strategy's typical scenes, worked out as the engine's mixer does it (docs/STRATEGY.txt 10.2h).

  python tools/strategy/mix_scenes.py [--volume 0.5] [--out folder] [--sounds folder ...] [--off]

Each sound is a file with a volume, an attenuation, a place and a pitch, and goes through what Xash3D does with it: volume x (1 - distance x
attenuation / 1000) x (1 +- the side it is on), no attenuation for the player's own, the nearest sample at another pitch, all added up, times
the `volume` setting, cut off at full scale. A sound on a channel of its owner ends the one before it. Then the mix of cl_h9_st_mix
(reTS/cl_dll/h9_stmix_calc.h, the same numbers: read from it) unless --off. Prints each layer's loudness (LUFS, BS.1770 with its gates, over the
scene) and peak, the samples cut off, and how far the radio and the footsteps stand over the rest in the bands of speech and of a step;
--out writes the mix of each scene as a wave file. Needs numpy. GPLv3."""
import argparse
import os
import re
import sys
import wave

import numpy as np

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")
OUT = 44100
FRAME = OUT // 72  # a frame of the game: gains change by it
FOLDERS = [os.path.join(ROOT, "H9XASH", "ts", "sound"), os.path.join(ROOT, "H9XASH", "valve", "sound")]
_cache = {}


def load(name):
    if name not in _cache:
        path = next((os.path.join(f, name) for f in FOLDERS if os.path.exists(os.path.join(f, name))), None)
        if path is None:
            sys.exit(f"no {name}: give the game's sound folders with --sounds")
        with wave.open(path) as w:
            raw, width, ch, rate = w.readframes(w.getnframes()), w.getsampwidth(), w.getnchannels(), w.getframerate()
        x = (np.frombuffer(raw, np.uint8) - 128.0) / 128 if width == 1 else np.frombuffer(raw, "<i2") / 32768.0
        _cache[name] = (x.reshape(-1, ch).mean(1), rate)
    return _cache[name]


class Sound:
    """layer: whose it is in the table; own: comes from the player (no distance). at: (distance, degrees to the right). dur: a loop's."""

    def __init__(self, t, layer, name, vol=1.0, attn=0.8, at=(0, 0), pitch=100, key=None, own=False, dur=None):
        self.t, self.layer, self.name, self.key = t, layer, name, key
        x, rate = load(name)
        step = rate * pitch / 100 / OUT
        n = int(dur * OUT) if dur else int(len(x) / step)
        self.i = (np.arange(n) * step).astype(int) % len(x)
        self.x = x
        self.start = int(t * OUT)
        d, a = at
        self.dist, self.own, self.attn = d, own, attn
        gain = 1.0 if own else max(0.0, 1 - d * attn / 1000)
        pan = 0.0 if own or attn <= 0 else np.sin(np.radians(a))
        self.left, self.right = (min(1.0, round(255 * vol * gain * (1 + s * pan)) / 255) for s in (-1, 1))


def signal(s, cut):
    n = len(s.i) if cut is None else min(len(s.i), max(0, cut - s.start))
    return s.x[s.i[:n]]


def kweight(x):
    n = len(x) + OUT
    f = np.maximum(np.fft.rfftfreq(n, 1 / OUT), 1e-3)
    high = (f ** 2 / np.sqrt((f ** 2 - 38.13 ** 2) ** 2 + (f * 38.13 / 0.5003) ** 2)) ** 2
    shelf = 1 + (10 ** 0.4 - 1) / (1 + (1680 / f) ** 4)
    return np.fft.irfft(np.fft.rfft(x, n) * np.sqrt(high * shelf), n)[:len(x)]


def lufs(st):
    """Integrated loudness of a stereo signal, gated at -70 and 10 under."""
    p = sum(kweight(c) ** 2 for c in st)
    c = np.concatenate(([0], np.cumsum(p)))
    b, h = int(0.4 * OUT), int(0.1 * OUT)
    e = np.array([(c[i + b] - c[i]) / b for i in range(0, len(p) - b + 1, h)])
    e = e[e > 10 ** ((-70 + 0.691) / 10)]
    if not len(e):
        return -99.0
    e = e[e > e.mean() * 0.1]
    return -0.691 + 10 * np.log10(e.mean())


def spectrum(x, edges, n=2048):
    """Power by band and by moment (n samples each)."""
    k = len(x) // n
    s = np.abs(np.fft.rfft(x[:k * n].reshape(k, n) * np.hanning(n), axis=1)) ** 2
    f = np.fft.rfftfreq(n, 1 / OUT)
    return np.stack([s[:, (f >= a) & (f < b)].sum(1) for a, b in zip(edges[:-1], edges[1:])], 1)


# the bands of speech and what each adds to being understood (ANSI S3.5's octaves, average speech)
SPEECH = [180, 355, 710, 1400, 2800, 5600, 11200], np.array([0.0617, 0.1671, 0.2373, 0.2648, 0.2142, 0.0549])
STEP = [180, 355, 710, 1400, 2800, 5600], np.ones(5) / 5


def clarity(want, rest, bands):
    """0 to 1: how much of a sound is heard over the rest (speech intelligibility index's way: +15 dB all of a band, -15 dB none of it)."""
    edges, weight = bands
    a, b = (sum(spectrum(c, edges) for c in s) for s in (want, rest))
    loud = a.sum(1) > a.sum(1).max() * 10 ** -2.5  # only while it sounds
    # the room's masking: a loud band covers the one above it (15 dB less)
    b = b + np.concatenate((np.zeros((len(b), 1)), b[:, :-1] * 0.03), 1) + 1e-9
    snr = 10 * np.log10(np.maximum(a, 1e-12) / b)
    return float((np.clip((snr + 15) / 30, 0, 1) @ weight)[loud].mean())


# --------------------------------------------------------------------------------------------------------- the scenes
def rnd(seed):
    return np.random.default_rng(seed)


def guns(r, out, layer, who, name, gap, at, t0, t1, burst=6, pause=0.7, own=False, vol=1.0):
    """Bursts of a hand gun, and its far layer (h9_farfire_calc.h)."""
    t = t0 + (0 if own else r.random() * 0.5)
    while t < t1:
        for _ in range(burst):
            if t >= t1:
                break
            out.append(Sound(t, layer, name, vol, 0.8, at, 400, (who, 1), own))
            if not own:
                far(r, out, t, who, "heavy" if gap > 0.5 else "rifle", 1250, at)
            t += gap
        t += pause * (0.7 + 0.6 * r.random())


FAR = {"rifle": (6000, 0.50), "heavy": (8000, 0.55), "cannon": (12000, 0.75), "blast": (14000, 0.80)}
_turn = {}


def far(r, out, t, who, cls, near, at, loud=1.0):
    reach, peak = FAR[cls]
    d = at[0]
    if d >= reach:
        return
    u = np.clip((d - near * 0.4) / (near * 0.6), 0, 1)
    v = peak * u * u * (3 - 2 * u) * (1 - d / reach) ** 1.5 * loud
    if v < 0.012:
        return
    _turn[who] = 1 - _turn.get(who, 0)
    out.append(Sound(t + d / 13500, "far fire", f"h9/far/{cls}.wav", v, 0.004, at, int(100 - 14 * d / reach + r.integers(-4, 5)), (who, 610 + _turn[who])))


def steps(out, layer, at, t0, t1, own=False, vol=0.55):
    for i, t in enumerate(np.arange(t0, t1, 0.3)):
        out.append(Sound(t, layer, f"player/pl_dirt{1 + i % 4}.wav", vol, 0.8, at, 100, (layer, 4), own))


def blast(r, out, t, at, loud=1.0):
    out.append(Sound(t, "explosions", f"explo/explode{r.integers(1, 5)}.wav", 0.96, 0.35, at, 400))
    far(r, out, t, "blast%f" % t, "blast", 2857, at, loud)


def impacts(r, out, t0, t1, a_second):
    for t in np.sort(r.uniform(t0, t1, int((t1 - t0) * a_second))):
        d, a = r.uniform(60, 500), r.uniform(-180, 180)
        if r.random() < 0.6:
            out.append(Sound(t, "impacts", f"h9/imp/earth{r.integers(1, 5)}.wav", 0.6, 0.8, (d, a), int(r.integers(94, 107))))
        else:
            out.append(Sound(t, "impacts", f"h9/imp/metal{r.integers(1, 5)}.wav", 0.8, 0.8, (d, a), int(r.integers(94, 107))))
        if r.random() < 0.3:
            out.append(Sound(t, "impacts", f"h9/imp/snap{r.integers(1, 4)}.wav", 0.45, 0.8, (120, a), int(r.integers(94, 109))))


def ambience(out, dur, sand=0.55):
    out.append(Sound(0, "ambience", "h9/weather/wind.wav", 0.8 * 0.55 * 0.8, 0, dur=dur))
    out.append(Sound(0, "ambience", "h9/weather/sand.wav", 0.8 * 0.6 * sand, 0, dur=dur))


def radio(out, *lines):
    for t, name in lines:
        out.append(Sound(t, "radio", f"h9/strategy/radio/{name}.wav", 0.8, 0, key=("radio", 612), own=True))


def base():
    out, r = [], rnd(1)
    ambience(out, 12)
    steps(out, "own steps", (0, 0), 1, 5, True)
    steps(out, "others' steps", (400, 60), 6, 11)
    out.append(Sound(2.5, "notices", "h9/strategy/note_info.wav", 0.45, 0, own=True))
    guns(r, out, "others' guns", "d1", "h9/ripsaw/fire.wav", 0.1, (5200, -30), 0, 12)
    return out, 12


def fight(seed=2, dur=14):
    out, r = [], rnd(seed)
    ambience(out, dur)
    guns(r, out, "own gun", "me", "h9/halcyon/fire.wav", 0.085, (0, 0), 1, dur - 2, 7, 1.2, True)
    for i, (name, gap, at) in enumerate([("ripsaw", 0.1, (600, -12)), ("ripsaw", 0.1, (640, 8)), ("mauler", 0.09, (700, 20)), ("jackal", 0.07, (560, -25)),
                                         ("halcyon", 0.085, (180, 100)), ("kestrel", 0.066, (240, -120)), ("monsoon", 0.08, (330, 150))]):
        guns(r, out, "others' guns", f"g{i}", f"h9/{name}/fire.wav", gap, at, 0.3, dur - 1, int(r.integers(4, 9)), 1.3)
    impacts(r, out, 0.5, dur - 1, 9)
    blast(r, out, 4.0, (520, 35))
    for i, t in enumerate((7.4, 7.75, 7.95)):  # one that lands beside him
        out.append(Sound(t, "a frag landing", f"h9/frag/bounce{i + 1}.wav", 0.25, 0.8, (220, 40)))
    blast(r, out, 9.3, (900, -60))
    steps(out, "others' steps", (300, 150), 1, dur - 1)
    steps(out, "own steps", (0, 0), 6, 8, True)
    return out, dur


def tank():
    out, r = [], rnd(3)
    dur = 12
    ambience(out, dur)
    at = (150, 70)
    out.append(Sound(0, "engines", "h9/vehicles/tank_idle.wav", 0.8, 0.8, at, 100, dur=5))
    out.append(Sound(5, "engines", "h9/vehicles/tank_rev.wav", 0.8, 0.8, at, 110, dur=dur - 5))
    out.append(Sound(5.3, "engines", "h9/vehicles/tank_tracks.wav", 0.6, 0.8, at, 100, dur=dur - 5.3))
    out.append(Sound(1, "engines", "h9/vehicles/turret_traverse.wav", 0.5, 2, at, 100, dur=1.5))
    for t in (2.5, 6.5, 10.0):
        out.append(Sound(t, "vehicles' guns", "h9/vehicles/cannon_fire.wav", 1, 0.28, at, 98, ("tank", 1)))
        out.append(Sound(t + 1.2, "vehicles' guns", "h9/vehicles/cannon_reload.wav", 0.8, 0.8, at, 100, ("tank", 3)))
        out.append(Sound(t + 0.5, "explosions", "h9/vehicles/shell_impact.wav", 1, 0.4, (1500, 40), 100))
        far(r, out, t + 0.5, "sh%f" % t, "blast", 2500, (1500, 40), 0.6)
    for t in np.arange(7.5, 9.2, 0.1):
        out.append(Sound(t, "vehicles' guns", "h9/vehicles/mg_vehicle.wav", 0.85, 0.8, at, 100, ("tank", 1)))
    steps(out, "others' steps", (250, -90), 0.5, 11)
    steps(out, "own steps", (0, 0), 3.5, 5, True)
    return out, dur


def distant():
    out, r = [], rnd(4)
    dur = 14
    ambience(out, dur)
    for i in range(8):
        name, gap = [("halcyon", 0.085), ("ripsaw", 0.1), ("mauler", 0.09), ("monsoon", 0.08)][i % 4]
        guns(r, out, "others' guns", f"g{i}", f"h9/{name}/fire.wav", gap, (3000 + r.uniform(-400, 400), r.uniform(-50, 50)), 0, dur - 1, int(r.integers(4, 10)), 1.4)
    for t in (3.2, 7.7, 11.4):
        blast(r, out, t, (3000, r.uniform(-40, 40)))
    for t in (1.5, 6.1, 10.2):
        out.append(Sound(t, "vehicles' guns", "h9/vehicles/cannon_fire.wav", 1, 0.28, (3100, 12), 98))
        far(r, out, t, "tk", "cannon", 3570, (3100, 12))
    steps(out, "others' steps", (400, -80), 5, 12)
    return out, dur


def talk():
    out, dur = fight(5, 16)
    radio(out, (2, "1_lost_c"), (5.5, "1_armour1"), (9.5, "2_taken_g"), (12.5, "2_base1"))
    return out, dur


def eight():
    """Eight guns within 300 units, and his own, all at once: the worst there is."""
    out, r = [], rnd(6)
    dur = 6
    guns(r, out, "own gun", "me", "h9/halcyon/fire.wav", 0.085, (0, 0), 0.5, 5.5, 60, 0, True)
    for i in range(8):
        name, gap = [("ripsaw", 0.1), ("mauler", 0.09), ("monsoon", 0.08), ("halcyon", 0.085)][i % 4]
        guns(r, out, "others' guns", f"g{i}", f"h9/{name}/fire.wav", gap, (120 + 25 * i, 45 * i), 0, 5.5, 60, 0)
    blast(r, out, 3, (300, 0))
    return out, dur


SCENES = [("1 alone at the base", base), ("2 firefight at 600", fight), ("3 beside a tank", tank), ("4 a battle 3000 away", distant), ("5 the radio in a firefight", talk),
          ("6 eight guns within 300", eight)]


# --------------------------------------------------------------------------------------------------------- the mixer
LAYER = {"own gun": "OWN_GUN", "others' guns": "GUN", "vehicles' guns": "GUN", "explosions": "BLAST", "far fire": "FAR_FIRE", "engines": "ENGINE", "impacts": "IMPACT",
         "others' steps": "STEP", "own steps": "OWN_STEP", "radio": "RADIO", "notices": "NOTICE", "ambience": "AMBIENCE", "a frag landing": "FRAG"}


def numbers():
    """The mix's constants and its table, from the client's header."""
    text = open(os.path.join(ROOT, "reTS", "cl_dll", "h9_stmix_calc.h"), encoding="ascii").read()
    k = {m[1]: float(m[2]) for m in re.finditer(r"const float (\w+) = (-?[\d.]+)f?;", text)}
    k["rows"] = {m[2]: [float(v.strip(" f")) for v in m[1].split(",")] for m in re.finditer(r"^\s*\{([-\d.f, ]+)\},\s*// (\w+)", text, re.M)}
    return k


def render(sounds, dur):
    """Each sound's own part, cut where the next on its channel begins."""
    n = int(dur * OUT)
    last, parts = {}, []
    for s in sorted(sounds, key=lambda s: s.start, reverse=True):
        cut = last.get(s.key) if s.key else None
        if s.key:
            last[s.key] = s.start
        if s.left * 255 < 8 and s.right * 255 < 8 or s.start >= n:
            continue
        x = signal(s, cut)[:n - s.start]
        parts.append((s, x))
    return parts[::-1], n


def gains(parts, n, k):
    """The mix's gain of each part by frame, as h9_stmix.cpp works it out; and its volume with the gain, which can not be over 1."""
    frames, dt, g = n // FRAME + 2, FRAME / OUT, []
    power, speaks = np.zeros(frames), np.zeros(frames)
    for s, x in parts:
        trim, loud, fades, _, _ = k["rows"][LAYER[s.layer]]
        a, b = s.start // FRAME, min(frames, (s.start + len(x)) // FRAME + 1)
        age = np.arange(b - a) * dt
        v = min(1, max(s.left, s.right) * trim) * loud
        power[a:b] += v * v * (np.exp(-2 * age / fades) if fades > 0 else 1)
        if s.layer == "radio":
            speaks[a:b] = 1
    level, duck, was, d = np.zeros(frames), np.zeros(frames), 0.0, 0.0
    follow = lambda now, to, up, down: to + (now - to) * np.exp(-dt / (up if to > now else down))
    for f in range(frames):  # a sound begins with the gains of the frame before it
        level[f], duck[f] = was, d
        was, d = follow(was, np.sqrt(power[f]), k["RISE"], k["FALL"]), follow(d, speaks[f], k["DUCK_IN"], k["DUCK_OUT"])
    for s, x in parts:
        trim, _, _, share, under = k["rows"][LAYER[s.layer]]
        cut = np.minimum(1, k["BUDGET"] / np.maximum(level, 1e-9)) ** share
        g.append(trim * cut * (1 + (under - 1) * duck))
    return g


def scene(make, k, volume):
    _turn.clear()
    sounds, dur = make()
    parts, n = render(sounds, dur)
    g = gains(parts, n, k) if k else None
    layers = {}
    for i, (s, x) in enumerate(parts):
        st = layers.setdefault(s.layer, np.zeros((2, n)))
        for side, v in enumerate((s.left, s.right)):
            h = v if g is None else np.repeat(np.minimum(1, g[i][s.start // FRAME:] * v), FRAME)[s.start % FRAME:][:len(x)]
            st[side, s.start:s.start + len(x)] += x * h
    return layers, n


def db(v):
    return 20 * np.log10(max(v, 1e-6))


def write(path, st):
    x = (np.clip(st, -1, 1) * 32767).astype("<i2").T.tobytes()
    with wave.open(path, "wb") as w:
        w.setnchannels(2), w.setsampwidth(2), w.setframerate(OUT), w.writeframes(x)


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--volume", type=float, default=0.5)
    p.add_argument("--out")
    p.add_argument("--name", default="mix")
    p.add_argument("--sounds", nargs="*", default=[])
    p.add_argument("--off", action="store_true")
    a = p.parse_args()
    FOLDERS.extend(a.sounds)
    k = None if a.off else numbers()
    for title, make in SCENES:
        layers, n = scene(make, k, a.volume)
        full = sum(layers.values())
        print(f"\n{title}: all {lufs(full * a.volume):.1f} LUFS, peak {db(np.abs(full).max() * a.volume):+.1f} dBFS, cut off "
              f"{100 * (np.abs(full * a.volume) > 1).any(0).mean():.2f}% of the time (at volume 1: {100 * (np.abs(full) > 1).any(0).mean():.2f}%)")
        for name, st in sorted(layers.items(), key=lambda v: -lufs(v[1])):
            more = ""
            if name in ("radio", "others' steps", "a frag landing"):
                more = f"   heard over the rest: {clarity(st, full - st, SPEECH if name == 'radio' else STEP):.2f}"
            print(f"  {name:16s} {lufs(st * a.volume):6.1f} LUFS  peak {db(np.abs(st).max() * a.volume):+6.1f}{more}")
        if a.out:
            write(os.path.join(a.out, f"{title.replace(' ', '_')}_{a.name}.wav"), full * a.volume)


if __name__ == "__main__":
    main()

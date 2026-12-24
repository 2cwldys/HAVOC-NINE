"""Out of breath: what a player hears of himself while his stamina is low (reTS cl_dll/ts_ammo.cpp), for a man, a woman and a droid. All of it is
filtered noise and hum, with the standard library alone: no voice, no recording. Each file is several breaths that differ a little, and loops.
python make-breath-sounds.py <folder>  ->  man.wav, woman.wav, droid.wav (22050 Hz, mono, 16 bit, with a loop mark)"""
import math, random, struct, sys
R = 22050


def biquad(x, kind, f0, q=0.7):
    """an RBJ low, high or band pass over x"""
    w = 2 * math.pi * f0 / R; c, s = math.cos(w), math.sin(w); al = s / (2 * q)
    b0, b1, b2 = {"lp": ((1 - c) / 2, 1 - c, (1 - c) / 2), "hp": ((1 + c) / 2, -(1 + c), (1 + c) / 2), "bp": (al, 0, -al)}[kind]
    a0, a1, a2 = 1 + al, -2 * c, 1 - al
    b0, b1, b2, a1, a2 = b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0
    y = [0.0] * len(x); x1 = x2 = y1 = y2 = 0.0
    for i, v in enumerate(x):
        o = b0 * v + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2
        x2, x1, y2, y1 = x1, v, y1, o
        y[i] = o
    return y


def air(g, seconds, formants, top):
    """air through a throat: noise with the throat's few broad humps"""
    n = [g.gauss(0, 1) for _ in range(int(seconds * R))]
    out = [0.0] * len(n)
    for f, q, amp in formants:
        for i, v in enumerate(biquad(n, "bp", f, q)):
            out[i] += v * amp
    out = biquad(biquad(biquad(out, "lp", top), "lp", top), "hp", 160)
    flutter = biquad([g.gauss(0, 1) for _ in out], "lp", 9)  # no breath is quite even
    k = .22 / (max(map(abs, flutter)) or 1)
    return [v * (1 + k * f) for v, f in zip(out, flutter)]


def swell(x, rise, fall, amp):
    """in over `rise` of its length, out over `fall`, with no edge at either end; to one loudness"""
    n = len(x); peak = 0.0
    for i in range(n):
        t = i / n
        a = math.sin(math.pi / 2 * min(t / rise, 1)) ** 2 * math.sin(math.pi / 2 * min((1 - t) / fall, 1)) ** 2
        x[i] *= a; peak += x[i] * x[i]
    k = amp / math.sqrt(peak / n)
    return [v * k for v in x]


def add(out, at, x):
    for i, v in enumerate(x):
        out[(at + i) % len(out)] += v  # round the end, so the loop has no seam


def person(seed, size, every, inhale, exhale):
    """size: how much higher the throat's humps are than a man's"""
    g = random.Random(seed); breaths = 5; out = [0.0] * int(every * breaths * R)
    for b in range(breaths):
        at = int((b + g.uniform(-.03, .03)) * every * R) + R // 20
        a, k = inhale * g.uniform(.92, 1.08), g.uniform(.85, 1.1)
        # in through the mouth: thinner and higher; out: open and lower
        add(out, at, swell(air(g, a, ((980 * size, 1.6, 1.0), (1850 * size, 2.0, .7), (3000 * size, 2.2, .28)), 4200 * size), .6, .3, .036 * k))
        at += int((a + every * .07) * R)
        a = exhale * g.uniform(.92, 1.1)
        add(out, at, swell(air(g, a, ((430 * size, 1.3, 1.0), (1080 * size, 1.8, .75), (2350 * size, 2.4, .22)), 3000 * size), .22, .75, .05 * k))
    return out


def droid(seed):
    """no lungs: a fan that labours and a valve that lets its hot air go"""
    g = random.Random(seed); every, turns = 2.1, 3; n = int(every * turns * R); out = [0.0] * n
    hum = [0.0] * n; whole = every * turns
    for f, amp in ((58, 1.0), (116, .55), (174, .3), (290, .13)):
        f = round(f * whole) / whole  # whole waves in the loop
        for i in range(n):
            t = i / R
            hum[i] += amp * math.sin(2 * math.pi * f * t + .8 * math.sin(2 * math.pi * t / every))
    for i in range(n):
        load = .5 - .5 * math.cos(2 * math.pi * i / R / every)
        out[i] += hum[i] * (.010 + .014 * load)
    for b in range(turns):
        at = int(b * every * R)
        add(out, at + int(.15 * R), swell(air(g, .95, ((620, 3.5, 1.0), (1240, 5, .5)), 2400), .7, .25, .022))
        add(out, at + int(1.22 * R), swell(air(g, .5, ((1700, 1.2, 1.0), (3300, 1.4, .5)), 5200), .05, .9, .030))
    return out


def save(path, x):
    d = b"".join(struct.pack("<h", int(max(-1, min(1, v)) * 32767)) for v in x)
    cue = struct.pack("<4sIIII4sIII", b"cue ", 28, 1, 1, 0, b"data", 0, 0, 0)  # the loop begins at 0
    body = b"WAVE" + struct.pack("<4sIHHIIHH", b"fmt ", 16, 1, 1, R, R * 2, 2, 16) + struct.pack("<4sI", b"data", len(d)) + d + cue
    open(path, "wb").write(b"RIFF" + struct.pack("<I", len(body)) + body)
    print(path, round(len(x) / R, 2), "s, peak", round(max(map(abs, x)), 2))


if __name__ == "__main__":
    folder = sys.argv[1] if len(sys.argv) > 1 else "."
    save(folder + "/man.wav", person(4, 1.0, 1.75, .62, .8))
    save(folder + "/woman.wav", person(7, 1.17, 1.6, .55, .72))
    save(folder + "/droid.wav", droid(3))

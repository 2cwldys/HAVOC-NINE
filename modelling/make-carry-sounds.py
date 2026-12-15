"""A heavy load's gear rattling as its carrier walks (ARP_H9Carry): buckles and tins that knock, straps that creak, the pack's bulk that thumps, made
from noise as make-trash-sounds.py makes its rummaging, with the standard library alone (biquad filters in place of numpy's FFT).
python make-carry-sounds.py <folder>  ->  rattle1.wav .. rattle3.wav (22050 Hz, mono, 16 bit)"""
import math, random, struct, sys, wave
R = 22050


def biquad(x, kind, f0, q=0.7):
    """an RBJ low or high pass over x"""
    w = 2 * math.pi * f0 / R; c, s = math.cos(w), math.sin(w); al = s / (2 * q)
    if kind == "lp":
        b0, b1, b2 = (1 - c) / 2, 1 - c, (1 - c) / 2
    else:
        b0, b1, b2 = (1 + c) / 2, -(1 + c), (1 + c) / 2
    a0, a1, a2 = 1 + al, -2 * c, 1 - al
    b0, b1, b2, a1, a2 = b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0
    y = [0.0] * len(x); x1 = x2 = y1 = y2 = 0.0
    for i, v in enumerate(x):
        o = b0 * v + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2
        x2, x1, y2, y1 = x1, v, y1, o
        y[i] = o
    return y


def band(x, lo, hi):
    return biquad(biquad(biquad(biquad(x, "hp", lo), "hp", lo), "lp", hi), "lp", hi)


def knock(g, f0, decay, amp):
    """a small metal thing that hits another: a few inharmonic partials that ring and die"""
    m = int(.22 * R); ph = [g.uniform(0, 6) for _ in range(4)]
    x = [amp * sum(math.sin(2 * math.pi * f0 * k * t / R + ph[i]) * math.exp(-t / R * decay * (1 + .35 * i)) / (i + 1)
                   for i, k in enumerate((1, 2.32, 3.87, 5.4))) for t in range(m)]
    for i in range(12):
        x[i] *= i / 12
    return x


def add(out, at, x):
    for i, v in enumerate(x[:max(0, len(out) - at)]):
        out[at + i] += v


def make(seed, secs):
    g = random.Random(seed); n = int(R * secs); out = [0.0] * n
    # the step that shakes it: the bulk of the pack thumps once, low
    m = int(.18 * R)
    thump = band([g.gauss(0, 1) for _ in range(m)], 60, 220)
    add(out, int(.02 * R), [v * math.exp(-i / R * 26) * 2.2 for i, v in enumerate(thump)])
    # buckles, a tin and a karabiner knock against each other, close together after the thump
    for _ in range(g.randint(5, 8)):
        add(out, int(g.uniform(.03, secs * .62) * R), knock(g, g.uniform(900, 2600), g.uniform(28, 60), g.uniform(.18, .5)))
    # one duller knock: something heavier inside
    add(out, int(g.uniform(.05, .2) * R), knock(g, g.uniform(260, 420), 22, .55))
    # straps creak and canvas rubs over the whole of it
    rub = band([g.gauss(0, 1) for _ in range(n)], 800, 3800)
    env = biquad(biquad([abs(g.gauss(0, 1)) for _ in range(n)], "lp", 9), "lp", 9)
    add(out, 0, [r * abs(e) * 9 * math.exp(-i / R * 4) * .35 for i, (r, e) in enumerate(zip(rub, env))])
    e = int(.01 * R)
    for i in range(e):
        out[i] *= i / e
    for i in range(e * 4):
        out[n - 1 - i] *= i / (e * 4)
    peak = max(abs(v) for v in out) or 1
    return [v / peak * .8 for v in out]


for i, (s, d) in enumerate(((7, .55), (19, .5), (31, .6)), 1):
    w = wave.open(f"{sys.argv[1]}/rattle{i}.wav", "wb"); w.setnchannels(1); w.setsampwidth(2); w.setframerate(R)
    w.writeframes(b"".join(struct.pack("<h", int(v * 32767)) for v in make(s, d))); w.close()

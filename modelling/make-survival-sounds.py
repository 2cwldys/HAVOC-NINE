"""Hunger, thirst and drinking (ARP_HungerMod, ARP_H9Fountains): stomach1-3 a growl of the belly, mouth1-3 a dry mouth that smacks and swallows,
drink1-2 gulps from a running jet. Made from noise and sine waves, without a voice.   python make-survival-sounds.py <folder>"""
import os, sys, wave
import numpy as np
R = 22050
def band(x, lo, hi):
    f = np.fft.rfft(x); k = np.fft.rfftfreq(len(x), 1 / R)
    f *= np.exp(-np.maximum(0, (lo - k) / (lo * .4)) ** 2) * np.exp(-np.maximum(0, (k - hi) / (hi * .35)) ** 2)
    return np.fft.irfft(f, len(x))
def swell(n, up=.3):
    a = max(1, int(n * up)); return np.concatenate([np.sin(np.linspace(0, np.pi / 2, a)) ** 2, np.cos(np.linspace(0, np.pi / 2, n - a)) ** 1.5])
def put(out, x, at):
    a = int(at * R); m = min(len(x), len(out) - a)
    if m > 0: out[a:a + m] += x[:m]
def slow(g, n, rate):
    """a smooth random line from -1 to 1 that turns `rate` times a second"""
    k = max(4, int(n / R * rate) + 3); return np.interp(np.linspace(0, k - 1, n), np.arange(k), g.uniform(-1, 1, k))
def bubble(g, f0, f1, d):
    n = int(d * R); t = np.linspace(0, 1, n); f = f0 + (f1 - f0) * t ** 1.5
    return np.sin(2 * np.pi * np.cumsum(f) / R) * np.sin(np.pi * t) ** .7 * np.exp(-2.2 * t)
def stomach(g, secs):
    n = int(secs * R); out = np.zeros(n); at = .05
    while at < secs - .5:
        d = min(g.uniform(.45, 1.1), secs - at - .05); m = int(d * R)
        # the growl: a low tone whose pitch wanders, broken up by a flutter
        f = g.uniform(62, 95) * (1 + .28 * slow(g, m, 5)); ph = 2 * np.pi * np.cumsum(f) / R
        tone = sum(np.sin(ph * k + g.uniform(0, 6)) / k ** .8 for k in range(1, 8))
        flutter = .35 + .65 * np.clip(np.sin(2 * np.pi * np.cumsum(g.uniform(13, 21) * (1 + .4 * slow(g, m, 6))) / R), 0, 1)
        put(out, band(tone, 150, 650) * flutter * swell(m, g.uniform(.2, .5)) * g.uniform(.6, 1), at)
        # what moves in it
        for _ in range(g.integers(3, 8)):
            lo = g.uniform(130, 300); put(out, bubble(g, lo, lo * g.uniform(1.2, 2.1), g.uniform(.04, .11)) * g.uniform(.3, .9), at + g.uniform(0, d))
        at += d * g.uniform(.8, 1.25)
    return out + band(g.normal(0, 1, n), 60, 200) * .12 * swell(n, .4)
def smack(g):
    """lips or the tongue that come unstuck: a click in the hollow of a mouth, with a little wet noise after it"""
    n = int(.09 * R); t = np.arange(n) / R; f = g.uniform(900, 1500)
    x = np.sin(2 * np.pi * f * t * (1 + 2.5 * t)) * np.exp(-t * 110) + .5 * np.sin(2 * np.pi * f * 2.3 * t) * np.exp(-t * 170)
    return x + band(g.normal(0, 1, n), 1800, 4800) * np.exp(-t * 70) * .5
def swallow(g, deep=1.):
    n = int(.26 * R); out = np.zeros(n)
    put(out, bubble(g, 210 * deep, 120 * deep, .12) * 1.1, 0); put(out, bubble(g, 130 * deep, 330 * deep, .09) * .9, .11)
    out += band(g.normal(0, 1, n), 250, 900) * swell(n, .35) * .35
    return out
def mouth(g, secs):
    out = np.zeros(int(secs * R)); at = .04
    for _ in range(g.integers(2, 4)):
        put(out, smack(g) * g.uniform(.5, 1), at); at += g.uniform(.17, .33)
    # the tongue over a dry palate
    m = int(.22 * R); put(out, band(g.normal(0, 1, m), 1300, 3600) * (.4 + .6 * np.abs(slow(g, m, 45))) * swell(m) * .28, at); at += .27
    put(out, swallow(g) * .8, at)
    return out
def drink(g, secs):
    n = int(secs * R); t = np.arange(n) / R; out = np.zeros(n)
    # the jet that falls into the basin
    jet = band(g.normal(0, 1, n), 900, 5200) * (.7 + .3 * slow(g, n, 14)) * .22
    for _ in range(int(secs * 34)):
        f = g.uniform(600, 2100); put(jet, bubble(g, f, f * g.uniform(1.1, 1.6), g.uniform(.012, .035)) * g.uniform(.05, .3), g.uniform(0, secs - .05))
    out += jet * np.clip(np.minimum(t / .12, (secs - t) / .3), 0, 1)
    at = .28
    while at < secs - .4:
        put(out, swallow(g, g.uniform(.9, 1.15)) * 1.1, at); at += g.uniform(.36, .46)
    return out
def write(name, x, peak):
    x = x - x.mean(); e = int(.012 * R); x[:e] *= np.linspace(0, 1, e); x[-4 * e:] *= np.linspace(1, 0, 4 * e)
    w = wave.open(os.path.join(sys.argv[1], name + ".wav"), "wb"); w.setnchannels(1); w.setsampwidth(2); w.setframerate(R)
    w.writeframes((x / np.abs(x).max() * peak * 32767).astype("<i2").tobytes()); w.close()
os.makedirs(sys.argv[1], exist_ok=True)
for i, (s, d) in enumerate(((5, 1.9), (17, 2.4), (29, 1.5)), 1): write(f"stomach{i}", stomach(np.random.default_rng(s), d), .7)
for i, s in enumerate((7, 19, 31), 1): write(f"mouth{i}", mouth(np.random.default_rng(s), 1.5), .5)
for i, (s, d) in enumerate(((3, 1.9), (13, 2.1)), 1): write(f"drink{i}", drink(np.random.default_rng(s), d), .75)

"""Spice withdrawal (ARP_H9Mining, docs\\ARP_MINING.txt 6): withdraw1-3, the gritty rage noises a player in withdrawal makes now and then, heard by
the players near him. A growl through clenched teeth, a snarl that rises and breaks, a short grunting snarl. Made here from a pulse train and noise
shaped by the formants of a throat, roughened and driven into distortion: no recording and no voice of anybody's goes into them.
   python make-withdrawal-sounds.py <folder>       (numpy)"""
import os, sys, wave
import numpy as np
R = 22050

def slow(g, n, rate):
    """a smooth random line from -1 to 1 that turns `rate` times a second"""
    k = max(4, int(n / R * rate) + 3); return np.interp(np.linspace(0, k - 1, n), np.arange(k), g.uniform(-1, 1, k))

def band(x, lo, hi):
    f = np.fft.rfft(x); k = np.fft.rfftfreq(len(x), 1 / R)
    f *= np.exp(-np.maximum(0, (lo - k) / (lo * .4)) ** 2) * np.exp(-np.maximum(0, (k - hi) / (hi * .35)) ** 2)
    return np.fft.irfft(f, len(x))

def resonate(x, freq, bw):
    """a two-pole resonator whose centre may move (freq an array): one formant of the throat"""
    y = np.zeros(len(x)); y1 = y2 = 0.0
    r = np.exp(-np.pi * bw / R); b2 = r * r; b1 = -2 * r * np.cos(2 * np.pi * freq / R); a0 = 1 - r
    for i in range(len(x)):
        v = a0 * x[i] - b1[i] * y1 - b2 * y2
        y2 = y1; y1 = v; y[i] = v
    return y

def throat(g, f0, vowel, rough):
    """the voice of the throat: a pulse train on the pitch line f0, with the jitter and the half-pitch rattle (rough, 0..1) of a growl, through the
    formants of the vowel line (F1, F2, F3 arrays)"""
    n = len(f0)
    jit = 1 + .035 * slow(g, n, 40) + .02 * g.normal(0, 1, n)
    ph = np.cumsum(f0 * jit) / R
    saw = 2 * (ph % 1) - 1
    pulse = np.sign(saw) * np.abs(saw) ** 3                # a buzzier, throatier pulse than a plain saw
    rattle = 1 + rough * .8 * np.sin(np.pi * ph + .4)       # every second pulse louder: the fry of a growl
    shimmer = 1 + .25 * rough * slow(g, n, 30)
    src = pulse * rattle * shimmer
    f1, f2, f3 = vowel
    out = resonate(src, f1, 90) * 1.0 + resonate(src, f2, 120) * .55 + resonate(src, f3, 200) * .25
    # breath and rasp through the same throat
    hiss = band(g.normal(0, 1, n), 500, 4200) * (.5 + .5 * np.abs(slow(g, n, 25)))
    out += resonate(hiss, f2, 300) * .3 * rough + hiss * .02
    return out

def env(n, attack, release, swell=0.0, g=None):
    t = np.arange(n) / R; e = np.minimum(1, t / attack) * np.clip((n / R - t) / release, 0, 1)
    if swell and g is not None: e *= 1 + swell * slow(g, n, 7)
    return e

def grit(x, drive, crush):
    """driven into distortion, then a part of it held at a lower rate: the grit"""
    y = np.tanh(x / np.abs(x).max() * drive) / np.tanh(drive)
    step = max(1, int(R / crush)); held = np.repeat(y[::step], step)[:len(y)]
    return .7 * y + .3 * held

def line(n, *pts):
    """a line through (share of the length, value) points"""
    xs, ys = zip(*pts); return np.interp(np.linspace(0, 1, n), xs, ys)

def growl(g, secs):
    """a long low growl through clenched teeth, swelling twice"""
    n = int(secs * R)
    f0 = line(n, (0, 74), (.3, 88), (.55, 80), (.8, 92), (1, 68)) * (1 + .05 * slow(g, n, 3))
    vowel = (line(n, (0, 420), (.5, 520), (1, 450)), line(n, (0, 900), (.5, 1050), (1, 950)), line(n, (0, 2300), (1, 2500)))
    x = throat(g, f0, vowel, 1.0) * env(n, .12, .35, .35, g)
    return grit(x, 2.6, 6000)

def snarl(g, secs):
    """a snarl that rises, bares its teeth (the vowel opens to "ah") and breaks off"""
    n = int(secs * R)
    f0 = line(n, (0, 92), (.35, 150), (.6, 138), (.85, 110), (1, 70)) * (1 + .04 * slow(g, n, 5))
    vowel = (line(n, (0, 450), (.35, 760), (.75, 700), (1, 480)), line(n, (0, 1000), (.35, 1250), (1, 980)), line(n, (0, 2400), (.4, 2700), (1, 2400)))
    x = throat(g, f0, vowel, .85) * env(n, .06, .22, .2, g)
    return grit(x, 3.2, 5000)

def grunts(g, secs):
    """short grunting snarls, three or four, the last the longest"""
    n = int(secs * R); out = np.zeros(n); at = .03
    k = int(g.integers(3, 5))
    for i in range(k):
        d = g.uniform(.18, .3) if i < k - 1 else min(.6, secs - at - .05)
        m = int(d * R)
        if at * R + m > n or m < 200: break
        f0 = line(m, (0, g.uniform(95, 115)), (.4, g.uniform(120, 145)), (1, g.uniform(70, 85)))
        vowel = (line(m, (0, 500), (.4, 700), (1, 480)), line(m, (0, 1050), (.4, 1200), (1, 1000)), line(m, (0, 2400), (1, 2500)))
        seg = throat(g, f0, vowel, .9) * env(m, .025, .1)
        a = int(at * R); out[a:a + m] += seg[:n - a]
        at += d + g.uniform(.05, .12)
    return grit(out, 3.0, 5500)

def write(name, x, peak):
    x = x - x.mean(); e = int(.01 * R); x[:e] *= np.linspace(0, 1, e); x[-4 * e:] *= np.linspace(1, 0, 4 * e)
    w = wave.open(os.path.join(sys.argv[1], name + ".wav"), "wb"); w.setnchannels(1); w.setsampwidth(2); w.setframerate(R)
    w.writeframes((x / np.abs(x).max() * peak * 32767).astype("<i2").tobytes()); w.close()

os.makedirs(sys.argv[1], exist_ok=True)
write("withdraw1", growl(np.random.default_rng(11), 2.1), .8)
write("withdraw2", snarl(np.random.default_rng(23), 1.5), .85)
write("withdraw3", grunts(np.random.default_rng(37), 1.6), .8)

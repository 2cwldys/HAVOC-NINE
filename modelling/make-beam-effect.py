"""The transporter's light and sounds (ARP_H9Beam), made from noise and sine waves alone: nothing to license.

  sprites/h9_beam.spr       a column of violet light with glints rising in it, 12 frames that repeat without a seam (additive, upright, facing the viewer)
  sound/h9/beam/hold.wav    a loop: glassy notes that swell against each other over a low hum
  sound/h9/beam/go.wav      the light closes: the notes run up, a soft burst, a tail
  sound/h9/beam/lost.wav    it breaks off: the notes slide down and go out

    python modelling/make-beam-effect.py [folder that gets sprites and sound, default H9XASH/ts] [a picture of the frames]    (needs numpy and Pillow)
"""
import os, struct, sys
import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, "..", "H9XASH", "ts")
os.makedirs(os.path.join(OUT, "sprites"), exist_ok=True)
os.makedirs(os.path.join(OUT, "sound", "h9", "beam"), exist_ok=True)

# ---- the light
W, H, N = 128, 256, 12
rnd = np.random.RandomState(9)
yy, xx = np.mgrid[0:H, 0:W].astype(float)
u = (xx - (W - 1) / 2) / (W / 2)            # -1 .. 1 across
v = yy / (H - 1)                            # 0 at the top, 1 at the foot
ends = np.clip(v / 0.22, 0, 1) ** 1.5 * np.clip((1 - v) / 0.10, 0, 1) ** 1.2
body = np.exp(-(u / 0.42) ** 2) * ends

# threads: thin upright lines, each with a brightness that runs up it
threads = [(rnd.uniform(-0.62, 0.62), rnd.uniform(0.008, 0.022), rnd.randint(1, 4), rnd.uniform(0, 1), rnd.uniform(0.25, 0.8)) for _ in range(26)]
# glints: they rise one or two whole heights in a round, and twinkle
glints = [(rnd.uniform(-0.6, 0.6) * rnd.uniform(0.4, 1), rnd.uniform(0, 1), rnd.randint(1, 3), rnd.uniform(1.4, 3.6), rnd.randint(1, 4), rnd.uniform(0, 1)) for _ in range(170)]


def frame(t):
    a = 0.26 * body * (0.85 + 0.15 * np.sin(2 * np.pi * (3 * v + t)))
    for at, wide, runs, phase, much in threads:
        run = 0.5 + 0.5 * np.cos(2 * np.pi * (runs * v + t + phase))
        a += much * 0.55 * np.exp(-((u - at) / wide) ** 2) * run ** 3 * ends * np.exp(-(at / 0.5) ** 2)
    for gx, gy, laps, size, beats, phase in glints:
        cy = ((gy - laps * t) % 1.0) * H
        cx = (W - 1) / 2 + (gx + 0.03 * np.sin(2 * np.pi * (t + phase))) * W / 2
        twinkle = (0.5 + 0.5 * np.cos(2 * np.pi * (beats * t + phase))) ** 2
        x0, x1 = max(0, int(cx - 14)), min(W, int(cx + 15))
        y0, y1 = max(0, int(cy - 18)), min(H, int(cy + 19))
        if x0 >= x1 or y0 >= y1:
            continue
        dx, dy = xx[y0:y1, x0:x1] - cx, yy[y0:y1, x0:x1] - cy
        star = np.exp(-(dx ** 2 + dy ** 2) / (size * 0.8) ** 2) + 0.55 * np.exp(-np.abs(dy) / (size * 1.9) - (dx / 0.8) ** 2) + 0.35 * np.exp(-np.abs(dx) / (size * 1.2) - (dy / 0.8) ** 2)
        a[y0:y1, x0:x1] += star * twinkle * ends[y0:y1, x0:x1]
    a *= np.clip((1 - np.abs(u)) / 0.15, 0, 1)
    return np.clip(a, 0, 1.0)


frames = [(frame(k / N) * 255).astype(np.uint8) for k in range(N)]
# black, deep violet, violet, nearly white: the brightest glints are white-hot
stops = [(0, (0, 0, 0)), (70, (48, 12, 96)), (150, (142, 62, 236)), (215, (206, 150, 255)), (255, (250, 238, 255))]
pal = np.array([[np.interp(i, [s[0] for s in stops], [s[1][c] for s in stops]) for c in range(3)] for i in range(256)]).astype(np.uint8)
VP_PARALLEL_UPRIGHT, ADDITIVE = 0, 1
data = b"IDSP" + struct.pack("<iiif", 2, VP_PARALLEL_UPRIGHT, ADDITIVE, float(np.hypot(W / 2, H / 2))) + struct.pack("<iiifi", W, H, N, 0.0, 0)
data += struct.pack("<h", 256) + pal.tobytes()
for f in frames:
    data += struct.pack("<iiiii", 0, -W // 2, H // 2, W, H) + f.tobytes()
open(os.path.join(OUT, "sprites", "h9_beam.spr"), "wb").write(data)
print("h9_beam.spr", len(data), "bytes", N, "frames; mean light", round(float(np.mean(frames)), 1))
if len(sys.argv) > 2:
    sheet = Image.new("RGB", (W * 6, H * 2))
    for k, f in enumerate(frames):
        sheet.paste(Image.fromarray(pal[f]), (W * (k % 6), H * (k // 6)))
    sheet.save(sys.argv[2])

# ---- the sounds
RATE = 22050


def write(name, s, peak, loop=False):
    pcm = (s / np.abs(s).max() * peak * 32767).astype("<i2").tobytes()
    fmt = struct.pack("<HHIIHH", 1, 1, RATE, RATE * 2, 2, 16)
    chunk = b"WAVEfmt " + struct.pack("<I", 16) + fmt + b"data" + struct.pack("<I", len(pcm)) + pcm
    if loop:  # a cue at 0: the engine plays it round and round
        chunk += b"cue " + struct.pack("<I", 28) + struct.pack("<I", 1) + struct.pack("<II4sIII", 1, 0, b"data", 0, 0, 0)
    open(os.path.join(OUT, "sound", "h9", "beam", name), "wb").write(b"RIFF" + struct.pack("<I", len(chunk)) + chunk)
    print(name, round(len(s) / RATE, 2), "s")


def air(n, lo, hi, seed):
    """Noise between two pitches, the same at its end as at its start."""
    f = np.fft.rfftfreq(n, 1 / RATE)
    r = np.random.RandomState(seed)
    return np.fft.irfft((r.randn(len(f)) + 1j * r.randn(len(f))) * np.exp(-((f - (lo + hi) / 2) / ((hi - lo) / 2)) ** 2), n)


NOTES = [293.0, 440.0, 587.0, 880.0, 1109.0, 1480.0]   # D, A, D, A, C sharp, F sharp
L = 4 * RATE                                           # every pitch below has a whole number of waves in it
t = np.arange(L) / RATE
hold = 0.5 * np.sin(2 * np.pi * 73.25 * t) + 0.3 * np.sin(2 * np.pi * 146.5 * t + 0.6 * np.sin(2 * np.pi * 0.5 * t))
for k, f in enumerate(NOTES):
    swell = 0.5 + 0.5 * np.sin(2 * np.pi * ((k % 3 + 1) * 0.25 * t + k / 6))
    hold += 0.26 / (1 + 0.25 * k) * swell ** 2 * (np.sin(2 * np.pi * f * t) + 0.6 * np.sin(2 * np.pi * (f + 1.5) * t))
mist = air(L, 2500, 6500, 3)
hold += 0.10 * mist / mist.std() * (0.6 + 0.4 * np.sin(2 * np.pi * 0.75 * t))
write("hold.wav", hold, 0.7, loop=True)


def glide(t, f0, f1, dur):
    """A note that moves from one pitch to another in that time."""
    x = np.clip(t / dur, 0, 1)
    f = f0 * (f1 / f0) ** x
    return np.sin(2 * np.pi * np.cumsum(f) / RATE)


n = int(2.2 * RATE)
t = np.arange(n) / RATE
go = np.zeros(n)
for k, f in enumerate(NOTES):
    go += (0.5 / (1 + 0.2 * k)) * glide(t, f, f * 2.0, 0.65) * np.minimum(t / 0.05, 1) * np.exp(-np.maximum(t - 0.6, 0) * (3 + 0.6 * k))
burst, low = air(n, 1200, 5200, 4), air(n, 60, 320, 5)
go += 0.55 * burst / burst.std() * 0.4 * np.exp(-((t - 0.66) / 0.14) ** 2) + 0.16 * burst / burst.std() * np.where(t > 0.66, np.exp(-(t - 0.66) * 3.2), 0)
go += 0.5 * low / low.std() * 0.5 * np.exp(-((t - 0.70) / 0.12) ** 2)
write("go.wav", go * np.minimum((2.2 - t) / 0.3, 1), 0.85)

n = int(0.9 * RATE)
t = np.arange(n) / RATE
lost = sum((0.5 / (1 + 0.2 * k)) * glide(t, f, f * 0.42, 0.7) * np.exp(-t * (3.2 + 0.5 * k)) for k, f in enumerate(NOTES))
fizz = air(n, 1500, 5000, 6)
lost += 0.12 * fizz / fizz.std() * np.exp(-t * 7)
write("lost.wav", lost * np.minimum(t / 0.01, 1) * np.minimum((0.9 - t) / 0.15, 1), 0.7)

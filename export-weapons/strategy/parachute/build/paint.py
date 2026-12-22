"""The parachute's paints (parachute.mjs reads them): work/*.png.

  python build/paint.py

cloth.png   256x256, the neutral panels. One canopy cell each: left half its upper skin, right half its lower skin; across = from
            rib to rib, down = from the nose to the trailing edge. The seams, the pucker along the ribs and the ripstop weave are here.
side_*.png  the same cell in the side's cloth: neutral (light grey, made to be multiplied by a tint), msr (blue), ins (red)
gear.png    256x256: webbing, pack cloth, steel, line, the open mouth of a cell, the slider's cloth
"""
import os
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))
WORK = os.path.join(HERE, "..", "work")
os.makedirs(WORK, exist_ok=True)
S = 4                                                                # painted four times as large, then averaged down


def noise(rng, w, h, cells):
    out = np.zeros((h, w), np.float32)
    amp = 1.0
    for c in cells:
        g = rng.random((max(2, h // c), max(2, w // c))).astype(np.float32)
        out += amp * np.asarray(Image.fromarray(g).resize((w, h), Image.BICUBIC))
        amp *= 0.6
    out -= out.min()
    return out / out.max()


def cell(base, lower, seed):
    """One cell's skin (128x256) in a base colour."""
    w, h = 128 * S, 256 * S
    rng = np.random.default_rng(seed)
    x = np.linspace(0, 1, w, dtype=np.float32)[None, :]
    y = np.linspace(0, 1, h, dtype=np.float32)[:, None]
    lum = np.ones((h, w), np.float32)
    lum *= 0.80 + 0.26 * np.clip(np.sin(np.pi * x), 0, 1) ** 0.7                     # the cell is round: darker down at its ribs
    # puckers: short folds that run in from the ribs, strongest at the rib
    for side in (0, 1):
        d = x if side == 0 else 1 - x
        folds = np.sin(y * 2 * np.pi * 15 + 3.1 * noise(rng, w, h, [w // 2, w // 4]) * 2)
        lum += 0.085 * folds * np.exp(-d * 9)
    lum += 0.10 * (noise(rng, w, h, [w // 2, w // 5, w // 9]) - 0.5)   # soft wrinkles and weathering
    lum *= 1.0 - 0.16 * np.clip((y - 0.88) / 0.12, 0, 1) - 0.10 * np.clip((0.05 - y) / 0.05, 0, 1)
    if lower:
        lum *= 0.90
    img = np.asarray(base, np.float32)[None, None, :] * lum[..., None]
    im = Image.fromarray(img.clip(0, 255).astype(np.uint8))
    d = ImageDraw.Draw(im, "RGBA")
    for k in range(1, 16):                                           # ripstop: a fine square weave
        d.line([(k * w / 16, 0), (k * w / 16, h)], fill=(0, 0, 0, 20), width=S // 2)
    for k in range(1, 32):
        d.line([(0, k * h / 32), (w, k * h / 32)], fill=(0, 0, 0, 20), width=S // 2)
    for f in (0.30, 0.62):                                           # cross seams with their double stitch
        d.rectangle([0, f * h - 1.6 * S, w, f * h + 1.6 * S], fill=(0, 0, 0, 34))
        for o in (-2.6, 2.6):
            for q in range(0, 64):
                d.line([(q * w / 64, f * h + o * S), ((q + .55) * w / 64, f * h + o * S)], fill=(255, 255, 255, 46), width=S // 2 + 1)
    for e in (0, w):                                                 # the rib's seam tape
        d.rectangle([e - 3.2 * S, 0, e + 3.2 * S, h], fill=(0, 0, 0, 74))
        for q in range(0, 128):
            xx = 5 * S if e == 0 else w - 5 * S
            d.line([(xx, q * h / 128), (xx, (q + .5) * h / 128)], fill=(255, 255, 255, 40), width=S // 2 + 1)
    d.rectangle([0, h - 5 * S, w, h], fill=(0, 0, 0, 60))              # hems
    d.rectangle([0, 0, w, 4 * S], fill=(0, 0, 0, 60))
    if lower:                                                        # patches where the lines are sewn on
        for f in (0.04, 0.34, 0.66, 0.93):
            for e in (0, w):
                d.polygon([(e, (f - .035) * h), (e + (14 * S if e == 0 else -14 * S), f * h), (e, (f + .035) * h)], fill=(20, 20, 16, 120))
    return im.resize((128, 256), Image.LANCZOS)


def skin(name, base, seed):
    im = Image.new("RGB", (256, 256))
    im.paste(cell(base, False, seed), (0, 0))
    im.paste(cell(base, True, seed + 1), (128, 0))
    im.save(os.path.join(WORK, name))


def gear():
    """gear.png, by squares of 64 (u, v in 1/256): row 0 webbing | pack | pack flap | steel;  row 1 mouth (128 wide) | slider | line"""
    n = 256 * S
    rng = np.random.default_rng(5)
    im = Image.new("RGB", (n, n), (60, 62, 48))
    d = ImageDraw.Draw(im, "RGBA")
    q = 64 * S

    def web(x, y, base):
        d.rectangle([x, y, x + q, y + q], fill=base)
        for k in range(0, 64, 2):
            d.line([(x, y + k * S), (x + q, y + k * S)], fill=(0, 0, 0, 40), width=S)
        for e in (6, 58):
            for k in range(0, 64, 4):
                d.line([(x + e * S, y + k * S), (x + e * S, y + (k + 2) * S)], fill=(210, 205, 170, 110), width=S)
        d.rectangle([x, y, x + 2 * S, y + q], fill=(0, 0, 0, 90)); d.rectangle([x + q - 2 * S, y, x + q, y + q], fill=(0, 0, 0, 90))
    web(0, 0, (92, 90, 66))
    # the pack: canvas, a flap with its seams, a ripcord loop
    d.rectangle([q, 0, 3 * q, q], fill=(74, 78, 56))
    for k in range(0, 128, 2):
        d.line([(q + k * S, 0), (q + k * S, q)], fill=(0, 0, 0, 16), width=S // 2)
    d.rectangle([q + 3 * S, 3 * S, 2 * q - 3 * S, q - 3 * S], outline=(30, 32, 22, 200), width=S)
    d.rectangle([q + 6 * S, 6 * S, 2 * q - 6 * S, q - 6 * S], outline=(190, 186, 150, 90), width=S // 2 + 1)
    d.line([(q, 0), (2 * q, q)], fill=(24, 26, 18, 190), width=int(1.4 * S)); d.line([(2 * q, 0), (q, q)], fill=(24, 26, 18, 190), width=int(1.4 * S))
    d.ellipse([q + 27 * S, 27 * S, q + 37 * S, 37 * S], fill=(120, 118, 110), outline=(26, 26, 22))
    d.ellipse([q + 30 * S, 30 * S, q + 34 * S, 34 * S], fill=(24, 24, 20))
    d.rectangle([2 * q + 3 * S, 3 * S, 3 * q - 3 * S, q - 3 * S], outline=(30, 32, 22, 170), width=S)
    # steel
    for k in range(64 * S):
        v = 96 + 60 * np.sin(np.pi * k / (64 * S)) ** 2
        d.line([(3 * q + k, 0), (3 * q + k, q)], fill=(int(v), int(v * 1.01), int(v * 1.0)))
    # the mouth: the dark inside of a cell; above and below the rolled hem, at the sides the ribs that the light still reaches
    for y in range(q):
        t = y / q
        v = 20 + 26 * abs(t - 0.45) ** 1.3
        d.line([(0, q + y), (2 * q, q + y)], fill=(int(v), int(v * 1.02), int(v * 0.86)))
    for k in range(26 * S):
        a = int(120 * (1 - k / (26 * S)) ** 1.6)
        d.line([(k, q), (k, 2 * q)], fill=(120, 122, 96, a)); d.line([(2 * q - k, q), (2 * q - k, 2 * q)], fill=(120, 122, 96, a))
    d.rectangle([0, q, 2 * q, q + 7 * S], fill=(118, 118, 92)); d.rectangle([0, 2 * q - 7 * S, 2 * q, 2 * q], fill=(96, 96, 74))
    d.rectangle([0, q + 7 * S, 2 * q, q + 9 * S], fill=(8, 8, 6, 200))
    # the slider's cloth and the line
    d.rectangle([2 * q, q, 3 * q, 2 * q], fill=(104, 106, 82)); d.rectangle([2 * q + S, q + S, 3 * q - S, 2 * q - S], outline=(40, 42, 30), width=4 * S)
    d.line([(2 * q, q), (3 * q, 2 * q)], fill=(60, 62, 46, 160), width=2 * S); d.line([(3 * q, q), (2 * q, 2 * q)], fill=(60, 62, 46, 160), width=2 * S)
    d.rectangle([3 * q, q, 4 * q, 2 * q], fill=(196, 192, 170))
    # the lower half: the pack's cloth again, large (its sides)
    d.rectangle([0, 2 * q, n, n], fill=(70, 74, 53))
    a = np.asarray(im, np.float32) * (0.90 + 0.2 * noise(rng, n, n, [n // 8, n // 20, n // 50]))[..., None]
    Image.fromarray(a.clip(0, 255).astype(np.uint8)).resize((256, 256), Image.LANCZOS).save(os.path.join(WORK, "gear.png"))


skin("cloth.png", (138, 136, 108), 11)
skin("side_neutral.png", (205, 205, 200), 21)
skin("side_msr.png", (50, 90, 164), 21)
skin("side_ins.png", (166, 44, 40), 21)
gear()
print("paints done")

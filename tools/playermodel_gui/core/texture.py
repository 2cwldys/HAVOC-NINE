"""Step 4, the picture: Meshy's full colour base picture to what a GoldSrc model can hold, 8 bits with a 256 colour palette.

The engine reads a studio model's picture as a palette indexed bitmap, a side of at most 512, and (for the card's sake) a multiple of 8.

The palette starts as a median cut, which hands its colours out by how many pixels have them: a small detail in a colour of its own
(a gold rank tab, a cap badge, the pips on a collar) gets no entry and turns into the nearest big colour (gold into skin). So the
palette is then refined: the pixels its colours miss by more than MISS are gathered, grouped, and given entries of their own, taken
from the entries the picture misses least when they go. A few rounds of that, and every colour region of any size keeps its colour.
numpy only. ASCII only.
"""
from __future__ import annotations

import io

import numpy as np
from PIL import Image

MISS = 16.0          # an RGB distance a pixel may be off its palette colour before its colour counts as missing
ROUNDS = 8


def _nearest2(px: np.ndarray, pal: np.ndarray):
    """For each pixel: index of the nearest palette colour, its distance, and the distance to the second nearest.
    8 bit pixels are worked out once per distinct colour; the distances are in float32 (exact for 8 bit colours) and the two
    nearest come from two passes of min, which is several times quicker than a partial sort."""
    px = np.asarray(px)
    if px.dtype == np.uint8 and len(px):
        key = (px[:, 0].astype(np.int64) << 16) | (px[:, 1].astype(np.int64) << 8) | px[:, 2].astype(np.int64)
        u, inv = np.unique(key, return_inverse=True)
        if len(u) < len(px):
            uc = np.stack([(u >> 16) & 255, (u >> 8) & 255, u & 255], axis=1).astype(np.float32)
            i1, d1, d2 = _nearest2(uc, pal)
            return i1[inv], d1[inv], d2[inv]
    n = len(px)
    i1 = np.zeros(n, dtype=np.int64)
    d1 = np.empty(n)
    d2 = np.empty(n)
    p = np.asarray(pal, dtype=np.float32)
    pp = np.sum(p * p, axis=1)
    for a in range(0, n, 32768):
        x = px[a:a + 32768].astype(np.float32)
        d = np.sum(x * x, axis=1)[:, None] - 2.0 * (x @ p.T) + pp[None, :]
        r = np.arange(len(x))
        j = np.argmin(d, axis=1)
        m1 = d[r, j]
        d[r, j] = np.inf
        i1[a:a + 32768] = j
        d1[a:a + 32768] = np.sqrt(np.maximum(m1, 0.0))
        d2[a:a + 32768] = np.sqrt(np.maximum(d.min(axis=1), 0.0))
    return i1, d1, d2


def _kmeans(x: np.ndarray, k: int, iters: int = 6) -> np.ndarray:
    """k colour centres of the points x (n, 3), seeded far apart."""
    x = x.astype(np.float64)
    c = [x[0]]
    d = np.sum((x - x[0]) ** 2, axis=1)
    for _ in range(1, k):
        c.append(x[int(np.argmax(d))])
        d = np.minimum(d, np.sum((x - c[-1]) ** 2, axis=1))
    c = np.array(c)
    for _ in range(iters):
        lab = np.argmin(np.sum((x[:, None, :] - c[None, :, :]) ** 2, axis=2), axis=1)
        for j in range(k):
            m = lab == j
            if m.any():
                c[j] = x[m].mean(axis=0)
    return c


def refine_palette(px: np.ndarray, pal: np.ndarray, log=None) -> np.ndarray:
    """px (n, 3) pixels, pal (256, 3): a palette that leaves no colour region without a close entry."""
    pal = pal.astype(np.float64).copy()
    for _ in range(ROUNDS):
        i1, d1, d2 = _nearest2(px, pal)
        miss = d1 > MISS
        if miss.sum() < 12:
            break
        # what each entry costs if it goes: its pixels move to their second nearest
        cost = np.bincount(i1, weights=d2 - d1, minlength=len(pal))
        k = int(min(24, max(1, miss.sum() // 12)))
        sample = px[miss]
        if len(sample) > 20000:
            sample = sample[np.linspace(0, len(sample) - 1, 20000).astype(np.int64)]
        centres = _kmeans(sample, k)
        pal[np.argsort(cost)[:k]] = centres
        # one pass of k-means over everything, so the entries settle on their pixels
        i1, _, _ = _nearest2(px, pal)
        sums = np.zeros_like(pal)
        np.add.at(sums, i1, px.astype(np.float64))
        cnt = np.bincount(i1, minlength=len(pal)).astype(np.float64)
        has = cnt > 0
        pal[has] = sums[has] / cnt[has][:, None]
    if log is not None:
        _, d1, _ = _nearest2(px, pal)
        log("palette: 256 colours, %.2f%% of the pixels more than %d off their colour" % (100.0 * np.mean(d1 > MISS), MISS))
    return np.clip(np.round(pal), 0, 255).astype(np.uint8)


def prepare(img: Image.Image, size: int = 512, dither: bool = False, log=None):
    """Returns (pixels (h, w) uint8 indices, palette (256, 3) uint8, the quantised picture as RGB for display)."""
    size = max(16, min(512, int(size)) // 8 * 8)
    rgb = img.convert("RGB").resize((size, size), Image.LANCZOS)
    q = rgb.quantize(colors=256, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
    pal = np.zeros((256, 3), dtype=np.uint8)
    p = (q.getpalette() or [])[:768]
    pal.reshape(-1)[:len(p)] = np.array(p, dtype=np.uint8)
    px = np.asarray(rgb).reshape(-1, 3)
    pal = refine_palette(px, pal, log)
    if dither:
        pim = Image.new("P", (1, 1))
        pim.putpalette(pal.reshape(-1).tolist())
        pix = np.asarray(rgb.quantize(palette=pim, dither=Image.Dither.FLOYDSTEINBERG), dtype=np.uint8).copy()
    else:
        i1, _, _ = _nearest2(px, pal)
        pix = i1.reshape(size, size).astype(np.uint8)
    return pix, pal, pal[pix]


def bmp_bytes(pixels: np.ndarray, palette: np.ndarray) -> bytes:
    """An 8-bit indexed .bmp, the form studiomdl and every model viewer take."""
    im = Image.fromarray(pixels, mode="P")
    im.putpalette(palette.reshape(-1).tolist())
    buf = io.BytesIO()
    im.save(buf, "BMP")
    return buf.getvalue()

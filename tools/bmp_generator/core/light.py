"""Step 5, evening out the light baked into a picture. The game lights the model itself, so a picture's own shading (a lit side and a
dark side, a highlight across the chest) would be lit twice.

The character is split into regions of like colour (k-means on chroma with a little brightness, so a black jacket and a white shirt
stay apart), and inside each region the brightness is divided by its own heavy blur and multiplied by the region's typical brightness:
slow changes of light go, the pattern of the cloth stays. The change is clamped to between 0.65x and 1.55x and softened, so a region
that really is darker in one place is not flattened to grey.
ASCII only.
"""
from __future__ import annotations

import numpy as np

from core import imgops as I

GAIN_LO, GAIN_HI = 0.65, 1.55
WORK = 384


def even(rgb: np.ndarray, matte: np.ndarray, regions: int = 6, strength: float = 0.85, log=print):
    """rgb (H, W, 3) uint8, matte (H, W) 0..1. Returns (the evened picture uint8, the gain map (H, W))."""
    H, W = matte.shape
    inside = matte > 0.5
    if inside.sum() < 64:
        return rgb.copy(), np.ones((H, W), dtype=np.float32)
    ys, xs = np.nonzero(inside)
    y0, y1, x0, x1 = ys.min(), ys.max() + 1, xs.min(), xs.max() + 1
    char_h = float(y1 - y0)
    k = min(1.0, WORK / float(max(H, W)))
    w, h = max(8, int(round(W * k))), max(8, int(round(H * k)))
    small = I.resize(rgb.astype(np.float32), w, h).astype(np.float64)
    m_small = I.resize(matte.astype(np.float32), w, h) > 0.5
    if m_small.sum() < 32:
        return rgb.copy(), np.ones((H, W), dtype=np.float32)
    lum = small @ np.array([0.299, 0.587, 0.114])
    s = small.sum(axis=2) + 1e-3
    chroma = np.stack([small[:, :, 0] / s, small[:, :, 1] / s], axis=2)
    feat = np.concatenate([chroma * 6.0, (np.log(lum + 8.0) * 0.35)[:, :, None]], axis=2)
    pts = feat[m_small]
    pick = np.linspace(0, len(pts) - 1, min(len(pts), 8000)).astype(np.int64)
    cen, _ = I.kmeans(pts[pick], regions, iters=10)
    lab = np.argmin(((feat[:, :, None, :] - cen[None, None]) ** 2).sum(axis=3), axis=2)
    sigma = max(2.0, 0.07 * char_h * k)
    gain = np.ones((h, w))
    for j in range(len(cen)):
        mj = (lab == j) & m_small
        if mj.sum() < 16:
            continue
        b, wsum = I.norm_blur(lum, mj.astype(np.float64), sigma)
        target = float(np.median(lum[mj]))
        g = target / np.maximum(b, 1.0)
        g = np.clip(g, GAIN_LO, GAIN_HI) ** strength
        gain[mj] = g[mj]
    gain = np.where(m_small, gain, 1.0)
    gain, _ = I.norm_blur(gain, np.ones_like(gain), 1.0)
    big = I.resize(gain.astype(np.float32), W, H, smooth=False)
    out = np.clip(rgb.astype(np.float64) * big[:, :, None], 0, 255)
    out = np.where(inside[:, :, None], out, rgb)
    return out.astype(np.uint8), big.astype(np.float32)

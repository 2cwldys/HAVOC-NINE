"""The texture repair model: fills pixels of a picture from the picture around them, on this computer, with no AI service.

    fill(rgb, hole, source=None) -> rgb

 1. Push-pull. The known pixels are averaged down a pyramid and the hole is filled back up from it, so every hole pixel gets the
    smooth colour of what surrounds it, however big the hole.
 2. Grain. The hole is then filled again in small blocks, from its edge inward: each block is copied whole from the place whose
    surroundings match its own best, so the fill carries the weave of the cloth or the grain of the skin around it on unbroken, not a
    blur. A block with nowhere to come from keeps the smooth fill.

source limits where patches may come from (the same piece of the layout, so a sleeve is never repaired with skin). Used by the
self-repair (faces the look check still finds wrong after everything else) and by the paint editor's Heal brush.
numpy only. ASCII only.
"""
from __future__ import annotations

import numpy as np



def _soften(a: np.ndarray) -> np.ndarray:
    """A 3x3 binomial blur (edges repeated), so a pulled-up level is smooth, not blocky."""
    p = np.pad(a, ((1, 1), (1, 1), (0, 0)), mode="edge")
    k = (1.0, 2.0, 1.0)
    rows = p[:-2] * k[0] + p[1:-1] * k[1] + p[2:] * k[2]
    return (rows[:, :-2] * k[0] + rows[:, 1:-1] * k[1] + rows[:, 2:] * k[2]) / 16.0


def push_pull(rgb: np.ndarray, known: np.ndarray) -> np.ndarray:
    """Every pixel not known gets the mean colour of the nearest known pixels, smoothly (a pyramid of weighted means)."""
    img = rgb.astype(np.float64) * known[..., None]
    w = known.astype(np.float64)
    levels = [(img, w)]
    while min(img.shape[:2]) > 1:
        h, wd = img.shape[:2]
        h2, w2 = (h + 1) // 2, (wd + 1) // 2
        pi = np.zeros((h2 * 2, w2 * 2, 3))
        pw = np.zeros((h2 * 2, w2 * 2))
        pi[:h, :wd] = img
        pw[:h, :wd] = w
        img = pi.reshape(h2, 2, w2, 2, 3).sum(axis=(1, 3))
        w = pw.reshape(h2, 2, w2, 2).sum(axis=(1, 3))
        levels.append((img, w))
    # pull: from the coarsest level down, a level's empty pixels take the level above
    img, w = levels[-1]
    up = img / np.maximum(w, 1e-9)[..., None]
    for img, w in reversed(levels[:-1]):
        h, wd = img.shape[:2]
        big = _soften(np.repeat(np.repeat(up, 2, axis=0), 2, axis=1)[:h, :wd])
        a = np.clip(w, 0.0, 1.0)[..., None]
        up = np.where(w[..., None] > 0, img / np.maximum(w, 1e-9)[..., None], big) * a + big * (1.0 - a)
    return up


def fill(rgb: np.ndarray, hole: np.ndarray, source: np.ndarray | None = None, seed: int = 7, tries: int = 400, block: int = 12) -> np.ndarray:
    """rgb (h, w, 3) uint8; hole (h, w) bool: the pixels to make up; source (h, w) bool: where pieces may come from (default: every
    pixel not in the hole). Returns a new uint8 picture; pixels outside the hole are unchanged.

    The hole is cut into blocks of `block` pixels and filled block by block, those with the most known pixels around them first. A
    block is copied whole from the place whose surroundings match the block's own surroundings best (the known and already filled
    pixels in a band around it), among `tries` places tried at random and the places its filled neighbours were copied from (so a
    stripe or a weave runs on unbroken). A block with nowhere to come from keeps the smooth fill."""
    rgb = np.asarray(rgb)
    hole = np.asarray(hole, dtype=bool)
    if not hole.any():
        return rgb.copy()
    known = ~hole
    src = known if source is None else (np.asarray(source, dtype=bool) & known)
    smooth = push_pull(rgb, known)
    out = rgb.astype(np.float64)
    out[hole] = smooth[hole]
    h, w = hole.shape
    sy, sx = np.nonzero(src)
    if len(sy) < 4:
        return np.clip(np.round(out), 0, 255).astype(np.uint8)
    rng = np.random.default_rng(seed)
    band = max(3, block // 3)
    filled = known.copy()
    by_, bx_ = np.nonzero(hole)
    blocks = sorted(set(zip((by_ // block).tolist(), (bx_ // block).tolist())))
    offsets = {}                                       # block -> (dy, dx) it was copied with
    while blocks:
        # the block with the most filled pixels in its band goes next
        def known_share(b):
            y0, x0 = b[0] * block, b[1] * block
            y1, x1 = max(0, y0 - band), max(0, x0 - band)
            return float(filled[y1:y0 + block + band, x1:x0 + block + band].mean())
        blocks.sort(key=known_share)
        b = blocks.pop()
        y0, x0 = b[0] * block, b[1] * block
        ya, xa = max(0, y0 - band), max(0, x0 - band)
        yb, xb = min(h, y0 + block + band), min(w, x0 + block + band)
        win_hole = np.zeros((yb - ya, xb - xa), dtype=bool)
        win_hole[y0 - ya:min(h, y0 + block) - ya, x0 - xa:min(w, x0 + block) - xa] = True
        win_hole &= hole[ya:yb, xa:xb] & ~filled[ya:yb, xa:xb]
        ry, rx = np.nonzero(win_hole)
        if not len(ry):
            continue
        ry, rx = ry + ya, rx + xa
        ny, nx = np.nonzero(filled[ya:yb, xa:xb] & ~win_hole)
        ny, nx = ny + ya, nx + xa
        # places to copy from: random source pixels taken as the block's corner, and the neighbours' own offsets
        pick = rng.integers(0, len(sy), tries)
        cand = [(int(sy[k] - y0), int(sx[k] - x0)) for k in pick]
        for dy in (-1, 0, 1):
            for dx in (-1, 0, 1):
                o = offsets.get((b[0] + dy, b[1] + dx))
                if o is not None:
                    cand.append(o)
        cand = np.array(sorted(set(cand)), dtype=np.int64)
        oy, ox = cand[:, 0][:, None], cand[:, 1][:, None]
        ty, tx = ry[None, :] + oy, rx[None, :] + ox
        inside = (ty >= 0) & (ty < h) & (tx >= 0) & (tx < w)
        okr = inside & src[np.clip(ty, 0, h - 1), np.clip(tx, 0, w - 1)]
        usable = okr.all(axis=1)
        if not usable.any():
            filled[ry, rx] = True
            continue
        cand = cand[usable]
        oy, ox = cand[:, 0][:, None], cand[:, 1][:, None]
        if len(ny):
            qy, qx = ny[None, :] + oy, nx[None, :] + ox
            qin = (qy >= 0) & (qy < h) & (qx >= 0) & (qx < w)
            qok = qin & filled[np.clip(qy, 0, h - 1), np.clip(qx, 0, w - 1)]
            d = ((out[np.clip(qy, 0, h - 1), np.clip(qx, 0, w - 1)] - out[ny, nx][None]) ** 2).sum(axis=2)
            cost = np.where(qok, d, 3.0 * 255.0 ** 2).mean(axis=1)
        else:
            cost = rng.random(len(cand))
        k = int(np.argmin(cost))
        dy, dx = int(cand[k, 0]), int(cand[k, 1])
        out[ry, rx] = rgb[ry + dy, rx + dx]
        filled[ry, rx] = True
        offsets[b] = (dy, dx)
    # soften the joins between blocks copied from different places: a one-pixel blend along each join
    o = np.full((h, w), -1, dtype=np.int64)
    for (bi, bj), (dy, dx) in offsets.items():
        o[bi * block:(bi + 1) * block, bj * block:(bj + 1) * block] = (dy + 4096) * 8192 + (dx + 4096)
    o[~hole] = -1
    seam = np.zeros((h, w), dtype=bool)
    seam[:, 1:] |= (o[:, 1:] != o[:, :-1]) & hole[:, 1:]
    seam[1:, :] |= (o[1:, :] != o[:-1, :]) & hole[1:, :]
    if seam.any():
        soft = _soften(out)
        out[seam] = soft[seam]
    return np.clip(np.round(out), 0, 255).astype(np.uint8)

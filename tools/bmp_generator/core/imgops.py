"""Picture tools in numpy: blurs, sampling, connected regions, hole filling, growing colour outward, filling gaps from coarse to fine.

Nothing here knows about models. Every function takes and returns plain arrays; a mask is a boolean (H, W) array, a picture is a float
or uint8 (H, W) or (H, W, C) array with row 0 at the top.
ASCII only.
"""
from __future__ import annotations

import numpy as np
from PIL import Image


# ---- blurs ------------------------------------------------------------------------------------------------------------
def _box1d(a: np.ndarray, r: int, axis: int, edge: bool) -> np.ndarray:
    """Mean over a window of 2r+1 along one axis. edge=True repeats the edge values, edge=False pads with zeros."""
    if r <= 0:
        return a
    n = a.shape[axis]
    pad = [(0, 0)] * a.ndim
    pad[axis] = (r + 1, r)
    p = np.pad(a, pad, mode="edge" if edge else "constant")
    c = np.cumsum(p, axis=axis, dtype=np.float64)
    hi = np.take(c, np.arange(2 * r + 1, 2 * r + 1 + n), axis=axis)
    lo = np.take(c, np.arange(0, n), axis=axis)
    return (hi - lo) / float(2 * r + 1)


def blur(a: np.ndarray, sigma: float, edge: bool = True) -> np.ndarray:
    """A Gaussian blur, made of three box blurs in each direction. Works on (H, W) and (H, W, C)."""
    a = np.asarray(a, dtype=np.float64)
    if sigma <= 0.3:
        return a.copy()
    w = np.sqrt(4.0 * sigma * sigma + 1.0)
    r = max(1, int(round((w - 1.0) * 0.5)))
    out = a
    for axis in (0, 1):
        for _ in range(3):
            out = _box1d(out, r, axis, edge)
    return out


def norm_blur(a: np.ndarray, w: np.ndarray, sigma: float) -> tuple:
    """A blur that only counts where w > 0: (sum of a*w) / (sum of w) under the kernel. Returns (blurred, blurred weight)."""
    a = np.asarray(a, dtype=np.float64)
    w = np.asarray(w, dtype=np.float64)
    ww = w if a.ndim == 2 else w[:, :, None]
    num = blur(a * ww, sigma, edge=False)
    den = blur(w, sigma, edge=False)
    d = den if a.ndim == 2 else den[:, :, None]
    return num / np.maximum(d, 1e-12), den


# ---- resizing and sampling ------------------------------------------------------------------------------------------------
def resize(a: np.ndarray, width: int, height: int, smooth: bool = True) -> np.ndarray:
    """Float resize of an (H, W) or (H, W, C) array. smooth: box average when shrinking, bilinear when growing."""
    a = np.asarray(a, dtype=np.float32)
    h, w = a.shape[:2]
    if (w, h) == (width, height):
        return a.copy()
    method = Image.BILINEAR
    if smooth and (width < w or height < h):
        method = Image.BOX
    if a.ndim == 2:
        return np.asarray(Image.fromarray(np.ascontiguousarray(a)).resize((width, height), method), dtype=np.float32)
    chans = [np.asarray(Image.fromarray(np.ascontiguousarray(a[:, :, c])).resize((width, height), method), dtype=np.float32)
             for c in range(a.shape[2])]
    return np.stack(chans, axis=2)


def sample(img: np.ndarray, x: np.ndarray, y: np.ndarray, fill=0.0):
    """Bilinear samples of img at continuous pixel coordinates (pixel centres at i + 0.5). Returns (values, inside)."""
    h, w = img.shape[:2]
    fx = np.asarray(x, dtype=np.float64) - 0.5
    fy = np.asarray(y, dtype=np.float64) - 0.5
    inside = (fx >= -0.5) & (fx <= w - 0.5) & (fy >= -0.5) & (fy <= h - 0.5)
    fx = np.clip(fx, 0.0, w - 1.0)
    fy = np.clip(fy, 0.0, h - 1.0)
    x0 = np.floor(fx).astype(np.int64)
    y0 = np.floor(fy).astype(np.int64)
    x1 = np.minimum(x0 + 1, w - 1)
    y1 = np.minimum(y0 + 1, h - 1)
    tx = fx - x0
    ty = fy - y0
    if img.ndim == 3:
        tx = tx[:, None]
        ty = ty[:, None]
    im = img.astype(np.float64) if img.dtype != np.float64 else img
    v = (im[y0, x0] * (1 - tx) * (1 - ty) + im[y0, x1] * tx * (1 - ty) + im[y1, x0] * (1 - tx) * ty + im[y1, x1] * tx * ty)
    if img.ndim == 3:
        v = np.where(inside[:, None], v, fill)
    else:
        v = np.where(inside, v, fill)
    return v, inside


# ---- binary masks ---------------------------------------------------------------------------------------------------------
def shift(m: np.ndarray, dy: int, dx: int, fill=False) -> np.ndarray:
    """m moved by (dy, dx) with the uncovered edge set to fill."""
    out = np.full_like(m, fill)
    h, w = m.shape[:2]
    ys = slice(max(0, dy), h + min(0, dy))
    yd = slice(max(0, -dy), h + min(0, -dy))
    xs = slice(max(0, dx), w + min(0, dx))
    xd = slice(max(0, -dx), w + min(0, -dx))
    out[ys, xs] = m[yd, xd]
    return out


def dilate(m: np.ndarray, r: int = 1) -> np.ndarray:
    out = np.asarray(m, dtype=bool).copy()
    for _ in range(r):
        base = out
        out = base | shift(base, 1, 0) | shift(base, -1, 0) | shift(base, 0, 1) | shift(base, 0, -1)
    return out


def erode(m: np.ndarray, r: int = 1) -> np.ndarray:
    return ~dilate(~np.asarray(m, dtype=bool), r)


def boundary(m: np.ndarray) -> np.ndarray:
    """Pixels of m that touch a pixel outside m (4 neighbours)."""
    m = np.asarray(m, dtype=bool)
    return m & ~erode(m, 1)


def label(mask: np.ndarray, conn: int = 8):
    """Connected regions of a boolean mask: (labels (H, W) int32 with 0 for outside, count). Runs of each row are joined to the
    runs of the row above that touch them, and the joins are resolved with an array union-find."""
    m = np.asarray(mask, dtype=bool)
    H, W = m.shape
    if not m.any():
        return np.zeros((H, W), dtype=np.int32), 0
    pad = np.zeros((H, W + 2), dtype=np.int8)
    pad[:, 1:-1] = m
    d = np.diff(pad, axis=1)
    rs, cs = np.nonzero(d == 1)
    _, ce = np.nonzero(d == -1)
    n = len(rs)
    stride = W + 2
    ks = rs.astype(np.int64) * stride + cs
    ke = rs.astype(np.int64) * stride + ce
    ext = 1 if conn == 8 else 0
    cur = np.nonzero(rs > 0)[0]
    base = (rs[cur].astype(np.int64) - 1) * stride
    lo = np.searchsorted(ke, base + cs[cur] - ext, side="right")
    hi = np.searchsorted(ks, base + ce[cur] + ext, side="left")
    cnt = np.maximum(hi - lo, 0)
    tot = int(cnt.sum())
    parent = np.arange(n, dtype=np.int64)
    if tot:
        B = np.repeat(cur, cnt)
        off = np.arange(tot) - np.repeat(np.cumsum(cnt) - cnt, cnt)
        A = np.repeat(lo, cnt) + off
        for _ in range(200):
            pa, pb = parent[A], parent[B]
            if (pa == pb).all():
                break
            small = np.minimum(pa, pb)
            big = np.maximum(pa, pb)
            np.minimum.at(parent, big, small)
            while True:
                pp = parent[parent]
                if (pp == parent).all():
                    break
                parent = pp
    _, lab = np.unique(parent, return_inverse=True)
    lab = lab.reshape(-1).astype(np.int32) + 1
    lengths = (ce - cs).astype(np.int64)
    starts = rs.astype(np.int64) * W + cs
    idx = np.arange(int(lengths.sum())) + np.repeat(starts - (np.cumsum(lengths) - lengths), lengths)
    out = np.zeros(H * W, dtype=np.int32)
    out[idx] = np.repeat(lab, lengths)
    return out.reshape(H, W), int(lab.max())


def touching_border(labels: np.ndarray) -> np.ndarray:
    """Label numbers that touch the picture's edge."""
    e = np.concatenate([labels[0], labels[-1], labels[:, 0], labels[:, -1]])
    return np.unique(e[e > 0])


def largest(mask: np.ndarray, conn: int = 8) -> np.ndarray:
    lab, n = label(mask, conn)
    if n == 0:
        return np.zeros_like(mask, dtype=bool)
    sizes = np.bincount(lab.reshape(-1), minlength=n + 1)
    sizes[0] = 0
    return lab == int(np.argmax(sizes))


def fill_holes(mask: np.ndarray, keep_open: np.ndarray | None = None) -> np.ndarray:
    """Fills the parts of ~mask that do not reach the edge. keep_open: a mask of pixels whose holes stay holes."""
    m = np.asarray(mask, dtype=bool)
    lab, n = label(~m, 4)
    if n == 0:
        return m.copy()
    edge = touching_border(lab)
    hole = np.ones(n + 1, dtype=bool)
    hole[0] = False
    hole[edge] = False
    if keep_open is not None and keep_open.any():
        hole[np.unique(lab[keep_open & (lab > 0)])] = False
    return m | hole[lab]


# ---- growing colour into empty pixels -------------------------------------------------------------------------------------
def grow(rgb: np.ndarray, known: np.ndarray, rounds: int, allowed: np.ndarray | None = None):
    """Spreads colour from known pixels into their neighbours, one ring per round (the average of the known 8 neighbours).
    allowed limits where it may spread. Returns (rgb, known) with the grown ring included."""
    out = np.asarray(rgb, dtype=np.float64).copy()
    k = np.asarray(known, dtype=bool).copy()
    ok = np.ones_like(k) if allowed is None else np.asarray(allowed, dtype=bool)
    for _ in range(rounds):
        todo = ~k & ok
        if not todo.any():
            break
        acc = np.zeros_like(out)
        cnt = np.zeros(k.shape, dtype=np.float64)
        for dy in (-1, 0, 1):
            for dx in (-1, 0, 1):
                if dy == 0 and dx == 0:
                    continue
                sk = shift(k, dy, dx)
                acc += np.where(sk[:, :, None], shift(out, dy, dx, 0.0), 0.0)
                cnt += sk
        take = todo & (cnt > 0)
        if not take.any():
            break
        out[take] = acc[take] / cnt[take][:, None]
        k |= take
    return out, k


def push_pull(values: np.ndarray, weight: np.ndarray, min_weight: float = 1e-6) -> np.ndarray:
    """Fills every pixel whose weight is below min_weight from coarser and coarser averages of the known ones: the gap gets a
    smooth blend of its nearest known colours. values (H, W, C) or (H, W); weight (H, W) >= 0. Known pixels keep their value."""
    v = np.asarray(values, dtype=np.float64)
    flat = v.ndim == 2
    if flat:
        v = v[:, :, None]
    w = np.asarray(weight, dtype=np.float64)
    levels = [(v * w[:, :, None], w)]
    while max(levels[-1][1].shape) > 1:
        s, ww = levels[-1]
        h, wd = ww.shape
        ph, pw = h + (h & 1), wd + (wd & 1)
        if (ph, pw) != (h, wd):
            s = np.pad(s, ((0, ph - h), (0, pw - wd), (0, 0)))
            ww = np.pad(ww, ((0, ph - h), (0, pw - wd)))
        s2 = s.reshape(ph // 2, 2, pw // 2, 2, -1).sum(axis=(1, 3))
        w2 = ww.reshape(ph // 2, 2, pw // 2, 2).sum(axis=(1, 3))
        levels.append((s2, w2))
    s, ww = levels[-1]
    cur = s / np.maximum(ww, 1e-12)[:, :, None]
    for s, ww in reversed(levels[:-1]):
        h, wd = ww.shape
        up = np.repeat(np.repeat(cur, 2, axis=0), 2, axis=1)[:h, :wd]
        if h > 1 and wd > 1:
            up = blur(up, 0.8)
        mine = s / np.maximum(ww, 1e-12)[:, :, None]
        a = np.clip(ww, 0.0, 1.0)[:, :, None]
        cur = mine * a + up * (1.0 - a)
    out = np.where((w >= min_weight)[:, :, None], v, cur)
    return out[:, :, 0] if flat else out


# ---- small clustering -------------------------------------------------------------------------------------------------------
def kmeans(x: np.ndarray, k: int, iters: int = 8, seed: int = 1):
    """k centres of the points x (n, d), seeded far apart. Returns (centres (k, d), labels (n,))."""
    x = np.asarray(x, dtype=np.float64)
    k = max(1, min(k, len(x)))
    rng = np.random.default_rng(seed)
    c = [x[int(rng.integers(len(x)))]]
    d = np.sum((x - c[0]) ** 2, axis=1)
    for _ in range(1, k):
        c.append(x[int(np.argmax(d))])
        d = np.minimum(d, np.sum((x - c[-1]) ** 2, axis=1))
    c = np.array(c)
    lab = np.zeros(len(x), dtype=np.int64)
    for _ in range(iters):
        dist = (x * x).sum(1)[:, None] - 2.0 * x @ c.T + (c * c).sum(1)[None, :]
        lab = np.argmin(dist, axis=1)
        for j in range(k):
            m = lab == j
            if m.any():
                c[j] = x[m].mean(axis=0)
    return c, lab


def to_uint8(a: np.ndarray) -> np.ndarray:
    return np.clip(np.round(a), 0, 255).astype(np.uint8)

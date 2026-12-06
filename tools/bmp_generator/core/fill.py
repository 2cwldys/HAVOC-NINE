"""Step 4, the texels no picture sees, filled across the model's surface in 3D.

Colours (or colour offsets) of the seen points are spread into a grid of small cubes around the model, the empty cubes are filled from
coarser and coarser averages (so a gap takes a smooth blend of the nearest seen colours, by distance in 3D), and an unseen point reads
the grid where it is. The mirror reads a finer grid without that long reach, at the point's mirror image (x -> -x about the middle):
a point is mirrored only when its mirror image was seen.
ASCII only.
"""
from __future__ import annotations

import numpy as np

from core import imgops as I


class Grid3:
    def __init__(self, lo: np.ndarray, hi: np.ndarray, cells_high: int):
        lo = np.asarray(lo, dtype=np.float64)
        hi = np.asarray(hi, dtype=np.float64)
        ext = np.maximum(hi - lo, 1e-6)
        self.cell = float(max(ext.max(), 1e-6)) / cells_high
        self.lo = lo - 1.5 * self.cell
        self.n = (np.ceil(ext / self.cell).astype(np.int64) + 3)

    def _coords(self, P):
        return (np.asarray(P, dtype=np.float64) - self.lo) / self.cell - 0.5

    def splat(self, P: np.ndarray, V: np.ndarray, W: np.ndarray, trilinear: bool = True):
        """Sums of value * weight and of weight per cube: (sums (nx, ny, nz, C), weights (nx, ny, nz))."""
        nx, ny, nz = (int(v) for v in self.n)
        V = np.asarray(V, dtype=np.float64)
        if V.ndim == 1:
            V = V[:, None]
        C = V.shape[1]
        sums = np.zeros((nx * ny * nz, C))
        wts = np.zeros(nx * ny * nz)
        c = self._coords(P)
        if trilinear:
            base = np.floor(c).astype(np.int64)
            fr = c - base
            corners = [(i, j, k) for i in (0, 1) for j in (0, 1) for k in (0, 1)]
        else:
            base = np.round(c).astype(np.int64)
            fr = None
            corners = [(0, 0, 0)]
        for i, j, k in corners:
            ix = np.clip(base[:, 0] + i, 0, nx - 1)
            iy = np.clip(base[:, 1] + j, 0, ny - 1)
            iz = np.clip(base[:, 2] + k, 0, nz - 1)
            if fr is not None:
                wx = fr[:, 0] if i else 1 - fr[:, 0]
                wy = fr[:, 1] if j else 1 - fr[:, 1]
                wz = fr[:, 2] if k else 1 - fr[:, 2]
                w = W * wx * wy * wz
            else:
                w = np.asarray(W, dtype=np.float64)
            flat = (ix * ny + iy) * nz + iz
            wts += np.bincount(flat, weights=w, minlength=len(wts))
            for ch in range(C):
                sums[:, ch] += np.bincount(flat, weights=w * V[:, ch], minlength=len(wts))
        return sums.reshape(nx, ny, nz, C), wts.reshape(nx, ny, nz)

    def sample(self, field: np.ndarray, P: np.ndarray) -> np.ndarray:
        """Trilinear read of a (nx, ny, nz, C) field at points (n, 3)."""
        nx, ny, nz = field.shape[:3]
        c = self._coords(P)
        base = np.floor(c).astype(np.int64)
        fr = c - base
        out = np.zeros((len(c), field.shape[3]))
        for i in (0, 1):
            for j in (0, 1):
                for k in (0, 1):
                    ix = np.clip(base[:, 0] + i, 0, nx - 1)
                    iy = np.clip(base[:, 1] + j, 0, ny - 1)
                    iz = np.clip(base[:, 2] + k, 0, nz - 1)
                    w = (fr[:, 0] if i else 1 - fr[:, 0]) * (fr[:, 1] if j else 1 - fr[:, 1]) * (fr[:, 2] if k else 1 - fr[:, 2])
                    out += w[:, None] * field[ix, iy, iz]
        return out


def push_pull3(sums: np.ndarray, wts: np.ndarray, max_levels: int = 99):
    """Fills empty cubes from coarser averages. Returns (values (nx, ny, nz, C), reach (nx, ny, nz) in 0..1: 1 where the cube holds
    data itself, half that for each coarser level the value had to come from, 0 where no level up to max_levels had any)."""
    levels = [(sums, wts)]
    while max(levels[-1][1].shape) > 1 and len(levels) <= max_levels:
        s, w = levels[-1]
        sh = w.shape
        pad = [(0, d & 1) for d in sh]
        s = np.pad(s, pad + [(0, 0)])
        w = np.pad(w, pad)
        a, b, c = w.shape
        s2 = s.reshape(a // 2, 2, b // 2, 2, c // 2, 2, -1).sum(axis=(1, 3, 5))
        w2 = w.reshape(a // 2, 2, b // 2, 2, c // 2, 2).sum(axis=(1, 3, 5))
        levels.append((s2, w2))
    s, w = levels[-1]
    cur = s / np.maximum(w, 1e-12)[..., None]
    reach = (w > 1e-9).astype(np.float64)
    for s, w in reversed(levels[:-1]):
        sh = w.shape
        up = np.repeat(np.repeat(np.repeat(cur, 2, axis=0), 2, axis=1), 2, axis=2)[:sh[0], :sh[1], :sh[2]]
        rup = np.repeat(np.repeat(np.repeat(reach, 2, axis=0), 2, axis=1), 2, axis=2)[:sh[0], :sh[1], :sh[2]]
        mine = s / np.maximum(w, 1e-12)[..., None]
        a = np.clip(w, 0.0, 1.0)
        cur = mine * a[..., None] + up * (1.0 - a[..., None])
        reach = a + (1.0 - a) * rup * 0.5
    return cur, np.clip(reach, 0.0, 1.0)


def surface_fill(P_seen, C_seen, W_seen, P_query, lo, hi, cells: int = 96):
    """Colours at the query points from the seen points, by distance in 3D."""
    g = Grid3(lo, hi, cells)
    s, w = g.splat(P_seen, C_seen, W_seen)
    if w.sum() <= 0:
        return np.full((len(P_query), np.asarray(C_seen).reshape(len(P_seen), -1).shape[1] if len(P_seen) else 3), 128.0)
    field, _ = push_pull3(s, w)
    return g.sample(field, P_query)


def mirror_fill(P_seen, C_seen, W_seen, P_query, lo, hi, mid_x: float, cells: int = 200):
    """(colours, found) at the query points read from their mirror image; found is False where the mirror image was not seen."""
    g = Grid3(lo, hi, cells)
    s, w = g.splat(P_seen, C_seen, W_seen, trilinear=False)
    if w.sum() <= 0:
        return np.zeros((len(P_query), 3)), np.zeros(len(P_query), dtype=bool)
    field, reach = push_pull3(s, w, max_levels=2)
    Q = np.asarray(P_query, dtype=np.float64).copy()
    Q[:, 0] = 2.0 * mid_x - Q[:, 0]
    r = g.sample(reach[..., None], Q)[:, 0]
    col = g.sample(field * reach[..., None], Q) / np.maximum(r, 1e-9)[:, None]
    return col, r > 0.2


def fill_flat(rgb: np.ndarray, known: np.ndarray) -> np.ndarray:
    """Every unknown texel of a picture filled from the known ones (a smooth blend of the nearest)."""
    return I.push_pull(rgb.astype(np.float64), known.astype(np.float64))

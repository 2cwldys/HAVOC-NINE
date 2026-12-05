"""Step 3, the projection: what each texel of the model's picture looks like in the photos.

The model's triangles are drawn in UV space at the texture's size; every texel centre that falls inside a triangle is a fragment (a
texel shared by two triangles, as a mirrored UV layout shares one arm's texels with the other, gives two). A fragment has a point on
the model and a normal. For each picture the point is looked at from that picture's side: it counts when the depth map of that view
says nothing is in front of it (within a small, slope aware margin) and its normal faces the camera (cos > 0.15). Its colour is the
picture's, read bilinearly where the fit puts the point, and its weight is cos squared times the matte there (core.generate first
pulls the matte's edge in by a few pixels, so no sample blends in the backdrop).
ASCII only.
"""
from __future__ import annotations

from dataclasses import dataclass

import numpy as np

from core import fit as F
from core import imgops as I
from core import render as R
from core.model import _wrap

COS_MIN = 0.15


@dataclass
class Frags:
    slot: int
    width: int
    height: int
    tid: np.ndarray         # (n,) triangle of the subject
    texel: np.ndarray       # (n,) flat texel index
    P: np.ndarray           # (n, 3) point on the model
    N: np.ndarray           # (n, 3) unit normal
    count: np.ndarray       # (h * w,) fragments per texel


def fragments(sub, slot: int) -> Frags:
    s = sub.slots[slot]
    w, h = s.width, s.height
    sel = np.nonzero(sub.tex == slot)[0]
    T, X, B = [], [], []
    if len(sel):
        uv = sub.uv[sel].astype(np.float64)
        sx, sy = _wrap(uv[:, :, 0] * w, uv[:, :, 1] * h, w, h)
        for tid, pidx, b0, b1, b2 in R._frags(sx, sy, np.ones_like(sx), w, h, lambda a: np.ones(len(a), dtype=bool)):
            T.append(sel[tid])
            X.append(pidx)
            B.append(np.stack([b0, b1, b2], axis=1))
    if T:
        tid = np.concatenate(T)
        texel = np.concatenate(X).astype(np.int64)
        b = np.clip(np.concatenate(B), 0.0, 1.0)
        b /= np.maximum(b.sum(axis=1, keepdims=True), 1e-9)
    else:
        tid = np.zeros(0, dtype=np.int64)
        texel = np.zeros(0, dtype=np.int64)
        b = np.zeros((0, 3))
    P = np.einsum("nk,nkc->nc", b, sub.pos[tid].astype(np.float64))
    N = np.einsum("nk,nkc->nc", b, sub.nor[tid].astype(np.float64))
    N /= np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-9)
    count = np.bincount(texel, minlength=w * h).astype(np.float64)
    return Frags(slot, w, h, tid, texel, P, N, count)


@dataclass
class Depth:
    angle: float
    k: float
    x0: float
    ytop: float
    zb: np.ndarray


def depth_map(sub, angle: float, px: int = 1024) -> Depth:
    P = sub.pos.reshape(-1, 3)
    x, y, depth = F.to_view(P, angle)
    k = px / max(float(y.max() - y.min()), 1e-6)
    pad = 2
    w = int(np.ceil((x.max() - x.min()) * k)) + 2 * pad
    h = int(np.ceil((y.max() - y.min()) * k)) + 2 * pad
    x0 = float(x.min()) - pad / k
    ytop = float(y.max()) + pad / k
    sx = ((x - x0) * k).reshape(-1, 3)
    sy = ((ytop - y) * k).reshape(-1, 3)
    _, _, zb = F.zbuffer(sx, sy, depth.reshape(-1, 3) - float(depth.min()) + 1.0, w, h)
    zb = zb + float(depth.min()) - 1.0
    return Depth(angle, k, x0, ytop, zb)


def project(fr: Frags, dm: Depth, fit, rgb: np.ndarray, matte: np.ndarray, height: float):
    """(colour (n, 3), weight (n,)) of every fragment in one picture."""
    n = len(fr.tid)
    col = np.zeros((n, 3))
    wt = np.zeros(n)
    if n == 0:
        return col, wt
    _, _, d = F.view_axes(fit.angle)
    cos = fr.N @ d
    x, y, depth = F.to_view(fr.P, fit.angle)
    h, w = dm.zb.shape
    j = np.clip(((x - dm.x0) * dm.k).astype(np.int64), 0, w - 1)
    i = np.clip(((dm.ytop - y) * dm.k).astype(np.int64), 0, h - 1)
    zb = dm.zb[i, j]
    c = np.clip(np.abs(cos), COS_MIN, 1.0)
    tan = np.sqrt(1.0 - c * c) / c
    eps = 0.004 * height + 1.5 * tan / dm.k
    vis = (cos > COS_MIN) & ((depth <= zb + eps) | ~np.isfinite(zb))
    if not vis.any():
        return col, wt
    X, Y = fit.forward(fr.P[vis])
    v, inside = I.sample(rgb.astype(np.float64), X, Y)
    m, _ = I.sample(matte.astype(np.float64), X, Y)
    idx = np.nonzero(vis)[0]
    col[idx] = v
    wt[idx] = (cos[vis] ** 2) * np.clip(m, 0.0, 1.0) * inside
    return col, wt

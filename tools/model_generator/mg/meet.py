"""The pictures brought to meet on the model.

Drawn pictures of one character do not agree to the pixel: the side picture has a cuff's stripe a little higher than the front, a
three quarter picture is turned a little more than it says. Painted straight through, a stripe breaks where one picture gives way to the
next, buttons come twice, a badge is smeared. Here each picture may bend a little:

  1. the front and the back stay as they are; the three quarter pictures come next, then the side pictures
  2. for such a picture, every pixel the model shows there is looked up in the pictures already placed: what they would paint at that
     spot of the surface
  3. small patches of the picture are moved about, at most MOST of the height, until they show the same; patches beside each other move
     alike, a patch with nothing to go by follows its neighbours, and none moves without a reason
  4. the arms and the body bend each by themselves

The bend is only used to read the picture's colours; the shape stays. Nothing is set per picture. ASCII only.
"""
from __future__ import annotations

import math
from dataclasses import dataclass

import numpy as np

WORK = 320             # the figure's height in pixels where patches are compared
MOST = 0.035           # a patch moves at most this far (of the figure's height)
STEP = 8               # the patches' distance (work pixels)
PATCH = (14.0, 7.0)    # ... and their size (the blur's spread, work pixels): first wide, then finer
NEAR = 4               # the finer round looks this far about the wide one's place (work pixels)
CLIP = 60.0            # a pixel's difference counts up to this (0..255, the mean of three channels)
OTHER = 30.0           # ... and this where the moved patch leaves its part
UNIT = 4.0             # the differences against the two costs below: this much difference weighs one
STAY = 0.5             # what a move by MOST costs
ALIKE = 0.15           # what a patch pays for each work pixel (squared) away from its neighbours
ROUNDS = 30
GAIN = 0.05            # the pictures must differ by this share less, or the picture stays as it was


@dataclass
class Bend:
    """One picture's bend: for the body (0), the left (1) and the right arm (2) how far its colours are read beside their place."""
    step: tuple            # the patches' distance in the picture's pixels, across and down
    grids: dict            # kind: (rows, columns, 2) the move (x, y) in the picture's pixels
    gain: tuple = (0.0, 0.0)   # the pictures' mean difference before and after

    def move(self, X, Y, kind):
        from core import imgops as I
        X, Y = np.asarray(X, dtype=np.float64).copy(), np.asarray(Y, dtype=np.float64).copy()
        for k, g in self.grids.items():
            m = kind == k
            if m.any():
                fx = np.clip(X[m] / self.step[0], 0.0, g.shape[1] - 1.0)
                fy = np.clip(Y[m] / self.step[1], 0.0, g.shape[0] - 1.0)
                d, _ = I.sample(g, fx + 0.5, fy + 0.5)
                X[m] += d[:, 0]
                Y[m] += d[:, 1]
        return X, Y


def _smooth_pick(S, dx, dy, have, start):
    """The move of every patch: S (patches down, across, moves) its difference at every move."""
    ny, nx, _ = S.shape
    d = start.astype(np.float64).copy()
    far = (dx ** 2 + dy ** 2) / max(1.0, float((dx ** 2 + dy ** 2).max()))
    base = S / UNIT * have[..., None] + STAY * far[None, None]
    for _ in range(ROUNDS):
        num, cnt = np.zeros((ny, nx, 2)), np.zeros((ny, nx, 1))
        for ax, sh in ((0, 1), (0, -1), (1, 1), (1, -1)):
            q = np.roll(d, sh, axis=ax)
            ok = np.ones((ny, nx, 1))
            idx = [slice(None), slice(None)]
            idx[ax] = 0 if sh == 1 else -1
            ok[tuple(idx)] = 0.0
            num += q * ok
            cnt += ok
        mid = num / cnt
        E = base + ALIKE * cnt * ((dx[None, None] - mid[..., :1]) ** 2 + (dy[None, None] - mid[..., 1:]) ** 2)
        k = E.argmin(axis=2)
        n = np.stack([dx[k], dy[k]], axis=-1).astype(np.float64)
        # a patch without anything to compare is its neighbours' mean, not a whole pixel
        n = np.where(have[..., None] > 0.05, n, mid * 0.98)
        if np.abs(n - d).max() < 1e-3:
            break
        d = n
    return d


def _volume(A, V, R, M, moves, sigma, ys, xs):
    from core import imgops as I
    den = I.blur(M, sigma)
    S = np.zeros((len(ys), len(xs), len(moves)))
    for k, (dx, dy) in enumerate(moves):
        a = np.roll(A, (-dy, -dx), (0, 1))
        v = np.roll(V, (-dy, -dx), (0, 1))
        e = np.where(v, np.minimum(np.abs(a - R).mean(axis=2), CLIP), OTHER) * M
        S[:, :, k] = (I.blur(e, sigma) / np.maximum(den, 1e-6))[np.ix_(ys, xs)]
    return S, den[np.ix_(ys, xs)]


def bend_one(made, i, done, bends, own, log=print):
    """Picture i's Bend against the pictures `done`, or None when nothing is gained."""
    from core import fit as F
    from core import imgops as I
    from core import project as PR
    from mg import mesh as M
    p = made.pictures[i]
    sub = made.subject
    h, w = p.matte.shape
    tall = float(made.height) * p.fit.s
    f = WORK / tall
    W, Hh = max(16, int(round(w * f))), max(16, int(round(h * f)))
    fx, fy = W / float(w), Hh / float(h)
    P = sub.pos.reshape(-1, 3).astype(np.float64)
    X, Y = p.fit.forward(P)
    _, _, dep = F.to_view(P, p.fit.angle)
    tri, bary, _ = F.zbuffer((X * fx).reshape(-1, 3), (Y * fy).reshape(-1, 3), (dep - dep.min() + 1.0).reshape(-1, 3), W, Hh)
    on = tri >= 0
    if on.sum() < 200:
        return None
    t, b = tri[on], bary[on].astype(np.float64)
    pt = np.einsum("pk,pkc->pc", b, sub.pos[t].astype(np.float64))
    nr = np.einsum("pk,pkc->pc", b, sub.nor[t].astype(np.float64))
    nr /= np.maximum(np.linalg.norm(nr, axis=1, keepdims=True), 1e-9)
    n = len(t)
    fr = PR.Frags(0, W, Hh, t, np.arange(n), pt, nr, np.ones(n))
    tp = None if own is None else own[0]
    col, wt, best = np.zeros((n, 3)), np.zeros(n), np.zeros(n)
    for j in done:
        c, q, _, _ = M.look_up(sub, fr, made.pictures[j], made.evened[j], None if own is None else own[1][j], tp, () if own is None else own[2:],
                               bends[j])
        take = q > best                                     # the one that sees it most squarely
        col[take], best[take] = c[take], q[take]
    wt = best
    kind = np.zeros(n, dtype=np.int64) if own is None else M.limb_of(fr, tp)
    _, _, d = F.view_axes(p.fit.angle)
    mine = np.clip(nr @ d, 0.0, 1.0) >= M.COS_PAINT
    use = (wt > 0) & mine & (pt[:, 2] < M.HEAD * sub.height)
    if use.sum() < 100:
        return None
    A = I.resize(made.evened[i].astype(np.float64), W, Hh, smooth=True)
    A = np.stack([I.blur(A[..., k], 0.8) for k in range(3)], axis=-1)
    solid = I.resize(p.matte.astype(np.float64), W, Hh, smooth=True) > 0.9
    if own is not None and own[1][i] is not None:
        lab = own[1][i]
        near = lab[np.clip(((np.arange(Hh) + 0.5) / fy).astype(np.int64), 0, h - 1)][:, np.clip(((np.arange(W) + 0.5) / fx).astype(np.int64), 0, w - 1)]
        klass = np.where(near > 0, M._limb_table()[np.maximum(near, 0).astype(np.int64)], -1)
    else:
        klass = np.zeros((Hh, W), dtype=np.int64)
    most = int(math.ceil(MOST * WORK))
    wide = [(x, y) for y in range(-most, most + 1) for x in range(-most, most + 1) if x * x + y * y <= most * most]
    ys, xs = np.arange(0, Hh, STEP), np.arange(0, W, STEP)
    grids, was, now, cnt = {}, 0.0, 0.0, 0.0
    img = lambda q, fill=0.0: _put(on, q, fill)                  # noqa: E731
    for k in (0, 1, 2):
        u = use & (kind == k)
        if u.sum() < 60:
            continue
        Mk = img(np.where(u, np.clip(wt, 0.0, 1.0), 0.0))
        R = np.stack([img(np.where(u, col[:, q], 0.0)) for q in range(3)], axis=-1)
        sm = I.blur((Mk > 0).astype(np.float64), 0.8)
        R = np.stack([I.blur(R[..., q] * (Mk > 0), 0.8) / np.maximum(sm, 1e-6) for q in range(3)], axis=-1)
        V = solid & (klass == k)
        start = np.zeros((len(ys), len(xs), 2))
        S, have = _volume(A, V, R, Mk, wide, PATCH[0], ys, xs)
        mv = np.array(wide)
        start = _smooth_pick(S, mv[:, 0].astype(np.float64), mv[:, 1].astype(np.float64), np.clip(have / 0.1, 0.0, 1.0), start)
        # finer: the same differences in smaller patches, near where the wide ones went
        S, have = _volume(A, V, R, Mk, wide, PATCH[1], ys, xs)
        off = (mv[None, None, :, 0] - start[..., :1]) ** 2 + (mv[None, None, :, 1] - start[..., 1:]) ** 2
        S = S + np.where(off > NEAR * NEAR, CLIP, 0.0)
        g = _smooth_pick(S, mv[:, 0].astype(np.float64), mv[:, 1].astype(np.float64), np.clip(have / 0.1, 0.0, 1.0), start)
        for a in (0, 1):
            g[..., a] = I.blur(np.pad(g[..., a], 3, mode="edge"), 0.8)[3:-3, 3:-3]
        # what it gained, on the pixels compared
        yy, xx = np.nonzero(Mk > 0)
        dd, _ = I.sample(g, xx / float(STEP) + 0.5, yy / float(STEP) + 0.5)
        e = []
        for mx, my in ((0.0, 0.0), (dd[:, 0], dd[:, 1])):
            a, _ = I.sample(A, xx + 0.5 + mx, yy + 0.5 + my)
            r_, c_ = np.clip((yy + 0.5 + my).astype(np.int64), 0, Hh - 1), np.clip((xx + 0.5 + mx).astype(np.int64), 0, W - 1)
            e.append(float((np.where(V[r_, c_], np.minimum(np.abs(a - R[yy, xx]).mean(axis=1), CLIP), OTHER) * Mk[yy, xx]).sum()))
        size = float(Mk.sum())
        if e[1] > (1.0 - GAIN) * e[0]:
            was, now, cnt = was + e[0], now + e[0], cnt + size
            continue
        grids[k] = g / np.array([fx, fy])
        was, now, cnt = was + e[0], now + e[1], cnt + size
    if not grids:
        return None
    return Bend((STEP / fx, STEP / fy), grids, (was / max(cnt, 1e-9), now / max(cnt, 1e-9)))


def _put(on, q, fill):
    out = np.full(on.shape, fill, dtype=np.float64)
    out[on] = q
    return out


def order(views) -> list:
    """The pictures in the order they are placed: front and back, then those nearest to them, the sides last."""
    off = [min(v.angle % 180.0, 180.0 - v.angle % 180.0) for v in views]
    return sorted(range(len(views)), key=lambda i: (round(off[i]), i))


def bends(made, views, log=print):
    """A Bend (or None) per picture, for mesh.paint."""
    from mg import paths
    paths.bmpgen()
    own = None if made.own is None else (np.asarray(made.own[0])[made.faces],) + tuple(made.own[1:])
    out, done, said = [None] * len(views), [], []
    for i in order(views):
        square = min(views[i].angle % 180.0, 180.0 - views[i].angle % 180.0) < 15.0
        if done and not square:
            out[i] = bend_one(made, i, done, out, own, log)
            if out[i] is not None:
                most = max(float(np.abs(g).max()) for g in out[i].grids.values())
                said.append("%s by up to %.1f px (differs by %.1f, was %.1f)" % (views[i].label, most, out[i].gain[1], out[i].gain[0]))
        done.append(i)
    log("  pictures brought to meet: %s" % ("; ".join(said) or "none had to bend"))
    return out

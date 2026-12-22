"""The body from the views: silhouette carving (the visual hull), then a surface.

The frame is the standing character's: Z up, facing -Y, his left on +X (the BMP generator's working frame). A view at angle a
sees him orthographically: its picture's x is P . (cos a, sin a, 0), its y is Z. Every view is scaled so the figure is
VOXELS tall, its feet (the bottom of the figure) on z = 0 and its top on z = VOXELS, and centred on its own middle line
(views.measure) plus a shift of its own.

  1. ALIGN   the shifts are searched on a grid half as fine: each view's shift in turn (the biggest view stays put), over
             +-SHIFT of the height in half voxel steps, keeping the shift that makes the carved body's outline agree best
             with every view's (the mean overlap); three rounds, then one round of finer steps on the full grid.
  2. CARVE   a voxel is inside when it falls inside every view's figure: the occupancy is the least of the views' alphas there
             (sampled smoothly from a copy of each figure at three samples a voxel) minus one half, so the surface passes
             between voxels where the outline does. Two views from opposite sides (front and back) see one outline mirrored,
             so they count as one: the greater of their alphas (groups()), and a cut-out mistake in one of them carves nothing. Only the piece joined to the body's middle is kept (pieces apart from it
             are a mismatch of the views, not part of him).
  3. SURFACE surface nets: one point in every cell the surface crosses, at the mean of where the occupancy crosses zero along
             the cell's edges, and a quad (two triangles) across every edge that crosses it, facing out.
  4. SMOOTH  Taubin smoothing (a shrinking step and an inflating step in turn), which takes the voxel steps off and keeps
             the volume.

What it cannot do: a visual hull is the largest body that fits every outline, so a hollow that no view sees through stays
filled: the space under the arms when they hang against the body, between the legs where every view shows them
overlapping, the inside of a coat's flare, an eye socket, the chest between two arms held in front of it. More views,
from more sides (the three quarter views most), carve away more of it.
numpy only. ASCII only.
"""
from __future__ import annotations

import math
from dataclasses import dataclass, field

import numpy as np

from mg import paths

paths.bmpgen()
from core import imgops as I  # noqa: E402

VOXELS = 160          # the body's height in voxels
SHIFT = 0.08          # how far a view's middle line may be moved, as a share of the height
SUPER = 3             # samples of a figure's alpha per voxel
HEAD_Z = 0.86         # the head band starts this far up the body ...
MEND = 2              # rounds of the outline mend (mend_outlines(); 0: off)
HEAD_SMOOTH = 1.0     # ... and is smoothed this much of the rest's (1: alike); less keeps a nose's or a chin's point


@dataclass
class Carved:
    verts: np.ndarray            # (n, 3) in voxel units: feet on z = 0, VOXELS tall
    faces: np.ndarray            # (m, 3) counter-clockwise seen from outside
    voxels: int
    shifts: list                 # per view, the shift of its middle line in its crop's pixels
    k: list                      # per view, crop pixels per voxel
    overlap: list                # per view, the carved outline against the figure's (intersection over union, voxel grid)
    dropped: float = 0.0         # the share of the carved volume in pieces apart from the body (left out)
    notes: list = field(default_factory=list)
    occupancy: np.ndarray | None = None   # (nx, ny, nz) the occupancy (inside > 0), voxel (i, j, k) centred at (i - R + .5, j - R + .5, k + .5)
    votes: np.ndarray | None = None   # (nx, ny, nz) how many lines of sight have the voxel inside
    R: int = 0
    groups: int = 0
    smooth: int = 12
    legs: list | None = None     # depth.py: [(points, triangles)] of legs that stand in a long coat as pieces of their own, in the pictures' voxels
    depths: dict | None = None   # body.arm_depths: per arm (front's y, back's y) at each height of its seam, in the pictures' voxels
    hands: dict | None = None    # hand.fit: the built hands per side, in the pictures' voxels like the seams
    worn: dict | None = None     # worn.find: a thing on the back (a tank, a pack), in the pictures' voxels
    apart: tuple | None = None   # part_legs: (heights, the line's x at each) where the legs touch between two gaps and were cut apart
    seams: list | None = None    # body.arm_seams: per arm (lowest height, height past the last, the line's x at each, backdrop shown, side, outward,
                                 # {"front", "back": the line as that picture shows it, "depth": where one gives way to the other})


WALL = 1.25           # close_seams: the seam's walls are the points this near its line (voxels) ...
BLEND = 2.75          # ... and the surface beside them follows up to here
LAP_ARM = 0.5         # the arm's wall goes this far past the line, over the body
LAP_BODY = 1.8        # the body's wall goes this far past it, into the arm ...
TUCK = 1.2            # ... and this much under the arm's surface, so it is hidden until the arm swings away


def seam_x(seam, y, z):
    """Where an arm's seam lies across (x) at depth y and height z: the front picture's line before the arm's back (or front, when the
    body's things hang before it), the back picture's behind it."""
    low, hi = seam[0], seam[1]
    h = np.arange(low, hi) + 0.5
    if len(seam) < 7:
        return np.interp(z, h, seam[2])
    f, b = np.interp(z, h, seam[6]["front"]), np.interp(z, h, seam[6]["back"])
    return np.where(y < np.interp(z, h, seam[6]["depth"]), f, b)


def seam_line(seam, angle):
    """The line's x per height as the picture at `angle` (the front, 0, or the back, 180) shows it."""
    return seam[2] if len(seam) < 7 else seam[6]["front" if round(angle) % 360 == 0 else "back"]


def seam_gap(c, seams, unwarp=None) -> np.ndarray:
    """The voxels left out along the seams: each arm's own that meet the other side by a face, an edge or a corner (the surface joins
    voxels that meet at any of them). Above a seam's top arm and body are one."""
    P = centres(c)
    if unwarp is not None:
        P = unwarp(P.reshape(-1, 3)).reshape(P.shape)
    gap = np.zeros(P.shape[:3], dtype=bool)
    nz = gap.shape[2]
    for seam in seams or []:
        low, hi, sg = seam[0], seam[1], seam[5]
        arm = np.zeros(gap.shape, dtype=bool)
        Q = P[:, :, low:hi]
        arm[:, :, low:hi] = sg * (Q[..., 0] - seam_x(seam, Q[..., 1], Q[..., 2])) > 0
        touch = ~arm
        if hi < nz:
            touch[:, :, hi] = touch[:, :, hi - 1]
        for ax in (0, 1, 2):
            touch = touch | np.roll(touch, 1, axis=ax) | np.roll(touch, -1, axis=ax)
        gap |= arm & touch
    return gap


ARM, RING, HAND = (1, 2), (3, 4), (5, 6)     # seam_limbs: the left's and the right's: the arm, the armpit's ring, a built hand


def seam_limbs(c) -> np.ndarray:
    """A number per point of the full surface: 0 the body, else that arm (ARM) or the points right above its top (RING). Below a seam's
    top the cut leaves every arm a piece of the surface of its own; a piece is the arm when it lies outside the seam's line."""
    V, F = c.verts, c.faces
    un = getattr(c, "unwarp", None)
    if un is not None:
        V = un(V)
    out = np.zeros(len(V), dtype=np.int8)
    for seam in c.seams or []:
        low, hi, side, sg = seam[0], seam[1], "LR".index(seam[4]), seam[5]
        under = V[:, 2] < hi - 1.0
        T = F[under[F].all(axis=1)]
        lab = np.arange(len(V))
        while True:
            new = lab.copy()
            least = lab[T].min(axis=1)
            for q in range(3):
                np.minimum.at(new, T[:, q], least)
            new = new[new]
            if (new == lab).all():
                break
            lab = new
        zone = under & (V[:, 2] >= low - 0.5)
        d = sg * (V[:, 0] - seam_x(seam, V[:, 1], V[:, 2]))
        weigh = np.bincount(lab[zone], np.clip(d[zone], -6.0, 6.0), minlength=len(V))
        arm = under & (weigh[lab] > 0.0)
        out[arm] = ARM[side]
        near = arm[F].any(axis=1)
        ring = np.zeros(len(V), dtype=bool)
        ring[F[near].reshape(-1)] = True
        out[ring & ~arm & (out == 0)] = RING[side]
    return out


def close_seams(verts: np.ndarray, seams) -> np.ndarray:
    """The two sides of each arm's seam laid over each other where the pictures show no gap (a sleeve against the chest): the
    body's side goes on under the sleeve, the sleeve ends a little over the body, like a sleeve sewn over a vest. They stay two
    surfaces joined at the shoulder only, so the arm moves freely, and nothing is seen between them at rest."""
    V = verts.copy()
    for seam in seams or []:
        low, hi, line, shown, _, sg = seam[:6]
        h = np.arange(low, hi) + 0.5
        shut = np.convolve(np.pad((~np.asarray(shown)).astype(np.float64), 2, mode="edge"), np.ones(5) / 5.0, mode="valid")
        z = V[:, 2].copy()
        on = (z > low) & (z < hi + 1.0)
        x0 = seam_x(seam, V[:, 1], z)
        t = np.interp(z, h, shut) * np.clip(hi + 1.0 - z, 0.0, 1.0)
        d = sg * (V[:, 0] - x0)                                  # > 0 on the arm's side
        r = np.abs(d)
        near = on & (r < BLEND)
        if not near.any():
            continue
        # the middle of the cut's depth at every height
        b = np.clip(np.floor(z).astype(np.int64) - low, 0, hi - low)
        lo_, hi_ = np.full(hi - low + 1, np.inf), np.full(hi - low + 1, -np.inf)
        w = near & (r < WALL)
        np.minimum.at(lo_, b[w], V[w, 1])
        np.maximum.at(hi_, b[w], V[w, 1])
        have = np.isfinite(lo_)
        if not have.any():
            continue
        mid = np.interp(np.arange(len(lo_)), np.nonzero(have)[0], 0.5 * (lo_[have] + hi_[have]))[b]
        f = np.clip((BLEND - r) / (BLEND - WALL), 0.0, 1.0)      # 1 at the wall, 0 where the surface is left alone
        edge = np.where(d > 0, BLEND, -BLEND)
        to = np.where(r <= WALL, 0.0, edge * (1.0 - f)) + f * np.where(d > 0, -LAP_ARM, LAP_BODY)
        V[near, 0] = (x0 + sg * (d + t * (to - d)))[near]
        under = near & (d <= 0)
        y = V[:, 1] - mid
        V[under, 1] = (V[:, 1] - t * f * np.sign(y) * np.minimum(TUCK, 0.6 * np.abs(y)))[under]
    return V


# ---- sampling the views -------------------------------------------------------------------------------------------------------
class _Sampler:
    """One view at one grid size: its alpha at SUPER samples a voxel, and its outline at one bin a voxel (for the overlap)."""

    def __init__(self, v, vox: int):
        self.v = v
        self.k = v.height_px / float(vox)                   # crop pixels per voxel
        h, w = v.alpha.shape
        f = SUPER / self.k
        nw, nh = max(2, int(round(w * f))), max(2, int(round(h * f)))
        self.fx, self.fy = nw / float(w), nh / float(h)
        self.a = I.resize(v.alpha, nw, nh, smooth=True).astype(np.float64)
        bw, bh = max(2, int(round(w / self.k))), max(2, int(round(h / self.k)))
        self.bx, self.by = bw / float(w), bh / float(h)
        self.bins = I.resize(v.alpha, bw, bh, smooth=True) > 0.5
        a = math.radians(v.angle)
        self.c, self.s = math.cos(a), math.sin(a)

    def xview(self, X, Y):
        return X * self.c + Y * self.s

    def cols(self, xv, shift_px):
        return self.v.mid + shift_px + xv * self.k

    def rows(self, Z):
        return self.v.bottom - Z * self.k

    def alpha(self, xv, Z, shift_px):
        val, _ = I.sample(self.a, self.cols(xv, shift_px) * self.fx, self.rows(Z) * self.fy, fill=0.0)
        return val

    def overlap(self, xv, Z, shift_px):
        """The outline of these points against the figure's, at one bin a voxel: intersection over union."""
        bh, bw = self.bins.shape
        u = np.floor(self.cols(xv, shift_px) * self.bx).astype(np.int64)
        r = np.floor(self.rows(Z) * self.by).astype(np.int64)
        ok = (u >= 0) & (u < bw) & (r >= 0) & (r < bh)
        proj = np.zeros(bh * bw, dtype=bool)
        proj[r[ok] * bw + u[ok]] = True
        proj = proj.reshape(bh, bw)
        un = (proj | self.bins).sum()
        return float((proj & self.bins).sum()) / float(un) if un else 0.0


def _grid(vox: int, R: int):
    xs = np.arange(-R, R) + 0.5
    zs = np.arange(vox) + 0.5
    X, Y, Z = np.meshgrid(xs, xs, zs, indexing="ij")
    return X.ravel(), Y.ravel(), Z.ravel(), (2 * R, 2 * R, vox)


def _half_width(views, vox: int) -> float:
    r = 0.0
    for v in views:
        k = v.height_px / float(vox)
        xs = np.nonzero((v.alpha > 0.5).any(axis=0))[0]
        r = max(r, (xs.max() + 1 - v.mid) / k, (v.mid - xs.min()) / k)
    return r


def groups(views) -> list:
    """The views in groups of one line of sight: a view and the one from the opposite side (front and back, front-right and
    back-left ...) see one outline, mirrored. Inside a group a point counts as inside when ANY of its views has it inside, so a
    cut-out mistake in one view (a dark garment taken for a dark backdrop) does not carve through the body; across groups it
    must be inside every group."""
    out = {}
    for i, v in enumerate(views):
        out.setdefault(int(round(v.angle)) % 180, []).append(i)
    return list(out.values())


# ---- 1. align ---------------------------------------------------------------------------------------------------------------
def _search(views, vox, R, start, steps, rounds, log):
    """Coordinate search of the views' shifts (crop pixels) on a grid `vox` tall. steps: candidate offsets in voxels."""
    X, Y, Z, _ = _grid(vox, R)
    sm = [_Sampler(v, vox) for v in views]
    xv = [s.xview(X, Y) for s in sm]
    cand = [[st + d * s.k for d in steps] for st, s in zip(start, sm)]
    inside = [np.stack([s.alpha(x, Z, c) > 0.5 for c in cs]) for s, x, cs in zip(sm, xv, cand)]
    zero = int(np.argmin(np.abs(np.asarray(steps))))
    pick = [zero] * len(views)
    ref = int(np.argmax([float((v.alpha > 0.5).sum()) / (v.height_px ** 2) for v in views]))

    def score(sel):
        hull = np.ones(len(X), dtype=bool)
        for members in groups(views):
            seen = np.zeros(len(X), dtype=bool)
            for i in members:
                seen |= inside[i][sel[i]]
            hull &= seen
        if not hull.any():
            return 0.0, [0.0] * len(views)
        ov = [s.overlap(x[hull], Z[hull], cand[i][sel[i]]) for i, (s, x) in enumerate(zip(sm, xv))]
        return float(np.mean(ov)), ov

    best, ov = score(pick)
    for rd in range(rounds):
        moved = False
        for i in range(len(views)):
            if i == ref:
                continue
            for j in range(len(steps)):
                if j == pick[i]:
                    continue
                trial = list(pick)
                trial[i] = j
                sc, o = score(trial)
                if sc > best + 1e-6:
                    best, ov, pick, moved = sc, o, trial, True
        if not moved:
            break
    return [cand[i][pick[i]] for i in range(len(views))], best, ov


# ---- 2. carve ---------------------------------------------------------------------------------------------------------------
def _flood(inside: np.ndarray, seed) -> np.ndarray:
    """The voxels of `inside` joined to `seed` (six neighbours)."""
    reach = np.zeros_like(inside)
    reach[seed] = True
    n = 1
    while True:
        for _ in range(6):
            g = reach.copy()
            g[1:] |= reach[:-1]
            g[:-1] |= reach[1:]
            g[:, 1:] |= reach[:, :-1]
            g[:, :-1] |= reach[:, 1:]
            g[:, :, 1:] |= reach[:, :, :-1]
            g[:, :, :-1] |= reach[:, :, 1:]
            reach = g & inside
        m = int(reach.sum())
        if m == n:
            return reach
        n = m


def mend_outlines(F, views, voxels, R, shifts, rounds=MEND):
    """Small sharp parts every outline shows but the carving loses (a nose's tip, a chin, a boot's toe): where a picture's
    figure covers a line of sight and no voxel on it is inside, the voxel on it next to the body whose occupancy is the
    highest (the nearest to inside) is put back, a layer a round. The picture's outline is then the carving's there."""
    X, Y, Z, shape = _grid(voxels, R)
    sm = [_Sampler(v, voxels) for v in views]
    bins = []
    for s, sh in zip(sm, shifts):
        bh, bw = s.bins.shape
        u = np.floor(s.cols(s.xview(X, Y), sh) * s.bx).astype(np.int64)
        r = np.floor(s.rows(Z) * s.by).astype(np.int64)
        ok = (u >= 0) & (u < bw) & (r >= 0) & (r < bh)
        bins.append((np.where(ok, r * bw + u, -1), s.bins.reshape(-1)))
    Ff = F.reshape(-1).copy()
    added = 0
    for _ in range(rounds):
        ins = (Ff > 0).reshape(shape)
        near = ins.copy()
        near[1:] |= ins[:-1]
        near[:-1] |= ins[1:]
        near[:, 1:] |= ins[:, :-1]
        near[:, :-1] |= ins[:, 1:]
        near[:, :, 1:] |= ins[:, :, :-1]
        near[:, :, :-1] |= ins[:, :, 1:]
        near = (near & ~ins).reshape(-1)
        flat = ins.reshape(-1)
        put = np.zeros(len(Ff), dtype=bool)
        for b, fig in bins:
            ok = b >= 0
            have = np.bincount(b[flat & ok], minlength=len(fig)) > 0
            miss = fig & ~have
            cand = np.nonzero(near & ok & miss[np.maximum(b, 0)])[0]
            if not len(cand):
                continue
            order = np.lexsort((-Ff[cand], b[cand]))
            cb = b[cand][order]
            first = np.ones(len(order), dtype=bool)
            first[1:] = cb[1:] != cb[:-1]
            put[cand[order][first]] = True
        n = int(put.sum())
        if not n:
            break
        Ff[put] = np.maximum(Ff[put], 0.05)
        added += n
    return Ff.reshape(shape), added


# ---- 3. surface ---------------------------------------------------------------------------------------------------------------
def surface_nets(F: np.ndarray, lo):
    """F (nx, ny, nz) sampled at voxel centres (lo + index + 0.5), inside where F > 0. Returns (verts (n, 3), faces (m, 3))."""
    Fp = np.pad(F.astype(np.float32), 1, constant_values=-0.5)
    ins = Fp > 0
    nx, ny, nz = F.shape
    cs = (nx + 1, ny + 1, nz + 1)
    ncell = cs[0] * cs[1] * cs[2]
    ids, pts, edges = [], [], []
    for ax in range(3):
        a = [slice(None)] * 3
        b = [slice(None)] * 3
        a[ax] = slice(0, -1)
        b[ax] = slice(1, None)
        ex = ins[tuple(a)] != ins[tuple(b)]
        i, j, k = np.nonzero(ex)
        f0 = Fp[tuple(a)][i, j, k].astype(np.float64)
        f1 = Fp[tuple(b)][i, j, k].astype(np.float64)
        p = np.stack([i, j, k], axis=1).astype(np.float64)
        p[:, ax] += f0 / (f0 - f1)
        others = [d for d in range(3) if d != ax]
        for d0 in (0, 1):
            for d1 in (0, 1):
                c = np.stack([i, j, k], axis=1)
                c[:, others[0]] -= d0
                c[:, others[1]] -= d1
                ok = (c >= 0).all(axis=1) & (c[:, 0] < cs[0]) & (c[:, 1] < cs[1]) & (c[:, 2] < cs[2])
                ids.append((c[ok, 0] * cs[1] + c[ok, 1]) * cs[2] + c[ok, 2])
                pts.append(p[ok])
        edges.append((ax, i, j, k, ins[tuple(a)][i, j, k]))
    ids = np.concatenate(ids)
    pts = np.concatenate(pts)
    uniq, inv = np.unique(ids, return_inverse=True)
    inv = inv.reshape(-1)
    cnt = np.bincount(inv, minlength=len(uniq)).astype(np.float64)
    verts = np.stack([np.bincount(inv, weights=pts[:, c], minlength=len(uniq)) for c in range(3)], axis=1) / cnt[:, None]
    verts += np.asarray(lo, dtype=np.float64) - 0.5
    del ncell

    def vid(i, j, k):
        flat = (i * cs[1] + j) * cs[2] + k
        pos = np.searchsorted(uniq, flat)
        pos = np.minimum(pos, len(uniq) - 1)
        return np.where(uniq[pos] == flat, pos, -1)

    quads = []
    for ax, i, j, k, inner in edges:
        if ax == 0:
            q = np.stack([vid(i, j - 1, k - 1), vid(i, j, k - 1), vid(i, j, k), vid(i, j - 1, k)], axis=1)
        elif ax == 1:
            q = np.stack([vid(i - 1, j, k - 1), vid(i - 1, j, k), vid(i, j, k), vid(i, j, k - 1)], axis=1)
        else:
            q = np.stack([vid(i - 1, j - 1, k), vid(i, j - 1, k), vid(i, j, k), vid(i - 1, j, k)], axis=1)
        q[~inner] = q[~inner][:, ::-1]
        quads.append(q)
    q = np.concatenate(quads)
    q = q[(q >= 0).all(axis=1)]
    P = verts[q]
    short = np.linalg.norm(P[:, 0] - P[:, 2], axis=1) <= np.linalg.norm(P[:, 1] - P[:, 3], axis=1)
    t1 = np.where(short[:, None], q[:, [0, 1, 2]], q[:, [0, 1, 3]])
    t2 = np.where(short[:, None], q[:, [0, 2, 3]], q[:, [1, 2, 3]])
    return verts, np.concatenate([t1, t2])

LEGS_LOW, LEGS_TOP = 0.05, 0.5          # part_legs: the legs are looked at between these shares of the height ...
LEGS_NEAR = 0.06                        # ... a gap belongs to the line between them when it is this near it (of the height)


def part_legs(F, voxels):
    """Knees or thighs that touch in the picture, with a gap shown above and below them, are two legs: (heights, the line between the legs at
    each) of the touching rows, or None. Seen from the front, on the carving. A coat or a robe has no gap above its hem: nothing there."""
    R = F.shape[0] / 2.0
    seen = (F > 0).any(axis=1)
    gaps = {}
    for k in range(int(LEGS_LOW * voxels), int(LEGS_TOP * voxels)):
        on = np.nonzero(seen[:, k])[0]
        cut = np.nonzero(np.diff(on) > 1)[0]
        gaps[k] = [0.5 * (on[i] + on[i + 1]) - R + 0.5 for i in cut]
    shins = [min(g, key=lambda x: abs(x)) for k, g in gaps.items() if g and k < 0.25 * voxels]
    if len(shins) < 0.1 * voxels:
        return None
    x0 = float(np.median(shins))
    at = {k: min(g, key=lambda x: abs(x - x0)) for k, g in gaps.items() if g}
    at = {k: x for k, x in at.items() if abs(x - x0) < LEGS_NEAR * voxels}
    if not at:
        return None
    rows = np.asarray([k for k in range(min(at), max(at)) if k not in at], dtype=np.int64)
    if not len(rows):
        return None
    return rows, np.interp(rows, sorted(at), [at[k] for k in sorted(at)])


def legs_gap(c) -> np.ndarray | None:
    """The voxels left out between legs that touch (c.apart): two wide, so the two sides never meet."""
    if not getattr(c, "apart", None):
        return None
    P = centres(c)
    un = getattr(c, "unwarp", None)
    if un is not None:
        P = un(P.reshape(-1, 3)).reshape(P.shape)
    gap = np.zeros(P.shape[:3], dtype=bool)
    for k, x in zip(*c.apart):
        gap[:, :, k] = np.abs(P[:, :, k, 0] - x) <= 1.0
    return gap


def close_legs(V, c):
    """The two walls of that cut laid side by side again: the legs touch as in the picture and are still two."""
    if not getattr(c, "apart", None):
        return V
    rows, line = c.apart
    un, V = getattr(c, "unwarp", None), np.asarray(V, dtype=np.float64).copy()
    if un is not None:
        V = un(V)
    d = V[:, 0] - np.interp(V[:, 2], rows + 0.5, line)
    on = (V[:, 2] > rows[0] + 0.5) & (V[:, 2] < rows[-1] + 0.5) & (np.abs(d) < BLEND)
    pull = np.clip((BLEND - np.abs(d)) / (BLEND - WALL), 0.0, 1.0)
    V[on, 0] -= (np.sign(d) * pull * np.maximum(np.abs(d) - 0.03, 0.0))[on]
    return V if un is None else un.forward(V)


def manifold(F: np.ndarray, rounds: int = 6, shut=None) -> np.ndarray:
    """The occupancy with every pinch filled: two inside voxels that touch only along an edge (the other two round that edge
    outside) or only at a corner make the surface touch itself there (an edge of four triangles). The outside voxels of such
    a place are put inside (just), until none is left. shut: voxels that stay outside whatever happens (the cut between an arm and the
    body); a pinch beside them loses one of its two voxels instead."""
    F = F.copy()
    if shut is not None:
        F[shut] = np.minimum(F[shut], -0.25)
        rounds *= 3
    for _ in range(rounds):
        ins = F > 0
        add = np.zeros_like(ins)
        less = np.zeros_like(ins)
        for ax in range(3):
            a0, a1 = [d for d in range(3) if d != ax]

            def sl(i, j):
                s_ = [slice(None)] * 3
                s_[a0] = slice(i, ins.shape[a0] - 1 + i)
                s_[a1] = slice(j, ins.shape[a1] - 1 + j)
                return tuple(s_)
            p00, p11, p01, p10 = ins[sl(0, 0)], ins[sl(1, 1)], ins[sl(0, 1)], ins[sl(1, 0)]
            d1 = p00 & p11 & ~p01 & ~p10
            d2 = p01 & p10 & ~p00 & ~p11
            if shut is not None:
                k1, k2 = d1 & (shut[sl(0, 1)] | shut[sl(1, 0)]), d2 & (shut[sl(0, 0)] | shut[sl(1, 1)])
                less[sl(0, 0)] |= k1
                less[sl(0, 1)] |= k2
                d1, d2 = d1 & ~k1, d2 & ~k2
            add[sl(0, 1)] |= d1
            add[sl(1, 0)] |= d1
            add[sl(0, 0)] |= d2
            add[sl(1, 1)] |= d2
        # corners: two voxels of a 2 x 2 x 2 cell at opposite corners with nothing else inside the cell
        c = [[[ins[i:ins.shape[0] - 1 + i, j:ins.shape[1] - 1 + j, k:ins.shape[2] - 1 + k] for k in (0, 1)] for j in (0, 1)]
             for i in (0, 1)]
        total = sum(c[i][j][k].astype(np.int8) for i in (0, 1) for j in (0, 1) for k in (0, 1))
        for i in (0, 1):
            for j in (0, 1):
                for k in (0, 1):
                    lone = c[i][j][k] & c[1 - i][1 - j][1 - k] & (total == 2)
                    if shut is not None and lone.any():
                        at = lambda i_, j_, k_: (slice(i_, ins.shape[0] - 1 + i_), slice(j_, ins.shape[1] - 1 + j_), slice(k_, ins.shape[2] - 1 + k_))  # noqa: E731
                        no = lone & (shut[at(i, 1 - j, k)] | shut[at(1 - i, 1 - j, k)])
                        if i == 0:                      # each such pair is met twice, once from either end
                            less[at(i, j, k)] |= no
                        lone = lone & ~no
                    if lone.any():
                        add[i:ins.shape[0] - 1 + i, 1 - j:ins.shape[1] - j, k:ins.shape[2] - 1 + k] |= lone
                        add[1 - i:ins.shape[0] - i, 1 - j:ins.shape[1] - j, k:ins.shape[2] - 1 + k] |= lone
        add &= ~ins
        if shut is not None:
            add &= ~shut
        if not add.any() and not less.any():
            break
        F[add] = 0.05
        if shut is not None:
            F[less] = -0.05
            shut = shut | less
    return F


def _edges(faces: np.ndarray) -> np.ndarray:
    e = np.concatenate([faces[:, [0, 1]], faces[:, [1, 2]], faces[:, [2, 0]]])
    e.sort(axis=1)
    return np.unique(e, axis=0)


def taubin(verts: np.ndarray, faces: np.ndarray, rounds: int = 12, lam: float = 0.5, mu: float = -0.53, weight=None) -> np.ndarray:
    """Taubin smoothing: each round a step toward the neighbours' mean (lam) and one back out (mu), so the volume stays.
    weight (n,): how much of each step a point takes (1 everywhere by default)."""
    V = verts.astype(np.float64).copy()
    e = _edges(faces)
    n = len(V)
    deg = np.bincount(e[:, 0], minlength=n) + np.bincount(e[:, 1], minlength=n)
    deg = np.maximum(deg, 1).astype(np.float64)
    for _ in range(rounds):
        for w in (lam, mu):
            L = np.empty_like(V)
            for c in range(3):
                L[:, c] = (np.bincount(e[:, 0], weights=V[e[:, 1], c], minlength=n)
                           + np.bincount(e[:, 1], weights=V[e[:, 0], c], minlength=n)) / deg - V[:, c]
            V += w * L if weight is None else (w * weight)[:, None] * L
    return V


def _smooth_weight(verts, voxels):
    return np.where(verts[:, 2] >= HEAD_Z * voxels, HEAD_SMOOTH, 1.0) if HEAD_SMOOTH != 1.0 else None


# ---- the whole carving ---------------------------------------------------------------------------------------------------------
def carve(views: list, voxels: int = VOXELS, align: bool = True, smooth: int = 12, log=print, guess=None) -> Carved:
    """guess(R): for pictures of one line of sight, the body the outlines are cut from (mg/depth.py), soft, on the grid of half width R."""
    if not views:
        raise ValueError("no views to carve")
    if len(groups(views)) < 2 and guess is None:
        raise ValueError("carving needs two lines of sight at least (the front and the back are one): add a side or a three "
                         "quarter view (given: %s)" % ", ".join(v.label for v in views))
    voxels = int(max(40, min(400, voxels)))
    notes = []
    R = int(math.ceil(_half_width(views, voxels) + SHIFT * voxels + 2))
    shifts = [0.0] * len(views)
    if align and len(views) > 1:
        half = max(20, voxels // 2)
        rc = int(math.ceil(R * half / float(voxels)))
        steps = list(np.arange(-SHIFT * half, SHIFT * half + 1e-9, 0.5))
        shifts, sc, ov = _search(views, half, rc, shifts, steps, 3, log)
        log("align: middle lines moved %s px, outlines agree %.3f (grid %d tall)"
            % (", ".join("%+.1f" % s for s in shifts), sc, half))
        shifts, sc, ov = _search(views, voxels, R, shifts, [-1.0, -0.5, 0.0, 0.5, 1.0], 1, log)
        log("align: finer, moved %s px, outlines agree %.3f" % (", ".join("%+.1f" % s for s in shifts), sc))
    X, Y, Z, shape = _grid(voxels, R)
    sm = [_Sampler(v, voxels) for v in views]
    F = np.full(len(X), np.inf)
    votes = np.zeros(len(X), dtype=np.int8)
    gr = groups(views)
    for members in gr:
        G = np.zeros(len(X))
        for i in members:
            G = np.maximum(G, sm[i].alpha(sm[i].xview(X, Y), Z, shifts[i]))
        F = np.minimum(F, G)
        votes += (G > 0.5).astype(np.int8)
    if guess is not None:
        F = np.minimum(F, guess(R).ravel())
    F = (F - 0.5).reshape(shape)
    votes = votes.reshape(shape)
    inside = F > 0
    total = int(inside.sum())
    if total == 0:
        raise ValueError("the views have no body in common: their sides are likely wrong (say them with --views)")
    # the seed: the inside voxel nearest the middle of the body, at 55% of its height
    ii, jj, kk = np.nonzero(inside)
    d = (ii - R + 0.5) ** 2 + (jj - R + 0.5) ** 2 + ((kk + 0.5 - 0.55 * voxels) * 0.5) ** 2
    s0 = int(np.argmin(d))
    body = _flood(inside, (ii[s0], jj[s0], kk[s0]))
    kept = int(body.sum())
    dropped = 1.0 - kept / float(total)
    if dropped > 0.001:
        notes.append("%.1f%% of the carved volume lay apart from the body and was left out" % (100 * dropped))
    F = np.where(body, F, np.minimum(F, -0.5))
    if MEND:
        F, nm = mend_outlines(F, views, voxels, R, shifts, MEND)
        if nm:
            notes.append("%d voxels put back where a picture's outline had lost its line of sight (a nose's or a toe's tip)" % nm)
            log("mend: %d voxels put back on lines of sight a picture's outline has and the carving had lost" % nm)
    apart = part_legs(F, voxels)
    c = Carved(None, None, voxels, list(shifts), [s.k for s in sm], [], dropped, notes)
    c.occupancy, c.R, c.apart = F, R, apart
    if apart:
        notes.append("the legs touch between two gaps the pictures show: cut apart there")
        log("legs: they touch at %d heights between two gaps the pictures show: cut apart there" % len(apart[0]))
    F = manifold(F, shut=legs_gap(c))
    ov = [s.overlap(s.xview(X.reshape(shape)[body], Y.reshape(shape)[body]), Z.reshape(shape)[body], sh) for s, sh in zip(sm, shifts)]
    log("carve: %d x %d x %d voxels, %d inside; outline overlap per view %s"
        % (shape[0], shape[1], shape[2], kept, ", ".join("%s %.3f" % (v.label, o) for v, o in zip(views, ov))))
    verts, faces = surface_nets(F, (-R, -R, 0.0))
    if smooth:
        verts = taubin(verts, faces, smooth, weight=_smooth_weight(verts, voxels))
    verts = close_legs(verts, c)
    log("surface: %d points, %d triangles" % (len(verts), len(faces)))
    c.verts, c.faces, c.overlap = verts, faces, ov
    c.occupancy, c.votes, c.R, c.groups, c.smooth = F.astype(np.float32), votes, R, len(gr), smooth
    return c


def resurface(c: Carved, F: np.ndarray, log=print) -> Carved:
    """The same carving with another occupancy (a repair of the voxels): its surface made again, the same way."""
    import copy
    n = copy.copy(c)
    # whatever a repair put there, the cut between the arms and the body stays open
    shut, legs = seam_gap(c, n.seams, getattr(n, "unwarp", None)) if n.seams else None, legs_gap(n)
    n.occupancy = manifold(F.astype(np.float32), shut=legs if shut is None else shut if legs is None else shut | legs)
    verts, faces = surface_nets(n.occupancy, (-c.R, -c.R, 0.0))
    if n.smooth:
        verts = taubin(verts, faces, n.smooth, weight=_smooth_weight(verts, n.voxels))
    verts = close_legs(verts, n)
    if n.seams:
        # the seams are the pictures' lines; a body since scaled across goes back there for it
        un = getattr(n, "unwarp", None)
        verts = close_seams(verts, n.seams) if un is None else un.forward(close_seams(un(verts), n.seams))
    un = getattr(n, "unwarp", None)
    for v, f in n.legs or []:
        faces = np.concatenate([faces, f + len(verts)])
        verts = np.concatenate([verts, v if un is None else un.forward(v)])
    n.verts, n.faces = verts, faces
    log("surface again: %d points, %d triangles" % (len(verts), len(faces)))
    return n


def centres(c: Carved):
    """The voxel centres of a carving's grid, (nx, ny, nz, 3) in voxel units."""
    nx, ny, nz = c.occupancy.shape
    xs = np.arange(nx) - c.R + 0.5
    ys = np.arange(ny) - c.R + 0.5
    zs = np.arange(nz) + 0.5
    return np.stack(np.meshgrid(xs, ys, zs, indexing="ij"), axis=-1)


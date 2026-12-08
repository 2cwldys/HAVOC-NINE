"""TripoSR's guess and the carving made one body.

The carving (carve.py) is the largest body that fits every view's outline: it cannot open what no view sees through (the gap
under a hanging arm, between legs every view shows overlapping). TripoSR's guess (triposr.py) has those, but it is made from the
front picture alone: its sides and back are guessed, and its outline is not the pictures' exactly. Together:

  1. PLACE   the guess is turned into the carving's frame: each of the 24 ways a box can be turned (an axis up, a quarter turn
             about it) is tried, scaled so the guess is as tall as the carving (its lowest and highest 0.1% of points left out)
             with its feet on z = 0, and moved sideways on a grid; the one whose outline agrees best with every view's (the mean
             overlap, as the carving's own alignment scores) wins.
  2. SAMPLE  the guess's density is read at every voxel of the carving's grid (trilinear), as a field: the log of the density
             over TripoSR's own surface level, so it crosses zero where TripoSR's surface is.
  3. CUT     a voxel is inside when it is inside both: the guess cut to every view's outline. What the guess opened stays open.
  4. MEND    where a view's outline lost a line of sight (the guess is thinner there than the picture), voxels of the carving
             are added next to the body along those lines, a layer at a time, up to GROW layers; a line still empty after that
             gets the carving's voxels on it. So every outline is the picture's again, and the gaps the pictures show stay.
  5. KEEP    only the piece joined to the body (as the carving does), then the surface is made the carving's way (surface nets,
             Taubin smoothing), from the guess's field where the guess has the voxel and the carving's where it was mended.

numpy only. ASCII only.
"""
from __future__ import annotations

import itertools
import math

import numpy as np

from mg import carve as C
from mg import triposr as T

GROW = 8                # layers a lost line of sight may be mended from, next to the body, before it is filled whole
POINTS = 200000         # the guess's inside points used to place it (a random choice of them, each moved within its cell)
CAMERA = 1.9            # TripoSR's camera: on its +x axis at this distance, looking at the middle, z up, its right +y
SLACK = 1               # a voxel of the guess is cut only when a view's figure misses it by more than this many voxels
DOUBT = True            # a view's doubtful cut-out pixels (views.doubt_mask: the backdrop's colour, next to the figure) do not
                        # cut the guess on their own


def _turns():
    """The 24 turns of a box: signed permutation matrices with determinant +1."""
    out = []
    for perm in itertools.permutations(range(3)):
        for signs in itertools.product((1, -1), repeat=3):
            M = np.zeros((3, 3))
            for r, (c, s) in enumerate(zip(perm, signs)):
                M[r, c] = s
            if np.linalg.det(M) > 0:
                out.append(M)
    return out


def unproject(Q, D=CAMERA):
    """TripoSR's guess undone from its perspective camera: what that camera saw at depth x (toward it) at a lateral place
    (y, z) is drawn as if seen straight on, (y, z) scaled by D / (D - x), so the guess's straight-on outline is its picture's."""
    if not D:
        return Q
    k = D / (D - Q[:, 0:1])
    return np.concatenate([Q[:, 0:1], Q[:, 1:3] * k], axis=1)


def project(Qu, D=CAMERA):
    """The inverse of unproject."""
    if not D:
        return Qu
    k = D / (D - Qu[:, 0:1])
    return np.concatenate([Qu[:, 0:1], Qu[:, 1:3] / k], axis=1)


def _yaw(a):
    c, s = math.cos(math.radians(a)), math.sin(math.radians(a))
    return np.array([[c, -s, 0.0], [s, c, 0.0], [0.0, 0.0, 1.0]])


def _tilt(a):
    """A turn about the carving's X axis (his left-right): leaning forward or back."""
    c, s = math.cos(math.radians(a)), math.sin(math.radians(a))
    return np.array([[1.0, 0.0, 0.0], [0.0, c, -s], [0.0, s, c]])


def _placed(Q, M, vox):
    """The points Q (TripoSR's frame) turned by M, scaled to vox tall, feet on z = 0, centred on x = y = 0: (points, scale,
    offset) with points = scale * M Q + offset."""
    P = Q @ M.T
    lo, hi = np.percentile(P[:, 2], [0.1, 99.9])
    s = vox / max(hi - lo, 1e-6)
    P = P * s
    off = np.array([-P[:, 0].mean(), -P[:, 1].mean(), -lo * s])
    return P + off, s, off


def _score(P, sm, shifts, tx=0.0, ty=0.0):
    ov = [s.overlap(s.xview(P[:, 0] + tx, P[:, 1] + ty), P[:, 2], sh) for s, sh in zip(sm, shifts)]
    return float(np.mean(ov)), ov


def guess_points(guess, persp=CAMERA, n=POINTS):
    """Points inside the guess (each moved at random within its cell, so their outline at any scale has no holes), undone from
    TripoSR's camera."""
    idx = np.argwhere(guess.inside())
    if len(idx) == 0:
        raise ValueError("TripoSR's guess is empty (nothing above its surface level)")
    rng = np.random.default_rng(0)
    pick = rng.integers(0, len(idx), size=n)
    cell = 2 * T.RADIUS / (guess.res - 1)
    Q = guess.xs[idx[pick]] + (rng.random((n, 3)) - 0.5) * cell
    return unproject(Q, persp)


def place(guess, c, views, log=print, persp=CAMERA):
    """The turn, scale and offset that put the guess in the carving's frame: (M, s, off, outline overlap per view). The guess
    is first undone from TripoSR's perspective camera (unproject); then the 24 turns of a box, then a finer turn about the
    vertical and about the left-right axis (+-8 degrees each), the scale (+-6%) and the place sideways."""
    Q = guess_points(guess, persp)
    sm = [C._Sampler(v, c.voxels) for v in views]
    tries = []
    for M in _turns():
        P, s, off = _placed(Q, M, c.voxels)
        sc, _ = _score(P, sm, c.shifts)
        tries.append((sc, M, s, off))
    tries.sort(key=lambda t: -t[0])
    best = None
    for sc0, M, s, off in tries[:3]:
        P = Q @ M.T * s + off
        b = (sc0, 0.0, 0.0)
        for step, span in ((3.0, 12.0), (1.0, 3.0), (0.5, 1.0)):
            cx, cy = b[1], b[2]
            for tx in np.arange(cx - span, cx + span + 1e-9, step):
                for ty in np.arange(cy - span, cy + span + 1e-9, step):
                    sc, _ = _score(P, sm, c.shifts, tx, ty)
                    if sc > b[0] + 1e-9:
                        b = (sc, float(tx), float(ty))
        if best is None or b[0] > best[0]:
            best = (b[0], M, s, off + np.array([b[1], b[2], 0.0]))
    sc, M, s, off = best
    for _ in range(2):
        for turn in (_yaw, _tilt):
            for a in (-8, -4, -2, 2, 4, 8):
                M2 = turn(a) @ M
                P = (Q @ M2.T) * s
                P[:, 2] -= np.percentile(P[:, 2], 0.1)
                P[:, :2] += off[:2]
                sc2, _ = _score(P, sm, c.shifts)
                if sc2 > sc + 1e-9:
                    sc, M = sc2, M2
                    off = np.array([off[0], off[1], -np.percentile((Q @ M.T * s)[:, 2], 0.1)])
        s0, o0 = s, off
        for f in (0.94, 0.96, 0.98, 1.02, 1.04, 1.06):
            P = Q @ M.T * (s0 * f)
            lo = np.percentile(P[:, 2], 0.1)
            off2 = np.array([o0[0], o0[1], -lo])
            P = P + off2
            for dx in (-1.0, -0.5, 0.0, 0.5, 1.0):
                for dy in (-1.0, -0.5, 0.0, 0.5, 1.0):
                    sc2, _ = _score(P, sm, c.shifts, dx, dy)
                    if sc2 > sc + 1e-9:
                        sc, s, off = sc2, s0 * f, off2 + np.array([dx, dy, 0.0])
    # one scale per axis: TripoSR guesses the depth from one picture and often too deep (a long nose, a deep chest). Width
    # (the front and back views see it), depth (the side views) and the place sideways are searched in turn; the height
    # stays the pictures'.
    S = np.array([s, s, s], dtype=np.float64)
    R0 = Q @ M.T
    centre = (R0[:, :2] * S[:2]).mean(axis=0) + off[:2]       # the body's middle stays where it was placed
    for _ in range(2):
        for ax, fs in ((1, np.arange(0.6, 1.201, 0.025)), (0, np.arange(0.85, 1.151, 0.025))):
            base, moved = S.copy(), centre
            for f in fs:
                S2 = base.copy()
                S2[ax] = base[ax] * f
                P = R0 * S2
                P[:, :2] += centre - P[:, :2].mean(axis=0)
                P[:, 2] += off[2]
                for dx in (-0.5, 0.0, 0.5):
                    for dy in (-0.5, 0.0, 0.5):
                        sc2, _ = _score(P, sm, c.shifts, dx, dy)
                        if sc2 > sc + 1e-9:
                            sc, S = sc2, S2
                            moved = centre + np.array([dx, dy])
            centre = moved
    off = np.array([centre[0] - (R0[:, 0] * S[0]).mean(), centre[1] - (R0[:, 1] * S[1]).mean(), off[2]])
    s = S
    P = Q @ M.T * s + off
    _, ov = _score(P, sm, c.shifts)
    up = "xyz"[int(np.argmax(np.abs(M[2])))]
    log("fuse: guess placed (its %s%s axis up, %.1f voxels a TripoSR unit up, width x%.3f, depth x%.3f of that); outline overlap per view %s, mean %.3f (best of 24 turns: %s)"
        % ("+" if M[2].sum() > 0 else "-", up, s[2], s[0] / s[2], s[1] / s[2], ", ".join("%s %.3f" % (v.label, o) for v, o in zip(views, ov)), sc,
           ", ".join("%.3f" % t[0] for t in tries[:4])))
    return M, s, off, ov


def sample(guess, c, M, s, off, persp=CAMERA) -> np.ndarray:
    """The guess's field on the carving's grid: log(density / TripoSR's level), > 0 inside; very negative off its box."""
    P = C.centres(c).reshape(-1, 3)
    Q = project(((P - off) / s) @ M, persp)    # M is orthonormal: its inverse is its transpose
    res = guess.res
    g = (Q + T.RADIUS) / (2 * T.RADIUS) * (res - 1)
    i0 = np.floor(g).astype(np.int64)
    f = (g - i0).astype(np.float32)
    ok = np.all((i0 >= 0) & (i0 < res - 1), axis=1)
    i0 = np.clip(i0, 0, res - 2)
    L = np.log(np.maximum(guess.density, 1e-6) / T.THRESHOLD).astype(np.float32)
    out = np.zeros(len(P), np.float32)
    for dx in (0, 1):
        wx = f[:, 0] if dx else 1 - f[:, 0]
        for dy in (0, 1):
            wy = f[:, 1] if dy else 1 - f[:, 1]
            for dz in (0, 1):
                wz = f[:, 2] if dz else 1 - f[:, 2]
                out += wx * wy * wz * L[i0[:, 0] + dx, i0[:, 1] + dy, i0[:, 2] + dz]
    out[~ok] = -10.0
    return out.reshape(c.occupancy.shape)


def _dilate(m):
    g = m.copy()
    g[1:] |= m[:-1]
    g[:-1] |= m[1:]
    g[:, 1:] |= m[:, :-1]
    g[:, :-1] |= m[:, 1:]
    g[:, :, 1:] |= m[:, :, :-1]
    g[:, :, :-1] |= m[:, :, 1:]
    return g


def _lost(body, hull, bins):
    """Per view, a flag per voxel: it lies on a line of sight the hull fills and the body does not."""
    out = np.zeros(body.size, dtype=bool)
    fb, fh = body.reshape(-1), hull.reshape(-1)
    for b, n in bins:
        ok = b >= 0
        have = np.bincount(b[fb & ok], minlength=n) > 0
        want = np.bincount(b[fh & ok], minlength=n) > 0
        miss = want & ~have
        out |= ok & miss[np.maximum(b, 0)]
    return out.reshape(body.shape)


def _dilate2(m, n):
    for _ in range(n):
        g = m.copy()
        g[1:] |= m[:-1]
        g[:-1] |= m[1:]
        g[:, 1:] |= m[:, :-1]
        g[:, :-1] |= m[:, 1:]
        m = g
    return m


def allowed(c, views, slack=SLACK, doubt=None):
    """The voxels no view's figure misses by more than `slack` voxels (each figure grown by that much, and by its doubtful
    pixels when doubt; the two views of one line of sight, front and back, count as one: either may have it)."""
    from mg import shape as SH
    from core import imgops as I
    doubt = DOUBT if doubt is None else doubt
    bins = SH._ray_bins(c, views)
    sm = [C._Sampler(v, c.voxels) for v in views]
    ok = np.ones(c.occupancy.size, dtype=bool)
    for members in C.groups(views):
        seen = np.zeros(c.occupancy.size, dtype=bool)
        for i in members:
            b, _ = bins[i]
            fb = sm[i].bins
            if doubt and getattr(views[i], "doubt", None) is not None and views[i].doubt.any():
                bh, bw = fb.shape
                fb = fb | (I.resize(views[i].doubt.astype(np.float32), bw, bh, smooth=True) > 0.3)
            fig = _dilate2(fb, slack).reshape(-1)
            seen |= (b >= 0) & fig[np.maximum(b, 0)]
        ok &= seen
    return ok.reshape(c.occupancy.shape)


def overlay(guess, c, views, M, s, off, out, persp=CAMERA):
    """Each view's picture with the placed guess's straight-on outline over it (orange; the figure's own outline cyan), side
    by side: the guess as placed, before any cut."""
    from PIL import Image
    Q = guess_points(guess, persp, 600000)
    P = Q @ M.T * s + off
    tiles = []
    for v, sh in zip(views, c.shifts):
        sv = C._Sampler(v, c.voxels)
        h, w = v.alpha.shape
        col = sv.cols(sv.xview(P[:, 0], P[:, 1]), sh)
        row = sv.rows(P[:, 2])
        k = max(1, int(round(sv.k)))
        m = np.zeros((h, w), dtype=bool)
        u = np.floor(col).astype(np.int64)
        r = np.floor(row).astype(np.int64)
        ok = (u >= 0) & (u < w) & (r >= 0) & (r < h)
        m[r[ok], u[ok]] = True
        m = _dilate2(m, k // 2 + 1)
        fig = v.alpha > 0.5
        img = v.rgb.astype(np.float32).copy()
        img[m] = img[m] * 0.6 + np.array([255, 140, 0]) * 0.4
        edge = m & _dilate2(~m, 2)
        fe = fig & _dilate2(~fig, 1)
        img[edge] = (255, 120, 0)
        img[fe] = (0, 230, 255)
        tiles.append(Image.fromarray(img.clip(0, 255).astype(np.uint8)))
    H = max(t.height for t in tiles)
    sheet = Image.new("RGB", (sum(t.width for t in tiles) + 8 * len(tiles), H), (40, 40, 46))
    x = 0
    for t in tiles:
        sheet.paste(t, (x, 0))
        x += t.width + 8
    sheet.save(out)
    return out


def fuse(c, guess, views, log=print):
    """The carving c with its body made from TripoSR's guess, cut to the views (module notes). Returns (carving, numbers)."""
    from mg import shape as SH
    M, s, off, ov_guess = place(guess, c, views, log)
    Ft = sample(guess, c, M, s, off)
    hull = c.occupancy > 0
    tin = Ft > 0
    body = tin & (hull | allowed(c, views))
    n_cut = int(body.sum())
    survived = n_cut / max(int(tin.sum()), 1)
    log("fuse: %.1f%% of the guess's voxels survive the cut (a view's figure misses a voxel by more than %d voxel%s: cut)"
        % (100 * survived, SLACK, "" if SLACK == 1 else "s"))
    bins = SH._ray_bins(c, views)
    grown = 0
    for _ in range(GROW):
        lost = _lost(body, hull, bins)
        if not lost.any():
            break
        add = _dilate(body) & hull & lost & ~body
        if not add.any():
            break
        body |= add
        grown += int(add.sum())
    lost = _lost(body, hull, bins)
    filled = int((lost & hull & ~body).sum())
    body |= lost & hull
    ii, jj, kk = np.nonzero(body)
    if len(ii) == 0:
        raise ValueError("TripoSR's guess and the carving have nothing in common")
    R = c.R
    d = (ii - R + 0.5) ** 2 + (jj - R + 0.5) ** 2 + ((kk + 0.5 - 0.55 * c.voxels) * 0.5) ** 2
    s0 = int(np.argmin(d))
    kept = C._flood(body, (ii[s0], jj[s0], kk[s0]))
    apart = int(body.sum() - kept.sum())
    occ = c.occupancy
    base = np.minimum(np.clip(Ft * 0.25, -0.5, 0.5), occ)
    field = np.where(kept & tin, np.maximum(base, 0.02), np.where(kept, np.maximum(occ, 0.02), np.minimum(base, -0.02)))
    n = C.resurface(c, field.astype(np.float32), log=lambda m: None)
    P = C.centres(n)
    ins = n.occupancy > 0
    sm = [C._Sampler(v, c.voxels) for v in views]
    n.overlap = [sv.overlap(sv.xview(P[..., 0][ins], P[..., 1][ins]), P[..., 2][ins], sh) for sv, sh in zip(sm, c.shifts)]
    hv = int(hull.sum())
    numbers = {"guess_overlap": [round(o, 4) for o in ov_guess], "hull_voxels": hv, "cut_voxels": n_cut,
               "guess_voxels": int(tin.sum()), "survived": round(survived, 4), "place": {"M": M.tolist(), "s": s, "off": off.tolist()},
               "grown_voxels": grown, "filled_voxels": filled, "apart_voxels": apart, "voxels": int(ins.sum()),
               "share_of_hull": round(float(ins.sum()) / max(hv, 1), 4), "seconds": round(guess.seconds, 1),
               "memory_gb": round(guess.memory_gb, 2), "resolution": guess.res}
    log("fuse: carving %d voxels; the guess cut to the outlines %d; mended %d next to the body and %d on lines still empty; "
        "%d apart left out; body %d voxels (%.0f%% of the carving); outline overlap per view %s"
        % (hv, n_cut, grown, filled, apart, numbers["voxels"], 100 * numbers["share_of_hull"],
           ", ".join("%s %.3f" % (v.label, o) for v, o in zip(views, n.overlap))))
    n.notes = list(c.notes) + ["the body is TripoSR's guess from the front picture, cut to every view's outline (%.0f%% of the "
                               "carving's volume)" % (100 * numbers["share_of_hull"])]
    log("surface: %d points, %d triangles" % (len(n.verts), len(n.faces)))
    return n, numbers

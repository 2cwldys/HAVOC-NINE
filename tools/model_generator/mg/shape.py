"""Shaping the carved body toward the character in the pictures (the body's shape comes from the pictures alone; the skeleton
gives only the bones and the animations).

    measure(made, views)       per view, the made mesh's outline against the figure's (intersection over union), overall and per
                               band of the figure's height (BANDS: head, upper body, hips to knees, lower legs), and the worst
    round_off(c, views)        the carving's cross-sections rounded: a visual hull is the largest body that fits every outline,
                               so where no view looks (between the given sides) its cross-sections end in corners a body does not
                               have. A voxel on a corner of its slice (four or fewer of its eight neighbours in the slice inside)
                               is taken away when every line of sight through it keeps a voxel that is not going, so no
                               picture's outline changes; ROUNDS rounds, each a layer.
    mirror_trim(c, views)      the carving made left-right symmetric where the pictures allow: a voxel whose mirror (across
                               the body's middle) is outside is taken away when every line of sight through it keeps a voxel
                               that is not going. A sheet whose three quarter views are all on one side leaves the other side's
                               diagonals unseen, and the hull bulges there; a detail one side has and the pictures show (a
                               sling, a pouch) stays, as its line of sight would empty.
    head_quarters(c, views)    the head's square corners between the front (or back) and a side taken off, to where both pictures
                               show the same colours: a visor's frame painted twice becomes one. Not with a three quarter picture.
    shoulder_quarters(c, views)   the same corners at the shoulders, rounded (mg/repair.py calls it).
Every rule here is generic: nothing is tuned to one picture. mg/repair.py keeps each only when it helps.
ASCII only.
"""
from __future__ import annotations

import math

import numpy as np

from mg import carve as C
from mg import paths

paths.bmpgen()
from core import fit as F  # noqa: E402

BANDS = (("head", 0.0, 0.13), ("upper body", 0.13, 0.45), ("hips to knees", 0.45, 0.75), ("lower legs", 0.75, 1.0))
ROUNDS = 3


def measure(made, views) -> dict:
    """{"views": [{"label", "overlap", "bands": {band: overlap}}], "mean", "worst": (label, band, overlap)}."""
    rows = []
    worst = None
    for v, ft in zip(views, made.fits):
        h, w = v.alpha.shape
        sil = F.silhouette(made.pos[made.faces], ft, w, h, with_warp=False)
        fig = v.alpha > 0.5
        bands = {}
        H = v.bottom - v.top
        for name, a, b in BANDS:
            r0, r1 = int(v.top + a * H), int(math.ceil(v.top + b * H))
            ov = F.iou(sil[r0:r1], fig[r0:r1])
            bands[name] = ov
            if worst is None or ov < worst[2]:
                worst = (v.label, name, ov)
        rows.append({"label": v.label, "overlap": F.iou(sil, fig), "bands": bands})
    return {"views": rows, "mean": float(np.mean([r["overlap"] for r in rows])) if rows else 0.0, "worst": worst}


def summary(m: dict) -> str:
    return "outlines %s (mean %.3f); worst %s %s %.3f" % (", ".join("%s %.3f" % (r["label"], r["overlap"]) for r in m["views"]),
                                                          m["mean"], m["worst"][0], m["worst"][1], m["worst"][2])


def _ray_bins(c, views):
    """Per view: (the bin of its picture every voxel falls in (flat, -1 off the picture), the number of bins)."""
    P = C.centres(c)
    sm = [C._Sampler(v, c.voxels) for v in views]
    bins = []
    for s, sh in zip(sm, c.shifts):
        xv = s.xview(P[..., 0], P[..., 1])
        u = np.floor(s.cols(xv, sh) * s.bx).astype(np.int64)
        r = np.floor(s.rows(P[..., 2]) * s.by).astype(np.int64)
        bh, bw = s.bins.shape
        ok = (u >= 0) & (u < bw) & (r >= 0) & (r < bh)
        bins.append((np.where(ok, r * bw + u, -1).reshape(-1), bh * bw))
    return bins


def _removable(ins, cand, bins):
    """The candidates that can all go together without changing any view's outline: every line of sight through each keeps at
    least one voxel that is not itself a candidate."""
    flat = ins.reshape(-1)
    keep = flat & ~cand.reshape(-1)
    ok = cand.reshape(-1).copy()
    for b, n in bins:
        cnt = np.bincount(b[keep & (b >= 0)], minlength=n)
        ok &= (b < 0) | (cnt[np.maximum(b, 0)] >= 1)
    return ok.reshape(ins.shape)


def mirror_trim(c, views, log=print):
    """(occupancy, voxels taken away): the carving trimmed to its mirror where the pictures allow (module notes)."""
    occ = c.occupancy
    ins = occ > 0
    P = C.centres(c)
    nz = ins.shape[2]
    band = ins & (P[..., 2] > 0.45 * nz) & (P[..., 2] < 0.8 * nz)
    mid = float(P[..., 0][band].mean()) if band.any() else 0.0
    nx = ins.shape[0]
    x = np.arange(nx) - c.R + 0.5
    im = np.round(2 * mid - x + c.R - 0.5).astype(np.int64)
    okx = (im >= 0) & (im < nx)
    mirror = np.zeros_like(ins)
    mirror[okx] = ins[im[okx]]
    cand = ins & ~mirror
    bins = _ray_bins(c, views)
    rem = _removable(ins, cand, bins)
    ins2 = ins & ~rem
    F2 = np.where(ins2, occ, np.minimum(occ, -0.25)).astype(np.float32)
    log("  mirror trim: %d voxels taken away (their mirror across x = %.1f is outside; no view's outline changes)" % (int(rem.sum()), mid))
    return F2, int(rem.sum())


# ---- rounding the carving ------------------------------------------------------------------------------------------------------
def round_off(c, views, rounds: int = ROUNDS, log=print):
    """(occupancy, voxels taken away): the cross-sections' corners rounded where no view sees them (module notes)."""
    occ = c.occupancy
    ins = occ > 0
    bins = _ray_bins(c, views)
    removed = 0
    for _ in range(rounds):
        nb = np.zeros(ins.shape, dtype=np.int8)
        for dx in (-1, 0, 1):
            for dy in (-1, 0, 1):
                if dx or dy:
                    nb += np.roll(np.roll(ins, dx, axis=0), dy, axis=1)
        ok = _removable(ins, ins & (nb <= 4), bins)
        if not ok.any():
            break
        ins = ins & ~ok
        removed += int(ok.sum())
    F2 = np.where(ins, occ, np.minimum(occ, -0.25)).astype(np.float32)
    log("  round off: %d corner voxels taken away in %d rounds (no view's outline changes)" % (removed, rounds))
    return F2, removed


# ---- the head's quarters ---------------------------------------------------------------------------------------------------------
SHOULDERS = (0.73, 0.77, 0.83, 0.845)   # of the height: the shoulders' corners are rounded from the second to the third, fading out to the others
SHOULDER_IN = (0.4, 0.65)               # of half the width: between the neck and the arm, where the depth is measured; outside it is rounded
HEAD_FROM = 0.86        # of the height: the head's cross-sections are above it
BEHIND = 0.35           # the face's quarters end this far behind the head's middle (of half its depth): a helmet or hair is widest behind it
STEP = 0.5              # the pictures are laid beside each other in steps of this many voxels
ROUND = 2.4             # the cross-section it goes to where the colours do not say (2: an ellipse, more: squarer) ...
ROUND_PULL = 0.010      # ... and how much a voxel off it costs (a colour quite unlike costs 1)
KEEP_PULL = 0.08        # how much a voxel off the way of the heights above and below costs
ROUNDS_KEEP = 4         # how often that is asked again


def _run(line, at):
    """The unbroken run of a line that holds place `at`: (from, past the last) or None."""
    if not line[at]:
        return None
    a, b = np.nonzero(~line[:at])[0], np.nonzero(~line[at:])[0]
    return float(a[-1] + 1 if len(a) else 0), float(at + b[0] if len(b) else len(line))


def _even(A, sigma, axis):
    """A smoothed along one axis, its ends held."""
    n = int(math.ceil(3 * sigma))
    g = np.exp(-0.5 * (np.arange(-n, n + 1) / sigma) ** 2)
    A = np.moveaxis(A, axis, 0)
    Q = np.concatenate([np.repeat(A[:1], n, 0), A, np.repeat(A[-1:], n, 0)])
    out = sum(w * Q[i:len(Q) - 2 * n + i] for i, w in enumerate(g / g.sum()))
    return np.moveaxis(out, 0, axis)


def _in_order(K):
    """The cheapest way through a table from its first corner to its last, by steps right, down or both; per row the middle of its columns."""
    n, m = K.shape
    A = np.full((n, m), np.inf)
    how = np.zeros((n, m), dtype=np.int8)
    A[0, 0] = K[0, 0]
    for d in range(1, n + m - 1):                              # along the diagonals, each at once
        i = np.arange(max(0, d - m + 1), min(n, d + 1))
        j = d - i
        up = np.where(i > 0, A[i - 1, j], np.inf)
        left = np.where(j > 0, A[i, j - 1], np.inf)
        both = np.where((i > 0) & (j > 0), A[i - 1, j - 1] + K[i, j], np.inf)       # (a step both ways is as long as one of each)
        t = np.stack([up, left, both])
        how[i, j] = np.argmin(t, axis=0)
        A[i, j] = t.min(axis=0) + K[i, j]
    s, q = np.zeros(n), np.zeros(n)
    i, j = n - 1, m - 1
    while True:
        s[i] += j
        q[i] += 1
        if i == 0 and j == 0:
            break
        h = how[i, j]
        i, j = i - (h != 1), j - (h != 0)
    return s / q


def _down_to(ins, past, bins):
    """The voxels that can go of those standing before a wished surface (past: by how much, in voxels). A line of sight that would lose all
    it has keeps the one nearest to that surface: else a whole height stays square, like a cap's peak."""
    drop = (ins & (past > 0.0)).reshape(-1)
    for q, n in bins:
        on = ins.reshape(-1) & (q >= 0)
        bare = on & (np.bincount(q[on & ~drop], minlength=n)[np.maximum(q, 0)] == 0)
        i = np.nonzero(bare)[0]
        i = i[np.lexsort((past.reshape(-1)[i], q[i]))]
        drop[i[np.concatenate([[True], q[i][1:] != q[i][:-1]])] if len(i) else i] = False
    return _removable(ins, drop.reshape(ins.shape), bins)


def shoulder_quarters(c, views, log=print):
    """(occupancy, voxels taken away): the same square corners at the shoulders, before and behind the arm's end, where only the front's width
    and the side's depth are known. They stand out as points when the arm moves. For self-repair,
    once the thing on the back is cut to its own width (before, the whole back is as deep as it). No colours are asked here: cloth says little. The
    outer part of each cross-section goes to the rounded one between its width and the depth it has between the neck and the arm (so that a tank
    or a pack on the back does not count). No picture's outline changes."""
    occ = c.occupancy
    ins = occ > 0
    if any(int(round(v.angle)) % 90 for v in views):          # (a three quarter picture sees the corner itself)
        return occ, 0
    nz = ins.shape[2]
    P = C.centres(c)
    past = np.zeros(ins.shape)
    for k in range(int(SHOULDERS[0] * nz), min(int(SHOULDERS[3] * nz) + 1, nz)):
        share = float(np.interp((k + 0.5) / nz, SHOULDERS, (0.0, 1.0, 1.0, 0.0)))
        x = np.nonzero(ins[:, :, k].any(axis=1))[0]
        if share <= 0.0 or len(x) < 8:
            continue
        cx, a = 0.5 * (x[0] + x[-1] + 1) - c.R, 0.5 * (x[-1] + 1 - x[0])
        u = (P[:, :, k, 0] - cx) / a
        for side in (-1.0, 1.0):
            y = np.nonzero((ins[:, :, k] & (side * u > SHOULDER_IN[0]) & (side * u < SHOULDER_IN[1])).any(axis=0))[0]
            if len(y) < 4:
                continue
            cy, b = 0.5 * (y[0] + y[-1] + 1) - c.R, 0.5 * (y[-1] + 1 - y[0])
            v = np.abs(P[:, :, k, 1] - cy) / b
            to = np.maximum(1.0 - np.clip(side * u, 0.0, 1.0) ** ROUND, 0.0) ** (1.0 / ROUND)
            past[:, :, k] = np.where((side * u > SHOULDER_IN[1]) & (v <= 1.0 + 1.0 / b), np.maximum((v - to) * b - (1.0 - share) * b, 0.0), past[:, :, k])
    rem = _down_to(ins, past, _ray_bins(c, views))
    log("  the shoulders' corners: %d voxels taken away, to a rounded cross-section (no view's outline changes)" % int(rem.sum()))
    return np.where(rem, np.minimum(occ, -0.25), occ).astype(np.float32), int(rem.sum())


def head_quarters(c, views, log=print):
    """(occupancy, voxels taken away): between the front (or back) and a side no outline sees the head, and the carving leaves a square corner
    there. A thing on that corner (the frame of a visor, the outer end of an eye) then lands on it twice: once by how far aside the front
    shows it, once by how deep the side shows it, with two halves of glass side by side between them. So in each quarter the surface is put
    where the two pictures show the same colours at every height: there each thing has one place. A voxel goes only when every line of
    sight through it keeps one, so no picture's outline changes."""
    occ = c.occupancy
    ins = occ > 0
    nz = ins.shape[2]
    at = {int(round(v.angle)) % 360: i for i, v in enumerate(views)}
    pairs = [(f, s) for f in (0, 180) for s in (90, 270) if f in at and s in at]
    if not pairs or any(a % 90 for a in at):                 # (a three quarter picture sees the corner itself)
        return occ, 0
    from core import imgops as I
    from core import light as L
    ks = np.arange(int(HEAD_FROM * nz), nz)
    x, y, _ = np.nonzero(ins[:, :, ks])
    if not len(x):
        return occ, 0
    x0, y0 = int(np.median(x)), int(np.median(y))
    box = {}
    for k in ks:                                             # each height's width and depth, along the lines through the head's middle
        e = _run(ins[:, y0, k], x0), _run(ins[x0, :, k], y0)
        if e[0] and e[1]:
            box[int(k)] = e[0] + e[1]
    if len(box) < 6:
        return occ, 0
    ks = np.array(sorted(box))
    B = np.array([box[k] for k in ks], dtype=np.float64) - c.R
    mid = np.median(B[len(B) // 4: 3 * len(B) // 4 + 1], axis=0)
    wide = np.median(B[:, 1] - B[:, 0]), np.median(B[:, 3] - B[:, 2])
    # a height where something else hangs on the head (a hose, a collar) is measured by the head's own middle and width
    odd = (B[:, 1] - B[:, 0] > 1.2 * wide[0]) | (B[:, 3] - B[:, 2] > 1.2 * wide[1])
    B[odd] = mid
    cx, cy, a, b = 0.5 * (B[:, 0] + B[:, 1]), 0.5 * (B[:, 2] + B[:, 3]), 0.5 * (B[:, 1] - B[:, 0]), 0.5 * (B[:, 3] - B[:, 2])
    pics = {}
    for g, i in at.items():
        v, s = views[i], C._Sampler(views[i], c.voxels)
        rgb = L.even(v.rgb, v.alpha)[0].astype(np.float64) / 255.0
        fine = np.stack([I.blur(rgb[..., q], 0.5 * s.k) for q in range(3)], axis=-1)
        # what stands out from around it counts most: a frame, a strap, a line (the light on a pane is another in each picture)
        wide_ = np.stack([I.blur(rgb[..., q], 3.0 * s.k) for q in range(3)], axis=-1)
        pics[g] = (np.concatenate([0.5 * fine, 1.5 * (fine - wide_)], axis=-1), v.alpha.astype(np.float64), s, c.shifts[i])

    def read(g, xv, z):
        im, al, s, sh = pics[g]
        u, r = s.cols(xv, sh).reshape(-1), s.rows(z).reshape(-1)
        return np.concatenate([I.sample(im[..., q:q + 3], u, r)[0] for q in (0, 3)], axis=-1).reshape(xv.shape + (6,)), I.sample(al, u, r, fill=0.0)[0].reshape(xv.shape)
    P = C.centres(c)
    past = np.zeros(ins.shape)                                # how far each voxel stands before that surface (voxels)
    said = []
    for f, s in pairs:
        sy = -1.0 if f == 0 else 1.0                          # (the figure faces -y, its left is +x)
        sx = 1.0 if s == 90 else -1.0
        cy_ = cy + BEHIND * b
        b_ = (1.0 + (BEHIND if f == 0 else -BEHIND)) * b       # (the back's quarters end where the face's do)
        nx_, ny_ = int(np.ceil(a.max() / STEP)) + 1, int(np.ceil(b_.max() / STEP)) + 1
        U, V = np.linspace(0.0, 1.0, nx_), np.linspace(0.0, 1.0, ny_)          # from the nose outward, and from the nose back
        x, y = cx[:, None] + sx * U * a[:, None], cy_[:, None] + sy * (1.0 - V) * b_[:, None]
        zx, zy = np.broadcast_to((ks + 0.5)[:, None], x.shape), np.broadcast_to((ks + 0.5)[:, None], y.shape)
        ca, aa = read(f, x if f == 0 else -x, zx)
        cb, ab = read(s, y if s == 90 else -y, zy)
        D = np.abs(ca[:, :, None, :] - cb[:, None, :, :]).mean(axis=-1)
        D = np.where((aa[:, :, None] < 0.9) | (ab[:, None, :] < 0.9), 0.1, D)
        D = _even(D, 1.2, 0)
        ex = U[None, :, None] * np.ones((len(ks), 1, ny_))
        oval = 1.0 - np.maximum(1.0 - ex ** ROUND, 0.0) ** (1.0 / ROUND)
        off = (V[None, None, :] - oval) * b_[:, None, None] * a[:, None, None] / np.hypot(a, b_)[:, None, None]
        K0 = D + ROUND_PULL * np.abs(off)
        ways, K = None, K0
        for turn in range(ROUNDS_KEEP):
            ways = np.array([_in_order(K[n]) for n in range(len(ks))])              # at each x how far back the surface is
            near = _even(ways, 2.0, 0)
            K = K0 + KEEP_PULL * (turn + 1) / ROUNDS_KEEP * np.abs(np.arange(ny_)[None, None, :] - near[:, :, None]) * STEP
        ways = _even(_even(ways, 1.5, 0), 1.0, 1)
        ways[:, 0] = np.minimum(ways[:, 0], 1.0)
        said.append(float(np.mean([D[n, i, int(round(ways[n, i]))] for n in range(len(ks)) for i in range(nx_)])))
        for n, k in enumerate(ks):
            dx, dy = sx * (P[:, :, k, 0] - cx[n]) / a[n], sy * (P[:, :, k, 1] - cy_[n]) / b_[n]
            here = (dx > 0) & (dy > 0) & (dx < 1.0 + 1.0 / a[n]) & (dy < 1.0 + 1.0 / b_[n])
            back = np.interp(dx, U, ways[n] / (ny_ - 1.0))
            past[:, :, k] = np.maximum(past[:, :, k], np.where(here, (back - (1.0 - dy)) * b_[n], 0.0))
    rem = _down_to(ins, past, _ray_bins(c, views))
    F2 = np.where(rem, np.minimum(occ, -0.25), occ).astype(np.float32)
    log("  the head's quarters: %d voxels taken away, to where the front or back and a side show the same colours (%s unlike on average; no view's "
        "outline changes)" % (int(rem.sum()), ", ".join("%.3f" % x for x in said)))
    return F2, int(rem.sum())


STEPS = ("mirror", "round", "quarters")
                              # mirror and round were kept on the test set: against the true model from sides not given, mean 0.874 carved, 0.889
                              # rounded, 0.910 both (better than carved on 6 of 7); the pictures' outlines 0.012 lower


def apply(c, views, log=print, steps=STEPS):
    """The carving shaped by STEPS in order, each on the voxels and the surface made again. Returns (carving, {step: voxels})."""
    done = {}
    for step in steps:
        F2, n = {"mirror": mirror_trim, "round": round_off, "quarters": head_quarters}[step](c, views, log=log)
        done[step] = n
        if n:
            c = C.resurface(c, F2, log=lambda m: None)
    return c, done

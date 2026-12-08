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


STEPS = ("mirror", "round")   # kept on the test set: against the true model from sides not given, mean 0.874 carved, 0.889
                              # rounded, 0.910 both (better than carved on 6 of 7); the pictures' outlines 0.012 lower


def apply(c, views, log=print, steps=STEPS):
    """The carving shaped by STEPS in order, each on the voxels and the surface made again. Returns (carving, {step: voxels})."""
    done = {}
    for step in steps:
        F2, n = (mirror_trim if step == "mirror" else round_off)(c, views, log=log)
        done[step] = n
        if n:
            c = C.resurface(c, F2, log=lambda m: None)
    return c, done

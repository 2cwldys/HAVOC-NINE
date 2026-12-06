"""The look check: the original model and the made one, drawn side by side from six sides, compared pixel by pixel.

Both are drawn the same way (no lighting, each with its own picture, the texel under the pixel), from the same cameras, in the
original's own units, so what differs is what a player would see differ:

    colour      the mean difference of colour (0..255 per channel) over the pixels both cover
    bad         the share of those pixels that differ by more than BAD (summed over red, green, blue): smears, wrong patches
    silhouette  the share of the pixels either covers that only one covers: lost or added shape (a cap's peak gone, a hole)

each for the head (from the neck up) and the body apart, as a broken face matters more than a sleeve. A made model can never match
exactly (a 512 picture and a few thousand triangles against millions of each); the check is for comparing makes of the same model,
and for the worst views, which a regression shows first.
numpy only. ASCII only.
"""
from __future__ import annotations

import numpy as np

from core import render as R

BAD = 90.0
VIEWS = ((0, 4), (180, 4), (90, 4), (270, 4), (35, 10), (325, 10))   # (yaw, pitch) in degrees


def _texel(tex, uv):
    h, w = tex.shape[:2]
    return tex[np.clip((np.mod(uv[:, 1], 1.0) * h).astype(np.int64), 0, h - 1),
               np.clip((np.mod(uv[:, 0], 1.0) * w).astype(np.int64), 0, w - 1)].astype(np.float64)


def _draw(pos, uv, faces, tex, cam, size):
    P = pos[faces]
    sx, sy, z = cam.project(P.reshape(-1, 3), size, size)
    tri, bary, _ = R.rasterize(sx.reshape(-1, 3), sy.reshape(-1, 3), z.reshape(-1, 3), size, size, True)
    m = tri >= 0
    col = np.zeros((size, size, 3))
    pts = np.zeros((size, size, 3))
    t = tri[m]
    b = bary[m].astype(np.float64)
    col[m] = _texel(tex, np.einsum("pk,pkc->pc", b, uv[faces][t]))
    pts[m] = np.einsum("pk,pkc->pc", b, P[t])
    return m, col, pts, tri


def compare(src_pos, src_uv, src_faces, src_tex, new_pos, new_uv, new_faces, new_tex, head_z=None, size: int = 256, images: bool = False):
    """Returns {"head": {...}, "body": {...}, "views": [...], "worst": (view, part, bad), "face_bad": (t,), "face_px": (t,)} and, with
    images=True, "images": a list of (original, made, marks) uint8 pictures per view (marks: red where the colour is bad, blue where
    only one of them covers). face_px counts the pixels each made face covers over all views where the original covers them too,
    face_bad the share of those that are bad: the faces the self-repair works on."""
    src_pos = np.asarray(src_pos, dtype=np.float64)
    new_pos = np.asarray(new_pos, dtype=np.float64)
    src_tex = np.asarray(src_tex)
    new_tex = np.asarray(new_tex)
    acc = {k: {"diff": 0.0, "n": 0, "bad": 0, "only": 0, "either": 0} for k in ("head", "body")}
    views, pics = [], []
    nfaces = len(new_faces)
    face_px = np.zeros(nfaces)
    face_badn = np.zeros(nfaces)
    for yaw, pitch in VIEWS:
        cam = R.fit_camera(src_pos, yaw=yaw, pitch=pitch, fov=26.0, margin=1.05)
        ms, cs, ps, _ = _draw(src_pos, src_uv, src_faces, src_tex, cam, size)
        mn, cn, pn, tn = _draw(new_pos, new_uv, new_faces, new_tex, cam, size)
        z = np.where(ms, ps[..., 2], pn[..., 2])
        head = (z >= head_z) if head_z is not None else np.zeros(ms.shape, dtype=bool)
        both = ms & mn
        diff = np.abs(cs - cn).sum(axis=2)
        badm = both & (diff > BAD)
        only = ms ^ mn
        either = ms | mn
        face_px += np.bincount(tn[both], minlength=nfaces)[:nfaces]
        face_badn += np.bincount(tn[badm], minlength=nfaces)[:nfaces]
        v = {"yaw": yaw, "pitch": pitch}
        for part, sel in (("head", head), ("body", ~head)):
            a = acc[part]
            nb = int((both & sel).sum())
            a["diff"] += float(diff[both & sel].sum()) / 3.0
            a["n"] += nb
            a["bad"] += int((badm & sel).sum())
            a["only"] += int((only & sel).sum())
            a["either"] += int((either & sel).sum())
            v[part] = {"bad": float((badm & sel).sum()) / max(nb, 1), "silhouette": float((only & sel).sum()) / max(int((either & sel).sum()), 1)}
        views.append(v)
        if images:
            marks = np.zeros((size, size, 3), dtype=np.uint8)
            marks[badm] = (230, 40, 40)
            marks[only] = (60, 110, 240)
            pics.append((cs.astype(np.uint8), cn.astype(np.uint8), marks))
    out = {"views": views, "face_px": face_px, "face_bad": face_badn / np.maximum(face_px, 1.0)}
    for part, a in acc.items():
        out[part] = {"colour": a["diff"] / max(a["n"], 1), "bad": a["bad"] / max(a["n"], 1), "silhouette": a["only"] / max(a["either"], 1)}
    worst = None
    for v in views:
        for part in ("head", "body"):
            if worst is None or v[part]["bad"] > worst[2]:
                worst = ((v["yaw"], v["pitch"]), part, v[part]["bad"])
    out["worst"] = worst
    if images:
        out["images"] = pics
    return out


def score(r) -> float:
    """One number, lower is better, for keeping or throwing out a change: the head counts twice (a face is looked at), shape loss
    counts three times colour (a missing cap peak or a hole is worse than a smear)."""
    h, b = r["head"], r["body"]
    return 2.0 * (h["bad"] + 3.0 * h["silhouette"]) + (b["bad"] + 3.0 * b["silhouette"])


def summary(r) -> str:
    h, b = r["head"], r["body"]
    return ("look check: head colour off %.1f, %.1f%% bad, %.1f%% shape off; body colour off %.1f, %.1f%% bad, %.1f%% shape off"
            % (h["colour"], 100 * h["bad"], 100 * h["silhouette"], b["colour"], 100 * b["bad"], 100 * b["silhouette"]))

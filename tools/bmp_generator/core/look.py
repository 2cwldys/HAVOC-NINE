"""The look check against the pictures: the textured model drawn where each picture's fit puts it (the bend too), with its
textures' own colours and no light, laid over the picture and compared inside the matte:

    colour      the mean difference of colour (0..255 per channel) over the pixels both the model and the matte cover
    bad         the share of those pixels that differ by more than BAD (summed over red, green, blue)
    silhouette  the share of the pixels either covers that only one covers (shape off)

each for the head band (the top repair.HEAD_BAND of the figure) and the body apart, as in the H9 Playermodel Maker's look check
(tools\\playermodel_gui\\core\\qa.py), and one score of the same form: 2 x (head bad + 3 x head shape) + body bad + 3 x body shape,
lower is better. The picture compared is the one the textures were made from (its light evened when that was on).

Per texel it also counts the pixels compared and the bad ones, so a caller can tell which parts of the texture look wrong.
ASCII only.
"""
from __future__ import annotations

import numpy as np

from core import fit as F
from core import imgops as I
from core import repair as RP

BAD = 90.0
MAX_SIDE = 800           # pictures are compared at most this size (longest side)


def _texel_colour(textures: list, tex: np.ndarray, uvp: np.ndarray):
    """Colour (n, 3) and (slot, flat texel index) of points with uv (n, 2) on slots tex (n,)."""
    col = np.zeros((len(tex), 3))
    flat = np.zeros(len(tex), dtype=np.int64)
    for k in np.unique(tex):
        s = tex == k
        t = textures[int(k)]
        th, tw = t.shape[:2]
        x = np.clip((np.mod(uvp[s, 0], 1.0) * tw).astype(np.int64), 0, tw - 1)
        y = np.clip((np.mod(uvp[s, 1], 1.0) * th).astype(np.int64), 0, th - 1)
        col[s] = t[y, x]
        flat[s] = y * tw + x
    return col, flat


def compare(sub, pictures: list, textures: list, evened: list | None = None) -> dict:
    """sub: core.model.Subject; pictures: [core.generate.Picture]; textures: one RGB picture per slot (h, w, 3); evened: the
    pictures as the textures were made from them (default: their own colours). Returns {"head": {colour, bad, silhouette},
    "body": {...}, "views": [{name, side, head, body}], "score", "texels": {slot: (pixels (h, w), bad (h, w))}}."""
    acc = {k: {"diff": 0.0, "n": 0, "bad": 0, "only": 0, "either": 0} for k in ("head", "body")}
    views = []
    tex_px = {i: np.zeros(t.shape[0] * t.shape[1]) for i, t in enumerate(textures)}
    tex_bad = {i: np.zeros(t.shape[0] * t.shape[1]) for i, t in enumerate(textures)}
    P = sub.pos.reshape(-1, 3)
    for k, p in enumerate(pictures):
        H, W = p.matte.shape
        f = min(1.0, MAX_SIDE / float(max(H, W)))
        w, h = max(8, int(round(W * f))), max(8, int(round(H * f)))
        ref = evened[k] if evened is not None else p.rgb
        pic = I.resize(np.asarray(ref, dtype=np.float32), w, h).astype(np.float64)
        mt = I.resize(p.matte.astype(np.float32), w, h) > 0.5
        X, Y = p.fit.forward(P)
        _, _, depth = F.to_view(P, p.fit.angle)
        tri, bary, _ = F.zbuffer((X * f).reshape(-1, 3), (Y * f).reshape(-1, 3), (depth - depth.min() + 1.0).reshape(-1, 3), w, h)
        mm = tri >= 0
        col = np.zeros((h, w, 3))
        if mm.any():
            t = tri[mm]
            b = bary[mm].astype(np.float64)
            uvp = np.einsum("pk,pkc->pc", b, sub.uv[t].astype(np.float64))
            c, flat = _texel_colour(textures, sub.tex[t], uvp)
            col[mm] = c
            slot_of = np.full((h, w), -1, dtype=np.int64)
            slot_of[mm] = sub.tex[t]
            texel_of = np.zeros((h, w), dtype=np.int64)
            texel_of[mm] = flat
        box = F.matte_box(p.matte)
        cut = int(round(((box[1] + RP.HEAD_BAND * (box[3] - box[1])) if box else 0.0) * f))
        head = np.zeros((h, w), dtype=bool)
        head[:max(0, min(h, cut))] = True
        both = mm & mt
        diff = np.abs(col - pic).sum(axis=2)
        badm = both & (diff > BAD)
        only = mm ^ mt
        either = mm | mt
        if both.any():
            for si in tex_px:
                s = both & (slot_of == si)
                if s.any():
                    tex_px[si] += np.bincount(texel_of[s], minlength=len(tex_px[si]))[:len(tex_px[si])]
                    sb = badm & (slot_of == si)
                    tex_bad[si] += np.bincount(texel_of[sb], minlength=len(tex_bad[si]))[:len(tex_bad[si])]
        v = {"name": p.name, "side": F.side_name(p.fit.angle)}
        for part, sel in (("head", head), ("body", ~head)):
            a = acc[part]
            nb = int((both & sel).sum())
            a["diff"] += float(diff[both & sel].sum()) / 3.0
            a["n"] += nb
            a["bad"] += int((badm & sel).sum())
            a["only"] += int((only & sel).sum())
            a["either"] += int((either & sel).sum())
            v[part] = {"colour": round(float(diff[both & sel].sum()) / 3.0 / max(nb, 1), 2),
                       "bad": round(float((badm & sel).sum()) / max(nb, 1), 4),
                       "silhouette": round(float((only & sel).sum()) / max(int((either & sel).sum()), 1), 4)}
        views.append(v)
    out = {"views": views}
    for part, a in acc.items():
        out[part] = {"colour": round(a["diff"] / max(a["n"], 1), 2), "bad": round(a["bad"] / max(a["n"], 1), 4),
                     "silhouette": round(a["only"] / max(a["either"], 1), 4)}
    hh, bb = out["head"], out["body"]
    out["score"] = round(2.0 * (hh["bad"] + 3.0 * hh["silhouette"]) + (bb["bad"] + 3.0 * bb["silhouette"]), 4)
    out["texels"] = {si: (tex_px[si].reshape(textures[si].shape[:2]), tex_bad[si].reshape(textures[si].shape[:2])) for si in tex_px}
    return out


def summary(r: dict) -> str:
    h, b = r["head"], r["body"]
    return ("look against the pictures: head colour off %.1f, %.1f%% bad, %.1f%% shape off; body colour off %.1f, %.1f%% bad, "
            "%.1f%% shape off (score %.4f)" % (h["colour"], 100 * h["bad"], 100 * h["silhouette"], b["colour"], 100 * b["bad"],
                                               100 * b["silhouette"], r["score"]))


def public(r: dict) -> dict:
    """The numbers without the per texel maps, for a JSON report."""
    return {k: v for k, v in r.items() if k != "texels"}


def save_maps(r: dict, path: str) -> None:
    """The per texel counts as an .npz: px_<slot> and bad_<slot> (h, w)."""
    arrs = {}
    for si, (px, bad) in r["texels"].items():
        arrs["px_%d" % si] = px.astype(np.float32)
        arrs["bad_%d" % si] = bad.astype(np.float32)
    np.savez_compressed(path, **arrs)

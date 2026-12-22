"""The carved body made a game mesh: put at player scale, cut down to a triangle budget, laid out on a picture, and painted from
the views it was carved from.

  1. SCALE    feet on z = 0, the middle of the body's box on x = y = 0, HEIGHT units tall (72 unless the skeleton says).
  2. CUT      edge collapses only (mg/cut.py), so two sheets of the surface are never joined; the head kept finer.
  3. LAYOUT   charts of faces that look about the same way, flattened and packed (mg/unwrap.py, the playermodel maker's), the
              head given 2.2 times the texels a unit of the body gets.
  4. PAINT    paint(), on the BMP generator's projection (core/project.py): every texel is a point on the mesh, looked at from
              every view where nothing is in front of it and its normal faces the camera, weighted by cos^power of the angle
              (2 by default; the self-repair may try 6, so the most square-on view wins) and the figure's alpha, the views
              blended by weight. What no view sees is mirrored from the other side of the body where that was seen, the rest
              spread over the surface from what was seen. The light baked into the pictures is evened out (optional); the
              islands are grown so filtering never reaches a gap. Each view's place is known exactly from the carving (its
              scale, its middle line and shift, its feet), so nothing is fitted again; when the self-repair changes the shape
              to fit the skeleton, each point is painted from where it was in the pictures (Made.pos_paint).
  5. SAVE     NAME.obj (+ .mtl; Y up, facing +Z, as an image-to-3D service writes it, so the playermodel maker and other tools
              read it), NAME.png (full colour), NAME.bmp (8 bit, 256 colours).
ASCII only.
"""
from __future__ import annotations

import math
import os
from dataclasses import dataclass, field

import numpy as np
from PIL import Image

from mg import cut as CT
from mg import paths
from mg import unwrap as UW

paths.bmpgen()
from core import fit as F  # noqa: E402
from core import generate as G  # noqa: E402
from core import model as MD  # noqa: E402
from core import output as O  # noqa: E402

HEAD = 0.86            # the head band starts this far up the body
HEAD_TEXELS = 2.2      # texels per unit on the head against the body, side for side
HEAD_DETAIL = 15.0     # the cut-down counts the head's errors this many times (keeps its triangles: the nose, the chin)
NEAR_BEST = 0.6        # a view paints a point only where its weight there is at least this share of the best view's (with a
                       # soft edge): two views that place a detail a little apart then never both paint it (no doubled face,
                       # badge or buttons), and they still blend at the seam between them. 0: every view blends (the old way)
HEAD_NEAR = 0.85       # the same on the head: a face is painted from the one view that sees each spot most squarely (a seam
                       # between two views rather than both blended, which doubles eyes when the views place them apart)
HAND_NEAR = 0.75       # ... and on the hands
COS_PAINT = 0.35       # a view paints a point only where it sees the surface at least this squarely (the cosine of the angle):
                       # flatter, one picture pixel would be smeared over many texels; such points are filled instead
DETAIL = 15.0          # the mirror fill copies a colour only when it is within this of its neighbourhood's colour there (0..255
                       # a channel, the mean of the three): a one-sided detail (a badge on one sleeve) is not copied across


@dataclass
class Made:
    pos: np.ndarray            # (n, 3) working frame: Z up, facing -Y, feet on z = 0
    uv: np.ndarray             # (n, 2) 0..1, (0, 0) the picture's top left
    faces: np.ndarray          # (m, 3)
    texture: np.ndarray        # (s, s, 3) uint8
    height: float
    fits: list                 # core.fit.Fit per view
    stats: dict = field(default_factory=dict)
    notes: list = field(default_factory=list)
    subject: object = None
    pictures: list = field(default_factory=list)   # core.generate.Picture per view, at its fit
    evened: list = field(default_factory=list)     # the views as painted from (their light evened when that was on)
    scale: float = 1.0         # player units per voxel (place())
    off: np.ndarray | None = None   # the voxel offset (place())
    zshift: float = 0.0        # how far the cut-down mesh was lowered onto z = 0 after place()
    size: int = 512
    name: str = "model"
    power: float = 2.0         # the painting's view weighting (paint())
    fill: str = "mirror"
    even_light: bool = True
    blank: np.ndarray | None = None   # (s * s,) bool: texels that take no picture's colour (backdrop was found there): spread from around
    own: tuple | None = None   # (a part per point, the views' part outlines): paint by part (_own_pixels); None: not
    bends: list | None = None  # meet.bends: how each picture is bent to meet the others
    limb: np.ndarray | None = None    # carve.seam_limbs per point, when the arms were cut off the body: which points are an arm's
    pos_paint: np.ndarray | None = None   # where each point was in the pictures when the shape was changed to fit the skeleton
                                          # (painting and the look use these, so the texture stays where the pictures put it)

    def paint_pos(self):
        return self.pos if self.pos_paint is None else self.pos_paint

    def to_voxels(self, pos_work):
        return (np.asarray(pos_work, dtype=np.float64) + np.array([0.0, 0.0, self.zshift])) / self.scale + self.off


def place(carved, height: float):
    """(positions in player units, the scale, the offset in voxels): P = (V - off) * scale."""
    V = carved.verts
    off = np.array([(V[:, 0].min() + V[:, 0].max()) * 0.5, (V[:, 1].min() + V[:, 1].max()) * 0.5, V[:, 2].min()])
    s = float(height) / float(carved.voxels)
    return (V - off) * s, s, off


def fit_of(view, k: float, shift: float, scale: float, off) -> F.Fit:
    """Where a point of the placed mesh lands in the view's crop (core.fit.Fit: a similarity with no roll and no bend)."""
    a = math.radians(view.angle)
    r = np.array([math.cos(a), math.sin(a)])
    s = k / scale
    tx = view.mid + shift + k * float(off[:2] @ r)
    ty = view.bottom - k * float(off[2])
    return F.Fit(view.angle, s, 0.0, tx, ty)


def subject(name: str, pos, uv, faces, size: int, height: float):
    """The BMP generator's Subject for a mesh with one texture slot and no picture of its own."""
    P = pos[faces]
    N = MD.smooth_normals(pos, faces)
    slot = MD.TexSlot(name, size, size, None, tris=len(faces))
    sub = MD.Subject(name, "mesh", name, P.astype(np.float32), N.astype(np.float32), uv[faces].astype(np.float32),
                     np.zeros(len(faces), dtype=np.int32), [slot], "carved", "-y", 0.0, float(height), [])
    sub.preview = (sub.pos, sub.nor, sub.uv, sub.tex)
    return sub


RING_REACH = 4.0        # voxels: how far apart two points of the ring over an armpit may be and still become one


def build(carved, views, name: str = "model", height: float = 72.0, triangles: int = 2000, size: int = 512,
          even_light: bool = True, fill: str = "mirror", log=print, evened=None, unwarp=None) -> Made:
    """The carved surface (carved.verts, in voxels) made a game mesh and painted. Each view's place comes from the carving
    (its scale, middle line and shift, feet), for this mesh's own offset. evened: the views' evened pictures, when made once."""
    P, scale, off = place(carved, height)
    head_z = HEAD * height
    weight = np.where(P[:, 2] >= head_z - 0.03 * height, HEAD_DETAIL, 1.0)
    hands = getattr(carved, "hands", None) or {}
    un = getattr(carved, "unwarp", None)

    def to_work(V):
        return ((V if un is None else un.forward(V)) - off) * scale
    from mg import carve as C
    target = int(triangles)
    for side, h in hands.items():
        # the carved hand goes: it is given next to none of the budget, the built one's triangles are kept free
        o = h["wrist"]
        seam = [s for s in carved.seams if s[4] == side][0]
        V = carved.verts if un is None else un(carved.verts)
        on = (seam[5] * (V[:, 0] - C.seam_x(seam, V[:, 1], V[:, 2])) > 0.0) & (V[:, 2] >= seam[0] - 0.5) & (np.linalg.norm(V - o, axis=1) < 1.6 * h["length"])
        weight[on & ((V - o) @ h["axis"] > 0.12 * h["length"])] = 0.02
        target -= len(h["faces"]) + 20
    limb = C.seam_limbs(carved) if carved.seams else None
    got = CT.cut(P, carved.faces, target, weight, group=limb, hold=C.RING, reach=RING_REACH * scale)
    p, f, limb = got if limb is not None else got + (None,)
    p = np.asarray(p, dtype=np.float64)
    f = np.asarray(f, dtype=np.int64)
    p, f, limb = no_crumbs(p, f, limb)
    if hands:
        from mg import hand as HD
        p, f, limb = HD.graft(p, f, hands, to_work, limb, log)
    zshift = float(p[:, 2].min())
    p[:, 2] -= zshift
    log("cut down: %d triangles, %d points" % (len(f), len(p)))
    region = (p[f].mean(axis=1)[:, 2] >= head_z).astype(np.int64)
    pos, uv, faces, source = UW.unwrap(p, f, region, {1: HEAD_TEXELS}, int(size), log)
    fits = [shifted(fit_of(v, k, sh, scale, off), zshift) for v, k, sh in zip(views, carved.k, carved.shifts)]
    m = Made(pos, uv, faces, None, float(height), fits, {}, [], None, [], [], scale, np.asarray(off, dtype=np.float64), zshift,
             int(size), name, 2.0, fill, even_light)
    m.limb = None if limb is None else limb[source]
    if unwarp is not None:
        # the carving was reshaped (mg/body.py): paint from where each point was before, in the pictures' frame
        m.pos_paint = (unwarp(m.to_voxels(pos)) - m.off) * scale - np.array([0.0, 0.0, zshift])
    return repaint(m, views, log=log, evened=evened)


def no_crumbs(p, f, limb=None, share: float = 0.02):
    """What the cut down to the budget leaves of a small hollow or a thin web: a flat piece of its own, two sheets back to back with nothing
    between, floating in or beside the body. Pieces with under `share` of the triangles and next to no volume go."""
    lab = np.arange(len(p))
    while True:
        m = lab.copy()
        least = lab[f].min(axis=1)
        for k in range(3):
            np.minimum.at(m, f[:, k], least)
        m = m[m]
        if (m == lab).all():
            break
        lab = m
    piece = lab[f[:, 0]]
    a, b, c = (p[f[:, k]] - p.mean(axis=0) for k in range(3))
    vol = np.bincount(piece, np.einsum("ij,ij->i", a, np.cross(b, c)) / 6.0, minlength=len(p))
    many = np.bincount(piece, minlength=len(p))
    go = (many < share * len(f)) & (np.abs(vol) < 1e-4 * np.abs(vol).max())
    if not (go & (many > 0)).any():
        return p, f, limb
    f = f[~go[piece]]
    used = np.unique(f)
    at = np.zeros(len(p), dtype=np.int64)
    at[used] = np.arange(len(used))
    return p[used], at[f], None if limb is None else np.asarray(limb)[used]


def shifted(fit, dz: float):
    """A view's place for a mesh lowered by dz (a point at z - dz lands where z did)."""
    return F.Fit(fit.angle, fit.s, 0.0, fit.tx, fit.ty - fit.s * dz)


def repaint(m, views, log=print, evened=None, power=None, fits=None):
    """The mesh painted again from the views at its places (fits), with paint(): a new Made of the same shape."""
    import copy
    from mg import depth as DP
    n = copy.copy(m)
    if power is not None:
        n.power = power
    if fits is not None:
        n.fits = list(fits)
    n.subject = subject(n.name, n.paint_pos(), n.uv, n.faces, n.size, n.height)
    n.pictures = [G.Picture("%s (%s)" % (v.source or "view", v.label), v.rgb, v.alpha, ft) for v, ft in zip(views, n.fits)]
    tex, st, ev = paint(n.subject, n.pictures, n.power, n.fill, n.even_light, evened or (m.evened or None), log,
                        own=None if n.own is None else (n.own[0][n.faces],) + tuple(n.own[1:]), blank=n.blank, bends=n.bends,
                        plain=bool(DP.guesses(views)))
    n.texture, n.stats, n.evened = tex, st, ev
    return n


def paint(sub, pics, power: float = 2.0, fill: str = "mirror", even_light: bool = True, evened=None, log=print,
          own=None, blank=None, bends=None, plain=False):
    """The texture from the views (the BMP generator's projection, core/project.py, weighted here): every texel's point is
    read in every view that sees it, weighted by cos^power of the angle to that view times the figure's alpha (power 2 is
    the BMP generator's own; a higher power lets the most square-on view win and smears less where views disagree). A texel
    (plain: pictures are missing, and no badge or button is carried onto the sides they would show) seen too little is filled: first mirrored from the other side of the body (x to -x) where that was seen, then spread over
    the surface from what was seen, never left grey. The islands are grown a few texels. Returns (texture, stats, evened)."""
    from core import fill as FL
    from core import imgops as I
    from core import light as L
    from core import project as PR
    if evened is None:
        evened = [L.even(p.rgb, p.matte)[0] if even_light else p.rgb for p in pics]
    s = sub.slots[0]
    fr = PR.fragments(sub, 0)
    nf, ntex = len(fr.tid), s.width * s.height
    C = np.zeros((nf, 3))
    Wp = np.zeros(nf)
    W = np.zeros(nf)
    got = []
    for n_, (p, e) in enumerate(zip(pics, evened)):
        c, w, _, _ = look_up(sub, fr, p, e, None if own is None else own[1][n_], None if own is None else own[0], () if own is None else own[2:],
                             None if bends is None else bends[n_])
        if blank is not None:
            w = np.where(blank[fr.texel], 0.0, w)
        got.append((c, w))
    best = np.max([w for _, w in got], axis=0) if got else np.zeros(nf)
    near = np.where(fr.P[:, 2] >= HEAD * sub.height, max(HEAD_NEAR, NEAR_BEST), NEAR_BEST) if NEAR_BEST > 0 else None
    if own is not None and near is not None:
        from mg import parts as PT             # a hand's fingers and plates, like a face, are never two pictures at once
        near = np.where(np.isin(own[0], (PT.INDEX["hand L"], PT.INDEX["hand R"])).all(axis=1)[fr.tid], np.maximum(near, HAND_NEAR), near)
    for c, w in got:
        if NEAR_BEST > 0:
            share = w / np.maximum(best, 1e-12)
            keep = np.clip((share - near) / (1.0 - near) * 2.0, 0.0, 1.0)
        else:
            keep = 1.0
        wp = (w ** (power / 2.0)) * keep
        C += c * wp[:, None]
        Wp += wp
        W += w * keep
    cnt = fr.count
    covered = cnt > 0
    Wt = np.bincount(fr.texel, weights=W, minlength=ntex)
    Wpt = np.bincount(fr.texel, weights=Wp, minlength=ntex)
    Ct = np.stack([np.bincount(fr.texel, weights=C[:, k], minlength=ntex) for k in range(3)], axis=1)
    per = np.where(covered, Wt / np.maximum(cnt, 1), 0.0)
    seen_t = covered & (per >= G.SEEN)
    fcol = C / np.maximum(Wp, 1e-12)[:, None]
    fseen = W > 1e-6
    allP = sub.pos.reshape(-1, 3).astype(np.float64)
    lo, hi = allP.min(axis=0), allP.max(axis=0)
    blend_t = covered & (per < G.FULL)
    need = blend_t[fr.texel]
    Fv = np.zeros((nf, 3))
    mir = np.zeros(nf, dtype=bool)
    if need.any() and fseen.any():
        idx = np.nonzero(need)[0]
        if fill == "mirror":
            mid = float(np.median(allP[:, 0]))
            if own is None:
                mc, found = FL.mirror_fill(fr.P[fseen], fcol[fseen], W[fseen], fr.P[need], lo, hi, mid)
            else:
                # the hip takes the other hip's colour, not the glove's beside it: each part only from its mirror part
                kind = limb_of(fr, own[0])
                mc, found = np.zeros((len(idx), 3)), np.zeros(len(idx), dtype=bool)
                for mine, other in ((0, 0), (1, 2), (2, 1)):
                    q, s_ = kind[idx] == mine, fseen & (kind == other)
                    if q.any() and s_.any():
                        mc[q], found[q] = FL.mirror_fill(fr.P[s_], fcol[s_], W[s_], fr.P[idx[q]], lo, hi, mid)
            if DETAIL > 0 and found.any():
                # what the mirror would copy, against the colour of the neighbourhood it comes from: a one-sided detail
                # (a badge, a pocket's edge) stands out from it and is not copied; that spot is spread from around it
                src = fr.P[need].copy()
                src[:, 0] = 2.0 * mid - src[:, 0]
                around = FL.surface_fill(fr.P[fseen], fcol[fseen], W[fseen], src, lo, hi, cells=16)
                smooth_here = np.abs(mc - around).mean(axis=1) <= DETAIL
                found = found & smooth_here
            Fv[idx[found]] = mc[found]
            mir[idx[found]] = True
        rest = need & ~mir
        if rest.any():
            Fv[rest] = (along_surface(sub, fr, fcol, np.where(fseen, W, 0.0), rest, lo, hi) if own is None else
                        round_body(fr, fcol, np.where(fseen, W, 0.0), rest, own[0], sub.height, plain))
    elif need.any():
        Fv[need] = 128.0
    proj = Ct / np.maximum(Wpt, 1e-12)[:, None]
    w0 = np.where(blend_t, G.SEEN * cnt, 0.0)
    Ft = np.stack([np.bincount(fr.texel, weights=Fv[:, k], minlength=ntex) for k in range(3)], axis=1) / np.maximum(cnt, 1)[:, None]
    final = (proj * Wt[:, None] + w0[:, None] * Ft) / np.maximum(Wt + w0, 1e-12)[:, None]
    img = np.zeros((ntex, 3))
    img[covered] = final[covered]
    img = img.reshape(s.height, s.width, 3)
    img, grown = I.grow(img, covered.reshape(s.height, s.width), max(2, s.width // 64))
    img = FL.fill_flat(img, grown)
    mir_t = np.bincount(fr.texel, weights=mir.astype(np.float64), minlength=ntex) >= np.maximum(cnt, 1) * 0.5
    ncov = max(1, int(covered.sum()))
    st = {"seen": float(seen_t.sum()) / ncov, "mirrored": float((covered & mir_t & ~seen_t).sum()) / ncov,
          "filled": float((covered & ~seen_t & ~mir_t).sum()) / ncov, "power": power, "fill": fill}
    log("texture (%dx%d, views weighted by cos^%g): seen %.1f%%, mirrored %.1f%%, filled %.1f%%"
        % (s.width, s.height, power, 100 * st["seen"], 100 * st["mirrored"], 100 * st["filled"]))
    return I.to_uint8(img), st, evened


HAND_FIT = (0.5, 2.0)  # onto_hand: the picture's hand is laid over the model's when it is this much as large, up and down and across


def look_up(sub, fr, p, rgb, own_i, tri_parts, tops=(), bend=None):
    """What one picture gives every fragment: (its colour, the weight it counts with, the picture's place it was read at (X, Y)). own_i: that
    picture's sure outlines, or None to take everything. bend: how that picture is bent to meet the others (meet.Bend)."""
    from core import imgops as I
    from core import project as PR
    dm = PR.depth_map(sub, p.fit.angle, 1024)
    matte = G.inner_matte(p.matte)
    X, Y = p.fit.forward(fr.P)
    if bend is None:
        c, w = PR.project(fr, dm, p.fit, rgb, matte, sub.height)
    else:
        _, w = PR.project(fr, dm, p.fit, rgb, np.ones_like(matte), sub.height)
        X, Y = bend.move(X, Y, np.zeros(len(X), dtype=np.int64) if tri_parts is None else limb_of(fr, tri_parts))
        c, inside = I.sample(rgb.astype(np.float64), X, Y)
        w = w * np.clip(I.sample(matte.astype(np.float64), X, Y)[0], 0.0, 1.0) * inside
    if COS_PAINT > 0:
        w = np.where(w >= COS_PAINT ** 2, w, 0.0)
    if own_i is not None:
        w = np.where(_own_pixels(fr, tri_parts, own_i, X, Y, *tops), w, 0.0)
        onto_hand(sub, fr, dm, p, rgb, matte, own_i, tri_parts, c, w, X, Y)
    return c, w, X, Y


def onto_hand(sub, fr, dm, p, rgb, matte, lab, tri_parts, c, w, X, Y):
    """The hands' fragments read anew (c, w, X, Y changed in place). A built hand never covers the drawn one exactly: read straight
    through, a knuckle's shade lands beside the knuckle and the fingertips on the trousers. So what the model shows of its hand in this
    picture is laid over what the picture surely shows of it: their heights, then their two edges at every height."""
    from dataclasses import replace
    from core import imgops as I
    from core import project as PR
    from mg import parts as PT
    t = np.asarray(tri_parts, dtype=np.int64)
    for side in "LR":
        H = PT.INDEX["hand %s" % side]
        idx = np.nonzero(((t == H).sum(axis=1) == 3)[fr.tid])[0]
        m = lab == H
        if len(idx) < 30 or m.sum() < 30:
            continue
        one = replace(fr, tid=fr.tid[idx], texel=fr.texel[idx], P=fr.P[idx], N=fr.N[idx])
        # (a bend moves a whole arm's colours; the hand is laid over by its own outlines, from its place unbent)
        _, seen = PR.project(one, dm, p.fit, rgb, np.ones_like(matte), sub.height)
        vis = seen > 0
        if vis.sum() < 30:
            continue
        x, y = p.fit.forward(one.P)
        # the hand's rows: the model's and the picture's
        y0, y1 = float(y[vis].min()), float(y[vis].max())
        r = np.nonzero(m.sum(axis=1) >= 2)[0]
        if not len(r) or y1 - y0 < 3:
            continue
        q0, q1 = float(r.min()) + 0.5, float(r.max()) + 0.5
        n = 24
        at = np.clip((y - y0) / (y1 - y0) * n, 0, n - 1e-6).astype(np.int64)
        a0, a1 = np.full(n, np.inf), np.full(n, -np.inf)
        np.minimum.at(a0, at[vis], x[vis])
        np.maximum.at(a1, at[vis], x[vis])
        b0, b1 = np.full(n, np.nan), np.full(n, np.nan)
        for k in range(n):
            z = np.nonzero(m[int(np.clip(round(q0 + (k + 0.5) / n * (q1 - q0) - 0.5), 0, len(m) - 1))])[0]
            if len(z) >= 2:
                b0[k], b1[k] = z.min() + 0.5, z.max() + 0.5
        ea, eb = np.isfinite(a0) & (a1 > a0), np.isfinite(b0)
        if ea.sum() < 4 or eb.sum() < 4:
            continue
        k = np.arange(n)
        even = lambda e, ok: np.convolve(np.pad(np.interp(k, k[ok], e[ok]), 2, mode="edge"), np.ones(5) / 5.0, mode="valid")  # noqa: E731
        a0, a1, b0, b1 = even(a0, ea), even(a1, ea), even(b0, eb), even(b1, eb)
        tall, broad = (q1 - q0) / (y1 - y0), float(np.median((b1 - b0) / np.maximum(a1 - a0, 1.0)))
        if not (HAND_FIT[0] <= tall <= HAND_FIT[1] and HAND_FIT[0] <= broad <= HAND_FIT[1]):
            continue
        u = np.clip((y - y0) / (y1 - y0), 0.0, 1.0)
        g = u * n - 0.5
        A0, A1, B0, B1 = (np.interp(g, k, e) for e in (a0, a1, b0, b1))
        nx = B0 + np.clip((x - A0) / np.maximum(A1 - A0, 0.5), 0.0, 1.0) * (B1 - B0)
        ny = q0 + u * (q1 - q0)
        h_, w_ = lab.shape
        on = m[np.clip(np.floor(ny).astype(np.int64), 0, h_ - 1), np.clip(np.floor(nx).astype(np.int64), 0, w_ - 1)]
        col, inside = I.sample(rgb.astype(np.float64), nx, ny)
        wt = np.where(on & inside, seen, 0.0)
        c[idx], w[idx] = col, np.where(wt >= COS_PAINT ** 2, wt, 0.0)
        X[idx], Y[idx] = nx, ny


def _own_pixels(fr, tri_parts, lab, X, Y, tops=None):
    """Per fragment (read at the picture's X, Y), whether the picture surely shows its own part there: an arm's or a hand's only where the part outline has that
    arm or hand, everything else's only where it has neither, and nothing's where the outline is not sure (parts.UNSURE, below 0).
    (A hand drawn a little thinner than the picture's would otherwise leave its rim painted on the thigh behind it, and the
    trousers on the hand.) tops: how high each arm was taken off the body; above that arm and body are one surface, and a strap
    that runs over both is painted as it is seen. A triangle with corners on both is that surface as well, wherever it is: either's
    pixels will do (else a torn line of the vest's colour runs round a sleeve where the shoulder begins)."""
    mine = limb_of(fr, tri_parts)
    t = _limb_table()[np.asarray(tri_parts, dtype=np.int64)]
    low, high = t.min(axis=1)[fr.tid], t.max(axis=1)[fr.tid]
    also = np.where(high == mine, low, high)                         # the other of the two parts its corners are of (or the same one)
    L = np.where(lab < 0, -1, _limb_table()[np.maximum(lab, 0).astype(np.int64)])
    h, w = lab.shape
    c = np.clip(np.floor(X).astype(np.int64), 0, w - 1)
    r = np.clip(np.floor(Y).astype(np.int64), 0, h - 1)
    here = L[r, c]
    ok = (here == mine) | (here == also)
    # a pixel beside another part's is a blend of the two: only pixels whose neighbours are their own part's (or backdrop) count
    for dr, dc in ((0, 1), (0, -1), (1, 0), (-1, 0)):
        rr, cc = np.clip(r + dr, 0, h - 1), np.clip(c + dc, 0, w - 1)
        ok &= (L[rr, cc] == mine) | (L[rr, cc] == also) | (lab[rr, cc] == 0)
    if tops is not None:
        t = np.array([-np.inf, tops[0], tops[1]])
        limit = np.maximum(t[mine], np.where(here > 0, t[np.maximum(here, 0)], np.where(here < 0, t.max(), -np.inf)))
        ok |= fr.P[:, 2] >= limit
    return ok


def _limb_table():
    """Per part: 1 the left arm and hand, 2 the right ones, 0 everything else."""
    from mg import parts as PT
    limb = np.zeros(len(PT.PARTS), dtype=np.int64)
    for k, side in ((1, "L"), (2, "R")):
        limb[[PT.INDEX["arm %s" % side], PT.INDEX["hand %s" % side]]] = k
    return limb


def limb_of(fr, tri_parts):
    """Per fragment: 1 the left arm's, 2 the right arm's, 0 the body's (the part of two of its triangle's corners)."""
    t = _limb_table()[np.asarray(tri_parts, dtype=np.int64)]
    return np.where((t == 1).sum(axis=1) >= 2, 1, np.where((t == 2).sum(axis=1) >= 2, 2, 0))[fr.tid]


ROUND = (240, 240)     # round_body: places round a part, heights over the whole figure
ROUND_SURE = 0.15      # ... and the least weight a picture must have seen a place with to be copied from


ALONE = (25.0, 0.35)   # ... plain: a colour this far off its row's usual one (levels), on less than this share of it, is a badge or a button


def round_body(fr, col, W, rest, tri_parts, height, plain=False):
    """Colours for the fragments `rest` that no view saw, taken round the part they are on at their own height: a belt goes on as a
    belt under the arm, with its edges, where a spread over the surface would fade it into the jacket. Each part (trunk, head, each
    leg, each arm) is unrolled round its middle; an unknown place takes the nearest known colour of its row, evened over a few rows
    by their median (which keeps a belt's edge and drops a fold's streak). plain: what stands alone in its row is not carried round (ALONE)."""
    from mg import parts as PT
    group = np.zeros(len(PT.PARTS), dtype=np.int64)
    for p, i in PT.INDEX.items():
        group[i] = 6 if p == "worn" else 1 if p == "head" else 0 if p in ("none", "torso", "skirt") else (2 if p.endswith("L") else 3) + (2 if p.startswith(("arm", "hand")) else 0)
    g = group[np.asarray(tri_parts, dtype=np.int64)]
    tg = np.where(g[:, 1] == g[:, 2], g[:, 1], g[:, 0])              # two of the three corners', else the first's
    of = tg[fr.tid]
    out = np.zeros((len(fr.tid), 3))
    NT, dz = ROUND[0], float(height) / ROUND[1]
    for k in np.unique(of[rest]):
        mine = np.nonzero(of == k)[0]
        P, w = fr.P[mine], W[mine]
        r = np.floor((P[:, 2] - P[:, 2].min()) / dz).astype(np.int64)
        n = int(r.max()) + 1
        mid = np.zeros((n, 2))
        for a in (0, 1):
            l_, h_ = np.full(n, np.inf), np.full(n, -np.inf)
            np.minimum.at(l_, r, P[:, a])
            np.maximum.at(h_, r, P[:, a])
            ok = np.isfinite(l_)
            m = np.interp(np.arange(n), np.nonzero(ok)[0], 0.5 * (l_[ok] + h_[ok]))
            mid[:, a] = np.convolve(np.pad(m, 6, mode="edge"), np.ones(13) / 13.0, mode="valid")
        at = r * NT + np.floor((np.arctan2(P[:, 1] - mid[r, 1], P[:, 0] - mid[r, 0]) / (2.0 * np.pi) + 0.5) * NT).astype(np.int64) % NT
        use = np.where(w > ROUND_SURE, w, 0.0)
        if use.max() <= 0:
            use = w
        if use.max() <= 0:                                          # no picture shows this part: the figure's usual colour
            out[mine] = np.median(col[W > 0], axis=0)
            continue
        den = np.bincount(at, weights=use, minlength=n * NT)
        img = np.stack([np.bincount(at, weights=use * col[mine][:, a], minlength=n * NT) for a in range(3)], axis=1) / np.maximum(den, 1e-12)[:, None]
        img, known = img.reshape(n, NT, 3), (den > 0).reshape(n, NT)
        num, cnt = np.zeros_like(img), np.zeros((n, NT))
        for d in range(-2, 3):
            q = np.roll(known, d, axis=1)
            num += np.roll(img, d, axis=1) * q[..., None]
            cnt += q
        soft = num / np.maximum(cnt, 1.0)[..., None]
        rows = np.nonzero(known.sum(axis=1) >= 3)[0]
        rows = rows if len(rows) else np.nonzero(known.any(axis=1))[0]
        take = np.zeros_like(img)
        for s in rows:
            j = np.nonzero(known[s])[0]
            if plain:
                off = np.abs(img[s, j] - np.median(img[s, j], axis=0)).mean(axis=1) > ALONE[0]
                if 0 < off.mean() < ALONE[1]:
                    near = np.zeros(NT, dtype=bool)
                    for d in range(-4, 5):
                        near[(j[off] + d) % NT] = True
                    j = j[~near[j]] if (~near[j]).any() else j
            d = np.abs(np.arange(NT)[:, None] - j[None, :])
            take[s] = soft[s, j[np.argmin(np.minimum(d, NT - d), axis=1)]]
        take = take[rows[np.abs(np.arange(n)[:, None] - rows[None, :]).argmin(axis=1)]]
        pad = np.pad(take, ((3, 3), (0, 0), (0, 0)), mode="edge")
        take = np.median(np.stack([pad[q:q + n] for q in range(7)]), axis=0)
        out[mine] = take.reshape(-1, 3)[at]
    return np.clip(out[rest], 0.0, 255.0)


def along_surface(sub, fr, col, W, rest, lo, hi):
    """Colours for the fragments `rest` that no view saw, spread from the seen ones along the surface (never through the air: the
    inner side of a sleeve takes the sleeve's colour, not the belt's beside it). Each point of the mesh takes the colour seen
    in its triangles; a point with none takes its neighbours' (the smoothest colour over the surface: a Laplace solve)."""
    from core import fill as FL
    T = sub.pos.astype(np.float64)
    _, wid = np.unique(np.round(T.reshape(-1, 3) / 1e-4).astype(np.int64), axis=0, return_inverse=True)
    wid = wid.reshape(-1, 3)
    n = int(wid.max()) + 1
    if n > 5000:
        return FL.surface_fill(fr.P[W > 0], col[W > 0], W[W > 0], fr.P[rest], lo, hi)
    t = T[fr.tid]
    e1, e2, d = t[:, 1] - t[:, 0], t[:, 2] - t[:, 0], fr.P - t[:, 0]
    a, b, c = (e1 * e1).sum(1), (e1 * e2).sum(1), (e2 * e2).sum(1)
    r1, r2 = (d * e1).sum(1), (d * e2).sum(1)
    det = np.maximum(a * c - b * b, 1e-18)
    u, v = (c * r1 - b * r2) / det, (a * r2 - b * r1) / det
    B = np.clip(np.stack([1 - u - v, u, v], axis=1), 0.0, 1.0)
    B /= np.maximum(B.sum(axis=1, keepdims=True), 1e-9)
    vid = wid[fr.tid]
    den = np.zeros(n)
    num = np.zeros((n, 3))
    for k in range(3):
        w = B[:, k] * W
        den += np.bincount(vid[:, k], weights=w, minlength=n)
        for q in range(3):
            num[:, q] += np.bincount(vid[:, k], weights=w * col[:, q], minlength=n)
    e = np.concatenate([wid[:, [0, 1]], wid[:, [1, 2]], wid[:, [2, 0]]])
    e = np.unique(np.sort(e, axis=1), axis=0)
    e = e[e[:, 0] != e[:, 1]]
    X = np.zeros((n, 3))
    X[wid.reshape(-1)] = T.reshape(-1, 3)
    g = 1.0 / np.maximum(np.linalg.norm(X[e[:, 0]] - X[e[:, 1]], axis=1), 1e-3)
    A = np.zeros((n, n))
    np.add.at(A, (e[:, 0], e[:, 1]), -g)
    np.add.at(A, (e[:, 1], e[:, 0]), -g)
    diag = -A.sum(axis=1)
    hold = 100.0 * diag.mean() * np.clip(den / 2.0, 0.0, 1.0)
    # a piece of the surface no view saw at all takes the colour nearest in space (held just enough to decide it)
    piece = np.arange(n)
    while True:
        m = piece.copy()
        np.minimum.at(m, e[:, 0], piece[e[:, 1]])
        np.minimum.at(m, e[:, 1], piece[e[:, 0]])
        if (m == piece).all():
            break
        piece = m
    blind = np.bincount(piece, weights=den, minlength=n)[piece] <= 0
    far = np.zeros((n, 3)) + (col * W[:, None]).sum(axis=0) / max(float(W.sum()), 1e-12)
    if blind.any():
        far[blind] = FL.surface_fill(fr.P[W > 0], col[W > 0], W[W > 0], X[blind], lo, hi)
    tiny = 1e-5 * diag.mean()
    A[np.arange(n), np.arange(n)] = diag + hold + tiny
    rhs = hold[:, None] * num / np.maximum(den, 1e-12)[:, None] + tiny * far
    x = np.linalg.solve(A, rhs)
    return np.clip(np.einsum("nk,nkc->nc", B[rest], x[vid[rest]]), 0.0, 255.0)


def look(made, texture_rgb=None) -> dict:
    """The BMP generator's look check: the textured mesh drawn at each view's place, with its texture's own colours and no light,
    compared with the view inside its figure (colour off, bad share, shape off, for the head band and the body)."""
    from core import look as LK
    return LK.compare(made.subject, made.pictures, [made.texture if texture_rgb is None else texture_rgb], made.evened)


def silhouette_overlap(made, views) -> list:
    """Per view: the made mesh's outline drawn at the view's place against the figure's (alpha over a half), intersection over
    union, in the crop's own pixels."""
    out = []
    for v, ft in zip(views, made.fits):
        h, w = v.alpha.shape
        sil = F.silhouette(made.pos[made.faces], ft, w, h, with_warp=False)
        out.append(F.iou(sil, v.alpha > 0.5))
    return out


# ---- files ------------------------------------------------------------------------------------------------------------------
def write_obj(path: str, pos, uv, faces, texture_file: str) -> None:
    """Wavefront .obj with its .mtl beside it: Y up, the character facing +Z (an image-to-3D service's frame)."""
    stem = os.path.splitext(os.path.basename(path))[0]
    mtl = os.path.splitext(path)[0] + ".mtl"
    with open(mtl, "w", encoding="ascii", newline="\n") as fm:
        fm.write("newmtl %s\nKd 1 1 1\nmap_Kd %s\n" % (stem, os.path.basename(texture_file)))
    lines = ["# made by the H9 Model Generator from pictures", "mtllib %s" % os.path.basename(mtl), "o %s" % stem]
    lines += ["v %.5f %.5f %.5f" % (x, z, -y) for x, y, z in pos]
    lines += ["vt %.6f %.6f" % (u, 1.0 - v) for u, v in uv]
    lines.append("usemtl %s" % stem)
    lines += ["f %d/%d %d/%d %d/%d" % (a + 1, a + 1, b + 1, b + 1, c + 1, c + 1) for a, b, c in faces]
    with open(path, "w", encoding="ascii", newline="\n") as fo:
        fo.write("\n".join(lines) + "\n")


def eight_bit(rgb: np.ndarray, dither: bool = False):
    """(indices (h, w) uint8, palette (256, 3) uint8): the texture cut to 256 colours by Pillow's median cut, refined by a few
    rounds of k-means (a fraction of a second, where the BMP generator's palette refinement takes most of a minute on 512 x 512)."""
    img = Image.fromarray(np.ascontiguousarray(rgb, dtype=np.uint8))
    q = img.quantize(256, method=Image.Quantize.MEDIANCUT, kmeans=3,
                     dither=Image.Dither.FLOYDSTEINBERG if dither else Image.Dither.NONE)
    pal = np.zeros((256, 3), np.uint8)
    p = np.asarray(q.getpalette()[:768], np.uint8).reshape(-1, 3)
    pal[:len(p)] = p
    return np.asarray(q, dtype=np.uint8), pal


def save(made, out: str, name: str, dither: bool = False) -> dict:
    os.makedirs(out, exist_ok=True)
    files = {}
    png = os.path.join(out, name + ".png")
    Image.fromarray(made.texture).save(png)
    files["png"] = png
    idx, pal = eight_bit(made.texture, dither)
    bmp = os.path.join(out, name + ".bmp")
    with open(bmp, "wb") as f:
        f.write(O.bmp_bytes(idx, pal))
    files["bmp"] = bmp
    obj = os.path.join(out, name + ".obj")
    write_obj(obj, made.pos, made.uv, made.faces, png)
    files["obj"] = obj
    files["mtl"] = os.path.splitext(obj)[0] + ".mtl"
    return files


def check_pictures(made, views, folder: str) -> list:
    """Per view: the figure with the made mesh's outline over it (orange), NAME_check/view_<n>_<side>.png."""
    os.makedirs(folder, exist_ok=True)
    out = []
    for n, (v, ft) in enumerate(zip(views, made.fits)):
        img = F.overlay(v.rgb, v.alpha, made.pos[made.faces], ft)
        p = os.path.join(folder, "view_%d_%s.png" % (n, v.label))
        Image.fromarray(img).save(p)
        out.append(p)
    return out


# ---- the mesh's own repairs (mg/repair.py tries them) -------------------------------------------------------------------------
def edges(faces: np.ndarray, pos: np.ndarray):
    """(open edges: one triangle, a hole's border; pinched edges: more than two triangles, where the surface touches itself) of
    the welded surface."""
    key = np.round(pos / 1e-4).astype(np.int64)
    _, wid = np.unique(key, axis=0, return_inverse=True)
    wf = wid.reshape(-1)[faces]
    e = np.sort(np.concatenate([wf[:, [0, 1]], wf[:, [1, 2]], wf[:, [2, 0]]]), axis=1)
    _, cnt = np.unique(e, axis=0, return_counts=True)
    return int((cnt == 1).sum()), int((cnt > 2).sum())


def split_seams(m, bone_of_vertex: np.ndarray, depth: np.ndarray):
    """Every edge between points on two bones split at its middle, the new point on the bone nearer the root (depth), the
    triangles cut to match (1 to 2, 3 or 4): a bend then folds across a narrower band. Returns (Made, bones)."""
    import copy
    pos, uv, faces = m.pos, m.uv, m.faces
    key = np.round(pos / 1e-4).astype(np.int64)
    _, wid = np.unique(key, axis=0, return_inverse=True)
    wid = wid.reshape(-1)
    B = bone_of_vertex
    mids = {}
    pp = m.paint_pos()
    newp, newu, newb, newq = [pos], [uv], [B], [pp]
    count = len(pos)

    def mid(a, b):
        nonlocal count
        k = (min(a, b), max(a, b))
        if k not in mids:
            mids[k] = count
            count += 1
            newp.append(((pos[a] + pos[b]) * 0.5)[None])
            newq.append(((pp[a] + pp[b]) * 0.5)[None])
            newu.append(((uv[a] + uv[b]) * 0.5)[None])
            ba, bb = B[a], B[b]
            newb.append(np.array([ba if depth[ba] <= depth[bb] else bb]))
        return mids[k]
    out = []
    for f in faces:
        a, b, c = int(f[0]), int(f[1]), int(f[2])
        cut = [B[a] != B[b], B[b] != B[c], B[c] != B[a]]
        if not any(cut):
            out.append((a, b, c))
            continue
        ab = mid(a, b) if cut[0] else None
        bc = mid(b, c) if cut[1] else None
        ca = mid(c, a) if cut[2] else None
        if ab is not None and bc is not None and ca is not None:
            out += [(a, ab, ca), (ab, b, bc), (ca, bc, c), (ab, bc, ca)]
        elif ab is not None and bc is not None:
            out += [(ab, b, bc), (a, ab, bc), (a, bc, c)]
        elif bc is not None and ca is not None:
            out += [(bc, c, ca), (b, bc, ca), (b, ca, a)]
        elif ca is not None and ab is not None:
            out += [(ca, a, ab), (c, ca, ab), (c, ab, b)]
        elif ab is not None:
            out += [(a, ab, c), (ab, b, c)]
        elif bc is not None:
            out += [(b, bc, a), (bc, c, a)]
        else:
            out += [(c, ca, b), (ca, a, b)]
    n = copy.copy(m)
    n.pos = np.concatenate(newp)
    n.uv = np.concatenate(newu)
    n.faces = np.array(out, dtype=np.int64)
    n.pos_paint = None if m.pos_paint is None else np.concatenate(newq)
    if m.limb is not None:
        # between two points of an arm or its hand: the arm's; on its edge to the body: the body's
        e = np.array(list(mids), dtype=np.int64).reshape(-1, 2)
        a, b = m.limb[e[:, 0]], m.limb[e[:, 1]]
        arm = lambda q: np.where(q > 4, q - 4, np.where(q > 2, 0, q))            # noqa: E731
        n.limb = np.concatenate([m.limb, np.where(arm(a) == arm(b), np.where(a == b, a, arm(a)), 0).astype(m.limb.dtype)])
    return n, np.concatenate(newb)


def refit(m, views, log=print):
    """Each view's place searched again around where the carving put it (its offset across and up by whole pixels, its scale
    by 1%), for the made mesh's outline to meet the figure's best (intersection over union). Returns (fits, overlaps)."""
    fits, ovs = [], []
    tris = m.paint_pos()[m.faces]
    for v, ft in zip(views, m.fits):
        h, w = v.alpha.shape
        target = v.alpha > 0.5

        def score(f):
            return F.iou(F.silhouette(tris, f, w, h, with_warp=False), target)
        best, sc = ft, score(ft)
        for _ in range(2):
            moved = False
            for cand in ([F.Fit(best.angle, best.s, 0.0, best.tx + d, best.ty) for d in (-2, -1, 1, 2)]
                         + [F.Fit(best.angle, best.s, 0.0, best.tx, best.ty + d) for d in (-2, -1, 1, 2)]
                         + [F.Fit(best.angle, best.s * k, 0.0, best.tx, best.ty) for k in (0.99, 1.01)]):
                c = score(cand)
                if c > sc + 1e-4:
                    best, sc, moved = cand, c, True
            if not moved:
                break
        fits.append(best)
        ovs.append(sc)
    return fits, ovs

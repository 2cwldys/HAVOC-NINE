"""Fewer pictures than the carving needs: what no picture shows comes from the donor's own body.

Outlines give a body's shape only from two lines of sight at least. A front, a back, a front and a back (one outline, mirrored) or one
three quarter view is a single one: how deep the figure is, nobody has drawn. Here that is guessed, height by height:

  1. bend()     two pictures of one line of sight are drawn a little apart (a back turned by some degrees). The second one is bent, row by
                row, onto the first one's outline, so both paint one and the same body
  2. rough()    a first body: every stretch of the figure in a row as deep as the donor is at that height for its width. It only
                serves to find the donor's pose and the part outlines (mg/parts.py)
  3. fitted()   then part by part (trunk and coat, head, each arm, each leg): the donor's cross-section at that height, scaled until it is
                as wide as the picture shows the part, at the donor's place in depth. A coat's skirt the donor does not have goes on from
                the hips and widens FLARE as much in depth as across: neither flat nor a barrel. A limb no picture shows is the
                other side's, mirrored

  4. legs()     the legs under a long coat's hem are pieces of their own that go on inside it up to the thighs: hung on the hem, every step
                would tear it

Every picture's own outline still cuts the result, as in any carving. With two lines of sight or more nothing here is used.
guesses() says in plain words what is a guess and which picture would help most. Nothing is set per picture or donor. ASCII only.
"""
from __future__ import annotations

import math

import numpy as np

from mg import carve as C

CHAINS = {"body": ("torso", "skirt"), "head": ("head",), "arm L": ("arm L", "hand L"), "arm R": ("arm R", "hand R"),
          "leg L": ("leg L", "foot L"), "leg R": ("leg R", "foot R")}
OTHER = {"arm L": "arm R", "arm R": "arm L", "leg L": "leg R", "leg R": "leg L"}
BOXY = {"body": 2.5, "head": 2.2}      # the cross-section's exponent: 2 an ellipse, more is squarer
FLARE = 0.75            # a skirt widens this much in depth for what it widens across
SKIRT = (0.55, 0.75)    # ... and is at least and at most this deep for its width
SCALE = (0.6, 1.5)      # the donor's depth is scaled at least and at most this much ...
FOOT = (0.8, 1.2)       # ... and a foot's this much (a boot's width says little of its length)
ARM = 1.1               # an arm is at most this deep for its width
HEAD = (0.95, 1.2)      # whatever is above the shoulders (a head, a scarf, a collar) is at least and at most this deep for its width
EVEN = 2.0              # the cross-sections are evened over this many voxels up and down
INSIDE = 0.6            # legs(): how far up from the knee to the hips a leg goes on inside the coat
HIDDEN = 0.6            # a limb less than this much as wide as the other one is partly hidden: the other one's is taken


def needed(views) -> bool:
    """Whether the pictures are from one line of sight only."""
    return len(C.groups(views)) < 2


def _has(views):
    a = [math.radians(v.angle) for v in views]
    return {"front": any(math.cos(x) > 0.3 for x in a), "back": any(math.cos(x) < -0.3 for x in a), "side": any(abs(math.sin(x)) > 0.9 for x in a),
            "left": any(math.sin(x) > 0.3 for x in a), "right": any(math.sin(x) < -0.3 for x in a), "square": any(abs(math.cos(x)) > 0.9 for x in a)}


def guesses(views) -> list:
    """[(what is a guess, the picture that would settle it)], the one that helps most first; [] when the pictures show every side."""
    h = _has(views)
    out = []
    if needed(views):
        if h["square"]:
            out.append(("no side picture: the depth is guessed from the donor's body", "a side picture"))
        else:
            out.append(("only one line of sight: the width and the depth are guessed from the donor's body", "a front picture"))
    if not h["front"]:
        out.append(("no front picture: the front is painted with the colours at its edges", "a front picture"))
    if not h["back"]:
        out.append(("no back picture: the back is painted with the front's colours carried round the body", "a back picture"))
    if (h["left"] or h["right"]) and not h["square"]:
        out.append(("the far side is the near one mirrored", "a front picture"))
    return out


def line(views) -> str:
    """The one line the log, the window and the command line show; empty when nothing is a guess."""
    g = guesses(views)
    return "guessed: %s. %s would help most" % ("; ".join(w for w, _ in g), g[0][1][0].upper() + g[0][1][1:]) if g else ""


# ---- 1. two pictures of one outline ------------------------------------------------------------------------------------------
def _gauss(y, s):
    n = int(math.ceil(3 * s))
    g = np.exp(-0.5 * (np.arange(-n, n + 1) / s) ** 2)
    return np.convolve(np.pad(y, n, mode="edge"), g / g.sum(), mode="valid")


def _ends(m):
    """Each row's first and last figure column (edges), nan where the row has none."""
    any_ = m.any(axis=1)
    a = np.where(any_, m.argmax(axis=1), np.nan)
    b = np.where(any_, m.shape[1] - m[:, ::-1].argmax(axis=1), np.nan)
    return a, b


def _slow(y, tall):
    """The slow part of a curve down the figure: where one picture's hand ends a little higher than the other's, its edge jumps and the
    cloth beside it must not."""
    n = max(1, int(round(0.06 * tall)))
    pad = np.pad(y, n, mode="edge")
    return _gauss(np.median(np.lib.stride_tricks.sliding_window_view(pad, 2 * n + 1), axis=1), max(1.0, 0.03 * tall))


SPOT = (12.0, 60.0)     # clean(): a spot this near to the backdrop's colour, in surroundings at least this far from it (levels)


def clean(v, log=print):
    """Small spots of backdrop the cut-out left inside the figure (between two fingers, through a buckle) take the colours around them: with
    one picture a side no other one paints over them. The outline stays. Cloth of the backdrop's own colour is left alone."""
    if v.back is None:
        return v
    import copy
    from core import imgops as I
    fig = v.alpha > 0.5
    off = np.abs(v.rgb.astype(np.float64) - v.back).mean(axis=2)
    lab, n = I.label(fig & (off <= max(SPOT[0], 3.0 * float((v.matte or {}).get("spread", 2.0)))), 8)
    bad = np.zeros_like(fig)
    for k in range(1, n + 1):
        m = lab == k
        if m.sum() > 0.003 * fig.sum():
            continue
        ring = I.dilate(m, 4) & ~I.dilate(m, 2) & fig
        if ring.any() and float(np.median(off[ring])) >= SPOT[1]:
            bad |= m
    if not bad.any():
        return v
    w = copy.copy(v)
    wide = I.dilate(bad, 2) & fig
    near, got = I.grow(v.rgb, fig & ~wide, 12, wide)
    w.rgb = np.where((wide & got)[..., None], I.to_uint8(near), v.rgb).astype(np.uint8)
    log("pictures: %s: %d pixels of backdrop inside the figure painted over with the colours around them" % (v.label, int(bad.sum())))
    return w


def bend(views, log=print) -> list:
    """The views, those opposite to the leading one (the front, when it is there) bent onto its outline."""
    import copy
    from mg import paths
    paths.bmpgen()
    from core import alpha as AL
    from core import imgops as I
    lead = max(views, key=lambda v: math.cos(math.radians(v.angle)))
    out = []
    for v in views:
        if v is lead or round(v.angle - lead.angle) % 360 != 180:
            out.append(v)
            continue
        s = v.height_px / lead.height_px
        h, w = max(2, int(round(lead.alpha.shape[0] * s))), max(2, int(round(lead.alpha.shape[1] * s)))
        a = np.clip(I.resize(lead.alpha[:, ::-1].astype(np.float32), w, h, smooth=True), 0.0, 1.0).astype(np.float32)
        fy, fx = h / float(lead.alpha.shape[0]), w / float(lead.alpha.shape[1])
        n = copy.copy(v)
        n.top, n.bottom, n.mid = lead.top * fy, lead.bottom * fy, (lead.alpha.shape[1] - lead.mid) * fx
        ys = v.top + (np.arange(h) + 0.5 - n.top) / (n.bottom - n.top) * v.height_px
        L, R = (e - n.mid for e in _ends(a > 0.5))
        l_, r_ = (e[np.clip(np.floor(ys).astype(np.int64), 0, v.alpha.shape[0] - 1)] - v.mid for e in _ends(v.alpha > 0.5))
        ok = np.isfinite(L) & np.isfinite(l_) & (R - L > 2) & (r_ - l_ > 2)
        at = np.arange(h)
        if ok.sum() < 10:
            out.append(v)
            continue
        dl, dr = (_slow(np.interp(at, at[ok], q[ok]), v.height_px) for q in (l_ - L, r_ - R))
        L, R = np.interp(at, at[ok], L[ok]), np.interp(at, at[ok], R[ok])
        x = np.arange(w) + 0.5 - n.mid
        t = (x[None, :] - L[:, None]) / (R - L)[:, None]
        X = v.mid + x[None, :] + dl[:, None] * (1.0 - np.clip(t, 0, 1)) + dr[:, None] * np.clip(t, 0, 1)
        Y = np.broadcast_to(ys[:, None], X.shape)
        own, _ = I.sample(v.alpha.astype(np.float64), X.ravel(), Y.ravel())
        flat, _ = I.sample(v.alpha.astype(np.float64), np.broadcast_to(v.mid + x[None, :], X.shape).ravel(), Y.ravel())
        # only the figure's colours, carried on past its own edge
        rgb, _ = I.sample(AL.solid_colours(v.rgb, v.alpha)[0].astype(np.float64), np.clip(X, 0.5, v.alpha.shape[1] - 0.5).ravel(), Y.ravel())
        fig = a > 0.5
        iou = [float((fig & (q.reshape(h, w) > 0.5)).sum()) / max(1, int((fig | (q.reshape(h, w) > 0.5)).sum())) for q in (flat, own)]
        n.rgb, n.alpha = I.to_uint8(rgb.reshape(h, w, 3)), a
        n.like = n.doubt = np.zeros(a.shape, dtype=bool)
        n.back = None
        log("pictures: the %s bent onto the %s's outline, by up to %.0f px (they agree %.3f, were %.3f)"
            % (v.label, lead.label, max(np.abs(dl - np.median(dl)).max(), np.abs(dr - np.median(dr)).max()), iou[1], iou[0]))
        out.append(n)
    return out


# ---- the donor, height by height ---------------------------------------------------------------------------------------------
def _standing(mdl, vox):
    """The donor's mesh in its first standing pose (else at rest), facing the pictures' way, in voxels: (points, part of each)."""
    from mg import paths
    paths.bmpgen()
    from core import model as MD
    from mg import rig as RG
    from mg import skel as SK
    cand = RG.poses(mdl)
    seq = cand[1][2] if len(cand) > 1 else None
    bw = RG.pose_matrices(mdl, seq)
    tris, bones = RG.ref_mesh(mdl, bw)
    if len(tris) == 0:
        raise ValueError("the donor has no mesh to take a body's depth from")
    deg, _ = MD._facing_turn(RG._facing(mdl, seq, tris))
    P, B = RG._samples(MD._turn(tris.reshape(-1, 3), deg).reshape(-1, 3, 3), bones, 6)
    lo, hi = P[:, 2].min(), P[:, 2].max()
    mid = RG._waist(P, lo, hi)
    return (P - np.array([mid[0], mid[1], lo])) * (vox / (hi - lo)), _parts(SK.Skel(mdl, bw, tris, bones), B)


def _parts(sk, B):
    from mg import parts as PT
    table = np.zeros(sk.mdl.nbones, dtype=np.int64)
    for b in range(sk.mdl.nbones):
        table[b] = PT.INDEX.get(PT.part_of_bone(sk, int(sk.carrier[b])), PT.INDEX["torso"])
    return table[B]


def _slices(P, vox):
    """Per voxel of height: (x0, x1, y0, y1) of the points there, nan where there are none. The outermost 2% are left out (a strap's end)."""
    out = np.full((vox, 4), np.nan)
    o = np.argsort(P[:, 2])
    P = P[o]
    for k in range(vox):
        a, b = np.searchsorted(P[:, 2], (k - 1.0, k + 2.0))
        if b - a >= 8:
            q = P[a:b]
            out[k] = np.concatenate([np.percentile(q[:, 0], (2, 98)), np.percentile(q[:, 1], (2, 98))])
    return out


def _whole(q):
    """Gaps filled between the known heights, the ends carried on; None when nothing is known."""
    ok = np.isfinite(q[:, 0])
    if ok.sum() < 3:
        return None
    at = np.arange(len(q))
    return np.stack([np.interp(at, at[ok], c[ok]) for c in q.T], axis=1)


# ---- 2. the first body -------------------------------------------------------------------------------------------------------
def _rows(v, vox):
    """The view's figure at each voxel of height: the pixel rows, and the pixels a voxel."""
    k = v.height_px / float(vox)
    return np.clip(np.floor(v.bottom - (np.arange(vox) + 0.5) * k).astype(np.int64), 0, v.alpha.shape[0] - 1), k


def _draw(rings, vox, R):
    """The cross-sections [(height, centre x, y, half x, half y, exponent, the view's axis, ends across or None)] as a soft body (0..1, a half at its surface)."""
    xs = np.arange(-R, R) + 0.5
    A = np.zeros((2 * R, 2 * R, vox), dtype=np.float64)
    for k, cx, cy, rx, ry, n, e_u, ends in rings:
        c, s = e_u
        x, y = xs[:, None] - cx, xs[None, :] - cy
        if n < 0:                                           # (along the view's own axes)
            x, y = x * c + y * s, -x * s + y * c
        e = (np.abs(x / max(rx, 0.6)) ** abs(n) + np.abs(y / max(ry, 0.6)) ** abs(n)) ** (1.0 / abs(n))
        a = np.clip(0.5 + (1.0 - e) * max(min(rx, ry), 0.6), 0.0, 1.0)
        if ends is not None:                                # (the trunk ends where the arm before it begins)
            u = xs[:, None] * c + xs[None, :] * s
            a = np.minimum(a, np.clip(0.5 + np.minimum(u - ends[0], ends[1] - u), 0.0, 1.0))
        A[:, :, k] = np.maximum(A[:, :, k], a)
    return A


def rough(v, P, part, vox, R):
    from mg import parts as PT
    th = math.radians(v.angle)
    c, s = math.cos(th), math.sin(th)
    body = ~np.isin(part, [PT.INDEX[p] for p in PT.PARTS if p.startswith(("arm", "hand"))])
    q = _whole(_slices(np.stack([P[:, 0] * c + P[:, 1] * s, -P[:, 0] * s + P[:, 1] * c, P[:, 2]], axis=1)[body], vox))
    rows, k = _rows(v, vox)
    rings = []
    for z in range(vox):
        m = np.concatenate([[False], v.alpha[rows[z]] > 0.5, [False]])
        e = np.nonzero(m[1:] != m[:-1])[0].reshape(-1, 2)
        wide, deep = max(q[z, 1] - q[z, 0], 1.0), max(q[z, 3] - q[z, 2], 1.0)
        for a, b in e:
            ru, cu, cd = 0.5 * (b - a) / k, (0.5 * (a + b) - v.mid) / k, 0.5 * (q[z, 2] + q[z, 3])
            if ru < 0.6:
                continue
            rings.append((z, cu * c - cd * s, cu * s + cd * c, ru + 0.75, min(ru * np.clip(deep / wide, 0.45, 1.3), 0.6 * deep), -2.5, (c, s), None))
    return _draw(rings, vox, R)


# ---- 3. part by part ---------------------------------------------------------------------------------------------------------
def _hem(on, rows, fig, k):
    """The skirt's outline carried down to where the figure parts into two legs: the part outlines end it at the donor's hem or knees."""
    zs = [z for z in range(len(rows)) if on["body"][rows[z]].any()]
    if not zs:
        return
    for z in range(min(zs) - 1, -1, -1):
        x = np.nonzero(fig[rows[z]])[0]
        both = all(on[n][rows[z]].any() for n in ("leg L", "leg R"))
        if not both or len(x) < 2 or np.diff(x).max() > max(1.0, 0.5 * k):
            return
        r = slice(rows[z + 1] + 1, rows[z] + 1)
        for n in ("leg L", "leg R"):
            on["body"][r] |= on[n][r]
            on[n][r] = False


def _behind(u, on, rows, k):
    """The trunk's ends (u, per height) where an arm or a hand lies against it: carried on behind it between the heights where it is free."""
    out = u.copy()
    arms = on["arm L"] | on["arm R"]
    near = max(2, int(round(k)))
    for e in (0, 1):
        free = np.zeros(len(u), dtype=bool)
        for z in np.nonzero(np.isfinite(u[:, 0]))[0]:
            x = np.nonzero(on["body"][rows[z]])[0]
            q = arms[rows[z], max(0, x.min() - near):x.min()] if e == 0 else arms[rows[z], x.max() + 1:x.max() + 1 + near]
            free[z] = not q.any()
        at = np.nonzero(free)[0]
        if len(at) < 2:
            continue
        z = np.arange(at.min(), at.max() + 1)
        w = np.interp(z, at, u[at, e])
        out[z, e] = np.fmin(w, u[z, e]) if e == 0 else np.fmax(w, u[z, e])
    return np.where(np.isfinite(u), out, np.nan)


def fitted(v, lab, P, part, hips, top, vox, R, log=print):
    """The body from one view's part outlines and the donor's points (in the pictures' voxels). hips, top: the hips' and shoulders' height."""
    from mg import parts as PT
    th = math.radians(v.angle)
    c, s = math.cos(th), math.sin(th)
    rows, k = _rows(v, vox)
    ids = {n: [PT.INDEX[p] for p in ps] for n, ps in CHAINS.items()}
    on = {n: np.isin(lab, q) for n, q in ids.items()}
    _hem(on, rows, v.alpha > 0.5, k)
    # above the shoulders all is head: the part outlines end it at the donor's chin, the picture's may sit lower or be wrapped up
    high = rows[min(vox - 1, int(round(top)))]
    on["head"][:high] |= on["body"][:high]
    on["body"][:high] = False
    above = P[:, 2] >= top
    mine = {n: np.isin(part, q) for n, q in ids.items()}
    mine["head"] |= mine["body"] & above
    donor = {n: _slices(P[q], vox) for n, q in mine.items()}
    feet = _slices(P[np.isin(part, [PT.INDEX["foot L"], PT.INDEX["foot R"]])], vox)
    skirt = np.isfinite(donor["body"][:, 0])                # where the donor itself has a trunk or a coat
    full = {n: _whole(q) for n, q in donor.items()}
    legs = [full[n] for n in ("leg L", "leg R") if full[n] is not None]
    seen = {}
    for n, ps in CHAINS.items():
        u = np.full((vox, 2), np.nan)
        for z in range(vox):
            x = np.nonzero(on[n][rows[z]])[0]
            if len(x) >= max(1.0, k):
                u[z] = (x.min() - v.mid) / k, (x.max() + 1 - v.mid) / k
        seen[n] = u
    hips = int(np.clip(round(hips), 1, vox - 1))
    sect, said = {}, []
    cut = seen["body"]
    seen["body"] = _behind(cut, on, rows, k)
    for n, u in seen.items():
        ok = np.isfinite(u[:, 0])
        d = full[n]
        if ok.sum() < 3 or d is None:
            continue
        zs = np.nonzero(ok)[0]
        ru, cu = 0.5 * (u[zs, 1] - u[zs, 0]), 0.5 * (u[zs, 1] + u[zs, 0])
        rx, ry = np.maximum(0.5 * (d[zs, 1] - d[zs, 0]), 0.5), np.maximum(0.5 * (d[zs, 3] - d[zs, 2]), 0.5)
        cx, cy = 0.5 * (d[zs, 1] + d[zs, 0]), 0.5 * (d[zs, 3] + d[zs, 2])
        q = ru / np.maximum(np.sqrt((rx * c) ** 2 + (ry * s) ** 2), 0.5)
        foot = np.isfinite(feet[zs, 0]) if n.startswith("leg") else np.zeros(len(zs), dtype=bool)
        held = np.where(foot, np.clip(q, *FOOT), np.clip(q, *SCALE))
        X, Y = (rx * q, ry * held) if abs(c) >= abs(s) else (rx * held, ry * q)
        if n.startswith("arm") and abs(c) >= abs(s):
            Y = np.minimum(Y, ARM * X)
        if n == "head":
            Y = np.clip(Y, HEAD[0] * X, HEAD[1] * X) if abs(c) >= abs(s) else Y
        if n == "body":
            low = zs < hips
            if low.any() and (~low).any():
                h = np.nonzero(~low)[0][:5]                 # just above the hips
                hx, hy, hc = float(np.median(X[h])), float(np.median(Y[h])), float(np.median(cy[h]))
                g = np.zeros(len(zs))
                a, b = np.full(len(zs), -0.9 * min(hx, hy)), np.full(len(zs), 2.0 * float(vox))
                for _ in range(40):                         # how much wider than the hips, for the width the picture shows
                    g = 0.5 * (a + b)
                    over = np.sqrt(((hx + g) * c) ** 2 + ((hy + FLARE * g) * s) ** 2) > ru
                    a, b = np.where(over, a, g), np.where(over, g, b)
                sx, sy = hx + g, hy + FLARE * g
                own = skirt[zs] & (rx * 2.0 >= 0.8 * (d[hips, 1] - d[hips, 0]))           # the donor wears one as well
                sx, sy = np.where(own, X, sx), np.where(own, Y, sy)
                sy = np.clip(sy, SKIRT[0] * sx, SKIRT[1] * sx)
                hem = int(zs.min())
                stand = float(np.mean([0.5 * (l_[hem, 2] + l_[hem, 3]) for l_ in legs])) if legs else hc
                f = np.clip((hips - zs) / max(1.0, float(hips - hem)), 0.0, 1.0)
                sc = np.where(own, cy, hc + f * 0.5 * (stand - hc))
                X, Y, cy = np.where(low, sx, X), np.where(low, sy, Y), np.where(low, sc, cy)
                if hips - hem > 0.1 * vox:
                    said.append("a skirt %.2f as deep as wide at its hem%s" % (Y[0] / max(X[0], 1e-6), ", the donor's" if own[0] else ""))
        cd = -cx * s + cy * c
        Cx, Cy = cu * c - cd * s, cu * s + cd * c
        at = np.arange(zs.min(), zs.max() + 1)
        # what the picture shows (across) stays as it is, what is guessed (in depth) is evened
        shown = (True, False, True, False) if abs(c) >= abs(s) else (False, True, False, True)
        sect[n] = at, np.stack([np.interp(at, zs, w) if q else _gauss(np.interp(at, zs, w), EVEN) for w, q in zip((Cx, Cy, X, Y), shown)], axis=1)
    # a limb the pictures do not show, or only a strip of it: the other one, mirrored
    if abs(s) > 0.3:
        mid = float(np.median(sect["body"][1][:, 0])) if "body" in sect else 0.0
        for n, o in OTHER.items():
            if o in sect and (n not in sect or np.median(sect[n][1][:, 2]) < HIDDEN * np.median(sect[o][1][:, 2]) or len(sect[n][0]) < 0.5 * len(sect[o][0])):
                at, w = sect[o]
                sect[n] = at, w * np.array([-1.0, 1.0, 1.0, 1.0]) + np.array([2.0 * mid, 0.0, 0.0, 0.0])
                said.append("the %s mirrored from the other side" % n)
    rings = []
    for n, (at, w) in sect.items():
        for z, (Cx, Cy, X, Y) in zip(at, w):
            ends = (cut[z, 0] - 0.75, cut[z, 1] + 0.75) if n == "body" and np.isfinite(cut[z, 0]) else None
            rings.append((int(z), Cx, Cy, X + 0.75 * abs(c), Y + 0.75 * abs(s), BOXY.get(n, 2.0), (c, s), ends))
    log("depth: from the donor's body, part by part: %s" % ", ".join(
        "%s %.2f" % (n, float(np.median(w[:, 3] / np.maximum(w[:, 2], 0.5)))) for n, (_, w) in sect.items()) + " as deep as wide" +
        ("; " + "; ".join(said) if said else ""))
    return _draw(rings, vox, R), sect


def legs(c, sect, P, part, hips, knee, log=print):
    """The carving with the legs taken off a long coat's hem and given back as pieces of their own (c.legs); unchanged without such a coat."""
    from mg import parts as PT
    if "body" not in sect or any(n not in sect for n in ("leg L", "leg R")):
        return c
    hem = int(sect["body"][0].min())
    top = int(round(knee + INSIDE * (hips - knee)))
    if hips - hem < 0.18 * c.voxels or top < hem + 3 or min(int(sect[n][0].min()) for n in ("leg L", "leg R")) > hem - 3:
        return c
    F = c.occupancy
    out = []
    xs = np.arange(-c.R, c.R) + 0.5
    for n in ("leg L", "leg R"):
        at, w = sect[n]
        at, w = at[at < hem], w[at < hem]
        if len(at) < 3:
            return c
        d = _whole(_slices(P[np.isin(part, [PT.INDEX[p] for p in CHAINS[n]])], c.voxels))
        if d is None:
            return c
        z = np.arange(hem, top + 1)
        mid = np.stack([0.5 * (d[:, 0] + d[:, 1]), 0.5 * (d[:, 2] + d[:, 3])], axis=1)
        # from its place at the hem over to the donor's leg, as thick as it is at the hem and a little more toward the thigh
        e = w[-3:].mean(axis=0)
        f = np.clip((z - hem) / max(1.0, knee - hem), 0.0, 1.0)[:, None]
        r = np.minimum(np.minimum(e[2], e[3] * 1.2) * (1.0 + 0.25 * f[:, 0]), 0.45 * np.abs(mid[z, 0] - mid[z, 0].mean()).max() + 0.05 * c.voxels)
        rings = [(int(k), q[0], q[1], q[2] + 0.75, q[3], 2.0, (1.0, 0.0), None) for k, q in zip(at, w)]
        rings += [(int(k), m[0], m[1], q, q, 2.0, (1.0, 0.0), None) for k, m, q in zip(z, e[:2] * (1.0 - f) + mid[z] * f, r)]
        A = _draw(rings, c.voxels, c.R) - 0.5
        A[:, :, :hem] = np.where(F[:, :, :hem] > 0, np.maximum(F[:, :, :hem], -0.5), np.minimum(A[:, :, :hem], F[:, :, :hem]))
        other = sect["leg R" if n == "leg L" else "leg L"][1]
        half = 0.5 * (np.median(w[:, 0]) + np.median(other[:, 0]))
        A[:, :, :hem] = np.where(((xs - half) * np.sign(np.median(w[:, 0]) - half) > 0)[:, None, None], A[:, :, :hem], -0.5)
        v, t = C.surface_nets(C.manifold(A.astype(np.float32)), (-c.R, -c.R, 0.0))
        out.append((C.taubin(v, t, c.smooth) if c.smooth else v, t))
    F = F.copy()
    F[:, :, :hem] = -0.5
    c.legs = out
    c = C.resurface(c, F, log=lambda m: None)
    log("legs: two pieces of their own inside the coat, up to %.2f of the height (its hem is at %.2f)" % (top / float(c.voxels), hem / float(c.voxels)))
    return c


def carve(views, voxels, skeleton, pose: str = "match", log=print):
    """(the carving, the views it belongs to) for pictures of one line of sight: see the top of this file."""
    from mg import mesh as M
    from mg import parts as PT
    from mg import rig as RG
    if skeleton is None:
        raise ValueError("pictures from one line of sight need a donor's body for what they do not show: give a donor model (--donor) or the "
                         "game's ts folder (--game), or add a side picture")
    quiet = lambda m: None  # noqa: E731
    log(line(views))
    views = bend([clean(v, log) for v in views], log)
    lead = max(views, key=lambda v: math.cos(math.radians(v.angle)))
    mdl = RG.load(skeleton)
    P, part = _standing(mdl, voxels)
    c1 = C.carve(views, voxels, align=False, log=quiet, guess=lambda R: rough(lead, P, part, voxels, R))
    made = M.build(c1, views, "rough", log=quiet)
    b = RG.bind(mdl, made.pos, made.faces, pose, quiet)
    lab = PT.outlines([lead], _only(made, views.index(lead)), b, c1, quiet)[0]
    pts, bones = RG._samples(b.fit.tris, b.fit.bones, 6)
    Q = made.to_voxels(RG.to_work(pts, b.fit.xf))
    hip = [b.skel.org[q] for q in (b.skel.bone("thigh", "L"), b.skel.bone("thigh", "R")) if q is not None]
    arm = [b.skel.org[q] for q in (b.skel.bone("upperarm", "L"), b.skel.bone("upperarm", "R")) if q is not None]
    up = lambda os, else_: float(np.mean([made.to_voxels(RG.to_work(o[None], b.fit.xf))[0, 2] for o in os])) if os else else_ * voxels  # noqa: E731
    hips, top = up(hip, 0.5), up(arm, 0.8) + 0.03 * voxels
    knees = [b.skel.org[q] for q in (b.skel.bone("calf", "L"), b.skel.bone("calf", "R")) if q is not None]
    part, got = _parts(b.skel, bones), {}

    def guess(R):
        A, got["sect"] = fitted(lead, lab, Q, part, hips, top, voxels, R, log)
        return A

    c = C.carve(views, voxels, align=False, log=log, guess=guess)
    return legs(c, got["sect"], Q, part, hips, up(knees, 0.28), log), views


def _only(made, i):
    """The made mesh with one view's place only (the part outlines ask for a place a view)."""
    import copy
    m = copy.copy(made)
    m.fits, m.pictures = [made.fits[i]], [made.pictures[i]]
    return m

"""The base body (mg/basemesh.py) fitted to the pictures: the body of --shape blender.

    1  placed   the base body put in the carving's frame (mesh.place: player units, feet on z = 0, the carving's middle), as
                tall as the carving; so every view's place (mesh.fit_of) is the carving's and nothing is fitted again
    2  posed    the arms turned about the shoulders and the legs about the hips, and the sliders (gender, muscle, weight and the
                measure targets of basemesh.MEASURES) searched one at a time, a few rounds with smaller steps, for the best
                mean overlap of its outline with every view's figure
    3  outlines each view moves the points it sees side on (their normal across its line of sight) sideways to meet its
                figure's outline along the picture's rows, the moves of all views averaged, smoothed over the surface and
                taken a share at a time; so clothes (a coat, a vest, baggy trousers) come from the pictures, and a side no picture
                shows keeps the base body's shape instead of a visual hull's. The head, the hands and the feet move less.

ASCII only.
"""
from __future__ import annotations

import math
import time
from dataclasses import dataclass, field

import numpy as np

from mg import basemesh as BM
from mg import mesh as M

HALF = 0.5                # the outlines are compared at half the crops' size while searching
ROUNDS = 3                # rounds of the slider search, each with half the steps of the one before
OUTLINE_PASSES = 10       # passes of the outline step
OUTLINE_SHARE = 0.6       # of each pass's averaged move, taken
OUTLINE_MOST = 6.0        # the most a point moves in one pass, units
SMOOTH = 6                # rounds of smoothing of each pass's moves over the surface
SIDE_ON = 0.45            # a point is side on to a view when |normal . line of sight| is below this
QUIET = {"head": 0.25, "hands": 1.0, "feet": 0.4}   # how much of the outline step these parts take
BY_PARTS = True      # the outline step part by part (PARTS)
RIGID = ("hands",)   # parts moved whole by the outline step (each side by the mean of its points' moves): a hand goes onto the
                     # picture's hand without its fingers being bent apart

# (slider, lowest, highest, first step): the macros 0..1, the measures -1..1
SLIDERS = [("arms", -60.0, 40.0, 12.0), ("legs", -10.0, 15.0, 4.0), ("gender", 0.0, 1.0, 0.25), ("muscle", 0.0, 1.0, 0.25),
           ("weight", 0.0, 1.0, 0.25)] + [(k, -1.0, 1.0, 0.5) for k in BM.MEASURES]


# MakeHuman's bones whose chains are turned onto the skeleton's limbs, (bone, the bone at its far end) per limb
LIMBS = (("upperarm01.L", "lowerarm01.L", "upperarm", "forearm", "L"), ("lowerarm01.L", "wrist.L", "forearm", "hand", "L"),
         ("upperarm01.R", "lowerarm01.R", "upperarm", "forearm", "R"), ("lowerarm01.R", "wrist.R", "forearm", "hand", "R"),
         ("upperleg01.L", "lowerleg01.L", "thigh", "calf", "L"), ("lowerleg01.L", "foot.L", "calf", "foot", "L"),
         ("upperleg01.R", "lowerleg01.R", "thigh", "calf", "R"), ("lowerleg01.R", "foot.R", "calf", "foot", "R"))
LIMBS_ALL = sorted({x for l in LIMBS for x in l[:2]})


def _turn(a, b):
    """The rotation that takes direction a to direction b (both 3-vectors)."""
    a = a / max(np.linalg.norm(a), 1e-12)
    b = b / max(np.linalg.norm(b), 1e-12)
    v = np.cross(a, b)
    c = float(a @ b)
    s = float(np.linalg.norm(v))
    if s < 1e-9:
        return np.eye(3)
    K = np.array([[0.0, -v[2], v[1]], [v[2], 0.0, -v[0]], [-v[1], v[0], 0.0]])
    return np.eye(3) + K + K @ K * ((1.0 - c) / (s * s))


def repose(f, sk, to_work, log=print):
    """(the fitted body's points with every limb carried onto the skeleton's bones in its pose, per limb how far its joint
    moved and how much it turned). Each segment (upper arm, forearm, thigh, calf) is mapped onto its bone: its joint onto the
    skeleton's joint, its direction onto the bone's, its length (along the bone only, not its girth) onto the bone's; a hand
    or a foot follows its forearm or calf onto the skeleton's wrist or ankle. Every point blends these by MakeHuman's own
    weights (the torso stays as fitted), so the body bends where the skeleton bends. sk: skel.Skel in the pose; to_work:
    model space to the working frame."""
    pos = f.pos.copy()
    heads = to_work(np.asarray(sk.org))
    out = np.zeros_like(pos)
    wsum = np.zeros(len(pos))
    told = {}
    ends = {"lowerarm01.L": "wrist.L", "lowerarm01.R": "wrist.R", "lowerleg01.L": "foot.L", "lowerleg01.R": "foot.R"}
    for bone, far, role, far_role, side in LIMBS:
        b0, b1 = sk.bone(role, side), sk.bone(far_role, side)
        if b0 is None or b1 is None or bone not in f.joints or far not in f.joints:
            continue
        h, t = f.joints[bone], f.joints[far]
        H, T = heads[b0], heads[b1]
        R = _turn(t - h, T - H)
        u = (t - h) / max(np.linalg.norm(t - h), 1e-12)
        k = np.linalg.norm(T - H) / max(np.linalg.norm(t - h), 1e-12)
        v = pos - h
        v = v + (k - 1.0) * (v @ u)[:, None] * u[None, :]
        mapped = v @ R.T + H
        w = np.clip(f.chains[bone] - f.chains[far], 0.0, 1.0)
        out += w[:, None] * mapped
        wsum += w
        if bone in ends and ends[bone] in f.chains:
            # the hand or foot: carried by the segment's turn from MakeHuman's wrist or ankle onto the skeleton's
            we = np.clip(f.chains[ends[bone]], 0.0, 1.0)
            out += we[:, None] * ((pos - t) @ R.T + T)
            wsum += we
        ang = float(np.degrees(np.arccos(np.clip(((t - h) @ (T - H)) / max(np.linalg.norm(t - h) * np.linalg.norm(T - H), 1e-12),
                                                 -1.0, 1.0))))
        told["%s %s" % (side, role)] = (float(np.linalg.norm(H - h)), ang, k)
    rest = np.clip(1.0 - wsum, 0.0, 1.0)
    pos = (out + rest[:, None] * pos) / np.maximum(wsum + rest, 1e-9)[:, None]
    log("repose: limbs onto the skeleton's bones (joint moved, turned, length): %s"
        % ", ".join("%s %.1f u %.0f deg x%.2f" % (n, d, a, k) for n, (d, a, k) in told.items()))
    return pos, {n: a for n, (d, a, k) in told.items()}


def _below(bone):
    side = bone[-2:]
    order = {"upperarm01": ("lowerarm01", "wrist"), "lowerarm01": ("wrist",), "upperleg01": ("lowerleg01", "foot"),
             "lowerleg01": ("foot",)}
    return [b + side for b in order.get(bone[:-2], ())]


@dataclass
class Fitted:
    pos: np.ndarray               # (n, 3) the body's points, working frame placed as the carving (mesh.place), feet on 0
    quads: np.ndarray             # (q, 4) into pos
    params: dict
    overlap: list                 # per view, after
    overlap_sliders: list         # per view, after the slider search, before the outline step
    overlap_start: list           # per view, the default body placed
    parts: dict = field(default_factory=dict)   # head, hands, feet: per point 0..1
    notes: list = field(default_factory=list)
    seconds: float = 0.0

    def tris(self) -> np.ndarray:
        q = self.quads
        return np.concatenate([q[:, [0, 1, 2]], q[:, [0, 2, 3]]])


def _frame(carved, height):
    P, scale, off = M.place(carved, height)
    return P, scale, off


def _fits(views, carved, scale, off):
    return [M.fit_of(v, k, sh, scale, off) for v, k, sh in zip(views, carved.k, carved.shifts)]


def _targets(views):
    out = []
    for v in views:
        a = (v.alpha > 0.5).astype(np.float32)
        h, w = a.shape
        hh, ww = int(h * HALF), int(w * HALF)
        y = (np.arange(hh) / HALF).astype(np.int64)
        x = (np.arange(ww) / HALF).astype(np.int64)
        out.append(a[np.ix_(y, x)] > 0.5)
    return out


def _overlaps(tris_pos, fits, targets):
    """Per view, the outline's overlap with the half size figure (the search's measure)."""
    from core import fit as F
    out = []
    for ft, tg in zip(fits, targets):
        h, w = tg.shape
        out.append(F.iou(F.silhouette(tris_pos, ft, w, h, scale=HALF, with_warp=False), tg))
    return out


def overlaps_full(tris_pos, fits, views):
    """Per view, the outline's overlap with the figure at the crop's own size."""
    from core import fit as F
    out = []
    for v, ft in zip(views, fits):
        h, w = v.alpha.shape
        out.append(F.iou(F.silhouette(tris_pos, ft, w, h, with_warp=False), v.alpha > 0.5))
    return out


def _place(W, used, P):
    """The base body's points (working frame) scaled and moved onto the carving's frame: as tall as it, feet on z = 0, the
    middle of the torso band (40 to 65 percent of the height) on the carving's."""
    B = W[used]
    lo, hi = float(B[:, 2].min()), float(B[:, 2].max())
    k = (float(P[:, 2].max()) - float(P[:, 2].min())) / max(hi - lo, 1e-9)
    Q = (W - np.array([0.0, 0.0, lo])) * k
    Q[:, 2] += float(P[:, 2].min())

    def mid(X):
        z = X[:, 2]
        H = z.max() - z.min()
        s = X[(z >= z.min() + 0.40 * H) & (z <= z.min() + 0.65 * H)]
        s = s if len(s) > 3 else X
        return np.array([(s[:, 0].min() + s[:, 0].max()) * 0.5, (s[:, 1].min() + s[:, 1].max()) * 0.5])
    d = mid(P) - mid(Q[used])
    Q[:, :2] += d
    return Q


class _Body:
    def __init__(self, base: BM.Base, P):
        self.base, self.P = base, P
        self.used = base.used
        self.tris = base.tris()

    def points(self, params):
        V = self.base.shape(params)
        V = self.base.posed(V, params.get("arms", 0.0), params.get("legs", 0.0))
        return _place(BM.Base.to_work(V), self.used, self.P)


def _neighbours(quads, n):
    e = np.concatenate([quads[:, [0, 1]], quads[:, [1, 2]], quads[:, [2, 3]], quads[:, [3, 0]]])
    e = np.concatenate([e, e[:, ::-1]])
    e = np.unique(e, axis=0)
    deg = np.bincount(e[:, 0], minlength=n).astype(np.float64)
    return e, np.maximum(deg, 1.0)


def _smooth(D, e, deg, rounds):
    for _ in range(rounds):
        acc = np.zeros_like(D)
        np.add.at(acc, e[:, 0], D[e[:, 1]])
        D = 0.5 * D + 0.5 * acc / deg[:, None]
    return D


def _normals(pos, tris):
    fn = np.cross(pos[tris[:, 1]] - pos[tris[:, 0]], pos[tris[:, 2]] - pos[tris[:, 0]])
    N = np.zeros_like(pos)
    for i in range(3):
        np.add.at(N, tris[:, i], fn)
    return N / np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-12)


def _row_gap(mask, X, Y, right):
    """For points (X, Y) in pixels and their outward side along the row (right True: +x), how many pixels to move along the
    row to stand on the figure's outline: positive outward (the figure goes on past the point), negative inward."""
    h, w = mask.shape
    xi = np.clip(np.round(X).astype(np.int64), 0, w - 1)
    yi = np.clip(np.round(Y).astype(np.int64), 0, h - 1)
    idx = np.arange(w)[None, :]
    # per row: the next outside pixel at or right of x, the next inside pixel at or left of x, and the mirror for leftward
    big = w * 4
    out_r = np.where(~mask, idx, big)
    out_r = np.minimum.accumulate(out_r[:, ::-1], axis=1)[:, ::-1]
    in_l = np.where(mask, idx, -big)
    in_l = np.maximum.accumulate(in_l, axis=1)
    out_l = np.where(~mask, idx, -big)
    out_l = np.maximum.accumulate(out_l, axis=1)
    in_r = np.where(mask, idx, big)
    in_r = np.minimum.accumulate(in_r[:, ::-1], axis=1)[:, ::-1]
    inside = mask[yi, xi]
    g = np.zeros(len(X))
    r = right
    # right side: inside -> distance to the next outside to the right (grow); outside -> back to the last inside on the left (shrink)
    gr = np.where(inside, out_r[yi, xi] - X, in_l[yi, xi] - X)
    gl = np.where(inside, X - out_l[yi, xi], X - in_r[yi, xi])
    g = np.where(r, gr, gl)
    g = np.where(np.abs(g) > w, 0.0, g)
    return g


# the body's parts, fitted each to its own piece of every picture (a leg to the leg's pixels, never over the hand beside it);
# the base body stays one mesh, so the parts stay joined at the shoulders and the hips. Where two parts' outlines overlap in a
# view, the earlier part here owns the pixels (a hand hangs in front of a thigh, an arm beside the torso).
PARTS = ("hand.L", "hand.R", "arm.L", "arm.R", "head", "leg.L", "leg.R", "torso")


def point_parts(base, used) -> np.ndarray:
    """Per used point of the base body, its part (an index into PARTS) by the rig's weights."""
    c = {nm: base.chain_weight(b)[used] for nm, b in (("hL", "wrist.L"), ("hR", "wrist.R"), ("aL", "upperarm01.L"),
                                                       ("aR", "upperarm01.R"), ("head", "head"), ("lL", "upperleg01.L"),
                                                       ("lR", "upperleg01.R"))}
    W = np.stack([c["hL"], c["hR"], c["aL"] - c["hL"], c["aR"] - c["hR"], c["head"], c["lL"], c["lR"]], axis=1)
    torso = 1.0 - np.clip(W.sum(axis=1), 0.0, 1.0)
    W = np.concatenate([W, torso[:, None]], axis=1)
    return np.argmax(W, axis=1)


def _fill_labels(lab, fig):
    """Figure pixels no part was drawn on take a neighbouring labelled pixel's part (grown out a pixel at a time)."""
    lab = lab.copy()
    lab[~fig] = -1
    for _ in range(64):
        todo = fig & (lab < 0)
        if not todo.any():
            break
        for dy, dx in ((0, 1), (0, -1), (1, 0), (-1, 0)):
            src = np.roll(np.roll(lab, dy, axis=0), dx, axis=1)
            take = todo & (src >= 0) & (lab < 0)
            lab[take] = src[take]
    lab[fig & (lab < 0)] = len(PARTS) - 1
    return lab


def part_maps(pos, tris, tri_part, ft, w, h, fig):
    """One view: (the figure's pixels by part, each part's own drawn outline)."""
    from core import fit as F
    sils = [np.asarray(F.silhouette(pos[tris[tri_part == k]], ft, w, h, with_warp=False)) > 0.5 if (tri_part == k).any()
            else np.zeros((h, w), dtype=bool) for k in range(len(PARTS))]
    lab = np.full((h, w), -1, dtype=np.int64)
    for k in reversed(range(len(PARTS))):
        lab[sils[k]] = k
    return _fill_labels(lab, fig), sils


CLEAR_ROUNDS = 12   # rounds of pulling the body out of the hands
CLEAR_PULL = 0.85   # each round, a point inside a hand goes this share of the way out from its part's middle at its height


def clear_hands(pos, tris, pp, log=print):
    """The legs and the torso pulled out of the hands: a point of theirs inside a hand (behind the hand's surface, by its four
    nearest hand points' normals) is pulled toward the middle of its own part at its height (across, not up or down) until it
    is out. The pictures cannot tell what is behind a hand hanging against a coat or baggy trousers; the hand is kept whole."""
    pos = pos.copy()
    moved = 0
    for hand in (PARTS.index("hand.L"), PARTS.index("hand.R")):
        hi = np.flatnonzero(pp == hand)
        if len(hi) < 8:
            continue
        lo, hi_ = pos[hi].min(axis=0) - 0.5, pos[hi].max(axis=0) + 0.5
        body = np.isin(pp, [PARTS.index(k) for k in ("leg.L", "leg.R", "torso")])
        cand = np.flatnonzero(body & (pos >= lo).all(axis=1) & (pos <= hi_).all(axis=1))
        if not len(cand):
            continue
        hit = np.zeros(len(pos), dtype=bool)
        for _ in range(CLEAR_ROUNDS):
            N = _normals(pos, tris)
            H, HN = pos[hi], N[hi]
            C = pos[cand]
            d2 = ((C[:, None, :] - H[None, :, :]) ** 2).sum(axis=2)
            near = np.argsort(d2, axis=1)[:, :4]
            side = np.einsum("knc,knc->kn", C[:, None, :] - H[near], HN[near]).mean(axis=1)
            inside = side < 0.0
            if not inside.any():
                break
            for j in np.flatnonzero(inside):
                c = cand[j]
                same = (pp == pp[c]) & (np.abs(pos[:, 2] - pos[c, 2]) < 1.5)
                mid = pos[same, :2].mean(axis=0)
                pos[c, :2] = mid + (pos[c, :2] - mid) * CLEAR_PULL
                hit[c] = True
        moved += int(hit.sum())
    if moved:
        log("base body: %d points of the legs and the torso pulled out of the hands" % moved)
    return pos


def _outline_step(pos, tris, views, fits, quiet, e, deg, log, rigid=(), pp=None):
    from core import fit as F
    N = _normals(pos, tris)
    tri_part = None if pp is None else pp[tris[:, 0]]
    # grow and shrink votes kept apart: a point outside any one picture's figure is surely outside the body, while a point inside
    # one may only stand in a hollow another view sees, so where shrink votes are, they win
    D = {True: np.zeros_like(pos), False: np.zeros_like(pos)}
    Wt = {True: np.zeros(len(pos)), False: np.zeros(len(pos))}
    for v, ft in zip(views, fits):
        r, u, d = F.view_axes(v.angle)
        r, d = np.asarray(r, dtype=np.float64), np.asarray(d, dtype=np.float64)
        nd = N @ d
        nr = N @ r
        on = (np.abs(nd) < SIDE_ON) & (np.abs(nr) > 0.3)
        if not on.any():
            continue
        h, w = v.alpha.shape
        fig = v.alpha > 0.5
        X, Y = ft.forward(pos[on], False)
        X, Y = np.asarray(X, dtype=np.float64), np.asarray(Y, dtype=np.float64)
        ox = np.clip(np.round(X + np.sign(nr[on]) * 2.0).astype(np.int64), 0, w - 1)
        oy = np.clip(np.round(Y).astype(np.int64), 0, h - 1)
        oi = np.flatnonzero(on)
        if pp is None:
            # only points on the mesh's own outline in this view: just past them, outward along the row, the mesh is not drawn
            sil = np.asarray(F.silhouette(pos[tris], ft, w, h, with_warp=False)) > 0.5
            edge = ~sil[oy, ox]
            g = _row_gap(fig, X[edge], Y[edge], nr[oi[edge]] > 0)
        else:
            # per part: a point on its own part's outline goes to the outline of its part's pixels
            lab, sils = part_maps(pos, tris, tri_part, ft, w, h, fig)
            edge = np.zeros(len(oi), dtype=bool)
            g = np.zeros(len(oi))
            for k in range(len(PARTS)):
                mine = pp[oi] == k
                if not mine.any():
                    continue
                ek = mine & ~sils[k][oy, ox]
                if not ek.any():
                    continue
                # shrinking by the whole figure (a point outside it is surely outside the body); growing only through the
                # part's own pixels (a leg grows up to the hand's pixels, never under them); a point standing on another
                # part's pixels inside the figure gets no vote
                right = nr[oi[ek]] > 0
                gf = _row_gap(fig, X[ek], Y[ek], right)
                go = _row_gap(lab == k, X[ek], Y[ek], right)
                xi = np.clip(np.round(X[ek]).astype(np.int64), 0, w - 1)
                yi = np.clip(np.round(Y[ek]).astype(np.int64), 0, h - 1)
                infig = fig[yi, xi]
                own = lab[yi, xi] == k
                gk = np.where(~infig, gf, np.where(own, np.minimum(np.maximum(go, 0.0), np.maximum(gf, 0.0)), 0.0))
                vote = ~infig | own
                ii = np.flatnonzero(ek)[vote]
                g[ii] = gk[vote]
                edge[ii] = True
            g = g[edge]
        idx = oi[edge]
        if not len(idx):
            continue
        move = (g / float(ft.s))[:, None] * np.sign(nr[idx])[:, None] * r[None, :]
        wt = np.abs(nr[idx])
        for shrink in (True, False):
            k = (g < 0) == shrink
            np.add.at(D[shrink], idx[k], move[k] * wt[k, None])
            np.add.at(Wt[shrink], idx[k], wt[k])
    # each smoothed as a weighted mean (the moves and their weights each smoothed, then divided): a point no view sees on its
    # outline takes its neighbours' moves, and a moved point is not watered down by its unmoved neighbours
    M = {}
    Ws = {}
    for shrink in (True, False):
        Ws[shrink] = _smooth(Wt[shrink][:, None], e, deg, SMOOTH)[:, 0]
        M[shrink] = _smooth(D[shrink], e, deg, SMOOTH)
        has = Ws[shrink] > 1e-6
        M[shrink][has] /= Ws[shrink][has, None]
        M[shrink][~has] = 0.0
    take = Ws[True] > 0.25 * (Ws[True] + Ws[False])
    D = np.where(take[:, None], M[True], M[False])
    n = np.linalg.norm(D, axis=1, keepdims=True)
    D *= np.minimum(1.0, OUTLINE_MOST / np.maximum(n, 1e-9))
    for w in rigid:                      # per point: how much it belongs to the rigid piece (0..1)
        on = w > 0.5
        if on.sum() >= 4:
            mean = D[on].mean(axis=0)
            D = D + w[:, None] * (mean[None, :] - D)
    D *= quiet[:, None]
    return pos + OUTLINE_SHARE * D


def fit(views, carved, height: float = 72.0, log=print, base: BM.Base | None = None) -> Fitted:
    t0 = time.time()
    base = base or BM.Base.load()
    P, scale, off = _frame(carved, height)
    fits = _fits(views, carved, scale, off)
    targets = _targets(views)
    body = _Body(base, P)
    tris = body.tris

    def score(params):
        Q = body.points(params)
        return float(np.mean(_overlaps(Q[tris], fits, targets))), Q

    params = {"gender": 0.5, "muscle": 0.5, "weight": 0.5, "arms": 0.0, "legs": 0.0}
    best, Q = score(params)
    start = overlaps_full(Q[tris], fits, views)
    log("base body: placed, outlines %s" % ", ".join("%s %.3f" % (v.label, o) for v, o in zip(views, start)))
    for rnd in range(ROUNDS):
        div = 2.0 ** rnd
        for name, lo, hi, step in SLIDERS:
            st = step / div
            cur = params.get(name, 0.0 if name not in BM.MACROS else 0.5)
            for direction in (1.0, -1.0):
                while True:
                    x = min(hi, max(lo, cur + direction * st))
                    if abs(x - cur) < 1e-9:
                        break
                    trial = dict(params)
                    trial[name] = x
                    s, _ = score(trial)
                    if s > best + 1e-4:
                        best, params, cur = s, trial, x
                    else:
                        break
        log("base body: sliders round %d, mean outline overlap %.3f" % (rnd + 1, best))
    _, Q = score(params)
    after_sliders = overlaps_full(Q[tris], fits, views)
    log("base body: after the sliders %s (%s)" % (", ".join("%s %.3f" % (v.label, o) for v, o in zip(views, after_sliders)),
                                                 ", ".join("%s %.2f" % (k, v) for k, v in params.items() if abs(v - (0.5 if k in BM.MACROS else 0.0)) > 1e-6)))
    used = base.used
    remap = np.full(len(Q), -1, dtype=np.int64)
    remap[used] = np.arange(len(used))
    quads = remap[base.quads]
    pos = Q[used].copy()
    V = base.shape(params)
    parts = {k: base.part_mask(V, k)[used] for k in QUIET}
    quiet = np.ones(len(pos))
    for k, q in QUIET.items():
        quiet = np.minimum(quiet, 1.0 - (1.0 - q) * parts[k])
    t = np.concatenate([quads[:, [0, 1, 2]], quads[:, [0, 2, 3]]])
    e, deg = _neighbours(quads, len(pos))
    pp = point_parts(base, used) if BY_PARTS else None
    rigid = []
    for k in RIGID:
        for side in (1.0, -1.0):         # the character's left at +X, right at -X
            rigid.append(parts[k] * (np.sign(pos[:, 0]) == side))
    for _ in range(OUTLINE_PASSES):
        pos = _outline_step(pos, t, views, fits, quiet, e, deg, log, rigid, pp)
    if pp is not None:
        pos = clear_hands(pos, t, pp, log)
    after = overlaps_full(pos[t], fits, views)
    log("base body: after the outline step %s" % ", ".join("%s %.3f" % (v.label, o) for v, o in zip(views, after)))
    f = Fitted(pos, quads, params, after, after_sliders, start, parts)
    f.base = base
    # the joints and the limbs' weights, for posing the body onto the skeleton (repose)
    f.joints = {b: base.bone_head(Q, b) for b in LIMBS_ALL if b in base.rig}
    f.chains = {b: base.chain_weight(b)[used] for b in LIMBS_ALL if b in base.rig}
    f.seconds = time.time() - t0
    return f

"""A built hand in place of the carved one.

A hand is some 25 pixels wide in a picture of the whole figure, and half of it hides behind the hip: the outlines cannot give its
shape, and a carved hand comes out split, flat and ragged. So for a figure with human hands the carved hand is cut off at the wrist
and a hand made here (its numbers are this file's; nothing is read from any model) is sewn on:

  build()   palm, thumb and three groups of fingers (index, middle and ring, little) as one surface, in hand lengths: from the wrist
            along +d, the thumb toward +b, the back of the hand toward +n; curl 0 (open) to 1 (a fist)
  fit()     the wrist and the arm's direction from the carving, then every turn about the arm, curl and size tried against the
            hand's outline in each picture that shows it; the front and the back count most, where the arm's line was found.
            When nothing fits (a claw, a hook, a hand round an object) or the size is not a human hand's, the carved shape stays and
            the notes say so
  graft()   the cut-down mesh cut at the wrist plane, the hand taken off, the new one sewn to the sleeve's edge: one closed surface
            from sleeve to palm, so there is no gap at the cuff

Nothing here is set per picture. ASCII only.
"""
from __future__ import annotations

import math

import numpy as np

SIDES = 8              # the palm's and wrist's sides
TIPS = 0.6             # build: how much the fingers' two outer joints bend as they curl (the knuckles take the rest at 0) ...
THUMB = 1.3            # ... and the thumb's length, against a bare hand's
FITS = 0.60            # the least overlap (intersection over union, the front and back weighing most) with the hand's outlines
LENGTH = (0.065, 0.15)  # a human hand's length against the figure's height (0.108 on average; a drawn hero's is larger)
TURNS = np.radians(np.arange(-15.0, 106.0, 15.0))     # about the arm: 0 the thumb forward, 90 the back of the hand forward; a hanging arm
                       # does not turn the thumb further out than the first, nor the palm further back than the last
CURLS = (0.05, 0.25, 0.45, 0.65, 0.9)
SIZES = (0.8, 0.9, 1.0, 1.12, 1.25)
ALIGN = 0.02           # the pictures may hold one hand this far apart (of the figure's height): its outlines are laid over each other
THICK = (1.0, 1.5)     # a gloved or roughly drawn hand is thicker than a bare one (tried; then finer, within THICK_MOST)
THICK_MOST = (0.8, 2.0)
THICK_COST = 0.04      # what a hand half as thick again loses of its overlap: thickness only where the pictures show it
EASY = ((25.0, 40.0), (0.4, 0.35), (0.0, 0.6))   # how a hanging hand is turned (degrees), curled, its fingers aside: the middle, the usual spread
EASY_COST = 0.03       # ... and what one spread away from there loses of its overlap (an outline fits a fist seen from its edge as well)


# the palm's cross-section, eight points (across toward the thumb, toward the back of the hand): the back from the thumb's side to the
# little finger's, then the palm back again; its borders at 0.46 and -0.5 are those between the finger groups
RING = np.array([(1.0, 0.55), (0.46, 1.0), (-0.5, 1.0), (-1.0, 0.5), (-1.0, -0.5), (-0.5, -1.0), (0.46, -1.0), (1.0, -0.55)])
GROUPS = (((0, 1, 6, 7), 0.95), ((1, 2, 5, 6), 1.04), ((2, 3, 4, 5), 0.80))     # index; middle and ring; little: corners, length


def build(curl: float = 0.3, broad: float = 1.0, opposed: float = 0.0, lean: float = 0.0):
    """(points (n, 3) in hand lengths as (d, b, n), triangles, how many of the first points are the open wrist's ring). One surface:
    the fingers grow out of the palm's last ring, the thumb out of its side. opposed 0: the thumb beside the palm; 1: across from the
    fingers, as round a handle. lean: how much the curling fingers also go toward the thumb's side (1: as much as into the palm)."""
    D, B, N = np.eye(3)
    br, th = 0.205 * broad, 0.105
    rings = [(0.00, 0.00, 0.160 * broad, 0.105), (0.10, 0.01, 0.178 * broad, 0.114), (0.30, 0.01, br, th), (0.48, 0.0, 0.97 * br, 0.80 * th)]
    P = [x * D + (off + RING[:, :1] * hb) * B + RING[:, 1:] * hn * N for x, off, hb, hn in rings]
    F = []
    n = SIDES

    def wall(lo, hi):
        """The side walls between two rings of the same count, each a list of points in order."""
        for i in range(len(lo)):
            j = (i + 1) % len(lo)
            F.append((lo[i], lo[j], hi[j]))
            F.append((lo[i], hi[j], hi[i]))
    for r in range(3):
        for i in range(n):
            if r == 1 and i == 7:
                continue                             # the thumb grows here
            p, q, s, t = r * n + i, r * n + (i + 1) % n, (r + 1) * n + i, (r + 1) * n + (i + 1) % n
            F += [(p, q, t), (p, t, s)]
    count = 4 * n
    joints = (0.08 + 0.95 * curl, 0.10 + 1.15 * TIPS * curl, 0.05 + 0.75 * TIPS * curl)
    for corners, long_ in GROUPS:
        base = P[3][list(corners)]
        c = base.mean(axis=0)
        q = base - c
        was, ang = [3 * n + k for k in corners], 0.0
        for seg, turn, thin, slim in ((0.225, joints[0], 0.86, 0.93), (0.165, joints[1], 0.78, 0.90), (0.125, joints[2], 0.58, 0.80)):
            ang += turn
            way = math.cos(ang) * D + math.sin(ang) * (lean * B - N) / math.sqrt(1.0 + lean * lean)
            side = B - way * (B @ way)
            side /= np.linalg.norm(side)
            up = np.cross(way, side)
            up = up if up @ (math.sin(ang) * D + math.cos(ang) * N) > 0 else -up
            c = c + long_ * seg * way
            P.append(c + slim * q[:, 1:2] * side + thin * q[:, 2:3] * up)
            now = list(range(count, count + 4))
            count += 4
            wall(was, now)
            was = now
        F.extend([(was[0], was[1], was[2]), (was[0], was[2], was[3])])
    # the thumb: forward and out of the palm's side and a little across it; it closes over the fingers as they curl
    was = [n + 7, n + 0, 2 * n + 0, 2 * n + 7]
    c = np.concatenate(P)[was].mean(axis=0)
    for long_, way, across, wide, thick in ((0.20, (0.80, 0.56 - 0.40 * curl, -0.18 - 0.35 * curl), (0.62, 0.12, -0.80), 0.068, 0.062),
                                            (0.16, (0.93, 0.18 - 0.40 * curl, -0.16 - 0.45 * curl), (0.95, 0.00, -0.25), 0.044, 0.042)):
        way = (1.0 - opposed) * np.array(way) + opposed * np.array(across)
        way = way / np.linalg.norm(way)
        u = -B + way * (B @ way)                     # across the thumb, toward the fingers
        u /= np.linalg.norm(u)
        up = np.cross(u, way)
        up = up if up @ N > 0 else -up
        c = c + THUMB * long_ * way
        P.append(np.array([c - wide * u - thick * up, c - wide * u + thick * up, c + wide * u + thick * up, c + wide * u - thick * up]))
        now = list(range(count, count + 4))
        count += 4
        wall(was, now)
        was = now
    F.extend([(was[0], was[1], was[2]), (was[0], was[2], was[3])])
    P, F = np.concatenate(P), np.array(F, dtype=np.int64)
    q = P[F]                                         # the wrist's middle is the origin, so the open ring adds nothing
    if np.einsum("ij,ij->i", q[:, 0], np.cross(q[:, 1], q[:, 2])).sum() < 0:
        F = F[:, ::-1]
    return P, F, SIDES


def _frame(axis, sg, turn, thumb=None):
    """The hand's directions (d, b, n) in the body's frame: d down the arm; at turn 0 the thumb forward (-Y) and the back of the hand
    outward (sg X); turning brings the back of the hand forward and the thumb to the body."""
    d = axis / np.linalg.norm(axis)
    b0 = np.array([0.0, -1.0, 0.0])
    b0 = b0 - d * (b0 @ d)
    b0 /= np.linalg.norm(b0)
    n0 = np.array([sg, 0.0, 0.0])
    n0 = n0 - d * (n0 @ d) - b0 * (n0 @ b0)
    n0 /= np.linalg.norm(n0)
    c, s = math.cos(turn), math.sin(turn)
    return d, c * b0 - s * n0, c * n0 + s * b0


HAND = (0.09, 0.025)    # a hand's length from the wrist to the fingertips as they hang (a curled one is shorter), and its spread
SPAN = 7               # the heights (voxels) on either side whose colours are compared: more than a cuff's stripe
SLANT = 0.35           # the cut at the wrist is square to the forearm, as a cuff is, but at most this much out of level
REACH = (0.055, 0.15)   # the wrist is looked for this far above the fingertips, shares of the figure's height


def wrists(c, views, labels, log=print):
    """The outlines with each hand starting at its wrist. For every height a hand's length above the fingertips: how much the arm's
    colour changes there (a glove's or the skin's edge), how much its outline steps (a cuff), in each picture that shows it, against
    how usual that length is. A hand and sleeve of one colour and width get the usual length. Returns new labels."""
    from mg import carve as C
    from mg import parts as PT
    out = [None if l is None else l.copy() for l in labels]
    for seam in c.seams or []:
        low, hi, _, _, side, sg = seam[:6]
        ids = (PT.INDEX["arm %s" % side], PT.INDEX["hand %s" % side])
        z = np.arange(c.occupancy.shape[2]) + 0.5
        total, weight = np.zeros(len(z)), np.zeros(len(z))
        for i, (v, lab) in enumerate(zip(views, out)):
            if lab is None:
                continue
            s_ = C._Sampler(v, c.voxels)
            wt = 1.0 if round(v.angle) % 180 == 0 else 0.5
            m = np.isin(lab, ids)
            lit = np.log(v.rgb.astype(np.float64) + 12.0)
            mean, width = np.full((len(z), 3), np.nan), np.full(len(z), np.nan)
            top, bot = s_.rows(z + 0.5), s_.rows(z - 0.5)
            for k in range(low, min(hi, low + int((REACH[1] + 0.06) * c.voxels))):
                r0, r1 = max(0, int(top[k])), min(lab.shape[0], max(int(bot[k]), int(top[k]) + 1))
                q = m[r0:r1]
                if r1 <= r0 or q.sum() < 3 * (r1 - r0):
                    continue
                mean[k] = np.median(lit[r0:r1][q], axis=0)
                width[k] = q.sum() / float(r1 - r0) / s_.k
            got = np.isfinite(width)
            if got.sum() < 8:
                continue
            for k in range(low + 3, len(z) - SPAN):
                a, b = mean[k:k + SPAN], mean[max(low, k - SPAN):k]
                a, b = a[np.isfinite(a).all(axis=1)], b[np.isfinite(b).all(axis=1)]
                if len(a) < 3 or len(b) < 3:
                    continue
                wa, wb = np.nanmedian(width[k:k + 3]), np.nanmedian(width[k - 3:k])
                if not (wa > 0 and wb > 0):
                    continue
                total[k] += wt * (min(1.0, np.abs(np.median(a, axis=0) - np.median(b, axis=0)).mean() / 0.5) + 0.5 * min(1.0, abs(wa - wb) / (0.25 * max(wa, wb))))
                weight[k] += wt
        up = (np.arange(len(z)) - low) / float(c.voxels)
        near = (up >= REACH[0]) & (up <= REACH[1])
        if not near.any():
            continue
        score = total / np.maximum(weight, 1.0) - 0.15 * ((up - HAND[0]) / HAND[1]) ** 2
        k = int(np.argmax(np.where(near, score, -np.inf)))
        log("  %s wrist: %.3f of the height above the fingertips (colour and cuff %.2f)" % ({"L": "left", "R": "right"}[side], up[k], total[k] / max(weight[k], 1.0)))
        for v, lab in zip(views, out):
            if lab is None:
                continue
            row = int(round(v.bottom - k * v.height_px / float(c.voxels)))
            m = np.isin(lab, ids)
            below = np.arange(lab.shape[0])[:, None] >= row
            lab[m & below] = ids[1]
            lab[m & ~below] = ids[0]
    return out


GROW = 0.45            # regrow: a piece of the hand past the arm's line reaches at most this far from the rest of it (of the hand's width)
ALIKE = 3.0            # fit: a hand no side picture shows is held this strongly (times EASY_COST) to the other one's turn, curl and lean


def _colours(views, labels, side):
    """(the hand's colours, those of the clothes beside it at its heights), from the front and the back; None without enough of either.
    The clothes are read past GROW from the hand, so a thumb that the line left on them is not among them."""
    from mg import parts as PT
    H = PT.INDEX["hand %s" % side]
    limbs = [PT.INDEX[p] for p in PT.PARTS if p.startswith(("arm", "hand"))]
    hp, bp = [], []
    for v, lab in zip(views, labels):
        if lab is None or round(v.angle) % 180 != 0:
            continue
        m = lab == H
        r = np.nonzero(m.any(axis=1))[0]
        if m.sum() < 40:
            continue
        wide = float(np.median(m[r].sum(axis=1)))
        core = m & ~PT._dil(~m, 1)
        hp.append(v.rgb[core if core.sum() > 20 else m])
        rows = np.zeros(m.shape, dtype=bool)
        rows[r.min():r.max() + 1] = True
        near = int(math.ceil(GROW * wide)) + 1
        bp.append(v.rgb[rows & (lab > 0) & ~np.isin(lab, limbs) & PT._dil(m, near + int(wide)) & ~PT._dil(m, near) & ~PT._dil(v.alpha < 0.5, 1)])
    hp, bp = (np.concatenate(q) if q else np.zeros((0, 3)) for q in (hp, bp))
    if len(hp) < 40 or len(bp) < 40:
        return None
    return PT._mix(hp, 4), PT._mix(bp, 4)


def _whole(v, lab, m, H, A, mix, drop):
    """The hand's outline m in one picture with the pieces beside it that have the hand's colours and not the clothes' (a thumb before the
    thigh), when such a piece ends within GROW of it: a light pocket that goes on past there is no hand's. drop: the pieces at its rim
    with the clothes' colours and not the hand's go."""
    from mg import parts as PT
    from core import imgops as I
    r = np.nonzero(m.any(axis=1))[0]
    if not len(r):
        return m
    wide = float(np.median(m[r].sum(axis=1)))
    f = max(2, int(round(GROW * wide)))
    rows = np.zeros(m.shape, dtype=bool)
    rows[r.min():min(m.shape[0], r.max() + 1 + int(round(0.012 * v.height_px)))] = True
    field = (v.alpha > 0.5) & rows & PT._dil(m, f + 3) & (lab != A)
    ys, xs = np.nonzero(field)
    s = np.zeros(m.shape)
    s[ys, xs] = np.clip(PT._loglik(v.rgb[ys, xs], mix[0]) - PT._loglik(v.rgb[ys, xs], mix[1]), -8.0, 8.0)
    s = I.blur(s, 0.7) / np.maximum(I.blur(field.astype(np.float64), 0.7), 0.2)
    near = PT._dil(m, f)
    out = m.copy()
    pl, n = PT._components(field & ~m & (s > PT.FOREIGN))
    touch = PT._dil(m, 2)
    for k in range(1, n + 1):
        q = pl == k
        if q.sum() >= 4 and (q & touch).any() and not (q & ~near).any():
            out |= q
    if drop:
        pl, n = PT._components(out & field & (s < -PT.FOREIGN))
        edge = PT._dil(~out, 1)
        gone = np.zeros_like(out)
        for k in range(1, n + 1):
            q = pl == k
            if q.sum() >= 4 and (q & edge).any():
                gone |= q
        if (out & ~gone).sum() >= 0.5 * out.sum():
            out &= ~gone
    q = I.fill_holes(PT._dil(out, 1)) & ~PT._dil(~I.fill_holes(PT._dil(out, 1)), 1) & (v.alpha > 0.5) & (lab != A)
    return q if q.sum() >= 0.5 * m.sum() else m


def regrow(views, labels, log=print):
    """The front's and the back's outlines with the whole of each hand. The arm's line is one smooth curve down the arm; a thumb or a
    finger that lies before the thigh may stick out past it, and would be painted on the trousers. Returns new labels."""
    from mg import parts as PT
    out = [None if l is None else l.copy() for l in labels]
    if GROW <= 0:
        return out
    said = []
    for side in "LR":
        mix = _colours(views, labels, side)
        if mix is None:
            continue
        H, A = PT.INDEX["hand %s" % side], PT.INDEX["arm %s" % side]
        for v, lab in zip(views, out):
            if lab is None or round(v.angle) % 180 != 0 or (lab == H).sum() < 40:
                continue
            m = lab == H
            new = _whole(v, lab, m, H, A, mix, False) | m
            if (new & ~m).any():
                lab[new] = H
                said.append("%s %s %.0f%%" % (v.label, {"L": "left", "R": "right"}[side], 100.0 * (new & ~m).sum() / m.sum()))
    if said:
        log("  hands past the arm's line: %s more" % "; ".join(said))
    return out


def follow(views, labels, made, vparts):
    """The outlines for painting. In a side picture a hand is where the model drawn there shows it, and then by its colours. In the three
    quarter pictures the skeleton placed the arms, and took in what hangs beside them (a holster); the model drawn there has them cut and
    set in depth, but not to the pixel either: what the two do not agree on is nobody's (parts.UNSURE). A hand is painted from the three
    quarter pictures only where no side picture shows one. The front and the back keep theirs. Returns new labels."""
    from mg import parts as PT
    from mg import paths
    paths.bmpgen()
    from core import fit as F
    t = np.asarray(vparts, dtype=np.int64)[made.faces]
    tri = np.where(t[:, 1] == t[:, 2], t[:, 1], t[:, 0])
    limb = np.zeros(len(PT.PARTS), dtype=np.int64)
    hands = [PT.INDEX["hand L"], PT.INDEX["hand R"]]
    for k, side in ((1, "L"), (2, "R")):
        limb[[PT.INDEX["arm %s" % side], PT.INDEX["hand %s" % side]]] = k
    P = made.paint_pos()[made.faces].reshape(-1, 3)
    sides = any(abs(math.sin(math.radians(v.angle))) > 0.9 for v in views)
    out = []
    for v, lab, ft in zip(views, labels, made.fits):
        if lab is None or round(v.angle) % 180 == 0:
            out.append(lab)
            continue
        h, w = lab.shape
        X, Y = ft.forward(P, with_warp=False)
        _, _, d = F.to_view(P, ft.angle)
        at, _, _ = F.zbuffer(X.reshape(-1, 3), Y.reshape(-1, 3), (d - d.min() + 1.0).reshape(-1, 3), w, h)
        drawn = np.where(at >= 0, tri[np.maximum(at, 0)], 0)
        # the figure's pixels just past the model's outline are the part's beside them
        for _ in range(max(2, int(round(0.012 * v.height_px)))):
            for dr, dc in ((0, 1), (0, -1), (1, 0), (-1, 0)):
                drawn = np.where(drawn == 0, np.roll(drawn, (dr, dc), (0, 1)), drawn)
        new = lab.astype(np.int8).copy()
        square = abs(math.sin(math.radians(v.angle))) > 0.9
        if not square:
            new[(lab > 0) & (limb[np.maximum(lab, 0).astype(np.int64)] != limb[drawn])] = PT.UNSURE
        for side in "LR":
            H, A = PT.INDEX["hand %s" % side], PT.INDEX["arm %s" % side]
            m = (drawn == H) & (lab > 0)
            mix = _colours(views, labels, side)
            if (math.sin(math.radians(v.angle)) * (1.0 if side == "L" else -1.0) < 0.3 or m.sum() < 40 or mix is None
                    or (sides and not square)):
                continue
            q = _whole(v, np.where(lab == A, A, 0), m, H, A, mix, True) & (lab != A)
            new[(lab == H) & ~q] = PT.UNSURE
            new[q] = H
        if sides and not square:
            new[np.isin(new, hands) | (np.isin(drawn, hands) & (lab > 0))] = PT.UNSURE
        out.append(new)
    return out


def _start(c, views, labels, seam, sm, ins, P):
    """Where a hand starts: its wrist, the way it hangs, its length as it hangs, and the pictures that show it; or (None, why)."""
    from mg import parts as PT
    from mg import carve as C
    low, hi, _, _, side, sg = seam[:6]
    A, H = PT.INDEX["arm %s" % side], PT.INDEX["hand %s" % side]
    X = P[:, :, 0, 0]
    seen, tops, lows = [], [], []
    for i, (v, lab) in enumerate(zip(views, labels)):
        if lab is None:
            continue
        m = lab == H
        face = math.sin(math.radians(v.angle)) * sg
        if m.sum() < 40 or face < -0.1:
            continue                                # from the other side the body hides it
        square = round(v.angle) % 180 == 0
        r = np.nonzero(m.any(axis=1))[0]
        if square:
            tops.append((v.bottom - r.min()) / sm[i].k)
            lows.append((v.bottom - r.max() - 1) / sm[i].k)
        seen.append((i, m, 1.0 if square or face > 0.9 else 0.5))
    # the skeleton placed the hand in the three quarter pictures: they are asked only where no side picture shows it
    if any(abs(math.sin(math.radians(views[i].angle))) > 0.9 for i, _, _ in seen):
        seen = [q for q in seen if q[2] >= 1.0]
    if not tops:
        return None, "no picture shows it beside the body"
    zw, zl = float(np.median(tops)), float(np.median(lows))

    def middle(z0, z1):
        got = []
        for k in range(max(low, int(z0)), min(hi, int(math.ceil(z1)))):
            q = P[:, :, k][ins[:, :, k] & (sg * (X - C.seam_x(seam, P[:, :, k, 1], k + 0.5)) > 0)]
            if len(q):
                got.append(0.5 * (q.min(axis=0) + q.max(axis=0)))
        return np.mean(got, axis=0) if got else None
    wrist, fore, palm = middle(zw, zw + 3), middle(zw + 8, zw + 14), middle(zl + 0.25 * (zw - zl), zl + 0.75 * (zw - zl))
    if wrist is None or palm is None or zw - zl < 3:
        return None, "its wrist was not found"
    wrist = np.array([wrist[0], wrist[1], zw])
    # how deep in the body's side the cuff's middle lies: the side picture says it better than the carving
    for i, m, _ in seen:
        s = math.sin(math.radians(views[i].angle))
        if abs(s) < 0.9:
            continue
        r = np.clip(np.arange(int(sm[i].rows(zw + 3.0)), int(sm[i].rows(zw)) + 1), 0, m.shape[0] - 1)
        q = np.nonzero((labels[i][r] == A).any(axis=0))[0]
        if len(q) > 2:
            wrist[1] = ((0.5 * (q.min() + q.max() + 1) - views[i].mid - c.shifts[i]) / sm[i].k) * s
        q = np.nonzero(m)[1]
        if fore is not None and len(q):
            palm = np.array([palm[0], ((np.median(q) + 0.5 - views[i].mid - c.shifts[i]) / sm[i].k) * s, palm[2]])
    axis = palm - wrist
    axis /= np.linalg.norm(axis)
    square = np.array([0.0, 0.0, -1.0])
    if fore is not None:
        f = wrist - fore
        square = np.array([*(f[:2] * min(1.0, SLANT * abs(f[2]) / max(np.linalg.norm(f[:2]), 1e-9))), f[2]])
        square /= np.linalg.norm(square)
        axis = axis + 0.5 * f / np.linalg.norm(f)
    axis[2] = min(axis[2], -0.3)
    axis /= np.linalg.norm(axis)
    return {"side": side, "sg": sg, "wrist": wrist, "axis": axis, "square": square, "base": (zw - zl) / abs(axis[2]), "zw": zw, "zl": zl, "seen": seen}, None


def _boards(c, views, sm, st):
    """The hand's outline in each picture on a small board round the wrist, two places a voxel: (angle, outline, weight, half). Drawn
    pictures do not hold a hand at quite the same place; each outline is moved, by ALIGN at most, so that its tips hang as low as the
    others' and it starts at the wrist's middle."""
    out = []
    half = int(math.ceil(2.6 * st["base"]))
    for i, m, wt in st["seen"]:
        v, s_ = views[i], sm[i]
        gx = s_.xview(st["wrist"][0], st["wrist"][1]) + (np.arange(2 * half) + 0.5 - half) * 0.5
        gz = st["zw"] + 1.0 - (np.arange(2 * half) + 0.5) * 0.5
        cols = np.clip(np.floor(s_.cols(gx, c.shifts[i])).astype(np.int64), -1, m.shape[1])
        rws = np.clip(np.floor(s_.rows(gz)).astype(np.int64), -1, m.shape[0])
        pad = np.zeros((m.shape[0] + 2, m.shape[1] + 2), dtype=bool)
        pad[1:-1, 1:-1] = m
        b = pad[np.ix_(rws + 1, cols + 1)]
        b[gz > st["zw"]] = False
        most = int(round(2.0 * ALIGN * c.voxels))
        rows = np.nonzero(b.any(axis=1))[0]
        if len(rows) > 4:
            want = int(np.searchsorted(-gz, -st["zl"]))                 # the first row under the tips
            dy = int(np.clip(want - (rows[-1] + 1), -most, most))
            top = np.nonzero(b[rows[0]:rows[0] + 4])[1]
            dx = int(np.clip(round(half - 0.5 * (top.min() + top.max() + 1)), -most, most)) if wt >= 1.0 else 0
            m2 = np.zeros_like(b)
            for r in range(rows[0], len(b)):
                q = max(rows[0], r - dy)                                # moved down: the wrist's own row goes on above it
                if q < len(b):
                    m2[r] = np.roll(b[q], dx)
            b = m2
        out.append((float(v.angle), b, wt, half))
    return out


def fit(c, views, labels, log=print):
    """A hand for every arm that came off the body (c.seams). Returns (hands, notes): hands {side: {"points", "faces", "ring", "wrist",
    "axis", ...}} in the pictures' voxels; a side left out keeps its carved shape, and the notes say why."""
    from mg import carve as C
    from mg import paths
    paths.bmpgen()
    from core import fit as F
    P = C.centres(c)
    ins = c.occupancy > 0
    sm = [C._Sampler(v, c.voxels) for v in views]
    hands, notes, start, board = {}, [], {}, {}
    shapes = [(q, o, l_, build(q, 1.0, o, l_)) for q in CURLS for o in (0.0, 1.0) for l_ in (0.0, 0.8)]
    for seam in c.seams or []:
        st, why = _start(c, views, labels, seam, sm, ins, P)
        if st is None:
            notes.append("%s hand: %s; the carved shape stays" % ({"L": "left", "R": "right"}[seam[4]], why))
            continue
        start[seam[4]], board[seam[4]] = st, _boards(c, views, sm, st)
    own = {s: list(b) for s, b in board.items()}
    for s, o in (("L", "R"), ("R", "L")):
        if s not in own or o not in own or any(abs(math.sin(math.radians(a))) > 0.9 for a, _, _, _ in own[s]):
            continue
        # no side picture shows this hand: the other one's, mirrored, at less weight
        for a, b, wt, half in own[o]:
            if abs(math.sin(math.radians(a))) > 0.9:
                board[s] = board[s] + [(360.0 - a, b[:, ::-1], 0.6 * wt, half)]
    sideways = {s: any(abs(math.sin(math.radians(a))) > 0.9 for a, _, _, _ in b) for s, b in own.items()}
    pose = {}
    for side, st in sorted(start.items(), key=lambda q: not sideways[q[0]]):
        word = {"L": "left", "R": "right"}[side]
        sg, wrist, axis, base, zw = st["sg"], st["wrist"], st["axis"], st["base"], st["zw"]
        views_ = [(math.cos(math.radians(a)), math.sin(math.radians(a)), b, wt, half) for a, b, wt, half in board[side]]

        def scores(T):
            q = T.reshape(-1, 3)
            sy = ((zw + 1.0 - q[:, 2]) * 2.0).reshape(-1, 3)
            got = []
            for ca, sa, b, wt, half in views_:
                sx = (((q[:, 0] - wrist[0]) * ca + (q[:, 1] - wrist[1]) * sa) * 2.0 + half).reshape(-1, 3)
                m = F._cover(sx, sy, 2 * half, 2 * half)
                m[:2] = False
                got.append((F.iou(m, b), wt))
            return got

        def score(T):
            got = scores(T)
            return sum(s * w for s, w in got) / sum(w for _, w in got)

        def place(shape, L, turn, ax, wr, thick):
            d, b, nn = _frame(ax, sg, turn)
            return wr + L * (shape[0][:, :1] * d + shape[0][:, 1:2] * b + thick * shape[0][:, 2:] * nn)

        like = pose.get("R" if side == "L" else "L") if ALIKE > 0 and not sideways[side] else None

        def dear(thick, turn, curl, lean, like=like):
            far = sum(((q - m) / w) ** 2 for q, (m, w) in zip((math.degrees(turn), curl, lean), EASY))
            if like is not None:
                far = ALIKE * sum(((q - m) / w) ** 2 for q, m, (_, w) in zip((math.degrees(turn), curl, lean), like, EASY))
            return THICK_COST * abs(math.log(thick)) / math.log(1.5) + EASY_COST * far
        best = free = None
        most = (LENGTH[0] * c.voxels, LENGTH[1] * c.voxels)
        for curl, opp, lean, shape in shapes:
            tall = shape[0][:, 0].max()
            for size in SIZES:
                L = float(np.clip(size * base / tall, *most))
                for turn in TURNS:
                    for thick in THICK:
                        s = score(place(shape, L, turn, axis, wrist, thick)[shape[1]])
                        if free is None or s > free[0]:
                            free = (s, curl, L, turn, axis, wrist, 1.0, opp, lean, thick)
                        s -= dear(thick, turn, curl, lean)
                        if best is None or s > best[0]:
                            best = (s, curl, L, turn, axis, wrist, 1.0, opp, lean, thick)

        def finer(best, dear):
            """Each of the numbers a little up and down, kept when it fits better; the wrist stays near the cuff's middle."""
            step = 1.0
            for _ in range(4):
                for what in ("turn", "x", "y", "ax", "ay", "L", "broad", "thick", "curl", "opp", "lean"):
                    for sign in (-1.0, 1.0):
                        s, curl, L, turn, ax, wr, broad, opp, lean, thick = best
                        ax, wr = ax.copy(), wr.copy()
                        if what == "turn":
                            turn = float(np.clip(turn + sign * step * math.radians(8), TURNS[0], TURNS[-1]))
                        elif what in ("x", "y"):
                            k = 0 if what == "x" else 1
                            wr[k] = np.clip(wr[k] + sign * step * 0.06 * base, wrist[k] - 0.1 * base, wrist[k] + 0.1 * base)
                        elif what in ("ax", "ay"):
                            ax[0 if what == "ax" else 1] += sign * step * 0.12
                            ax /= np.linalg.norm(ax)
                        elif what == "L":
                            L = float(np.clip(L * (1.0 + sign * step * 0.06), *most))
                        elif what == "broad":
                            broad = float(np.clip(broad * (1.0 + sign * step * 0.1), 0.8, 1.4))
                        elif what == "thick":
                            thick = float(np.clip(thick * (1.0 + sign * step * 0.15), *THICK_MOST))
                        elif what == "curl":
                            curl = float(np.clip(curl + sign * step * 0.1, 0.0, 1.0))
                        elif what == "opp":
                            opp = float(np.clip(opp + sign * step * 0.25, 0.0, 1.0))
                        else:
                            lean = float(np.clip(lean + sign * step * 0.3, -0.5, 1.2))
                        shape = build(curl, broad, opp, lean)
                        t = score(place(shape, L, turn, ax, wr, thick)[shape[1]]) - dear(thick, turn, curl, lean)
                        if t > best[0]:
                            best = (t, curl, L, turn, ax, wr, broad, opp, lean, thick)
                step *= 0.65
            return best
        # whether a human hand makes these outlines at all is asked of any pose; which pose it is, of the likely ones first
        best, could = finer(best, dear), finer(free, lambda *_: 0.0)[0]
        s, curl, L, turn, ax, wr, broad, opp, lean, thick = best
        s += dear(thick, turn, curl, lean)
        share = L / float(c.voxels)
        if max(s, could) < FITS:
            notes.append("%s hand: the picture does not show a human hand there (the best fit overlaps %.2f of its outlines, %.2f is needed); "
                         "the carved shape stays" % (word, max(s, could), FITS))
            continue
        pose[side] = (math.degrees(turn), curl, lean)
        shape = build(curl, broad, opp, lean)
        W = place(shape, L, turn, ax, wr, thick)
        d, b, nn = _frame(ax, sg, turn)
        # the thumb's side changes hands between left and right: the mirrored hand's triangles turn round
        fc = shape[1] if np.linalg.det(np.stack([d, b, nn])) > 0 else shape[1][:, ::-1]
        hands[side] = {"points": W, "faces": fc, "ring": shape[2], "wrist": wr, "axis": d, "square": st["square"], "length": L, "fit": round(float(s), 3),
                       "curl": curl, "turn": round(math.degrees(turn), 1)}
        notes.append("%s hand: built (overlap with its outlines %.2f: %s; length %.3f of the height, curled %.2f, turned %.0f degrees, "
                     "thumb %.1f across, fingers %.1f aside, %.2f times as thick as a bare one)" % (word, s, ", ".join("%d %.2f" % (round(b_[0]), g[0]) for b_, g in zip(board[side], scores(W[shape[1]]))),
                                             share, curl, math.degrees(turn), opp, lean, thick))
    for n in notes:
        log("  " + n)
    return hands, notes


def _clip(P, F, dist, part):
    """The triangles of F (those in `part` are cut) on the near side of the plane (dist <= 0), new points on the plane where an edge
    crosses it. Returns (points, triangles, the cut's edges as pairs of points, in the kept triangles' own direction)."""
    P = list(map(np.asarray, P))
    made, keep, rim = {}, [F[~part]], []

    def cross(a, b):
        k = (min(a, b), max(a, b))
        if k not in made:
            t = dist[a] / (dist[a] - dist[b])
            made[k] = len(P)
            P.append(P[a] + t * (P[b] - P[a]))
        return made[k]
    new = []
    for tri in F[part]:
        far = dist[tri] > 0
        if not far.any():
            new.append(tuple(tri))
            continue
        if far.all():
            continue
        if far.sum() == 1:
            i = int(np.nonzero(far)[0][0])
            a, b, c = tri[i], tri[(i + 1) % 3], tri[(i + 2) % 3]
            ab, ca = cross(a, b), cross(c, a)
            new += [(ab, b, c), (ab, c, ca)]
            rim.append((ca, ab))
        else:
            i = int(np.nonzero(~far)[0][0])
            a, b, c = tri[i], tri[(i + 1) % 3], tri[(i + 2) % 3]
            ab, ca = cross(a, b), cross(c, a)
            new.append((a, ab, ca))
            rim.append((ab, ca))
    keep.append(np.array(new, dtype=np.int64).reshape(-1, 3))
    return np.array(P), np.concatenate(keep), rim


def _loops(rim):
    nxt = {}
    for a, b in rim:
        if a in nxt:
            return None
        nxt[a] = b
    out, left = [], dict(nxt)
    while left:
        s = next(iter(left))
        loop, a = [], s
        while a in left:
            loop.append(a)
            a = left.pop(a)
        if a != s:
            return None
        out.append(loop)
    return out


def _sew(P, outer, inner, axis):
    """Triangles between two rings round the same axis, both in the direction the outer one's kept triangles leave open."""
    mid = P[inner].mean(axis=0)
    u = np.cross(axis, [1.0, 0.0, 0.0] if abs(axis[0]) < 0.9 else [0.0, 1.0, 0.0])
    u /= np.linalg.norm(u)
    w = np.cross(axis, u)
    ang = lambda ring: np.arctan2((P[ring] - mid) @ w, (P[ring] - mid) @ u)      # noqa: E731
    turn = lambda a: np.sum((np.diff(np.append(a, a[0])) + np.pi) % (2 * np.pi) - np.pi)    # noqa: E731
    ao, ai = ang(outer), ang(inner)
    if turn(ao) * turn(ai) < 0:
        inner, ai = inner[::-1], ai[::-1]
    sgn = 1.0 if turn(ao) > 0 else -1.0
    s = int(np.argmin(np.abs((ai - ao[0] + np.pi) % (2 * np.pi) - np.pi)))
    inner, ai = np.roll(inner, -s), np.roll(ai, -s)
    po = np.concatenate([[0.0], np.cumsum(sgn * ((np.diff(np.append(ao, ao[0])) + np.pi) % (2 * np.pi) - np.pi))])
    pi_ = np.concatenate([[0.0], np.cumsum(sgn * ((np.diff(np.append(ai, ai[0])) + np.pi) % (2 * np.pi) - np.pi))])
    pi_ = pi_ + sgn * ((ai[0] - ao[0] + np.pi) % (2 * np.pi) - np.pi)
    i = j = 0
    no, ni = len(outer), len(inner)
    T = []
    while i < no or j < ni:
        if j >= ni or (i < no and po[i + 1] <= pi_[j + 1]):
            T.append((outer[(i + 1) % no], outer[i], inner[j % ni]))
            i += 1
        else:
            T.append((outer[i % no], inner[j], inner[(j + 1) % ni]))
            j += 1
    return np.array(T, dtype=np.int64)


def _meet(W, ring, loop, o, axis, L):
    """The hand's wrist made to meet the sleeve's edge: its ring lies in the cut (axis: the cut's way down) and follows the edge just inside
    it (a bare arm runs on into the hand without a step), but a wide cuff is not filled; the next ring follows by less."""
    W = W.copy()
    down = (W - o) @ axis
    W[:ring] -= down[:ring, None] * axis
    W[ring:2 * ring] += np.maximum(0.06 * L - down[ring:2 * ring], 0.0)[:, None] * axis
    u = np.cross(axis, [1.0, 0.0, 0.0] if abs(axis[0]) < 0.9 else [0.0, 1.0, 0.0])
    u /= np.linalg.norm(u)
    w = np.cross(axis, u)
    at = np.stack([(loop - o) @ u, (loop - o) @ w], axis=1)
    mid = 0.5 * (at.min(axis=0) + at.max(axis=0))
    ang = np.arctan2(at[:, 1] - mid[1], at[:, 0] - mid[0])
    s = np.argsort(ang)
    ang, rad = ang[s], np.linalg.norm(at - mid, axis=1)[s]
    move = mid * min(1.0, 0.2 * L / max(np.linalg.norm(mid), 1e-9))
    for r, share in ((0, 1.0), (1, 0.45)):
        q = W[r * ring:(r + 1) * ring]
        t = np.stack([(q - o) @ u, (q - o) @ w], axis=1)
        c = t.mean(axis=0)
        d = t - c
        own = np.linalg.norm(d, axis=1)
        there = np.interp(np.arctan2(d[:, 1], d[:, 0]), np.concatenate([ang - 2 * np.pi, ang, ang + 2 * np.pi]), np.tile(rad, 3))
        f = 1.0 + share * (np.clip(0.95 * there / own, 0.75, 1.4) - 1.0)
        new = c + (1.0 if r == 0 else 0.6) * move + d * f[:, None]
        W[r * ring:(r + 1) * ring] = q + (new - t) @ np.stack([u, w])
    return W


def graft(P, F, hands: dict, to_work, limb, log=print):
    """The carved hands of the closed mesh (P, F) cut off at their wrists and the built ones sewn on. to_work: the carving's voxels to
    P's units; limb: carve.seam_limbs per point. Returns (points, triangles, limb); a hand whose carved one is still joined to something
    else below the wrist is not put on, and the log says so."""
    from mg import carve as C
    for side, h in hands.items():
        word = {"L": "left", "R": "right"}[side]
        W = to_work(h["points"])
        o = to_work(h["wrist"][None])[0]
        axis = to_work(h["wrist"][None] + h["axis"][None])[0] - o
        unit = float(np.linalg.norm(axis))
        axis = axis / unit
        L = h["length"] * unit
        # the carved hand: all of this arm below the cut
        square = to_work(h["wrist"][None] + h["square"][None])[0] - o
        square = square / np.linalg.norm(square)
        dist = (P - o) @ square
        dist = np.where(np.abs(dist) < 1e-4 * L, 1e-4 * L, dist)
        mine = limb == C.ARM["LR".index(side)]
        far = (dist > 0) & mine
        if not far.any():
            log("  %s hand: the arm has nothing below the wrist; no hand put on" % word)
            continue
        part = far[F].any(axis=1)
        if not mine[F[part]].all():
            log("  %s hand: the carved one is still joined to the body below the wrist; not replaced" % word)
            continue
        P2, F2, rim = _clip(P, F, dist, part)
        loops = _loops(rim)
        if not loops:
            log("  %s hand: the cut at the wrist is not clean; not replaced" % word)
            continue
        loops.sort(key=lambda q: -np.linalg.norm(np.diff(P2[q + q[:1]], axis=0), axis=1).sum())
        if np.linalg.norm(P2[loops[0]].mean(axis=0) - o) > 1.0 * L:
            log("  %s hand: the arm does not end at the wrist; not replaced" % word)
            continue
        W = _meet(W, h["ring"], P2[loops[0]], o, square, L)
        n0 = len(P2)
        s = "LR".index(side)
        limb = np.concatenate([limb, np.full(n0 - len(limb), C.ARM[s], dtype=limb.dtype), np.full(len(W), C.HAND[s], dtype=limb.dtype)])
        P2 = np.concatenate([P2, W])
        T = [F2, h["faces"] + n0, _sew(P2, np.array(loops[0]), np.arange(n0, n0 + h["ring"]), square)]
        for q in loops[1:]:                         # a second, smaller opening (a loose fold) is closed
            T.append(np.array([(q[0], q[i + 1], q[i]) for i in range(1, len(q) - 1)], dtype=np.int64).reshape(-1, 3))
        F2 = np.concatenate(T)
        used = np.unique(F2)
        re = np.full(len(P2), -1, dtype=np.int64)
        re[used] = np.arange(len(used))
        P, F, limb = P2[used], re[F2], limb[used]
    return P, F, limb

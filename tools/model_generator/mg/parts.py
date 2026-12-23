"""Part outlines: every view's figure divided into the character's parts, so the body is built, bound and painted part by part.

The parts (PARTS) are the body's and its clothes': the head, the torso, the skirt of a long garment (a coat below the waist),
each arm, hand, leg and foot. A part is "none" where the picture has no such thing (no skirt on trousers). Every view is
divided the same way, from one source: the skeleton fitted to the carved body (rig.bind), whose bones are projected into each
view, so an arm in the front view is the same arm in the side view. Then, per view:

  1. BONES    each figure pixel takes the part of the nearest projected bone, the distance counted in that bone's own
              thickness (the skeleton's own mesh around it), so a thin arm does not claim the torso beside it.
  2. ARMS     in the front and back views (and the three quarter ones), an arm that hangs beside the body is found by the
              figure's outer edge on its side, row by row: the arm is the band one arm's width in from that edge, wherever
              the projected arm bone runs near it. This parts an arm from a coat of the same colour, which no colour edge can.
  3. SKIRT    when the carved body has cloth between the legs below the hips (a long garment, rig.coat_frame), the torso's and
              the legs' pixels from the hips down to its hem are the skirt.
  4. FEET     the legs' pixels below the ankles are the feet.

Saved as NAME_parts_<view>.png (each part a flat colour, PART_COLOURS) and NAME_parts_overlay_<view>.png (the outlines over the
picture). An edited NAME_parts_<view>.png given back (--parts DIR) is read instead of step 1 to 4 (read()).
ASCII only.
"""
from __future__ import annotations

import os

import numpy as np
from PIL import Image

from mg import rig as RG
from mg import skel as SK

PARTS = ("none", "head", "torso", "skirt", "arm L", "arm R", "hand L", "hand R", "leg L", "leg R", "foot L", "foot R", "worn")
# trousers(): shares of the figure's height
LEGS_FROM = 0.48       # the gap between the legs is looked for from here down
LEGS_HIGH = 0.35       # a gap that begins above this is between trouser legs (rig.COAT_MIN below the hips)
LEGS_GAP = 0.005       # narrower is a crack
HEM_GAP = 0.03         # under a coat's hem the legs stand at least this far apart at once ...
HEM_STEP = 1.12        # ... or the figure is this many times as wide above the hem as below it
PART_COLOURS = {"none": (0, 0, 0), "head": (240, 200, 160), "torso": (60, 110, 220), "skirt": (40, 170, 170),
                "arm L": (230, 70, 60), "arm R": (250, 150, 40), "hand L": (250, 230, 60), "hand R": (200, 240, 120),
                "leg L": (150, 80, 200), "leg R": (220, 120, 220), "foot L": (90, 60, 40), "foot R": (150, 110, 80), "worn": (205, 210, 225)}
INDEX = {p: i for i, p in enumerate(PARTS)}
ROLE_PART = {"head": "head", "neck": "head", "spine": "torso", "pelvis": "torso", "clavicle": "torso",
             "upperarm": "arm", "forearm": "arm", "hand": "hand", "finger": "hand",
             "thigh": "leg", "calf": "leg", "foot": "foot", "toe": "foot"}
LIMB_REACH = 1.5        # step 1: an arm or hand claims pixels no farther than this many of its thicknesses from its bone
ARM_TOP = 0.1           # step 2: the outer-edge rule starts this far down the upper arm (0 the shoulder, 1 the elbow)
ARM_EDGE = 3.0          # step 2: the projected arm bone must run within this many arm widths of the figure's outer edge


def part_of_bone(sk, b) -> str:
    g = ROLE_PART.get(sk.role[b], "torso")
    if g in ("head", "torso"):
        return g
    return "%s %s" % (g, sk.side[b] or "L")


def _bone_radius(sk, b):
    rp = sk.ref_tris.reshape(-1, 3).astype(np.float64)
    rb = sk.carrier[sk.ref_bones.reshape(-1)]
    mine = rp[rb == b]
    segs = [(a, e) for bb, a, e in sk.segments if bb == b]
    if not len(mine) or not segs:
        return None
    d = np.min([SK.seg_dist(mine, a, e)[0] for a, e in segs], axis=0)
    return float(np.percentile(d, 75))


def _project(made, bound, view_index, pts_model):
    """Model space points (in the bound pose) to the view's crop pixels (x, y)."""
    w = RG.to_work(np.asarray(pts_model, dtype=np.float64), bound.fit.xf)
    X, Y = made.fits[view_index].forward(w)
    return np.stack([X, Y], axis=1)


def _seg2(P, a, b):
    ab = b - a
    L2 = float(ab @ ab)
    t = np.clip(((P - a) @ ab) / L2, 0.0, 1.0) if L2 > 1e-9 else np.zeros(len(P))
    return np.linalg.norm(P - (a + t[:, None] * ab), axis=1), t


LANDMARKS = False       # use the pose landmarks (pose.py: BlazePose through LiteRT) for the limbs where installed and found
LM_SEEN = 0.5           # a landmark counts when the pose model's visibility for it is at least this
LM_PAIRS = {("upperarm", "L"): (11, 13), ("forearm", "L"): (13, 15), ("hand", "L"): (15, "handL"),
            ("upperarm", "R"): (12, 14), ("forearm", "R"): (14, 16), ("hand", "R"): (16, "handR"),
            ("thigh", "L"): (23, 25), ("calf", "L"): (25, 27), ("foot", "L"): (29, 31),
            ("thigh", "R"): (24, 26), ("calf", "R"): (26, 28), ("foot", "R"): (30, 32)}


def landmarks(views, log=print):
    """Per view, the 33 pose landmarks (pose.py) in the view's crop pixels (an array (33, 4)), or None; [None, ...] when the
    pose model is not installed. The figure is put on mid grey with a margin first (the model looks for a whole person)."""
    from mg import pose as MP
    if not (LANDMARKS and MP.available()):
        return [None] * len(views)
    out = []
    for v in views:
        a = v.alpha[..., None]
        rgb = (v.rgb * a + 128.0 * (1 - a)).astype(np.uint8)
        pad = int(0.1 * max(rgb.shape[:2]))
        big = np.pad(rgb, ((pad, pad), (pad, pad), (0, 0)), constant_values=128)
        try:
            lm = MP.landmarks(big)
        except Exception as e:  # noqa: BLE001
            log("parts: the pose model failed on %s (%s)" % (v.label, e))
            lm = None
        if lm is not None:
            lm[:, :2] -= pad
        out.append(lm)
    log("parts: pose landmarks found in %d of %d views" % (sum(1 for x in out if x is not None), len(out)))
    return out


def _from_landmarks(caps, sk, lm):
    """The limbs' capsules moved onto the pose landmarks where they see both ends (the depth order and thickness stay the
    bones'). Its left and right are taken as they fit the bones best (a back view's sides may come swapped)."""
    pts = {k: lm[k, :2] for k in range(len(lm))}
    seen = {k: lm[k, 2] >= LM_SEEN for k in range(len(lm))}
    for side, ids in (("L", (17, 19, 21)), ("R", (18, 20, 22))):
        w = 15 if side == "L" else 16
        tip = lm[list(ids), :2].mean(axis=0)
        pts["hand" + side] = lm[w, :2] + 1.2 * (tip - lm[w, :2])
        seen["hand" + side] = bool(seen[w]) and bool(np.all(lm[list(ids), 2] >= LM_SEEN * 0.6))

    def cost(swap):
        c = 0.0
        for b, part, q0, q1, r, dep in caps:
            key = (sk.role[b], sk.side[b])
            if key not in LM_PAIRS:
                continue
            if swap:
                key = (key[0], "R" if key[1] == "L" else "L")
            i0, i1 = LM_PAIRS[key]
            if seen[i0] and seen[i1]:
                c += np.linalg.norm(pts[i0] - q0) + np.linalg.norm(pts[i1] - q1)
        return c
    swap = cost(True) < cost(False)
    out = []
    for b, part, q0, q1, r, dep in caps:
        key = (sk.role[b], sk.side[b])
        if key in LM_PAIRS:
            if swap:
                key = (key[0], "R" if key[1] == "L" else "L")
            i0, i1 = LM_PAIRS[key]
            if seen[i0] and seen[i1]:
                q0, q1 = pts[i0], pts[i1]
        out.append([b, part, q0, q1, r, dep])
    return out


def trousers(views) -> bool:
    """Whether the front and back outlines show two trouser legs and no long garment: the legs part high up; or lower down, but the gap opens
    from a point and the figure is as wide above it as below. A coat's hem ends at once: two legs a good way apart, narrower than the coat."""
    said = []
    for v in views:
        if min(v.angle % 180.0, 180.0 - v.angle % 180.0) > 15.0:
            continue
        fig = v.alpha > 0.5
        r = np.nonzero(fig.any(axis=1))[0]
        if len(r) < 50:
            continue
        H, bot = float(np.ptp(r) + 1), int(r.max()) + 1
        rows = []
        for z in range(int(LEGS_FROM * H), int(0.04 * H), -1):
            x = np.nonzero(fig[bot - z])[0]
            if len(x) < 2:
                rows.append((0.0, 0.0))
                continue
            w, k = float(x[-1] - x[0] + 1), np.nonzero(np.diff(x) > 1)[0]
            mid = np.abs(0.5 * (x[k] + x[k + 1]) - 0.5 * (x[0] + x[-1])) < 0.2 * w
            rows.append((w / H, max((x[k + 1] - x[k] - 1)[mid], default=0) / H))
        w, gap = np.array(rows).T
        n = lambda s: max(1, int(s * H))          # noqa: E731
        run = np.convolve(gap >= LEGS_GAP, np.ones(n(0.02)), "valid") >= n(0.02) - 0.5
        if not run.any():
            continue                              # closed to the feet: the outline does not tell
        k = int(np.argmax(run))
        if LEGS_FROM - k / H > LEGS_HIGH:
            said.append(True)
            continue
        step = float(np.median(w[max(0, k - n(0.03)):max(1, k - n(0.005))])) / max(float(np.median(w[k + n(0.005):k + n(0.03)])), 1e-6)
        said.append(gap[min(k + n(0.01), len(gap) - 1)] < HEM_GAP and step < HEM_STEP)
    return bool(said) and all(said)


def outlines(views, made, bound, carved=None, log=print, lms=None) -> list:
    """Per view, an (h, w) int8 array of part indices (PARTS; 0 off the figure). lms: landmarks() (computed when None)."""
    if lms is None:
        lms = landmarks(views, log)
    sk = bound.skel
    radius = {}
    for b in sk.used:
        r = _bone_radius(sk, b)
        radius[b] = r if r is not None else 0.05 * sk.height
    # the long garment, if any (rig.coat_frame on the bound mesh)
    dense, _ = RG._samples(bound.pos[made.faces], np.zeros((len(made.faces), 3), dtype=np.int64), 4)
    _, hips, hem, _ = RG.coat_frame(sk, dense)
    if hem is not None and trousers(views):
        # wide trouser legs that touch are cloth between the legs to the carving as well
        log("parts: the cloth between the legs is trousers by the front and back outlines, no long garment")
        hem = None
    ankles = [sk.org[b][2] for b in (sk.bone("foot", "L"), sk.bone("foot", "R")) if b is not None]
    ankle = float(np.mean(ankles)) if ankles else None
    out = []
    for i, v in enumerate(views):
        h, w = v.alpha.shape
        fig = v.alpha > 0.5
        ys, xs = np.nonzero(fig)
        Pp = np.stack([xs + 0.5, ys + 0.5], axis=1).astype(np.float64)
        # pixels per model unit in this view: the legs are upright in every pose and every view
        hip = sk.bone("thigh", "L")
        knee = sk.bone("calf", "L")
        if hip is not None and knee is not None:
            q = _project(made, bound, i, np.stack([sk.org[hip], sk.org[knee]]))
            ppu = float(abs(q[0, 1] - q[1, 1])) / max(abs(float(sk.org[hip][2] - sk.org[knee][2])), 1e-6)
        else:
            ppu = v.height_px / max(sk.height, 1e-6)
        # 1. the skeleton drawn as capsules, each as thick as the skeleton's own mesh around its bone, the nearest to the
        # camera winning where they overlap (the near arm over the torso in a side view); pixels no capsule covers take
        # the part of the nearest bone, its distance counted in that bone's thickness
        best = np.full(len(Pp), np.inf)
        best_body = np.full(len(Pp), np.inf)
        lab_body = np.full(len(Pp), INDEX["torso"], dtype=np.int8)
        near = np.full(len(Pp), np.inf)
        lab = np.full(len(Pp), INDEX["torso"], dtype=np.int8)
        cap = np.full(len(Pp), -1, dtype=np.int8)
        segs2 = []
        from core import fit as F
        caps = []
        for b, a, e in sk.segments:
            ends = np.stack([a, e])
            q = _project(made, bound, i, ends)
            _, _, dep = F.to_view(RG.to_work(ends, bound.fit.xf), v.angle)
            r = max(radius.get(b, 0.05 * sk.height) * ppu, 1.0)
            caps.append([b, part_of_bone(sk, b), q[0], q[1], r, dep])
        if lms is not None and lms[i] is not None:
            caps = _from_landmarks(caps, sk, lms[i])
        for b, part, q0, q1, r, dep in caps:
            d, t = _seg2(Pp, q0, q1)
            sc = d / r
            win = sc < best
            best[win] = sc[win]
            lab[win] = INDEX[part]
            if not part.startswith(("arm", "hand")):
                win = sc < best_body
                best_body[win] = sc[win]
                lab_body[win] = INDEX[part]
            inside = d <= r
            z = (dep[0] + t * (dep[1] - dep[0])) * made.fits[i].s - np.sqrt(np.maximum(r * r - d * d, 0.0))
            top = inside & (z < near)
            near[top] = z[top]
            cap[top] = INDEX[part]
            segs2.append((b, part, q0, q1, r, sk.role[b]))
        # an arm or a hand reaches no farther than LIMB_REACH of its own thickness: past that, the nearest body part
        limb = np.isin(lab, [INDEX[p] for p in PARTS if p.startswith(("arm", "hand"))])
        lab = np.where(limb & (best > LIMB_REACH), lab_body, lab)
        lab = np.where(cap >= 0, cap, lab).astype(np.int8)
        lab_img = np.zeros((h, w), dtype=np.int8)
        lab_img[ys, xs] = lab
        # 2. arms beside the body, from the figure's outer edge (front, back and three quarter views)
        a = v.angle % 180.0
        if a < 60.0 or a > 120.0:
            for side in ("L", "R"):
                arm_segs = [s for s in segs2 if s[1] == "arm %s" % side]
                if not arm_segs:
                    continue
                up = [s for s in arm_segs if s[5] == "upperarm"]
                armpit = (up[0][2][1] + ARM_TOP * (up[0][3][1] - up[0][2][1])) if up else -1e9
                rw = 2.0 * np.median([s[4] for s in arm_segs if s[1].startswith("arm")] or [s[4] for s in arm_segs])
                pts = np.concatenate([np.stack([s[2], s[3]]) for s in arm_segs])
                top, bot = int(max(0, pts[:, 1].min())), int(min(h - 1, pts[:, 1].max()))
                body_x = float(np.median(xs))
                outward = 1 if float(pts[:, 0].mean()) >= body_x else -1
                for y in range(top, bot + 1):
                    row = np.nonzero(fig[y])[0]
                    if not len(row):
                        continue
                    edge = row.max() if outward > 0 else row.min()
                    # where the arm bone crosses this row
                    xb = None
                    for s in arm_segs:
                        y0, y1 = s[2][1], s[3][1]
                        if min(y0, y1) <= y <= max(y0, y1) and abs(y1 - y0) > 1e-6:
                            xb = s[2][0] + (y - y0) / (y1 - y0) * (s[3][0] - s[2][0])
                            part = s[1]
                            break
                    if xb is None or abs(edge - xb) > ARM_EDGE * rw or y < armpit:
                        continue
                    lo, hi = (edge - rw, edge) if outward > 0 else (edge, edge + rw)
                    cols = row[(row >= lo) & (row <= hi)]
                    cur = lab_img[y, cols]
                    take = np.isin(cur, [INDEX["torso"], INDEX["skirt"], INDEX["leg L"], INDEX["leg R"], INDEX[part]])
                    lab_img[y, cols[take]] = INDEX[part]
        # 3. the skirt of a long garment, between its hem and the hips
        if hem is not None:
            zs = _project(made, bound, i, np.array([[0.0, 0.0, hips], [0.0, 0.0, hem]]))
            r0, r1 = int(zs[0, 1]), int(zs[1, 1])
            band = np.zeros((h, w), dtype=bool)
            band[max(0, r0):max(0, r1)] = True
            m = band & np.isin(lab_img, [INDEX["torso"], INDEX["leg L"], INDEX["leg R"]])
            lab_img[m] = INDEX["skirt"]
        # 4. the feet, below the ankles
        if ankle is not None:
            ya = int(_project(made, bound, i, np.array([[0.0, 0.0, ankle]]))[0, 1])
            for side in ("L", "R"):
                m = np.zeros((h, w), dtype=bool)
                m[max(0, ya):] = True
                m &= lab_img == INDEX["leg %s" % side]
                lab_img[m] = INDEX["foot %s" % side]
        if SNAP_ROUNDS:
            arm_w = [2.0 * s_[4] for s_ in segs2 if s_[1].startswith("arm")]
            lab_img = snap(lab_img, v.rgb, fig, float(np.median(arm_w)) if arm_w else 0.05 * v.height_px)
        if GAPS and v.like is None:      # a measured cut-out (the BMP generator's core/cutout.py) has its gaps already
            gap = backdrop_gaps(v, lab_img)
            lab_img[gap] = 0
        lab_img = tidy(lab_img, lab_img > 0)
        out.append(lab_img)
    if HANDS:
        hands_from_front(views, out, log)
    log("parts: %s" % "; ".join("%s %s" % (v.label, ", ".join("%s %.0f%%" % (p, 100.0 * float((o == INDEX[p]).sum()) / max(1, int((o > 0).sum())))
                                                         for p in PARTS[1:] if (o == INDEX[p]).any()))
                               for v, o in zip(views, out)))
    return out


HANDS = True            # the hands in the side and three quarter views corrected by what the front and the back show of them
HAND_SURE = 0.85        # the hand's colours tell it from the body beside it when they sort this share of the front's pixels right
HAND_SIZE = (0.35, 2.2) # a hand found by its colour has this much of the front's hand area (least, most)


def _mix(px, k=3):
    """A small colour mixture: [(weight, mean, inverse covariance, log of the determinant)]."""
    from core import imgops as I
    px = px[np.linspace(0, len(px) - 1, min(len(px), 4000)).astype(np.int64)].astype(np.float64)
    cen, _ = I.kmeans(px, min(k, max(1, len(px) // 20)), iters=8)
    own = np.argmin(((px[:, None] - cen[None]) ** 2).sum(axis=2), axis=1)
    out = []
    for j in range(len(cen)):
        q = px[own == j]
        if len(q) < 8:
            continue
        S = np.cov(q.T) + np.eye(px.shape[1]) * 16.0
        out.append((len(q) / float(len(px)), q.mean(axis=0), np.linalg.inv(S), float(np.linalg.slogdet(S)[1])))
    return out


def _loglik(px, mix):
    px = px.astype(np.float64)
    best = np.full(len(px), -np.inf)
    for w, mu, iS, ld in mix:
        d = px - mu
        best = np.logaddexp(best, np.log(w) - 0.5 * ld - 0.5 * np.einsum("ni,ij,nj->n", d, iS, d))
    return best


def hands_from_front(views, labels, log=print):
    """The front and the back show a hand free of the body: how high it hangs, how large it is and its colours. In the other views
    the skeleton places it, a little off when the character's arm is not the skeleton's, and it takes in a strip of the leg.
    There the hand becomes the piece of the front's hand colours at the front's height, next to the arm; where the colours do
    not tell it from the clothes behind it (black gloves on black trousers), the arm's own band carried on down at the front's
    height and width. labels are changed in place."""
    from core import imgops as I
    ref = [i for i, v in enumerate(views) if min(v.angle % 180.0, 180.0 - v.angle % 180.0) < 15.0]
    rest = [i for i in range(len(views)) if i not in ref]
    if not ref or not rest:
        return
    frac = lambda v, r: (v.bottom - (r + 0.5)) / v.height_px          # noqa: E731  how high up the figure a row is
    said = []
    for side in ("L", "R"):
        H, A = INDEX["hand %s" % side], INDEX["arm %s" % side]
        limbs = [INDEX[p] for p in PARTS if p.startswith(("arm", "hand"))]
        hp, bp, zs, area, wide = [], [], [], [], []
        for i in ref:
            v, lab = views[i], labels[i]
            m = lab == H
            if m.sum() < 30:
                continue
            core = m & ~_dil(~m, 1)
            hp.append(v.rgb[core if core.sum() > 20 else m])
            r = np.nonzero(m.any(axis=1))[0]
            zs.append((frac(v, r.max()), frac(v, r.min())))
            area.append(m.sum() / v.height_px ** 2)
            wide.append(np.median([np.ptp(np.nonzero(m[q])[0]) + 1 for q in r]) / v.height_px)
            band = np.zeros_like(m)
            band[max(0, r.min() - len(r) // 2):r.max() + len(r) // 2] = True
            bp.append(v.rgb[band & (lab > 0) & ~np.isin(lab, limbs) & ~_dil(m, 2)])
        if not hp:
            continue
        hp, bp = np.concatenate(hp), np.concatenate(bp)
        z0, z1 = min(z[0] for z in zs) - 0.008, max(z[1] for z in zs) + 0.008
        size, width = float(np.mean(area)), float(np.mean(wide))
        sure = False
        if len(hp) >= 30 and len(bp) >= 30:
            mh, mb = _mix(hp), _mix(bp)
            right = 0.5 * float((_loglik(hp, mh) > _loglik(hp, mb)).mean()) + 0.5 * float((_loglik(bp, mb) > _loglik(bp, mh)).mean())
            sure = right >= HAND_SURE
        for i in rest:
            v, lab = views[i], labels[i]
            m = lab == H
            arm = lab == A
            if not m.any() or not arm.any():
                continue
            h, w = lab.shape
            rows = np.arange(h)
            inz = (frac(v, rows) >= z0) & (frac(v, rows) <= z1)
            ar = np.nonzero(arm.any(axis=1))[0]
            tail = ar[-max(4, int(0.03 * v.height_px)):]
            x0 = float(np.median([np.nonzero(arm[r])[0].min() for r in tail]))
            x1 = float(np.median([np.nonzero(arm[r])[0].max() for r in tail]))
            mid, half = 0.5 * (x0 + x1), 0.5 * width * v.height_px
            new, how = None, ""
            if sure:
                reach = int(round(0.06 * v.height_px))
                field = (lab > 0) & inz[:, None] & _dil(m | (arm & inz[:, None]), reach)
                field[:, :max(0, int(x0) - reach)] = False
                field[:, int(x1) + reach + 1:] = False
                ys, xs = np.nonzero(field)
                score = np.zeros((h, w))
                score[ys, xs] = np.clip(_loglik(v.rgb[ys, xs], mh) - _loglik(v.rgb[ys, xs], mb), -6.0, 6.0)
                hit = field & (I.blur(score, 1.0) > 0)
                pl, n = _components(hit)
                if n:
                    cnt = np.bincount(pl.reshape(-1), minlength=n + 1).astype(np.float64)
                    cnt[0] = 0
                    q = I.fill_holes(pl == int(np.argmax(cnt)))
                    s = float(q.sum()) / v.height_px ** 2
                    if HAND_SIZE[0] * size <= s <= HAND_SIZE[1] * size:
                        new, how = q & (lab > 0), "by its colour"
            if new is None:
                band = np.zeros((h, w), dtype=bool)
                band[inz, max(0, int(round(mid - half))):int(round(mid + half)) + 1] = True
                band[:ar.max() + 1] &= ~arm[:ar.max() + 1]
                new, how = band & np.isin(lab, [H] + [INDEX[p] for p in ("torso", "skirt", "leg L", "leg R")]), "by the arm's band"
                if new.sum() < 0.3 * size * v.height_px ** 2:
                    continue
            lost = m & ~new
            lab[new] = H
            # what is no longer the hand takes the nearest body part in its row (or the one below)
            body = np.where(np.isin(lab, limbs), 0, lab)
            for y, x in zip(*np.nonzero(lost)):
                c = np.nonzero(body[y])[0]
                if not len(c):
                    c, y2 = np.nonzero(body[min(h - 1, y + 1)])[0], min(h - 1, y + 1)
                else:
                    y2 = y
                lab[y, x] = body[y2, c[np.argmin(np.abs(c - x))]] if len(c) else INDEX["torso"]
            labels[i] = tidy(lab, lab > 0)
            said.append("%s %s %s" % (v.label, {"L": "left", "R": "right"}[side], how))
    if said:
        log("parts: hands set from the front's and the back's: %s" % "; ".join(said))


UNSURE = -1             # sure_labels: a pixel near a border that may be either part's
SURE_EDGE = (0.10, 0.22)  # sure_labels: pixels this near another limb's or the body's border are not sure (of the arm's width): in the
                        # front and back views, where the arm's line was found, and in the others, where the skeleton placed it
SURE_REACH = 0.45       # sure_labels: ... and up to this near when their colour is the other part's and not their own
FOREIGN = 3.0           # foreign: how much likelier (natural log) the other part's colours must make a pixel


def limb_colours(views, labels, rgbs=None) -> dict:
    """Each arm's and hand's colours, and those of the body beside them, from the sure inside of the front's and the back's outlines:
    {side: {"arm": mix, "hand": mix, "body": mix}}; a side without enough of them is left out."""
    ref = [i for i, v in enumerate(views) if min(v.angle % 180.0, 180.0 - v.angle % 180.0) < 15.0]
    limbs = [INDEX[p] for p in PARTS if p.startswith(("arm", "hand"))]
    out = {}
    for side in ("L", "R"):
        A, H = INDEX["arm %s" % side], INDEX["hand %s" % side]
        px = {"arm": [], "hand": [], "body": []}
        for i in ref:
            v, lab, rgb = views[i], labels[i], (views[i].rgb if rgbs is None else rgbs[i])
            limb = np.isin(lab, (A, H))
            r = np.nonzero(limb.any(axis=1))[0]
            if len(r) < 10:
                continue
            wide = max(2, int(round(0.15 * np.median(limb[r].sum(axis=1)))))
            body = (lab > 0) & ~np.isin(lab, limbs)
            for key, m in (("arm", lab == A), ("hand", lab == H)):
                other = (lab > 0) & ~limb
                px[key].append(rgb[m & ~_dil(other, wide) & ~_dil(lab == 0, 1)])
            rows = np.zeros(lab.shape, dtype=bool)
            rows[r.min() + len(r) // 4:r.max() + 1] = True
            px["body"].append(rgb[body & rows & _dil(limb, int(round(0.10 * v.height_px))) & ~_dil(limb, wide) & ~_dil(lab == 0, 1)])
        px = {k: np.concatenate(x) if x else np.zeros((0, 3)) for k, x in px.items()}
        if len(px["arm"]) < 60 or len(px["body"]) < 60:
            continue
        out[side] = {k: _mix(x, 5) if len(x) >= 60 else None for k, x in px.items()}
    return out


def foreign(px, is_hand, col, limb: bool):
    """Which colours px (n, 3) are the other part's and not their own. limb: they are an arm's (is_hand: its hand's) and the other is
    the body beside it; else they are the body's and the other is that arm and hand."""
    body = _loglik(px, col["body"])
    arm = _loglik(px, col["arm"])
    hand = _loglik(px, col["hand"]) if col["hand"] is not None else np.full(len(px), -1e9)
    if limb:
        return body - np.where(is_hand, np.maximum(hand, np.where(col["hand"] is None, arm, -1e9)), arm) > FOREIGN
    return np.maximum(arm, hand) - body > FOREIGN


def sure_labels(views, labels, rgbs=None) -> list:
    """The part outlines for painting: the pixels near a border between an arm and the body that may be either's are UNSURE, so no
    part is painted from them. Near means SURE_EDGE of the arm's width; up to SURE_REACH a pixel is not sure either when its colour
    is the other part's and not its own (a strip of the belt inside the sleeve's outline). Where the two have the same colours (a
    figure all in black) only the distance counts."""
    cols = limb_colours(views, labels, rgbs)
    limbs = {s: (INDEX["arm %s" % s], INDEX["hand %s" % s]) for s in ("L", "R")}
    out = []
    for i, (v, lab) in enumerate(zip(views, labels)):
        n = lab.astype(np.int8).copy()
        square = min(v.angle % 180.0, 180.0 - v.angle % 180.0) < 15.0
        rgb = (v.rgb if rgbs is None else rgbs[i]).astype(np.float64)
        for side, (A, H) in limbs.items():
            limb = np.isin(lab, (A, H))
            if not limb.any():
                continue
            rest = (lab > 0) & ~limb
            r = np.nonzero(limb.any(axis=1))[0]
            wide = float(np.median(limb[r].sum(axis=1)))
            e = max(1, int(round(SURE_EDGE[0 if square else 1] * wide)))
            n[(limb & _dil(rest, e)) | (rest & _dil(limb, e))] = UNSURE
            if side not in cols:
                continue
            f = max(e + 1, int(round(SURE_REACH * wide)))
            cuff = _dil(lab == H, max(2, int(round(0.02 * v.height_px))))
            for m, isl in ((limb & _dil(rest, f), True), (rest & _dil(limb, f), False)):
                ys, xs = np.nonzero(m)
                if not len(ys):
                    continue
                bad = foreign(rgb[ys, xs], lab[ys, xs] == H, cols[side], isl)
                if isl:             # at the cuff either the sleeve's or the glove's colours are its own
                    c = cuff[ys, xs]
                    bad &= ~c | foreign(rgb[ys, xs], lab[ys, xs] != H, cols[side], True)
                q = np.zeros(lab.shape, dtype=bool)
                q[ys[bad], xs[bad]] = True
                # the other part's strip lies at the border; a patch of such a colour in the middle (a badge on the sleeve) is its own
                pl, k = _components(q)
                if k:
                    edge = _dil(rest if isl else limb, e + 1)
                    at = np.zeros(k + 1, dtype=bool)
                    at[np.unique(pl[edge & q])] = True
                    at[0] = False
                    q = at[pl]
                n[_dil(q, 1) & m] = UNSURE
            if v.like is not None:
                # a sliver of backdrop between the two, too small for the cut-out to open
                n[_dil(v.like, 1) & _dil(limb, f) & _dil(rest | (lab == 0), f) & (lab > 0)] = UNSURE
        out.append(n)
    return out


SNAP_ROUNDS = 8         # snap: rounds of letting each pixel near a part's border take the part that fits it best
SNAP_REACH = 0.6        # snap: how far (in arm widths) a part may grow past where the bones put it
SNAP_PRIOR = 1.5        # snap: the cost of a pixel being a part, per arm width away from where the bones put that part
SNAP_SMOOTH = 0.6       # snap: the cost of a neighbour of another part, where the colour runs on (none across a colour edge)


def _dil(m, n):
    for _ in range(n):
        g = m.copy()
        g[1:] |= m[:-1]
        g[:-1] |= m[1:]
        g[:, 1:] |= m[:, :-1]
        g[:, :-1] |= m[:, 1:]
        m = g
    return m


def snap(lab, rgb, fig, width_px):
    """The parts the bones placed, moved onto the picture's own edges and colours: near each border every pixel takes the
    part whose colours (the mean and spread of the middle of each part) fit it best, held back by how far it is from where
    the bones put that part and by its neighbours' parts where the colour runs on (across a colour edge the neighbours do
    not hold it). A few rounds; a part grows or shrinks at most SNAP_REACH arm widths."""
    col = rgb.astype(np.float64) / 255.0
    h, w = lab.shape
    present = [k for k in range(1, len(PARTS)) if (lab == k).any()]
    if len(present) < 2:
        return lab
    reach = max(2, int(round(SNAP_REACH * width_px)))
    # how far each pixel is from where the bones put each part (in pixels, up to reach)
    dist = {}
    for k in present:
        m = lab == k
        d = np.full((h, w), np.inf)
        d[m] = 0.0
        cur = m
        for r in range(1, reach + 1):
            nxt = _dil(cur, 1)
            d[nxt & ~cur] = r
            cur = nxt
        dist[k] = d
    # colour models from the middle of each part
    models = {}
    for k in present:
        m = lab == k
        core = m & ~_dil(~m, 3)
        if core.sum() < 30:
            core = m
        c = col[core]
        models[k] = (c.mean(axis=0), np.maximum(c.std(axis=0), 0.04))
    # edge strength between neighbours (right and down)
    ex = np.exp(-(((col[:, 1:] - col[:, :-1]) ** 2).sum(axis=2)) / 0.01)
    ey = np.exp(-(((col[1:] - col[:-1]) ** 2).sum(axis=2)) / 0.01)
    cur = lab.copy()
    for _ in range(SNAP_ROUNDS):
        border = np.zeros((h, w), dtype=bool)
        border[:, 1:] |= cur[:, 1:] != cur[:, :-1]
        border[:, :-1] |= cur[:, 1:] != cur[:, :-1]
        border[1:] |= cur[1:] != cur[:-1]
        border[:-1] |= cur[1:] != cur[:-1]
        band = _dil(border, 2) & fig
        if not band.any():
            break
        best = np.full((h, w), np.inf)
        pick = cur.copy()
        for k in present:
            mu, sd = models[k]
            data = (((col - mu) / sd) ** 2).sum(axis=2) * 0.5
            prior = SNAP_PRIOR * dist[k] / max(width_px, 1.0)
            # neighbours of another part, weighted by how much the colour runs on between them
            sm = np.zeros((h, w))
            diff = (cur[:, 1:] != k).astype(np.float64) * ex
            sm[:, :-1] += diff
            diff = (cur[:, :-1] != k).astype(np.float64) * ex
            sm[:, 1:] += diff
            diff = (cur[1:] != k).astype(np.float64) * ey
            sm[:-1] += diff
            diff = (cur[:-1] != k).astype(np.float64) * ey
            sm[1:] += diff
            cost = data + prior + SNAP_SMOOTH * sm * 4.0
            cost[~np.isfinite(dist[k])] = np.inf
            win = band & (cost < best)
            best[win] = cost[win]
            pick[win] = k
        changed = int((pick != cur).sum())
        cur = pick
        if changed == 0:
            break
    cur[~fig] = 0
    return cur


GAPS = True             # backdrop showing through the cut-out (between an arm and the body) belongs to no part
GAP_SPREAD = 2.0        # a pixel may be backdrop when its colour is within this many times the backdrop's own spread of it
GAP_MIN = 3.0           # ... and at least this close always counts (0..255 a channel, the mean of three)
GAP_MOST = 0.03         # a gap piece larger than this share of the figure is not a gap (a dark garment on a dark backdrop)
ISLAND = 0.002          # a part's piece smaller than this share of the figure joins the part around it ...
KEEP_PIECE = 0.2        # ... and so does any piece smaller than this share of the part's largest piece


def backdrop_colour(v):
    """(the backdrop's colour, how close a pixel must be to count as it): the median of the crop's sure backdrop, and
    GAP_SPREAD times its 99th percentile spread (at least GAP_MIN)."""
    sure = v.alpha < 0.05
    if sure.sum() < 50:
        return None, 0.0
    px = v.rgb[sure].reshape(-1, 3).astype(np.float64)
    med = np.median(px, axis=0)
    spread = float(np.percentile(np.abs(px - med).mean(axis=1), 99))
    return med, max(GAP_MIN, GAP_SPREAD * spread)


EDGE_BAND = 3           # the cut-out's edge band: pixels this close to its border, or whose alpha is not solid (< 0.95)


def edge_band(v):
    fig = v.alpha > 0.5
    return (v.alpha < 0.95) | _dil(~fig, EDGE_BAND)


def backdrop_gaps(v, lab):
    """The figure's pixels that are the backdrop after all, lying between two parts (an arm or hand and the body, or the two
    legs; never at the figure's outer edge alone: a dark boot on a dark backdrop stays): the backdrop's colour joined to the
    outside through pixels of that colour in the cut-out's soft edge, or pieces closed in by the figure that are the
    backdrop's colour as plainly and as flatly as the backdrop itself."""
    bg, close = backdrop_colour(v)
    fig = v.alpha > 0.5
    if bg is None:
        return np.zeros(fig.shape, dtype=bool)
    near = np.abs(v.rgb.astype(np.float64) - bg).mean(axis=2) <= close
    # the colour test acts only in the cut-out's soft edge (its alpha not solid, or within EDGE_BAND pixels of its border):
    # the solid inside of the figure is the figure, however dark
    cand = fig & near & edge_band(v)
    reach = ~fig
    while True:
        g = _dil(reach, 1) & (cand | ~fig)
        if (g == reach).all():
            break
        reach = g
    gap = reach & fig
    # pieces of the backdrop closed in by the figure (the space between an arm and the body above a hand that rests on the
    # hip, between the legs above where they touch): the backdrop's colour as plainly as the backdrop itself has it (its own
    # spread, half the closeness) and as flat (a dark coat's shadows have folds and grain, the backdrop none)
    d = np.abs(v.rgb.astype(np.float64) - bg).mean(axis=2)
    tight = fig & (d <= max(GAP_MIN, 0.5 * close))
    gap = gap | tight
    if not gap.any():
        return gap
    # keep only the pieces of it that lie between two parts: an arm or a hand and the body, or the two legs
    limb = np.isin(lab, [INDEX[p] for p in PARTS if p.startswith(("arm", "hand"))])
    other = (lab > 0) & ~limb
    legs = {s_: np.isin(lab, [INDEX["leg %s" % s_], INDEX["foot %s" % s_]]) for s_ in ("L", "R")}
    out = np.zeros_like(gap)
    lab_g, n = _components(gap)
    most = GAP_MOST * int(fig.sum())
    noise = float(np.percentile(np.abs(v.rgb[v.alpha < 0.05].astype(np.float64) - bg).mean(axis=1), 90)) if (v.alpha < 0.05).any() else 0.0
    for k in range(1, n + 1):
        m = lab_g == k
        if m.sum() > most or m.sum() < 6:
            continue
        if not (m & edge_band(v)).any() and float(np.percentile(d[m], 90)) > max(GAP_MIN, 2.0 * noise + 1.0):
            continue                      # closed in, but not flat backdrop: the figure's own dark cloth
        ring = _dil(m, 3) & ~m
        if ((ring & limb).any() and (ring & other).any()) or ((ring & legs["L"]).any() and (ring & legs["R"]).any()):
            out |= m
    return out


def _components(m):
    """Connected pieces (4-neighbours) of a boolean image: (labels 1..n, 0 off it; n)."""
    h, w = m.shape
    big = h * w + 1
    lab = np.where(m, np.arange(1, h * w + 1).reshape(h, w), big)
    while True:
        cur = lab.copy()
        cur[1:] = np.minimum(cur[1:], lab[:-1])
        cur[:-1] = np.minimum(cur[:-1], lab[1:])
        cur[:, 1:] = np.minimum(cur[:, 1:], lab[:, :-1])
        cur[:, :-1] = np.minimum(cur[:, :-1], lab[:, 1:])
        cur = np.where(m, cur, big)
        if (cur == lab).all():
            break
        lab = cur
    ids = np.unique(lab[m])
    out = np.zeros((h, w), dtype=np.int32)
    out[m] = np.searchsorted(ids, lab[m]) + 1
    return out, len(ids)


def tidy(lab, fig):
    """Each part in one or a few pieces: a piece smaller than ISLAND of the figure takes the part most of its neighbours have."""
    small = max(4, int(ISLAND * int(fig.sum())))
    out = lab.copy()
    for k in range(1, len(PARTS)):
        m = out == k
        if not m.any():
            continue
        pieces, n = _components(m)
        if n <= 1:
            continue
        sizes = np.bincount(pieces.reshape(-1), minlength=n + 1)
        sizes[0] = 0
        keep_at = max(small, int(KEEP_PIECE * sizes.max()))
        for q in np.nonzero(sizes[1:] < keep_at)[0] + 1:
            piece = pieces == q
            ring = _dil(piece, 1) & ~piece & fig
            nb = out[ring]
            nb = nb[(nb > 0) & (nb != k)]
            if len(nb):
                out[piece] = np.bincount(nb).argmax()
    return out


def fragments(lab) -> dict:
    """Pieces per part (the check: one or a few)."""
    return {p: _components(lab == INDEX[p])[1] for p in PARTS[1:] if (lab == INDEX[p]).any()}


def backdrop_in_parts(v, lab) -> float:
    """The share of the parts' pixels that have the backdrop's colour (the check: none should)."""
    bg, close = backdrop_colour(v)
    if bg is None:
        return 0.0
    near = np.abs(v.rgb.astype(np.float64) - bg).mean(axis=2) <= close
    on = lab > 0
    band = edge_band(v) & on
    return float((near & band).sum()) / max(1, int(on.sum()))


def coverage(v, lab) -> float:
    """The share of the cut-out's solid inside (alpha solid, EDGE_BAND in from its border) that has a part (the check: 95%+)."""
    solid = (v.alpha > 0.95) & ~_dil(~(v.alpha > 0.5), EDGE_BAND)
    return float(((lab > 0) & solid).sum()) / max(1, int(solid.sum()))


def colour_image(lab) -> np.ndarray:
    img = np.zeros(lab.shape + (3,), dtype=np.uint8)
    for p, c in PART_COLOURS.items():
        img[lab == INDEX[p]] = c
    return img


def overlay(v, lab) -> np.ndarray:
    """The picture with each part tinted and its outline drawn."""
    rgb = v.rgb.astype(np.float32)
    col = colour_image(lab).astype(np.float32)
    on = lab > 0
    img = rgb.copy()
    img[on] = rgb[on] * 0.55 + col[on] * 0.45
    edge = np.zeros(lab.shape, dtype=bool)
    edge[:-1] |= lab[:-1] != lab[1:]
    edge[1:] |= lab[:-1] != lab[1:]
    edge[:, :-1] |= lab[:, :-1] != lab[:, 1:]
    edge[:, 1:] |= lab[:, :-1] != lab[:, 1:]
    img[edge & on] = (255, 255, 255)
    return img.clip(0, 255).astype(np.uint8)


def save(views, labels, out: str, name: str) -> list:
    files = []
    for v, lab in zip(views, labels):
        tag = v.label.replace(" ", "")
        p1 = os.path.join(out, "%s_parts_%s.png" % (name, tag))
        Image.fromarray(colour_image(lab)).save(p1)
        p2 = os.path.join(out, "%s_parts_overlay_%s.png" % (name, tag))
        Image.fromarray(overlay(v, lab)).save(p2)
        p3 = os.path.join(out, "%s_view_%s.png" % (name, tag))
        Image.fromarray(v.rgb).save(p3)          # the view's own picture (the window draws the parts over it)
        files += [p1, p2, p3]
    return files


def read(views, folder: str, name: str):
    """Edited part maps (NAME_parts_<view>.png in folder), each pixel the part whose colour is nearest; None for a view with
    no such file."""
    cols = np.array([PART_COLOURS[p] for p in PARTS], dtype=np.float64)
    out = []
    for v in views:
        p = os.path.join(folder, "%s_parts_%s.png" % (name, v.label.replace(" ", "")))
        if not os.path.isfile(p):
            out.append(None)
            continue
        img = np.asarray(Image.open(p).convert("RGB"), dtype=np.float64)
        if img.shape[:2] != v.alpha.shape:
            raise ValueError("%s is %dx%d; the view is %dx%d" % (p, img.shape[1], img.shape[0], v.alpha.shape[1], v.alpha.shape[0]))
        d = ((img[:, :, None, :] - cols[None, None]) ** 2).sum(axis=3)
        lab = np.argmin(d, axis=2).astype(np.int8)
        lab[v.alpha <= 0.5] = 0
        out.append(lab)
    return out


def vertex_parts(views, labels, made) -> np.ndarray:
    """A part for every point of the made mesh: the part its place shows in the views that see it (votes weighted by how
    squarely each view sees it); a point no view sees takes the part of the nearest point that has one."""
    from mg import paths
    paths.bmpgen()
    from core import fit as F
    from core import project as PR
    pos = made.paint_pos()
    tri = pos[made.faces]
    fn = np.cross(tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0])
    nor = np.zeros_like(pos)
    for k in range(3):
        np.add.at(nor, made.faces[:, k], fn)
    nor /= np.maximum(np.linalg.norm(nor, axis=1, keepdims=True), 1e-12)
    votes = np.zeros((len(pos), len(PARTS)))
    for i, (v, lab) in enumerate(zip(views, labels)):
        if lab is None:
            continue
        ft = made.fits[i]
        _, _, d = F.view_axes(ft.angle)
        cos = nor @ d
        dm = PR.depth_map(made.subject, ft.angle, 1024)
        x, y, depth = F.to_view(pos, ft.angle)
        hh, ww = dm.zb.shape
        j = np.clip(((x - dm.x0) * dm.k).astype(np.int64), 0, ww - 1)
        ii = np.clip(((dm.ytop - y) * dm.k).astype(np.int64), 0, hh - 1)
        vis = (cos > 0.2) & (depth <= dm.zb[ii, j] + 0.01 * made.height)
        X, Y = ft.forward(pos)
        h, w = lab.shape
        c = np.clip(np.round(X).astype(np.int64), 0, w - 1)
        r = np.clip(np.round(Y).astype(np.int64), 0, h - 1)
        L = lab[r, c].astype(np.int64)
        ok = vis & (L > 0)
        votes[np.nonzero(ok)[0], L[ok]] += cos[ok]
    part = np.argmax(votes, axis=1)
    none = votes.max(axis=1) <= 0
    if none.any() and (~none).any():
        src = np.nonzero(~none)[0]
        from mg import rig as RG
        part[none] = part[src][RG._nearest(pos[none], pos[src])]
    return part.astype(np.int8)

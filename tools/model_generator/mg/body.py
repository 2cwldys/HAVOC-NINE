"""The body's own repairs, against the skeleton it is rigged to (mg/repair.py tries them; each is kept only when it helps).

On the voxels (then the surface is made again, so it stays one closed surface with no hole):
    fill_torso   the torso made whole where one view's cut-out took a piece out of it: a voxel of the torso's region that the
                 other side of the body has (mirrored across the skeleton's middle) and that every line of sight but one has
                 inside is put back. Measured by the torso's asymmetry: the share of its voxels that differ from their mirror.
    open_arms    a real gap between each arm and the torso or coat: at each height from the armpit (35% down the skeleton's
                 upper arm) to below the hand, the slit between the arm (the body's outermost run on that side, in the arm's
                 depth) and the torso is found where the pictures show it; where they do not, it is carried there, as far in
                 from the arm's outer edge as at the nearest height where they do, and cut GAP wide (at least 1.5 voxels).
                 The surface behind it is closed again by the new surface. Measured by the deformation and the triangles
                 that join an arm bone to a torso or leg bone below the armpit (webs).

On the mesh:
    joint_report the distance from each joint of the skeleton (shoulders, elbows, wrists, hips, knees, ankles) to the middle of
                 the mesh's limb there (the mean of the limb's points in a thin slab across the bone at the joint).
    fit_joints   the mesh moved so the middle of each limb at each joint sits on the joint: each joint's offset spread over the
                 limb's points near it (a Gaussian of 7% of the height), twice.
    webs         the count named above.
ASCII only.
"""
from __future__ import annotations

import copy
import math

import numpy as np

from mg import carve as C
from mg import rig as RG
from mg import skel as SK
from core import imgops as I  # noqa: E402  (mg.carve has put the BMP generator on the path)

ARM_FROM = 0.35        # the gap starts this far down the upper arm
GAP = 0.3              # the gap is this share of the arm's thickness ...
GAP_MIN = 2.0          # ... and at least this many voxels
SLIT = 1.0             # a coat's slit is this many voxels wide: closed to the eye at rest


def _vox_segments(sk, bound, made):
    """The skeleton's segments in the carving's voxels: [(bone, a, b)], and model units per voxel."""
    xf = bound.fit.xf
    out = []
    for b, a, e in sk.segments:
        va = made.to_voxels(RG.to_work(a[None], xf))[0]
        ve = made.to_voxels(RG.to_work(e[None], xf))[0]
        out.append((b, va, ve))
    return out, xf["k"] * made.scale


def _dist_kinds(P, segs, sk):
    """Per point the distance to the nearest torso, arm and leg segment."""
    out = {k: np.full(len(P), np.inf) for k in ("torso", "arm", "leg", "shoulder")}
    for b, a, e in segs:
        d, _ = SK.seg_dist(P, a, e)
        k = sk.kind[b]
        out[k] = np.minimum(out[k], d)
    return out


def _torso_region(P, segs, sk):
    d = _dist_kinds(P, segs, sk)
    hips = [a[2] for b, a, e in segs if sk.role[b] == "thigh"]
    heads = [a[2] for b, a, e in segs if sk.role[b] == "head"]
    lo = float(np.mean(hips)) if hips else P[:, 2].min()
    hi = float(np.mean(heads)) if heads else P[:, 2].max()
    return (d["torso"] < d["arm"]) & (d["torso"] < d["leg"]) & (P[:, 2] >= lo) & (P[:, 2] <= hi)


def body_mid(c, segs, sk) -> float:
    """The body's middle across (x, in voxels): the mean of its voxels between the hips and the head."""
    P = C.centres(c)
    ins = c.occupancy > 0
    hips = [a[2] for b, a, e in segs if sk.role[b] == "thigh"]
    heads = [a[2] for b, a, e in segs if sk.role[b] == "head"]
    lo = float(np.mean(hips)) if hips else 0.45 * c.occupancy.shape[2]
    hi = float(np.mean(heads)) if heads else 0.85 * c.occupancy.shape[2]
    band = ins & (P[..., 2] >= lo) & (P[..., 2] <= hi)
    return float(P[..., 0][band].mean()) if band.any() else 0.0


def _mirror_index(c, segs, sk):
    """For every voxel, the flat index of its mirror across the body's middle (x to 2 m - x), or -1 off the grid."""
    m = body_mid(c, segs, sk)
    nx, ny, nz = c.occupancy.shape
    i = np.arange(nx)
    x = i - c.R + 0.5
    im = np.round(2 * m - x + c.R - 0.5).astype(np.int64)
    ok = (im >= 0) & (im < nx)
    idx = np.arange(nx * ny * nz).reshape(nx, ny, nz)
    mi = np.full((nx, ny, nz), -1, dtype=np.int64)
    mi[ok] = idx[im[ok]]
    return mi.reshape(-1), m


def asymmetry(c, sk, bound, made) -> float:
    segs, _ = _vox_segments(sk, bound, made)
    P = C.centres(c).reshape(-1, 3)
    mi, _ = _mirror_index(c, segs, sk)
    ins = c.occupancy.reshape(-1) > 0
    # only voxels inside, or whose mirror is, can count: the torso region is measured on those alone
    cand = np.nonzero((mi >= 0) & (ins | ins[np.maximum(mi, 0)]))[0]
    reg = _torso_region(P[cand], segs, sk)
    ok = cand[reg]
    a, b = ins[ok], ins[mi[ok]]
    u = (a | b).sum()
    return float((a ^ b).sum()) / float(u) if u else 0.0


def fill_torso(c, sk, bound, made, log=print):
    if c.groups < 2:                      # one line of sight: nothing but its outline says what is missing
        return c.occupancy, 0
    segs, _ = _vox_segments(sk, bound, made)
    P = C.centres(c).reshape(-1, 3)
    reg = _torso_region(P, segs, sk)
    mi, m = _mirror_index(c, segs, sk)
    F = c.occupancy.reshape(-1).copy()
    ins = F > 0
    votes = c.votes.reshape(-1)
    ok = reg & (mi >= 0) & ~ins
    add = np.zeros_like(ins)
    add[ok] = ins[mi[ok]] & (votes[ok] >= c.groups - 1)
    F[add] = np.maximum(F[mi[add]], 0.05)
    log("  fill torso: %d voxels put back (mirrored across x = %.1f, where all lines of sight but one have them)" % (int(add.sum()), m))
    return F.reshape(c.occupancy.shape), int(add.sum())


def _arm_radius(c, chain, torso_segs, log):
    """The arm's own thickness from the pictures: along the forearm and the lower upper arm, from the bone outward (away from
    the torso) to where the body ends; the median, in voxels. None when the bones are not inside the body."""
    F = c.occupancy
    nx, ny, nz = F.shape

    def inside(p):
        i, j, k = int(np.floor(p[0] + c.R)), int(np.floor(p[1] + c.R)), int(np.floor(p[2]))
        return 0 <= i < nx and 0 <= j < ny and 0 <= k < nz and F[i, j, k] > 0
    found = []
    for n, (b, a, e) in enumerate(chain[:2]):
        ts = np.linspace(0.5, 0.9, 5) if n == 0 else np.linspace(0.15, 0.85, 7)
        u = (e - a) / max(np.linalg.norm(e - a), 1e-9)
        for t in ts:
            s = a + t * (e - a)
            if not inside(s):
                continue
            # the nearest point of the torso's axis, and the way out from it, square to the arm
            best = None
            for _, ta, te in torso_segs:
                d, tt = SK.seg_dist(s[None], ta, te)
                q = ta + tt[0] * (te - ta)
                if best is None or d[0] < best[0]:
                    best = (d[0], q)
            o = s - best[1]
            o -= (o @ u) * u
            o[2] = 0.0
            if np.linalg.norm(o) < 1e-6:
                continue
            o /= np.linalg.norm(o)
            r = 0.0
            while r < 0.25 * nz and inside(s + (r + 0.5) * o):
                r += 0.5
            found.append(r + 0.25)
    return float(np.median(found)) if len(found) >= 3 else None


def _slit_rows(c, chain, mid, sg, r, z0, z1):
    """Per voxel height from z0 to z1 along an arm: (height, the slit's place across, the arm's depth middle, its depth half,
    whether the pictures already show the slit there). Across means the distance from the body's middle toward this side."""
    F = c.occupancy > 0
    P = C.centres(c)
    nz = F.shape[2]
    rows = []
    for k in range(max(0, int(z0)), min(nz, int(np.ceil(z1)))):
        # the arm's bone at this height: the point of the chain nearest in height
        best = None
        for b, a, e in chain:
            if (a[2] - k - 0.5) * (e[2] - k - 0.5) <= 0 and abs(e[2] - a[2]) > 1e-6:
                t = (k + 0.5 - a[2]) / (e[2] - a[2])
                best = a + t * (e - a)
                break
        if best is None:
            ends = [x for _, a, e in chain for x in (a, e)]
            best = min(ends, key=lambda q: abs(q[2] - k - 0.5))
        y0 = best[1]
        sl = F[:, :, k]
        Y = P[:, :, k, 1]
        band = np.abs(Y - y0) <= 1.5 * r
        lat = (P[:, 0, k, 0] - mid) * sg
        col = (sl & band).any(axis=1)                       # per x column: any of the band inside
        order = np.argsort(-lat)                            # from the far side inward
        on = col[order]
        if not on.any():
            continue
        i_out = int(np.argmax(on))
        j = i_out
        while j < len(on) and on[j]:
            j += 1
        arm_cols = order[i_out:j]
        g = j
        while g < len(on) and not on[g] and lat[order[g]] > 0:
            g += 1
        seen = g > j and g < len(on) and lat[order[g]] > 0
        arm_in = float(lat[order[j - 1]])
        ys = Y[arm_cols][sl[arm_cols] & band[arm_cols]]
        ym = float(ys.mean()) if len(ys) else float(y0)
        yh = (float(ys.max()) - float(ys.min())) / 2.0 + 1.0 if len(ys) else r
        if seen:
            place = (arm_in + float(lat[order[g - 1]])) / 2.0 if g - 1 >= j else arm_in - 1.0
        else:
            place = float(lat[order[i_out]]) - 2.0 * r
        rows.append([k, place, ym, yh, bool(seen), float(lat[order[i_out]])])
    # where the pictures show no slit, its place follows the nearest height where they do, as far from the arm's outer edge
    seen_rows = [x for x in rows if x[4]]
    if seen_rows:
        for x in rows:
            if not x[4]:
                near = min(seen_rows, key=lambda q: abs(q[0] - x[0]))
                x[1] = x[5] - (near[5] - near[1])
    return rows


def open_arms(c, sk, bound, made, log=print):
    """The slit between each arm and the body, carried from where the pictures show it up to the armpit (ARM_FROM down the
    upper arm) and down past the hand, GAP wide; pieces cut loose are left out. Returns (occupancy, voxels cut)."""
    segs, vpu = _vox_segments(sk, bound, made)
    mid = body_mid(c, segs, sk)
    P = C.centres(c)
    F = c.occupancy.copy()
    cut = np.zeros(F.shape, dtype=bool)
    info = []
    r = sk.radius["arm"] / vpu
    gap = max(GAP_MIN, GAP * r)
    for side in ("L", "R"):
        chain = []
        for role in ("upperarm", "forearm", "hand"):
            b = sk.bone(role, side)
            chain += [s_ for s_ in segs if s_[0] == b][:1] if b is not None else []
        if len(chain) < 2:
            continue
        sg = 1.0 if chain[0][1][0] >= mid else -1.0
        up = chain[0]
        z_top = up[1][2] + ARM_FROM * (up[2][2] - up[1][2])
        z_bot = min(chain[-1][1][2], chain[-1][2][2]) - r
        rows = _slit_rows(c, chain, mid, sg, r, z_bot, z_top)
        n_cut = 0
        for k, place, ym, yh, seen, outer in rows:
            if seen:
                continue
            lat = (P[:, :, k, 0] - mid) * sg
            box = (np.abs(lat - place) <= gap / 2.0) & (np.abs(P[:, :, k, 1] - ym) <= yh + 1.0) & (F[:, :, k] > 0)
            cut[:, :, k] |= box
            n_cut += int(box.sum())
        info.append("%s arm: slit shown by the pictures at %d of %d heights, carried through the other %d (%d voxels cut)"
                    % ({"L": "left", "R": "right"}[side], sum(1 for x in rows if x[4]), len(rows), sum(1 for x in rows if not x[4]),
                       n_cut))
    F[cut] = np.minimum(F[cut], -0.25)
    inside = F > 0
    ii, jj, kk = np.nonzero(inside)
    if len(ii):
        d = (ii - c.R + 0.5) ** 2 + (jj - c.R + 0.5) ** 2 + ((kk + 0.5 - 0.55 * F.shape[2]) * 0.5) ** 2
        s0 = int(np.argmin(d))
        body = C._flood(inside, (ii[s0], jj[s0], kk[s0]))
        loose = inside & ~body
        F = np.where(loose, np.minimum(F, -0.25), F)
        info.append("%d loose voxels left out" % int(loose.sum()))
    log("  open arms: " + "; ".join(info))
    return F, int(cut.sum())


LIMB_RADIUS = 1.0      # limbs: the tube's radius against the skeleton's own mesh around that bone (its 75th percentile)
LIMB_JOIN = 1.3        # limbs: the torso keeps its voxels this many upper-arm radii around the shoulder joint (the seam)


def _bone_radius(sk, b):
    """The skeleton's own mesh's thickness around bone b (model units): the 75th percentile of its points' distances to the
    bone's segment."""
    rp = sk.ref_tris.reshape(-1, 3).astype(np.float64)
    rb = sk.carrier[sk.ref_bones.reshape(-1)]
    mine = rp[rb == b]
    segs = [(a, e) for bb, a, e in sk.segments if bb == b]
    if not len(mine) or not segs:
        return None
    d = np.min([SK.seg_dist(mine, a, e)[0] for a, e in segs], axis=0)
    return float(np.percentile(d, 75))


def limbs(c, sk, bound, made, log=print):
    """The arms and hands made as limbs of their own (the carving cannot part an arm that touches the body in every
    picture): along each arm's bones (upper arm, forearm, hand) a tube as thick as the skeleton's own arm there, kept inside
    the pictures' outlines; the torso and coat carved without them, cut flat GAP_MIN beside each tube (the coat's side where
    the arm hung), joined to the arm only around the shoulder. Returns (occupancy, {side: (tube voxels, voxels taken from
    the torso)})."""
    segs, vpu = _vox_segments(sk, bound, made)
    mid = body_mid(c, segs, sk)
    P = C.centres(c)
    shp = c.occupancy.shape
    Pf = P.reshape(-1, 3)
    ins = (c.occupancy > 0).reshape(-1)
    near_fig = ins.reshape(shp).copy()
    for ax in range(3):
        for sh in (1, -1):
            near_fig |= np.roll(ins.reshape(shp), sh, axis=ax)
    near_fig = near_fig.reshape(-1)
    torso = ins.copy()
    arms = np.zeros(len(ins), dtype=bool)
    info = {}
    for side in ("L", "R"):
        chain = []
        for role in ("upperarm", "forearm", "hand"):
            b = sk.bone(role, side)
            if b is None:
                continue
            for bb, a, e in segs:
                if bb == b:
                    r = _bone_radius(sk, b)
                    if r is not None:
                        chain.append((role, a, e, LIMB_RADIUS * r / vpu))
                    break
        if len(chain) < 2:
            continue
        # the voxels to look at: a box around the chain
        lo = np.min([np.minimum(a, e) - rr - GAP_MIN - 2 for _, a, e, rr in chain], axis=0)
        hi = np.max([np.maximum(a, e) + rr + GAP_MIN + 2 for _, a, e, rr in chain], axis=0)
        box = np.nonzero(np.all((Pf >= lo) & (Pf <= hi), axis=1))[0]
        Q = Pf[box]
        tube = np.zeros(len(box), dtype=bool)
        clear = np.zeros(len(box), dtype=bool)
        for role, a, e, rr in chain:
            d, t = SK.seg_dist(Q, a, e)
            tube |= d <= rr
            clear |= d <= rr + GAP_MIN
        sg = 1.0 if chain[0][1][0] >= mid else -1.0
        shoulder, r_up = chain[0][1], chain[0][3]
        join = np.linalg.norm(Q - shoulder, axis=1) <= LIMB_JOIN * r_up
        # the arm: the tube, inside (or next to) the pictures' body
        arm = tube & near_fig[box]
        # the torso loses what is beside the arm, outward of the arm's inner side, except around the shoulder
        lat = (Q[:, 0] - mid) * sg
        knots = sorted([(a[2], (a[0] - mid) * sg) for _, a, e, rr in chain] + [(chain[-1][2][2], (chain[-1][2][0] - mid) * sg)])
        axis_lat = np.interp(Q[:, 2], [k[0] for k in knots], [k[1] for k in knots])
        rr_at = np.max([rr for _, _, _, rr in chain])
        cut = clear & ~join & (lat >= axis_lat - rr_at - GAP_MIN)
        before = int(torso[box].sum())
        torso[box[cut]] = False
        arms[box[arm]] = True
        info[side] = (int(arm.sum()), before - int(torso[box].sum()))
    keep = torso | arms
    F = c.occupancy.reshape(-1).copy()
    F = np.where(keep, np.maximum(F, 0.05), np.minimum(F, -0.25)).reshape(shp).astype(np.float32)
    # pieces apart from the body (a hand cut loose) are not left out: a limb is its own piece above the shoulder join
    log("  limbs: " + "; ".join("%s arm %d voxels as a limb, %d taken from the torso beside it"
                                % ({"L": "left", "R": "right"}[k], v[0], v[1]) for k, v in info.items()))
    return F, info


PART_GAP = 6.0         # parted limbs: the gap cut beside a limb, in voxels (narrower, the cut-down to the budget welds it shut)


def part_voxels(c, views, labels):
    """A part for every voxel of the carving (parts.PARTS index; 0 outside): each view gives the voxel nearest to it on every
    line of sight the part its outline has there; the voxels no view sees take the part of the nearest voxel that has one."""
    import numpy as np
    shp = c.occupancy.shape
    ins = (c.occupancy > 0).reshape(-1)
    P = C.centres(c).reshape(-1, 3)
    idx = np.nonzero(ins)[0]
    Q = P[idx]
    votes = np.zeros((len(idx), 16), dtype=np.int16)
    for v, lab, sh in zip(views, labels, c.shifts):
        if lab is None:
            continue
        s_ = C._Sampler(v, c.voxels)
        xv = s_.xview(Q[:, 0], Q[:, 1])
        a = np.radians(v.angle)
        depth = -Q[:, 0] * np.sin(a) + Q[:, 1] * np.cos(a)
        cols = s_.cols(xv, sh)
        rows = s_.rows(Q[:, 2])
        h, w = lab.shape
        # one line of sight a voxel wide
        bx = np.floor(xv + 0.5).astype(np.int64)
        bz = np.floor(Q[:, 2]).astype(np.int64)
        key = (bz - bz.min()) * (bx.max() - bx.min() + 1) + (bx - bx.min())
        order = np.lexsort((depth, key))
        first = np.ones(len(order), dtype=bool)
        first[1:] = key[order][1:] != key[order][:-1]
        front = order[first]
        ci = np.clip(np.round(cols[front]).astype(np.int64), 0, w - 1)
        ri = np.clip(np.round(rows[front]).astype(np.int64), 0, h - 1)
        L = lab[ri, ci].astype(np.int64)
        ok = L > 0
        np.add.at(votes, (front[ok], L[ok]), 1)
    part = np.argmax(votes, axis=1).astype(np.int8)
    has = votes.max(axis=1) > 0
    full = np.zeros(len(ins), dtype=np.int8)
    full[idx[has]] = part[has]
    grid = full.reshape(shp)
    inside = ins.reshape(shp)
    # the voxels no view sees: the part of the nearest seen one, a layer at a time
    for _ in range(200):
        todo = inside & (grid == 0)
        if not todo.any():
            break
        best = np.zeros(shp, dtype=np.int8)
        for ax in range(3):
            for sh_ in (1, -1):
                nb = np.roll(grid, sh_, axis=ax)
                best = np.where((best == 0) & (nb > 0), nb, best)
        grid = np.where(todo & (best > 0), best, grid)
    return grid


def part_gaps(c, sk, bound, made, views, labels, log=print):
    """The arms (and hands) parted from the body where the part outlines say they are separate parts: the body's voxels within
    PART_GAP of a limb, below the shoulders, are taken out (the limb keeps its whole thickness); the shoulders stay joined. Returns (occupancy, {"voxels": cut, "grid": the voxels' parts})."""
    import numpy as np
    from mg import parts as PT
    grid = part_voxels(c, views, labels)
    segs, vpu = _vox_segments(sk, bound, made)
    grid = _limbs_on_bones(grid, c, sk, segs, vpu)
    limb = np.isin(grid, [PT.INDEX[p] for p in PT.PARTS if p.startswith(("arm", "hand"))])
    body = (grid > 0) & ~limb
    shoulders = [a for b, a, e in segs if sk.role[b] == "upperarm"]
    elbows = [e for b, a, e in segs if sk.role[b] == "upperarm"]
    if shoulders:
        top = float(np.mean([a[2] - 0.25 * (a[2] - e[2]) for a, e in zip(shoulders, elbows)]))
    else:
        top = 0.75 * c.occupancy.shape[2]
    P = C.centres(c)
    below = P[..., 2] < top
    # the gap is taken from the body's side only: an arm is thin and keeps its whole thickness; the coat beside it loses
    # PART_GAP voxels of its side where the arm hung against it
    near_limb = limb.copy()
    for _ in range(int(np.ceil(PART_GAP))):
        near_limb = _dil3(near_limb)
    cut = below & body & near_limb
    F = np.where(cut, np.minimum(c.occupancy, -0.25), c.occupancy).astype(np.float32)
    log("  parted limbs: %d voxels cut between the arms and the body below the shoulders (%d voxels are arm or hand)"
        % (int(cut.sum()), int(limb.sum())))
    return F, {"voxels": int(cut.sum()), "grid": grid}


def grid_parts(grid, c, made):
    """A part for every point of the made mesh from the carving's voxels' parts (part_voxels): the part of the voxel it lies
    in, or of the nearest labelled voxel (the surface lies between voxels)."""
    import numpy as np
    g = np.where(c.occupancy > 0, grid, 0).astype(grid.dtype)    # only the voxels this carving still has (not across a cut)
    for _ in range(3):
        todo = g == 0
        if not todo.any():
            break
        best = np.zeros_like(g)
        for ax in range(3):
            for sh in (1, -1):
                nb = np.roll(g, sh, axis=ax)
                best = np.where((best == 0) & (nb > 0), nb, best)
        g = np.where(todo, best, g)
    V = made.to_voxels(made.paint_pos())
    i = np.clip(np.floor(V[:, 0] + c.R).astype(np.int64), 0, g.shape[0] - 1)
    j = np.clip(np.floor(V[:, 1] + c.R).astype(np.int64), 0, g.shape[1] - 1)
    k = np.clip(np.floor(V[:, 2]).astype(np.int64), 0, g.shape[2] - 1)
    return g[i, j, k].astype(np.int8)


def _limbs_on_bones(grid, c, sk, segs, vpu):
    """Each arm's (and hand's) voxels kept only in the pieces that reach its own bones (within two of its thicknesses): a
    patch of the coat the views called arm (seen past the arm in a three quarter view) goes back to the torso."""
    import numpy as np
    from mg import parts as PT
    from mg import rig as RG
    P = C.centres(c).reshape(-1, 3)
    out = grid.copy()
    for side in ("L", "R"):
        ids = [PT.INDEX["arm %s" % side], PT.INDEX["hand %s" % side]]
        m = np.isin(out, ids)
        if not m.any():
            continue
        near = np.zeros(m.size, dtype=bool)
        cand = np.nonzero(m.reshape(-1))[0]
        for b, a, e in segs:
            if sk.side[b] != side or sk.role[b] not in ("upperarm", "forearm", "hand"):
                continue
            r = 2.0 * (_bone_radius(sk, b) or 0.05 * sk.height) / vpu
            d, _ = SK.seg_dist(P[cand], a, e)
            near[cand[d <= r]] = True
        pieces = _pieces3(m)
        keep = np.unique(pieces.reshape(-1)[near])
        keep = keep[keep > 0]
        stray = m & ~np.isin(pieces, keep)
        out[stray] = PT.INDEX["torso"]
    return out


def _pieces3(m):
    """Connected pieces (6-neighbours) of a boolean voxel grid."""
    import numpy as np
    big = m.size + 1
    lab = np.where(m, np.arange(1, m.size + 1).reshape(m.shape), big)
    while True:
        cur = lab.copy()
        for ax in range(3):
            for sh in (1, -1):
                cur = np.minimum(cur, np.roll(lab, sh, axis=ax))
        cur = np.where(m, cur, big)
        if (cur == lab).all():
            break
        lab = cur
    return np.where(m, lab, 0)


PIECE_MOST = 0.3       # piece_parts: an arm's piece holds at most this share of the surface below the shoulders ...
PIECE_TORSO = 0.3      # ... and comes no nearer the spine and pelvis than this share of the torso's thickness
PIECE_LAST = {}        # the last call's (share, nearest to the torso) per side, for the log


ARM_GAP = 2.0          # arm_rings: the ring cut round each arm, in voxels
ARM_SMOOTH = 3         # arm_rings: the ellipses are the median of this many heights either side
HAND_REACH = 1.3       # arm_rings: the hand's voxels: within this many of the hand bone's own thickness
RING_TOP = 0.15        # arm_rings: the ring starts this far down the upper arm (0 the shoulder, 1 the elbow), above where a
                       # web would count (ARM_FROM), so the cut-down's larger triangles at the shoulder do not join them again


def _view_near(views, angles):
    best, bi = 1e9, None
    for i, v in enumerate(views):
        d = min(abs(((v.angle - a) + 180.0) % 360.0 - 180.0) for a in angles)
        if d < best:
            best, bi = d, i
    return bi if best <= 30.0 else None


def arm_rings(c, sk, bound, made, views, labels, log=print):
    """Each arm made its own piece, as the part outlines draw it: per height, the arm's middle and width across from the front
    (or back) view's arm outline, its middle and depth from the side view's (or, where the side view does not see it, as deep
    as wide at the body's own middle), an ellipse; the body's voxels in a ring ARM_GAP wide round that ellipse are taken out,
    from just under the shoulder down past the hand. The arm keeps everything inside its ellipse. Returns (occupancy, voxels
    cut)."""
    import numpy as np
    from mg import parts as PT
    fi = _view_near(views, (0.0, 180.0))
    si = _view_near(views, (90.0, 270.0))
    if fi is None:
        return c.occupancy, 0
    segs, vpu = _vox_segments(sk, bound, made)
    seg = {(sk.role[b], sk.side[b]): (a, e) for b, a, e in segs}
    P = C.centres(c)
    F = c.occupancy.copy()
    ins = F > 0
    nz = F.shape[2]
    cut = np.zeros(F.shape, dtype=bool)
    info = []
    # 1. each arm's outline per height: across from the front (or back) view, depth from the side view where it sees it
    meas, tops = {}, {}
    for side in ("L", "R"):
        if ("upperarm", side) not in seg:
            continue
        sh, el = seg[("upperarm", side)]
        tops[side] = sh[2] - RING_TOP * (sh[2] - el[2])
        ids = (PT.INDEX["arm %s" % side], PT.INDEX["hand %s" % side])
        m = {}
        for k in range(nz):
            z = k + 0.5
            if z >= tops[side]:
                continue
            got = []
            for vi in (fi, si):
                if vi is None:
                    got.append(None)
                    continue
                v, lab, s_ = views[vi], labels[vi], C._Sampler(views[vi], c.voxels)
                r = int(s_.rows(np.array([z]))[0])
                if not (0 <= r < lab.shape[0]):
                    got.append(None)
                    continue
                cols = np.nonzero(np.isin(lab[r], ids))[0]
                if len(cols) < 2:
                    got.append(None)
                    continue
                got.append((v.angle, (cols.min() - v.mid - c.shifts[vi]) / s_.k, (cols.max() + 1 - v.mid - c.shifts[vi]) / s_.k))
            if got[0] is None:
                continue
            ang, a0, a1 = got[0]
            sg = 1.0 if round(ang) % 360 == 0 else -1.0          # xview = X (front) or -X (back)
            x0, x1 = sorted((sg * a0, sg * a1))
            yy = None
            if got[1] is not None:
                ang, b0, b1 = got[1]
                sg = 1.0 if round(ang) % 360 == 90 else -1.0      # xview = Y (left) or -Y (right)
                yy = tuple(sorted((sg * b0, sg * b1)))
            m[k] = ((x0 + x1) / 2.0, max((x1 - x0) / 2.0, 1.0), yy)
        meas[side] = m
    # 2. an arm the side view does not see (behind the body) takes the other arm's depth at that height, else the body's middle
    raw = {side: dict(m) for side, m in meas.items()}
    for side, m in meas.items():
        other = raw.get("R" if side == "L" else "L", {})
        for k, (xc, rx, yy) in list(raw[side].items()):
            if yy is None:
                oy = other.get(k, (None, None, None))[2]
                if oy is not None:
                    yy = oy
                else:
                    ys = P[:, :, k, 1][ins[:, :, k]]
                    yc = float(np.median(ys)) if len(ys) else 0.0
                    yy = (yc - rx, yc + rx)
            m[k] = (xc, rx, (yy[0] + yy[1]) / 2.0, max((yy[1] - yy[0]) / 2.0, 1.0))
    # 3. each arm's voxels: inside its ellipse at every height from its lowest outline to just under the shoulder (heights
    # without an outline carried from the nearest; the ellipses' middles and sizes smoothed over a few heights)
    for side in ("L", "R"):
        ell = meas.get(side)
        if not ell:
            continue
        ks = sorted(ell)
        lo, hi = ks[0], ks[-1]
        arr = np.array([ell[k] if k in ell else ell[min(ks, key=lambda q: abs(q - k))] for k in range(lo, hi + 1)])
        sm = arr.copy()
        for t in range(len(arr)):
            sm[t] = np.median(arr[max(0, t - ARM_SMOOTH):t + ARM_SMOOTH + 1], axis=0)
        arm = np.zeros(F.shape, dtype=bool)
        for t, k in enumerate(range(lo, hi + 1)):
            xc, rx, yc, ry = sm[t]
            X, Y = P[:, :, k, 0], P[:, :, k, 1]
            arm[:, :, k] = ins[:, :, k] & ((((X - xc) / rx) ** 2 + ((Y - yc) / ry) ** 2) <= 1.0)
        # the hand as well, round its bone (a hand that rests on the thigh or the hip is drawn as the leg's in the outlines):
        # its voxels within HAND_REACH of its thickness are the arm's, parted from the leg like the rest of it
        hb = sk.bone("hand", side)
        hs = [(a, e) for b, a, e in segs if b == hb]
        if hb is not None and hs:
            rr = HAND_REACH * (_bone_radius(sk, hb) or sk.radius["arm"]) / vpu
            Pf = P.reshape(-1, 3)
            cand = np.nonzero(ins.reshape(-1))[0]
            d = np.min([SK.seg_dist(Pf[cand], a, e)[0] for a, e in hs], axis=0)
            hand = np.zeros(F.size, dtype=bool)
            hand[cand[d <= rr]] = True
            arm |= hand.reshape(F.shape)
        # the shell round it, in 3D (so no voxel of the body touches the arm from above or below either), up to the shoulder
        shell = arm.copy()
        for _ in range(int(np.ceil(ARM_GAP))):
            shell = _dil3(shell)
        zcap = np.arange(nz)[None, None, :] + 0.5 < tops[side]
        ring = shell & ins & ~arm & zcap
        cut |= ring
        info.append("%s arm: %d heights" % ({"L": "left", "R": "right"}[side], hi - lo + 1))
    F[cut] = np.minimum(F[cut], -0.25)
    log("  arm rings: %s; %d voxels cut round them" % ("; ".join(info), int(cut.sum())))
    return F, int(cut.sum())


SEAM_TOP = 0.3         # arm_seams: the seam ends this far down the upper arm (0 the shoulder, 1 the elbow), just above where a web
                       # would start counting (ARM_FROM)
SEAM_CUT = 1.0         # arm_seams: the cut along the seam, in voxels
SEAM_EDGE = 0.6        # arm_seams: a strong edge of colour takes this much off the cost of crossing the figure there
SEAM_HINT = 1.5        # arm_seams: what it costs to be an arm's width away from where the arm's own width puts its inner side


SEAM_END = 0.12        # arm_seams: how far the front's and the back's lower end of a hand may lie apart and still be one hand's (of the height)
SEAM_WIDE = 0.35       # ... a hand still, not a strip of the thigh's edge: this share of the arm's width
SEAM_HAND = 0.1        # arm_seams: a hand's length (of the height)
TIP_SPAN = 4           # _tips: the heights above and below that are compared
TIP_SURE = 0.7         # ... how much must change there (the colours 0 to 1, the outer edge's step in arm widths 0 to 1) to be the fingertips; 0: off
TIP_REACH = 0.16       # ... and they hang this far below the elbow at least (of the height)
SEAM_LAST = {}         # the last call's hint per side, for the tests


def _seam_costs(c, views):
    """What a seam pays to pass each place of the front and back pictures together: (the places across in half voxels, the cost, how
    solid the figure is there), rows one voxel high. Backdrop is all but free; the figure costs less along an edge of colour."""
    nz = c.occupancy.shape[2]
    gx = np.arange(-2 * c.R, 2 * c.R + 1) * 0.5
    Z, GX = np.meshgrid(np.arange(nz) + 0.5, gx, indexing="ij")
    solid, edge, n = np.zeros(GX.shape), np.zeros(GX.shape), 0
    for i, w in enumerate(views):
        if round(w.angle) % 180 != 0:
            continue
        ws = C._Sampler(w, c.voxels)
        sg = 1.0 if round(w.angle) % 360 == 0 else -1.0
        u, r = ws.cols(sg * GX, c.shifts[i]), ws.rows(Z)
        fig = w.alpha > 0.5
        a = I.sample(I.blur(w.alpha.astype(np.float64), 0.25 * ws.k), u, r, fill=0.0)[0]
        # edges as steps of the brightness's share, not of its level, and against the edges round them: black gloves on black
        # trousers have edges too, and a bright badge elsewhere does not drown them
        lit = np.log(w.rgb.astype(np.float64) + 6.0)
        near = np.maximum(I.blur(fig.astype(np.float64), 0.3 * ws.k), 1e-3)
        col = [I.sample(I.blur(lit[..., q] * fig, 0.3 * ws.k) / near, u, r, fill=0.0)[0] for q in range(3)]
        g = np.sqrt(sum(np.gradient(q, axis=1) ** 2 for q in col)) * (a > 0.5)
        usual = I.blur(g, 8.0) / np.maximum(I.blur((a > 0.5).astype(np.float64), 8.0), 1e-3)
        solid += a
        edge += np.clip(g / np.maximum(3.0 * usual, 0.02), 0.0, 1.0)
        n += 1
    solid, edge = solid / max(n, 1), edge / max(n, 1)
    return gx, 0.02 + solid * (1.0 - SEAM_EDGE * edge), solid


def _cheapest(K):
    """The cheapest way through K's rows, first to last, at most three places aside a row: the place in each row."""
    m = K.shape[1]
    T = K[-1].copy()
    came = np.zeros(K.shape, dtype=np.int64)
    for q in range(len(K) - 2, -1, -1):
        best, who = np.full(m, np.inf), np.zeros(m, dtype=np.int64)
        for s in range(-3, 4):
            o = np.full(m, np.inf)
            o[max(0, s):m + min(0, s)] = T[max(0, -s):m - max(0, s)]
            o = o + 0.03 * abs(s)
            less = o < best
            best[less], who[less] = o[less], (np.arange(m) - s)[less]
        T = best + K[q]
        came[q] = who
    path = np.zeros(len(K), dtype=np.int64)
    path[0] = int(np.argmin(T))
    for q in range(len(K) - 1):
        path[q + 1] = came[q][path[q]]
    return path


def arm_seams(c, sk, bound, made, views, labels, log=print):
    """Each arm taken off the body along the line the front and back pictures draw between them. Where they show the arm beside the
    body, everything outside the line is the arm, at every depth. The line is the cheapest way down the pictures from just under
    the shoulder to under the hand, near where the arm's own width puts its inner side: in from its outer edge by the width it
    has at the heights above and below where backdrop shows on both its sides. The colours only refine it (a black glove on black
    trousers has no edge to find): through the backdrop between arm and body for next to nothing, else along an edge. The voxels
    along it are taken out through the whole depth (carve.seam_gap: no face, edge or corner of the two sides meets), so nothing can
    still join them (a hand on the thigh, the carving's ghost volume in front of and behind it). Where the pictures
    show no gap the two sides are laid against each other again (carve.close_seams). An arm in front of the body at most heights
    has no such line and is left alone. Returns (the carving with its seams noted, occupancy, voxels cut)."""
    from mg import parts as PT
    vi = _view_near(views, (0.0, 180.0))
    if vi is None:
        return c, c.occupancy, 0
    segs, _ = _vox_segments(sk, bound, made)
    seg = {(sk.role[b], sk.side[b]): (a, e) for b, a, e in segs}
    v, lab, s_ = views[vi], labels[vi], C._Sampler(views[vi], c.voxels)
    sf = 1.0 if round(v.angle) % 360 == 0 else -1.0
    F = c.occupancy.copy()
    ins = F > 0
    nz = F.shape[2]
    X = C.centres(c)[:, :, 0, 0]
    rows = s_.rows(np.arange(nz) + 0.5).astype(np.int64)
    body_ids = [PT.INDEX[p] for p in PT.PARTS if p != "none" and not p.startswith(("arm", "hand"))]
    gx, cost, solid = _seam_costs(c, views)
    info, seams = [], []
    for side in ("L", "R"):
        if ("upperarm", side) not in seg:
            continue
        word = {"L": "left", "R": "right"}[side]
        sh, el = seg[("upperarm", side)]
        hi = min(nz, int(np.ceil(sh[2] - SEAM_TOP * (sh[2] - el[2]))))
        ids = [PT.INDEX["arm %s" % side], PT.INDEX["hand %s" % side]]
        wide, at, ends_at = {}, {}, {}
        for k in range(hi):
            r = rows[k]
            if not (0 <= r < lab.shape[0]):
                continue
            x, b = np.nonzero(np.isin(lab[r], ids))[0], np.nonzero(np.isin(lab[r], body_ids))[0]
            if len(x) < 2:
                continue
            wide[k] = len(x) / s_.k
            if not len(b):
                continue
            x, b = sf * (x + 0.5 - v.mid - c.shifts[vi]) / s_.k, sf * (b + 0.5 - v.mid - c.shifts[vi]) / s_.k
            out = 1.0 if np.median(x) > np.median(b) else -1.0
            x, b = np.sort(out * x), np.sort(out * b)
            # the arm's inner edge and the body's outer one; a few stray pixels on the other's side do not count
            inner, outer = x[int(0.05 * len(x))], b[min(len(b) - 1, int(0.98 * len(b)))]
            q0, q1 = np.sort(v.mid + c.shifts[vi] + s_.k * sf * out * np.array([outer, inner])).astype(np.int64)
            clear = (v.alpha[r, max(0, q0):max(0, q1) + 1] < 0.5).any()
            if inner < outer - 0.35 * (x[-1] - x[0]) - 1.0:
                continue                                    # in front of the body here
            free = inner - outer > 1.0 and clear            # backdrop, not just a place the outlines leave open
            # from the outer edge inward, the first backdrop (two pixels at least) with the figure going on behind it
            px = np.nonzero(v.alpha[r] > 0.5)[0]
            px = np.sort(out * sf * (px + 0.5 - v.mid - c.shifts[vi]) / s_.k)[::-1]
            px = px[px > 0]
            jump = np.nonzero(px[:-1] - px[1:] > 2.5 / s_.k)[0]
            if len(jump) and px[jump[0]] > inner + 1.0:
                ends_at[k] = (px[jump[0]], px[jump[0] + 1], px[0])
            at[k] = (out * 0.5 * (inner + outer), out, out * x[int(0.95 * (len(x) - 1))], (x[-1] - inner) if free else None, out * x[-1])
        if not wide:
            continue
        # the hand's lower end: down from the top while there is still a hand's worth of it
        arm_w = max(1.0, float(np.median(list(wide.values()))))

        def end(wide, least=0.15):
            low, miss = hi - 1, 0
            for k in range(hi - 1, -1, -1):
                if wide.get(k, 0.0) >= max(least * arm_w, 1.0):
                    low, miss = k, 0
                else:
                    miss += 1
                    if miss > 3 and low < hi - 1:
                        break
            return low
        low, sure = end(wide), end(wide, SEAM_WIDE)
        # one picture's outline may run on down the thigh in a narrow strip: the hand ends where the first of the two ends it, but not
        # before either of them has it broad
        for i, w in enumerate(views):
            if i == vi or labels[i] is None or round(w.angle) % 180:
                continue
            ws = C._Sampler(w, c.voxels)
            rr = ws.rows(np.arange(nz) + 0.5).astype(np.int64)
            o = {k: np.isin(labels[i][r], ids).sum() / ws.k for k, r in enumerate(rr) if 0 <= r < labels[i].shape[0]}
            o, also = end(o), end(o, SEAM_WIDE)
            if abs(o - low) <= SEAM_END * nz:
                low = max(min(low, o), min(max(low, o), sure, also))
        # backdrop seen inside what the outline calls the arm: the arm ends there. Above the hand only (between thumb and fingers there is
        # backdrop as well), and where the neighbouring heights show it too
        for k, (a, b, edge) in ends_at.items():
            if k in at and k >= low + SEAM_HAND * nz and edge - a >= SEAM_WIDE * arm_w and (k - 1 in ends_at) and (k + 1 in ends_at):
                out = at[k][1]
                at[k] = (out * 0.5 * (a + b), out, at[k][2], edge - a, out * edge)
        ks = np.array(sorted(k for k in at if k >= low))
        if hi - low < 8 or len(ks) < 0.5 * (hi - low):
            info.append("%s arm: not beside the body in the %s picture" % (word, v.label))
            continue
        sg = 1.0 if np.median([at[k][1] for k in ks]) > 0 else -1.0
        ks = np.array([k for k in ks if at[k][1] == sg])
        hint = np.interp(np.arange(low, hi), ks, [at[k][0] for k in ks])
        free = np.array([k for k in ks if at[k][3] is not None])
        girth = None
        if len(free) >= 6:
            # where they touch: the outer edge less the arm's width, carried over from the heights where it is free
            width = np.interp(ks, free, [at[k][3] for k in free])
            width = np.array([np.median(width[max(0, q - ARM_SMOOTH):q + ARM_SMOOTH + 1]) for q in range(len(width))])
            girth = np.where(np.arange(low, hi) >= low + SEAM_HAND * nz, np.interp(np.arange(low, hi), ks, width), np.inf)
            inner = np.array([at[k][4] for k in ks]) - sg * (width + 0.5)
            touch = np.array([at[k][3] is None for k in ks])
            body = np.where(touch, inner, [at[k][0] for k in ks])
            hint = np.interp(np.arange(low, hi), ks, body)
            # a hand narrows to its tips: its inner side hangs straight down from the wrist, it does not follow the outer one in
            q = min(int(round(SEAM_HAND * nz)), len(hint) // 3)
            hint[:q] = sg * np.maximum(sg * hint[:q], sg * float(np.median(hint[q:q + 5])))
        hint = hint[:, None]
        far = np.interp(np.arange(low, hi), ks, [at[k][2] for k in ks])[:, None]
        SEAM_LAST[side] = (low, hint[:, 0].copy(), dict(at), arm_w)
        # the cheapest way, with nearly half an arm left outside it
        K = cost[low:hi] + SEAM_HINT * np.minimum(np.abs(gx[None, :] - hint) / arm_w, 4.0)
        K = np.where((sg * (far - gx[None, :]) < 0.4 * arm_w) | (sg * gx[None, :] < 0.0), 50.0, K)
        path = _cheapest(K)
        line = gx[path]
        # the line runs smoothly along the arm; where backdrop shows between them it may not leave it
        g = np.exp(-0.5 * (np.arange(-6, 7) / 2.5) ** 2)
        even = np.convolve(np.pad(line, 6, mode="edge"), g / g.sum(), mode="valid")
        there = solid[np.arange(low, hi), np.clip(np.round(2.0 * even).astype(np.int64) + 2 * c.R, 0, len(gx) - 1)]
        shown = solid[np.arange(low, hi), path] < 0.5
        line = np.where(shown & (there >= 0.5), line, even)
        # a gap one or two heights tall in the middle of a seam is a hole between folds, not the arm hanging free
        shown = np.convolve(np.pad(shown.astype(np.float64), 2, mode="edge"), np.ones(5), mode="valid") >= 3
        seam = (low, hi, line, shown, side, sg)
        seam = _own_piece(c, views, seam + (_two_lines(c, views, labels, seam, ids, body_ids, float(el[2]), girth),), end)
        seam = _tips(c, views, seam, arm_w, float(el[2]))
        low, shown = seam[0], seam[3]
        seams.append(seam)
        info.append("%s arm: %d heights, %d of them with backdrop between" % (word, hi - low, int(shown.sum())))
    depths = arm_depths(c, sk, bound, made, views, seams)
    for _, _, _, _, side, sg, two in seams:
        if side in depths:
            # where front and back differ, the thing that hangs behind the arm starts at its back, the thing before it at its front
            two["depth"] = np.where(sg * (two["back"] - two["front"]) > 0, depths[side][1], depths[side][0])
    # the arm's voxels that touch the other side go, at every depth
    cut = C.seam_gap(c, seams) & ins
    if cut.any():
        F[cut] = np.minimum(F[cut], -0.25)
        left = F > 0
        ii, jj, kk = np.nonzero(left)
        s0 = int(np.argmin((ii - c.R + 0.5) ** 2 + (jj - c.R + 0.5) ** 2 + ((kk + 0.5 - 0.55 * nz) * 0.5) ** 2))
        body = C._flood(left, (ii[s0], jj[s0], kk[s0]))
        F = np.where(left & ~body, np.minimum(F, -0.25), F)   # crumbs cut loose
    if seams:
        c = copy.copy(c)
        c.seams = seams
        c.depths = depths
    log("  arm seams: %s; %d voxels cut" % ("; ".join(info), int(cut.sum())))
    return c, F, int(cut.sum())


def _cut_low(seam, new):
    """The seam starting at height `new` instead of its own lower end."""
    low, hi, line, shown, side, sg, two = seam
    new = int(np.clip(new, low, max(low, hi - 8)))
    return new, hi, line[new - low:], shown[new - low:], side, sg, {k: q[new - low:] for k, q in two.items()}


def _tips(c, views, seam, arm_w, elbow):
    """The seam ended at the fingertips. A hand that hangs before a coat, a holster or the thigh does not end in backdrop: what lies outside
    the line goes on below it. The tips are the lowest height where that changes colour or the figure's outer edge steps in, in the
    front and back pictures together; where nothing does, the lower end stays."""
    low, hi, _, _, _, sg, two = seam
    if TIP_SURE <= 0.0:
        return seam
    m = TIP_SPAN
    top = int(min(elbow - TIP_REACH * c.voxels, hi - 8))
    base = max(0, low - m)
    total, n = np.zeros(max(0, top + 1 - low)), 0
    for v, shift in zip(views, c.shifts):
        if round(v.angle) % 180 or not len(total):
            continue
        s_ = C._Sampler(v, c.voxels)
        sf = 1.0 if round(v.angle) % 360 == 0 else -1.0
        ln = two["front" if sf > 0 else "back"]
        x = sg * sf * (np.arange(v.alpha.shape[1]) + 0.5 - v.mid - shift) / s_.k
        z = (v.bottom - (np.arange(v.alpha.shape[0]) + 0.5)) / s_.k
        lit = np.log(v.rgb.astype(np.float64) + 12.0)
        edge, col = {}, {}
        for k in range(base, min(hi, top + m + 1)):
            r = np.nonzero((z >= k) & (z < k + 1))[0]
            fig = v.alpha[r] > 0.5
            if not fig.any():
                continue
            edge[k] = float(np.median([x[f].max() for f in fig if f.any()]))
            own = fig & (x[None, :] > sg * float(ln[max(0, k - low)]))
            if own.sum() >= 2 * len(r):
                col[k] = np.median(lit[r][own], axis=0)
        got = np.zeros(len(total))
        for j in range(len(total)):
            k = low + j
            up, under = [q for q in range(k, k + m) if q in col], [q for q in range(k - m, k) if q in col]
            if len(up) < 2:
                continue
            got[j] = 1.0 if len(under) < 2 else min(1.0, np.abs(np.median([col[q] for q in up], axis=0) - np.median([col[q] for q in under], axis=0)).mean() / 0.5)
            a, b = [edge[q] for q in range(k, k + m) if q in edge], [edge[q] for q in range(k - m, k) if q in edge]
            if a and b:
                got[j] += float(np.clip((np.median(a) - np.median(b)) / arm_w, 0.0, 1.0))
        total += got
        n += 1
    if not n:
        return seam
    total /= n
    sure = np.nonzero(total >= TIP_SURE)[0]
    if not len(sure):
        return seam
    j = int(sure[0])
    while j + 1 < len(total) and total[j + 1] > total[j]:
        j += 1
    return _cut_low(seam, low + j)


def _own_piece(c, views, seam, end):
    """The seam (with its two lines) held to the arm's own piece. What the front or the back picture shows outside the line hangs together
    as one piece, the arm; a smaller piece apart from it that goes on inside the line is the body's edge (a coat's side under or beside
    the hand), and the line passes outside it. The seam ends where the arm's piece does. end(widths per height, least) finds a lower end."""
    from mg import parts as PT
    low, hi, line, shown, side, sg, two = seam
    two = {k: np.array(q, dtype=np.float64) for k, q in two.items()}
    ends = []
    for v, shift in zip(views, c.shifts):
        if round(v.angle) % 180:
            continue
        s_ = C._Sampler(v, c.voxels)
        sf = 1.0 if round(v.angle) % 360 == 0 else -1.0
        ln = two["front" if sf > 0 else "back"]
        x = sg * sf * (np.arange(v.alpha.shape[1]) + 0.5 - v.mid - shift) / s_.k              # outward
        z = (v.bottom - (np.arange(v.alpha.shape[0]) + 0.5)) / s_.k
        rows = np.nonzero((z >= low) & (z < hi))[0]
        fig = v.alpha[rows] > 0.5
        over = x[None, :] > sg * np.interp(z[rows], np.arange(low, hi) + 0.5, ln)[:, None]
        lab, n = PT._components(fig & over)
        if not n:
            continue
        size = np.bincount(lab.reshape(-1), minlength=n + 1)
        size[0] = 0
        inner = fig & ~over
        meets = np.zeros_like(inner)
        meets[:, 1:] |= inner[:, :-1]
        meets[:, :-1] |= inner[:, 1:]
        meets[1:] |= inner[:-1]
        meets[:-1] |= inner[1:]
        theirs = np.zeros(n + 1, dtype=bool)
        theirs[np.unique(lab[meets])] = True
        theirs[[0, int(size.argmax())]] = False
        stray, own = theirs[lab], (lab > 0) & ~theirs[lab]
        wide, push = {}, {}
        for r, zr in enumerate(z[rows]):
            k = int(zr)
            wide[k] = max(wide.get(k, 0.0), own[r].sum() / s_.k)
            if stray[r].any():
                a = x[stray[r]].max() + 0.5 / s_.k
                b = x[own[r]].min() - 0.5 / s_.k if own[r].any() else a + 1.0
                if b > a:
                    push[k] = max(push.get(k, -np.inf), 0.5 * (a + b))
        for k, q in push.items():
            if low <= k < hi:
                ln[k - low] = sg * max(q, sg * ln[k - low])
        ends.append((end(wide), end(wide, SEAM_WIDE)))
    if ends:
        a = [q[0] for q in ends]
        new = max(min(a), min(max(a), min(q[1] for q in ends))) if max(a) - min(a) <= SEAM_END * c.voxels else min(a)
        return _cut_low((low, hi, line, shown, side, sg, two), new)
    return low, hi, line, shown, side, sg, two


LINE_BAND = 0.04      # colour_lines: the line may move this far a round (of the figure's height); further out each side is sure
LINE_MIXES = (5,)      # ... how many colours each side's mixture has; with several, the mean of what they say
LINE_ROUNDS = 1        # ... and is found so often
LINE_EDGE = 40.0       # ... what cutting between two pixels of one colour costs, against the log-likelihoods of the pixels themselves
LINE_STEP = 8.0        # ... and a step aside of one pixel from a row to the next
LINE_PULL = 0.1        # ... a pixel away from where the body puts the line
LINE_HOLD = 4.0        # ... and this much more above the elbow (nothing hangs between arm and body there), at heights where the colours do
                       # not tell the two apart (a sleeve on a jacket)
LINE_FAT = 8.0         # ... and a pixel further in than the arm is wide where backdrop shows on both its sides (a pouch of the sleeve's colour) ...
LINE_GIRTH = 1.1       # ... with this much play
LINE_OUT = 0.6         # ... and at most this share of what the body puts outside the line
LINE_TELL = 3.0        # ... colours count in full at heights where they tell the sure pixels of both sides apart by this much
LINE_SAME = 2.0        # the front's and the back's line are one where they are this near (voxels)
LINE_HIGH = 200.0      # ... how much a pixel's height counts beside its colour (levels over the whole height): what lies at this height


def colour_line(v, lab, rows, x0, out, arm_ids, body_ids, band=None, high=None, rounds=None, pull=None, tell=None, above=None, girth=None):
    """One arm's line in one picture, refined: rows (pixel rows, top to bottom), x0 the line's column at each, out +1 when the arm lies to
    its right. The pixels farther than the band from the line teach a colour mixture for the arm and one for the body beside it (with
    their height, so a pouch counts where it hangs); the line is then the cheapest cut between them, one column a row: each pixel of the
    band pays for the side it falls on, the cut pays where it parts like colours and nothing in the backdrop. Repeated with the new
    line. Returns the columns."""
    from mg import parts as PT
    h, w = lab.shape
    H = float(v.height_px)
    n = max(3, int(round((LINE_BAND if band is None else band) * H)))
    hz = LINE_HIGH if high is None else high
    fig = v.alpha > 0.5
    rgb = v.rgb.astype(np.float64)
    rgb = np.minimum(rgb * max(1.0, 100.0 / max(6.0, float(np.median(rgb[fig])))), 400.0)
    if out < 0:
        rgb, fig, lab = rgb[:, ::-1], fig[:, ::-1], lab[:, ::-1]
        x0 = w - np.asarray(x0, dtype=np.float64)
    rgb, fig, lab = rgb[rows], fig[rows], lab[rows]
    m = len(rows)
    high_ = np.repeat((hz * np.arange(m) / H)[:, None], w, axis=1)
    px = np.concatenate([rgb, high_[..., None]], axis=2)
    col = np.arange(w)[None, :] + 0.5
    ids_other = ~np.isin(lab, arm_ids) & ~np.isin(lab, body_ids) & (lab > 0)         # the other arm is neither
    x = np.asarray(x0, dtype=np.float64).copy()
    first = x.copy()
    # between neighbours in a row: how alike they are, against the figure's usual step
    step = ((rgb[:, 1:] - rgb[:, :-1]) ** 2).sum(axis=2)
    both = fig[:, 1:] & fig[:, :-1]
    beta = 1.0 / max(2.0 * float(step[both].mean()), 1e-6) if both.any() else 1.0
    edge = np.zeros((m, w + 1))
    edge[:, 1:w] = np.where(both, LINE_EDGE * np.exp(-beta * step), 0.0)
    for _ in range(LINE_ROUNDS if rounds is None else rounds):
        d = col - x[:, None]
        arm, body = fig & (d > n) & ~ids_other, fig & (d < -n) & (d > -0.14 * H) & ~ids_other
        if arm.sum() < 60:                              # a thin arm: its outer half
            far = np.where(fig, d, -1.0).max(axis=1)[:, None]
            arm = fig & (d > 0.5 * far) & (d > 0)
        if arm.sum() < 60 or body.sum() < 60:
            break
        mixes = [(PT._mix(px[arm], k), PT._mix(px[body], k)) for k in LINE_MIXES]
        if not all(a and b for a, b in mixes):
            break
        like = lambda q: np.mean([np.clip(PT._loglik(q, a) - PT._loglik(q, b), -8.0, 8.0) for a, b in mixes], axis=0)            # noqa: E731
        near = fig & (np.abs(d) <= n)
        score = np.zeros((m, w))                        # > 0: the arm's
        score[near] = like(px[near])
        tell_ = LINE_TELL if tell is None else tell
        hold = np.full(m, LINE_PULL if pull is None else pull)
        if tell_ > 0:
            # a sleeve and a jacket of one cloth: where the sure pixels round this height are not told apart, the colours say nothing
            s_ = np.zeros((m, w))
            sure = arm | body
            s_[sure] = like(px[sure])
            k = max(2, int(round(0.03 * H)))
            run = lambda q: np.convolve(np.pad(q, k), np.ones(2 * k + 1), mode="valid")            # noqa: E731
            apart = np.minimum(run((s_ * arm).sum(axis=1)) / np.maximum(run(arm.sum(axis=1).astype(np.float64)), 1.0),
                               -run((s_ * body).sum(axis=1)) / np.maximum(run(body.sum(axis=1).astype(np.float64)), 1.0))
            told = np.clip(apart / tell_, 0.0, 1.0)
            score *= told[:, None]
            if above is not None:
                hold = hold + LINE_HOLD * (1.0 - told) * above
        # a cut before column q: the band's pixels from q on are the arm's
        c = np.zeros((m, w + 1))
        c[:, 1:] = np.cumsum(score, axis=1)             # what is lost by giving the first q to the body
        q0 = np.arange(w + 1)[None, :] - x[:, None]
        room = LINE_OUT * np.maximum(np.where(fig, col, -1e9).max(axis=1) + 0.5 - first, 0.0)[:, None] + 1.0
        over = np.arange(w + 1)[None, :] - first[:, None] > room
        K = c + edge + np.where((np.abs(q0) > n) | over, 1e6, 0.0) + hold[:, None] * np.abs(np.arange(w + 1)[None, :] - first[:, None])
        if girth is not None:
            edge_ = np.where(fig, col, -1e9).max(axis=1) + 0.5
            deep = (edge_ - LINE_GIRTH * np.where(np.isfinite(girth), girth, 1e6))[:, None] - np.arange(w + 1)[None, :]
            K = K + LINE_FAT * np.maximum(deep, 0.0)
        T, came = K[-1].copy(), np.zeros(K.shape, dtype=np.int64)
        for r in range(m - 2, -1, -1):
            best, who = np.full(w + 1, np.inf), np.zeros(w + 1, dtype=np.int64)
            for s in range(-4, 5):
                o = np.full(w + 1, np.inf)
                o[max(0, s):w + 1 + min(0, s)] = T[max(0, -s):w + 1 - max(0, s)]
                o = o + LINE_STEP * abs(s)
                less = o < best
                best[less], who[less] = o[less], (np.arange(w + 1) - s)[less]
            T = best + K[r]
            came[r] = who
        path = np.zeros(m, dtype=np.int64)
        path[0] = int(np.argmin(T))
        for r in range(m - 1):
            path[r + 1] = came[r][path[r]]
        moved = float(np.abs(path - x).max())
        x = path.astype(np.float64)
        if moved < 1.0:
            break
    return w - x if out < 0 else x


def _two_lines(c, views, labels, seam, ids, body_ids, elbow, girth=None):
    """The seam as the front and as the back picture show it (colour_line), in voxels per height, and the depth where one gives way to the
    other. Where they agree to LINE_SAME they are one line; where they do not, something of the body's hangs behind the arm (the front
    picture shows more of the arm) or before it, and the arm's own depth, from the side picture, says where it ends."""
    low, hi, line, _, side, sg = seam
    z = np.arange(low, hi) + 0.5
    got = {}
    for i, v in enumerate(views):
        if round(v.angle) % 180 or labels[i] is None:
            continue
        s_ = C._Sampler(v, c.voxels)
        sf = 1.0 if round(v.angle) % 360 == 0 else -1.0
        r = s_.rows(z)
        rows = np.arange(max(0, int(r.min())), min(v.alpha.shape[0], int(r.max()) + 1))
        first = np.interp(rows + 0.5, r[::-1], s_.cols(sf * line, c.shifts[i])[::-1])
        x = colour_line(v, labels[i], rows, first, sg * sf, ids, body_ids, above=rows < s_.rows(elbow),
                        girth=None if girth is None else girth[np.clip(np.round((v.bottom - rows - 0.5) / s_.k - 0.5).astype(np.int64) - low, 0, len(girth) - 1)] * s_.k)
        x = sf * (np.interp(r, rows + 0.5, x) - v.mid - c.shifts[i]) / s_.k
        got["front" if sf > 0 else "back"] = x
    got = {k: _even(x, 5, 1.8) for k, x in got.items()}
    f = got.get("front", got.get("back", line))
    b = got.get("back", f)
    off = np.median(np.stack([np.pad(f - b, 2, mode="edge")[q:q + len(f)] for q in range(5)]), axis=0)
    same = np.abs(off) < LINE_SAME
    mean = 0.5 * (f + b)
    f, b = np.where(same, mean, f), np.where(same, mean, b)
    # the arm's depth per height from a side picture's outline of either arm (the one it shows best)
    spans = {}
    for i, v in enumerate(views):
        if labels[i] is None or abs(math.sin(math.radians(v.angle))) < 0.9:
            continue
        s_ = C._Sampler(v, c.voxels)
        sd = 1.0 if round(v.angle) % 360 == 90 else -1.0
        near = "L" if sd > 0 else "R"
        from mg import parts as PT
        m = np.isin(labels[i], (PT.INDEX["arm %s" % near], PT.INDEX["hand %s" % near]))
        for k, r in enumerate(np.clip(s_.rows(z).astype(np.int64), 0, m.shape[0] - 1)):
            q = np.nonzero(m[r])[0]
            if len(q) > 2 and (k not in spans or near == side):
                y = sd * (np.array([q.min(), q.max() + 1]) - v.mid - c.shifts[i]) / s_.k
                spans[k] = (y.min(), y.max())
    if not spans:
        return {"front": mean, "back": mean, "depth": np.zeros(len(z))}
    ks = np.array(sorted(spans))
    lo, hi_ = (np.interp(np.arange(len(z)), ks, [spans[k][a] for k in ks]) for a in (0, 1))
    k = np.ones(9) / 9.0
    lo, hi_ = (np.convolve(np.pad(q, 4, mode="edge"), k, mode="valid") for q in (lo, hi_))
    return {"front": f, "back": b, "depth": np.where(sg * (b - f) > 0, hi_, lo)}


ARM_DEEP = 1.15        # arm_depths: an arm is this many times as deep as it is wide from the front ...
ARM_PLAY = 0.4         # ... and each of its edges may lie this share of that depth away from there, where the side picture has an edge
HAND_PLAY = 0.7        # ... a hand's (its thickness from the front says little about its breadth from the side)
DEEP_EDGE = 1.0        # ... a full edge of colour is worth being this share of the play away
DEEP_LIKE = 2.0        # ... where it hangs: what the arm's colours all over its depth are worth ...
DEEP_PRIOR = 0.3       # ... against hanging its own depth away from the skeleton's arm
DEEP_PIXEL = 0.07      # ... an edge: a voxel of the arm's sure colour left outside, or of the body's taken in


def _lit(v):
    """A picture as bright as any other: its colours at a median of 100 (a black figure's differences count as well)."""
    rgb = v.rgb.astype(np.float64)
    return np.minimum(rgb * max(1.0, 100.0 / max(6.0, float(np.median(rgb[v.alpha > 0.5])))), 400.0)


def _arm_likely(c, views, seam, v):
    """For each pixel of a side picture: how much more it looks like this arm than like the body beside it (-6 to 6), by the colours the
    front and back pictures show on either side of the seam at about that height. Near 0 at heights where those two look alike."""
    from mg import parts as PT
    low, hi, _, _, side, sg = seam[:6]
    got, zs = {True: [], False: []}, {True: [], False: []}
    for i, w in enumerate(views):
        if round(w.angle) % 180:
            continue
        s_ = C._Sampler(w, c.voxels)
        sf = 1.0 if round(w.angle) % 360 == 0 else -1.0
        x = sf * (np.arange(w.alpha.shape[1]) + 0.5 - w.mid - c.shifts[i]) / s_.k
        z = (w.bottom - (np.arange(w.alpha.shape[0]) + 0.5)) / s_.k
        r = np.nonzero((z >= low) & (z < hi))[0]
        ln = np.interp(z[r], np.arange(low, hi) + 0.5, C.seam_line(seam, w.angle))
        d = sg * (x[None, :] - ln[:, None])
        rgb, fig = _lit(w)[r], w.alpha[r] > 0.9
        for arm, m in ((True, fig & (d > 1.0)), (False, fig & (d < -1.0) & (d > -0.14 * c.voxels) & (sg * x[None, :] > 0))):
            q, _ = np.nonzero(m)
            got[arm].append(np.column_stack([rgb[m], LINE_HIGH * z[r][q] / c.voxels]))
            zs[arm].append(z[r][q])
    out = np.zeros(v.alpha.shape)
    A, B = (np.concatenate(got[k]) if got[k] else np.zeros((0, 4)) for k in (True, False))
    if len(A) < 60 or len(B) < 60:
        return out
    ma, mb = PT._mix(A, 6), PT._mix(B, 6)
    if not ma or not mb:
        return out
    like = lambda px: np.clip(PT._loglik(px, ma) - PT._loglik(px, mb), -6.0, 6.0)            # noqa: E731
    # how well the two are told apart round each height
    grid = np.arange(low, hi) + 0.5
    apart = []
    for px, zz, sign in ((A, np.concatenate(zs[True]), 1.0), (B, np.concatenate(zs[False]), -1.0)):
        s, at = sign * like(px), np.clip((zz - low).astype(np.int64), 0, hi - low - 1)
        n, t = np.bincount(at, minlength=hi - low).astype(np.float64), np.bincount(at, s, minlength=hi - low)
        k = np.ones(7)
        apart.append(np.convolve(t, k, mode="same") / np.maximum(np.convolve(n, k, mode="same"), 1.0))
    tell = np.clip(np.minimum(*apart) / LINE_TELL, 0.0, 1.0)
    s_ = C._Sampler(v, c.voxels)
    z = (v.bottom - (np.arange(v.alpha.shape[0]) + 0.5)) / s_.k
    m = (v.alpha > 0.5) & ((z >= low) & (z < hi))[:, None]
    q, _ = np.nonzero(m)
    out[m] = like(np.column_stack([_lit(v)[m], LINE_HIGH * z[q] / c.voxels])) * np.interp(z[q], grid, tell)
    return out


def _even(y, n=6, s=2.5):
    g = np.exp(-0.5 * (np.arange(-n, n + 1) / s) ** 2)
    return np.convolve(np.pad(y, n, mode="edge"), g / g.sum(), mode="valid")


DEPTHS_LAST = {}       # the last call's middle and skeleton per side, for the tests


def arm_depths(c, sk, bound, made, views, seams):
    """How deep each arm is and where: {side: (front's y, back's y)} per height of its seam, in the pictures' voxels. A side picture shows
    the arm before the body, often in the same cloth, so its outline there says little. The arm's width is known from the front, an arm
    is about as deep as wide, and the front and back pictures show its colours and those of the body beside it at each height. So a band
    of that depth is laid down the side picture where it holds the arm's colours and not the body's (a bare hand, a glove, a cuff before
    a belt), smoothly, and near the skeleton's arm where the colours say nothing. Its two edges then move to the edges of colour near
    there. The arm no side picture shows takes the other's, mirrored, and is then moved to where the three
    quarter pictures have it (_far_arm)."""
    segs, _ = _vox_segments(sk, bound, made)
    seg = {(sk.role[b], sk.side[b]): (a, e) for b, a, e in segs}
    got, across = {}, {}
    for seam in seams:
        low, hi, _, _, side, sg = seam[:6]
        z = np.arange(low, hi) + 0.5
        # how wide: the outline's outer edge less the line
        wide = []
        for i, v in enumerate(views):
            if round(v.angle) % 180:
                continue
            s_ = C._Sampler(v, c.voxels)
            sf = 1.0 if round(v.angle) % 360 == 0 else -1.0
            x = sf * (np.arange(v.alpha.shape[1]) + 0.5 - v.mid - c.shifts[i]) / s_.k
            ln = C.seam_line(seam, v.angle)
            row = np.full(len(z), np.inf)
            for k, q in enumerate(np.clip(s_.rows(z).astype(np.int64), 0, v.alpha.shape[0] - 1)):
                m = (v.alpha[q] > 0.5) & (sg * (x - ln[k]) > 0)
                if m.sum() > 2:
                    row[k] = m.sum() / s_.k
            wide.append(row)
        if not wide:
            continue
        wide = np.min(np.array(wide), axis=0)
        ok = np.isfinite(wide)
        if ok.sum() < 8:
            continue
        wide = np.interp(np.arange(len(z)), np.nonzero(ok)[0], wide[ok])
        wide = np.median(np.stack([np.pad(wide, 4, mode="edge")[q:q + len(z)] for q in range(9)]), axis=0)
        across[side] = wide
        chain = [seg[k] for k in (("upperarm", side), ("forearm", side), ("hand", side)) if k in seg]
        pts = np.array([chain[0][0]] + [e for _, e in chain])
        o = np.argsort(pts[:, 2])
        bone = np.interp(z, pts[o, 2], pts[o, 1])
        # the hand is as deep as the wrist above it at least: from the front one sees its thin side
        hand = (z - low) < SEAM_HAND * c.voxels
        deep = ARM_DEEP * np.where(hand, np.maximum(wide, float(np.median(wide[~hand][:6])) if (~hand).any() else 0.0), wide)
        near = [i for i, v in enumerate(views) if math.sin(math.radians(v.angle)) * sg > 0.9]
        if not near:
            got[side] = (z, bone - 0.5 * deep, bone + 0.5 * deep, False)
            continue
        i, v = near[0], views[near[0]]
        s_ = C._Sampler(v, c.voxels)
        sd = 1.0 if math.sin(math.radians(v.angle)) > 0 else -1.0
        gy = np.arange(-2 * c.R, 2 * c.R + 1) * 0.5
        Z, GY = np.meshgrid(z, gy, indexing="ij")
        u, r_ = s_.cols(sd * GY, c.shifts[i]), s_.rows(Z)
        a = I.sample(v.alpha.astype(np.float64), u, r_, fill=0.0)[0]
        like = I.sample(I.blur(_arm_likely(c, views, seam, v), 0.3 * s_.k), u, r_, fill=0.0)[0] * (a > 0.5)
        # where it hangs: the band's middle
        row = np.arange(len(z))[:, None]
        sums = lambda q: np.concatenate([np.zeros((len(z), 1)), np.cumsum(q, axis=1)], axis=1)            # noqa: E731
        place = lambda y: np.clip(np.round((y - gy[0]) * 2.0).astype(np.int64), 0, len(gy))             # noqa: E731
        Sl, Sb = sums(like), sums(a < 0.5)
        i0, i1 = place(GY - 0.5 * deep[:, None]), place(GY + 0.5 * deep[:, None])
        n = np.maximum(i1 - i0, 1)
        K = (-DEEP_LIKE * (Sl[row, i1] - Sl[row, i0]) / n / 6.0 + 2.0 * (Sb[row, i1] - Sb[row, i0]) / n
             + DEEP_PRIOR * ((GY - bone[:, None]) / deep[:, None]) ** 2)
        mid = _even(gy[_cheapest(K)])
        # its two edges
        play = np.maximum(np.where(hand, HAND_PLAY, ARM_PLAY) * deep, 2.0)
        fig = v.alpha > 0.5
        lit = np.log(v.rgb.astype(np.float64) + 6.0)
        soft = np.maximum(I.blur(fig.astype(np.float64), 0.4 * s_.k), 1e-3)
        col = np.stack([I.sample(I.blur(lit[..., q] * fig, 0.4 * s_.k) / soft, u, r_, fill=0.0)[0] for q in range(3)], axis=-1)
        e = np.zeros(GY.shape)
        e[:, 2:-2] = np.sqrt(((col[:, 4:] - col[:, :-4]) ** 2).sum(axis=2))     # over two voxels: a fold's line has none
        e = I.blur(e * (a > 0.5), 1.0)
        usual = float(np.percentile(e[a > 0.5], 80)) if (a > 0.5).any() else 1.0
        e = np.clip(e / max(2.0 * usual, 0.05), 0.0, 1.0)
        edge = []
        at_mid = Sl[row, place(mid[:, None])]
        for s in (-1.0, 1.0):
            far = (GY - (mid + s * 0.5 * deep)[:, None]) / play[:, None]
            inside = s * (Sl[row, place(GY)] - at_mid) * 0.5                    # the colours between the middle and here
            K = far ** 2 + DEEP_EDGE * (1.0 - e) - DEEP_PIXEL * inside + np.where(np.abs(far) > 1.0, 50.0, 0.0) + 2.0 * (a < 0.5)
            edge.append(_even(gy[_cheapest(K)]))
        DEPTHS_LAST[side] = (i, z, mid, bone)
        got[side] = (z, edge[0], edge[1], True)
    out = {}
    for side, (z, y0, y1, seen) in got.items():
        o = got.get("R" if side == "L" else "L")
        if not seen and o is not None and o[3]:
            y0, y1 = np.interp(z, o[0], o[1]), np.interp(z, o[0], o[2])
        if not seen and side in across:
            aside = _far_arm(c, views, [s for s in seams if s[4] == side][0], across[side], y0, y1)
            y0, y1 = y0 + aside, y1 + aside
        out[side] = (y0, y1)
    return out


def _limb_ids():
    from mg import parts as PT
    return {s: (PT.INDEX["arm %s" % s], PT.INDEX["hand %s" % s]) for s in ("L", "R")}


def seam_labels(c, views, labels):
    """The part outlines of the front, back and side views made to agree with the seams: outside an arm's line is that arm (its hand from
    the hand's outline down), inside it never is; in a side view the arm is what lies between its two edges there (arm_depths), down
    to the hand's lower end. In no view is anything below that end the hand's. Returns new labels."""
    from mg import parts as PT
    out = [None if l is None else l.copy() for l in labels]
    ids = _limb_ids()
    limbs = [q for t in ids.values() for q in t]
    for i, (v, lab) in enumerate(zip(views, out)):
        if lab is None or round(v.angle) % 180 != 0 or not c.seams:
            continue
        s_ = C._Sampler(v, c.voxels)
        sf = 1.0 if round(v.angle) % 360 == 0 else -1.0
        x = sf * (np.arange(lab.shape[1]) + 0.5 - v.mid - c.shifts[i]) / s_.k
        z = (v.bottom - (np.arange(lab.shape[0]) + 0.5)) / s_.k
        for seam in c.seams:
            low, hi, _, _, side, sg = seam[:6]
            line = C.seam_line(seam, v.angle)
            A, H = ids[side]
            hr = np.nonzero((lab == H).any(axis=1))[0]
            top = int(hr.min()) if len(hr) else lab.shape[0]
            for r in np.nonzero((z >= low) & (z < hi))[0]:
                at = np.interp(z[r], np.arange(low, hi) + 0.5, line)
                mine = (sg * (x - at) > 0.0) & (lab[r] > 0)
                lost = (sg * (x - at) <= 0.0) & np.isin(lab[r], (A, H))
                lab[r, mine] = H if r >= top else A
                if lost.any():
                    b = np.nonzero((lab[r] > 0) & ~np.isin(lab[r], limbs))[0]
                    q = np.nonzero(lost)[0]
                    lab[r, q] = lab[r, b[np.abs(q[:, None] - b[None, :]).argmin(axis=1)]] if len(b) else PT.INDEX["torso"]
    for v, lab in zip(views, out):
        if lab is None:
            continue
        z = (v.bottom - (np.arange(lab.shape[0]) + 0.5)) * c.voxels / float(v.height_px)
        for seam in c.seams or []:
            lost = (z < seam[0])[:, None] & np.isin(lab, ids[seam[4]])
            for r in np.nonzero(lost.any(axis=1))[0]:
                b = np.nonzero((lab[r] > 0) & ~np.isin(lab[r], limbs))[0]
                q = np.nonzero(lost[r])[0]
                lab[r, q] = lab[r, b[np.abs(q[:, None] - b[None, :]).argmin(axis=1)]] if len(b) else PT.INDEX["torso"]
    for i, (v, lab) in enumerate(zip(views, out)):
        sn = math.sin(math.radians(v.angle))
        if lab is None or abs(sn) < 0.9 or not c.depths:
            continue
        s_ = C._Sampler(v, c.voxels)
        y = (np.arange(lab.shape[1]) + 0.5 - v.mid - c.shifts[i]) / s_.k * (1.0 if sn > 0 else -1.0)
        z = (v.bottom - (np.arange(lab.shape[0]) + 0.5)) / s_.k
        for seam in c.seams:
            low, hi, _, _, side, sg = seam[:6]
            if sg * sn < 0 or side not in c.depths:
                continue
            A, H = ids[side]
            at = np.arange(low, hi) + 0.5
            y0, y1 = (np.interp(z, at, q) for q in c.depths[side])
            rows = np.arange(lab.shape[0])
            on = (z >= low) & (z < hi)
            mine = on[:, None] & (y[None, :] > y0[:, None]) & (y[None, :] < y1[:, None]) & (lab > 0)
            lost = (z < hi)[:, None] & ~mine & np.isin(lab, limbs)
            hand = z < low + SEAM_HAND * c.voxels               # hand.wrists finds its true start
            for r in rows[lost.any(axis=1)]:
                b = np.nonzero((lab[r] > 0) & ~np.isin(lab[r], limbs))[0]
                q = np.nonzero(lost[r])[0]
                lab[r, q] = lab[r, b[np.abs(q[:, None] - b[None, :]).argmin(axis=1)]] if len(b) else PT.INDEX["torso"]
            lab[mine] = np.where(np.broadcast_to(hand[:, None], lab.shape)[mine], H, A)
    return out


FAR_OUT = 1.5          # _far_arm: an arm is the outline's when this many voxels of it stand out past the body ...
FAR_MOST = 0.07        # ... and is moved at most this much of the height


def _far_arm(c, views, seam, wide, y0, y1):
    """How far (in depth, per height) an arm that no side picture shows stands from where its mirror image does. A three quarter picture from
    the other side sees it behind the body, but where it stands out there its edge is the figure's outline, and with its place across
    known from the front that edge gives its depth. Where the body's own edge is as far out nothing is known; the heights between
    follow smoothly."""
    low, hi, _, _, _, sg = seam[:6]
    P = C.centres(c)
    ins = c.occupancy > 0
    z = np.arange(low, hi) + 0.5
    x0 = 0.5 * (C.seam_line(seam, 0.0) + C.seam_line(seam, 180.0)) + 0.5 * sg * wide
    total, count = np.zeros(len(z)), np.zeros(len(z))
    for i, v in enumerate(views):
        s_ = C._Sampler(v, c.voxels)
        if s_.s * sg > -0.3 or abs(s_.c) < 0.3:
            continue
        e = 1.0 if s_.c * sg > 0 else -1.0                              # the side of this picture the arm stands out on
        reach = np.sqrt((0.5 * wide * s_.c) ** 2 + (0.5 * (y1 - y0) * s_.s) ** 2)
        for k, q in enumerate(np.clip(s_.rows(z).astype(np.int64), 0, v.alpha.shape[0] - 1)):
            f = np.nonzero(v.alpha[q] > 0.5)[0]
            Q = P[:, :, low + k]
            Q = Q[ins[:, :, low + k] & (sg * (Q[..., 0] - C.seam_x(seam, Q[..., 1], Q[..., 2])) <= 0)]
            if len(f) < 3 or not len(Q):
                continue
            edge = ((f.max() + 1 if e > 0 else f.min()) - v.mid - c.shifts[i]) / s_.k
            if e * edge - (e * (Q[:, 0] * s_.c + Q[:, 1] * s_.s)).max() < FAR_OUT:
                continue
            total[k] += (edge - e * reach[k] - x0[k] * s_.c) / s_.s - 0.5 * (y0[k] + y1[k])
            count[k] += 1.0
    ok = count > 0
    if ok.sum() < 6:
        return np.zeros(len(z))
    d = total[ok] / count[ok]
    most = FAR_MOST * c.voxels
    d = np.clip(np.interp(np.arange(len(z)), np.nonzero(ok)[0], d), -most, most)
    d = np.median(np.stack([np.pad(d, 5, mode="edge")[q:q + len(z)] for q in range(11)]), axis=0)
    return _even(d)


def seam_tops(c, made):
    """How high each arm's seam reaches on the made mesh: (left, right), -inf where there is none."""
    top = {"L": -np.inf, "R": -np.inf}
    for s in c.seams or []:
        top[s[4]] = (s[1] - float(made.off[2])) * made.scale - made.zshift
    return top["L"], top["R"]


def seam_parts(c, made, vparts):
    """The mesh's points by the seams: the points marked as an arm's on the full surface (carve.seam_limbs) are that arm's or its hand's
    (a built hand's own, else those below the wrist the outlines give); no other point below a seam's top is. Returns (parts, the sides)."""
    from mg import parts as PT
    ids = _limb_ids()
    out = np.asarray(vparts, dtype=np.int8).copy()
    z = made.to_voxels(made.paint_pos())[:, 2]
    sides = []
    for seam in c.seams or []:
        low, hi, side = seam[0], seam[1], seam[4]
        A, H = ids[side]
        s = "LR".index(side)
        arm, hand = made.limb == C.ARM[s], made.limb == C.HAND[s]
        if not hand.any():
            was = arm & (out == H)
            hand = arm & (z < (float(np.percentile(z[was], 90)) if was.sum() >= 5 else low + SEAM_HAND * c.voxels))
        out[~arm & ~hand & (z < hi) & np.isin(out, (A, H))] = PT.INDEX["torso"]
        out[arm] = A
        out[hand] = H
        sides.append(side)
    return out, sides


SPLINTER = 14.0        # trim_arms: splinters are looked for this near (voxels) to an arm's line
TRIM_SLACK = 1.15      # trim_arms: an arm's cross-section is its outlines' ellipse, this much larger
TRIM_HAND = 1.2         # ... a wrist or a cuff never deeper than this many times the hand below it
WIDE_MOST = 1.5         # ... its width at a height counted up to this many times its usual one (a pouch or a flap beside it)
TRIM_FAR = 1.25         # ... and this far past it in depth nothing is an arm, whatever the side view's outline (the body's) would lose
TRIM_DEEP = 1.3        # ... and an arm is never deeper than this many times its own width (the side view sees the body behind it)


def trim_arms(c, sk, bound, made, views, labels, log=print):
    """The arms and hands as deep as the side view shows them. A carving is as deep at an arm as the whole body is there (the side
    view's outline is the body's), less what the three quarter views take off: a ghost in front of and behind the hand, which
    the side view then paints with the trousers. Where the front (or the back) shows the arm free of the body, every voxel of
    it outside the ellipse of its outlines (across from the front, in depth from the side view; an arm the side view does not
    see takes the other's) goes, unless a picture's outline would lose it. An arm that was cut off the body along its line is free over
    the line's whole length, and where the side view's outline is deeper than an arm of that width can be, the band found for the arm
    (arm_depths) says where in it the arm lies. Returns (occupancy, voxels taken away)."""
    from mg import parts as PT
    from mg import shape as SH
    fi, si = _view_near(views, (0.0, 180.0)), _view_near(views, (90.0, 270.0))
    if fi is None or si is None:
        return c.occupancy, 0
    P = C.centres(c)
    ins = c.occupancy > 0
    nz = ins.shape[2]
    fv, sv, fl, sl = views[fi], views[si], labels[fi], labels[si]
    fs, ss = C._Sampler(fv, c.voxels), C._Sampler(sv, c.voxels)
    body_ids = [PT.INDEX[p] for p in PT.PARTS if p != "none" and not p.startswith(("arm", "hand"))]
    sf = 1.0 if round(fv.angle) % 360 == 0 else -1.0             # the front's picture x is X, the back's -X
    sd = 1.0 if round(sv.angle) % 360 == 90 else -1.0            # the left view's picture x is Y, the right's -Y
    rows_f = fs.rows(np.arange(nz) + 0.5).astype(np.int64)
    rows_s = ss.rows(np.arange(nz) + 0.5).astype(np.int64)

    def span(lab, v, s_, shift, r, ids, sg):
        if not (0 <= r < lab.shape[0]):
            return None
        x = np.nonzero(np.isin(lab[r], ids))[0]
        if len(x) < 2:
            return None
        a = sg * (np.array([x.min(), x.max() + 1]) - v.mid - shift) / s_.k
        return float(a.min()), float(a.max())
    across, depth = {}, {}
    for side in ("L", "R"):
        ids = [PT.INDEX["arm %s" % side], PT.INDEX["hand %s" % side]]
        a, d = {}, {}
        for k in range(nz):
            r = rows_f[k]
            got = span(fl, fv, fs, c.shifts[fi], r, ids, sf)
            if got is None:
                continue
            x = np.nonzero(np.isin(fl[r], ids))[0]
            b = np.nonzero(np.isin(fl[r], body_ids))[0]
            # free: backdrop between the arm and the body in this row
            lo, hi = (x.max() + 1, b.min()) if len(b) and b.mean() > x.mean() else ((b.max() + 1, x.min()) if len(b) else (0, 0))
            free = not len(b) or (hi > lo and (fl[r, lo:hi] == 0).any())
            a[k] = got + (free,)
            e = span(sl, sv, ss, c.shifts[si], rows_s[k], ids, sd)
            if e is not None:
                d[k] = e
        across[side], depth[side] = a, d
    cand, far = np.zeros_like(ins), np.zeros_like(ins)
    soft = np.full(ins.shape, 0.5)          # how far inside the arm's own outline a voxel is (voxels, to half a one either way)
    info = []
    for side, other in (("L", "R"), ("R", "L")):
        a = across[side]
        d = depth[side] if len(depth[side]) >= 0.5 * max(1, len(a)) else depth[other]
        seam = [s for s in c.seams or [] if s[4] == side]
        if d is depth[other] and seam and c.depths and side in c.depths:
            d = {k: (y0, y1) for k, y0, y1 in zip(range(seam[0][0], seam[0][1]), *c.depths[side])}
        free = [k for k, t in a.items() if t[2]]
        if not d or not (free or seam):
            continue
        top = max(free + ([seam[0][1] - 1] if seam else []))
        band = {k: 0.5 * (y0 + y1) for k, y0, y1 in zip(range(seam[0][0], seam[0][1]), *c.depths[side])} if seam and c.depths and side in c.depths else {}
        ks = [k for k in sorted(a) if k <= top]
        dk = np.array(sorted(d))
        done = capped = 0
        wide = float(np.median([a[k][1] - a[k][0] for k in ks]))
        hand_row = lambda k: bool(seam) and k < seam[0][0] + SEAM_HAND * nz      # noqa: E731  (a hand is thin from the front and wide from the side)
        # the outlines per height, the median of a few heights either side and then evened (an outline's step is not the arm's)
        span = []
        for k in ks:
            near = dk[np.argsort(np.abs(dk - k))[:2 * ARM_SMOOTH + 1]]
            span.append(np.concatenate([np.median([d[q] for q in near], axis=0), a[k][:2]]))
        hands = [q[1] - q[0] for k, q in zip(ks, span) if bool(seam) and k < seam[0][0] + 0.5 * SEAM_HAND * nz]
        g = np.exp(-0.5 * (np.arange(-4, 5) / 1.8) ** 2)
        span = np.stack([np.convolve(np.pad(q, 4, mode="edge"), g / g.sum(), mode="valid") for q in np.array(span).T], axis=1)
        for k, (y0, y1, _, _) in zip(ks, span):
            x0, x1, _ = a[k]
            X, Y = P[:, :, k, 0], P[:, :, k, 1]
            mine = ins[:, :, k] & (X >= x0 - 0.5) & (X <= x1 + 0.5)
            if seam and seam[0][0] <= k < seam[0][1]:
                # cut off the body: all that lies on the arm's side of the line is the arm, also where the outline shows it narrower
                own = ins[:, :, k] & (seam[0][5] * (X - C.seam_x(seam[0], Y, np.full(Y.shape, k + 0.5))) > 0)
                if own.any():
                    mine, x0, x1 = own, float(X[own].min()) - 0.5, float(X[own].max()) + 0.5
            most = TRIM_DEEP * max(min(x1 - x0, WIDE_MOST * wide), 3.0)
            if hand_row(k):
                most = max(most, TRIM_HAND * float(np.median(hands)) if hands else np.inf)
            if y1 - y0 > most and band:
                m = float(np.clip(band[min(band, key=lambda q: abs(q - k))], y0 + 0.5 * most, y1 - 0.5 * most))
                y0, y1 = m - 0.5 * most, m + 0.5 * most
                capped += 1
            rx, ry = TRIM_SLACK * max(0.5 * (x1 - x0), 1.5), TRIM_SLACK * max(0.5 * (y1 - y0), 1.5)
            e = np.sqrt(((X - 0.5 * (x0 + x1)) / rx) ** 2 + ((Y - 0.5 * (y0 + y1)) / ry) ** 2)
            cand[:, :, k] |= mine & (e > 1.0)
            far[:, :, k] |= mine & (np.abs(Y - 0.5 * (y0 + y1)) > TRIM_FAR * ry)
            soft[:, :, k] = np.where(mine, np.clip((1.0 - e) * ry, -0.5, 0.5), soft[:, :, k])
            done += 1
        info.append("%s arm: %d heights%s" % ({"L": "left", "R": "right"}[side], done, ", %d of them held to the arm's own width" % capped if capped else ""))
    if not cand.any():
        return c.occupancy, 0
    bins = SH._ray_bins(c, views)
    if c.seams:
        # for arms cut off the body only the front, back and side pictures may keep a voxel: drawn three quarter pictures hold the arm a
        # little elsewhere, and what they alone ask for is a ghost behind the sleeve
        bins = [b for b, v in zip(bins, views) if round(v.angle) % 90 == 0]
    rem = SH._removable(ins, cand, bins)
    if c.seams:
        # where the body does not quite fill its own side outline, a free arm would keep a plate as deep as the body to fill it
        across_only = [b for b, v in zip(SH._ray_bins(c, views), views) if round(v.angle) % 180 == 0]
        rem |= SH._removable(ins & ~rem, cand & far & ~rem, across_only)
    F = np.where(rem, np.minimum(c.occupancy, np.minimum(soft, -0.02)), np.where(ins & (soft > 0), np.minimum(c.occupancy, soft), c.occupancy)).astype(np.float32)
    if c.seams:
        # splinters a voxel or two thick beside the arms, left over where the cut and the trim went past each other
        left = F > 0
        core = left.copy()
        for ax in (0, 1, 2):
            core &= np.roll(left, 1, axis=ax) & np.roll(left, -1, axis=ax)
        for _ in range(2):
            g = core.copy()
            for ax in (0, 1, 2):
                g |= np.roll(core, 1, axis=ax) | np.roll(core, -1, axis=ax)
            core = g & left
        beside = np.zeros_like(left)
        for seam in c.seams:
            low, hi = max(0, seam[0] - 8), seam[1]
            Q = P[:, :, low:hi]
            beside[:, :, low:hi] |= np.abs(Q[..., 0] - C.seam_x(seam, Q[..., 1], Q[..., 2])) < SPLINTER
        rem = SH._removable(left, left & ~core & beside, bins)
        F = np.where(rem, np.minimum(F, -0.25), F)
    # crumbs the trim cut loose go too
    left = F > 0
    ii, jj, kk = np.nonzero(left)
    s0 = int(np.argmin((ii - c.R + 0.5) ** 2 + (jj - c.R + 0.5) ** 2 + ((kk + 0.5 - 0.55 * nz) * 0.5) ** 2))
    body = C._flood(left, (ii[s0], jj[s0], kk[s0]))
    F = np.where(left & ~body, np.minimum(F, -0.25), F)
    log("  arms trimmed: %s; %d voxels taken away" % ("; ".join(info), int((ins & ~(F > 0)).sum())))
    return F, int((ins & ~(F > 0)).sum())


def leg_parts(c, made, vparts):
    """The legs that stand in a long coat as pieces of their own (depth.legs): all of such a piece is that leg, or its foot where the
    outlines show one; what the outlines called a leg on the coat is the coat's."""
    from mg import parts as PT
    from mg import rig as RG
    out = np.asarray(vparts, dtype=np.int8).copy()
    wid, first, e = RG.welded(made.pos, made.faces)
    lab = np.arange(len(first))
    while True:
        m = lab.copy()
        np.minimum.at(m, e[:, 0], lab[e[:, 1]])
        if (m == lab).all():
            break
        lab = m
    lab = lab[wid]
    V = made.to_voxels(made.paint_pos())
    feet = [PT.INDEX["foot L"], PT.INDEX["foot R"]]
    mine = np.zeros(len(out), dtype=bool)
    mids = [float(v[:, 0].mean()) for v, _ in c.legs]
    highest = max(float(v[:, 2].max()) for v, _ in c.legs) + 3.0
    for k in np.unique(lab):
        q = lab == k
        if V[q, 2].max() > highest or V[q, 2].min() > 0.1 * c.voxels:
            continue
        side = "LR"[int(np.argmin([abs(float(V[q, 0].mean()) - x) for x in mids]))]
        foot = q & np.isin(out, feet)
        out[q] = PT.INDEX["leg %s" % side]
        out[foot] = PT.INDEX["foot %s" % side]
        mine |= q
    out[~mine & np.isin(out, feet + [PT.INDEX["leg L"], PT.INDEX["leg R"]])] = PT.INDEX["skirt"]
    return out


def piece_parts(bound, faces, vparts=None, done=()):
    """The arms' points by the mesh's own pieces: below the shoulders, the piece of the surface that holds a hand and does not
    reach the torso's bones is that arm (and its hand, near the hand's bone); every other point keeps vparts' part (or 0).
    Where an arm is still joined to the body below the shoulders, nothing changes for that arm. done: the sides that have a seam, whose
    points are known (seam_parts). Returns (parts, arms parted)."""
    import numpy as np
    from mg import parts as PT
    from mg import rig as RG
    sk = bound.skel
    P = bound.pos
    wid, first, e = RG.welded(P, faces)
    U = P[first]
    n = len(U)
    out = np.zeros(len(P), dtype=np.int8) if vparts is None else np.asarray(vparts, dtype=np.int8).copy()
    seg = {(sk.role[b], sk.side[b]): (a, e_) for b, a, e_ in sk.segments}
    torso = [(a, e_) for b, a, e_ in sk.segments if sk.role[b] in ("spine", "pelvis")]
    parted = []
    for side in ("L", "R"):
        if side in done or ("upperarm", side) not in seg or ("hand", side) not in seg:
            continue
        sh, el = seg[("upperarm", side)]
        top = float(sh[2] - ARM_FROM * (sh[2] - el[2]))      # where a web would start counting (webs())
        below = U[:, 2] < top
        # pieces of the surface below the shoulders (edges with both ends below)
        ok = below[e[:, 0]] & below[e[:, 1]]
        lab = np.where(below, np.arange(n), -1)
        ee = e[ok]
        while True:
            m = lab.copy()
            np.minimum.at(m, ee[:, 0], lab[ee[:, 1]])
            if (m == lab).all():
                break
            lab = m
        ha, he = seg[("hand", side)]
        r_arm = sk.radius["arm"]
        dh, _ = SK.seg_dist(U, ha, he)
        # the arm's piece: of the pieces below the shoulders other than the body's (the largest), the one holding most of the
        # points the outlines call this arm or hand (else the one nearest the hand's bone)
        sizes = np.bincount(lab[below])
        body_piece = int(np.argmax(sizes))
        ids = (PT.INDEX["arm %s" % side], PT.INDEX["hand %s" % side])
        vp_w = out[first] if vparts is not None else np.zeros(n, dtype=np.int8)
        cand = below & (lab != body_piece)
        votes = np.bincount(lab[cand & np.isin(vp_w, ids)], minlength=len(sizes)) if cand.any() else np.zeros(1)
        if votes.max() > 0:
            piece = int(np.argmax(votes))
        else:
            hand_pts = cand & (dh < 2.0 * r_arm)
            if not hand_pts.any():
                continue
            piece = int(np.bincount(lab[hand_pts]).argmax())
        mine = lab == piece
        # still joined to the body: the piece holds much of what is below the shoulders, or reaches into the torso's middle
        dt = np.min([SK.seg_dist(U[mine], a, e_)[0] for a, e_ in torso], axis=0) if torso else np.full(int(mine.sum()), np.inf)
        PIECE_LAST[side] = (float(mine.sum()) / max(1, int(below.sum())), float(dt.min() / sk.radius["torso"]) if len(dt) else 9.0)
        if mine.sum() > PIECE_MOST * below.sum() or (dt < PIECE_TORSO * sk.radius["torso"]).any():
            continue
        armpart = np.where(dh[mine] < 1.5 * r_arm, PT.INDEX["hand %s" % side], PT.INDEX["arm %s" % side])
        pts = np.zeros(n, dtype=np.int8)
        pts[np.nonzero(mine)[0]] = armpart
        on = pts[wid] > 0
        out[on] = pts[wid][on]
        # points of other pieces the views called this arm: back to the body
        stray = ~on & np.isin(out, [PT.INDEX["arm %s" % side], PT.INDEX["hand %s" % side]]) & (P[:, 2] < top)
        out[stray] = PT.INDEX["torso"]
        parted.append(side)
    return out, parted


def _dil3(m):
    g = m.copy()
    g[1:] |= m[:-1]
    g[:-1] |= m[1:]
    g[:, 1:] |= m[:, :-1]
    g[:, :-1] |= m[:, 1:]
    g[:, :, 1:] |= m[:, :, :-1]
    g[:, :, :-1] |= m[:, :, 1:]
    return g


def coat_slit(c, sk, bound, made, back: bool = True, front: bool = False, log=print):
    """A long garment's slit (the vent of a coat): a cut SLIT wide on the middle between the hips, up the back (and up the
    front when front), from the hem to just under the pelvis band (rig.COAT_BAND), so the halves on the two thighs part when
    the legs swing instead of stretching across. Returns (occupancy, voxels cut); nothing when there is no long garment."""
    segs, vpu = _vox_segments(sk, bound, made)
    thighs = {sk.side[b]: a for b, a, e in segs if sk.role[b] == "thigh"}
    if "L" not in thighs or "R" not in thighs:
        return c.occupancy, 0
    P = C.centres(c)
    F = c.occupancy.copy()
    ins = F > 0
    a, b = thighs["L"], thighs["R"]
    d = (a - b)[:2]
    w = float(np.linalg.norm(d))
    d = d / max(w, 1e-9)
    mid = (a + b) / 2.0
    across = ((P[..., 0] - mid[0]) * d[0] + (P[..., 1] - mid[1]) * d[1]) / max(w, 1e-9)
    depth = (P[..., 0] - mid[0]) * -d[1] + (P[..., 1] - mid[1]) * d[0]     # + toward the back (the carving faces -Y)
    hips = float(mid[2])
    H = float(F.shape[2])
    inner = ins & (np.abs(across) < RG.COAT_GAP)
    rows = inner.any(axis=(0, 1))
    k = int(hips)
    while k > 0 and rows[k - 1]:
        k -= 1
    hem = float(k)
    if hips - hem < RG.COAT_MIN * H:
        log("  coat slit: no long garment (cloth between the legs reaches %.0f%% of the height below the hips)" % (100 * (hips - hem) / H))
        return F, 0
    top = hips - RG.COAT_BAND * H
    half = SLIT / 2.0 / max(w, 1e-9)
    band = ins & (np.abs(across) <= half) & (P[..., 2] >= hem) & (P[..., 2] <= top)
    side = np.zeros_like(band)
    if back:
        side |= depth > 0
    if front:
        side |= depth < 0
    cut = band & side
    F[cut] = np.minimum(F[cut], -0.25)
    log("  coat slit: a long garment from %.0f%% to %.0f%% of the height; cut %s, %d voxels"
        % (100 * hem / H, 100 * top / H, " and ".join(x for x, y in (("up the back", back), ("up the front", front)) if y),
           int(cut.sum())))
    return F, int(cut.sum())


# ---- on the mesh -------------------------------------------------------------------------------------------------------------
def webs(bound, sk) -> int:
    """Triangles that join an arm bone to a torso or leg bone farther down the arm than ARM_FROM of the upper arm."""
    return int(web_faces(bound, sk).sum())


def web_faces(bound, sk) -> np.ndarray:
    """... which of the faces they are (a mask)."""
    wid, first, _ = RG.welded(bound.pos, bound.faces)
    wf = wid[bound.faces]
    B = bound.bone[first]
    P = bound.pos[first]
    kinds = np.array([sk.kind[b] for b in range(len(sk.kind))])
    tk = kinds[B[wf]]
    arm = (tk == "arm").any(axis=1)
    body = np.isin(tk, ["torso", "leg"]).any(axis=1)
    cand = arm & body
    if not cand.any():
        return cand
    cen = P[wf[cand]].mean(axis=1)
    far = np.zeros(len(cen), dtype=bool)
    for side in ("L", "R"):
        b = sk.bone("upperarm", side)
        if b is None:
            continue
        seg = [s for s in sk.segments if s[0] == b][0]
        d, t = SK.seg_dist(cen, seg[1], seg[2])
        f = sk.bone("forearm", side)
        fd = np.inf
        if f is not None:
            fs = [s for s in sk.segments if s[0] == f][0]
            fd, _ = SK.seg_dist(cen, fs[1], fs[2])
        far |= ((t > ARM_FROM) & (d < 3 * sk.radius["arm"])) | (fd < 3 * sk.radius["arm"])
    out = np.zeros(len(wf), dtype=bool)
    out[np.nonzero(cand)[0][far]] = True
    return out


def _rings(P, B, sk):
    out = []
    H = sk.height
    for name, side, J, u, bones in sk.joints():
        limb = "arm" if name in ("shoulder", "elbow", "wrist") else "leg"
        R = 2.5 * sk.radius[limb] + 0.02 * H
        v = P - J
        along = v @ u
        perp = v - along[:, None] * u
        sel = (np.abs(along) < 0.025 * H) & (np.linalg.norm(perp, axis=1) < R) & np.isin(B, bones)
        if sel.sum() < 6:
            out.append((name, side, J, u, bones, None))
            continue
        cen = perp[sel].mean(axis=0)
        out.append((name, side, J, u, bones, cen))
    return out


def joint_report(bound, sk) -> list:
    """[(joint, side, distance from the joint to the middle of the mesh's limb there, in units, or None when the limb has too
    few points there)]."""
    wid, first, _ = RG.welded(bound.pos, bound.faces)
    rows = _rings(bound.pos[first], bound.bone[first], sk)
    return [(n, s, None if c is None else float(np.linalg.norm(c))) for n, s, J, u, b, c in rows]


def joint_mean(rep) -> float:
    d = [x for _, _, x in rep if x is not None]
    return float(np.mean(d)) if d else 0.0


def fit_joints(bound, sk, rounds: int = 2):
    """The mesh's points (model space) moved so each limb's middle sits on its joints. Returns the new positions (per vertex)."""
    wid, first, _ = RG.welded(bound.pos, bound.faces)
    P = bound.pos[first].copy()
    B = bound.bone[first]
    sigma = 0.07 * sk.height
    for _ in range(rounds):
        disp = np.zeros_like(P)
        wsum = np.zeros(len(P))
        for name, side, J, u, bones, cen in _rings(P, B, sk):
            if cen is None:
                continue
            g = np.exp(-(np.linalg.norm(P - J, axis=1) / sigma) ** 2) * np.isin(B, bones)
            disp += g[:, None] * (-cen)[None, :]
            wsum += g
        P += disp / np.maximum(wsum, 1.0)[:, None]
    return P[wid]


def _arm_centres(c, segs, sk, mid, r, sides=("L", "R")):
    """Where the made arms' middles are against the skeleton's arm bones, across: [(side, bone's distance from the middle, the
    arm's middle's, r)] in voxels, sampled along each forearm and the lower upper arm. At a height the arm's outer edge is the
    farthest the body reaches that way near the bone; its middle is that edge less r, the arm's radius (the skeleton's own
    sleeve's: a depth read off the body takes in the coat behind the arm as well)."""
    F = c.occupancy
    P = C.centres(c)
    ins = F > 0
    nz = F.shape[2]
    out = []
    for side in sides:
        for role, ts in (("upperarm", np.linspace(0.5, 0.9, 4)), ("forearm", np.linspace(0.15, 0.85, 6))):
            b = sk.bone(role, side)
            seg = [x for x in segs if x[0] == b][:1] if b is not None else []
            if not seg:
                continue
            _, a, e = seg[0]
            for t in ts:
                q = a + t * (e - a)
                k = int(np.floor(q[2]))
                if not 0 <= k < nz:
                    continue
                sg = 1.0 if q[0] >= mid else -1.0
                sl = ins[:, :, k]
                X, Y = P[:, :, k, 0], P[:, :, k, 1]
                lat = (X - mid) * sg
                near = sl & (lat > 0) & (np.abs(Y - q[1]) < 0.12 * nz)
                if not near.any():
                    continue
                xo = float(lat[near].max())
                out.append((side, float((q[0] - mid) * sg), xo - r, r))
    return out


def fit_width(c, sk, bound, made, log=print):
    """The body scaled across (x, about its middle) so the made arms' middles fall on the skeleton's arm bones: the median of
    bone / arm over the samples, within 0.75 to 1.1. Returns (occupancy, votes, unwarp (voxels -> the pictures' voxels), scale)
    or None when it is already within 2%."""
    segs, vpu = _vox_segments(sk, bound, made)
    mid = body_mid(c, segs, sk)
    rows = [(bb, aa) for _, bb, aa, _ in _arm_centres(c, segs, sk, mid, sk.radius["arm"] / vpu) if aa > 1.0 and bb > 0.5]
    if len(rows) < 4:
        log("  fit width: the arms were not found beside the bones")
        return None
    k = float(np.clip(np.median([bb / aa for bb, aa in rows]), 0.75, 1.1))
    log("  fit width: the arms' middles sit %.2f times as far out as the bones (%d samples): the body is scaled across by %.3f"
        % (1.0 / k, len(rows), k))
    if abs(k - 1.0) < 0.02:
        return None
    nx = c.occupancy.shape[0]
    x = np.arange(nx) - c.R + 0.5
    src = mid + (x - mid) / k + c.R - 0.5           # the index each new column reads
    i0 = np.floor(src).astype(np.int64)
    t = (src - i0)[:, None, None]
    ok0 = (i0 >= 0) & (i0 < nx)
    ok1 = (i0 + 1 >= 0) & (i0 + 1 < nx)
    F = c.occupancy
    a = np.where(ok0[:, None, None], F[np.clip(i0, 0, nx - 1)], -0.5)
    b = np.where(ok1[:, None, None], F[np.clip(i0 + 1, 0, nx - 1)], -0.5)
    Fn = a * (1 - t) + b * t
    vn = c.votes[np.clip(np.round(src).astype(np.int64), 0, nx - 1)]
    old = getattr(c, "unwarp", None)

    def unwarp(V, mid=mid, k=k, old=old):
        V = np.asarray(V, dtype=np.float64).copy()
        V[:, 0] = mid + (V[:, 0] - mid) / k
        return old(V) if old is not None else V

    def forward(V, mid=mid, k=k, old=old):
        V = np.asarray(V, dtype=np.float64).copy() if old is None else old.forward(V)
        V[:, 0] = mid + (V[:, 0] - mid) * k
        return V
    unwarp.forward = forward
    return Fn.astype(np.float32), vn, unwarp, k


def coverage(bound, sk) -> int:
    """How many of the limbs' bones (upper arm, forearm, hand, thigh, calf, foot, each side) carry five points or more."""
    wid, first, _ = RG.welded(bound.pos, bound.faces)
    B = bound.bone[first]
    n = 0
    for side in ("L", "R"):
        for role in ("upperarm", "forearm", "hand", "thigh", "calf", "foot"):
            b = sk.bone(role, side)
            if b is not None and int((B == b).sum()) >= 5:
                n += 1
    return n

"""The Blender body's own self-repair (--shape blender). The carving's self-repair (repair.py) works on voxels; this one works on
the bound mesh as it came back from Blender.

GoldSrc hangs every point on one bone, so the seams between bones are where a body stretches: the hips between the pelvis and
the thighs, the shoulders between the clavicles, the spine and the upper arms. Each try is kept only when the deformation
(mg/deform.py, over the key frames of the skeleton's own animations) falls by MIN_GAIN or more, the joints and the webs get no
worse, and every limb bone keeps points.

    bones chosen by how they deform   each point on a seam between bones takes, of its own and its neighbours' bones, the one
                                      whose triangles around it stretch, shrink and turn over the least in the key frames;
                                      passes until nothing changes (at most PASSES)
    bones smoothed and in one piece   rig.smooth_bones: a lone point takes its neighbours' bone; each bone's points in one piece
    each part painted from its own    every part (head, torso, each arm, hand, leg and foot) painted only from its own pixels
    pixels                            of each picture: the pictures are split into parts where the parts stand in them, so a
                                      hand never takes the trousers' colour behind it (judged by the look)
    views placed again                the texture's tries, as the carving's: each picture placed again on the made mesh, and
    the most square-on view wins      the most square-on picture taking more of each texel (judged by the look)

run(made, bound, mdl, views, log) -> {"before", "after", "tried", "seconds"} with "before"/"after" as (made, bound, scores).
ASCII only.
"""
from __future__ import annotations

import time

import numpy as np

from mg import deform as DF
from mg import mesh as M

MIN_GAIN = 0.01
JOINTS_MORE = 0.25  # units the joints may move off when a try moves the seams between bones (the joints are measured there)
PASSES = 8
WEB = 5.0         # a triangle joining an arm bone to the body down the arm (a web, body.webs) costs as much as this much
                  # deformation on an average triangle: the bones are chosen around webs, never into them


def _web_zone(sk, P, wf):
    """Per triangle: (down the arm, as body.webs counts it), and per bone: arm (1), torso or leg (2), other (0)."""
    from mg import body as BD
    from mg import skel as SK
    cen = P[wf].mean(axis=1)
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
        far |= ((t > BD.ARM_FROM) & (d < 3 * sk.radius["arm"])) | (fd < 3 * sk.radius["arm"])
    kind = np.array([1 if k == "arm" else 2 if k in ("torso", "leg") else 0 for k in sk.kind], dtype=np.int64)
    return far, kind


def _posed_all(meas, P0, bones):
    """Every welded point posed on every candidate bone in every key frame: (frames, len(bones), points, 3)."""
    M0 = meas.M0
    out = np.empty((len(meas.poses), len(bones), len(P0), 3))
    for j, b in enumerate(bones):
        R0, t0 = M0[b][:3, :3], M0[b][:3, 3]
        local = (P0 - t0) @ R0                                    # R0^T (p - t0), row-wise
        for f, (_, Mf) in enumerate(meas.poses):
            out[f, j] = local @ Mf[b][:3, :3].T + Mf[b][:3, 3]
    return out


def rebone(meas, pos_bound, bone, used, log=print, sk=None, lock=("hand", "finger"), keep=(), only=None):
    """Each seam point's bone chosen among its own and its neighbours' by the least deformation of its triangles. Returns the
    new bone per vertex and how many welded points changed. lock: the roles whose bones keep their points as they are (no point
    goes onto one or leaves one); keep: roles whose points stay where they are but may be joined by others' points (the head: its
    points do not move, a neck point may take it); only: a mask over the welded points, the only ones that may move."""
    P0 = pos_bound[meas.first]
    B = bone[meas.first].copy()
    both = np.concatenate([meas.edges, meas.edges[:, ::-1]])
    if sk is not None:
        from mg import rig as RG
        B = RG.own_leg(sk, P0, B, both)
    wf = meas.wf
    bones = sorted(set(int(b) for b in np.unique(B)) | set(int(b) for b in used))
    col = np.full(max(bones) + 1, -1, dtype=np.int64)
    col[bones] = np.arange(len(bones))
    X = _posed_all(meas, P0, bones)                               # (F, nb, n, 3)
    n = len(P0)
    # incident triangles and neighbours per point
    inc = [[] for _ in range(n)]
    for t, (a, b, c) in enumerate(wf):
        inc[a].append(t)
        inc[b].append(t)
        inc[c].append(t)
    inc = [np.asarray(x, dtype=np.int64) for x in inc]
    e = meas.edges
    nb = [[] for _ in range(n)]
    for a, b in e:
        nb[a].append(b)
        nb[b].append(a)
    nb = [np.asarray(x, dtype=np.int64) for x in nb]
    T0 = P0[wf]
    l0 = np.linalg.norm(T0[:, [1, 2, 0]] - T0, axis=2)           # (t, 3) edge lengths
    n0 = np.cross(T0[:, 1] - T0[:, 0], T0[:, 2] - T0[:, 0])
    a0 = 0.5 * np.linalg.norm(n0, axis=1)
    W = a0 / max(a0.sum(), 1e-12)
    M0, poses = meas.M0, meas.poses
    far, kind = _web_zone(sk, P0, wf) if sk is not None else (np.zeros(len(wf), dtype=bool), None)
    web_cost = WEB / max(len(wf), 1)

    def cost(ts, Bc):
        """Area-weighted deformation of triangles ts with bones Bc (per welded point), over every key frame."""
        tri = wf[ts]
        cb = col[Bc[tri]]                                         # (k, 3) candidate columns
        Pk = X[:, cb, tri]                                        # (F, k, 3, 3)
        l1 = np.linalg.norm(Pk[:, :, [1, 2, 0]] - Pk, axis=3)
        st = np.minimum(np.abs(l1 / np.maximum(l0[ts], 1e-9) - 1.0), 2.0).max(axis=2)
        n1 = np.cross(Pk[:, :, 1] - Pk[:, :, 0], Pk[:, :, 2] - Pk[:, :, 0])
        a1 = 0.5 * np.linalg.norm(n1, axis=2)
        ar = np.minimum(np.abs(a1 / np.maximum(a0[ts], 1e-12) - 1.0), 2.0)
        bt = Bc[tri]
        maj = np.where(bt[:, 1] == bt[:, 2], bt[:, 1], bt[:, 0])
        fl = np.zeros_like(st)
        for f, (_, Mf) in enumerate(poses):
            Rm = Mf[maj][:, :3, :3] @ np.transpose(M0[maj][:, :3, :3], (0, 2, 1))
            expect = np.einsum("tab,tb->ta", Rm, n0[ts])
            fl[f] = (np.einsum("tc,tc->t", n1[f], expect) < 0)
        c = float(((st + ar + 3.0 * fl).mean(axis=0) * W[ts]).sum())
        if kind is not None:
            k = kind[bt]
            web = far[ts] & (k == 1).any(axis=1) & (k == 2).any(axis=1)
            c += web_cost * float(web.sum())
        return c

    # the hands (and what else lock names) stay one piece on their bones: no point goes onto one or leaves one
    hand_b = set(int(b) for b in range(len(sk.role)) if sk.role[b] in lock) if sk is not None else set()
    keep_b = set(int(b) for b in range(len(sk.role)) if sk.role[b] in keep) if sk is not None else set()
    for p in range(PASSES):
        seam = np.array([len(nb[i]) and (B[nb[i]] != B[i]).any() for i in range(n)], dtype=bool)
        moved = 0
        for i in np.nonzero(seam)[0]:
            ts = inc[i]
            if not len(ts):
                continue
            if int(B[i]) in hand_b or int(B[i]) in keep_b or (only is not None and not only[i]):
                continue
            cands = [int(c) for c in np.unique(np.concatenate([[B[i]], B[nb[i]]])) if int(c) not in hand_b]
            if len(cands) < 2:
                continue
            best, best_c = None, B[i]
            own = B[i]
            for c in cands:
                B[i] = c
                v = cost(ts, B)
                if best is None or v < best - 1e-12 or (abs(v - best) <= 1e-12 and c == own):
                    best, best_c = v, c
            B[i] = best_c
            if best_c != own:
                moved += 1
        if not moved:
            break
    if sk is not None:
        B = RG.own_leg(sk, P0, B, both)
    return B[meas.wid], int((B != bone[meas.first]).sum())


OWN_ORDER = ("hand L", "hand R", "arm L", "arm R", "head", "foot L", "foot R", "leg L", "leg R", "skirt", "torso")


def own_parts(made, bound, views):
    """(the part of every point, by its bone; per view, the figure's pixels by part, where the parts stand in that picture),
    in parts.py's parts, for paint's own=: each part painted from its own pixels."""
    from core import fit as F
    from mg import parts as PT
    sk = bound.skel
    by_bone = np.zeros(len(sk.role), dtype=np.int64)
    for b, (role, side) in enumerate(zip(sk.role, sk.side)):
        p = PT.ROLE_PART.get(role, "torso")
        if p in ("arm", "hand", "leg", "foot"):
            p = "%s %s" % (p, side or "L")
        by_bone[b] = PT.INDEX[p]
    vp = by_bone[np.asarray(bound.bone)]
    P = made.paint_pos()
    tb = vp[made.faces]
    tp = np.where(tb[:, 1] == tb[:, 2], tb[:, 1], tb[:, 0])
    labels = []
    torso = PT.INDEX["torso"]
    for v, ft in zip(views, made.fits):
        h, w = v.alpha.shape
        fig = v.alpha > 0.5
        lab = np.full((h, w), -1, dtype=np.int64)
        for nm in reversed(OWN_ORDER):
            k = PT.INDEX[nm]
            if (tp == k).any():
                sil = np.asarray(F.silhouette(P[made.faces[tp == k]], ft, w, h, with_warp=False)) > 0.5
                lab[sil] = k
        lab[~fig] = -1
        for _ in range(64):
            todo = fig & (lab < 0)
            if not todo.any():
                break
            for dy, dx in ((0, 1), (0, -1), (1, 0), (-1, 0)):
                src = np.roll(np.roll(lab, dy, axis=0), dx, axis=1)
                take = todo & (src >= 0) & (lab < 0)
                lab[take] = src[take]
        lab[fig & (lab < 0)] = torso
        lab[~fig] = PT.INDEX["none"]
        labels.append(lab)
    return vp, labels


def _scores(mdl, made, bound):
    from mg import blbody as BB
    return BB.scores(mdl, made, bound)


def _ok(new, old, allow_look=None):
    from mg import body as BD
    d1, d0 = new["deform"]["score"], old["deform"]["score"]
    ok = d1 < d0 * (1.0 - MIN_GAIN)
    ok &= new["webs"] <= old["webs"] and new["coverage"] >= old["coverage"]
    j1, j0 = BD.joint_mean(new["joints"]), BD.joint_mean(old["joints"])
    ok &= j1 <= j0 + JOINTS_MORE
    why = "deformation %.4g against %.4g, webs %d against %d, joints %.2f against %.2f units off" % (d1, d0, new["webs"],
                                                                                                  old["webs"], j1, j0)
    return bool(ok), why


def run(made, bound, mdl, views, log=print) -> dict:
    import copy
    from mg import rig as RG
    t0 = time.time()
    sc = _scores(mdl, made, bound)
    before = (made, copy.copy(bound), sc)
    tried = []
    log("self-repair (Blender body): before: " + DF.summary(sc["deform"]))

    def judge(name, b2, note=""):
        nonlocal bound, sc
        s2 = _scores(mdl, made, b2)
        ok, why = _ok(s2, sc)
        tried.append((name, ok, why + ("; " + note if note else "")))
        log("self-repair: %s -- %s (%s%s)" % (name, "kept" if ok else "not kept", why, "; " + note if note else ""))
        if ok:
            bound, sc = b2, s2

    meas = DF.Measure(mdl, bound.seq, made.faces, bound.pos)
    used = list(bound.skel.used)
    nbone, n = rebone(meas, bound.pos, bound.bone, used, log, bound.skel)
    b2 = copy.copy(bound)
    b2.bone = nbone
    judge("bones chosen by how they deform", b2, "%d points took another bone" % n)

    e = np.concatenate([meas.edges, meas.edges[:, ::-1]])         # welded points' edges, both ways
    b2 = copy.copy(bound)
    b2.bone = RG.smooth_bones(bound.bone[meas.first], e)[meas.wid]
    judge("bones smoothed and in one piece", b2)

    # the texture's tries, judged by the look
    lk0 = M.look(made)
    if made.own is None:
        # a rule, not a try: a hand painted from the trousers behind it scores about the same and looks wrong
        m2 = copy.copy(made)
        m2.own = own_parts(made, bound, views)
        cand = M.repaint(m2, views, log=lambda m: None)
        lk1 = M.look(cand)
        why = "look %.4g against %.4g; a rule, not a try" % (lk1["score"], lk0["score"])
        tried.append(("each part painted from its own pixels", True, why))
        log("self-repair: each part painted from its own pixels -- %s" % why)
        made, lk0 = cand, lk1
    fits, ovs = M.refit(made, views)
    cand = M.repaint(made, views, log=lambda m: None, fits=fits)
    lk1 = M.look(cand)
    ok = lk1["score"] < lk0["score"] * (1.0 - MIN_GAIN)
    tried.append(("views placed again", ok, "look %.4g against %.4g" % (lk1["score"], lk0["score"])))
    log("self-repair: views placed again -- %s (look %.4g against %.4g)" % ("kept" if ok else "not kept", lk1["score"], lk0["score"]))
    if ok:
        made, lk0 = cand, lk1
    cand = M.repaint(made, views, log=lambda m: None, power=6.0)
    lk1 = M.look(cand)
    ok = lk1["score"] < lk0["score"] * (1.0 - MIN_GAIN)
    tried.append(("the most square-on view wins (cos^6)", ok, "look %.4g against %.4g" % (lk1["score"], lk0["score"])))
    log("self-repair: the most square-on view wins (cos^6) -- %s (look %.4g against %.4g)"
        % ("kept" if ok else "not kept", lk1["score"], lk0["score"]))
    if ok:
        made = cand
    log("self-repair (Blender body): after: " + DF.summary(sc["deform"]))
    return {"before": before, "after": (made, bound, sc), "tried": tried, "seconds": time.time() - t0}

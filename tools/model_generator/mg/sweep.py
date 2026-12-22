"""The animation sweep: every animation the skeleton has is played on the made model (posed as the engine poses it, deform.py),
and where it tears the seam points' bones are chosen again.

    1  poses: two frames of every sequence, cut down to the POSES most unlike each other (farthest point over the bones'
       rotations), so a model is tried against the crouch, the swim, the reload, the death, not only a walk and a run
    2  measure: deform.Measure over those poses; the report says which animations and which parts of the body tear the most
    3  repair: blrepair.rebone over the same poses (each seam point takes, of its own bone and its neighbours', the one
       that deforms its triangles the least in all of them), the head and the hands locked on their bones (the face is not
       moved off the head bone, a hand is not cut)
    4  kept only when the sweep's deformation goes down, the flipped share does not go up, and no part of the body gets
       worse by more than PART_MORE

    5  tears: in the poses a player sees most (walk, run, aim, crouch: the ones SMAK's test looks at) the triangles that are pulled long
       are counted, and the points at their corners try the bones round them once more; kept only when less of the surface is torn
       and the deformation of the whole sweep does not rise by more than that is worth

sweep(...) -> (bound, info). ASCII only.
"""
from __future__ import annotations

import copy
import re
import time

import numpy as np

from mg import blrepair as BR
from mg import deform as DF

POSES = 150          # poses kept out of every sequence's frames
PER_SEQ = 2          # frames of each sequence looked at
MIN_GAIN = 0.01      # of the sweep's deformation, the least a repair must take away
PART_MORE = 0.05     # the most a part of the body's deformation may rise by (absolute)
LOCK = ("hand", "finger")
KEEP = ("head",)
# the body in the groups the bones are chosen again in, one at a time (a point is in the group of the bone it is on): a group's
# change is kept only when it helps and no part of the body gets worse
GROUPS = (("the neck and head's edge", ("spine", "neck", "head")), ("the legs", ("pelvis", "thigh", "calf", "foot", "toe")),
          ("the torso", ("pelvis", "spine", "clavicle")), ("the arms", ("clavicle", "upperarm", "forearm")))


# the poses the tears are looked for in, as mg/smak_test.mjs has them: (animation, or else, how far through it, the pitch of an aim)
TEAR_POSES = ((r"^walk2?$", r"walk", 0.3, 0.5), (r"^run2?$", r"run", 0.3, 0.5), (r"^aim_twohanded$", r"aim|shoot", 0.0, 1.0),
              (r"^aim_twohanded$", r"aim|shoot", 0.0, 0.0), (r"^crouch_aim_twohanded$", r"crouch|duck", 0.0, 0.5))
TEAR_LONG = 2.5      # an edge this many times as long as it stands ...
TEAR_LEAST = 2.0     # ... and this many units longer is torn (smak_test.mjs the same)
TEAR_PASSES = 6
TEAR_EACH = 3        # of the sweep's poses, every third is weighed here (the judging afterwards takes all)
TEAR_ROUNDS = 3
TEAR_ROWS = 4        # how often a whole seam is moved by a row of points ...
TEAR_PAIRS = 6       # ... each time tried on the seams of this many pairs of bones, both ways
TEAR_KEEP = (0.1, 1.0)   # what the deformation over the whole sweep counts beside the torn surface when a point tries a bone: first
                     # little, so a tear may move over a hump, then as much, so nothing is left worse than it need be
TEAR_COST = 3.0      # how much deformation taking the tears away may add, for the share of the surface no longer torn (and never above where the
                     # sweep began): 1% less torn may cost 0.03
FOCUS_PER_SEQ = 6    # frames of each sequence named in --focus (and they are always in, whatever the cap)


def in_focus(label, focus) -> bool:
    low = label.lower()
    return any(f.strip().lower() in low for f in focus if f.strip())


def poses_of(mdl, per_seq: int = PER_SEQ, cap: int = POSES, focus=()):
    """[(label, sequence, frame)]: the most distinct poses over every animation; the sequences whose name has a word of
    focus in it, FOCUS_PER_SEQ frames of each and always in."""
    cand, pinned = [], []
    for i, q in enumerate(mdl.sequences):
        if q["seqgroup"] or q["numframes"] <= 0:
            continue
        n = q["numframes"]
        f = in_focus(q["label"], focus)
        for fr in sorted({int(round(x)) for x in np.linspace(0, max(0, n - 2), FOCUS_PER_SEQ if f else per_seq)}):
            (pinned if f else cand).append((q["label"], i, fr))
    if len(cand) + len(pinned) <= cap:
        return sorted(cand + pinned, key=lambda p: (p[1], p[2]))
    cap = max(1, cap - len(pinned))
    if len(cand) <= cap:
        return sorted(cand + pinned, key=lambda p: (p[1], p[2]))
    D = np.asarray([mdl.pose(i, float(fr), 0.5)[:, :, :3].reshape(-1) for _, i, fr in cand])
    chosen = [int(np.argmax(np.linalg.norm(D - mdl.rest_world()[:, :, :3].reshape(-1), axis=1)))]
    d = np.linalg.norm(D - D[chosen[0]], axis=1)
    while len(chosen) < cap:
        k = int(np.argmax(d))
        chosen.append(k)
        d = np.minimum(d, np.linalg.norm(D - D[k], axis=1))
    return sorted([cand[k] for k in chosen] + pinned, key=lambda p: (p[1], p[2]))


def regions(sk, meas, P0):
    """Per triangle its place on the body by where it stands in the bound pose (so it does not change with the bones tried):
    head, arm, leg or torso, from the skeleton's nearest bone to its centre."""
    cen = P0[meas.wf].mean(axis=1)
    D, _ = sk.distances(cen)
    near = np.argmin(D, axis=1)
    name = np.asarray([("head" if sk.role[b] in ("head", "neck") else sk.kind[b] if sk.kind[b] in ("arm", "leg") else
                        "arm" if sk.kind[b] == "shoulder" else "torso") for b in range(len(sk.role))])
    return name[near]


def report(meas, bound, bone, reg, mixed_by=None):
    r = meas(bound.pos, bone)
    per_tri, wf = r["per_triangle"], r["welded_faces"]
    P0 = bound.pos[meas.first]
    a = 0.5 * np.linalg.norm(np.cross(P0[wf[:, 1]] - P0[wf[:, 0]], P0[wf[:, 2]] - P0[wf[:, 0]]), axis=1)
    by = {}
    for p in ("head", "arm", "torso", "leg"):
        s = reg == p
        if s.any():
            by[p] = float((a[s] * per_tri[s]).sum() / max(a[s].sum(), 1e-12))
    # the head's edge: the triangles of the head region that hang on more than one bone (where a face would smear)
    B = bone[meas.first]
    edge = (reg == "head") & (B[wf] != B[wf][:, :1]).any(axis=1)
    by["face edge"] = float((a[edge] * per_tri[edge]).sum() / max(a[edge].sum(), 1e-12)) if edge.any() else 0.0
    return r, by


def tear_poses(mdl) -> list:
    """The bones' matrices in each of TEAR_POSES the skeleton has."""
    out = []
    names = [(i, q["label"]) for i, q in enumerate(mdl.sequences) if not q["seqgroup"] and q["numframes"] > 0]
    for first, other, share, pitch in TEAR_POSES:
        i = next((i for r in (first, other) for i, lab in names if re.search(r, lab, re.I)), None)
        if i is not None:
            out.append(mdl.pose(i, float(round(share * (mdl.sequences[i]["numframes"] - 1))), pitch))
    return out


def tears(made, bound, meas, log=print, only=None):
    """(the bones, the torn share of the surface before and after, how many points moved): each corner of a triangle that is pulled long in
    TEAR_POSES tries its neighbours' bones and the bones between its own and theirs, and keeps the one with the least torn surface in all
    those poses. Hands and the head's own points stay. only: a mask over the welded points, the only ones that may move."""
    sk = bound.skel
    P0, B, wf = bound.pos[meas.first], bound.bone[meas.first].copy(), meas.wf
    Ms = tear_poses(sk.mdl)
    if not Ms:
        return bound.bone, 0.0, 0.0, 0
    parent = [int(p) for p in sk.parent]
    used = set(int(b) for b in sk.used)
    bones = sorted(used | set(int(b) for b in B))
    col = np.full(max(bones) + 1, -1, dtype=np.int64)
    col[bones] = np.arange(len(bones))
    every_pose = Ms + [M for _, M in meas.poses[::TEAR_EACH]]
    X = np.empty((len(every_pose), len(bones), len(P0), 3), dtype=np.float32)
    for j, b in enumerate(bones):
        local = (P0 - meas.M0[b][:3, 3]) @ meas.M0[b][:3, :3]
        for f, M in enumerate(every_pose):
            X[f, j] = local @ M[b][:3, :3].T + M[b][:3, 3]
    T0 = P0[wf]
    l0 = np.linalg.norm(T0[:, [1, 2, 0]] - T0, axis=2)
    a0 = 0.5 * np.linalg.norm(np.cross(T0[:, 1] - T0[:, 0], T0[:, 2] - T0[:, 0]), axis=1)
    a_, a0 = a0, a0 / max(a0.sum(), 1e-12)

    def torn(ts, Bc):
        """Per pose of TEAR_POSES and triangle: is it torn."""
        t = wf[ts]
        Pk = X[:len(Ms), col[Bc[t]], t]
        l1 = np.linalg.norm(Pk[:, :, [1, 2, 0]] - Pk, axis=3)
        return ((l1 > TEAR_LONG * l0[ts]) & (l1 - l0[ts] > TEAR_LEAST)).any(axis=2)

    def cost(ts, Bc, keep_):
        """The torn surface in TEAR_POSES, and how much is stretched and squeezed over the whole sweep."""
        t = wf[ts]
        Pk = X[len(Ms):, col[Bc[t]], t]
        l1 = np.linalg.norm(Pk[:, :, [1, 2, 0]] - Pk, axis=3)
        st = np.minimum(np.abs(l1 / np.maximum(l0[ts], 1e-9) - 1.0), 2.0).max(axis=2).mean(axis=0)
        ar = 0.5 * np.linalg.norm(np.cross(Pk[:, :, 1] - Pk[:, :, 0], Pk[:, :, 2] - Pk[:, :, 0]), axis=2)
        ar = np.minimum(np.abs(ar / np.maximum(a_[ts], 1e-9) - 1.0), 2.0).mean(axis=0)
        return float((torn(ts, Bc) * a0[ts]).sum() + keep_ * ((st + ar) * a0[ts]).sum())

    every = np.arange(len(wf))
    share = lambda Bc: float((torn(every, Bc) * a0).sum(axis=1).max())
    before = share(B)
    inc = [[] for _ in range(len(P0))]
    for t, c in enumerate(wf):
        for i in c:
            inc[i].append(t)
    near = [set() for _ in range(len(P0))]
    for a, b in meas.edges:
        near[a].add(int(b))
        near[b].add(int(a))
    fixed = [str(r) in LOCK for r in sk.role]
    keep = [str(r) in KEEP for r in sk.role]

    def between(a, b):
        """The used bones on the way from a to b over the skeleton."""
        up = lambda x: [x] + (up(parent[x]) if parent[x] >= 0 else [])
        A, C = up(a), up(b)
        top = next((x for x in A if x in C), None)
        return [] if top is None else [x for x in A[:A.index(top) + 1] + C[:C.index(top)] if x in used]

    stays = lambda i, b: fixed[b] or keep[b] or (only is not None and not only[i])  # noqa: E731

    def settle(B, keeps):
        """Point by point, until none gains."""
        for keep_ in keeps:
            for _ in range(TEAR_PASSES):
                moved = 0
                for i in np.unique(wf[torn(every, B).any(axis=0)]):
                    own = int(B[i])
                    if stays(i, own):
                        continue
                    cands = set()
                    for k in near[i]:
                        cands.update(between(own, int(B[k])))
                    ts = np.asarray(inc[i])
                    best, best_b = cost(ts, B, keep_), own
                    for c in sorted(cands - {own}):
                        if fixed[c]:
                            continue
                        B[i] = c
                        v = cost(ts, B, keep_)
                        if v < best - 1e-9:
                            best, best_b = v, c
                    B[i] = best_b
                    moved += best_b != own
                if not moved:
                    break
        return B

    was = B.copy()
    B = settle(B, TEAR_KEEP)
    # a whole seam moved by one row of points, which no single point can begin: from the bones with the most torn between them
    now = cost(every, B, TEAR_KEEP[-1])
    for _ in range(TEAR_ROWS):
        tb, bad = B[wf], (torn(every, B) * a0).sum(axis=0)
        by = {}
        for t in np.nonzero(bad)[0]:
            for a, b in ((0, 1), (1, 2), (2, 0)):
                if tb[t, a] != tb[t, b]:
                    k = (int(min(tb[t, a], tb[t, b])), int(max(tb[t, a], tb[t, b])))
                    by[k] = by.get(k, 0.0) + bad[t]
        found = None
        for a, b in sorted(by, key=lambda k: -by[k])[:TEAR_PAIRS]:
            for x, y in ((a, b), (b, a)):
                if fixed[y]:
                    continue
                row = [i for i in np.nonzero(B == x)[0] if not stays(i, x) and any(B[k] == y for k in near[i])]
                if not row or len(row) == int((B == x).sum()):
                    continue                              # (a bone is not left without a point)
                B2 = B.copy()
                B2[row] = y
                B2 = settle(B2, TEAR_KEEP[-1:])
                v = cost(every, B2, TEAR_KEEP[-1])
                if v < now - 1e-6 and share(B2) <= share(B) + 1e-9:
                    now, found = v, B2
        if found is None:
            break
        B = found
    return B[meas.wid], before, share(B), int((B != was).sum())


def run(made, bound, log=print, focus=()):
    """(bound with the seam bones chosen again or as it was, info)."""
    t0 = time.time()
    mdl, sk = bound.skel.mdl, bound.skel
    ps = poses_of(mdl, focus=focus)
    keys = [(lab, si, lab, [fr]) for lab, si, fr in ps]
    log("sweep: %d poses from %d animations" % (len(ps), len({si for _, si, _ in ps})))
    meas = DF.Measure(mdl, bound.seq, made.faces, bound.pos, keys=keys)
    reg = regions(sk, meas, bound.pos[meas.first])
    r0, by0 = report(meas, bound, bound.bone, reg)
    worst = sorted(r0["per_animation"].items(), key=lambda kv: -kv[1])[:4]
    log("sweep: before: deformation %.3f, flipped %.1f%%, 99th percentile %.2f; the worst animations: %s" % (
        r0["score"], 100 * r0["flips"], r0["p99"], ", ".join("%s %.2f" % kv for kv in worst)))
    log("sweep: before, by region: " + ", ".join("%s %.2f" % kv for kv in by0.items()))
    used = list(sk.used)
    cur, cur_r, cur_by, moved = bound, r0, by0, 0
    steps = []
    for name, roles in GROUPS:
        on = np.asarray([sk.role[b] in roles for b in cur.bone[meas.first]])
        if name.startswith("the neck"):
            # the head's edge: only the points of the head zone (above the throat), so the chest is not reached
            o = sk.org[sk.bone("head")]
            on &= bound.pos[meas.first][:, 2] > o[2] - 4.0
        nb, n = BR.rebone(meas, cur.pos, cur.bone, used, lambda m: None, sk, LOCK, KEEP, on)
        b2 = copy.copy(cur)
        b2.bone = nb
        r1, by1 = report(meas, b2, nb, reg)
        worse = [p for p in by1 if p in cur_by and p != "face edge" and by1[p] > cur_by[p] + PART_MORE]
        worse += ["face edge"] if by1["face edge"] > cur_by["face edge"] + 10 * PART_MORE else []
        ok = n > 0 and r1["score"] < cur_r["score"] * (1.0 - MIN_GAIN) and r1["flips"] <= cur_r["flips"] + 1e-9 and not worse
        log("sweep: bones chosen again for %s (%d points took another bone) -- %s (deformation %.3f against %.3f%s)" % (
            name, n, "kept" if ok else "not kept", r1["score"], cur_r["score"], (", worse: " + ", ".join(worse)) if worse else ""))
        steps.append((name, bool(ok), n))
        if ok:
            cur, cur_r, cur_by, moved = b2, r1, by1, moved + n
    nb, t_was, t_now, n = tears(made, cur, meas, log)
    if n:
        b2 = copy.copy(cur)
        b2.bone = nb
        r1, by1 = report(meas, b2, nb, reg)
        worth = TEAR_COST * (t_was - t_now)
        worse = [p for p in by1 if p in by0 and p != "face edge" and by1[p] > max(cur_by[p], by0[p]) + PART_MORE + 3.0 * worth]    # (a part is about a third)
        ok = t_now < t_was - 1e-6 and r1["score"] <= min(cur_r["score"] + worth, r0["score"]) and not worse
        log("sweep: %d points at the tears of walk, run, aim and crouch took another bone -- %s (torn %.2f%% of the surface against %.2f%%, deformation %.3f against %.3f)" % (
            n, "kept" if ok else "not kept", 100 * t_now, 100 * t_was, r1["score"], cur_r["score"]))
        steps.append(("the tears", bool(ok), n))
        if ok:
            cur, cur_r, cur_by, moved = b2, r1, by1, moved + n
            for _ in range(TEAR_ROUNDS):
                # the seams chosen again from here and their tears mended again, as long as both numbers fall
                b2 = copy.copy(cur)
                b2.bone, n = BR.rebone(meas, cur.pos, cur.bone, used, lambda m: None, sk, LOCK, KEEP)
                b2.bone, _, t_new, _ = tears(made, b2, meas)
                r1, by1 = report(meas, b2, b2.bone, reg)
                if t_new > t_now + 1e-9 or r1["score"] >= cur_r["score"] * (1.0 - MIN_GAIN) or r1["flips"] > cur_r["flips"] + 1e-9 \
                        or [p for p in by1 if p in cur_by and p != "face edge" and by1[p] > cur_by[p] + PART_MORE] or by1["face edge"] > cur_by["face edge"] + 10 * PART_MORE:
                    break
                log("sweep: the bones chosen once more -- kept (torn %.2f%% against %.2f%%, deformation %.3f against %.3f)" % (100 * t_new, 100 * t_now, r1["score"], cur_r["score"]))
                cur, cur_r, cur_by, moved, t_now = b2, r1, by1, moved + n, t_new
    log("sweep: after, by region: " + ", ".join("%s %.2f" % kv for kv in cur_by.items()))
    r1, ok = cur_r, cur is not bound
    b2 = cur
    n = moved
    info = {"poses": len(ps), "before": r0["score"], "after": r1["score"] if ok else r0["score"], "kept": bool(ok),
            "moved": int(n), "steps": steps, "seconds": round(time.time() - t0, 1)}
    return (b2 if ok else bound), info

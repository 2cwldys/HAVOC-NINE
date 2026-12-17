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

sweep(...) -> (bound, info). ASCII only.
"""
from __future__ import annotations

import copy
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
    log("sweep: after, by region: " + ", ".join("%s %.2f" % kv for kv in cur_by.items()))
    r1, ok = cur_r, cur is not bound
    b2 = cur
    n = moved
    info = {"poses": len(ps), "before": r0["score"], "after": r1["score"] if ok else r0["score"], "kept": bool(ok),
            "moved": int(n), "steps": steps, "seconds": round(time.time() - t0, 1)}
    return (b2 if ok else bound), info

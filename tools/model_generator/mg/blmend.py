"""The carved body mended with Blender, after the self-repair and the sweep (the carve path; used by itself when Blender is found, left
out without it). The body stays the pictures' own shape: Blender only puts the mesh's points where the skeleton bends.

RINGS (mg/bl/mend.py). GoldSrc hangs every point on one bone, so a bend is only as good as the points beside it. The cut-down puts
points where the shape needs them, not where it bends: a knee between two far points folds into a fan. Here two rings of points are cut
round each shoulder, elbow, hip, knee and ankle, a narrow band apart, the ring before the joint on the one bone and the ring past it on
the next; the rest of the mesh is cut down a little further (mg/cut.py) so the triangle budget holds. The limb's points take their bones
by which side of the joint they stand on.

Several plans (which joints, how wide the band) are made in one run of Blender, each is judged like every try of the self-repair, over
the sweep's poses of every animation, and the best is painted and kept only when it is better:
    the deformation falls by GAIN or more, the share of turned triangles does not rise, no region (head, arm, torso, leg) gets worse
    by more than sweep.PART_MORE, webs, open edges and the limb bones' coverage get no worse, and the look, the outlines and the
    checks against the pictures stay within their allowance
run(...) -> (made, bound, info). ASCII only.
"""
from __future__ import annotations

import copy
import json
import os
import time

import numpy as np

from mg import blender as BL
from mg import blrepair as BR
from mg import body as BD
from mg import cut as CT
from mg import deform as DF
from mg import mesh as M
from mg import rig as RG
from mg import sweep as SW
from mg import unwrap as UW

GAIN = 0.02            # of the deformation over the sweep's poses, the least the rings must take away
LOOK_MORE = 0.03       # the most the look may rise by (a share)
OUTLINE_LESS = 0.004   # the most the mean outline overlap may fall by
JOINTS = ("shoulder", "elbow", "hip", "knee", "ankle")
# where a joint's two rings stand, in the limb's radii: how far past the joint the middle between them is (at), half the way from one to
# the other (half), and which way the cut faces: the share of "outward" in it, the rest is along the limb. Measured on The Specialists'
# own hand-made models (the edges between two bones, the middle of 40 joints each): the shoulder is cut upright a little inside the joint,
# so the whole roundness of it goes with the arm; the hip slants from the crotch up to the outside
CUTS = {"shoulder": {"at": -0.40, "half": 0.11, "out": 0.94, "down": 0.19}, "hip": {"at": 0.25, "half": 0.28, "out": 0.78, "down": 0.62},
        "elbow": {"at": -0.08, "half": 0.20}, "knee": {"at": 0.02, "half": 0.18}, "ankle": {"at": -0.40, "half": 0.17},
        "wrist": {"at": -0.10, "half": 0.20}}     # the wrist is not in PLANS: only a mend of that one place cuts it (mg/heal.py, mg/touch.py)
TRY = {"shoulder": 0.6, "elbow": 0.3, "hip": 0.7, "knee": 0.3, "ankle": 0.5, "wrist": 0.4}      # how far from there (radii) another place is tried
NEAR = {"shoulder": 2.0, "elbow": 1.3, "hip": 1.2, "knee": 1.1, "ankle": 1.4, "wrist": 1.4}    # the farthest a ring's middle may be from the joint ...
REACH = {"shoulder": 2.4, "elbow": 1.7, "hip": 2.4, "knee": 1.6, "ankle": 1.6, "wrist": 1.7}   # ... and its points from its middle
LIMBS = ("elbow", "knee", "ankle")
PLANS = ({"joints": JOINTS, "wide": 1.6, "hip": 0.8}, {"joints": LIMBS, "wide": 1.6}, {"joints": ("hip",) + LIMBS, "wide": 1.6, "hip": 0.8},
         {"joints": ("shoulder",) + LIMBS, "wide": 1.6}, {"joints": ("shoulder",) + LIMBS, "wide": 1.6, "shoulder": 4.0})
# (wide: how many times CUTS' half every band is; a joint's own number beats it)
HEAD_KEEP, HAND_KEEP, RING_KEEP = 15.0, 40.0, 6.0   # the cut-down counts their errors this many times


def _unit(v):
    return v / max(float(np.linalg.norm(v)), 1e-9)


class Welded:
    """The made mesh with one point a place: positions as bound (model space), where each was in the pictures, part, bone, limb."""

    def __init__(self, made, bound, vparts):
        from mg import parts as PT
        wid, first, _ = RG.welded(bound.pos, made.faces)
        f = wid[made.faces]
        ok = (f[:, 0] != f[:, 1]) & (f[:, 1] != f[:, 2]) & (f[:, 0] != f[:, 2])
        self.pos = bound.pos[first].copy()
        f = f[ok]
        # a flat scrap (the same three points from both sides) has no inside, and Blender takes only one of the two: neither goes over
        _, at, n = np.unique(np.sort(f, axis=1), axis=0, return_inverse=True, return_counts=True)
        self.tris = f[n[at.reshape(-1)] == 1]
        self.work = made.pos[first].copy()
        self.paint = made.paint_pos()[first].copy()
        self.bone = np.asarray(bound.bone)[first].copy()
        self.part = np.asarray(vparts)[first].astype(np.int64)
        I = PT.INDEX
        sk = bound.skel
        role = np.array([str(r) for r in sk.role])[self.bone]
        side = np.array([str(s) for s in sk.side])[self.bone]
        self.limb = np.zeros(len(first), dtype=np.int64)
        for k, s in ((1, "L"), (2, "R")):
            self.limb[self.part == I["arm %s" % s]] = k
            self.limb[(self.part == I["hand %s" % s]) | ((role == "hand") & (side == s))] = k + 2
        self.limb = _whole(self.limb, self.tris)
        self.head = (self.part == I["head"]) | np.isin(role, ("head", "neck"))


def _whole(limb, tris):
    """The limbs' numbers with every limb in one piece: a patch of a limb's number away from it (a wrong outline) takes its neighbours'."""
    limb = limb.copy()
    e = np.concatenate([tris[:, [0, 1]], tris[:, [1, 2]], tris[:, [2, 0]]])
    n = len(limb)
    for _ in range(3):
        lab = np.arange(n)
        same = e[limb[e[:, 0]] == limb[e[:, 1]]]
        while True:                                     # connected pieces: every point takes the least number it can reach
            m = np.minimum(lab[same[:, 0]], lab[same[:, 1]])
            new = lab.copy()
            np.minimum.at(new, same[:, 0], m)
            np.minimum.at(new, same[:, 1], m)
            if (new == lab).all():
                break
            lab = new
        size = np.bincount(lab, minlength=n)
        small = np.zeros(n, dtype=bool)
        for k in np.unique(limb):
            mine = limb == k
            most = size[lab[mine]].max()
            small |= mine & (size[lab] < (most if k else 0.02 * n))
        if not small.any():
            break
        votes = np.zeros((n, 5))
        for a, b in ((0, 1), (1, 0)):
            q = small[e[:, a]] & (limb[e[:, a]] != limb[e[:, b]])
            np.add.at(votes, (lab[e[q, a]], limb[e[q, b]]), 1)
        got = small & (votes[lab].sum(axis=1) > 0)
        limb[got] = votes[lab[got]].argmax(axis=1)
    return limb


def planes(w: Welded, sk, plan) -> list:
    """The joints of a plan: [{name, side, J, U (from the body out), h, on (n,), above, below (the bones)}]."""
    out = []
    ids = {"L": 1, "R": 2}
    org = sk.org
    up = {s: sk.bone("upperarm", s) for s in "LR"}
    th = {s: sk.bone("thigh", s) for s in "LR"}
    if None in up.values() or None in th.values():
        return out
    across = _unit((org[up["L"]] - org[up["R"]]) * np.array([1.0, 1.0, 0.0]))        # toward his left
    for side, sg in (("L", 1.0), ("R", -1.0)):
        if plan.get("side", side) != side:
            continue
        arm = ids[side]
        for name in plan["joints"]:
            here = {"shoulder": "upperarm", "elbow": "forearm", "hip": "thigh", "knee": "calf", "ankle": "foot", "wrist": "hand"}[name]
            b = sk.bone(here, side)
            if b is None:
                continue
            J = org[b]
            segs = [(a, e) for bb, a, e in sk.segments if bb == b]
            along = _unit(segs[0][1] - segs[0][0]) if segs else np.array([0.0, 0.0, -1.0])
            par = {"elbow": "upperarm", "knee": "thigh", "ankle": "calf", "wrist": "forearm"}.get(name)
            arms = name in ("shoulder", "elbow", "wrist")
            r = sk.radius["arm" if arms else "leg"]
            cut = CUTS[name]
            if par is not None:
                p = sk.bone(par, side)
                if p is None:
                    continue
                U = _unit(_unit(J - org[p]) + along)
                above = p
            else:
                U = _unit(sg * across * cut["out"] - np.array([0.0, 0.0, cut["down"]]))
                above = None
            h = cut["half"] * plan.get(name, plan["wide"]) * r
            far = (w.pos - J) @ U                       # how far past the joint every point is
            first = cut["at"] * r
            if name == "shoulder":
                # upright through the armpit. Below it arm and body are two sheets side by side, and no plane goes between them all the
                # way down: there the arm's own points are past the joint and the body's are not, wherever they stand
                pit = _armpit(w, arm, sg * across)
                if pit is not None:
                    first = float((pit - J) @ U)
                    far = np.where(np.isin(w.limb, (arm, arm + 2)), np.maximum(far, first + 3.0 * h + TRY[name] * r), far)
                    far = np.where((w.limb == 0) & (w.pos[:, 2] < pit[2] - 0.25 * r), np.minimum(far, first - 3.0 * h - TRY[name] * r), far)
            labels = np.zeros(5, dtype=bool)
            labels[[0, arm, arm + 2] if name == "wrist" else [0, arm] if arms else [0]] = True
            step = np.arange(0.0, TRY[name] + 1e-6, 0.1)
            at = np.unique(np.concatenate([step, -step if name != "hip" else step[:1]])) * r
            at = first + at[np.argsort(np.abs(at), kind="stable")]
            out.append({"name": name, "side": side, "J": J, "U": U, "h": h, "at": at, "far": far, "bone": b, "above": above,
                        "near": NEAR[name] * r, "reach": REACH[name] * r, "labels": labels, "r": r})
    n = max((len(j["at"]) for j in out), default=0)
    for j in out:
        j["at"] = np.concatenate([j["at"], np.repeat(j["at"][-1:], n - len(j["at"]))])
        j["f"] = j["far"][None, :] - j["at"][:, None]
    return out


def _armpit(w, arm, out):
    """The armpit's place: of the edges between the arm's own points and the body's, the ones nearest the body's middle. None: no arm."""
    e = np.concatenate([w.tris[:, [0, 1]], w.tris[:, [1, 2]], w.tris[:, [2, 0]]])
    a, b = w.limb[e[:, 0]] == arm, w.limb[e[:, 1]] == arm
    m = (a & (w.limb[e[:, 1]] == 0)) | (b & (w.limb[e[:, 0]] == 0))
    if m.sum() < 5:
        return None
    q = 0.5 * (w.pos[e[m, 0]] + w.pos[e[m, 1]])
    s = q @ out
    return np.median(q[s <= np.percentile(s, 25)], axis=0)


def _nearest_in(q, pts, groups_q, groups_p):
    """Index into pts of the nearest one of the same group (or of any, where the group is empty)."""
    out = np.zeros(len(q), dtype=np.int64)
    for g in np.unique(groups_q):
        s = groups_q == g
        t = np.nonzero(groups_p == g)[0]
        t = t if len(t) else np.arange(len(pts))
        out[s] = t[RG._nearest(q[s], pts[t])]
    return out


def _budget(P, F, limb, ring, head, hand, target):
    """The mesh with its rings cut down to the budget: the rings stay where they are, no point goes from a ring or a limb to another."""
    weight = np.where(hand, HAND_KEEP, np.where(head, HEAD_KEEP, np.where(ring > 0, RING_KEEP, 1.0)))
    group = limb * 1000 + ring
    held = np.unique(group[ring > 0])
    p, f, g = CT.cut(P, F, target, weight, group=group, hold=tuple(int(x) for x in held))
    return np.asarray(p, dtype=np.float64), np.asarray(f, dtype=np.int64), g // 1000, g % 1000


def _bones(P, F, w, pl, done, limb, ring, near, sk):
    """(a bone a point, the joints whose limb hangs on nothing but its strip). Past a joint's strip every point is on that joint's bone or
    one farther down the limb, before it on none of those: found by walking the surface, not by distance, so nothing bleeds over from a
    limb to what it hangs beside."""
    B = w.bone[near].copy()
    n = len(P)
    e = np.concatenate([F[:, [0, 1]], F[:, [1, 2]], F[:, [2, 0]]])
    kids = {b: [b] for b in range(sk.mdl.nbones)}
    for b in range(sk.mdl.nbones):
        p = sk.mdl.bones[b].parent
        while p >= 0:
            kids[p].append(b)
            p = sk.mdl.bones[p].parent
    role = np.array([str(r) for r in sk.role])
    limbs = np.isin(role, ("upperarm", "forearm", "hand", "finger", "thigh", "calf", "foot", "toe"))
    good = []
    for k, j in enumerate(pl):
        if not done[k]:
            continue
        r0, r1 = ring == 2 * k + 1, ring == 2 * k + 2
        go = e[~((r0[e[:, 0]] & r1[e[:, 1]]) | (r1[e[:, 0]] & r0[e[:, 1]]))]
        past = _flood(n, go, r1)
        if (past & r0).any():
            continue                        # the limb is joined to the body somewhere else as well
        good.append(k)
        under = np.isin(B, kids[j["bone"]])
        B[past & ~under] = j["bone"]
        back = ~past & under
        if j["above"] is not None:
            B[back] = j["above"]
        elif back.any():
            body = np.nonzero(~past & ~limbs[B] & (limb == 0))[0]
            body = body if len(body) else np.nonzero(~past & ~under)[0]
            B[back] = B[body[RG._nearest(P[back], P[body])]]
        if j["name"] == "hip" and sk.bone("pelvis") is not None:
            B[(back | r0) & ~past] = sk.bone("pelvis")
        if j["name"] == "shoulder" and sk.bone("clavicle", j["side"]) is not None:
            # what the arm hangs from: the collar bone's above the joint, as on The Specialists' own models; below it the chest's
            B[(back | r0) & ~past & (P[:, 2] > j["J"][2] - 0.25 * j["r"])] = sk.bone("clavicle", j["side"])
    return RG.own_leg(sk, P, B, np.concatenate([e, e[:, ::-1]])), good


def _flood(n, e, seed):
    on = seed.copy()
    while True:
        a, b = on[e[:, 0]], on[e[:, 1]]
        new = np.concatenate([e[a & ~b, 1], e[b & ~a, 0]])
        if not len(new):
            return on
        on[new] = True


class Judge:
    """The measures every plan is compared by: the deformation over the sweep's poses, by region, and the webs."""

    def __init__(self, bound, focus=()):
        self.mdl, self.sk, self.seq = bound.skel.mdl, bound.skel, bound.seq
        self.keys = [(lab, si, lab, [fr]) for lab, si, fr in SW.poses_of(self.mdl, focus=focus)]

    def __call__(self, pos, faces, bone, bound, strip=None):
        """strip (faces,): the shoulders' own strips, which join arm and body on purpose and are no webs."""
        meas = DF.Measure(self.mdl, self.seq, faces, pos, keys=self.keys)
        reg = SW.regions(self.sk, meas, pos[meas.first])
        b2 = copy.copy(bound)
        b2.pos, b2.bone, b2.faces = pos, bone, faces
        r, by = SW.report(meas, b2, bone, reg)
        b3 = copy.copy(b2)
        if strip is not None:
            b3.faces = faces[~strip]
        webs = BD.webs(b3, self.sk)
        return {"deform": r, "by": by, "webs": webs, "coverage": BD.coverage(b2, self.sk), "meas": meas, "reg": reg}


def _sum(s):
    return "deformation %.3f, turned %.2f%% of the surface, 99%% under %.2f, webs %d (%s)" % (
        s["deform"]["score"], 100 * s["deform"]["flip_area"], s["deform"]["p99"], s["webs"],
        ", ".join("%s %.2f" % kv for kv in s["by"].items() if kv[0] != "face edge"))


def _no_worse(a, b):
    """[what got worse] of a against b, past the allowances."""
    out = [k for k in b["by"] if k != "face edge" and a["by"].get(k, 0.0) > b["by"][k] + SW.PART_MORE]
    if a["deform"]["flip_area"] > b["deform"]["flip_area"] + 5e-4:
        out.append("turned triangles")
    if a["webs"] > max(b["webs"], 2):
        out.append("webs")
    if a["coverage"] < b["coverage"]:
        out.append("limb bones with points")
    return out


def rings(made, bound, views, state, triangles: int, out: str, name: str, blender=None, log=print, focus=(), plans=PLANS):
    """(made, bound, vparts, info): the mesh with its rings, or as it was."""
    t0 = time.time()
    sk = bound.skel
    vparts = state.vparts
    info = {"kept": False, "plans": []}
    w = Welded(made, bound, vparts)
    judge = Judge(bound, focus)
    s0 = judge(bound.pos, made.faces, bound.bone, bound)
    log("rings: before: " + _sum(s0))
    pls = [planes(w, sk, p) for p in plans]
    data = {"pos": w.pos, "tris": w.tris, "limb": w.limb}
    for k, pl in enumerate(pls):
        data["v%d_J" % k] = np.array([j["J"] for j in pl])
        for key in ("f", "h", "near", "reach", "labels"):
            data["v%d_%s" % (k, key)] = np.array([j[key] for j in pl])
    work = os.path.join(out, name + "_blender")
    os.makedirs(work, exist_ok=True)
    job = {"in": os.path.abspath(os.path.join(work, "mend_in.npz")), "out": os.path.abspath(os.path.join(work, "mend_out.npz"))}
    np.savez(job["in"], **data)
    BL.run("mend.py", job, work, blender, lambda m: None, tag="H9MEND")
    z = np.load(job["out"])
    best = None
    for k, (plan, pl) in enumerate(zip(plans, pls)):
        P, F, limb, ring = z["v%d_pos" % k], z["v%d_tris" % k], z["v%d_limb" % k], z["v%d_ring" % k]
        near = _nearest_in(P, w.pos, limb, w.limb)
        P2, F2, limb2, ring2 = _budget(P, F, limb, ring, w.head[near], np.isin(limb, (3, 4)), triangles)
        near = _nearest_in(P2, w.pos, limb2, w.limb)
        done = z["v%d_done" % k]
        B, good = _bones(P2, F2, w, pl, done, limb2, ring2, near, sk)
        rf = ring2[F2]
        lo = rf.min(axis=1)
        strip = (lo > 0) & (lo % 2 == 1) & (rf.max(axis=1) == lo + 1) & np.isin((lo - 1) // 2, [i for i, j in enumerate(pl) if j["name"] == "shoulder"])
        s = judge(P2, F2, B, bound, strip)
        # the seam points of the regions the rings do not decide, chosen again as the sweep chooses them
        only = (ring2 == 0)
        B2 = BR.rebone(s["meas"], P2, B, list(sk.used), lambda m: None, sk, SW.LOCK, SW.KEEP, only[s["meas"].first])[0]
        s2 = judge(P2, F2, B2, bound, strip)
        if s2["deform"]["score"] < s["deform"]["score"] and not [x for x in _no_worse(s2, s)]:
            s, B = s2, B2
        bad = _no_worse(s, s0)
        holes, _ = M.edges(F2, P2)
        if holes > M.edges(made.faces, made.pos)[0]:
            bad.append("holes")
        what = "+".join("%s %.1f" % (j, plan.get(j, plan["wide"])) for j in plan["joints"])
        names = ["%s %s" % ("left" if j["side"] == "L" else "right", j["name"]) for j in pl]
        no = [names[i] for i in range(len(pl)) if not done[i]] + [names[i] + " (joined elsewhere)" for i in range(len(pl)) if done[i] and i not in good]
        log("rings: %s: %d of %d joints%s, %d triangles, %s%s" % (what, len(good), len(pl), (" (not: %s)" % ", ".join(no)) if no else "", len(F2), _sum(s),
                                                                 ("; worse: " + ", ".join(bad)) if bad else ""))
        info["plans"].append({"plan": what, "deformation": round(s["deform"]["score"], 4), "worse": bad, "triangles": int(len(F2))})
        if not bad and s["deform"]["score"] < s0["deform"]["score"] * (1.0 - GAIN) and (best is None or s["deform"]["score"] < best[0]["deform"]["score"]):
            best = (s, P2, F2, B, near, what)
    info["before"], info["seconds"] = round(s0["deform"]["score"], 4), round(time.time() - t0, 1)
    if best is None:
        log("rings: not kept (no plan was better by %d%% with nothing worse)" % round(100 * GAIN))
        return made, bound, vparts, info
    s, P2, F2, B, near, what = best
    m2, b2, vp2 = remake(made, bound, views, w, P2, F2, B, near)
    ok, why = paint_ok(m2, made, views)
    log("rings: %s -- %s (deformation %.3f against %.3f; %s)" % (what, "kept" if ok else "not kept", s["deform"]["score"], s0["deform"]["score"], why))
    info.update(kept=bool(ok), plan=what, after=round(s["deform"]["score"], 4), why=why, seconds=round(time.time() - t0, 1))
    return (m2, b2, vp2, info) if ok else (made, bound, vparts, info)


def paint_ok(m2, m, views):
    """(whether the new mesh, painted, is as good against the pictures, the numbers)."""
    a, b = M.look(m2)["score"], M.look(m)["score"]
    oa, ob = np.mean(M.silhouette_overlap(m2, views)), np.mean(M.silhouette_overlap(m, views))
    ok = a <= b * (1.0 + LOOK_MORE) and oa >= ob - OUTLINE_LESS
    return bool(ok), "look %.4g against %.4g, outlines %.4f against %.4f" % (a, b, oa, ob)


def remake(made, bound, views, w: Welded, P, F, B, near):
    """The new mesh (model space P, F, a bone a point; near: the old point each is nearest to) laid out, painted and bound: (made, bound,
    parts). Every point is painted from where it was in the pictures (the old points' own shift from there carried over)."""
    work = RG.to_work(P, bound.fit.xf)
    region = (work[F].mean(axis=1)[:, 2] >= M.HEAD * made.height).astype(np.int64)
    pos, uv, faces, source = UW.unwrap(work, F, region, {1: M.HEAD_TEXELS}, int(made.size), lambda m: None)
    source = np.asarray(source, dtype=np.int64)
    m2 = copy.copy(made)
    m2.pos, m2.uv, m2.faces, m2.blank, m2.limb = pos, uv, faces, None, None
    m2.pos_paint = None
    if made.pos_paint is not None:
        m2.pos_paint = pos + (w.paint - w.work)[near][source]
    vp = w.part[near][source].astype(np.int8)
    if made.own is not None:
        m2.own = (vp,) + tuple(made.own[1:])
    m2 = M.repaint(m2, views, log=lambda m: None)
    b2 = copy.copy(bound)
    b2.pos, b2.bone, b2.faces = RG.to_model(pos, bound.fit.xf), np.asarray(B)[source].astype(np.int64), faces
    b2.height = float(b2.pos[:, 2].max() - b2.pos[:, 2].min())
    used = np.unique(b2.bone)
    b2.notes = ["%d bones carry it: %s" % (len(used), ", ".join(bound.skel.mdl.bones[b].name for b in used))]
    return m2, b2, vp


def run(made, bound, views, state, triangles: int, out: str, name: str, blender=None, log=print, focus=()):
    """(made, bound, the points' parts, {"kept", "rings"}): every mend in turn, each kept only when it is better."""
    made, bound, vp, info = rings(made, bound, views, state, triangles, out, name, blender, log, focus)
    return made, bound, vp, {"kept": bool(info["kept"]), "rings": info}

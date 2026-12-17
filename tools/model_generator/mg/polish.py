"""The polish: an optional local repair loop that keeps going after the self-repair and the sweep, with no network and nothing
but numpy, for as long as it is given (--polish MINUTES; off by default).

It is a search, not a neural net: iterated local search over which bone each seam point hangs on.

    1  the poses of every animation (sweep.poses_of), the ones named in --focus sampled six times as densely and always in
    2  a kick: a few of the seam points are put on a neighbour's bone at random, the ones round the triangles that deform
       the most the likelier
    3  mended: the greedy re-choice of blrepair.rebone (each seam point takes, of its own bone and its neighbours', the one that
       deforms its triangles the least over every pose), the head's and the hands' points locked as everywhere
    4  kept only when the deformation over the poses goes down, the flipped share does not go up and no region (head, arm,
       torso, leg) gets worse; else dropped. Round after round, until the time is up or STALE (60) rounds in a row gain nothing
    5  checked once more on the full pose set before it is handed back: a gain on the search's poses that is not one on
       the full set is thrown away

Only the bones move: the shape, the texture and the pictures' fit stay exactly as they were. The seed is fixed, so the same
model and the same time give the same result. polish(...) -> (bound, info). ASCII only.
"""
from __future__ import annotations

import copy
import time

import numpy as np

from mg import blrepair as BR
from mg import deform as DF
from mg import sweep as SW

KICKS = (0.02, 0.15)  # the share of the seam points put on another bone in a kick, drawn anew each round
STALE = 60           # rounds in a row without a gain before it stops early (rounds take about a second)
ROUND_POSES = 70     # the search's poses (the full set judges the end)
MIN_GAIN = 0.002     # of the deformation, the least a round must take away


def _neighbours(meas, n):
    nb = [[] for _ in range(n)]
    for a, b in meas.edges:
        nb[a].append(int(b))
        nb[b].append(int(a))
    return nb


def run(made, bound, log=print, minutes: float = 2.0, focus=()):
    t0 = time.time()
    sk = bound.skel
    mdl = sk.mdl
    full_ps = SW.poses_of(mdl, focus=focus)
    # the search's poses: the focus ones, then the most distinct of the rest
    rest = [p for p in full_ps if not SW.in_focus(p[0], focus)]
    keep = [p for p in full_ps if SW.in_focus(p[0], focus)]
    step = max(1, len(rest) // max(1, ROUND_POSES - len(keep)))
    sub = keep + rest[::step]
    meas_s = DF.Measure(mdl, bound.seq, made.faces, bound.pos, keys=[(l, si, l, [fr]) for l, si, fr in sub])
    meas_f = DF.Measure(mdl, bound.seq, made.faces, bound.pos, keys=[(l, si, l, [fr]) for l, si, fr in full_ps])
    reg = SW.regions(sk, meas_s, bound.pos[meas_s.first])
    used = list(sk.used)
    locked = set(int(b) for b in range(len(sk.role)) if sk.role[b] in SW.LOCK + SW.KEEP)
    nb = _neighbours(meas_s, meas_s.nw)
    rng = np.random.default_rng(20261217)
    cur = bound
    r_cur, by_cur = SW.report(meas_s, cur, cur.bone, reg)
    start = r_cur["score"]
    full0, _ = SW.report(meas_f, bound, bound.bone, reg)
    log("polish: %.1f minutes, %d search poses and %d full poses%s; deformation %.3f on the search poses, %.3f on the full set" % (
        minutes, len(sub), len(full_ps), (" (focus: " + ", ".join(focus) + ")") if focus else "", start, full0["score"]))
    rounds = kept = stale = 0
    while time.time() - t0 < 60.0 * minutes and stale < STALE:
        rounds += 1
        B = cur.bone[meas_s.first].copy()
        seam = [i for i in range(len(B)) if nb[i] and int(B[i]) not in locked and any(B[j] != B[i] for j in nb[i])]
        if not seam:
            break
        pt = np.zeros(meas_s.nw)
        np.add.at(pt, meas_s.wf.reshape(-1), np.repeat(r_cur["per_triangle"], 3))     # the damage round each point
        w = pt[seam] + 0.05 * (pt[seam].mean() + 1e-9)
        size = max(1, int(rng.uniform(*KICKS) * len(seam)))
        pick = rng.choice(seam, size=min(size, len(seam)), replace=False, p=w / w.sum())
        for i in pick:
            ok = [int(B[j]) for j in nb[i] if int(B[j]) != int(B[i]) and int(B[j]) not in locked]
            if ok:
                B[i] = ok[int(rng.integers(len(ok)))]
        kicked = B[meas_s.wid]
        nbone, _ = BR.rebone(meas_s, cur.pos, kicked, used, lambda m: None, sk, SW.LOCK, SW.KEEP, None)
        cand = copy.copy(cur)
        cand.bone = nbone
        r1, by1 = SW.report(meas_s, cand, nbone, reg)
        worse = [p for p in by1 if p in by_cur and p != "face edge" and by1[p] > by_cur[p] + SW.PART_MORE]
        if r1["score"] < r_cur["score"] * (1.0 - MIN_GAIN) and r1["flips"] <= r_cur["flips"] + 1e-9 and not worse:
            cur, r_cur, by_cur = cand, r1, by1
            kept += 1
            stale = 0
            log("polish: round %d kept (deformation %.3f)" % (rounds, r1["score"]))
        else:
            stale += 1
    full1, by_f1 = SW.report(meas_f, cur, cur.bone, reg)
    ok = cur is not bound and full1["score"] < full0["score"] * (1.0 - MIN_GAIN) and full1["flips"] <= full0["flips"] + 1e-9
    log("polish: %d rounds, %d kept -- %s (full set: deformation %.3f against %.3f, flipped %.1f%% against %.1f%%; %.0f s)" % (
        rounds, kept, "kept" if ok else "nothing kept", full1["score"], full0["score"], 100 * full1["flips"],
        100 * full0["flips"], time.time() - t0))
    info = {"minutes": minutes, "rounds": rounds, "kept_rounds": kept, "kept": bool(ok), "before": full0["score"],
            "after": full1["score"] if ok else full0["score"], "focus": list(focus), "seconds": round(time.time() - t0, 1)}
    return (cur if ok else bound), info

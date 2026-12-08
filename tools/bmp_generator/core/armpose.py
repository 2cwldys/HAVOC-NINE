"""The arms of an .mdl turned to stand as the pictures' arms do, before the textures are painted from them.

An image generator's character usually lets the arms hang straight; a playermodel's idle pose holds them forward or out. The bend of
the fit cannot move a whole arm that far, so the sleeve's trim and the hands land on the wrong texels. Here each arm is turned on
the model's own skeleton: the upper arm about the shoulder (out from the body, and forward or back) and the forearm about the elbow,
searched to make the model's outline meet the pictures' outlines in every view. Only the painting uses the turned arms: the saved
model and its textures keep the model's own pose, animations and UVs.

The arms are found by the skeleton's shape, not by name (TS models name their bones in English or, like the stock Action Gordon, in
Italian): a bone named like a collarbone (clav), its child the upper arm, that one's child the forearm. ASCII only.
"""
from __future__ import annotations

import dataclasses
import math

import numpy as np

from core import fit as F
from core import imgops as I
from core import model as MD
from core.mdl_read import Mdl

LIMIT = 70.0             # degrees each turn may go either way
STEPS = (16.0, 8.0, 4.0, 2.0)
WORK_H = 180             # the outlines are compared at this height


def _rot(axis, deg: float) -> np.ndarray:
    a = np.asarray(axis, dtype=np.float64)
    a = a / max(np.linalg.norm(a), 1e-12)
    t = math.radians(deg)
    K = np.array([[0, -a[2], a[1]], [a[2], 0, -a[0]], [-a[1], a[0], 0]])
    return np.eye(3) + math.sin(t) * K + (1 - math.cos(t)) * (K @ K)


class ArmPoser:
    def __init__(self, sub):
        if sub.kind != "mdl":
            raise ValueError("only an .mdl's arms can be turned")
        mdl = Mdl.load(sub.path)
        texsrc = mdl
        if mdl.h["numtextures"] == 0:
            tp = MD._tfile(sub.path)
            if tp is None:
                raise ValueError("no textures")
            texsrc = Mdl.load(tp)
        self.sub = sub
        self.mdl = mdl
        self.skin = texsrc.skin
        self.sizes = [(t.width, t.height) for t in texsrc.textures]
        self.parts = [g for b, k, name, g in MD.body_parts(mdl) if k == 0]
        self.base = self._bw_for(sub.pose)
        P, _ = self._raw(self.base)
        Pt = MD._turn(P, sub.turn_deg)
        p = Pt.reshape(-1, 3)
        lo, hi = p.min(axis=0), p.max(axis=0)
        self.off = np.array([(lo[0] + hi[0]) * 0.5, (lo[1] + hi[1]) * 0.5, lo[2]])
        if Pt.shape != sub.pos.shape or float(np.abs(Pt - self.off - sub.pos).max()) > 1e-2:
            raise ValueError("the model could not be rebuilt in its pose")
        self.fwd = MD._turn(np.array([0.0, -1.0, 0.0]), -sub.turn_deg)
        self.lat = MD._turn(np.array([1.0, 0.0, 0.0]), -sub.turn_deg)
        kids = {i: [] for i in range(mdl.nbones)}
        for i, b in enumerate(mdl.bones):
            if b.parent >= 0:
                kids[b.parent].append(i)
        self.kids = kids
        self.arms = []
        for i, b in enumerate(mdl.bones):
            if "clav" in b.name.lower() and kids[i] and kids[kids[i][0]]:
                up = kids[i][0]
                self.arms.append((up, kids[up][0]))
        if not self.arms:
            raise ValueError("no arms found in the skeleton")

    def _bw_for(self, label: str):
        if label == "rest":
            return self.mdl.rest_world()
        if " frame " in label:
            name, fr = label.rsplit(" frame ", 1)
            names = [s["label"] for s in self.mdl.sequences]
            if name in names:
                return self.mdl.pose(names.index(name), float(fr))
        raise ValueError("the pose %r cannot be rebuilt" % label)

    def _raw(self, bw):
        P, N = [], []
        for g in self.parts:
            arr = MD._tri_arrays(self.mdl, g, bw, self.skin, self.sizes)
            if arr is not None and arr[0] is not None and len(arr[0]):
                P.append(arr[0])
                N.append(arr[1])
        return np.concatenate(P), np.concatenate(N)

    def _subtree(self, b):
        out, todo = [], [b]
        while todo:
            x = todo.pop()
            out.append(x)
            todo += self.kids[x]
        return out

    def _turn_bones(self, bw, root, R):
        J = bw[root, :, 3].copy()
        for b in self._subtree(root):
            bw[b, :, :3] = R @ bw[b, :, :3]
            bw[b, :, 3] = R @ (bw[b, :, 3] - J) + J

    def positions(self, params):
        """params: (out, swing, elbow) degrees per arm. Returns (pos, nor) in the subject's working frame."""
        bw = self.base.copy()
        for (up, fore), (a, s, e) in zip(self.arms, params):
            self._turn_bones(bw, up, _rot(self.fwd, a) @ _rot(self.lat, s))
            if e:
                self._turn_bones(bw, fore, _rot(self.lat, e))
        P, N = self._raw(bw)
        P = MD._turn(P, self.sub.turn_deg) - self.off
        N = MD._turn(N, self.sub.turn_deg)
        N = N / np.maximum(np.linalg.norm(N, axis=2, keepdims=True), 1e-12)
        return P.astype(np.float32), N.astype(np.float32)

    def subject(self, params):
        P, N = self.positions(params)
        words = ", ".join("arm %d out %+.0f, swing %+.0f, elbow %+.0f" % ((i + 1,) + tuple(p)) for i, p in enumerate(params))
        s = dataclasses.replace(self.sub, pos=P, nor=N, notes=list(self.sub.notes) + ["arms turned for painting: " + words])
        s.preview = (P, N, self.sub.uv, self.sub.tex)
        return s


def search(poser: ArmPoser, mattes: list, fits: list, log=print):
    """The arm turns that make the outlines meet best (each view's fit kept as it is, without its bend). Returns (params, overlap
    before, overlap after)."""
    levels = []
    for m, f in zip(mattes, fits):
        k = WORK_H / float(m.shape[0])
        w = max(8, int(round(m.shape[1] * k)))
        small = I.resize(m.astype(np.float32), w, WORK_H) > 0.5
        levels.append((small, f.copy_rigid(), w, k))

    def score(params):
        P, _ = poser.positions(params)
        tot = 0.0
        for small, f, w, k in levels:
            sil = F.silhouette(P, f, w, WORK_H, k, with_warp=False)
            tot += F.iou(sil, small)
        return tot / len(levels)

    n = len(poser.arms)
    p = [[0.0, 0.0, 0.0] for _ in range(n)]
    best = score(p)
    first = best
    for step in STEPS:
        better = True
        while better:
            better = False
            for ai in range(n):
                for j in range(3):
                    for d in (step, -step):
                        q = [list(x) for x in p]
                        q[ai][j] = float(np.clip(q[ai][j] + d, -LIMIT, LIMIT))
                        s = score(q)
                        if s > best + 1e-4:
                            best, p, better = s, q, True
    log("arms: outline overlap %.3f -> %.3f (%s)" % (first, best, "; ".join("out %+.0f swing %+.0f elbow %+.0f" % tuple(x) for x in p)))
    return [tuple(x) for x in p], first, best


# ---- the views agreeing on the colours -------------------------------------------------------------------------------------
def agreement(sub, items, px: int = 320, keep: int = 15000) -> float:
    """How much the pictures disagree on the colours of the model's largest texture: for the texels two or more pictures see, the
    weighted spread of their colours (RMS, 0..255), lower is better. A part placed wrong in one picture (a hand landing on a
    sleeve's trim) gets another colour from each view, so this sees what an outline cannot. items: [(rgb, inner matte, fit)]."""
    from core import project as PR
    slots = [i for i, t in enumerate(sub.slots) if t.generate]
    if not slots:
        return 0.0
    slot = max(slots, key=lambda i: sub.slots[i].tris)
    fr = PR.fragments(sub, slot)
    n = len(fr.tid)
    if n > keep:
        idx = np.linspace(0, n - 1, keep).astype(np.int64)
        fr = PR.Frags(fr.slot, fr.width, fr.height, fr.tid[idx], fr.texel[idx], fr.P[idx], fr.N[idx], fr.count)
    cs, ws = [], []
    for rgb, mi, f in items:
        c, w = PR.project(fr, PR.depth_map(sub, f.angle, px), f, rgb, mi, sub.height)
        cs.append(c)
        ws.append(w)
    C = np.stack(cs)
    W = np.stack(ws)
    sw = W.sum(axis=0)
    two = (W > 0.02).sum(axis=0) >= 2
    if not two.any():
        return 0.0
    mean = (C * W[..., None]).sum(axis=0) / np.maximum(sw, 1e-9)[:, None]
    var = (W[..., None] * (C - mean) ** 2).sum(axis=0).sum(axis=1) / np.maximum(sw, 1e-9)
    return float(np.sqrt((var[two] * sw[two]).sum() / max(float(sw[two].sum()), 1e-9)))


def search_colour(poser: ArmPoser, items: list, mattes: list, fits: list, log=print, budget: int = 40):
    """The arm turns that make the pictures agree best on the colours (agreement), never at the cost of the outlines meeting
    (the mean outline overlap may not drop by more than 0.01). Returns (params, agreement before, after)."""
    levels = []
    for m, f in zip(mattes, fits):
        k = WORK_H / float(m.shape[0])
        w = max(8, int(round(m.shape[1] * k)))
        levels.append((I.resize(m.astype(np.float32), w, WORK_H) > 0.5, f.copy_rigid(), w, k))

    def outline(params):
        P, _ = poser.positions(params)
        return sum(F.iou(F.silhouette(P, f, w, WORK_H, k, with_warp=False), small) for small, f, w, k in levels) / len(levels)

    n = len(poser.arms)
    p = [[0.0, 0.0, 0.0] for _ in range(n)]
    floor = outline(p) - 0.01
    best = agreement(poser.sub, items)
    first = best
    evals = 1
    for step in (12.0, 6.0, 3.0):
        better = True
        while better and evals < budget:
            better = False
            for ai in range(n):
                for j in range(3):
                    for d in (step, -step):
                        if evals >= budget:
                            break
                        q = [list(x) for x in p]
                        q[ai][j] = float(np.clip(q[ai][j] + d, -LIMIT, LIMIT))
                        if outline(q) < floor:
                            continue
                        s = agreement(poser.subject(q), items)
                        evals += 1
                        if s < best * 0.995:
                            best, p, better = s, q, True
    log("arms by colour: the views disagree %.1f -> %.1f (%s; %d tries)"
        % (first, best, "; ".join("out %+.0f swing %+.0f elbow %+.0f" % tuple(x) for x in p), evals))
    return [tuple(x) for x in p], first, best

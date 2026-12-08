"""What the skeleton is, by its bones' names: which bone is an arm, a leg or the torso, the bones as segments (a bone to its
child), the joints (shoulders, elbows, wrists, hips, knees, ankles) and how thick the skeleton's own mesh is around its limbs.

Names are read the way 3ds Max Biped writes them, in English (Bip01 L UpperArm) or Italian (Bip01 SX Braccio superiore), the
form The Specialists' player models use. Fingers count as their hand.
ASCII only.
"""
from __future__ import annotations

import re

import numpy as np

ROLES = (("finger", r"dito|finger|thumb"), ("clavicle", r"clavic"), ("upperarm", r"upper ?arm|braccio superiore|\barm1\b"),
         ("forearm", r"fore ?arm|avambraccio|\barm2\b"), ("hand", r"\bhand\b|\bmano\b"), ("thigh", r"thigh|coscia|\bleg1\b"),
         ("calf", r"calf|polpaccio|\bleg2\b"), ("foot", r"\bfoot\b|piede"), ("toe", r"\btoe"), ("pelvis", r"pelvis|bacino"),
         ("spine", r"spine|dorso"), ("neck", r"neck|collo"), ("head", r"head|testa"))
KIND = {"clavicle": "shoulder", "upperarm": "arm", "forearm": "arm", "hand": "arm", "finger": "arm", "thigh": "leg", "calf": "leg",
        "foot": "leg", "toe": "leg", "pelvis": "torso", "spine": "torso", "neck": "torso", "head": "torso"}
JOINTS = (("shoulder", "upperarm", "forearm"), ("elbow", "forearm", "hand"), ("wrist", "hand", None),
          ("hip", "thigh", "calf"), ("knee", "calf", "foot"), ("ankle", "foot", None))


def role_of(name: str):
    """(role, side) of a bone by its name: role one of ROLES' words or None, side "L", "R" or None."""
    n = " " + name.lower().replace("_", " ") + " "
    role = next((r for r, pat in ROLES if re.search(pat, n)), None)
    side = None
    if re.search(r"\b(l|sx)\b|left|\bsx\d", n):
        side = "L"
    elif re.search(r"\b(r|dx)\b|right|\bdx\d", n):
        side = "R"
    return role, side


def seg_dist(P: np.ndarray, a: np.ndarray, b: np.ndarray):
    """Distances (n,) from points to the segment a-b, and where along it (0 at a, 1 at b). Big point sets go to the graphics
    card when there is one (mg/gpu.py)."""
    if len(P) > 200000:
        from mg import gpu
        if gpu.available():
            return gpu.seg_dist(P, a, b)
    ab = b - a
    L2 = float(ab @ ab)
    t = np.clip(((P - a) @ ab) / L2, 0.0, 1.0) if L2 > 1e-12 else np.zeros(len(P))
    return np.linalg.norm(P - (a + t[:, None] * ab), axis=1), t


class Skel:
    """The skeleton in one pose (bone matrices bw) with its own mesh in that pose (ref_tris (T, 3, 3), ref_bones (T, 3))."""

    def __init__(self, mdl, bw, ref_tris, ref_bones):
        self.mdl = mdl
        self.ref_tris, self.ref_bones = ref_tris, ref_bones
        nb = mdl.nbones
        self.names = [b.name for b in mdl.bones]
        self.parent = np.array([b.parent for b in mdl.bones])
        self.org = bw[:, :, 3].astype(np.float64)
        rs = [role_of(n) for n in self.names]
        self.role = [r for r, _ in rs]
        self.side = [s for _, s in rs]
        self.kind = [KIND.get(r, "torso") for r in self.role]
        # fingers belong to their hand
        self.carrier = np.arange(nb)
        for i in range(nb):
            j = i
            while self.role[j] in ("finger",) and self.parent[j] >= 0:
                j = self.parent[j]
            self.carrier[i] = j
        rp = ref_tris.reshape(-1, 3).astype(np.float64)
        rb = self.carrier[ref_bones.reshape(-1)]
        self.used = sorted(set(int(b) for b in np.unique(rb)))
        self.height = float(rp[:, 2].max() - rp[:, 2].min())
        self.ground = float(rp[:, 2].min())
        self.top = float(rp[:, 2].max())
        used = set(self.used)

        def used_below(b):
            out = []
            for c in range(nb):
                if self.parent[c] == b:
                    out += [c] if c in used else used_below(c)
            return out
        self.segments = []                       # (bone, a, b)
        for b in self.used:
            kids = [c for c in used_below(b) if self.carrier[c] == c]
            if kids:
                for c in kids:
                    self.segments.append((b, self.org[b], self.org[c]))
            else:
                mine = rp[rb == b]
                end = self.org[b] + 2.0 * (mine.mean(axis=0) - self.org[b]) if len(mine) else self.org[b] + [0.0, 0.0, 1.0]
                if self.role[b] == "head":
                    end = np.array([self.org[b][0], self.org[b][1], self.top])
                self.segments.append((b, self.org[b], end))
        self.seg_bone = np.array([s[0] for s in self.segments])
        # the limbs' radii on the skeleton's own mesh: the 90th percentile of its points' distance to their bone's segments
        self.radius = {}
        for kind in ("arm", "leg", "torso"):
            ds = []
            for b in self.used:
                if self.kind[b] != kind:
                    continue
                mine = rp[rb == b]
                if not len(mine):
                    continue
                d = np.min([seg_dist(mine, a, e)[0] for bb, a, e in self.segments if bb == b], axis=0)
                ds.append(d)
            self.radius[kind] = float(np.percentile(np.concatenate(ds), 90)) if ds else 0.05 * self.height
        self.find = {}
        for i in self.used:
            if self.role[i]:
                self.find.setdefault((self.role[i], self.side[i]), i)

    def bone(self, role, side=None):
        return self.find.get((role, side), self.find.get((role, None)))

    def joints(self) -> list:
        """[(name, side, place (3,), direction (3,), the limb's bones)] for each joint found."""
        out = []
        for side in ("L", "R"):
            for name, here, nxt in JOINTS:
                b = self.bone(here, side)
                if b is None:
                    continue
                segs = [(a, e) for bb, a, e in self.segments if bb == b]
                d = (segs[0][1] - segs[0][0]) if segs else np.array([0.0, 0.0, -1.0])
                p = self.parent[b]
                while p >= 0 and p not in self.used:
                    p = self.parent[p]
                if p >= 0:
                    d = d / max(np.linalg.norm(d), 1e-9) + (self.org[b] - self.org[p]) / max(np.linalg.norm(self.org[b] - self.org[p]), 1e-9)
                d = d / max(np.linalg.norm(d), 1e-9)
                limb = "arm" if self.kind[b] == "arm" else "leg"
                bones = [i for i in self.used if self.kind[i] == limb and self.side[i] == side]
                out.append((name, side, self.org[b].copy(), d, bones))
        return out

    def distances(self, P: np.ndarray):
        """(per bone distance (n, nbones; inf for bones with no segment), per segment along-ness (n, nsegs))."""
        D = np.full((len(P), len(self.names)), np.inf)
        T = np.zeros((len(P), len(self.segments)))
        for k, (b, a, e) in enumerate(self.segments):
            d, t = seg_dist(P, a, e)
            D[:, b] = np.minimum(D[:, b], d)
            T[:, k] = t
        return D, T

    def chain(self, kind: str, side: str) -> list:
        """The limb's segments in order from the body out: [(bone, a, b)]."""
        order = ("upperarm", "forearm", "hand") if kind == "arm" else ("thigh", "calf", "foot")
        out = []
        for r in order:
            b = self.bone(r, side)
            if b is not None:
                out += [s for s in self.segments if s[0] == b][:1]
        return out

    def torso_axis(self) -> list:
        return [s for s in self.segments if self.kind[s[0]] == "torso"]

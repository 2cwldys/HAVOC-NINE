"""What the donor's bones are, found from the skeleton itself rather than from their names.

A playermodel has a pelvis, a spine up to a neck and a head, two arms (clavicle, upper arm, forearm, hand) and two legs (thigh, calf,
foot). The donor marks the bones that matter by giving them hitboxes, so those are the candidates; their positions in the rest pose and
their parents say which is which. That is how the code also works for a donor other than gordon.

Frame: the donor's rest pose, Z up, the character facing -Y, his left on +X (checked on gordon: his left foot is at +X).
ASCII only.
"""
from __future__ import annotations

from dataclasses import dataclass, field

import numpy as np

from core.mdl_read import Mdl


@dataclass
class Roles:
    pelvis: int
    spine: list                       # pelvis to neck, bottom to top, hitbox bones only (pelvis excluded, neck included last)
    neck: int
    head: int
    arms: dict                        # "L"/"R" -> {"clav", "upper", "fore", "hand"}
    legs: dict                        # "L"/"R" -> {"thigh", "calf", "foot"}
    joints: dict = field(default_factory=dict)   # name -> (3,) rest world position
    height: float = 0.0
    notes: list = field(default_factory=list)

    def all_bones(self) -> list:
        out = [self.pelvis] + list(self.spine) + [self.head]
        for s in ("L", "R"):
            out += list(self.arms[s].values()) + list(self.legs[s].values())
        seen = []
        for b in out:
            if b not in seen:
                seen.append(b)
        return seen


def _tree_chain_down(mdl: Mdl, start: int, hit: set) -> list:
    """From a bone, the chain of hitbox-bearing descendants following the single hitbox child at each step."""
    chain = [start]
    cur = start
    while True:
        kids = [i for i, b in enumerate(mdl.bones) if b.parent == cur]
        # skip over bones without hitboxes to the next hitbox bone below
        found = []
        stack = list(kids)
        while stack:
            k = stack.pop()
            if k in hit:
                found.append(k)
            else:
                stack += [i for i, b in enumerate(mdl.bones) if b.parent == k]
        if len(found) != 1:
            break
        chain.append(found[0])
        cur = found[0]
    return chain


def classify(mdl: Mdl) -> Roles:
    hit = {hb["bone"] for hb in mdl.hitboxes}
    if not hit:
        raise ValueError("the donor has no hitboxes, so there is no way to tell which bones are the body")
    rest = mdl.rest_world()
    pos = rest[:, :, 3]

    def hit_parent(i):
        p = mdl.bones[i].parent
        while p >= 0 and p not in hit:
            p = mdl.bones[p].parent
        return p

    hkids = {i: [] for i in hit}
    roots = []
    for i in hit:
        p = hit_parent(i)
        if p < 0:
            roots.append(i)
        else:
            hkids[p].append(i)
    # the pelvis: the top of the hitbox tree, or the hitbox bone with the most hitbox children when several roots exist
    pelvis = max(roots, key=lambda i: len(hkids[i])) if roots else max(hit, key=lambda i: len(hkids[i]))
    notes = []
    kids = hkids[pelvis]
    # legs go down, the spine goes up
    legs_top = sorted([k for k in kids if pos[k][2] < pos[pelvis][2] + 1.0], key=lambda k: -pos[k][0])
    ups = [k for k in kids if k not in legs_top]
    if len(legs_top) != 2 or len(ups) != 1:
        raise ValueError("expected a pelvis with two legs and one spine, found %d legs and %d spines" % (len(legs_top), len(ups)))
    legs = {}
    for side, top in zip(("L", "R"), legs_top):          # +X is his left
        ch = _tree_chain_down(mdl, top, hit)
        if len(ch) < 3:
            raise ValueError("a leg has %d hitbox bones, need thigh, calf and foot" % len(ch))
        legs[side] = {"thigh": ch[0], "calf": ch[1], "foot": ch[2]}
    spine = []
    cur = ups[0]
    while True:
        spine.append(cur)
        k = hkids[cur]
        if len(k) >= 2:
            break
        if len(k) == 0:
            raise ValueError("the spine never reaches a neck with two arms")
        cur = k[0]
    neck = spine[-1]
    cand = hkids[neck]
    heads = [k for k in cand if abs(pos[k][0] - pos[neck][0]) <= 1.5 and pos[k][2] > pos[neck][2]]
    arm_tops = [k for k in cand if k not in heads]
    if len(heads) != 1 or len(arm_tops) != 2:
        raise ValueError("expected a neck with a head and two clavicles, found %d and %d" % (len(heads), len(arm_tops)))
    head = heads[0]
    arm_tops.sort(key=lambda k: -pos[k][0])
    arms = {}
    for side, top in zip(("L", "R"), arm_tops):
        ch = _tree_chain_down(mdl, top, hit)
        if len(ch) < 4:
            raise ValueError("an arm has %d hitbox bones, need clavicle, upper arm, forearm and hand" % len(ch))
        arms[side] = {"clav": ch[0], "upper": ch[1], "fore": ch[2], "hand": ch[3]}
    r = Roles(pelvis, spine, neck, head, arms, legs, notes=notes)
    # joints in world space, plus the points the limbs end at (the end of a chain is its last bone's own origin plus a step)
    j = {"pelvis": pos[pelvis], "neck": pos[neck], "head": pos[head]}
    for s in ("L", "R"):
        for k, b in arms[s].items():
            j["%s_%s" % (s, k)] = pos[b]
        for k, b in legs[s].items():
            j["%s_%s" % (s, k)] = pos[b]
    for n, b in enumerate(spine):
        j["spine%d" % n] = pos[b]
    r.joints = {k: np.array(v, dtype=np.float64) for k, v in j.items()}
    return r


def donor_height(mdl: Mdl) -> tuple:
    """(z_min, z_max, y_min, y_max, x_min, x_max) of the donor's own mesh in the rest pose."""
    g = mdl.geometry()
    wv, _ = mdl.world_vertices(g, mdl.rest_world())
    return tuple(float(v) for v in (wv[:, 2].min(), wv[:, 2].max(), wv[:, 1].min(), wv[:, 1].max(), wv[:, 0].min(), wv[:, 0].max()))

"""A donor weapon model (v_, p_ or w_): which of its triangles are the weapon, which bone holds it, where its muzzle is.

The donor supplies the skeleton, the animations, the sound and flash events and (for a v_ model) the arms. The new weapon replaces
the donor's weapon triangles and rides the donor's weapon bone, so every animation of the donor moves it.

  v_  arms rig of ~36 bones; the weapon hangs on one bone of the right hand (mk23, ak, katana ...) with its own sub-bones
      (magazine, slide, bolt ...). Arms are told from weapon by the picture name ("arms").
  p_  the player's third person weapon: 11 bones, the whole mesh sits on the hand bone.
  w_  the dropped weapon: one bone, the whole mesh.
ASCII only.
"""
from __future__ import annotations

import os
import re

import numpy as np

from . import mdl_parts as MP
from .mdl_read import Mdl

KINDS = ("v", "p", "w")
ARMS = re.compile(r"arms|hand|glove|skin", re.I)


def kind_of(mdl: Mdl, path: str = "") -> str:
    base = os.path.basename(path).lower()
    for k in KINDS:
        if base.startswith(k + "_"):
            return k
    n = mdl.nbones
    return "w" if n == 1 else "p" if n <= 16 else "v"


def frame_of(points: np.ndarray, weights: np.ndarray | None = None):
    """(barrel, up, side) unit vectors of a weapon-shaped point cloud: the long axis with its thin end as the muzzle, the height axis
    pointing away from the heavy tail (grip and magazine hang down), the third axis completing a right handed set."""
    pts = np.asarray(points, dtype=np.float64)
    w = np.ones(len(pts)) if weights is None else np.asarray(weights, dtype=np.float64)
    c = (pts * w[:, None]).sum(0) / w.sum()
    q = pts - c
    cov = (q * w[:, None]).T @ q / w.sum()
    ev, evec = np.linalg.eigh(cov)
    order = np.argsort(ev)[::-1]
    e0 = evec[:, order[0]]
    # muzzle end: the end with the smaller spread across the barrel
    t = q @ e0
    lo, hi = np.percentile(t, 12), np.percentile(t, 88)
    def spread(m):
        if m.sum() < 4:
            return 1e9
        r = q[m] - q[m].mean(0)
        r = r - np.outer(r @ e0, e0)
        return float(np.sqrt((r ** 2).sum(1).mean()))
    if spread(t >= hi) > spread(t <= lo):
        e0 = -e0
        t = -t
    # up: of the two remaining axes the taller one; the heavy tail points down
    a, b = evec[:, order[1]], evec[:, order[2]]
    ext_a = np.ptp(q @ a)
    ext_b = np.ptp(q @ b)
    up = a if ext_a >= ext_b else b
    h = q @ up
    sd = h.std()
    skew = float(((h / sd) ** 3 * w).sum() / w.sum()) if sd > 1e-9 else 0.0
    if skew > 0:
        up = -up
    up = up - e0 * (up @ e0)
    up /= np.linalg.norm(up)
    side = np.cross(up, e0)          # Z x X = Y: left, as in the engine frame
    return e0, up, side


def _snap(barrel, up, degrees: float = 30.0):
    """The donor frame turned onto the nearest world axes when it is within a few degrees of them (a pistol's PCA leans)."""
    def axis(v):
        k = int(np.argmax(np.abs(v)))
        a = np.zeros(3)
        a[k] = np.sign(v[k])
        return a
    b, u = axis(barrel), axis(up)
    if abs(np.dot(b, barrel)) < np.cos(np.radians(degrees)) or abs(np.dot(u, up)) < np.cos(np.radians(degrees)) or abs(np.dot(b, u)) > 0.5:
        return barrel, up, np.cross(up, barrel)
    return b, u, np.cross(u, b)


def area_weights(pos, faces):
    a = pos[faces[:, 1]] - pos[faces[:, 0]]
    b = pos[faces[:, 2]] - pos[faces[:, 0]]
    return 0.5 * np.linalg.norm(np.cross(a, b), axis=1)


class Donor:
    def __init__(self, path: str):
        self.path = path
        self.name = os.path.splitext(os.path.basename(path))[0]
        self.mdl = Mdl.load(path)
        self.kind = kind_of(self.mdl, path)
        self.parts = MP.read_parts(self.mdl)
        m = self.mdl
        self.bones = [(b.name, b.parent) for b in m.bones]
        self.children = {i: [] for i in range(-1, len(m.bones))}
        for i, b in enumerate(m.bones):
            self.children[b.parent].append(i)
        # textures that belong to the arms
        self.arm_tex = {i for i, t in enumerate(self.parts.textures) if self.kind == "v" and ARMS.search(t.name)}
        self.sequences = [(s.get("label") or "sequence %d" % i) for i, s in enumerate(m.sequences)]
        self.ref_world = None       # (nb, 3, 4) matrices that replace the first pose (a p_ model carried by a player's hand)
        self._find_weapon()

    # ---- weapon selection ------------------------------------------------------------------------------------------
    def tex_of(self, skinref):
        sk = self.parts.skin
        return int(sk[0][skinref]) if sk is not None and sk.size else skinref

    def is_weapon_mesh(self, mesh) -> bool:
        return self.kind != "v" or self.tex_of(mesh.skinref) not in self.arm_tex

    def _find_weapon(self):
        used = set()
        main = self.parts.bodies[0].models
        for mo in main:
            for me in mo.meshes:
                if self.is_weapon_mesh(me) and len(me.tris):
                    used.update(int(b) for b in mo.vbone[np.unique(me.tris[:, :, 0])])
        if not used:
            used = {0}
        # the lowest bone that is an ancestor of every used bone (or one of them)
        def chain(b):
            out = []
            while b >= 0:
                out.append(b)
                b = self.bones[b][1]
            return out[::-1]
        common = None
        for b in used:
            c = chain(b)
            if common is None:
                common = c
            else:
                k = 0
                while k < min(len(common), len(c)) and common[k] == c[k]:
                    k += 1
                common = common[:k]
        root = common[-1] if common else 0
        if self.kind == "v" and len(used) > 1:
            # the weapon bone is the ancestor of the weapon's bones, never an arm bone: pick the shallowest used bone
            shallow = min(used, key=lambda b: len(chain(b)))
            if shallow in used and root not in used:
                root = shallow
        self.weapon_bone = int(root)
        sub = []
        def walk(b):
            sub.append(b)
            for k in self.children[b]:
                walk(k)
        walk(self.weapon_bone)
        self.weapon_bones = sub
        self.used_bones = sorted(used)

    # ---- poses -----------------------------------------------------------------------------------------------------
    def rest(self) -> np.ndarray:
        """The pose everything is measured in: the first pose, or the reference pose when a player carries this model."""
        return self.ref_world if self.ref_world is not None else self.mdl.pose(0, 0)

    def attach_player(self, player: Mdl, seq: int = 0, frame: float = 0.0):
        """Poses this skeleton by a player model's bones of the same names (the engine does the same with a p_ model)."""
        pw = player.pose(seq, frame)
        names = {b.name: i for i, b in enumerate(player.bones)}
        ref = self.mdl.pose(0, 0).copy()
        for i, (n, _) in enumerate(self.bones):
            j = names.get(n)
            if j is not None:
                ref[i] = pw[j]
        self.ref_world = ref

    def clear_player(self):
        self.ref_world = None

    def world(self, seq: int = 0, frame: float = 0.0, blend: float = 0.0) -> np.ndarray:
        return self.mdl.pose(seq, frame, blend)

    def weapon_points(self, seq: int = 0, frame: float = 0.0):
        """World positions of the donor weapon's vertices at a pose, and the faces (indices into them) with their areas."""
        w = self.rest() if (seq == 0 and frame == 0.0) else self.world(seq, frame)
        P, Fc = [], []
        base = 0
        mo = self.parts.bodies[0].models[0]
        wv = np.einsum("nab,nb->na", w[mo.vbone][:, :, :3], mo.verts.astype(np.float64)) + w[mo.vbone][:, :, 3]
        for me in mo.meshes:
            if self.is_weapon_mesh(me) and len(me.tris):
                Fc.append(me.tris[:, :, 0])
        faces = np.concatenate(Fc) if Fc else np.zeros((0, 3), dtype=np.int64)
        return wv, faces

    def weapon_frame(self):
        """(centroid, barrel, up, side, length, muzzle) of the donor weapon at its first pose."""
        wv, faces = self.weapon_points()
        used = np.unique(faces)
        pts = wv[used]
        aw = area_weights(wv, faces)
        # per used vertex weight: a third of the area of its faces
        wt = np.zeros(len(wv))
        for k in range(3):
            np.add.at(wt, faces[:, k], aw / 3.0)
        weights = wt[used]
        barrel, up, side = frame_of(pts, weights)
        barrel, up, side = _snap(barrel, up)
        c = (pts * weights[:, None]).sum(0) / weights.sum()
        t = (pts - c) @ barrel
        length = float(t.max() - t.min())
        muzzle = self.muzzle_world()
        if muzzle is None:
            tip = pts[np.argmax(t)]
            muzzle = tip
        return c, barrel, up, side, length, np.asarray(muzzle, dtype=np.float64)

    def grip_point(self) -> np.ndarray:
        """Where the trigger hand holds the donor weapon, in the donor's frame: the weapon points closest to the hand (the arms of a v_
        model, the hand bone of a p_ model; the lower rear of a w_ model), and for a long weapon only those toward the stock."""
        wv, faces = self.weapon_points()
        used = np.unique(faces)
        W = wv[used]
        c, barrel, up, side, length, muzzle = self.weapon_frame()
        toward = muzzle - c
        toward = toward / max(1e-9, float(np.linalg.norm(toward)))
        if self.kind == "v":
            mo = self.parts.bodies[0].models[0]
            arm = np.unique(np.concatenate([me.tris[:, :, 0].ravel() for me in mo.meshes if not self.is_weapon_mesh(me) and len(me.tris)] or [np.zeros(0, dtype=np.int64)]))
            if len(arm) == 0:
                d = np.zeros(len(W))
            else:
                A = wv[arm]
                d = np.sqrt(((W[:, None, :] - A[None, :, :]) ** 2).sum(-1)).min(axis=1)
        elif self.kind == "p":
            d = np.linalg.norm(W - self.rest()[self.weapon_bone][:, 3], axis=1)
        else:
            d = (W - c) @ up + 0.5 * ((W - c) @ toward)
        k = max(12, int(len(W) * 0.12))
        near = W[np.argsort(d)[:k]]
        t = (near - c) @ toward
        span = float(t.max() - t.min())
        if length > 20.0 and span > 0.25 * length:
            near = near[t <= t.min() + 0.35 * span]
        return near.mean(axis=0)

    def attachments(self):
        return list(getattr(self.mdl, "attachments", []))

    def muzzle_world(self):
        att = self.attachments()
        if self.kind != "v" or not att:
            return None
        w = self.rest()
        a = att[0]
        return w[a["bone"]][:, :3] @ np.asarray(a["org"], dtype=np.float64) + w[a["bone"]][:, 3]

    def donor_weapon_stats(self):
        c, barrel, up, side, length, muzzle = self.weapon_frame()
        return {"centroid": c, "barrel": barrel, "up": up, "side": side, "length": length, "muzzle": muzzle}


def find_family(path: str):
    """The v_/p_/w_ files of one weapon that sit next to a given one: {'v': path, 'p': path, 'w': path} (only those found)."""
    folder, base = os.path.split(path)
    stem = os.path.splitext(base)[0]
    core = stem[2:] if re.match(r"^[vpw]_", stem) else stem
    out = {}
    for k in KINDS:
        p = os.path.join(folder, "%s_%s.mdl" % (k, core))
        if os.path.isfile(p):
            out[k] = p
    return out


def bundled_families(model_dir: str):
    """{family name: {'v': path, ...}} for every weapon found in a folder."""
    fams = {}
    if not os.path.isdir(model_dir):
        return fams
    for n in sorted(os.listdir(model_dir)):
        m = re.match(r"^([vpw])_(.+)\.mdl$", n, re.I)
        if m:
            fams.setdefault(m.group(2), {})[m.group(1).lower()] = os.path.join(model_dir, n)
    return fams


def best_player_sequence(player_mdl, donor) -> int:
    """The player sequence that holds this kind of weapon: a sword or knife donor gets that player's own idle for it, a pair of pistols the akimbo aim,
    a short weapon the one handed aim, a long one the two handed aim. Falls back to the player's sequence 0 when it has none of those names."""
    labels = [(s["label"] or "").lower() for s in player_mdl.sequences]
    base = os.path.basename(donor.path).lower()
    if "katana" in base:
        want = ["katana_idle"]
    elif "knife" in base:
        want = ["knife_idle"]
    elif any(t in base for t in ("akimbo", "berettas", "gold", "_ak.")):
        want = ["aim_akimbo", "idle_akimbo"]
    else:
        length = donor.weapon_frame()[4]
        want = ["aim_twohanded", "idle_twohanded"] if length > 20.0 else ["aim_onehanded", "idle_onehanded"]
    for w in want:
        if w in labels:
            return labels.index(w)
    return 0

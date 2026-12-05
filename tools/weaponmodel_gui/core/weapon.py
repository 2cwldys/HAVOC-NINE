"""The new weapon: loaded, cut down to a variant's budget, fitted onto a donor and placed.

A Placement is what the editor changes: it sits on top of an automatic fit. The fit lines the weapon's own frame (barrel, up, side;
found by core.donor.frame_of) up with the donor weapon's frame, scales it to the donor weapon's length and puts its centre where the
donor weapon's centre was. The placement then turns, moves and scales it in the donor's world at the donor's first pose, which is the
frame the editor draws in. ASCII only.
"""
from __future__ import annotations

import math
from dataclasses import dataclass, field

import numpy as np

from . import decimate, topo
from .donor import Donor, area_weights, frame_of
from .importers import load_model

BUDGET = {"v": 2400, "p": 1000, "w": 1200}      # triangles
TEXSIZE = {"v": 512, "p": 256, "w": 256}


def rot_axis(axis, deg):
    a = np.asarray(axis, dtype=np.float64)
    a = a / np.linalg.norm(a)
    t = math.radians(deg)
    c, s = math.cos(t), math.sin(t)
    x, y, z = a
    return np.array([[c + x * x * (1 - c), x * y * (1 - c) - z * s, x * z * (1 - c) + y * s],
                     [y * x * (1 - c) + z * s, c + y * y * (1 - c), y * z * (1 - c) - x * s],
                     [z * x * (1 - c) - y * s, z * y * (1 - c) + x * s, c + z * z * (1 - c)]])


def euler_from_matrix(R):
    """Degrees about X, Y, Z (applied in that order) that give the rotation R."""
    sy = -R[2, 0]
    y = math.asin(max(-1.0, min(1.0, sy)))
    if abs(sy) < 0.99999:
        x = math.atan2(R[2, 1], R[2, 2])
        z = math.atan2(R[1, 0], R[0, 0])
    else:
        x = math.atan2(-R[1, 2], R[1, 1])
        z = 0.0
    return (math.degrees(x), math.degrees(y), math.degrees(z))


def euler_xyz(deg):
    """Rotation about world X, then Y, then Z (degrees)."""
    return rot_axis((0, 0, 1), deg[2]) @ rot_axis((0, 1, 0), deg[1]) @ rot_axis((1, 0, 0), deg[0])


@dataclass
class Placement:
    flip_barrel: bool = False        # muzzle toward the other end
    flip_up: bool = False            # upside down
    roll: int = 0                    # quarter turns about the barrel
    rot: tuple = (0.0, 0.0, 0.0)     # extra degrees about world X, Y, Z through the weapon's centre
    off: tuple = (0.0, 0.0, 0.0)     # extra move in world units
    scale: float = 1.0               # extra scale on top of the fit
    muzzle: tuple | None = None      # explicit muzzle point in the weapon's own source coordinates, None = automatic

    def copy(self):
        return Placement(self.flip_barrel, self.flip_up, self.roll, tuple(self.rot), tuple(self.off), self.scale, self.muzzle)


@dataclass
class Fit:
    scale: float
    R0: np.ndarray                   # source frame to donor frame
    c_src: np.ndarray                # source centre
    c_don: np.ndarray                # donor centre
    barrel_d: np.ndarray
    up_d: np.ndarray
    muzzle_src: np.ndarray           # automatic muzzle, source coordinates


class Weapon:
    def __init__(self, path: str, texture_path: str | None = None, name: str | None = None):
        self.path = path
        self.src = load_model(path, texture_path)
        self.name = name or self.src.name or "weapon"
        self.notes = list(self.src.notes)
        pos, faces = self.src.pos, self.src.faces
        aw = area_weights(pos, faces)
        wt = np.zeros(len(pos))
        for k in range(3):
            np.add.at(wt, faces[:, k], aw / 3.0)
        used = np.unique(faces)
        self.centroid = (pos[used] * wt[used, None]).sum(0) / wt[used].sum()
        self.barrel, self.up, self.side = frame_of(pos[used], wt[used])
        t = (pos[used] - self.centroid) @ self.barrel
        self.length = float(t.max() - t.min())
        # automatic muzzle: the middle of the points at the muzzle end
        tip = pos[used][t >= t.max() - 0.04 * self.length]
        self.muzzle_auto = tip.mean(0)
        self.reduced = {}                # (variant, target) -> (pos, uv, faces)

    # ---- budgets ---------------------------------------------------------------------------------------------------
    def reduce(self, target: int, progress=None):
        key = int(target)
        if key in self.reduced:
            return self.reduced[key]
        p, u, f = self.src.pos, self.src.uv, self.src.faces
        if len(f) > 30000:
            p, u, f = decimate.quick_reduce(p, u, f, 30000)
        if len(f) > target:
            p, u, f = decimate.decimate(p, u, f, key, progress)
        self.reduced[key] = (np.asarray(p, dtype=np.float64), np.asarray(u, dtype=np.float64), np.asarray(f, dtype=np.int64))
        return self.reduced[key]

    def islands(self, target: int):
        """Connected pieces of the reduced mesh, as lists of face indices (connected through shared positions)."""
        p, u, f = self.reduce(target)
        wid, wpos = topo.weld(p, 1e-4)
        return topo.components(wid[f], len(wpos))

    # ---- fitting ---------------------------------------------------------------------------------------------------
    def fit(self, donor: Donor) -> Fit:
        c_d, barrel_d, up_d, side_d, length_d, _ = donor.weapon_frame()
        A = np.stack([self.barrel, self.up, self.side], 1)          # columns
        B = np.stack([barrel_d, up_d, side_d], 1)
        R0 = B @ A.T
        return Fit(length_d / max(self.length, 1e-9), R0, self.centroid.copy(), np.asarray(c_d), barrel_d, up_d, self.muzzle_auto.copy())

    def matrix(self, fit: Fit, pl: Placement):
        """(R, t): x_world = R @ (x_src - c_src) + t, with the scale folded into R."""
        R = fit.R0.copy()
        if pl.flip_barrel:
            R = rot_axis(fit.up_d, 180.0) @ R
        if pl.flip_up:
            R = rot_axis(fit.barrel_d, 180.0) @ R
        if pl.roll:
            R = rot_axis(fit.barrel_d, 90.0 * pl.roll) @ R
        R = euler_xyz(pl.rot) @ R
        R = R * (fit.scale * pl.scale)
        t = fit.c_don + np.asarray(pl.off, dtype=np.float64)
        return R, t

    def to_world(self, pts, fit: Fit, pl: Placement):
        R, t = self.matrix(fit, pl)
        return (np.asarray(pts, dtype=np.float64) - fit.c_src) @ R.T + t

    def muzzle_world(self, fit: Fit, pl: Placement):
        m = np.asarray(pl.muzzle if pl.muzzle is not None else fit.muzzle_src, dtype=np.float64)
        return self.to_world(m[None], fit, pl)[0]


def smooth_normals(pos, faces, uvless_key=None, cos_limit: float = 0.72):
    """One normal per triangle corner: the average of the faces around the same position that bend away by less than ~44 degrees.
    pos (n, 3), faces (m, 3) -> (m, 3, 3). Counter-clockwise outward input."""
    a = pos[faces[:, 1]] - pos[faces[:, 0]]
    b = pos[faces[:, 2]] - pos[faces[:, 0]]
    fn = np.cross(a, b)
    ar = np.linalg.norm(fn, axis=1)
    fu = fn / np.maximum(ar, 1e-12)[:, None]
    wid, wpos = topo.weld(pos, 1e-4)
    wf = wid[faces]
    # faces around each welded position
    order = np.argsort(wf.reshape(-1), kind="stable")
    flat = wf.reshape(-1)[order]
    owner = (order // 3)
    starts = np.searchsorted(flat, np.arange(len(wpos) + 1))
    out = np.zeros((len(faces), 3, 3))
    for v in range(len(wpos)):
        fs = owner[starts[v]:starts[v + 1]]
        if len(fs) == 0:
            continue
        n = fu[fs]
        dots = n @ n.T
        w = ar[fs]
        acc = (dots > cos_limit) * w[None, :]
        res = acc @ n
        nr = np.linalg.norm(res, axis=1, keepdims=True)
        res = np.where(nr > 1e-12, res / np.maximum(nr, 1e-12), n)
        # write back to the corners of those faces that sit on this position
        for k, f in enumerate(fs):
            c = np.where(wf[f] == v)[0]
            for ci in c:
                out[f, ci] = res[k]
    return out

"""What the editor draws: the donor (arms and all) with its own weapon taken off, the new weapon in the place the Placement gives it,
carried by the weapon bone through every animation, and a ghost of the donor weapon to line it up against. ASCII only."""
from __future__ import annotations

import numpy as np
from PIL import Image

from core import render as R
from core.donor import Donor, best_player_sequence  # noqa: F401
from core.mdl_read import Geometry, Submesh
from core.weapon import Fit, Placement, Weapon, smooth_normals

PREVIEW_TRIS = 1600
SELECT_COLOR = np.array([255, 140, 30], dtype=np.float64)


def tex_array(img: Image.Image, size: int = 256) -> np.ndarray:
    return np.asarray(img.convert("RGB").resize((size, size), Image.LANCZOS))


class DonorView:
    """The donor drawn in a pose, with or without its weapon."""

    def __init__(self, donor: Donor):
        self.d = donor
        m = donor.mdl
        self.g = m.geometry()
        self.textures = [t.rgb() for t in m.textures]
        self.weapon_meshes = [me for me in self.g.meshes if donor.is_weapon_mesh(Submesh_like(donor, me))]
        self.other_meshes = [me for me in self.g.meshes if not donor.is_weapon_mesh(Submesh_like(donor, me))]

    def layer(self, pose, weapon: bool, alpha: float = 1.0, bone_colors: bool = False):
        meshes = self.weapon_meshes if weapon else self.other_meshes
        if not meshes:
            return None
        g = Geometry(self.g.verts, self.g.vbone, self.g.norms, self.g.nbone, list(meshes))
        ly = R.to_layer(self.d.mdl, g, pose, bone_colors)
        ly.alpha = alpha
        return ly


class Submesh_like:
    """donor.is_weapon_mesh wants an object with a skinref."""

    def __init__(self, donor, me):
        self.skinref = me.skinref


class WeaponView:
    """The new weapon's reduced mesh, ready to be drawn at a placement and carried by bones."""

    def __init__(self, weapon: Weapon, tris: int = PREVIEW_TRIS):
        self.w = weapon
        self.tris = tris
        p, u, f = weapon.reduce(tris)
        self.pos, self.uv, self.faces = p, u, f
        self.tex = tex_array(weapon.src.texture)
        self.normals = smooth_normals(p, f)                 # (m, 3, 3) in source frame
        self.islands = weapon.islands(tris)
        self.face_island = np.zeros(len(f), dtype=np.int32)
        for k, fs in enumerate(self.islands):
            self.face_island[fs] = k

    def layers(self, fit: Fit, pl: Placement, donor: Donor, pose, pose0, assign: dict, selected: int | None = None):
        R0, t0 = self.w.matrix(fit, pl)
        world0 = (self.pos - fit.c_src) @ R0.T + t0
        s = float(np.cbrt(abs(np.linalg.det(R0))))
        n0 = self.normals @ (R0 / max(s, 1e-12)).T
        bone_face = np.full(len(self.faces), donor.weapon_bone, dtype=np.int32)
        for k, b in assign.items():
            if k < len(self.islands):
                bone_face[self.islands[k]] = int(b)
        P = world0[self.faces]
        N = n0
        # carry each face by its bone: pose[b] * inverse(pose0[b])
        out_p = P.copy()
        out_n = N.copy()
        for b in np.unique(bone_face):
            sel = bone_face == b
            A = pose[b][:, :3]
            A0 = pose0[b][:, :3]
            M = A @ A0.T
            tr = pose[b][:, 3] - M @ pose0[b][:, 3]
            out_p[sel] = P[sel] @ M.T + tr
            out_n[sel] = N[sel] @ M.T
        uvf = self.uv[self.faces]
        layers = []
        main = np.ones(len(self.faces), dtype=bool) if selected is None else self.face_island != selected
        if main.any():
            ly = R.Layer(out_p[main], out_n[main], uvf[main], np.zeros(int(main.sum()), dtype=np.int32))
            layers.append(ly)
        if selected is not None:
            sm = ~main
            if sm.any():
                ly = R.Layer(out_p[sm], out_n[sm], uvf[sm], np.zeros(int(sm.sum()), dtype=np.int32))
                ly.vcol = np.broadcast_to(SELECT_COLOR, (int(sm.sum()), 3, 3)).copy()
                layers.append(ly)
        return layers, out_p

    def bounds(self, fit: Fit, pl: Placement):
        return self.w.to_world(self.pos, fit, pl)


def axis_lines(origin, barrel, up, length):
    o = np.asarray(origin, dtype=np.float64)
    return [(o, o + barrel * length), (o, o + up * length * 0.5)]


class PlayerView:
    """A player model drawn in a pose; it carries a p_ weapon by the bones the two share."""

    def __init__(self, mdl):
        self.m = mdl
        self.g = mdl.geometry()
        self.textures = [t.rgb() for t in mdl.textures]

    def layer(self, pose, alpha: float = 1.0):
        ly = R.to_layer(self.m, self.g, pose)
        ly.alpha = alpha
        return ly


def mapped_pose(skeleton_mdl, player_mdl, player_pose):
    """Matrices for skeleton_mdl's bones: the player's pose for every bone of the same name, its own first pose for the rest."""
    names = {b.name: i for i, b in enumerate(player_mdl.bones)}
    out = skeleton_mdl.pose(0, 0).copy()
    for i, b in enumerate(skeleton_mdl.bones):
        j = names.get(b.name)
        if j is not None:
            out[i] = player_pose[j]
    return out


def carry(now, rest, bone, pt):
    """A point fixed to a bone in the rest pose, carried to the pose `now`."""
    A = now[bone][:, :3] @ rest[bone][:, :3].T
    t = now[bone][:, 3] - A @ rest[bone][:, 3]
    return A @ np.asarray(pt) + t

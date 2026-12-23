"""NAME.blend from the carve path's own result: the made mesh (the pictures' shape, after the self-repair) with the skeleton as an
armature and one vertex group a bone, every point wholly on the bone the self-repair gave it. Nothing is changed: the .blend
is for hand fixes (a live Blender, the Blender MCP), then h9modelgen finish NAME.blend takes the mesh and weights back. Every place has
one point (the texture's seams part the made mesh's points; parted, a fix by hand would tear it open there).
ASCII only.
"""
from __future__ import annotations

import json
import os

import numpy as np

from mg import blbody as BB
from mg import rig as RG


def whole(made, bound):
    """(the first of the made mesh's points at every place, its triangles over those places, each made point's place or -1). Left out:
    flat scraps, the same three points from both sides (Blender keeps one of the two, and leaves a hole), and what only they stand on."""
    wid, first, _ = RG.welded(bound.pos, made.faces)
    f = wid[made.faces]
    f = f[(f[:, 0] != f[:, 1]) & (f[:, 1] != f[:, 2]) & (f[:, 0] != f[:, 2])]
    _, at, n = np.unique(np.sort(f, axis=1), axis=0, return_inverse=True, return_counts=True)
    f = f[n[at.reshape(-1)] == 1]
    used = np.unique(f)
    new = np.full(len(first), -1, dtype=np.int64)
    new[used] = np.arange(len(used))
    return first[used], new[f], new[wid]


def export(made, bound, mdl, out: str, name: str, blender: str | None = None, log=print) -> str:
    pf = bound.fit
    work = os.path.join(out, name + "_blender")
    os.makedirs(work, exist_ok=True)
    nb = len(mdl.bones)
    first, faces, _ = whole(made, bound)
    W = np.zeros((len(first), nb), dtype=np.float32)
    W[np.arange(len(first)), np.asarray(bound.bone, dtype=np.int64)[first]] = 1.0
    src = os.path.join(work, "body.npz")
    np.savez(src, pos=made.pos[first], paint=made.pos[first], quads=faces, head=np.zeros(len(first)), weights=W)
    blend = os.path.join(out, name + ".blend")
    job = {"mode": "build", "npz": src, "out": os.path.join(work, "bound.npz"), "blend": blend,
           "triangles": int(len(made.faces)), "bones": BB._bones(mdl, pf), "weights": "makehuman", "fill_holes": False, "outward": False}
    with open(os.path.join(work, "frame.json"), "w", encoding="ascii") as f:
        json.dump({"xf": pf.xf, "pose": pf.spec, "skeleton_bones": nb, "base": "carve"}, f)
    BB._finish(job, work, blender, log)
    return blend

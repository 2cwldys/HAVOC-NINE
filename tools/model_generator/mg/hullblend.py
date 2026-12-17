"""NAME.blend from the carve path's own result: the made mesh (the pictures' shape, after the self-repair) with the skeleton as an
armature and one vertex group a bone, every point wholly on the bone the self-repair gave it. Nothing is changed: the .blend
is for hand fixes (a live Blender, the Blender MCP), then h9modelgen finish NAME.blend takes the mesh and weights back.
ASCII only.
"""
from __future__ import annotations

import json
import os

import numpy as np

from mg import blbody as BB


def export(made, bound, mdl, out: str, name: str, blender: str | None = None, log=print) -> str:
    pf = bound.fit
    work = os.path.join(out, name + "_blender")
    os.makedirs(work, exist_ok=True)
    nb = len(mdl.bones)
    W = np.zeros((len(made.pos), nb), dtype=np.float32)
    W[np.arange(len(made.pos)), np.asarray(bound.bone, dtype=np.int64)] = 1.0
    src = os.path.join(work, "body.npz")
    np.savez(src, pos=made.pos, paint=made.pos, quads=made.faces, head=np.zeros(len(made.pos)), weights=W)
    blend = os.path.join(out, name + ".blend")
    job = {"mode": "build", "npz": src, "out": os.path.join(work, "bound.npz"), "blend": blend,
           "triangles": int(len(made.faces)), "bones": BB._bones(mdl, pf), "weights": "makehuman", "fill_holes": False}
    with open(os.path.join(work, "frame.json"), "w", encoding="ascii") as f:
        json.dump({"xf": pf.xf, "pose": pf.spec, "skeleton_bones": nb, "base": "carve"}, f)
    BB._finish(job, work, blender, log)
    return blend

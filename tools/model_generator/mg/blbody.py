"""--shape blender: the base body fitted to the pictures (mg/basefit.py), then in Blender (mg/bl/finish.py) bound to the skeleton
with automatic weights and cut down to the triangle budget, then laid out and painted from the pictures as every make is
(mesh.py), bound as rig.Bound for SMAK, and measured as the self-repair measures (deformation, webs, joints, open edges).

    make(views, carved, mdl, ...)        -> Result (made, bound, scores, fitted, blend)
    from_blend(blend, views, carved, mdl, ...)   the same from a NAME.blend fixed by hand (h9modelgen finish)

ASCII only.
"""
from __future__ import annotations

import json
import os
from dataclasses import dataclass, field

import numpy as np

from mg import basefit as BF
from mg import blender as BL
from mg import mesh as M
from mg import rig as RG
from mg import unwrap as UW


@dataclass
class Result:
    made: object
    bound: object
    scores: dict
    fitted: object = None
    blend: str | None = None
    notes: list = field(default_factory=list)
    repair: dict | None = None      # blrepair.run's result, when the self-repair ran


def _bones(mdl, pf):
    """The skeleton's bones in the pose picked, in the working frame of the fitted body: [{name, head, tail, parent, deform}]."""
    bw = RG.pose_matrices(mdl, pf.seq)
    heads = np.asarray([m[:3, 3] for m in bw], dtype=np.float64)
    used = set(int(b) for b in np.unique(pf.bones))
    kids = {}
    for i, b in enumerate(mdl.bones):
        if b.parent >= 0:
            kids.setdefault(b.parent, []).append(i)
    tails = heads.copy()
    for i, b in enumerate(mdl.bones):
        ks = [k for k in kids.get(i, []) if np.linalg.norm(heads[k] - heads[i]) > 0.05]
        if ks:
            tails[i] = heads[ks].mean(axis=0)
        elif b.parent >= 0 and np.linalg.norm(heads[i] - heads[b.parent]) > 0.05:
            tails[i] = heads[i] + 0.5 * (heads[i] - heads[b.parent])
        else:
            tails[i] = heads[i] + np.array([0.0, 0.0, 2.0])
    hw = RG.to_work(heads, pf.xf)
    tw = RG.to_work(tails, pf.xf)
    out = []
    for i, b in enumerate(mdl.bones):
        t = tw[i] if np.linalg.norm(tw[i] - hw[i]) > 0.1 else hw[i] + np.array([0.0, 0.0, 0.5])
        out.append({"name": b.name, "head": [float(x) for x in hw[i]], "tail": [float(x) for x in t],
                    "parent": mdl.bones[b.parent].name if b.parent >= 0 else None, "deform": i in used})
    return out


# MakeHuman's default rig onto the skeleton's roles: (role, side) for a MakeHuman bone, by name; a bone not named here goes with
# its parent (the face's and the fingers' bones go with the head and the hand)
MH_ROLES = {"root": ("pelvis", None), "pelvis": ("pelvis", None), "spine05": ("spine", 0), "spine04": ("spine", 0),
            "spine03": ("spine", 1), "spine02": ("spine", 2), "spine01": ("spine", 2), "breast": ("spine", 2), "neck01": ("spine", 2),
            "neck02": ("head", None), "neck03": ("head", None), "head": ("head", None), "clavicle": ("clavicle", None),
            "shoulder01": ("clavicle", None), "upperarm01": ("upperarm", None), "upperarm02": ("upperarm", None),
            "lowerarm01": ("forearm", None), "lowerarm02": ("forearm", None), "wrist": ("hand", None),
            "upperleg01": ("thigh", None), "upperleg02": ("thigh", None), "lowerleg01": ("calf", None), "lowerleg02": ("calf", None),
            "foot": ("foot", None)}


def _ts_targets(sk):
    """Per (role, side), the skeleton's bone that carries it: a bone of that role its own mesh uses, else the one its own mesh
    uses most among that side's (the fingers for a hand); spine 0, 1, 2: its spine bones from the hips up."""
    used = set(sk.used)
    count = {}
    rb = sk.carrier[sk.ref_bones.reshape(-1)]
    for b in rb:
        count[int(b)] = count.get(int(b), 0) + 1
    out = {}
    roles = {}
    for b in range(len(sk.role)):
        roles.setdefault((sk.role[b], sk.side[b]), []).append(b)
    for (role, side), bs in roles.items():
        u = [b for b in bs if b in used] or [b for b in bs if sk.carrier[b] in used]
        if u:
            out[(role, side)] = max(u, key=lambda b: count.get(b, 0))
    spines = sorted([b for b in used if sk.role[b] == "spine"], key=lambda b: sk.org[b][2])
    for i in range(3):
        if spines:
            out[("spine", i)] = spines[min(i, len(spines) - 1)]
    for side in ("L", "R"):
        if ("hand", side) not in out:
            fingers = [b for b in used if sk.role[b] == "finger" and sk.side[b] == side]
            if fingers:
                out[("hand", side)] = max(fingers, key=lambda b: count.get(b, 0))
        if ("toe", side) not in out and ("foot", side) in out:
            out[("toe", side)] = out[("foot", side)]
    if ("pelvis", None) not in out and ("spine", 0) in out:
        out[("pelvis", None)] = out[("spine", 0)]
    if ("head", None) not in out and ("spine", 2) in out:
        out[("head", None)] = out[("spine", 2)]
    return out


def mh_weights(base, used, sk) -> np.ndarray:
    """MakeHuman's own weights of its default rig (hand-painted, for this very mesh) gathered onto the skeleton's bones:
    (points of the body, the skeleton's bones). A point of a bone the skeleton has no place for goes with that bone's parent."""
    tg = _ts_targets(sk)
    nb = len(sk.role)
    col = np.full(len(base.bones), -1, dtype=np.int64)
    for i, b in enumerate(base.bones):
        name = b
        while True:
            stem, side = (name[:-2], name[-1]) if name[-2:] in (".L", ".R") else (name, None)
            if stem in MH_ROLES:
                role, extra = MH_ROLES[stem]
                key = (role, extra if role == "spine" else side)
                if key in tg:
                    col[i] = tg[key]
                    break
            parent = base.rig.get(name, {}).get("parent")
            if not parent:
                break
            name = parent
    W = np.zeros((len(used), nb), dtype=np.float64)
    Wm = base.W[used]
    for i in range(len(base.bones)):
        if col[i] >= 0:
            W[:, col[i]] += Wm[:, i]
    # a hand is one piece on the hand bone (a mitten: a palm shared between the hand and the forearm tears when the wrist
    # turns): a point mostly of the wrist's chain goes wholly on the hand bone, the rest of the arm has none of it
    for side in ("L", "R"):
        hb, fb = tg.get(("hand", side)), tg.get(("forearm", side))
        if hb is None or f"wrist.{side}" not in base.rig:
            continue
        hand = base.chain_weight(f"wrist.{side}")[used] >= 0.5
        W[hand] = 0.0
        W[hand, hb] = 1.0
        if fb is not None:
            W[~hand, fb] += W[~hand, hb]
        W[~hand, hb] = 0.0
    return W


def _fill_bones(pos, tris, bone, mdl, pf):
    """A point Blender left without a bone takes its nearest bound neighbour's, or the nearest bone's."""
    miss = bone < 0
    if not miss.any():
        return bone, 0
    n = int(miss.sum())
    e = np.concatenate([tris[:, [0, 1]], tris[:, [1, 2]], tris[:, [2, 0]]])
    e = np.concatenate([e, e[:, ::-1]])
    for _ in range(8):
        if not (bone < 0).any():
            break
        take = (bone[e[:, 0]] < 0) & (bone[e[:, 1]] >= 0)
        bone[e[take, 0]] = bone[e[take, 1]]
    if (bone < 0).any():
        bw = RG.pose_matrices(mdl, pf.seq)
        heads = RG.to_work(np.asarray([m[:3, 3] for m in bw]), pf.xf)
        used = np.unique(pf.bones)
        left = np.nonzero(bone < 0)[0]
        d = np.linalg.norm(pos[left, None, :] - heads[None, used, :], axis=2)
        bone[left] = used[np.argmin(d, axis=1)]
    return bone, n


def _made(pos_w, tris, views, carved, name, height, size, even_light, fill, log, paint_w=None):
    """(Made of the cut-down body, the unwrap's source index per point, how far it was lowered). paint_w: where each point was
    in the pictures (the body before it was posed onto the skeleton): it is painted from there."""
    P, scale, off = M.place(carved, height)
    zshift = float(pos_w[:, 2].min())
    p = pos_w.copy()
    p[:, 2] -= zshift
    region = (p[tris].mean(axis=1)[:, 2] >= M.HEAD * height).astype(np.int64)
    pos, uv, faces, source = UW.unwrap(p, tris, region, {1: M.HEAD_TEXELS}, int(size), log)
    fits = [M.shifted(M.fit_of(v, k, sh, scale, off), zshift) for v, k, sh in zip(views, carved.k, carved.shifts)]
    m = M.Made(pos, uv, faces, None, float(height), fits, {}, [], None, [], [], scale, np.asarray(off, dtype=np.float64), zshift,
               int(size), name, 2.0, fill, even_light)
    source = np.asarray(source, dtype=np.int64)
    if paint_w is not None:
        m.pos_paint = (paint_w - np.array([0.0, 0.0, zshift]))[source]
    return M.repaint(m, views, log=log), source, zshift


WEIGHTS = {"makehuman": "MakeHuman's own weights gathered onto the skeleton's bones", "auto": "Blender's automatic weights",
           "blend": "the weights in the .blend"}


def _bound(mdl, rows, pick, made, bone, zshift, weights):
    pf = rows[pick]
    p = RG.to_model(made.pos + np.array([0.0, 0.0, zshift]), pf.xf)
    used = np.unique(bone)
    notes = ["bound in Blender with %s; %d bones carry it: %s" % (WEIGHTS[weights], len(used), ", ".join(mdl.bones[b].name for b in used))]
    b = RG.Bound(p, bone.astype(np.int64), pf.spec, pf.label, pf.seq, pf.overlap, [(r.overlap, r.spec, r.label) for r in rows],
                 float(p[:, 2].max() - p[:, 2].min()), notes, {"method": "blender"}, pf)
    b.skel = RG.skeleton_in(mdl, pf)
    b.rows, b.pick = rows, pick
    b.faces = made.faces
    return b


def scores(mdl, made, bound) -> dict:
    from mg import body as BD
    from mg import deform as DF
    sk = bound.skel
    out = {"deform": DF.Measure(mdl, bound.seq, made.faces, bound.pos)(bound.pos, bound.bone), "webs": BD.webs(bound, sk),
           "joints": BD.joint_report(bound, sk)}
    out["holes"], out["pinched"] = M.edges(made.faces, made.pos)
    out["coverage"] = BD.coverage(bound, sk)
    return out


def summary(sc: dict) -> str:
    from mg import body as BD
    return ("deformation %.3f, webs %d, joints %.2f units off, open edges %d, pinched %d, limb bones with points %d of 12"
            % (sc["deform"]["score"], sc["webs"], BD.joint_mean(sc["joints"]), sc["holes"], sc["pinched"], sc["coverage"]))


MITTEN = 0.5      # a point is the hand's when it follows the wrist's chain at least this much (as mh_weights binds it)


def mitten_groups(fitted) -> dict:
    """Each hand's points, for finish.py's mittens (the hand made its points' convex hull)."""
    b = fitted.base
    used = np.asarray(b.used)                 # fitted.pos is the base's used points, in this order
    on = np.zeros(len(fitted.pos), dtype=bool)
    on[np.unique(fitted.quads)] = True
    out = {}
    for s in ("L", "R"):
        if "wrist.%s" % s not in b.rig:
            continue
        g = np.nonzero((b.chain_weight("wrist.%s" % s)[used] >= MITTEN) & on)[0]
        if len(g):
            out["hand_%s" % s] = g.astype(np.int64)
    return out


def _finish(job, work, blender, log):
    BL.run("finish.py", job, work, blender, log)
    z = np.load(job["out"])
    return (z["pos"].astype(np.float64), z["tris"].astype(np.int64), z["bone"].astype(np.int64),
            z["paint"].astype(np.float64) if "paint" in z.files else None)


def make(views, carved, mdl, name: str, out: str, height: float = 72.0, triangles: int = 2000, size: int = 512,
         even_light: bool = True, fill: str = "mirror", pose: str = "match", blender: str | None = None, log=print,
         weights: str = "makehuman", repair: bool = True) -> Result:
    """weights: makehuman (MakeHuman's own weights gathered onto the skeleton's bones) or auto (Blender's bone heat)."""
    fitted = BF.fit(views, carved, height, log)
    tris = fitted.tris()
    rows, pick = RG.rank(mdl, fitted.pos, tris, pose, log)
    pf = rows[pick]
    log("pose: %s (outlines overlap %.3f with the skeleton's own mesh in it)" % (pf.label, pf.overlap))
    posed, turned = BF.repose(fitted, RG.skeleton_in(mdl, pf), lambda p: RG.to_work(p, pf.xf), log)
    work = os.path.join(out, name + "_blender")
    os.makedirs(work, exist_ok=True)
    src = os.path.join(work, "body.npz")
    sk = RG.skeleton_in(mdl, pf)
    np.savez(src, pos=posed, paint=fitted.pos, quads=fitted.quads, head=fitted.parts["head"],
             weights=mh_weights(fitted.base, fitted.base.used, sk).astype(np.float32), **mitten_groups(fitted))
    blend = os.path.join(out, name + ".blend")
    job = {"mode": "build", "npz": src, "out": os.path.join(work, "bound.npz"), "blend": blend, "triangles": int(triangles),
           "bones": _bones(mdl, pf), "weights": weights}
    with open(os.path.join(work, "frame.json"), "w", encoding="ascii") as f:
        json.dump({"xf": pf.xf, "pose": pf.spec, "skeleton_bones": len(mdl.bones)}, f)
    pos_w, tris_w, bone, paint_w = _finish(job, work, blender, log)
    bone, filled = _fill_bones(pos_w, tris_w, bone, mdl, pf)
    if filled:
        log("blender: %d points had no bone; they took their neighbours'" % filled)
    made, source, zshift = _made(pos_w, tris_w, views, carved, name, height, size, even_light, fill, log, paint_w)
    bound = _bound(mdl, rows, pick, made, bone[source], zshift, weights)
    rp = None
    if repair:
        from mg import blrepair as BR
        rp = BR.run(made, bound, mdl, views, log)
        made, bound, sc = rp["after"]
    else:
        sc = scores(mdl, made, bound)
    log("blender body: " + summary(sc))
    return Result(made, bound, sc, fitted, blend, repair=rp)


def from_blend(blend: str, views, carved, mdl, name: str, out: str, height: float = 72.0, size: int = 512, even_light: bool = True,
               fill: str = "mirror", pose: str = "match", blender: str | None = None, log=print) -> Result:
    """A NAME.blend made by make() and fixed by hand: read out again (its mesh and its weights), laid out, painted, bound."""
    if not os.path.isfile(blend):
        raise FileNotFoundError("no such .blend: %s" % blend)
    work = os.path.join(out, name + "_blender")
    os.makedirs(work, exist_ok=True)
    if not os.path.isfile(os.path.join(work, "frame.json")):
        raise FileNotFoundError("%s is missing: finish needs the --out folder and --name of the make that wrote the .blend"
                                % os.path.join(work, "frame.json"))
    with open(os.path.join(work, "frame.json"), "r", encoding="ascii") as f:
        frame = json.load(f)
    job = {"mode": "export", "blend": os.path.abspath(blend), "out": os.path.join(work, "export.npz"),
           "bones": [{"name": b.name} for b in mdl.bones]}
    pos_w, tris_w, bone, paint_w = _finish(job, work, blender, log)
    rows, pick = RG.rank(mdl, pos_w, tris_w, frame["pose"], lambda m: None)
    rows[pick].xf = frame["xf"]
    bone, filled = _fill_bones(pos_w, tris_w, bone, mdl, rows[pick])
    made, source, zshift = _made(pos_w, tris_w, views, carved, name, height, size, even_light, fill, log, paint_w)
    bound = _bound(mdl, rows, pick, made, bone[source], zshift, "blend")
    sc = scores(mdl, made, bound)
    log("blender body (from %s): %s" % (os.path.basename(blend), summary(sc)))
    return Result(made, bound, sc, None, blend)


def public(res: Result) -> dict:
    """The Blender path's numbers for NAME_report.json."""
    from mg import body as BD
    from mg import deform as DF
    sc = res.scores
    out = {"blend": res.blend, "deformation": DF.public(sc["deform"]), "webs": int(sc["webs"]),
           "joints_off": round(float(BD.joint_mean(sc["joints"])), 3), "open_edges": int(sc["holes"]), "pinched": int(sc["pinched"]),
           "limb_bones_with_points": int(sc["coverage"])}
    if res.repair:
        b = res.repair["before"][2]
        out["self_repair"] = {"before": {"deformation": round(float(b["deform"]["score"]), 4), "webs": int(b["webs"]),
                                         "joints_off": round(float(BD.joint_mean(b["joints"])), 3)},
                              "tried": [[n, bool(k), w] for n, k, w in res.repair["tried"]],
                              "seconds": round(res.repair["seconds"], 1)}
    f = res.fitted
    if f is not None:
        out["fit"] = {"sliders": {k: round(float(v), 3) for k, v in f.params.items()},
                      "overlap_placed": [round(float(x), 4) for x in f.overlap_start],
                      "overlap_sliders": [round(float(x), 4) for x in f.overlap_sliders],
                      "overlap_outlines": [round(float(x), 4) for x in f.overlap], "seconds": round(f.seconds, 1)}
    return out

"""A made model looked at and mended by area, without making it again: for the MCP server (mg/mcp.py: areas, look_at, mend) and anyone who
drives it. Everything on this PC; the mend runs in Blender through the Blender toolkit (rust-blender-mcp, mg/toolkit.py) when that is
there, else in a plain background Blender. The Blender used is one of its own and is closed again.

A make leaves NAME_blender/state.npz beside its files: the mesh, its bones, where each picture sits and the pictures' cut-outs (numbers
only, read without pickle). With it a mend takes seconds: the body is not carved again, and an unchanged layout keeps the texture's places.

    areas(out, name)                       every area with its own numbers over the animations, the worst first
    look(out, name, area, ...)             pictures aimed at the area, in any animation
    mend(out, name, area, op, ...)         one change (OPS), painted and written again; the files before it are kept
    undo(out, name)                        the files before the last mend put back
Areas: AREAS, "left" and "right" are the character's own. ASCII only.
"""
from __future__ import annotations

import copy
import dataclasses
import json
import os
import shutil
import subprocess
from pathlib import Path
from types import SimpleNamespace

import numpy as np

from mg import mesh as M
from mg import paths
from mg import rig as RG

SIDED = ("shoulder", "upper arm", "elbow", "forearm", "wrist", "hand", "hip", "thigh", "knee", "shin", "ankle", "foot")
AREAS = ("whole", "head", "face", "neck", "chest", "back", "belly", "pelvis", "crotch") + tuple("%s %s" % (s, a) for a in SIDED for s in ("left", "right"))
OPS = {"smooth": "the area relaxed, its volume kept (amount: rounds, 4)", "spikes": "only points standing far out pulled in (amount: rounds, 3)",
       "push": "out along the surface in units (amount, below 0: in)",
       "move": "the area moved (by: [to his left, back, up] in units)", "holes": "open edges closed",
       "bone": "the area's points hung on another area's bone (to: an area such as 'chest')",
       "seams": "which bone each point at a joint follows, chosen again for the least tearing in every animation",
       "one": "the area made stiff: all its points on the bone most of them follow already",
       "limb": "a limb's points hung on its own bones (an arm that hangs on the chest and does not move)",
       "ring": "two clean rings of points cut round the joint (shoulder, elbow, wrist, hip, knee, ankle)",
       "budget": "the mesh cut down to its triangle budget, no point going from one bone's part to another's",
       "blend": "NAME.blend taken as it is now, after changes made to it by hand or with the Blender MCP"}
NEEDS_BLENDER = ("smooth", "spikes", "push", "move", "bone", "ring", "blend")
JOINT = {"shoulder": ("upperarm", ("clavicle", "spine")), "elbow": ("forearm", ("upperarm",)), "wrist": ("hand", ("forearm",)),
         "hip": ("thigh", ("pelvis", "spine")), "knee": ("calf", ("thigh",)), "ankle": ("foot", ("calf",))}
LIMB = {"upper arm": ("upperarm",), "forearm": ("forearm",), "hand": ("hand", "finger"), "thigh": ("thigh",), "shin": ("calf",), "foot": ("foot", "toe")}
SIDES = {"front": 0, "front left": 40, "left": 90, "back left": 140, "back": 180, "back right": 220, "right": 270, "front right": 320}
KEEP = 10              # how many mends can be undone
MADE = ("pos", "uv", "faces", "texture", "off", "blank", "pos_paint", "limb")


def folder(out, name):
    return os.path.join(out, name + "_blender")


# ---- the state file ---------------------------------------------------------------------------------------------------------
def save(out: str, name: str, made, bound, state, skeleton: str, views, triangles: int):
    """state.npz: what paint and measures need (see above). views: the make's."""
    d = {k: np.asarray(getattr(made, k)) for k in MADE if getattr(made, k) is not None}
    pf = bound.fit
    d.update(b_pos=bound.pos, b_bone=np.asarray(bound.bone), f_tris=pf.tris, f_bones=pf.bones)
    meta = {"version": 1, "name": name, "skeleton": os.path.abspath(skeleton), "triangles": int(triangles),
            "made": {k: getattr(made, k) for k in ("height", "scale", "zshift", "size", "power", "fill", "even_light")},
            "fits": [{k: float(getattr(f, k)) for k in ("angle", "s", "theta", "tx", "ty")} for f in made.fits],
            "bound": {k: getattr(bound, k) for k in ("pose", "pose_label", "seq", "overlap", "height")},
            "ranking": [[float(o), s, l] for o, s, l in bound.ranking],
            "fit": {"overlap": float(pf.overlap), "spec": pf.spec, "label": pf.label, "seq": pf.seq, "xf": pf.xf, "facing": [float(x) for x in np.ravel(pf.facing)]},
            "views": [{"label": v.label, "angle": float(v.angle), "source": v.source, "top": float(v.top), "bottom": float(v.bottom), "mid": float(v.mid)}
                      for v in views], "bends": None}
    for i, p in enumerate(made.pictures):
        d["v%d_rgb" % i], d["v%d_alpha" % i] = p.rgb, np.asarray(p.matte, dtype=np.float32)
        if i < len(made.evened):
            d["v%d_even" % i] = np.asarray(made.evened[i])
    vp = getattr(state, "vparts", None)
    if vp is not None and len(vp) == len(made.pos):
        d["vparts"] = np.asarray(vp)
    if made.own is not None:
        d["own0"], labels = np.asarray(made.own[0]), made.own[1]
        meta["own"] = [l is not None for l in labels]
        meta["tops"] = len(made.own) - 2
        for i, l in enumerate(labels):
            if l is not None:
                d["own1_%d" % i] = np.asarray(l)
        for i, x in enumerate(made.own[2:]):
            if isinstance(x, (list, tuple)):
                meta["tops%d" % i] = [None if y is None else j for j, y in enumerate(x)]
                for j, y in enumerate(x):
                    if y is not None:
                        d["own2_%d_%d" % (i, j)] = np.asarray(y)
            else:
                d["own2_%d" % i] = np.asarray(x)
    if made.bends is not None:
        meta["bends"] = [None if b is None else {"step": [float(x) for x in b.step], "gain": [float(x) for x in b.gain], "kinds": [int(k) for k in b.grids]}
                         for b in made.bends]
        for i, b in enumerate(made.bends):
            for k, g in ({} if b is None else b.grids).items():
                d["bend%d_%d" % (i, k)] = np.asarray(g)
    meta = json.loads(json.dumps(meta, default=lambda x: x.item() if hasattr(x, "item") else np.asarray(x).tolist()))
    os.makedirs(folder(out, name), exist_ok=True)
    np.savez_compressed(os.path.join(folder(out, name), "state.npz"), meta=np.array(json.dumps(meta)), **d)


def load(out: str, name: str):
    """(made, bound, views, meta, the points' parts or None), painted as it was."""
    from core import fit as F
    from core import generate as G
    from mg import meet as MT
    from mg import views as VW
    p = os.path.join(folder(out, name), "state.npz")
    if not os.path.isfile(p):
        raise ValueError("no %s: only a model made by this version with the self-repair can be mended by area (make it again)" % p)
    with np.load(p, allow_pickle=False) as z:
        d = {k: z[k] for k in z.files}
    meta = json.loads(str(d["meta"]))
    vs = [VW.View(v["label"], v["angle"], d["v%d_rgb" % i], d["v%d_alpha" % i], v["source"], v["top"], v["bottom"], v["mid"]) for i, v in enumerate(meta["views"])]
    fits = [F.Fit(**f) for f in meta["fits"]]
    m = M.Made(d["pos"], d["uv"], d["faces"], d["texture"], fits=fits, name=name, **meta["made"])
    for k in MADE[4:]:
        setattr(m, k, d.get(k))
    if "own" in meta:
        rest = []
        for i in range(meta["tops"]):
            js = meta.get("tops%d" % i)
            rest.append(d["own2_%d" % i] if js is None else [None if j is None else d["own2_%d_%d" % (i, j)] for j in js])
        m.own = (d["own0"], [d["own1_%d" % i] if h else None for i, h in enumerate(meta["own"])]) + tuple(rest)
    if meta["bends"] is not None:
        m.bends = [None if b is None else MT.Bend(tuple(b["step"]), {k: d["bend%d_%d" % (i, k)] for k in b["kinds"]}, tuple(b["gain"]))
                   for i, b in enumerate(meta["bends"])]
    m.pictures = [G.Picture("%s (%s)" % (v.source or "view", v.label), v.rgb, v.alpha, f) for v, f in zip(vs, fits)]
    m.evened = [d.get("v%d_even" % i, v.rgb) for i, v in enumerate(vs)]
    m.subject = M.subject(name, m.paint_pos(), m.uv, m.faces, m.size, m.height)
    if not os.path.isfile(meta["skeleton"]):
        raise ValueError("the skeleton this model was made with is gone: %s" % meta["skeleton"])
    mdl = RG.load(meta["skeleton"])
    f = meta["fit"]
    pf = RG.PoseFit(f["overlap"], f["spec"], f["label"], f["seq"], f["xf"], d["f_tris"], d["f_bones"], tuple(f["facing"]))
    b = RG.Bound(d["b_pos"], d["b_bone"].astype(np.int64), ranking=[tuple(r) for r in meta["ranking"]], fit=pf, **meta["bound"])
    b.skel = RG.skeleton_in(mdl, pf)
    b.faces = m.faces
    return m, b, vs, meta, d.get("vparts")


# ---- areas ------------------------------------------------------------------------------------------------------------------
def points_of(area: str, made, bound) -> np.ndarray:
    """The made mesh's points that make an area (a mask)."""
    area = " ".join(str(area).lower().replace("calf", "shin").split())
    if area not in AREAS:
        raise ValueError("no area %r; there are: %s" % (area, ", ".join(AREAS)))
    sk = bound.skel
    role = np.array([str(r) for r in sk.role])[bound.bone]
    side = np.array([str(s) for s in sk.side])[bound.bone]
    W = made.pos
    limbs = np.isin(role, [r for v in LIMB.values() for r in v])
    head = W[:, 2] >= M.HEAD * made.height
    if area == "whole":
        return np.ones(len(W), dtype=bool)
    if area in ("head", "face"):
        m = np.isin(role, ("head",)) | (head & ~limbs)
        return m & ((W[:, 1] < np.median(W[m, 1])) if area == "face" else True)
    if area == "neck":
        z = _work(sk.org[sk.bone("head")], bound)[2] if sk.bone("head") is not None else M.HEAD * made.height
        return ~limbs & (np.abs(W[:, 2] - z) < 0.045 * made.height)
    torso = ~limbs & ~head & (role != "clavicle")
    if area in ("chest", "back", "belly", "pelvis", "crotch"):
        lo = np.mean([_work(sk.org[sk.bone("thigh", s)], bound)[2] for s in "LR"])
        hi = np.mean([_work(sk.org[sk.bone("upperarm", s)], bound)[2] for s in "LR"])
        t = (W[:, 2] - lo) / max(hi - lo, 1e-6)
        front = W[:, 1] < np.median(W[torso, 1])
        return {"chest": torso & front & (t > 0.5), "back": torso & ~front & (t > 0.1), "belly": torso & front & (t > 0.1) & (t <= 0.55),
                "pelvis": ~np.isin(role, ("hand", "finger", "forearm")) & (t > -0.12) & (t < 0.25),
                "crotch": ~np.isin(role, ("hand", "finger", "forearm")) & (t > -0.35) & (t < 0.08) & (np.abs(W[:, 0]) < 0.06 * made.height)}[area]
    s, part = area.split(" ", 1)
    s = "L" if s == "left" else "R"
    if part in LIMB:
        return np.isin(role, LIMB[part]) & (side == s)
    b, r = sk.bone(JOINT[part][0], s), sk.radius["arm" if part in ("shoulder", "elbow", "wrist") else "leg"]
    if b is None:
        raise ValueError("this skeleton has no %s" % area)
    under = np.isin(role, (JOINT[part][0],) + (("finger",) if part == "wrist" else ("toe",) if part == "ankle" else ())) & (side == s)
    over = np.isin(role, JOINT[part][1]) & (np.isin(side, (s, "None")))
    # the joint is where the mesh changes from one bone to the other; the skeleton's own place when it does nowhere
    e = np.concatenate([made.faces[:, [0, 1]], made.faces[:, [1, 2]], made.faces[:, [2, 0]]])
    x = e[(under[e[:, 0]] & over[e[:, 1]]) | (over[e[:, 0]] & under[e[:, 1]])]
    c = bound.pos[np.unique(x)].mean(axis=0) if len(x) >= 4 else sk.org[b]
    return (under | over) & (np.linalg.norm(bound.pos - c, axis=1) < (2.0 if part in ("shoulder", "hip") else 1.6) * r)


def _work(p, bound):
    return RG.to_work(np.asarray(p, dtype=np.float64)[None], bound.fit.xf)[0]


def _judge(made, bound, focus=()):
    from mg import blmend as BLM
    return BLM.Judge(bound, focus)(bound.pos, made.faces, bound.bone, bound)


def numbers(made, bound, views, area=None, s=None) -> dict:
    """What a mend is judged by: over every animation's poses, the webs, holes, and against the pictures."""
    s = s or _judge(made, bound)
    out = {"deformation": s["deform"]["score"], "turned %": 100 * s["deform"]["flip_area"], "webs": s["webs"], "open edges": M.edges(made.faces, made.pos)[0],
           "look": M.look(made)["score"], "outlines": float(np.mean(M.silhouette_overlap(made, views)))}
    if area is not None:
        out["the area's deformation"] = _of(s, points_of(area, made, bound), bound)
    return {k: round(float(v), 4) for k, v in out.items()}


def _of(s, on, bound):
    meas, per, wf = s["meas"], s["deform"]["per_triangle"], s["deform"]["welded_faces"]
    f = on[meas.first][wf].any(axis=1)
    if not f.any():
        return 0.0
    P = bound.pos[meas.first]
    a = np.linalg.norm(np.cross(P[wf[:, 1]] - P[wf[:, 0]], P[wf[:, 2]] - P[wf[:, 0]]), axis=1)
    return float((a[f] * per[f]).sum() / max(a[f].sum(), 1e-12))


def areas(out: str, name: str) -> list:
    """[(area, its deformation over every animation, its points)], the worst first."""
    made, bound, _, _, _ = load(out, name)
    s = _judge(made, bound)
    rows = []
    for a in AREAS[1:]:
        try:
            on = points_of(a, made, bound)
        except (ValueError, TypeError):
            continue
        rows.append((a, round(_of(s, on, bound), 3), int(on[s["meas"].first].sum())))
    return sorted(rows, key=lambda r: -r[1])


# ---- pictures ---------------------------------------------------------------------------------------------------------------
def animations(mdl) -> dict:
    """The words `look` takes for an animation (idle, walk, run, crouch walk, jump, shoot ...): the skeleton's own sequences."""
    from mg import deform as DF
    return {w: (i, n) for w, i, n, _ in DF.key_frames(mdl)}


def aim(made, bound, area, anim=None, frame=None):
    """(sequence number, frame, the area's middle in that pose, how many units to show)."""
    mdl = bound.skel.mdl
    anim = (anim or "idle").lower()
    known = animations(mdl)
    seq = known[anim][0] if anim in known else next((i for i, q in enumerate(mdl.sequences) if q["label"].lower() == anim), None)
    if seq is None:
        raise ValueError("no animation %r: %s, or a sequence's own name" % (anim, ", ".join(known)))
    n = mdl.sequences[seq]["numframes"]
    fr = int(np.clip(n // 4 if frame is None else frame, 0, max(0, n - 1)))
    on = points_of(area, made, bound)
    if not on.any():
        raise ValueError("no points in %s" % area)
    M0 = mdl.rest_world() if bound.seq is None else mdl.pose(bound.seq, 0.0)
    M1 = mdl.pose(seq, float(fr), 0.0)               # SMAK draws an animation's first blend (an aim: looking down)
    B = bound.bone[on]
    loc = np.einsum("nba,nb->na", M0[B][:, :, :3], bound.pos[on] - M0[B][:, :, 3])
    P = np.einsum("nab,nb->na", M1[B][:, :, :3], loc) + M1[B][:, :, 3]
    c = 0.5 * (P.min(axis=0) + P.max(axis=0))
    reach = 2.0 * float(np.linalg.norm(P - c, axis=1).max())
    return seq, fr, [float(x) for x in c], max(8.0, reach * (1.05 if area == "whole" else 1.5))


def draw(shots: list, work: str):
    """shots: smak_look.mjs's own."""
    os.makedirs(work, exist_ok=True)
    jf = os.path.join(work, "look_job.json")
    with open(jf, "w", encoding="ascii") as f:
        json.dump({"smak": str(paths.smak() / "src" / "index.mjs"), "shots": shots}, f)
    p = subprocess.run([paths.node(), str(Path(__file__).resolve().parent / "smak_look.mjs"), jf], capture_output=True, text=True, encoding="utf-8",
                       errors="replace", creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0) if os.name == "nt" else 0)
    os.remove(jf)
    if p.returncode != 0:
        raise RuntimeError("SMAK could not draw the model: %s" % (p.stderr or p.stdout or "").strip()[-300:])


def look(out: str, name: str, area: str = "whole", anim=None, frame=None, sides=None, size: int = 480, mdls=None,
         labels=None, aimed=None) -> str:
    """A picture of the area from the sides given, one beside the other; mdls: other models of the same mesh as rows (before, after)."""
    from PIL import Image
    from mg import preview as PV
    made, bound, _, _, _ = load(out, name)
    own = "right" if area.startswith("right") else "left" if area.startswith("left") else None
    sides = sides or (("front %s" % own, "back %s" % own) if own else ("front",) if area == "face" else ("front left", "back right"))
    bad = [s for s in sides if s not in SIDES]
    if bad:
        raise ValueError("no side %r; there are: %s" % (bad[0], ", ".join(SIDES)))
    seq, fr, at, units = aimed or aim(made, bound, area, anim, frame)
    label = bound.skel.mdl.sequences[seq]["label"]
    work = folder(out, name)
    rows, tmp, shots = [], [], []
    mdls = mdls or [os.path.join(out, name + ".mdl")]
    for i, m in enumerate(mdls):
        for j, s in enumerate(sides):
            yaw = SIDES[s]
            p = os.path.join(work, "look_%d_%d.png" % (i, j))
            shots.append({"mdl": os.path.abspath(m), "out": p, "seq": seq, "frame": fr, "yaw": yaw, "pitch": 6, "target": at, "units": units, "width": size,
                          "height": int(size * (1.5 if area == "whole" else 1.0))})
            tmp.append(p)
    draw(shots, work)
    k = 0
    for i in range(len(mdls)):
        cells = []
        for s in sides:
            cells.append(PV._label(Image.open(tmp[k]), "%s%s, %s frame %d, from the %s" % ((labels[i] + ": ") if labels else "", area, label, fr, s)))
            k += 1
        row = Image.new("RGB", (sum(c.width for c in cells), cells[0].height))
        for j, c in enumerate(cells):
            row.paste(c, (j * c.width, 0))
        rows.append(row)
    sheet = Image.new("RGB", (rows[0].width, sum(r.height for r in rows)))
    for i, r in enumerate(rows):
        sheet.paste(r, (0, i * r.height))
    for p in tmp:
        os.remove(p)
    to = os.path.join(work, "look_%s.png" % area.replace(" ", "_"))
    sheet.save(to)
    return to


# ---- mends ------------------------------------------------------------------------------------------------------------------
def _files(out, name):
    return [f for f in [os.path.join(out, name + e) for e in (".mdl", ".bmp", ".png", ".obj", ".mtl", ".blend")] +
            [os.path.join(folder(out, name), f) for f in ("state.npz", "frame.json")] if os.path.isfile(f)]


def _undo_dirs(out, name):
    d = folder(out, name)
    n = sorted(int(x[5:]) for x in os.listdir(d) if x.startswith("undo_") and x[5:].isdigit()) if os.path.isdir(d) else []
    return [os.path.join(d, "undo_%d" % i) for i in n], (n[-1] + 1 if n else 1)


def _keep(out, name) -> str:
    olds, n = _undo_dirs(out, name)
    to = os.path.join(folder(out, name), "undo_%d" % n)
    os.makedirs(to)
    for f in _files(out, name):
        shutil.copy2(f, to)
    for o in olds[: max(0, len(olds) + 1 - KEEP)]:
        shutil.rmtree(o, ignore_errors=True)
    return to


def take(blend: str, blender=None, log=print) -> dict:
    """NAME.blend as it is now, changed by hand: the model made from it (h9modelgen finish NAME.blend)."""
    out, name = os.path.dirname(os.path.abspath(blend)), os.path.splitext(os.path.basename(blend))[0]
    return mend(out, name, "whole", "blend", blender=blender, log=log)


def undo(out: str, name: str) -> str:
    olds, _ = _undo_dirs(out, name)
    if not olds:
        raise ValueError("nothing to undo")
    _back(out, name, olds[-1])
    return "the files before the last mend are back (%d more can be undone)" % (len(olds) - 1)


def _back(out, name, d):
    for f in os.listdir(d):
        shutil.copy2(os.path.join(d, f), os.path.join(folder(out, name) if f in ("state.npz", "frame.json") else out, f))
    shutil.rmtree(d)


class Hands:
    """The Blender the changes are made in, one for as many as are made: the toolkit's own (kept open between two changes), else a plain
    background one for each. with Hands(...) as h: h(ask, mesh) -> (bl/touch.py's answer, which of the two it was)."""

    def __init__(self, work, blender=None, log=lambda m: None):
        self.work, self.blender, self.log, self.s, self.plain = work, blender, log, None, False
        self.code = (Path(__file__).resolve().parent / "bl" / "touch.py").read_text(encoding="ascii").split("def main():")[0]
        # (main reads files, which the toolkit's guard refuses)

    def __enter__(self):
        return self

    def __exit__(self, *_):
        if self.s is not None:
            self.s.close()
            self.s = None

    def _toolkit(self, ask, blend):
        from mg import blender as BL
        from mg import toolkit as TK
        if self.s is None or blend:
            self.__exit__()
            self.s = TK.Session(blend, BL.find(self.blender), self.log).__enter__()
        return self.s.run("%s\nprint('H9TOUCH ' + json.dumps(touch(json.loads(%r))))\n" % (self.code, json.dumps(ask)), "h9modelgen: %s" % ask["op"])

    def __call__(self, ask, mesh=None, blend=None):
        """mesh: (points, triangles, the bones' names); or blend: a file whose h9_body is taken."""
        from mg import blender as BL
        from mg import toolkit as TK
        if mesh is not None:
            ask = dict(ask, mesh={"pos": [round(float(x), 5) for x in np.ravel(mesh[0])], "tris": [int(x) for x in np.ravel(mesh[1])], "bone": list(mesh[2])})
        if TK.find() and not self.plain:
            try:
                return self._toolkit(ask, blend), "the Blender toolkit"
            except (RuntimeError, OSError, ValueError) as e:
                self.log("the Blender toolkit did not do it (%s); a plain Blender does" % str(e).splitlines()[0][:200])
                self.plain = True
                self.__exit__()
        os.makedirs(self.work, exist_ok=True)
        job = {"blend": os.path.abspath(blend) if blend else None, "ask": ask, "out": os.path.abspath(os.path.join(self.work, "touch_out.json"))}
        BL.run("touch.py", job, self.work, self.blender, lambda m: None, tag="H9TOUCH")
        with open(job["out"], "r", encoding="ascii") as f:
            r = json.load(f)
        os.remove(job["out"])
        return r, "a plain background Blender"


@dataclasses.dataclass
class Work:
    """A made model in hand: what a change takes and gives."""
    made: object
    bound: object
    vparts: object          # the points' parts, or None
    views: list
    triangles: int
    out: str
    name: str
    blender: str | None = None

    def judge(self):
        return _judge(self.made, self.bound)

    def but(self, made, bound, vparts):
        return dataclasses.replace(self, made=made, bound=bound, vparts=vparts)


def change(w: Work, area: str, op: str, hands: Hands, amount=None, by=None, to=None, s0=None, drop=None):
    """(the changed Work, or None when nothing was to change or the way does not fit, what was done, where): one change, nothing written.
    drop: with part, a mask over the made mesh's triangles. hands None: no Blender (NEEDS_BLENDER then cannot be done)."""
    from mg import blmend as BLM
    from mg import blrepair as BR
    from mg import cut as CT
    from mg import hullblend as HB
    from mg import sweep as SW
    made, bound, vs, vparts = w.made, w.bound, w.views, w.vparts
    on = points_of(area, made, bound)
    if not on.any() and op != "limb":
        raise ValueError("no points in %s" % area)
    names = [b.name for b in bound.skel.mdl.bones]
    how = "numpy"
    if op == "ring":
        s, joint = area.split(" ", 1) if " " in area else ("", area)
        if joint not in BLM.CUTS or vparts is None:
            raise ValueError("ring is for a shoulder, elbow, wrist, hip, knee or ankle" + ("" if vparts is not None else "; this model has no part outlines"))
        plan = {"joints": (joint,), "wide": float(amount or 1.6), "side": "L" if s == "left" else "R"}
        lines = []
        m2, b2, vp2, info = BLM.rings(made, bound, vs, SimpleNamespace(vparts=vparts), w.triangles, w.out, w.name, w.blender, lines.append, plans=(plan,))
        return (w.but(m2, b2, vp2) if info["kept"] else None), "; ".join(lines[1:] if not info["kept"] else lines[-1:]), "a plain background Blender"
    if op == "seams":
        s = s0 or w.judge()
        B = np.asarray(BR.rebone(s["meas"], bound.pos, bound.bone, list(bound.skel.used), lambda m: None, bound.skel, SW.LOCK, SW.KEEP, on[s["meas"].first])[0])
        b2 = copy.copy(bound)
        b2.bone = B
        B = np.asarray(SW.tears(made, b2, s["meas"], lambda m: None, on[s["meas"].first])[0])
        n = int((B != bound.bone)[s["meas"].first].sum())
        return (_boned(w, B) if n else None), "%d points follow another bone" % n, how
    if op == "one":
        B = bound.bone.copy()
        B[on] = int(np.bincount(B[on]).argmax())
        n = int((B != bound.bone).sum())
        return (_boned(w, B) if n else None), "%d points hung on the area's own bone" % n, how
    if op == "limb":
        B = _limb(w, area)
        n = int((B != bound.bone).sum())
        return (_boned(w, B) if n else None), "%d points hung on the limb's own bones" % n, how
    old, tris, at = HB.whole(made, bound)
    ask = {"op": "none" if op == "blend" else op, "amount": amount, "by": by, "area": {"c": [0.0, 0.0, 0.0], "r": 1.0, "bones": []}}
    if op == "part":
        kept = _tris(tris)
        rows = {tuple(np.roll(f, -int(np.argmin(f)))): i for i, f in enumerate(tris.tolist())}
        ask["drop"] = [rows[t] for t in _tris(at[made.faces[drop]]) if t in kept]
        if not ask["drop"]:
            return None, "no triangle to take out", how
    elif op != "blend":
        c = 0.5 * (made.pos[on].min(axis=0) + made.pos[on].max(axis=0))
        r = float(np.linalg.norm(made.pos[on] - c, axis=1).max())
        ask["area"] = {"c": [float(x) for x in c], "r": r * 1.3 + 0.5, "bones": [names[b] for b in np.unique(bound.bone[on])]}
    if op == "bone":
        if not to:
            raise ValueError("bone needs to: the area whose bone the points shall follow")
        t = points_of(to, made, bound)
        ask["bone"] = names[int(np.bincount(bound.bone[t]).argmax())]
    blend = os.path.join(w.out, w.name + ".blend") if op == "blend" else None
    if blend and not os.path.isfile(blend):
        raise ValueError("no such .blend: %s" % blend)
    if op in ("holes", "part"):
        got, how = _caps(ask, made.pos[old], tris, bound.bone[old], names), "the playermodel maker's cap_loops"
    elif op == "budget":
        P0, B0 = made.pos[old], bound.bone[old]
        got, how = {"pos": P0, "tris": tris, "bone": [names[b] for b in B0], "points": len(P0), "moved": 0.0, "most": 0.0}, "numpy"
    else:
        got, how = hands(ask, None if blend else (made.pos[old], tris, [names[b] for b in bound.bone[old]]), blend)
    P = np.asarray(got["pos"], dtype=np.float64).reshape(-1, 3)
    F = np.asarray(got["tris"], dtype=np.int64).reshape(-1, 3)
    num = {n: i for i, n in enumerate(names)}
    B = _fill(P, np.array([num.get(n, -1) for n in got["bone"]], dtype=np.int64), made, bound)
    if op in ("holes", "part"):
        said = "%d openings closed" % got["filled"]
        if not got["filled"]:
            return None, "no open edge in %s" % area if op == "holes" else "nothing came apart", how
    else:
        said = "%d points changed, %.2f units on average, %.2f at most" % (got["points"], got["moved"], got["most"])
        if op != "blend" and not got["points"]:
            return None, said, how
    if op != "budget" and len(P) == len(old) and _tris(F) == _tris(tris):
        # the same points and triangles: the texture's layout stays. What moved is painted from its new place
        P, B = np.where((at >= 0)[:, None], P[at], made.pos), np.where(at >= 0, B[at], bound.bone)
        w2 = _boned(w, B)
        if op != "bone":
            m2 = copy.copy(made)
            m2.pos = P
            if made.pos_paint is not None:
                m2.pos_paint = made.pos_paint + (P - made.pos)
            w2.bound.pos = RG.to_model(P, bound.fit.xf)
            w2.bound.height = float(np.ptp(w2.bound.pos[:, 2]))
            w2.made = M.repaint(m2, vs, log=lambda m: None)
        return w2, said, how
    vp = vparts if vparts is not None else np.zeros(len(made.pos), dtype=np.int64)
    wl = BLM.Welded(made, bound, vp)
    Pm = RG.to_model(P, bound.fit.xf)
    wid, first, _ = RG.welded(Pm, F)
    f = wid[F]
    f = f[(f[:, 0] != f[:, 1]) & (f[:, 1] != f[:, 2]) & (f[:, 0] != f[:, 2])]
    Pw, Bw = Pm[first], B[first]
    if op in ("holes", "part", "budget") and len(f) > w.triangles:
        # what the closing added is taken off elsewhere: no point goes from one bone's part to another's, so the joints stay as they are
        keep = np.array([BLM.HAND_KEEP if r in ("hand", "finger") else BLM.HEAD_KEEP if r in ("head", "neck") else 1.0 for r in bound.skel.role])
        n = len(f)
        Pw, f, Bw = CT.cut(Pw, f, w.triangles, keep[Bw], group=Bw)
        said = (said + "; " if op != "budget" else "") + "cut down from %d to %d triangles" % (n, len(f))
    m2, b2, vp2 = BLM.remake(made, bound, vs, wl, Pw, f, Bw, RG._nearest(Pw, wl.pos))
    return w.but(m2, b2, vp2 if vparts is not None else None), said, how


def _caps(ask, P, F, B, names):
    """holes and part: every loop of open edges in the area closed by the playermodel maker's cap_loops (a fan to a new point
    in the loop's middle). The answer is bl/touch.py's."""
    TP = paths.topo()
    if TP is None:
        raise RuntimeError("tools/playermodel_gui (core/topo.py) is not here to close it")
    before = {tuple(sorted(x)) for x in TP.boundary_loops(F)}
    if ask["op"] == "part":
        F = np.delete(F, ask["drop"], axis=0)
    loops = [x for x in TP.boundary_loops(F)]
    c, r = np.array(ask["area"]["c"]), ask["area"]["r"]
    if ask["op"] == "holes":
        shut = [not (np.linalg.norm(P[x] - c, axis=1) <= r).any() for x in loops]
    else:
        shut = [tuple(sorted(x)) in before for x in loops]          # only what the taking out opened
    # a loop that is to stay open is hidden from cap_loops behind a lid of its own, taken off again
    lids = [np.array([[x[0], x[k + 1], x[k]] for k in range(1, len(x) - 1)]) for x, s in zip(loops, shut) if s]
    G = np.concatenate([F] + lids) if lids else F
    n = len(P)
    P2, _, B2, _, G2, caps = TP.cap_loops(P, np.zeros((n, 2)), B, np.zeros((n, 3)), G, np.arange(n), np.zeros((1, 1, 3), dtype=np.uint8))
    F2 = np.concatenate([F, G2[len(G):]])
    return {"filled": caps, "pos": P2, "tris": F2, "bone": [names[b] for b in B2], "points": 0, "moved": 0.0, "most": 0.0}


def _boned(w, B):
    b2 = copy.copy(w.bound)
    B = np.asarray(B, dtype=np.int64)
    wid, first, e = RG.welded(w.bound.pos, w.made.faces)
    own = RG.own_leg(w.bound.skel, w.bound.pos[first], B[first], e)
    b2.bone = np.where((own != B[first])[wid], own[wid], B)
    return w.but(w.made, b2, w.vparts)


def _limb(w, area):
    """The bones with the limb's points (an area of it: "left forearm") on its own bones: the points the pictures' outlines give it, else the
    points nearer to its bones than to any other; each on the nearest of them. Points on another bone of the limb stay there, unless the nearest
    is a bone with no points at all (a shin that hangs on the thigh's)."""
    from mg import parts as PT
    from mg import skel as SKL
    sk, bound = w.bound.skel, w.bound
    s = "L" if area.startswith("left") else "R"
    arm = any(x in area for x in ("arm", "elbow", "wrist", "hand", "shoulder"))
    roles = ("upperarm", "forearm", "hand") if arm else ("thigh", "calf", "foot")
    # the top of a sleeve is the shoulder's, as in a make (rig.PART_ROLES)
    segs = [(b, a, e) for b, a, e in sk.segments if sk.role[b] in roles + (("clavicle",) if arm else ()) and str(sk.side[b]) == s]
    if not segs:
        return bound.bone.copy()
    d = np.stack([SKL.seg_dist(bound.pos, a, e)[0] for _, a, e in segs], axis=1)
    mine = None
    if w.vparts is not None:
        mine = np.isin(w.vparts, [PT.INDEX["%s %s" % (p, s)] for p in (("arm", "hand") if arm else ("leg", "foot"))])
    if mine is None or mine.sum() < 20:
        mine = np.isin(np.argmin(sk.distances(bound.pos)[0], axis=1), [b for b, _, _ in segs])
    B = bound.bone.copy()
    here = np.isin(B, [b for b in range(len(sk.role)) if sk.role[b] in roles + ("finger", "toe") and str(sk.side[b]) == s])
    near = np.array([b for b, _, _ in segs])[np.argmin(d, axis=1)]
    bare = [b for b in {b for b, _, _ in segs} if sk.role[b] in roles and (B == b).sum() < 5]
    go = mine & (~here | np.isin(near, bare))
    B[go] = near[go]
    return B


def write(w: Work, skeleton: str, log=print, blend=True) -> list:
    """The model's files written from a Work: the texture, the .obj, the .mdl, NAME.blend and state.npz."""
    from mg import hullblend as HB
    from mg import pipeline as PL
    M.save(w.made, w.out, w.name)
    rep, _ = PL._write_mdl(skeleton, os.path.join(w.out, w.name + ".mdl"), w.name, w.bound, w.made, os.path.join(w.out, w.name + ".bmp"),
                           folder(w.out, w.name), None, log)
    if not rep["ok"]:
        raise RuntimeError("SMAK's check failed: %s" % "; ".join(rep["errors"]))
    if blend:
        HB.export(w.made, w.bound, w.bound.skel.mdl, w.out, w.name, w.blender, lambda m: None)
    save(w.out, w.name, w.made, w.bound, SimpleNamespace(vparts=w.vparts), skeleton, w.views, w.triangles)
    return _files(w.out, w.name)


def fits(w: Work) -> str | None:
    """None, or why the engine cannot hold it."""
    from mg import repair as RP
    points = len(np.unique(np.round(w.made.pos / 1e-4).astype(np.int64), axis=0))
    if points > RP.POINTS_MOST or len(w.made.faces) > 4000:
        return "%d points and %d triangles, and the engine holds %d and 4000" % (points, len(w.made.faces), RP.POINTS_MOST)
    return None


def work_of(out, name, blender=None):
    """(the Work of a made model, its state file's notes)."""
    made, bound, vs, meta, vparts = load(out, name)
    return Work(made, bound, vparts, vs, meta["triangles"], out, name, blender), meta


def mend(out: str, name: str, area: str, op: str, amount=None, by=None, to=None, blender=None, log=print, anim=None, sides=None) -> dict:
    """One change to one area. Returns {"before", "after" (numbers()), "said", "picture", "with"}. A result the game cannot hold is taken
    back by itself; anything else stays until undo, and the numbers say what it did."""
    from mg import blender as BL
    if op not in OPS:
        raise ValueError("no mend %r; there are: %s" % (op, "; ".join("%s: %s" % kv for kv in OPS.items())))
    if op == "move" and (not isinstance(by, (list, tuple)) or len(by) != 3):
        raise ValueError("move needs by: [to his left, back, up] in units")
    if op == "push" and not amount:
        raise ValueError("push needs an amount in units (below 0: in)")
    w, meta = work_of(out, name, blender)
    if op in NEEDS_BLENDER and BL.find(blender) is None:
        raise RuntimeError("%s needs Blender: %s" % (op, BL.status(blender)))
    s0 = w.judge()
    before = numbers(w.made, w.bound, w.views, area, s0)
    aimed = aim(w.made, w.bound, area, anim)         # (both pictures from one place, wherever the area's points go)
    with Hands(folder(out, name), blender, log) as h:
        w2, said, how = change(w, area, op, h, amount, by, to, s0)
    why = None if w2 is None else fits(w2)
    if w2 is None or why:
        return {"before": before, "after": before, "said": "not changed: " + (why or said), "picture": None, "with": how}
    kept = _keep(out, name)
    try:
        write(w2, meta["skeleton"], log)
        pic = look(out, name, area, sides=sides or None, mdls=[os.path.join(kept, name + ".mdl"), os.path.join(out, name + ".mdl")],
                   labels=["before", "after"], aimed=aimed)
    except BaseException:                 # (a cancelled job as well: the files are never left half written)
        _back(out, name, kept)
        raise
    return {"before": before, "after": numbers(w2.made, w2.bound, w2.views, area if points_of(area, w2.made, w2.bound).any() else None), "said": said,
            "picture": pic, "with": how}


def _tris(F):
    return {tuple(np.roll(f, -int(np.argmin(f)))) for f in F.tolist()}


def _fill(P, B, made, bound):
    """A bone for every point that came back without one: its nearest old point's."""
    no = B < 0
    if no.any():
        B[no] = bound.bone[RG._nearest(P[no], made.pos)]
    return B

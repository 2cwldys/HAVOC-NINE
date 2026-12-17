"""The MakeHuman base body (MPFB 2's CC0 assets, mg/base_files.json, fetched into model/base by setup --with-blender or
h9modelgen.py --fetch-base): its points, its quads, its joints, its shape targets and the weights of its default rig, read with
numpy alone. MPFB's own code is not used: only its data.

    Base.load()             the body, cached as model/base/base_cache.npz after the first read
    base.shape(params)      the points with the targets applied (params: gender, muscle, weight and the measure targets, each
                            -1..1 or 0..1 as PARAMS says)
    base.posed(V, arms, legs)   the arms turned up or down about the shoulders and the legs apart or together about the hips
                            (degrees, positive: away from the body), through the default rig's weights
    base.to_work(V)         MakeHuman's frame (Y up, facing +Z, decimetres) to h9modelgen's working frame (Z up, facing -Y)

MakeHuman's frame and the working frame both have the character's left at +X.
ASCII only.
"""
from __future__ import annotations

import gzip
import json
from dataclasses import dataclass, field
from pathlib import Path

import numpy as np

from mg import paths

ROOT = paths.HERE / "model" / "base"
MANIFEST = Path(__file__).resolve().parent / "base_files.json"
CACHE = "base_cache.npz"
ETHNIC = ("african", "asian", "caucasian")
LEVELS = ("min", "average", "max")
# the measure targets fitted to the pictures: name -> the file stem of its pair (decr at -1, incr at +1)
MEASURES = {
    "upperarm_length": "arms/measure-upperarm-length", "lowerarm_length": "arms/measure-lowerarm-length",
    "upperarm_circ": "arms/measure-upperarm-circ", "upperleg_height": "legs/measure-upperleg-height",
    "lowerleg_height": "legs/measure-lowerleg-height", "thigh_circ": "legs/measure-thigh-circ", "calf_circ": "legs/measure-calf-circ",
    "hip_horiz": "hip/hip-scale-horiz", "hip_depth": "hip/hip-scale-depth", "torso_horiz": "torso/torso-scale-horiz",
    "torso_depth": "torso/torso-scale-depth", "shoulder_dist": "torso/measure-shoulder-dist", "waist_circ": "torso/measure-waist-circ",
    "bust_circ": "torso/measure-bust-circ", "neck_circ": "neck/measure-neck-circ", "head_horiz": "head/head-scale-horiz",
    "head_vert": "head/head-scale-vert", "head_depth": "head/head-scale-depth",
}
# the macro sliders, 0..1 (0.5 the default human); the measures are -1..1 (0 none)
MACROS = ("gender", "muscle", "weight")


def available() -> bool:
    from mg import fetch
    return fetch.present(ROOT, fetch.manifest(MANIFEST))


def status() -> str:
    return "ready in %s" % ROOT if available() else "not fetched (h9modelgen.py --fetch-base, or setup --with-blender)"


def fetch(log=print) -> bool:
    from mg import fetch as FE
    return FE.fetch_all(ROOT, FE.manifest(MANIFEST), log)


def _read_obj(path: Path):
    """(points (n, 3), faces per group {group: [[i, j, k, l], ...]}, uv points, uv faces per group)."""
    V, groups, g = [], {}, None
    with open(path, "r", encoding="ascii", errors="replace") as f:
        for line in f:
            if line.startswith("v "):
                V.append([float(x) for x in line.split()[1:4]])
            elif line.startswith("g "):
                g = line.split()[1]
            elif line.startswith("f ") and g is not None:
                groups.setdefault(g, []).append([int(t.split("/")[0]) - 1 for t in line.split()[1:]])
    return np.asarray(V, dtype=np.float64), groups


def _read_target(path: Path, n: int) -> np.ndarray:
    D = np.zeros((n, 3), dtype=np.float32)
    with gzip.open(path, "rt", encoding="ascii", errors="replace") as f:
        for line in f:
            bits = line.split()
            if len(bits) != 4 or bits[0].startswith("#"):
                continue
            i = int(bits[0])
            if 0 <= i < n:
                D[i] = (float(bits[1]), float(bits[2]), float(bits[3]))
    return D


def _macro_files():
    out = []
    for e in ETHNIC:
        for g in ("female", "male"):
            out.append(("eth:%s:%s" % (e, g), "targets/macrodetails/%s-%s-young.target.gz" % (e, g)))
    for g in ("female", "male"):
        for m in LEVELS:
            for w in LEVELS:
                out.append(("uni:%s:%s:%s" % (g, m, w), "targets/macrodetails/universal-%s-young-%smuscle-%sweight.target.gz" % (g, m, w)))
    return out


def _build_cache(root: Path) -> dict:
    V, groups = _read_obj(root / "3dobjs" / "base.obj")
    n = len(V)
    body = np.asarray(groups["body"], dtype=np.int64)
    joints = {k[len("joint-"):]: np.unique(np.asarray(v).reshape(-1)) for k, v in groups.items() if k.startswith("joint-")}
    names, deltas = [], []
    for key, rel in _macro_files():
        names.append(key)
        deltas.append(_read_target(root / rel, n))
    for key, stem in MEASURES.items():
        for d in ("decr", "incr"):
            names.append("m:%s:%s" % (key, d))
            deltas.append(_read_target(root / "targets" / (stem + "-%s.target.gz" % d), n))
    rig = json.loads((root / "rigs" / "standard" / "rig.default.json").read_text(encoding="utf-8"))
    wj = json.loads((root / "rigs" / "standard" / "weights.default.json").read_text(encoding="utf-8"))["weights"]
    bones = sorted(rig)
    W = np.zeros((n, len(bones)), dtype=np.float32)
    for bi, b in enumerate(bones):
        for vi, w in wj.get(b, []):
            if 0 <= vi < n:
                W[vi, bi] = w
    jn = sorted(joints)
    jv = np.full((len(jn), max(len(v) for v in joints.values())), -1, dtype=np.int64)
    for i, k in enumerate(jn):
        jv[i, :len(joints[k])] = joints[k]
    return {"V": V, "body": body, "tnames": np.asarray(names), "T": np.stack(deltas), "bones": np.asarray(bones),
            "W": W, "jnames": np.asarray(jn), "jverts": jv, "rig": np.asarray(json.dumps(rig))}


@dataclass
class Base:
    V: np.ndarray               # (n, 3) every point of base.obj (the body's and the helpers'), MakeHuman's frame
    quads: np.ndarray           # (q, 4) the body's faces
    T: np.ndarray               # (t, n, 3) the targets' deltas
    tnames: list
    W: np.ndarray               # (n, b) the default rig's weights
    bones: list
    rig: dict
    jnames: list
    jverts: np.ndarray
    used: np.ndarray = field(default=None)   # the body's points (the indices its quads use)

    @staticmethod
    def load(root: Path | None = None) -> "Base":
        root = Path(root or ROOT)
        cache = root / CACHE
        if cache.is_file():
            z = np.load(cache, allow_pickle=False)
            d = {k: z[k] for k in z.files}
        else:
            d = _build_cache(root)
            np.savez_compressed(cache, **d)
        quads = d["body"].astype(np.int64)
        b = Base(d["V"].astype(np.float64), quads, d["T"].astype(np.float32), [str(x) for x in d["tnames"]], d["W"].astype(np.float32),
                 [str(x) for x in d["bones"]], json.loads(str(d["rig"])), [str(x) for x in d["jnames"]], d["jverts"])
        b.used = np.unique(quads.reshape(-1))
        return b

    # ---- the shape
    def weights(self, params: dict) -> np.ndarray:
        """The weight of every target for the sliders (MakeHuman's macro rule, the age young, the three ethnic groups equal)."""
        g = float(np.clip(params.get("gender", 0.5), 0.0, 1.0))
        lv = {}
        for k in ("muscle", "weight"):
            x = float(np.clip(params.get(k, 0.5), 0.0, 1.0))
            lv[k] = {"min": max(0.0, (0.5 - x) * 2.0), "max": max(0.0, (x - 0.5) * 2.0)}
            lv[k]["average"] = 1.0 - lv[k]["min"] - lv[k]["max"]
        gw = {"female": 1.0 - g, "male": g}
        w = np.zeros(len(self.tnames), dtype=np.float64)
        for i, nm in enumerate(self.tnames):
            bits = nm.split(":")
            if bits[0] == "eth":
                w[i] = gw[bits[2]] / 3.0
            elif bits[0] == "uni":
                w[i] = gw[bits[1]] * lv["muscle"][bits[2]] * lv["weight"][bits[3]]
            elif bits[0] == "m":
                x = float(np.clip(params.get(bits[1], 0.0), -1.0, 1.0))
                w[i] = max(0.0, -x) if bits[2] == "decr" else max(0.0, x)
        return w

    def shape(self, params: dict) -> np.ndarray:
        w = self.weights(params)
        on = np.nonzero(w > 1e-6)[0]
        V = self.V.copy()
        if len(on):
            V += np.tensordot(w[on], self.T[on].astype(np.float64), axes=1)
        return V

    def joint(self, V: np.ndarray, name: str) -> np.ndarray:
        i = self.jnames.index(name)
        idx = self.jverts[i]
        return V[idx[idx >= 0]].mean(axis=0)

    def bone_head(self, V: np.ndarray, bone: str) -> np.ndarray:
        h = self.rig[bone]["head"]
        if h.get("strategy") == "CUBE":
            return self.joint(V, h["cube_name"][len("joint-"):])
        if h.get("vertex_indices"):
            return V[np.asarray(h["vertex_indices"])].mean(axis=0)
        return np.asarray(h.get("default_position", (0.0, 0.0, 0.0)), dtype=np.float64)

    def _below(self, bone: str) -> list:
        out, todo = [], [bone]
        while todo:
            b = todo.pop()
            out.append(b)
            todo += [c for c, d in self.rig.items() if d.get("parent") == b]
        return out

    def chain_weight(self, bone: str) -> np.ndarray:
        """Per point, how much it follows the bone and every bone under it (0..1)."""
        idx = [self.bones.index(b) for b in self._below(bone) if b in self.bones]
        return np.clip(self.W[:, idx].sum(axis=1), 0.0, 1.0).astype(np.float64)

    def posed(self, V: np.ndarray, arms: float = 0.0, legs: float = 0.0, arms_r: float | None = None, legs_r: float | None = None) -> np.ndarray:
        """The arms turned about the shoulders and the legs about the hips, in the body's front plane (about MakeHuman's Z):
        positive degrees lift an arm away from the body (toward a T) and spread a leg."""
        out = V.copy()
        for bone, deg, sign in (("upperarm01.L", arms, 1.0), ("upperarm01.R", arms if arms_r is None else arms_r, -1.0),
                                ("upperleg01.L", legs, 1.0), ("upperleg01.R", legs if legs_r is None else legs_r, -1.0)):
            if abs(deg) < 1e-6 or bone not in self.rig:
                continue
            c = self.bone_head(V, bone)
            a = np.radians(deg) * sign
            R = np.array([[np.cos(a), -np.sin(a), 0.0], [np.sin(a), np.cos(a), 0.0], [0.0, 0.0, 1.0]])
            s = self.chain_weight(bone)[:, None]
            out = out + s * (((out - c) @ R.T + c) - out)
        return out

    # ---- frames
    @staticmethod
    def to_work(V: np.ndarray) -> np.ndarray:
        V = np.asarray(V, dtype=np.float64)
        return np.stack([V[..., 0], -V[..., 2], V[..., 1]], axis=-1)

    def tris(self) -> np.ndarray:
        q = self.quads
        return np.concatenate([q[:, [0, 1, 2]], q[:, [0, 2, 3]]])

    def part_mask(self, V: np.ndarray, part: str) -> np.ndarray:
        """Points of a part by the rig's weights: head (head, neck's top, face), hands (wrists and fingers), feet."""
        bones = {"head": ["head"], "hands": ["wrist.L", "wrist.R"], "feet": ["foot.L", "foot.R"]}[part]
        w = np.zeros(len(V))
        for b in bones:
            if b in self.rig:
                w = np.maximum(w, self.chain_weight(b))
        return w

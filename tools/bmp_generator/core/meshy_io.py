"""Reads what Meshy hands out: a .glb (or .gltf) with its base colour picture inside, an .obj with its .mtl and picture, or an .fbx
(core.fbx_scene, a reader of its own: binary or text FBX, the picture from the file or beside it).

No library: the glTF container is a JSON chunk and a binary chunk, and an OBJ is text. Only the geometry and the base colour
picture are read; Meshy's PBR maps (normal, metallic, roughness) mean nothing to a GoldSrc model and are ignored.

Result is a SourceMesh in the program's own frame, Z up with the character facing -Y and his left on +X, which is the donor's frame
(a glTF file is Y up facing +Z, an OBJ from Meshy is the same). UVs are image coordinates: (0, 0) is the top left of the picture.
ASCII only.
"""
from __future__ import annotations

import base64
import io
import json
import os
import re
import struct
from dataclasses import dataclass, field

import numpy as np
from PIL import Image

_COMPONENT = {5120: np.int8, 5121: np.uint8, 5122: np.int16, 5123: np.uint16, 5125: np.uint32, 5126: np.float32}
_NCOMP = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}


@dataclass
class SourceMesh:
    pos: np.ndarray                 # (n, 3) float64
    uv: np.ndarray                  # (n, 2) float64, image coordinates, (0, 0) top left
    faces: np.ndarray               # (m, 3) int
    texture: Image.Image | None     # RGB (alpha dropped onto white), or None when the file has none
    color: np.ndarray | None = None  # (n, 3) float 0..1 vertex colours when present
    name: str = ""
    notes: list = field(default_factory=list)

    @property
    def tri_count(self) -> int:
        return len(self.faces)


def y_up_to_z_up(p: np.ndarray) -> np.ndarray:
    """glTF / Meshy (Y up, facing +Z) to the donor's frame (Z up, facing -Y): a quarter turn about X."""
    out = np.empty_like(p)
    out[..., 0] = p[..., 0]
    out[..., 1] = -p[..., 2]
    out[..., 2] = p[..., 1]
    return out


def flatten_alpha(img: Image.Image) -> Image.Image:
    if img.mode in ("RGBA", "LA", "P"):
        img = img.convert("RGBA")
        bg = Image.new("RGBA", img.size, (255, 255, 255, 255))
        bg.alpha_composite(img)
        return bg.convert("RGB")
    return img.convert("RGB")


# ---- glTF -----------------------------------------------------------------------------------------------------------
def _read_glb(path: str):
    with open(path, "rb") as f:
        data = f.read()
    if data[:4] == b"glTF":
        ver, total = struct.unpack_from("<II", data, 4)
        p = 12
        js, binchunk = None, b""
        while p + 8 <= len(data):
            clen, ctype = struct.unpack_from("<II", data, p)
            body = data[p + 8:p + 8 + clen]
            if ctype == 0x4E4F534A:
                js = json.loads(body.decode("utf-8"))
            elif ctype == 0x004E4942 and not binchunk:
                binchunk = bytes(body)
            p += 8 + clen
        if js is None:
            raise ValueError("%s: no JSON chunk" % path)
        return js, [binchunk]
    js = json.loads(data.decode("utf-8"))
    base = os.path.dirname(path)
    bufs = []
    for b in js.get("buffers", []):
        uri = b.get("uri", "")
        if uri.startswith("data:"):
            bufs.append(base64.b64decode(uri.split(",", 1)[1]))
        else:
            with open(os.path.join(base, _unquote(uri)), "rb") as f:
                bufs.append(f.read())
    return js, bufs


def _unquote(u: str) -> str:
    from urllib.parse import unquote
    return unquote(u)


def _accessor(js, bufs, idx):
    a = js["accessors"][idx]
    n = _NCOMP[a["type"]]
    dt = np.dtype(_COMPONENT[a["componentType"]]).newbyteorder("<")
    count = a["count"]
    if "bufferView" not in a:
        return np.zeros((count, n), dtype=np.float64)
    bv = js["bufferViews"][a["bufferView"]]
    buf = bufs[bv.get("buffer", 0)]
    off = bv.get("byteOffset", 0) + a.get("byteOffset", 0)
    stride = bv.get("byteStride", 0) or n * dt.itemsize
    if stride == n * dt.itemsize:
        arr = np.frombuffer(buf, dtype=dt, count=count * n, offset=off).reshape(count, n)
    else:
        raw = np.frombuffer(buf, dtype=np.uint8, count=stride * (count - 1) + n * dt.itemsize, offset=off)
        arr = np.lib.stride_tricks.as_strided(raw, shape=(count, n * dt.itemsize), strides=(stride, 1)).copy()
        arr = arr.view(dt).reshape(count, n)
    arr = arr.astype(np.float64)
    if a.get("normalized"):
        info = np.iinfo(_COMPONENT[a["componentType"]])
        arr = np.maximum(arr / float(info.max), -1.0) if info.min < 0 else arr / float(info.max)
    return arr


def _node_matrix(node):
    if "matrix" in node:
        return np.array(node["matrix"], dtype=np.float64).reshape(4, 4).T
    t = np.array(node.get("translation", [0, 0, 0]), dtype=np.float64)
    q = np.array(node.get("rotation", [0, 0, 0, 1]), dtype=np.float64)
    s = np.array(node.get("scale", [1, 1, 1]), dtype=np.float64)
    x, y, z, w = q
    r = np.array([[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)],
                  [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
                  [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]])
    m = np.eye(4)
    m[:3, :3] = r * s
    m[:3, 3] = t
    return m


def _gltf_image(js, bufs, base_dir, tex_index):
    tex = js["textures"][tex_index]
    img = js["images"][tex["source"]]
    if "bufferView" in img:
        bv = js["bufferViews"][img["bufferView"]]
        raw = bufs[bv.get("buffer", 0)][bv.get("byteOffset", 0):bv.get("byteOffset", 0) + bv["byteLength"]]
        return Image.open(io.BytesIO(raw))
    uri = img.get("uri", "")
    if uri.startswith("data:"):
        return Image.open(io.BytesIO(base64.b64decode(uri.split(",", 1)[1])))
    return Image.open(os.path.join(base_dir, _unquote(uri)))


def load_gltf(path: str) -> SourceMesh:
    js, bufs = _read_glb(path)
    base_dir = os.path.dirname(path)
    scene = js["scenes"][js.get("scene", 0)] if js.get("scenes") else {"nodes": list(range(len(js.get("nodes", []))))}
    prims = []

    def visit(ni, parent):
        node = js["nodes"][ni]
        m = parent @ _node_matrix(node)
        if "mesh" in node:
            for pr in js["meshes"][node["mesh"]]["primitives"]:
                prims.append((pr, m))
        for c in node.get("children", []):
            visit(c, m)

    for ni in scene.get("nodes", []):
        visit(ni, np.eye(4))
    if not prims:
        for mesh in js.get("meshes", []):
            for pr in mesh["primitives"]:
                prims.append((pr, np.eye(4)))
    if not prims:
        raise ValueError("%s has no mesh" % path)

    P, U, F, C = [], [], [], []
    base = 0
    texture = None
    notes = []
    for pr, m in prims:
        if pr.get("mode", 4) != 4:
            notes.append("skipped a primitive that is not a triangle list")
            continue
        at = pr["attributes"]
        pos = _accessor(js, bufs, at["POSITION"])
        pos = pos @ m[:3, :3].T + m[:3, 3]
        n = len(pos)
        uv = _accessor(js, bufs, at["TEXCOORD_0"]) if "TEXCOORD_0" in at else np.zeros((n, 2))
        if "indices" in pr:
            idx = _accessor(js, bufs, pr["indices"]).astype(np.int64).reshape(-1)
        else:
            idx = np.arange(n, dtype=np.int64)
        faces = idx[: len(idx) // 3 * 3].reshape(-1, 3) + base
        if np.linalg.det(m[:3, :3]) < 0:
            faces = faces[:, ::-1]
        P.append(pos)
        U.append(uv)
        F.append(faces)
        if "COLOR_0" in at:
            c = _accessor(js, bufs, at["COLOR_0"])[:, :3]
            C.append(c)
        else:
            C.append(None)
        if texture is None and pr.get("material") is not None:
            mat = js.get("materials", [])[pr["material"]]
            bct = mat.get("pbrMetallicRoughness", {}).get("baseColorTexture")
            if bct is not None:
                try:
                    texture = flatten_alpha(_gltf_image(js, bufs, base_dir, bct["index"]))
                except Exception as e:  # noqa: BLE001
                    notes.append("could not read the base colour picture: %s" % e)
        base += n
    pos = y_up_to_z_up(np.concatenate(P))
    uv = np.concatenate(U)
    uv = np.stack([uv[:, 0], uv[:, 1]], axis=1)          # glTF's (0, 0) is already the top left of the picture
    color = None
    if C and all(c is not None for c in C):
        color = np.concatenate(C)
    if len(prims) > 1:
        notes.append("%d parts were joined into one mesh" % len(prims))
    return SourceMesh(pos, uv, np.concatenate(F), texture, color, os.path.splitext(os.path.basename(path))[0], notes)


# ---- OBJ ------------------------------------------------------------------------------------------------------------
def _mtl_texture(obj_path: str, mtl_name: str):
    mtl = os.path.join(os.path.dirname(obj_path), mtl_name)
    if not os.path.isfile(mtl):
        return None
    best = None
    with open(mtl, "r", errors="replace") as f:
        for line in f:
            t = line.strip().split(None, 1)
            if len(t) == 2 and t[0].lower() == "map_kd":
                best = t[1].split()[-1]
                break
    if best:
        p = os.path.join(os.path.dirname(obj_path), best.replace("\\", os.sep))
        if os.path.isfile(p):
            return p
    return None


def load_obj(path: str) -> SourceMesh:
    pos, uvs, corners = [], [], []
    mtl = None
    with open(path, "r", errors="replace") as f:
        for line in f:
            if not line or line[0] == "#":
                continue
            t = line.split()
            if not t:
                continue
            k = t[0]
            if k == "v":
                pos.append([float(x) for x in t[1:4]])
            elif k == "vt":
                uvs.append([float(x) for x in t[1:3]])
            elif k == "mtllib" and mtl is None:
                mtl = line.split(None, 1)[1].strip()
            elif k == "f":
                face = []
                for tok in t[1:]:
                    parts = tok.split("/")
                    vi = int(parts[0])
                    ti = int(parts[1]) if len(parts) > 1 and parts[1] else 0
                    vi = vi - 1 if vi > 0 else len(pos) + vi
                    ti = (ti - 1 if ti > 0 else len(uvs) + ti) if ti else -1
                    face.append((vi, ti))
                for i in range(1, len(face) - 1):
                    corners.append((face[0], face[i], face[i + 1]))
    if not pos or not corners:
        raise ValueError("%s has no geometry" % path)
    pos = np.array(pos, dtype=np.float64)
    uvs = np.array(uvs, dtype=np.float64) if uvs else np.zeros((1, 2))
    # one output vertex per distinct (position, uv) pair
    keymap, outp, outu, faces = {}, [], [], []
    for tri in corners:
        row = []
        for vi, ti in tri:
            key = (vi, ti)
            j = keymap.get(key)
            if j is None:
                j = len(outp)
                keymap[key] = j
                outp.append(pos[vi])
                u = uvs[ti] if ti >= 0 else (0.0, 0.0)
                outu.append((u[0], 1.0 - u[1]))              # OBJ's v runs up; the picture's runs down
            row.append(j)
        faces.append(row)
    tex_path = _mtl_texture(path, mtl) if mtl else None
    if tex_path is None:
        folder = os.path.dirname(path)
        stem = os.path.splitext(os.path.basename(path))[0].lower()
        cands = [n for n in sorted(os.listdir(folder)) if n.lower().endswith((".png", ".jpg", ".jpeg", ".bmp", ".tga"))]
        pick = [n for n in cands if stem in n.lower() and "normal" not in n.lower() and "metal" not in n.lower() and "rough" not in n.lower()]
        pick = pick or [n for n in cands if not re.search(r"normal|metal|rough|orm|emiss", n, re.I)]
        if pick:
            tex_path = os.path.join(folder, pick[0])
    texture = flatten_alpha(Image.open(tex_path)) if tex_path else None
    notes = [] if texture is not None else ["no base colour picture was found beside the OBJ"]
    return SourceMesh(y_up_to_z_up(np.array(outp)), np.array(outu), np.array(faces, dtype=np.int64), texture, None,
                      os.path.splitext(os.path.basename(path))[0], notes)


def load(path: str, texture_path: str | None = None) -> SourceMesh:
    ext = os.path.splitext(path)[1].lower()
    if ext in (".glb", ".gltf"):
        m = load_gltf(path)
    elif ext == ".obj":
        m = load_obj(path)
    elif ext == ".fbx":
        from .fbx_scene import load_fbx  # fbx_scene imports this module, so the import waits until it is needed
        m = load_fbx(path)
    else:
        raise ValueError("%s: expected .glb, .gltf, .obj or .fbx" % path)
    if texture_path:
        m.texture = flatten_alpha(Image.open(texture_path))
    return m

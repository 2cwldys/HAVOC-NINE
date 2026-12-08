"""One door for every model file the program takes: .glb .gltf .obj .fbx .stl .ply, .dae (text COLLADA) and a GoldSrc .mdl.

load_model(path, texture_path=None) returns a SourceMesh (core.meshy_io) whatever the file was. Files with no UVs (STL, many PLY)
come with no picture: the program paints them one flat colour. A picture given by the user replaces the one in the file.
ASCII only.
"""
from __future__ import annotations

import os
import re
import struct

import numpy as np
from PIL import Image

from . import meshy_io
from .fbx_scene import load_fbx
from .meshy_io import SourceMesh, flatten_alpha, y_up_to_z_up

EXTENSIONS = (".glb", ".gltf", ".obj", ".fbx", ".stl", ".ply", ".dae", ".mdl")
GREY = (150, 150, 150)
SKIP_PICTURE = re.compile(r"normal|metal|rough|orm|emiss|height|bump|spec", re.I)


def _flat(pos, faces, name, note):
    uv = np.full((len(pos), 2), 0.5)
    return SourceMesh(pos, uv, faces, Image.new("RGB", (8, 8), GREY), None, name, [note])


def load_stl(path):
    d = open(path, "rb").read()
    name = os.path.splitext(os.path.basename(path))[0]
    n = struct.unpack_from("<I", d, 80)[0] if len(d) >= 84 else 0
    if n > 0 and len(d) == 84 + 50 * n:
        dt = np.dtype([("n", "<f4", 3), ("v", "<f4", (3, 3)), ("a", "<u2")])
        a = np.frombuffer(d, dtype=dt, count=n, offset=84)
        tri = a["v"].astype(np.float64).reshape(-1, 3)
    else:
        txt = d.decode("latin-1")
        tri = np.array([[float(x) for x in m.groups()] for m in re.finditer(r"vertex\s+(\S+)\s+(\S+)\s+(\S+)", txt)])
    if len(tri) < 3:
        raise ValueError("%s has no triangles" % path)
    uniq, inv = np.unique(np.round(tri, 5), axis=0, return_inverse=True)
    faces = inv.reshape(-1, 3)
    return _flat(y_up_to_z_up(uniq), faces, name, "an STL has no UVs or colours: it is painted one flat grey")


_PLY_TYPES = {"char": "i1", "uchar": "u1", "short": "i2", "ushort": "u2", "int": "i4", "uint": "u4", "float": "f4", "double": "f8",
              "int8": "i1", "uint8": "u1", "int16": "i2", "uint16": "u2", "int32": "i4", "uint32": "u4", "float32": "f4",
              "float64": "f8"}
_UV_NAMES = (("s", "t"), ("u", "v"), ("texture_u", "texture_v"))


def load_ply(path):
    d = open(path, "rb").read()
    hend = d.index(b"end_header")
    end = d.index(b"\n", hend) + 1
    head = d[:end].decode("latin-1").splitlines()
    fmt = [l.split()[1] for l in head if l.startswith("format")][0]
    elems, cur = [], None
    for l in head:
        t = l.split()
        if t and t[0] == "element":
            cur = [t[1], int(t[2]), []]
            elems.append(cur)
        elif t and t[0] == "property" and cur is not None:
            cur[2].append(t[1:])
    pos = col = uv = None
    faces = []

    def vertex_block(names, get):
        nonlocal pos, col, uv
        pos = np.stack([get("x"), get("y"), get("z")], 1).astype(np.float64)
        if "red" in names:
            col = np.stack([get("red"), get("green"), get("blue")], 1) / 255.0
        for a, b in _UV_NAMES:
            if a in names:
                uv = np.stack([get(a), 1.0 - get(b)], 1).astype(np.float64)
                break

    if fmt == "ascii":
        toks = d[end:].decode("latin-1").split()
        p = 0
        for name, cnt, props in elems:
            rows = []
            for _ in range(cnt):
                row = {}
                for pr in props:
                    if pr[0] == "list":
                        k = int(toks[p])
                        p += 1
                        row[pr[3]] = [int(x) for x in toks[p:p + k]]
                        p += k
                    else:
                        row[pr[1]] = float(toks[p])
                        p += 1
                rows.append(row)
            if name == "vertex" and rows:
                vertex_block(rows[0].keys(), lambda k: np.array([r[k] for r in rows]))
            elif name == "face":
                for r in rows:
                    ix = r.get("vertex_indices") or r.get("vertex_index")
                    for i in range(1, len(ix) - 1):
                        faces.append((ix[0], ix[i], ix[i + 1]))
    else:
        E = "<" if "little" in fmt else ">"
        p = end
        for name, cnt, props in elems:
            if any(pr[0] == "list" for pr in props):
                for _ in range(cnt):
                    for pr in props:
                        if pr[0] == "list":
                            ct = np.dtype(E + _PLY_TYPES[pr[1]])
                            k = int(np.frombuffer(d, dtype=ct, count=1, offset=p)[0])
                            p += ct.itemsize
                            it = np.dtype(E + _PLY_TYPES[pr[2]])
                            ix = np.frombuffer(d, dtype=it, count=k, offset=p).astype(np.int64)
                            p += k * it.itemsize
                            if pr[3] in ("vertex_indices", "vertex_index"):
                                for i in range(1, k - 1):
                                    faces.append((ix[0], ix[i], ix[i + 1]))
                        else:
                            p += np.dtype(_PLY_TYPES[pr[0]]).itemsize
            else:
                dt = np.dtype([(pr[1], E + _PLY_TYPES[pr[0]]) for pr in props])
                a = np.frombuffer(d, dtype=dt, count=cnt, offset=p)
                p += dt.itemsize * cnt
                if name == "vertex":
                    vertex_block(a.dtype.names, lambda k: a[k].astype(np.float64))
    if pos is None or not faces:
        raise ValueError("%s has no geometry" % path)
    faces = np.array(faces, dtype=np.int64)
    name = os.path.splitext(os.path.basename(path))[0]
    pos = y_up_to_z_up(pos)
    if uv is not None:
        return SourceMesh(pos, uv, faces, None, col, name, [])
    if col is not None:
        return _bake_vertex_colours(pos, faces, col, name)
    return _flat(pos, faces, name, "the PLY has no UVs or colours: it is painted one flat grey")


def _bake_vertex_colours(pos, faces, col, name):
    """Gives each triangle one cell of a picture, flat coloured with the mean of its three vertex colours."""
    nf = len(faces)
    side = int(np.ceil(np.sqrt(nf)))
    img = np.zeros((side, side, 3), dtype=np.uint8)
    newpos, newuv, newfaces = [], [], []
    for i, f in enumerate(faces):
        cx, cy = i % side, i // side
        img[cy, cx] = np.clip(col[f].mean(0) * 255, 0, 255).astype(np.uint8)
        u, v = (cx + 0.5) / side, (cy + 0.5) / side
        for k in f:
            newfaces.append(len(newpos))
            newpos.append(pos[k])
            newuv.append((u, v))
    return SourceMesh(np.array(newpos), np.array(newuv), np.array(newfaces, dtype=np.int64).reshape(-1, 3),
                      Image.fromarray(img), None, name, ["vertex colours were baked into a picture, one cell per triangle"])


def load_dae(path):
    import xml.etree.ElementTree as ET
    root = ET.parse(path).getroot()
    ns = root.tag.split("}")[0].strip("{") if root.tag.startswith("{") else ""

    def q(t):
        return "{%s}%s" % (ns, t) if ns else t

    sources = {}
    for s in root.iter(q("source")):
        fa = s.find(q("float_array"))
        if fa is not None and fa.text:
            acc = s.find(q("technique_common") + "/" + q("accessor"))
            stride = int(acc.get("stride", 3)) if acc is not None else 3
            sources[s.get("id")] = np.array(fa.text.split(), dtype=np.float64).reshape(-1, stride)
    P, U, F = [], [], []
    for mesh in root.iter(q("mesh")):
        verts = {v.get("id"): v for v in mesh.iter(q("vertices"))}
        for tri in list(mesh.iter(q("triangles"))) + list(mesh.iter(q("polylist"))):
            ins = {}
            for i in tri.findall(q("input")):
                ins[i.get("semantic")] = (i.get("source").lstrip("#"), int(i.get("offset", 0)))
            stride = max(o for _, o in ins.values()) + 1
            p = np.array(tri.find(q("p")).text.split(), dtype=np.int64).reshape(-1, stride)
            vs, vo = ins["VERTEX"]
            psrc = None
            vnode = verts.get(vs)
            if vnode is not None:
                for i in vnode.findall(q("input")):
                    if i.get("semantic") == "POSITION":
                        psrc = sources[i.get("source").lstrip("#")]
            tc = ins.get("TEXCOORD")
            uvs = sources[tc[0]] if tc else None
            vc = tri.find(q("vcount"))
            counts = [int(x) for x in vc.text.split()] if vc is not None and vc.text else [3] * (len(p) // 3)
            k = 0
            for c in counts:
                ids = []
                for j in range(c):
                    row = p[k + j]
                    P.append(psrc[row[vo]])
                    U.append((uvs[row[tc[1]]][0], 1.0 - uvs[row[tc[1]]][1]) if tc else (0.5, 0.5))
                    ids.append(len(P) - 1)
                for j in range(1, c - 1):
                    F.append((ids[0], ids[j], ids[j + 1]))
                k += c
    if not P:
        raise ValueError("%s has no triangles" % path)
    name = os.path.splitext(os.path.basename(path))[0]
    folder = os.path.dirname(path)
    cands = [n for n in sorted(os.listdir(folder)) if n.lower().endswith((".png", ".jpg", ".jpeg", ".bmp", ".tga"))]
    cands = [n for n in cands if not SKIP_PICTURE.search(n)]
    tex = flatten_alpha(Image.open(os.path.join(folder, cands[0]))) if cands else Image.new("RGB", (8, 8), GREY)
    return SourceMesh(y_up_to_z_up(np.array(P)), np.array(U), np.array(F, dtype=np.int64), tex, None, name,
                      [] if cands else ["no picture beside the DAE: painted flat grey"])


def load_mdl(path):
    """The weapon of a GoldSrc .mdl (a stock v_, p_ or w_ model) in its first pose: the arms of a v_ model are left out, and every
    picture is packed side by side into one."""
    from .donor import Donor
    d = Donor(path)
    mo = d.parts.bodies[0].models[0]
    w = d.rest()
    wv = np.einsum("nab,nb->na", w[mo.vbone][:, :, :3], mo.verts.astype(np.float64)) + w[mo.vbone][:, :, 3]
    texs = d.parts.textures
    used = sorted({d.tex_of(me.skinref) for me in mo.meshes if d.is_weapon_mesh(me) and len(me.tris)})
    if not used:
        raise ValueError("%s: no weapon geometry in this model" % os.path.basename(path))
    xoff, x = {}, 0
    for i in used:
        xoff[i] = x
        x += texs[i].pixels.shape[1]
    height = max(texs[i].pixels.shape[0] for i in used)
    atlas = Image.new("RGB", (x, height), GREY)
    for i in used:
        t = texs[i]
        rgb = t.palette[t.pixels]
        if t.flags & 0x40:                      # masked: index 255 is a hole, not blue
            rgb = np.where((t.pixels == 255)[..., None], np.array(GREY, dtype=np.uint8), rgb)
        atlas.paste(Image.fromarray(rgb.astype(np.uint8), "RGB"), (xoff[i], 0))
    key, pos, uv, faces = {}, [], [], []
    for me in mo.meshes:
        if not (d.is_weapon_mesh(me) and len(me.tris)):
            continue
        ti = d.tex_of(me.skinref)
        corner = []
        for tri in me.tris[:, ::-1]:            # the engine winds clockwise; the program wants counter-clockwise
            row = []
            for v, _n, s_, t_ in tri:
                k = (int(v), ti, int(s_), int(t_))
                if k not in key:
                    key[k] = len(pos)
                    pos.append(wv[int(v)])
                    uv.append(((s_ + xoff[ti]) / float(x), t_ / float(height)))   # 0..1 of the packed picture, as bake.py wants
                row.append(key[k])
            corner.append(row)
        faces.extend(corner)
    notes = ["a stock model: %d triangles, %d picture%s%s" % (len(faces), len(used), "" if len(used) == 1 else "s", " packed into one" if len(used) > 1 else "")]
    return SourceMesh(np.asarray(pos, dtype=np.float64), np.asarray(uv, dtype=np.float64), np.asarray(faces, dtype=np.int64), atlas, None,
                      os.path.splitext(os.path.basename(path))[0], notes)


def load_model(path, texture_path=None):
    ext = os.path.splitext(path)[1].lower()
    if ext in (".glb", ".gltf", ".obj"):
        m = meshy_io.load(path)
    elif ext == ".fbx":
        m = load_fbx(path)
    elif ext == ".stl":
        m = load_stl(path)
    elif ext == ".ply":
        m = load_ply(path)
    elif ext == ".dae":
        m = load_dae(path)
    elif ext == ".mdl":
        m = load_mdl(path)
    else:
        raise ValueError("%s: this program reads %s" % (os.path.basename(path), " ".join(EXTENSIONS)))
    if texture_path:
        m.texture = flatten_alpha(Image.open(texture_path))
    if m.texture is None:
        m.texture = Image.new("RGB", (8, 8), GREY)
        m.notes.append("no picture: painted flat grey")
    return m

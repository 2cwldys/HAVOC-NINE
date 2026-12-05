"""FBX scene to a SourceMesh: every mesh of the file placed by its model transforms, triangulated, with one picture.

When the file has several materials with pictures they are packed into one atlas (a GoldSrc model has one picture per mesh and this
program writes one picture per weapon). The up axis in the file's global settings is honoured so the mesh stands Z up.
ASCII only.
"""
from __future__ import annotations

import io
import os
import re

import numpy as np
from PIL import Image

from .fbx_io import parse
from .meshy_io import SourceMesh, flatten_alpha, y_up_to_z_up

PICTURE_END = (".png", ".jpg", ".jpeg", ".bmp", ".tga")
NOT_COLOUR = re.compile(r"normal|metal|rough|orm|emiss|\bao\b|height|bump|spec", re.I)


def _props70(n):
    out = {}
    pr = n.find("Properties70") or n.find("Properties60")
    if pr is None:
        return out
    for p in pr.kids:
        if len(p.props) >= 5:
            rest = p.props[4:]
            out[p.props[0]] = [float(x) for x in rest] if all(isinstance(x, (int, float)) for x in rest) else rest
    return out


def _euler(r):
    a, b, c = np.radians(r)
    cx, sx, cy, sy, cz, sz = np.cos(a), np.sin(a), np.cos(b), np.sin(b), np.cos(c), np.sin(c)
    rx = np.array([[1, 0, 0], [0, cx, -sx], [0, sx, cx]])
    ry = np.array([[cy, 0, sy], [0, 1, 0], [-sy, 0, cy]])
    rz = np.array([[cz, -sz, 0], [sz, cz, 0], [0, 0, 1]])
    return rz @ ry @ rx          # FBX default order is XYZ: x is applied first


def _vec3(props, key, default):
    v = props.get(key)
    if not v or len(v) < 3 or not all(isinstance(x, float) for x in v[:3]):
        return np.array(default, dtype=float)
    return np.array(v[:3], dtype=float)


def _local(props):
    t = _vec3(props, "Lcl Translation", (0, 0, 0))
    r = _vec3(props, "Lcl Rotation", (0, 0, 0))
    s = _vec3(props, "Lcl Scaling", (1, 1, 1))
    R = _euler(r)
    if "PreRotation" in props:
        R = _euler(_vec3(props, "PreRotation", (0, 0, 0))) @ R
    if "PostRotation" in props:
        R = R @ np.linalg.inv(_euler(_vec3(props, "PostRotation", (0, 0, 0))))
    m = np.eye(4)
    m[:3, :3] = R @ np.diag(s)
    m[:3, 3] = t
    return m


def _find_picture(folder, names):
    for nm in names:
        if not nm or not isinstance(nm, str):
            continue
        base = os.path.basename(nm.replace("\\", "/"))
        for sub in ("", "textures", "Textures", "texture", "tex", "maps", "images", "..", os.path.join("..", "textures")):
            p = os.path.join(folder, sub, base)
            if os.path.isfile(p):
                return p
    return None


def load_fbx(path: str) -> SourceMesh:
    root = parse(open(path, "rb").read())
    folder = os.path.dirname(path)
    objs = root.find("Objects")
    if objs is None:
        raise ValueError("%s has no Objects section" % path)
    by_id, kind = {}, {}
    for n in objs.kids:
        if n.props and isinstance(n.props[0], int):
            by_id[n.props[0]] = n
            kind[n.props[0]] = n.name
    parent, children, owners = {}, {}, {}
    conns = root.find("Connections")
    for c in (conns.kids if conns is not None else []):
        if c.name != "C" or len(c.props) < 3:
            continue
        typ, a, b = c.props[0], c.props[1], c.props[2]
        prop = c.props[3] if len(c.props) > 3 else None
        children.setdefault(b, []).append((a, prop))
        owners.setdefault(a, []).append(b)
        if typ == "OO":
            parent[a] = b
    gs = root.find("GlobalSettings")
    gp = _props70(gs) if gs is not None else {}
    up = int(gp["UpAxis"][0]) if gp.get("UpAxis") and isinstance(gp["UpAxis"][0], float) else 1

    def world(mid):
        m = np.eye(4)
        guard = 0
        while mid in by_id and kind.get(mid) == "Model" and guard < 64:
            m = _local(_props70(by_id[mid])) @ m
            mid = parent.get(mid)
            guard += 1
        return m

    def mat_texture(mid):
        tex = [(t, p) for t, p in children.get(mid, []) if kind.get(t) == "Texture"]
        for t, p in tex:
            if p and re.search(r"diffuse|base|albedo|color", str(p), re.I) and not NOT_COLOUR.search(str(p)):
                return t
        return tex[0][0] if tex else None

    def tex_image(tid):
        tn = by_id[tid]
        names = [tn.arr("RelativeFilename"), tn.arr("FileName")]
        for vid, _ in children.get(tid, []):
            if kind.get(vid) == "Video":
                vn = by_id[vid]
                names += [vn.arr("RelativeFilename"), vn.arr("Filename"), vn.arr("FileName")]
                blob = vn.arr("Content")
                if isinstance(blob, (bytes, bytearray)) and len(blob) > 16:
                    try:
                        return flatten_alpha(Image.open(io.BytesIO(blob)))
                    except Exception:
                        pass
        p = _find_picture(folder, names)
        return flatten_alpha(Image.open(p)) if p else None

    mat_pic, mat_col = {}, {}
    for mid in [i for i in by_id if kind[i] == "Material"]:
        tid = mat_texture(mid)
        mat_pic[mid] = tex_image(tid) if tid is not None else None
        pr = _props70(by_id[mid])
        col = pr.get("DiffuseColor") or pr.get("Diffuse") or [0.8, 0.8, 0.8]
        col = [x for x in col if isinstance(x, float)] + [0.8, 0.8, 0.8]
        mat_col[mid] = tuple(col[:3])

    P, UV, F, MI, slots, notes = [], [], [], [], [], []
    for gid, gn in by_id.items():
        if kind[gid] != "Geometry" or len(gn.props) < 3 or gn.props[2] != "Mesh":
            continue
        vv = gn.arr("Vertices")
        pvi = gn.arr("PolygonVertexIndex")
        if vv is None or pvi is None or len(vv) == 0:
            continue
        verts = np.asarray(vv, dtype=np.float64).reshape(-1, 3)
        pvi = np.asarray(pvi, dtype=np.int64)
        mdl = next((b for b in owners.get(gid, []) if kind.get(b) == "Model"), None)
        M = world(mdl) if mdl is not None else np.eye(4)
        wv = verts @ M[:3, :3].T + M[:3, 3]
        polys, cur = [], []
        for k, v in enumerate(pvi):
            cur.append(k)
            if v < 0:
                polys.append(cur)
                cur = []
        luv = gn.find("LayerElementUV")
        uvd = uvi = None
        umap = uref = ""
        if luv is not None and luv.arr("UV") is not None:
            uvd = np.asarray(luv.arr("UV"), dtype=np.float64).reshape(-1, 2)
            raw = luv.arr("UVIndex")
            uvi = np.asarray(raw, dtype=np.int64) if raw is not None else None
            umap = str(luv.arr("MappingInformationType", ""))
            uref = str(luv.arr("ReferenceInformationType", ""))

        def corner_uv(k, vi):
            if uvd is None or len(uvd) == 0:
                return (0.0, 0.0)
            by_poly = "Polygon" in umap
            if uvi is not None and "Index" in uref:
                idx = uvi[k] if by_poly else uvi[vi]
            else:
                idx = k if by_poly else vi
            idx = min(max(int(idx), 0), len(uvd) - 1)
            return (float(uvd[idx][0]), 1.0 - float(uvd[idx][1]))

        lmat = gn.find("LayerElementMaterial")
        gmats = [c for c, _ in children.get(mdl, []) if kind.get(c) == "Material"] if mdl is not None else []
        mi_arr, mmap = None, ""
        if lmat is not None:
            raw = lmat.arr("Materials")
            mi_arr = np.asarray(raw, dtype=np.int64) if raw is not None else None
            mmap = str(lmat.arr("MappingInformationType", ""))
        keymap, outp, outu = {}, [], []
        base = len(UV)
        for pi, poly in enumerate(polys):
            ids = []
            for k in poly:
                vi = int(pvi[k])
                if vi < 0:
                    vi = ~vi
                u = corner_uv(k, vi)
                key = (vi, round(u[0], 6), round(u[1], 6))
                j = keymap.get(key)
                if j is None:
                    j = len(outp)
                    keymap[key] = j
                    outp.append(vi)
                    outu.append(u)
                ids.append(j)
            if gmats:
                mm = 0
                if mi_arr is not None and len(mi_arr):
                    mm = int(mi_arr[pi]) if ("Polygon" in mmap and pi < len(mi_arr)) else int(mi_arr[0])
                mid = gmats[min(max(mm, 0), len(gmats) - 1)]
            else:
                mid = None
            if mid not in slots:
                slots.append(mid)
            slot = slots.index(mid)
            for i in range(1, len(ids) - 1):
                F.append((base + ids[0], base + ids[i], base + ids[i + 1]))
                MI.append(slot)
        P.append(wv[outp])
        UV.extend(outu)
    if not P:
        raise ValueError("%s has no mesh" % path)
    pos = np.concatenate(P)
    uv = np.array(UV, dtype=np.float64)
    faces = np.array(F, dtype=np.int64)
    mi = np.array(MI, dtype=np.int64)
    if up == 1:
        pos = y_up_to_z_up(pos)
    tex = None
    if len(slots) == 1:
        s = slots[0]
        tex = mat_pic.get(s) if s is not None else None
        if tex is None and s is not None and not len(UV) == 0:
            tex = Image.new("RGB", (4, 4), tuple(int(round(255 * x)) for x in mat_col[s]))
            uv = np.full_like(uv, 0.5)
    elif len(slots) > 1:
        tex, uv, faces, src = _atlas(slots, mat_pic, mat_col, uv, faces, mi, notes)
        pos = pos[src]
    if tex is None:
        cands = [n for n in sorted(os.listdir(folder)) if n.lower().endswith(PICTURE_END)]
        pick = [n for n in cands if not NOT_COLOUR.search(n)]
        if pick:
            tex = flatten_alpha(Image.open(os.path.join(folder, pick[0])))
    if tex is None:
        notes.append("no base colour picture was found for the FBX")
    return SourceMesh(pos, uv, faces, tex, None, os.path.splitext(os.path.basename(path))[0], notes)


def _atlas(slots, mat_pic, mat_col, uv, faces, mi, notes):
    """Packs the pictures of several materials into one grid; each face gets UVs inside the cell of its own material."""
    n = len(slots)
    cols = int(np.ceil(np.sqrt(n)))
    rows = int(np.ceil(n / cols))
    cell = 512
    atlas = Image.new("RGB", (cols * cell, rows * cell), (128, 128, 128))
    key, newuv, newfaces, src = {}, [], [], []
    for fi, f in enumerate(faces):
        s = int(mi[fi])
        row = []
        for v in f:
            k = (int(v), s)
            j = key.get(k)
            if j is None:
                j = len(newuv)
                key[k] = j
                src.append(int(v))
                u, w = uv[v]
                if mat_pic.get(slots[s]) is not None:
                    u -= np.floor(u)
                    w -= np.floor(w)
                else:
                    u = w = 0.5
                u = min(max(u, 0.01), 0.99)
                w = min(max(w, 0.01), 0.99)
                newuv.append(((s % cols + u) / cols, (s // cols + w) / rows))
            row.append(j)
        newfaces.append(row)
    for s, mid in enumerate(slots):
        img = mat_pic.get(mid) if mid is not None else None
        if img is None:
            c = mat_col.get(mid, (0.8, 0.8, 0.8)) if mid is not None else (0.8, 0.8, 0.8)
            img = Image.new("RGB", (cell, cell), tuple(int(round(255 * x)) for x in c))
        else:
            img = img.resize((cell, cell), Image.LANCZOS)
        atlas.paste(img, ((s % cols) * cell, (s // cols) * cell))
    notes.append("%d materials were packed into one %dx%d picture" % (n, atlas.size[0], atlas.size[1]))
    return atlas, np.array(newuv), np.array(newfaces, dtype=np.int64), np.array(src, dtype=np.int64)

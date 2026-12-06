"""A made-up character for tests and for the self test, shaped like what Meshy gives: one closed surface with the arms blended into the
body at the armpits, an A-pose, a painted picture, and no skeleton.

It is a union of capsules (smooth minimum of their distance fields) turned into triangles by marching tetrahedra, then given UVs by a
front/back projection and a painted texture. write_glb() saves it as a .glb, so the importer is tested with a real container.
ASCII only.
"""
from __future__ import annotations

import io
import json
import os
import struct

import numpy as np
from PIL import Image, ImageDraw

# capsules: (a, b, radius, colour) in the donor's frame (Z up, facing -Y, his left on +X), a standing A-pose a little bigger than gordon
_CAPS = [
    ((0.2, 0.0, 38.0), (0.2, 0.0, 45.0), 6.6, (60, 90, 60)),        # hips
    ((0.2, -0.3, 45.0), (0.2, -0.5, 56.0), 6.9, (60, 90, 60)),      # torso
    ((0.2, -0.6, 56.0), (0.2, -0.7, 61.0), 3.0, (210, 160, 130)),   # neck
    ((0.2, -1.2, 66.5), (0.2, -1.2, 68.0), 5.4, (210, 160, 130)),   # head
    ((4.4, 0.2, 38.0), (4.0, 0.0, 22.0), 3.3, (50, 70, 50)),        # L thigh
    ((4.0, 0.0, 22.0), (3.7, 0.8, 6.0), 2.8, (50, 70, 50)),         # L calf
    ((3.7, -0.6, 3.5), (3.7, -3.2, 3.0), 2.6, (30, 30, 30)),        # L foot
    ((-4.0, 0.2, 38.0), (-3.6, 0.0, 22.0), 3.3, (50, 70, 50)),      # R thigh
    ((-3.6, 0.0, 22.0), (-3.3, 0.8, 6.0), 2.8, (50, 70, 50)),       # R calf
    ((-3.3, -0.6, 3.5), (-3.3, -3.2, 3.0), 2.6, (30, 30, 30)),      # R foot
    ((7.5, -0.7, 58.5), (11.0, -0.7, 48.0), 2.6, (60, 90, 60)),     # L upper arm
    ((11.0, -0.7, 48.0), (13.5, -1.5, 39.0), 2.2, (60, 90, 60)),    # L forearm
    ((13.5, -1.5, 38.0), (14.0, -2.0, 35.5), 1.9, (210, 160, 130)), # L hand
    ((-7.0, -0.7, 58.5), (-10.5, -0.7, 48.0), 2.6, (60, 90, 60)),   # R upper arm
    ((-10.5, -0.7, 48.0), (-13.0, -1.5, 39.0), 2.2, (60, 90, 60)),  # R forearm
    ((-13.0, -1.5, 38.0), (-13.5, -2.0, 35.5), 1.9, (210, 160, 130)),  # R hand
    ((0.2, -1.0, 71.5), (0.2, -1.0, 72.3), 5.6, (40, 45, 40)),      # helmet
]
_SMOOTH = 0.9


def _seg_dist(p, a, b):
    a = np.asarray(a, dtype=np.float64)
    b = np.asarray(b, dtype=np.float64)
    ab = b - a
    t = np.clip(((p - a) @ ab) / (ab @ ab), 0.0, 1.0)
    return np.linalg.norm(p - (a + t[:, None] * ab), axis=1)


def _field(p):
    d = np.full(len(p), 1e9)
    for a, b, r, _ in _CAPS:
        di = _seg_dist(p, a, b) - r
        k = _SMOOTH
        h = np.clip(0.5 + 0.5 * (di - d) / k, 0.0, 1.0)
        d = di * (1 - h) + d * h - k * h * (1 - h)
    return d


def _colour(p):
    best = np.full(len(p), 1e9)
    col = np.zeros((len(p), 3))
    for a, b, r, c in _CAPS:
        di = _seg_dist(p, a, b) - r
        m = di < best
        best[m] = di[m]
        col[m] = c
    return col


# the six tetrahedra of a cube (corner indices, a path from corner 0 to corner 6)
_CORNERS = np.array([[0, 0, 0], [1, 0, 0], [1, 1, 0], [0, 1, 0], [0, 0, 1], [1, 0, 1], [1, 1, 1], [0, 1, 1]])
_TETS = [(0, 5, 1, 6), (0, 1, 2, 6), (0, 2, 3, 6), (0, 3, 7, 6), (0, 7, 4, 6), (0, 4, 5, 6)]


def make_surface(step: float = 0.7):
    lo = np.array([-20.0, -12.0, -1.0])
    hi = np.array([20.0, 10.0, 76.0])
    n = np.ceil((hi - lo) / step).astype(int) + 1
    gx, gy, gz = np.meshgrid(*[lo[i] + step * np.arange(n[i]) for i in range(3)], indexing="ij")
    pts = np.stack([gx, gy, gz], axis=-1).reshape(-1, 3)
    val = _field(pts).reshape(n)
    verts = []
    vmap = {}
    tris = []

    def edge_vertex(i0, i1, v0, v1):
        key = (i0, i1) if i0 < i1 else (i1, i0)
        j = vmap.get(key)
        if j is None:
            p0, p1 = pts[i0], pts[i1]
            t = v0 / (v0 - v1)
            j = len(verts)
            verts.append(p0 + t * (p1 - p0))
            vmap[key] = j
        return j

    idx = np.arange(n[0] * n[1] * n[2]).reshape(n)
    cx, cy, cz = np.meshgrid(np.arange(n[0] - 1), np.arange(n[1] - 1), np.arange(n[2] - 1), indexing="ij")
    cells = np.stack([cx.ravel(), cy.ravel(), cz.ravel()], axis=1)
    cv = np.stack([val[cells[:, 0] + c[0], cells[:, 1] + c[1], cells[:, 2] + c[2]] for c in _CORNERS], axis=1)
    mixed = (cv.min(axis=1) < 0) & (cv.max(axis=1) >= 0)
    cells = cells[mixed]
    cv = cv[mixed]
    ci = np.stack([idx[cells[:, 0] + c[0], cells[:, 1] + c[1], cells[:, 2] + c[2]] for c in _CORNERS], axis=1)
    for k in range(len(cells)):
        v8, i8 = cv[k], ci[k]
        for tet in _TETS:
            vs = [v8[q] for q in tet]
            ins = [q for q in range(4) if vs[q] < 0]
            if len(ins) in (0, 4):
                continue
            outs = [q for q in range(4) if vs[q] >= 0]
            ev = lambda a, b: edge_vertex(i8[tet[a]], i8[tet[b]], vs[a], vs[b])
            if len(ins) == 1:
                a = ins[0]
                tri = [ev(a, outs[0]), ev(a, outs[1]), ev(a, outs[2])]
                tris.append(tri)
            elif len(ins) == 3:
                a = outs[0]
                tri = [ev(a, ins[0]), ev(a, ins[2]), ev(a, ins[1])]
                tris.append(tri)
            else:
                a, b = ins
                c, d = outs
                q0, q1, q2, q3 = ev(a, c), ev(a, d), ev(b, d), ev(b, c)
                tris.append([q0, q1, q2])
                tris.append([q0, q2, q3])
    verts = np.array(verts)
    tris = np.array(tris, dtype=np.int64)
    # orient every triangle outward (the field is negative inside, so its gradient points out)
    e = 0.05
    c = verts[tris].mean(axis=1)
    g = np.stack([_field(c + [e, 0, 0]) - _field(c - [e, 0, 0]), _field(c + [0, e, 0]) - _field(c - [0, e, 0]),
                  _field(c + [0, 0, e]) - _field(c - [0, 0, e])], axis=1)
    nrm = np.cross(verts[tris[:, 1]] - verts[tris[:, 0]], verts[tris[:, 2]] - verts[tris[:, 0]])
    flip = (nrm * g).sum(axis=1) < 0
    tris[flip] = tris[flip][:, ::-1]
    return verts, tris


def make_character(step: float = 0.7, tex_size: int = 512):
    """(pos (n, 3), uv (n, 2) image coordinates, faces (m, 3), PIL texture) in the donor's frame."""
    verts, tris = make_surface(step)
    # UVs: front/back orthographic projection, the front on the left half of the picture and the back on the right
    nrm = np.cross(verts[tris[:, 1]] - verts[tris[:, 0]], verts[tris[:, 2]] - verts[tris[:, 0]])
    nrm /= np.maximum(np.linalg.norm(nrm, axis=1, keepdims=True), 1e-12)
    front = nrm[:, 1] <= 0.0                     # facing -Y
    # split vertices by which side their triangles are on, so each side has its own UV island
    pos, uv, faces = [], [], []
    keymap = {}
    for fi in range(len(tris)):
        row = []
        for v in tris[fi]:
            key = (int(v), bool(front[fi]))
            j = keymap.get(key)
            if j is None:
                j = len(pos)
                keymap[key] = j
                p = verts[v]
                u = (p[0] + 20.0) / 40.0 * 0.5
                if not front[fi]:
                    u = 0.5 + (20.0 - p[0]) / 40.0 * 0.5
                vv = 1.0 - (p[2] + 1.0) / 77.0
                pos.append(p)
                uv.append((u * tex_size, vv * tex_size))
            row.append(j)
        faces.append(row)
    pos = np.array(pos)
    uv = np.array(uv)
    # paint the picture: the colour field sampled at the surface, rasterised into each island
    img = Image.new("RGB", (tex_size, tex_size), (60, 90, 60))
    dr = ImageDraw.Draw(img)
    faces_a = np.array(faces)
    cols = _colour(pos)
    for f in faces_a:
        poly = [(float(uv[v][0]), float(uv[v][1])) for v in f]
        c = tuple(int(x) for x in cols[f].mean(axis=0))
        dr.polygon(poly, fill=c)
    # some texture so that a washed-out result shows: a cloth weave and a few insignia
    arr = np.asarray(img).astype(np.int16)
    yy, xx = np.mgrid[0:tex_size, 0:tex_size]
    arr += (((xx // 3 + yy // 3) % 2) * 10 - 5)[:, :, None]
    img = Image.fromarray(np.clip(arr, 0, 255).astype(np.uint8))
    return pos, uv, faces_a, img


def write_glb(path: str, pos, uv, faces, image: Image.Image) -> None:
    """A minimal .glb like Meshy's: Y up facing +Z, one primitive, an embedded PNG as the base colour texture."""
    p = np.empty_like(pos)
    p[:, 0] = pos[:, 0]
    p[:, 1] = pos[:, 2]
    p[:, 2] = -pos[:, 1]
    uvn = uv / np.array([image.width, image.height], dtype=np.float64)
    buf = io.BytesIO()
    image.save(buf, "PNG")
    png = buf.getvalue()
    parts = []

    def add(b):
        off = sum(len(x) for x in parts)
        parts.append(b + b"\x00" * (-len(b) % 4))
        return off, len(b)

    o_pos, l_pos = add(p.astype("<f4").tobytes())
    o_uv, l_uv = add(uvn.astype("<f4").tobytes())
    o_idx, l_idx = add(faces.astype("<u4").tobytes())
    o_png, l_png = add(png)
    binb = b"".join(parts)
    js = {"asset": {"version": "2.0"}, "scene": 0, "scenes": [{"nodes": [0]}], "nodes": [{"mesh": 0}],
          "meshes": [{"primitives": [{"attributes": {"POSITION": 0, "TEXCOORD_0": 1}, "indices": 2, "material": 0}]}],
          "materials": [{"pbrMetallicRoughness": {"baseColorTexture": {"index": 0}}}],
          "textures": [{"source": 0}], "images": [{"bufferView": 3, "mimeType": "image/png"}],
          "accessors": [
              {"bufferView": 0, "componentType": 5126, "count": len(p), "type": "VEC3",
               "min": p.min(axis=0).tolist(), "max": p.max(axis=0).tolist()},
              {"bufferView": 1, "componentType": 5126, "count": len(p), "type": "VEC2"},
              {"bufferView": 2, "componentType": 5125, "count": int(faces.size), "type": "SCALAR"}],
          "bufferViews": [{"buffer": 0, "byteOffset": o_pos, "byteLength": l_pos},
                          {"buffer": 0, "byteOffset": o_uv, "byteLength": l_uv},
                          {"buffer": 0, "byteOffset": o_idx, "byteLength": l_idx},
                          {"buffer": 0, "byteOffset": o_png, "byteLength": l_png}],
          "buffers": [{"byteLength": len(binb)}]}
    jb = json.dumps(js).encode("utf-8")
    jb += b" " * (-len(jb) % 4)
    total = 12 + 8 + len(jb) + 8 + len(binb)
    with open(path, "wb") as f:
        f.write(b"glTF" + struct.pack("<II", 2, total))
        f.write(struct.pack("<II", len(jb), 0x4E4F534A) + jb)
        f.write(struct.pack("<II", len(binb), 0x004E4942) + binb)


def _fbx_prop(v):
    if isinstance(v, bool):
        return b"C" + struct.pack("<B", int(v))
    if isinstance(v, int):
        return b"I" + struct.pack("<i", v) if -2 ** 31 <= v < 2 ** 31 else b"L" + struct.pack("<q", v)
    if isinstance(v, float):
        return b"D" + struct.pack("<d", v)
    if isinstance(v, str):
        b = v.encode("latin-1")
        return b"S" + struct.pack("<I", len(b)) + b
    if isinstance(v, np.ndarray):
        code = "d" if v.dtype.kind == "f" else "i"
        raw = v.astype("<f8" if code == "d" else "<i4").tobytes()
        return code.encode() + struct.pack("<3I", len(v), 0, len(raw)) + raw
    raise TypeError(type(v))


def _fbx_node(name, props=(), kids=(), at=0):
    pb = b"".join(_fbx_prop(p) for p in props)
    nb = name.encode("latin-1")
    head = 13 + len(nb)
    body = b""
    pos = at + head + len(pb)
    for k in kids:
        body += _fbx_node(k[0], k[1], k[2], pos + len(body))
    if kids:
        body += b"\x00" * 13
    end = at + head + len(pb) + len(body)
    return struct.pack("<3IB", end, len(props), len(pb), len(nb)) + nb + pb + body


def write_fbx(path: str, pos, uv, faces, image: Image.Image) -> None:
    """A minimal binary .fbx (version 7400) like a Meshy export: Y up, one mesh of triangles, UVs by polygon vertex, and the picture
    saved beside it under the same name, which is where the reader looks for it."""
    p = np.empty_like(pos)
    p[:, 0] = pos[:, 0]
    p[:, 1] = pos[:, 2]
    p[:, 2] = -pos[:, 1]
    uvn = np.stack([uv[:, 0] / image.width, 1.0 - uv[:, 1] / image.height], axis=1)
    pvi = faces.astype(np.int64).copy()
    pvi[:, 2] = ~pvi[:, 2]
    geom = ("Geometry", (1001, "Geometry::x\x00\x01Geometry", "Mesh"), [
        ("Vertices", (p.reshape(-1),), []),
        ("PolygonVertexIndex", (pvi.reshape(-1),), []),
        ("LayerElementUV", (0,), [("MappingInformationType", ("ByPolygonVertex",), []),
                                  ("ReferenceInformationType", ("IndexToDirect",), []),
                                  ("UV", (uvn.reshape(-1),), []), ("UVIndex", (faces.astype(np.int64).reshape(-1),), [])]),
    ])
    model = ("Model", (1002, "Model::x\x00\x01Model", "Mesh"), [
        ("Properties70", (), [("P", ("Lcl Translation", "Lcl Translation", "", "A", 0.0, 0.0, 0.0), []),
                             ("P", ("Lcl Scaling", "Lcl Scaling", "", "A", 1.0, 1.0, 1.0), [])])])
    gset = ("GlobalSettings", (), [("Properties70", (), [("P", ("UpAxis", "int", "Integer", "", 1), [])])])
    objs = ("Objects", (), [geom, model])
    conns = ("Connections", (), [("C", ("OO", 1001, 1002), []), ("C", ("OO", 1002, 0), [])])
    data = b"Kaydara FBX Binary  \x00\x1a\x00" + struct.pack("<I", 7400)
    for nd in (gset, objs, conns):
        data += _fbx_node(nd[0], nd[1], nd[2], len(data))
    data += b"\x00" * 13
    with open(path, "wb") as f:
        f.write(data)
    image.save(os.path.splitext(path)[0] + ".png")

"""Test material made by the program itself, for the self test: a made-up character with a detailed known texture, written as a small
GoldSrc .mdl (two textures, one bone) and as a .glb, and pictures of a model rendered without lighting from any side, at a chosen
scale, roll and offset, on a plain background.
ASCII only.
"""
from __future__ import annotations

import math
import struct

import numpy as np
from PIL import Image

from core import fit as F
from core import imgops as I


# ---- pictures of a model -----------------------------------------------------------------------------------------------------
def render_unlit(sub, textures, angle: float, s: float, theta: float, tx: float, ty: float, w: int, h: int,
                 bg=(70, 120, 190), noise: float = 2.0, seed: int = 3):
    """The model drawn with its texture colours only (no shading), seen from `angle`, placed in the picture by the similarity
    (s, theta, tx, ty) of core.fit. Returns (rgb uint8 (h, w, 3), true silhouette (h, w) bool)."""
    f = F.Fit(angle, s, theta, tx, ty)
    P = sub.pos.reshape(-1, 3)
    X, Y = f.forward(P, with_warp=False)
    _, _, depth = F.to_view(P, angle)
    ss = 2
    tri, bary, _ = F.zbuffer((X * ss).reshape(-1, 3), (Y * ss).reshape(-1, 3), (depth - depth.min() + 1.0).reshape(-1, 3), w * ss, h * ss)
    img = np.empty((h * ss, w * ss, 3))
    img[:] = bg
    m = tri >= 0
    t = tri[m]
    b = bary[m].astype(np.float64)
    uvp = np.einsum("pk,pkc->pc", b, sub.uv[t].astype(np.float64))
    col = np.zeros((len(t), 3))
    for k in np.unique(sub.tex[t]):
        sel = sub.tex[t] == k
        tex = textures[int(k)].astype(np.float64)
        th_, tw_ = tex.shape[:2]
        v, _ = I.sample(tex, np.mod(uvp[sel, 0], 1.0) * tw_, np.mod(uvp[sel, 1], 1.0) * th_)
        col[sel] = v
    img[m] = col
    small = I.resize(img.astype(np.float32), w, h).astype(np.float64)
    sil = I.resize(m.astype(np.float32), w, h) > 0.5
    if noise > 0:
        rng = np.random.default_rng(seed)
        small[~sil] += rng.normal(0.0, noise, size=(int((~sil).sum()), 3))
    return I.to_uint8(small), sil


# ---- a made-up character -------------------------------------------------------------------------------------------------------
def character(step: float = 1.3, tex_size: int = 256):
    """(pos (n, 3), faces (m, 3), uv (n, 2) fractions, part (m,) 0 body / 1 head, textures [body, head] uint8) in the working frame.
    Each part has its picture: the front on the left half, the back on the right half, painted with a pattern that shows any shift."""
    from core import synth
    verts, tris = synth.make_surface(step)
    nrm = np.cross(verts[tris[:, 1]] - verts[tris[:, 0]], verts[tris[:, 2]] - verts[tris[:, 0]])
    front = nrm[:, 1] <= 0.0
    cz = verts[tris].mean(axis=1)[:, 2]
    head = cz > 61.0
    pos, uv, faces, part = [], [], [], []
    key = {}
    for fi in range(len(tris)):
        pa = int(head[fi])
        z0, z1 = (61.0, 79.0) if pa else (-1.0, 63.0)
        row = []
        for v in tris[fi]:
            k = (int(v), bool(front[fi]), pa)
            j = key.get(k)
            if j is None:
                j = len(pos)
                key[k] = j
                p = verts[v]
                u = (p[0] + 20.0) / 40.0 * 0.5
                if not front[fi]:
                    u = 0.5 + (20.0 - p[0]) / 40.0 * 0.5
                vv = (z1 - p[2]) / (z1 - z0)
                pos.append(p)
                uv.append((u, vv))
            row.append(j)
        faces.append(row)
        part.append(pa)
    pos = np.array(pos)
    uv = np.array(uv)
    faces = np.array(faces, dtype=np.int64)
    part = np.array(part)
    texs = [_paint(tex_size, 0), _paint(tex_size // 2, 1)]
    return pos, faces, uv, part, texs


def _paint(n: int, which: int) -> np.ndarray:
    yy, xx = np.mgrid[0:n, 0:n].astype(np.float64)
    base = np.array([[70, 110, 70], [200, 150, 120]][which], dtype=np.float64)
    img = np.zeros((n, n, 3)) + base
    cell = max(4, n // 24)
    chk = ((xx // cell + yy // cell) % 2) * 2 - 1
    img += chk[:, :, None] * np.array([28.0, 22.0, 18.0])
    band = ((yy // (cell * 3)) % 4 == 1)
    img[band] = img[band] * 0.5 + np.array([200.0, 60.0, 40.0]) * 0.5
    stripe = ((xx + yy) // (cell * 2)) % 6 == 0
    img[stripe] = img[stripe] * 0.4 + np.array([40.0, 60.0, 220.0]) * 0.6
    back = xx >= n / 2
    img[back] = img[back][:, ::-1] * np.array([1.0, 0.85, 1.1])
    return I.to_uint8(img)


# ---- a small GoldSrc model ----------------------------------------------------------------------------------------------------
def write_mdl(path: str, pos: np.ndarray, faces: np.ndarray, uv: np.ndarray, part: np.ndarray, textures: list, name="test"):
    """A version 10 studio model: one bone, one sequence of one frame, one body part, one mesh per texture. Triangles are written
    as three-vertex strips; corners swap so the engine's clockwise order holds for counter-clockwise outward input."""
    nv = len(pos)
    if nv > 32000:
        raise ValueError("too many vertices for a studio model")
    P = pos[faces]
    fn = np.cross(P[:, 1] - P[:, 0], P[:, 2] - P[:, 0])
    vn = np.zeros((nv, 3))
    for k in range(3):
        np.add.at(vn, faces[:, k], fn)
    vn /= np.maximum(np.linalg.norm(vn, axis=1, keepdims=True), 1e-12)
    out = bytearray(244)

    def put(b: bytes) -> int:
        while len(out) % 4:
            out.append(0)
        o = len(out)
        out.extend(b)
        return o

    bone = (b"root".ljust(32, b"\x00") + struct.pack("<2i", -1, 0) + struct.pack("<6i", -1, -1, -1, -1, -1, -1)
            + struct.pack("<6f", 0, 0, 0, 0, 0, 0) + struct.pack("<6f", 1, 1, 1, 0.01, 0.01, 0.01))
    boneindex = put(bone)
    # the sequence turns the root a quarter about Z, so it faces +X as a GoldSrc player does, while the rest pose faces -Y
    anim = put(struct.pack("<6H", 0, 0, 0, 0, 0, 12) + bytes([1, 1]) + struct.pack("<h", 157))
    lo, hi = pos.min(axis=0), pos.max(axis=0)
    seq = (b"idle".ljust(32, b"\x00") + struct.pack("<f", 30.0) + struct.pack("<6i", 0, 0, 0, 0, 0, 1)
           + struct.pack("<4i", 0, 0, 0, 0) + struct.pack("<3f", 0, 0, 0) + struct.pack("<2i", 0, 0)
           + struct.pack("<3f", *lo) + struct.pack("<3f", *hi) + struct.pack("<2i", 1, anim) + struct.pack("<2i", 0, 0)
           + struct.pack("<2f", 0, 0) + struct.pack("<2f", 1, 1) + struct.pack("<6i", 0, 0, 0, 0, 0, 0))
    assert len(seq) == 176
    seqindex = put(seq)
    seqgroupindex = put(b"default".ljust(32, b"\x00") + b"".ljust(64, b"\x00") + struct.pack("<2i", 0, 0))
    texheads = bytearray()
    textureindex = len(out)
    out.extend(b"\x00" * (80 * len(textures)))
    datas = []
    from core import output as O
    for ti, tex in enumerate(textures):
        idx, pal = O.quantize(tex, 256)
        datas.append(put(idx.tobytes() + pal.astype(np.uint8).tobytes()))
        th, tw = idx.shape
        texheads += ("tex%d.bmp" % ti).encode().ljust(64, b"\x00") + struct.pack("<4i", 0, tw, th, datas[-1])
    out[textureindex:textureindex + len(texheads)] = texheads
    skinindex = put(struct.pack("<%dh" % len(textures), *range(len(textures))))
    vinfo = put(bytes(nv))
    vidx = put(pos.astype("<f4").tobytes())
    ninfo = put(bytes(nv))
    nidx = put(vn.astype("<f4").tobytes())
    meshes = []
    for ti, tex in enumerate(textures):
        th, tw = tex.shape[:2]
        sel = faces[part == ti]
        cmd = bytearray()
        for f in sel:
            cmd += struct.pack("<h", 3)
            for v in (f[0], f[2], f[1]):
                s = int(round(uv[v, 0] * tw))
                t = int(round(uv[v, 1] * th))
                cmd += struct.pack("<4h", int(v), int(v), s, t)
        cmd += struct.pack("<h", 0)
        meshes.append((len(sel), put(bytes(cmd)), ti))
    meshindex = put(b"".join(struct.pack("<5i", n, o, ti, 0, 0) for n, o, ti in meshes))
    modelindex = put(name.encode().ljust(64, b"\x00") + struct.pack("<i", 0) + struct.pack("<f", float(np.abs(pos).max()))
                     + struct.pack("<10i", len(meshes), meshindex, nv, vinfo, vidx, nv, ninfo, nidx, 0, 0))
    bodypartindex = put(b"body".ljust(64, b"\x00") + struct.pack("<3i", 1, 1, modelindex))
    hdr = (b"IDST" + struct.pack("<i", 10) + name.encode().ljust(64, b"\x00") + struct.pack("<i", len(out))
           + struct.pack("<15f", 0, 0, 60, *lo, *hi, *lo, *hi)
           + struct.pack("<27i", 0, 1, boneindex, 0, 0, 0, 0, 1, seqindex, 1, seqgroupindex, len(textures), textureindex,
                         datas[0], len(textures), 1, skinindex, 1, bodypartindex, 0, 0, 0, 0, 0, 0, 0, 0))
    assert len(hdr) == 244
    out[0:244] = hdr
    with open(path, "wb") as f:
        f.write(bytes(out))
    return path

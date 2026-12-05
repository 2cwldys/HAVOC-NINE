"""A test weapon made of boxes, so the program can be tried (and self tested) without anyone's model.

write_obj(folder) writes synth_rifle.obj, .mtl and a picture: a rifle with a receiver, a long barrel, a stock, a pistol grip and a
magazine, each its own piece, lying along +X with its top toward +Y (the OBJ convention of Meshy files). ASCII only.
"""
from __future__ import annotations

import os

import numpy as np
from PIL import Image

# (name, centre xyz, size xyz, colour)
PARTS = [
    ("receiver", (0.0, 0.0, 0.0), (30.0, 7.0, 5.0), (70, 70, 78)),
    ("barrel", (28.0, 1.5, 0.0), (28.0, 2.2, 2.2), (30, 30, 34)),
    ("stock", (-26.0, -1.5, 0.0), (22.0, 8.0, 4.0), (120, 78, 40)),
    ("grip", (-6.0, -8.0, 0.0), (5.0, 10.0, 4.0), (120, 78, 40)),
    ("magazine", (6.0, -9.5, 0.0), (6.0, 13.0, 4.2), (50, 50, 56)),
    ("sight", (36.0, 4.0, 0.0), (1.4, 3.0, 1.4), (30, 30, 34)),
]

_CORNERS = np.array([[-1, -1, -1], [1, -1, -1], [1, 1, -1], [-1, 1, -1], [-1, -1, 1], [1, -1, 1], [1, 1, 1], [-1, 1, 1]], dtype=float) * 0.5
_QUADS = [(0, 3, 2, 1), (4, 5, 6, 7), (0, 1, 5, 4), (2, 3, 7, 6), (1, 2, 6, 5), (3, 0, 4, 7)]       # counter-clockwise from outside


def build():
    pos, uv, faces = [], [], []
    n = len(PARTS)
    cols = 3
    rows = (n + cols - 1) // cols
    for i, (name, c, s, col) in enumerate(PARTS):
        cx, cy = i % cols, i // cols
        u0, u1 = (cx + 0.1) / cols, (cx + 0.9) / cols
        v0, v1 = (cy + 0.1) / rows, (cy + 0.9) / rows
        for q in _QUADS:
            base = len(pos)
            for k, ci in enumerate(q):
                pos.append(_CORNERS[ci] * np.array(s) + np.array(c))
                uv.append(((u0, v0), (u1, v0), (u1, v1), (u0, v1))[k])
            faces.append((base, base + 1, base + 2))
            faces.append((base, base + 2, base + 3))
    return np.array(pos), np.array(uv), np.array(faces)


def picture(size=256):
    cols, rows = 3, (len(PARTS) + 2) // 3
    img = np.zeros((rows * size // 2, cols * size // 2, 3), dtype=np.uint8)
    cw, ch = img.shape[1] // cols, img.shape[0] // rows
    rng = np.random.RandomState(1)
    for i, (_, _, _, col) in enumerate(PARTS):
        cx, cy = i % cols, i // cols
        cell = np.clip(np.array(col)[None, None, :] + rng.randint(-14, 14, (ch, cw, 1)), 0, 255)
        cell[:3] = 20
        cell[:, :3] = 20
        img[cy * ch:(cy + 1) * ch, cx * cw:(cx + 1) * cw] = cell
    return Image.fromarray(img)


def write_obj(folder: str, name: str = "synth_rifle") -> str:
    os.makedirs(folder, exist_ok=True)
    pos, uv, faces = build()
    lines = ["mtllib %s.mtl" % name, "usemtl m"]
    lines += ["v %.4f %.4f %.4f" % tuple(p) for p in pos]
    lines += ["vt %.5f %.5f" % (u, 1.0 - v) for u, v in uv]
    lines += ["f %d/%d %d/%d %d/%d" % (a + 1, a + 1, b + 1, b + 1, c + 1, c + 1) for a, b, c in faces]
    with open(os.path.join(folder, name + ".obj"), "w") as f:
        f.write("\n".join(lines) + "\n")
    with open(os.path.join(folder, name + ".mtl"), "w") as f:
        f.write("newmtl m\nKd 1 1 1\nmap_Kd %s.png\n" % name)
    picture().save(os.path.join(folder, name + ".png"))
    return os.path.join(folder, name + ".obj")


# ---- a binary FBX (version 7400) of the same rifle, to exercise the FBX reader --------------------------------------------
def _prop(v):
    import struct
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


def _node(name, props=(), kids=(), at=0):
    import struct
    pb = b"".join(_prop(p) for p in props)
    nb = name.encode("latin-1")
    head = 13 + len(nb)
    body = b""
    pos = at + head + len(pb)
    for k in kids:
        kb = _node(k[0], k[1], k[2], pos + len(body))
        body += kb
    if kids:
        body += b"\x00" * 13
    end = at + head + len(pb) + len(body)
    return struct.pack("<3IB", end, len(props), len(pb), len(nb)) + nb + pb + body


def write_fbx(folder: str, name: str = "synth_rifle") -> str:
    import struct
    pos, uv, faces = build()
    n = len(pos)
    quads = [list(range(i, i + 4)) for i in range(0, n, 4)]
    pvi = []
    for q in quads:
        pvi += [q[0], q[1], q[2], ~q[3]]
    uvs = np.array([(u, 1.0 - v) for u, v in uv]).reshape(-1)
    geom = ("Geometry", (1001, "Geometry::x\x00\x01Geometry", "Mesh"), [
        ("Vertices", (pos.reshape(-1),), []),
        ("PolygonVertexIndex", (np.array(pvi, dtype=np.int64),), []),
        ("LayerElementUV", (0,), [("MappingInformationType", ("ByPolygonVertex",), []), ("ReferenceInformationType", ("IndexToDirect",), []),
                                  ("UV", (uvs,), []), ("UVIndex", (np.arange(n, dtype=np.int64),), [])]),
    ])
    model = ("Model", (1002, "Model::x\x00\x01Model", "Mesh"), [
        ("Properties70", (), [("P", ("Lcl Translation", "Lcl Translation", "", "A", 0.0, 0.0, 0.0), []),
                             ("P", ("Lcl Scaling", "Lcl Scaling", "", "A", 1.0, 1.0, 1.0), [])])])
    gset = ("GlobalSettings", (), [("Properties70", (), [("P", ("UpAxis", "int", "Integer", "", 1), [])])])
    objs = ("Objects", (), [geom, model])
    conns = ("Connections", (), [("C", ("OO", 1001, 1002), []), ("C", ("OO", 1002, 0), [])])
    data = b"Kaydara FBX Binary  \x00\x1a\x00" + struct.pack("<I", 7400)
    for nd in (gset, objs, conns):
        data += _node(nd[0], nd[1], nd[2], len(data))
    data += b"\x00" * 13
    os.makedirs(folder, exist_ok=True)
    p = os.path.join(folder, name + ".fbx")
    open(p, "wb").write(data)
    return p

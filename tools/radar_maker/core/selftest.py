"""Small maps made here, for the tests and for --selftest (what proves a built copy works): a compiled map of flat quads (version 30 or
BSP2, with an optional player hull), and a .map of boxes."""
from __future__ import annotations

import struct
import tempfile
from pathlib import Path

import numpy as np

from core.bspfile import BSP2_VERSION

TEXTURES = [("ground", (200, 40, 40)), ("roof", (40, 60, 220)), ("sky", (0, 255, 0)), ("aaatrigger", (255, 0, 255))]
QUADS = [
    (1000, 2000, 3048, 4048, 0, 0, 0),      # the ground, off the world's origin
    (2048, 3200, 2560, 3712, 128, 1, 0),    # a roof in its north-east part
    (1000, 2000, 3048, 4048, 512, 2, 0),    # sky above everything: left out
    (1200, 2200, 1600, 2600, 64, 3, 1),     # a trigger: left out
]
ENTS = '{\n"classname" "worldspawn"\n"wad" "nothere.wad"\n}\n{\n"classname" "trigger_once"\n"model" "*1"\n}\n'


def make_bsp(bsp2=False, quads=QUADS, textures=TEXTURES, entities=ENTS) -> bytes:
    """A compiled map of flat quads facing up: (x0, y0, x1, y1, z, texture, model)."""
    planes, verts, edges, surfedges, faces = [], [], [], [], []
    models = [[], []]
    for (x0, y0, x1, y1, z, tex, model) in quads:
        v0 = len(verts) // 3
        verts += [x0, y0, z, x1, y0, z, x1, y1, z, x0, y1, z]
        e0 = len(edges) // 2 + 1                        # edge 0 is never used
        for k in range(4):
            edges += [v0 + k, v0 + (k + 1) % 4]
        se = len(surfedges)
        surfedges += [e0 + k for k in range(4)]
        planes.append((0, 0, 1, z))
        faces.append((len(planes) - 1, se, 4, tex))
        models[model].append(len(faces) - 1)
    order = models[0] + models[1]
    L = [b""] * 15
    L[0] = entities.encode("latin1") + b"\0"
    L[1] = b"".join(struct.pack("<4fi", *p, 2) for p in planes)
    mips = []
    for name, rgb in textures:
        b = bytearray(40 + 256 + 64 + 16 + 4 + 2 + 768 + 2)
        b[0:len(name)] = name.encode()
        struct.pack_into("<II4I", b, 16, 16, 16, 40, 296, 360, 376)
        struct.pack_into("<h", b, 380, 256)
        b[382:385] = bytes(rgb)
        mips.append(bytes(b))
    d = struct.pack("<i", len(mips))
    at = 4 + 4 * len(mips)
    for m in mips:
        d += struct.pack("<i", at)
        at += len(m)
    L[2] = d + b"".join(mips)
    L[3] = struct.pack("<%df" % len(verts), *verts)
    L[6] = b"".join(struct.pack("<8fihh", 1, 0, 0, 0, 0, -1, 0, 0, t, 0, -1) for t in range(len(textures)))
    fb = []
    for fi in order:
        p, first, num, tex = faces[fi]
        fb.append(struct.pack("<iiiii4Bi", p, 0, first, num, tex, 255, 255, 255, 255, -1) if bsp2 else
                  struct.pack("<Hhihh4Bi", p, 0, first, num, tex, 255, 255, 255, 255, -1))
    L[7] = b"".join(fb)
    ed = b"\0" * (8 if bsp2 else 4)
    for i in range(len(edges) // 2):
        ed += struct.pack("<II" if bsp2 else "<HH", edges[i * 2], edges[i * 2 + 1])
    L[12] = ed
    L[13] = struct.pack("<%di" % len(surfedges), *surfedges)
    mdl = lambda first, num: struct.pack("<9f4iiii", *([0] * 9), 0, -1, -1, -1, 0, first, num)
    L[14] = mdl(0, len(models[0])) + mdl(len(models[0]), len(models[1]))
    head = struct.pack("<i", BSP2_VERSION if bsp2 else 30)
    ofs = 4 + 15 * 8
    for l in L:
        head += struct.pack("<ii", ofs, len(l))
        ofs += len(l)
    return head + b"".join(L)


def box_brush(x0, y0, z0, x1, y1, z1, tex):
    return """{
( %s %s %s ) ( %s %s %s ) ( %s %s %s ) %s 0 0 0 1 1
( %s %s %s ) ( %s %s %s ) ( %s %s %s ) %s 0 0 0 1 1
( %s %s %s ) ( %s %s %s ) ( %s %s %s ) %s 0 0 0 1 1
( %s %s %s ) ( %s %s %s ) ( %s %s %s ) %s 0 0 0 1 1
( %s %s %s ) ( %s %s %s ) ( %s %s %s ) %s 0 0 0 1 1
( %s %s %s ) ( %s %s %s ) ( %s %s %s ) %s 0 0 0 1 1
}""" % (x0, y0, z1, x0, y1, z1, x1, y0, z1, tex, x0, y0, z0, x1, y0, z0, x0, y1, z0, tex, x0, y0, z0, x0, y0, z1, x1, y0, z0, tex,
        x0, y1, z0, x1, y1, z0, x0, y1, z1, tex, x0, y0, z0, x0, y1, z0, x0, y0, z1, tex, x1, y0, z0, x1, y0, z1, x1, y1, z0, tex)


def pixel(rgb, u, v):
    h, w = rgb.shape[:2]
    return rgb[min(h - 1, int(v * h)), min(w - 1, int(u * w))].astype(int)


def reddish(c):
    return c[0] > c[1] * 1.6 and c[0] > c[2] * 1.6


def bluish(c):
    return c[2] > c[0] * 1.6 and c[2] > c[1]


def run(log=print) -> bool:
    """A compiled map and a .map, made, drawn and checked where the client's transform puts them. True when all is well."""
    from core import overview
    ok = True
    with tempfile.TemporaryDirectory() as td:
        for bsp2 in (False, True):
            f = Path(td) / ("t_box%s.bsp" % ("2" if bsp2 else ""))
            f.write_bytes(make_bsp(bsp2))
            r = overview.build(f, overview.Options(size=256), log=lambda *a: None)
            files = overview.save(r, td, log=lambda *a: None)
            view = overview.read_overview_text(files["txt"].read_text("latin1"))
            spr = overview.decode_sprite(files["spr"].read_bytes())
            good = (view["cx"] == 2024 and view["cy"] == 3024 and bluish(pixel(spr, *overview.overview_uv(2304, 3456, view)))
                    and reddish(pixel(spr, *overview.overview_uv(1800, 3456, view))) and reddish(pixel(spr, *overview.overview_uv(1400, 2400, view))))
            log("selftest %s: %s" % ("BSP2" if bsp2 else "v30", "ok" if good else "FAILED"))
            ok &= good
        m = Path(td) / "t_cube.map"
        m.write_text('{\n"classname" "worldspawn"\n%s\n%s\n}\n' % (box_brush(-1024, -1024, -16, 1024, 1024, 0, "grass01"),
                                                                 box_brush(-1024, -1024, 0, 1024, 1024, 16, "!waterblue")))
        r = overview.build(m, overview.Options(size=256, style="tactical"), log=lambda *a: None)
        good = r["view"]["cx"] == 0 and bluish(pixel(np.asarray(r["image"]), 0.5, 0.5))
        log("selftest .map: %s" % ("ok" if good else "FAILED"))
        ok &= good
    return ok

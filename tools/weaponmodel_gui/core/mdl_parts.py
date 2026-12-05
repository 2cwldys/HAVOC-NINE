"""The part of a studio model this program rebuilds, read whole and written whole.

A studio model is: header, bones, controllers, hitboxes, sequences with their events and animation data, attachments, then the
"parts": body parts, each holding models, each holding a vertex array, a normal array and meshes of triangle commands, then the
texture headers, the skin table and the pixels. Everything before the parts stays the donor's bytes (apart from the few things this
program patches in place: attachment positions and event options). The parts are what a weapon changes.

    parts = read_parts(mdl)            every body part, model, mesh and texture of a model
    data  = write_parts(mdl, parts)    the donor's file with those parts in place of its own

Normals are kept per mesh. The engine lights the normals of the meshes in order and a triangle may only use a normal that has
been lit by the time its mesh is drawn, so each mesh owns a slice of the model's normal array and the writer lays them out that way.
Triangles are kept in the order the engine draws them (clockwise); new geometry made counter-clockwise is flipped with engine_order().
ASCII only.
"""
from __future__ import annotations

import struct
from dataclasses import dataclass, field

import numpy as np

from core.mdl_read import HEADER_NAMES, Mdl, cstr

MAX_VERTS = 2048
MAX_TRIS = 20000
MAX_TEX = 512


@dataclass
class Mesh:
    skinref: int
    tris: np.ndarray          # (t, 3, 4) int: vertex (model level), normal (mesh level), s, t in pixels; engine winding
    norms: np.ndarray         # (k, 3) float32, bone space
    nbone: np.ndarray         # (k,) int


@dataclass
class Model:
    name: str
    verts: np.ndarray         # (n, 3) float32, bone space
    vbone: np.ndarray         # (n,) int
    meshes: list = field(default_factory=list)
    mtype: int = 0


@dataclass
class Body:
    name: str
    models: list = field(default_factory=list)


@dataclass
class Tex:
    name: str
    flags: int
    pixels: np.ndarray        # (h, w) uint8
    palette: np.ndarray       # (256, 3) uint8


@dataclass
class Parts:
    bodies: list = field(default_factory=list)
    textures: list = field(default_factory=list)
    skin: np.ndarray = None   # (families, refs) int16: texture index per skin reference

    def triangle_count(self) -> int:
        return sum(len(me.tris) for b in self.bodies for m in b.models for me in m.meshes)


def engine_order(tris: np.ndarray) -> np.ndarray:
    """Counter-clockwise outward triangles (t, 3, 4) to the engine's clockwise order."""
    return tris[:, [0, 2, 1]]


def read_parts(m: Mdl) -> Parts:
    d, h = m.data, m.h
    p = Parts()
    o = h["bodypartindex"]
    for i in range(h["numbodyparts"]):
        bo = o + 76 * i
        name = cstr(d[bo:bo + 64])
        nummodels, base, modelindex = struct.unpack_from("<3i", d, bo + 64)
        body = Body(name)
        for j in range(nummodels):
            mo = modelindex + 112 * j
            mname = cstr(d[mo:mo + 64])
            mtype = struct.unpack_from("<i", d, mo + 64)[0]
            nmesh, meshindex, nverts, vinfo, vidx, nnorms, ninfo, nidx = struct.unpack_from("<8i", d, mo + 72)
            verts = np.frombuffer(d, dtype="<f4", count=nverts * 3, offset=vidx).reshape(nverts, 3).copy() if nverts else np.zeros((0, 3), np.float32)
            vbone = np.frombuffer(d, dtype=np.uint8, count=nverts, offset=vinfo).astype(np.int32) if nverts else np.zeros(0, np.int32)
            norms = np.frombuffer(d, dtype="<f4", count=nnorms * 3, offset=nidx).reshape(nnorms, 3).copy() if nnorms else np.zeros((0, 3), np.float32)
            nbone = np.frombuffer(d, dtype=np.uint8, count=nnorms, offset=ninfo).astype(np.int32) if nnorms else np.zeros(0, np.int32)
            model = Model(mname, verts, vbone, [], mtype)
            for k in range(nmesh):
                ntris, triindex, skinref = struct.unpack_from("<3i", d, meshindex + 20 * k)
                tris = []
                q = triindex
                while True:
                    n = struct.unpack_from("<h", d, q)[0]
                    q += 2
                    if n == 0:
                        break
                    fan = n < 0
                    n = abs(n)
                    pts = np.frombuffer(d, dtype="<i2", count=4 * n, offset=q).reshape(n, 4).astype(np.int32)
                    q += 8 * n
                    for t in range(n - 2):
                        if fan:
                            tri = (pts[0], pts[t + 1], pts[t + 2])
                        elif t % 2 == 0:
                            tri = (pts[t], pts[t + 1], pts[t + 2])
                        else:
                            tri = (pts[t + 1], pts[t], pts[t + 2])
                        tris.append(tri)
                tris = np.array(tris, dtype=np.int32).reshape(-1, 3, 4)
                # normals: keep only the ones this mesh uses, numbered from zero
                used, inv = np.unique(tris[:, :, 1], return_inverse=True)
                tris[:, :, 1] = inv.reshape(tris.shape[:2])
                model.meshes.append(Mesh(skinref, tris, norms[used], nbone[used]))
            body.models.append(model)
        p.bodies.append(body)
    p.textures = [Tex(t.name, t.flags, t.pixels, t.palette) for t in m.textures]
    p.skin = np.array(m.skin, dtype=np.int16)
    return p


def compact(p: Parts) -> Parts:
    """Drops vertices no triangle uses, empty meshes, and textures no mesh refers to. Returns the same object."""
    for b in p.bodies:
        for m in b.models:
            m.meshes = [me for me in m.meshes if len(me.tris)]
            if not m.meshes:
                m.verts = np.zeros((0, 3), np.float32)
                m.vbone = np.zeros(0, np.int32)
                continue
            allv = np.concatenate([me.tris[:, :, 0].ravel() for me in m.meshes])
            used = np.unique(allv)
            remap = np.full(len(m.verts), -1, dtype=np.int64)
            remap[used] = np.arange(len(used))
            for me in m.meshes:
                me.tris[:, :, 0] = remap[me.tris[:, :, 0]]
            m.verts, m.vbone = m.verts[used], m.vbone[used]
    refs = sorted({me.skinref for b in p.bodies for m in b.models for me in m.meshes})
    if p.skin.shape[0] == 1 and refs != list(range(p.skin.shape[1])):
        tex_used = sorted({int(p.skin[0][r]) for r in refs})
        tmap = {t: i for i, t in enumerate(tex_used)}
        rmap = {r: i for i, r in enumerate(refs)}
        for b in p.bodies:
            for m in b.models:
                for me in m.meshes:
                    me.skinref = rmap[me.skinref]
        p.skin = np.array([[tmap[int(p.skin[0][r])] for r in refs]], dtype=np.int16)
        p.textures = [p.textures[t] for t in tex_used]
    return p


def _align4(n: int) -> int:
    return (n + 3) & ~3


def stripify(tris: np.ndarray) -> list:
    """Triangles (t, 3, 4) in engine order into tri commands: a list of (is_fan, corners (k, 4)). Greedy strips."""
    n = len(tris)
    key = lambda c: (int(c[0]), int(c[1]), int(c[2]), int(c[3]))
    corners = [[key(tris[i, k]) for k in range(3)] for i in range(n)]
    edge_map: dict = {}
    for i in range(n):
        for k in range(3):
            a, b = corners[i][k], corners[i][(k + 1) % 3]
            edge_map.setdefault((a, b), []).append(i)
    used = np.zeros(n, dtype=bool)
    out = []
    for i in range(n):
        if used[i]:
            continue
        best = None
        for rot in range(3):
            c = corners[i]
            strip = [c[rot % 3], c[(rot + 1) % 3], c[(rot + 2) % 3]]
            tlist = [i]
            seen = {i}
            while True:
                k = len(strip)
                if (k - 3) % 2 == 0:
                    a, b = strip[k - 1], strip[k - 2]
                else:
                    a, b = strip[k - 2], strip[k - 1]
                j = -1
                for cand in edge_map.get((a, b), ()):
                    if not used[cand] and cand not in seen:
                        j = cand
                        break
                if j < 0:
                    break
                third = None
                for q in range(3):
                    if corners[j][q] != a and corners[j][q] != b:
                        third = corners[j][q]
                if third is None:
                    break
                strip.append(third)
                tlist.append(j)
                seen.add(j)
            if best is None or len(tlist) > len(best[1]):
                best = (strip, tlist)
        strip, tlist = best
        for j in tlist:
            used[j] = True
        out.append((False, np.array(strip, dtype=np.int32)))
    return out


def write_parts(donor: Mdl, parts: Parts, head: bytes | None = None, name: str | None = None) -> bytes:
    """The donor's file, with `parts` instead of its own. `head` is the donor's bytes up to the body parts, possibly patched."""
    h = dict(donor.h)
    head = bytearray(donor.data[:h["bodypartindex"]] if head is None else head)
    if len(head) != h["bodypartindex"]:
        raise ValueError("the head must be the donor's bytes up to its body parts")
    for b in parts.bodies:
        for m in b.models:
            if len(m.verts) > MAX_VERTS:
                raise ValueError("model %s has %d vertices; the engine takes %d per model" % (m.name, len(m.verts), MAX_VERTS))
            for me in m.meshes:
                if len(me.tris) > MAX_TRIS:
                    raise ValueError("a mesh of %s has %d triangles; the engine takes %d" % (m.name, len(me.tris), MAX_TRIS))
    for t in parts.textures:
        th, tw = t.pixels.shape
        if tw > MAX_TEX or th > MAX_TEX:
            raise ValueError("texture %s is %dx%d; the largest the engine takes is %d" % (t.name, tw, th, MAX_TEX))
        if len(t.palette) != 256:
            raise ValueError("palette must have 256 entries")

    out = bytearray(head)
    base_off = len(out)
    nb = len(parts.bodies)
    # offsets: body headers, then each body's model headers, then each model's data
    model_hdr_off = []
    off = base_off + 76 * nb
    for b in parts.bodies:
        model_hdr_off.append(off)
        off += 112 * len(b.models)
    blocks = []                  # per model: bytes of its data, built after offsets are known
    data_off = off
    layout = []
    for b in parts.bodies:
        for m in b.models:
            nverts = len(m.verts)
            total_norms = sum(len(me.norms) for me in m.meshes)
            vinfo = data_off
            ninfo = vinfo + _align4(nverts)
            vert = ninfo + _align4(total_norms)
            norm = vert + 12 * nverts
            mesh_tab = norm + 12 * total_norms
            cmd_bytes, cmd_offs = [], []
            pos = mesh_tab + 20 * len(m.meshes)
            nbase = 0
            for me in m.meshes:
                tt = me.tris.copy()
                tt[:, :, 1] += nbase
                nbase += len(me.norms)
                cmds = stripify(tt) if len(tt) else []
                buf = bytearray()
                for fan, pts in cmds:
                    buf += struct.pack("<h", -len(pts) if fan else len(pts))
                    buf += np.ascontiguousarray(pts, dtype="<i2").tobytes()
                buf += struct.pack("<h", 0)
                buf += b"\x00" * (_align4(len(buf)) - len(buf))
                cmd_bytes.append(bytes(buf))
                cmd_offs.append(pos)
                pos += len(buf)
            layout.append((m, vinfo, ninfo, vert, norm, mesh_tab, cmd_bytes, cmd_offs))
            data_off = pos
    tex_off = data_off
    nt = len(parts.textures)
    fam, refs = (parts.skin.shape if parts.skin is not None and parts.skin.size else (1, 1))
    skin_off = tex_off + 80 * nt
    pix_off = _align4(skin_off + 2 * fam * refs)
    pix_offs = []
    q = pix_off
    for t in parts.textures:
        pix_offs.append(q)
        q += t.pixels.size + 768
    total = q

    # body headers
    for bi, b in enumerate(parts.bodies):
        mult = 1
        # "base" is the product of the model counts of the body parts before this one
        for pb in parts.bodies[:bi]:
            mult *= max(1, len(pb.models))
        out += struct.pack("<64s2ii", b.name.encode("latin-1")[:63], len(b.models), mult, model_hdr_off[bi])
    li = 0
    for bi, b in enumerate(parts.bodies):
        for m in b.models:
            (_, vinfo, ninfo, vert, norm, mesh_tab, cmd_bytes, cmd_offs) = layout[li]
            li += 1
            total_norms = sum(len(me.norms) for me in m.meshes)
            radius = float(np.linalg.norm(m.verts, axis=1).max()) if len(m.verts) else 0.0
            out += struct.pack("<64sif10i", m.name.encode("latin-1")[:63], m.mtype, radius, len(m.meshes), mesh_tab, len(m.verts),
                               vinfo, vert, total_norms, ninfo, norm, 0, 0)
    li = 0
    for b in parts.bodies:
        for m in b.models:
            (_, vinfo, ninfo, vert, norm, mesh_tab, cmd_bytes, cmd_offs) = layout[li]
            li += 1
            nverts = len(m.verts)
            all_nbone = np.concatenate([me.nbone for me in m.meshes]).astype(np.uint8) if m.meshes else np.zeros(0, np.uint8)
            all_norms = np.concatenate([me.norms for me in m.meshes]).astype("<f4") if m.meshes else np.zeros((0, 3), "<f4")
            total_norms = len(all_norms)
            out += np.asarray(m.vbone, dtype=np.uint8).tobytes() + b"\x00" * (_align4(nverts) - nverts)
            out += all_nbone.tobytes() + b"\x00" * (_align4(total_norms) - total_norms)
            out += np.ascontiguousarray(m.verts, dtype="<f4").tobytes()
            out += np.ascontiguousarray(all_norms).tobytes()
            nslice = 0
            for me, co in zip(m.meshes, cmd_offs):
                out += struct.pack("<5i", len(me.tris), co, me.skinref, len(me.norms), norm + 12 * nslice)
                nslice += len(me.norms)
            for cb in cmd_bytes:
                out += cb
    assert len(out) == tex_off, (len(out), tex_off)
    for t, po in zip(parts.textures, pix_offs):
        th, tw = t.pixels.shape
        out += struct.pack("<64s4i", t.name.encode("latin-1")[:63], t.flags, tw, th, po)
    skin = parts.skin if parts.skin is not None and parts.skin.size else np.zeros((1, 1), np.int16)
    out += np.ascontiguousarray(skin, dtype="<i2").tobytes()
    out += b"\x00" * (pix_off - len(out))
    for t in parts.textures:
        out += np.ascontiguousarray(t.pixels, dtype=np.uint8).tobytes()
        out += np.ascontiguousarray(t.palette, dtype=np.uint8).tobytes()
    assert len(out) == total, (len(out), total)

    # a hand pose (core/handpose.py): the new animation blocks go last and the sequence table is moved to point at them
    extra = getattr(donor, "extra", None)
    if extra:
        out += b"\x00" * ((-len(out)) % 4)
        delta = len(out) - extra["base"]
        out += extra["blob"]
        for q in extra["fields"]:
            struct.pack_into("<i", out, q, struct.unpack_from("<i", out, q)[0] + delta)

    h["numtextures"] = nt
    h["textureindex"] = tex_off
    h["texturedataindex"] = pix_offs[0] if pix_offs else pix_off
    h["numskinref"] = skin.shape[1]
    h["numskinfamilies"] = skin.shape[0]
    h["skinindex"] = skin_off
    h["numbodyparts"] = nb
    h["bodypartindex"] = base_off
    if h["numtransitions"] == 0:
        h["transitionindex"] = base_off
    out[136:136 + 4 * len(HEADER_NAMES)] = struct.pack("<%di" % len(HEADER_NAMES), *[h[k] for k in HEADER_NAMES])
    if name:
        out[8:72] = name.encode("latin-1")[:63].ljust(64, b"\x00")
    struct.pack_into("<i", out, 72, len(out))
    return bytes(out)


def patch_attachments(head: bytearray, donor: Mdl, origins: dict) -> None:
    """Sets the origin of attachments in place: origins = {index: (x, y, z)}."""
    base = donor.h["attachmentindex"]
    for i, o in origins.items():
        struct.pack_into("<3f", head, base + 88 * i + 40, float(o[0]), float(o[1]), float(o[2]))


def patch_event_options(head: bytearray, donor: Mdl, edits: dict) -> None:
    """Sets the option text of events in place: edits = {(sequence, event): "text"}."""
    for (si, ei), text in edits.items():
        s = donor.h["seqindex"] + 176 * si
        numevents, eventindex = struct.unpack_from("<2i", donor.data, s + 48)
        if ei >= numevents:
            continue
        o = eventindex + 76 * ei + 12
        head[o:o + 64] = text.encode("latin-1")[:63].ljust(64, b"\x00")

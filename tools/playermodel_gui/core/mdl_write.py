"""Path A: writes a finished .mdl by replacing the donor's mesh and texture and copying everything else byte for byte.

A studio model is laid out as: header, bones, bone controllers, hitboxes, sequences (events, pivots, animation data), attachments,
sequence group, then the part this module rebuilds -- body parts, models, vertex and normal arrays, meshes with their triangle
commands, texture headers, the skin table and the texture pixels. Everything before the body parts is untouched, so the bones,
hitboxes and all of the donor's animations are exactly the donor's.

Vertices must already be in the space of the bone they follow (bone_space_geometry does that from world positions).
ASCII only.
"""
from __future__ import annotations

import struct
from dataclasses import dataclass

import numpy as np

from core.mdl_read import HEADER_NAMES, Mdl

MAX_VERTS = 2048          # per model, the engine's MAXSTUDIOVERTS
MAX_TRIS = 20000          # per mesh, MAXSTUDIOTRIANGLES
MAX_TEX = 512             # largest texture side the engine's studio loader takes


@dataclass
class NewTexture:
    name: str                 # must end in .bmp for the engine, e.g. "player.bmp"
    pixels: np.ndarray        # (h, w) uint8 palette indices
    palette: np.ndarray       # (256, 3) uint8
    flags: int = 0


@dataclass
class NewMesh:
    """The model to write, in bone space. One mesh, one texture."""
    verts: np.ndarray         # (n, 3) float, bone space
    vbone: np.ndarray         # (n,) int
    norms: np.ndarray         # (m, 3) float, bone space, unit
    nbone: np.ndarray         # (m,) int
    tris: np.ndarray          # (t, 3, 4) int: vertex index, normal index, s, t in texture pixels; counter-clockwise outward
    model_name: str = "player"


def bone_space_geometry(donor: Mdl, wpos: np.ndarray, wnorm: np.ndarray, bone: np.ndarray, rest: np.ndarray | None = None):
    """World (rest pose) positions and normals of vertices that follow `bone` to the stored bone-space ones."""
    rest = donor.rest_world() if rest is None else rest
    m = rest[bone]                                   # (n, 3, 4)
    rot = m[:, :, :3]
    inv = np.transpose(rot, (0, 2, 1))               # a rotation, so the transpose is the inverse
    local = np.einsum("nab,nb->na", inv, wpos - m[:, :, 3])
    nloc = np.einsum("nab,nb->na", inv, wnorm)
    return local, nloc


def _align4(n: int) -> int:
    return (n + 3) & ~3


def stripify(tris: np.ndarray) -> list:
    """Triangles (t, 3, 4) into the engine's tri commands: a list of (is_fan, corners (k, 4)) in draw order.

    Greedy strips: start at a triangle, keep adding the neighbour that continues the strip's last edge. Not optimal, but a strip of
    three is already no worse than a separate triangle, and most of a smooth mesh joins up."""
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
        # try the three rotations of the start triangle and keep the longest strip
        best = None
        for rot in range(3):
            c = corners[i]
            strip = [c[rot % 3], c[(rot + 1) % 3], c[(rot + 2) % 3]]
            tlist = [i]
            seen = {i}
            while True:
                k = len(strip)
                # strip triangle k-2 is (strip[k-3], strip[k-2], strip[k-1]) with alternating winding;
                # the next triangle must hold that edge as the directed edge (a, b), the opposite of how the last one walks it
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
                cj = corners[j]
                third = None
                for q in range(3):
                    if cj[q] != a and cj[q] != b:
                        third = cj[q]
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


def _check_winding(strip_tris: list, tris: np.ndarray) -> bool:
    """Debug aid: expands the commands the way the reader does and compares them to the input as sets of triangles."""
    seen = set()
    for fan, pts in strip_tris:
        for k in range(len(pts) - 2):
            if fan:
                t = (tuple(pts[0]), tuple(pts[k + 1]), tuple(pts[k + 2]))
            elif k % 2 == 0:
                t = (tuple(pts[k]), tuple(pts[k + 1]), tuple(pts[k + 2]))
            else:
                t = (tuple(pts[k + 1]), tuple(pts[k]), tuple(pts[k + 2]))
            a = min(range(3), key=lambda q: t[q])
            seen.add((t[a], t[(a + 1) % 3], t[(a + 2) % 3]))
    want = set()
    for t in tris:
        t = [tuple(int(x) for x in c) for c in t]
        a = min(range(3), key=lambda q: t[q])
        want.add((t[a], t[(a + 1) % 3], t[(a + 2) % 3]))
    return seen == want


def write_mdl(donor: Mdl, mesh: NewMesh, texture: NewTexture, strips: bool = True) -> bytes:
    """The donor's file with its mesh and texture replaced by `mesh` and `texture`."""
    d = donor.data
    h = dict(donor.h)
    mesh = NewMesh(mesh.verts, mesh.vbone, mesh.norms, mesh.nbone, mesh.tris[:, [0, 2, 1]], mesh.model_name)   # the engine draws clockwise faces
    if len(mesh.verts) > MAX_VERTS:
        raise ValueError("%d vertices; the engine takes %d per model" % (len(mesh.verts), MAX_VERTS))
    if len(mesh.tris) > MAX_TRIS:
        raise ValueError("%d triangles; the engine takes %d per mesh" % (len(mesh.tris), MAX_TRIS))
    th, tw = texture.pixels.shape
    if tw > MAX_TEX or th > MAX_TEX:
        raise ValueError("texture %dx%d; the largest the engine takes is %dx%d" % (tw, th, MAX_TEX, MAX_TEX))
    if len(texture.palette) != 256:
        raise ValueError("palette must have 256 entries")

    # everything before the first block this module rebuilds: bodyparts come right after the sequence group table
    head_end = h["bodypartindex"]
    out = bytearray(d[:head_end])

    nverts, nnorms = len(mesh.verts), len(mesh.norms)
    cmds = stripify(mesh.tris) if strips else [(False, mesh.tris[i]) for i in range(len(mesh.tris))]
    tri_bytes = bytearray()
    for fan, pts in cmds:
        n = len(pts)
        tri_bytes += struct.pack("<h", -n if fan else n)
        tri_bytes += np.ascontiguousarray(pts, dtype="<i2").tobytes()
    tri_bytes += struct.pack("<h", 0)

    # layout, in the order studiomdl writes it
    bodypart_off = len(out)
    model_off = bodypart_off + 76
    vinfo_off = model_off + 112
    ninfo_off = vinfo_off + _align4(nverts)
    vert_off = ninfo_off + _align4(nnorms)
    norm_off = vert_off + 12 * nverts
    mesh_off = norm_off + 12 * nnorms
    tri_off = mesh_off + 20
    tex_off = _align4(tri_off + len(tri_bytes))
    skin_off = tex_off + 80
    pix_off = skin_off + 2
    pix_off = _align4(pix_off)
    total = pix_off + tw * th + 768

    # body part: name, nummodels, base, modelindex
    out += struct.pack("<64sii i", b"body", 1, 1, model_off)
    # model: name, type, boundingradius, nummesh, meshindex, numverts, vertinfoindex, vertindex, numnorms, norminfoindex, normindex, numgroups, groupindex
    radius = float(np.abs(mesh.verts).max()) if nverts else 0.0
    out += struct.pack("<64sif10i", mesh.model_name.encode("latin-1")[:63], 0, radius, 1, mesh_off, nverts, vinfo_off, vert_off,
                       nnorms, ninfo_off, norm_off, 0, 0)
    out += np.asarray(mesh.vbone, dtype=np.uint8).tobytes() + b"\x00" * (_align4(nverts) - nverts)
    out += np.asarray(mesh.nbone, dtype=np.uint8).tobytes() + b"\x00" * (_align4(nnorms) - nnorms)
    out += np.ascontiguousarray(mesh.verts, dtype="<f4").tobytes()
    out += np.ascontiguousarray(mesh.norms, dtype="<f4").tobytes()
    # mesh: numtris (triangle count), triindex, skinref, numnorms, normindex
    out += struct.pack("<5i", len(mesh.tris), tri_off, 0, nnorms, norm_off)
    out += tri_bytes
    out += b"\x00" * (tex_off - len(out))
    name = texture.name.encode("latin-1")[:63]
    out += struct.pack("<64s4i", name, texture.flags, tw, th, pix_off)
    out += struct.pack("<h", 0)                                    # skin table: one family, one reference, to texture 0
    out += b"\x00" * (pix_off - len(out))
    out += np.ascontiguousarray(texture.pixels, dtype=np.uint8).tobytes()
    out += np.ascontiguousarray(texture.palette, dtype=np.uint8).tobytes()
    assert len(out) == total, (len(out), total)

    # a borrowed stance (core/stance.py): its animation block goes last and the sequence table is moved to point at it
    extra = getattr(donor, "extra", None)
    if extra:
        out += b"\x00" * ((-len(out)) % 4)
        delta = len(out) - extra["base"]
        out += extra["blob"]
        for p in extra["fields"]:
            struct.pack_into("<i", out, p, struct.unpack_from("<i", out, p)[0] + delta)

    # header: the fields that moved
    h["numtextures"] = 1
    h["textureindex"] = tex_off
    h["texturedataindex"] = pix_off
    h["numskinref"] = 1
    h["numskinfamilies"] = 1
    h["skinindex"] = skin_off
    h["numbodyparts"] = 1
    h["bodypartindex"] = bodypart_off
    h["transitionindex"] = bodypart_off
    out[136:136 + 4 * len(HEADER_NAMES)] = struct.pack("<%di" % len(HEADER_NAMES), *[h[k] for k in HEADER_NAMES])
    struct.pack_into("<i", out, 72, len(out))
    return bytes(out)

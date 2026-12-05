"""The model the picture is made for: its triangles in a standing pose, turned so a front picture looks at its face, and its textures.

Two kinds of model come in:

  * a GoldSrc .mdl. Every texture of it is a slot of its own, the size the model gives it, and every triangle belongs to the slot its
    mesh uses. All body parts are read, each in its default variant; texels that only the other variants use are left alone. The
    pose is the rest pose or a frame of a sequence; "auto" takes the rest pose or the first sequence's frame 0, whichever stands
    straighter. Textures kept in a separate <name>T.mdl are read from it.
  * a mesh (.glb, .gltf, .obj, .fbx) with UVs. It has one slot, of the size asked for, and its own picture (if it came with one).

The working frame is the one the rest of the program uses: Z up, the character facing -Y, his left on +X, his middle on x = y = 0 and
his feet on z = 0. A GoldSrc model plays its sequences facing +X; its rest pose usually faces -Y. Which way a pose faces is worked
out from the root bone (a sequence faces +X, so the rest pose faces wherever the root bone turns that), or for a mesh from the feet
(the toes reach further forward than the shins). It can always be set by hand.
ASCII only.
"""
from __future__ import annotations

import math
import os
import struct
from dataclasses import dataclass, field

import numpy as np

from core.mdl_read import STUDIO_NF_CHROME, STUDIO_NF_MASKED, Geometry, Mdl, Submesh

FACINGS = {"-y": (0.0, -1.0), "+x": (1.0, 0.0), "+y": (0.0, 1.0), "-x": (-1.0, 0.0)}


@dataclass
class TexSlot:
    name: str
    width: int
    height: int
    own: np.ndarray | None              # (h, w, 3) uint8: the model's own picture for this slot, None when it has none
    flags: int = 0
    index: int = 0                      # the texture's number in the .mdl
    in_tfile: bool = False              # kept in <name>T.mdl
    masked: bool = False                # palette index 255 is see-through
    clear: np.ndarray | None = None     # (h, w) bool: the see-through texels of a masked texture
    other_use: np.ndarray | None = None  # (h, w) bool: texels only the body variants that are not drawn use
    generate: bool = True
    tris: int = 0
    note: str = ""


@dataclass
class Subject:
    path: str
    kind: str                       # "mdl" or "mesh"
    name: str
    pos: np.ndarray                 # (T, 3, 3) float32 in the working frame
    nor: np.ndarray                 # (T, 3, 3) float32 unit normals
    uv: np.ndarray                  # (T, 3, 2) float32, fractions of the slot's picture, (0, 0) its top left
    tex: np.ndarray                 # (T,) int32 slot of each triangle
    slots: list
    pose: str = "rest"
    facing: str = "-y"
    turn_deg: float = 0.0
    height: float = 1.0
    notes: list = field(default_factory=list)
    preview: tuple | None = None    # (pos (T, 3, 3), nor (T, 3, 3), uv (T, 3, 2), tex (T,)): few enough triangles to draw quickly
    sequences: list = field(default_factory=list)

    @property
    def tri_count(self) -> int:
        return int(len(self.pos))

    def textures_rgb(self, override: dict | None = None) -> list:
        """One RGB picture per slot for drawing: the override (slot -> picture) where given, else the model's own, else grey."""
        out = []
        for i, s in enumerate(self.slots):
            if override and i in override and override[i] is not None:
                out.append(np.asarray(override[i], dtype=np.uint8))
            elif s.own is not None:
                out.append(s.own)
            else:
                out.append(np.full((max(1, s.height), max(1, s.width), 3), 170, dtype=np.uint8))
        return out


# ---- the GoldSrc model -------------------------------------------------------------------------------------------------------
def _read_model(mdl: Mdl, mo: int) -> Geometry:
    d = mdl.data
    nmesh, meshindex, nverts, vinfo, vidx, nnorms, ninfo, nidx = struct.unpack_from("<8i", d, mo + 72)
    verts = np.frombuffer(d, dtype="<f4", count=nverts * 3, offset=vidx).reshape(nverts, 3).copy()
    vbone = np.frombuffer(d, dtype=np.uint8, count=nverts, offset=vinfo).astype(np.int32)
    norms = np.frombuffer(d, dtype="<f4", count=nnorms * 3, offset=nidx).reshape(nnorms, 3).copy()
    nbone = np.frombuffer(d, dtype=np.uint8, count=nnorms, offset=ninfo).astype(np.int32)
    g = Geometry(verts, vbone, norms, nbone)
    for j in range(nmesh):
        ntris, triindex, skinref = struct.unpack_from("<3i", d, meshindex + 20 * j)
        tris = []
        p = triindex
        while True:
            n = struct.unpack_from("<h", d, p)[0]
            p += 2
            if n == 0:
                break
            fan = n < 0
            n = abs(n)
            pts = np.frombuffer(d, dtype="<i2", count=4 * n, offset=p).reshape(n, 4).astype(np.int32)
            p += 8 * n
            for k in range(n - 2):
                if fan:
                    tris.append((pts[0], pts[k + 1], pts[k + 2]))
                elif k % 2 == 0:
                    tris.append((pts[k], pts[k + 1], pts[k + 2]))
                else:
                    tris.append((pts[k + 1], pts[k], pts[k + 2]))
        g.meshes.append(Submesh(skinref, np.array(tris, dtype=np.int32).reshape(-1, 3, 4)))
    return g


def body_parts(mdl: Mdl):
    """[(part, variant, name, Geometry)] for every variant of every body part."""
    d, h = mdl.data, mdl.h
    out = []
    for b in range(h["numbodyparts"]):
        o = h["bodypartindex"] + 76 * b
        name = d[o:o + 64].split(b"\x00")[0].decode("latin-1")
        nummodels, base, modelindex = struct.unpack_from("<3i", d, o + 64)
        for k in range(max(0, nummodels)):
            mo = modelindex + 112 * k
            mname = d[mo:mo + 64].split(b"\x00")[0].decode("latin-1")
            out.append((b, k, "%s/%s" % (name, mname), _read_model(mdl, mo)))
    return out


def _tfile(path: str):
    folder, base = os.path.split(path)
    stem, ext = os.path.splitext(base)
    want = (stem + "t" + ext).lower()
    try:
        for n in os.listdir(folder or "."):
            if n.lower() == want:
                return os.path.join(folder, n)
    except OSError:
        pass
    return None


def _tri_arrays(mdl: Mdl, g: Geometry, bw: np.ndarray, skin: np.ndarray, sizes: list):
    """Triangles of one geometry, three corners each, counter-clockwise outward (the engine draws clockwise faces, so two corners
    swap): positions, normals, uv fractions, slot."""
    wv, wn = mdl.world_vertices(g, bw)
    P, N, U, T = [], [], [], []
    for m in g.meshes:
        if len(m.tris) == 0:
            continue
        t = m.tris[:, [0, 2, 1]]
        ti = int(skin[0][m.skinref]) if 0 <= m.skinref < skin.shape[1] else 0
        ti = min(max(ti, 0), len(sizes) - 1)
        tw, th = sizes[ti]
        P.append(wv[t[:, :, 0]])
        N.append(wn[t[:, :, 1]])
        U.append(np.stack([t[:, :, 2] / float(tw), t[:, :, 3] / float(th)], axis=2))
        T.append(np.full(len(t), ti, dtype=np.int32))
    if not P:
        return np.zeros((0, 3, 3)), np.zeros((0, 3, 3)), np.zeros((0, 3, 2)), np.zeros(0, dtype=np.int32)
    return np.concatenate(P), np.concatenate(N), np.concatenate(U), np.concatenate(T)


def _root_bone(mdl: Mdl) -> int:
    kids = np.zeros(mdl.nbones, dtype=np.int64)
    for i, b in enumerate(mdl.bones):
        j = b.parent
        while j >= 0:
            kids[j] += 1
            j = mdl.bones[j].parent
    roots = [i for i, b in enumerate(mdl.bones) if b.parent < 0]
    return max(roots, key=lambda i: kids[i]) if roots else 0


def _seq_ok(mdl: Mdl, seq: int) -> bool:
    return 0 <= seq < len(mdl.sequences) and mdl.sequences[seq]["seqgroup"] == 0 and mdl.sequences[seq]["numframes"] > 0


def _mdl_facing_rest(mdl: Mdl):
    """Which way the rest pose faces, from the root bone: the sequences face +X, so the rest pose faces where the root bone's rest
    turn puts the direction that is +X in the first sequence. None when it cannot be told."""
    if not _seq_ok(mdl, 0) or mdl.nbones == 0:
        return None
    r = _root_bone(mdl)
    try:
        a = mdl.rest_world()[r][:, :3]
        b = mdl.pose(0, 0.0)[r][:, :3]
    except Exception:  # noqa: BLE001
        return None
    f = a @ b.T @ np.array([1.0, 0.0, 0.0])
    h = math.hypot(f[0], f[1])
    if h < 0.5:
        return None
    return (f[0] / h, f[1] / h)


def _feet_facing(pos: np.ndarray):
    """For a standing figure: the horizontal direction from the shins to the toes. None when the figure gives no answer."""
    p = pos.reshape(-1, 3)
    ground, top = float(p[:, 2].min()), float(p[:, 2].max())
    H = top - ground
    if H <= 0:
        return None
    foot = p[p[:, 2] < ground + 0.04 * H]
    shin = p[(p[:, 2] > ground + 0.07 * H) & (p[:, 2] < ground + 0.16 * H)]
    if len(foot) < 6 or len(shin) < 6:
        return None
    d = foot[:, :2].mean(axis=0) - shin[:, :2].mean(axis=0)
    n = float(np.hypot(d[0], d[1]))
    if n < 0.004 * H:
        return None
    return (float(d[0] / n), float(d[1] / n))


def _turn(vecs: np.ndarray, deg: float) -> np.ndarray:
    if abs(deg) < 1e-9:
        return vecs
    a = math.radians(deg)
    c, s = math.cos(a), math.sin(a)
    out = vecs.copy()
    out[..., 0] = c * vecs[..., 0] - s * vecs[..., 1]
    out[..., 1] = s * vecs[..., 0] + c * vecs[..., 1]
    return out


def _facing_turn(f) -> tuple:
    """(degrees about Z that make direction f face -Y, the nearest axis name)."""
    ang = math.degrees(math.atan2(f[1], f[0]))
    snapped = round(ang / 90.0) * 90.0
    if abs(ang - snapped) < 25.0:
        ang = snapped
        name = {0: "+x", 90: "+y", 180: "-x", -180: "-x", -90: "-y"}[int(snapped)]
    else:
        name = "%.0f deg" % ang
    return (-90.0 - ang), name


def upright(pos: np.ndarray) -> float:
    p = pos.reshape(-1, 3)
    ext = p.max(axis=0) - p.min(axis=0)
    return float(ext[2] / max(ext[0], ext[1], 1e-9))


def _place(pos: np.ndarray, nor: np.ndarray, f, facing_word: str, notes: list):
    """Turns the model so f faces -Y, centres it, stands it on z = 0. Returns (pos, nor, turn degrees, facing name)."""
    deg, name = _facing_turn(f)
    pos = _turn(pos.astype(np.float64), deg)
    nor = _turn(nor.astype(np.float64), deg)
    p = pos.reshape(-1, 3)
    lo, hi = p.min(axis=0), p.max(axis=0)
    pos = pos - np.array([(lo[0] + hi[0]) * 0.5, (lo[1] + hi[1]) * 0.5, lo[2]])
    notes.append("facing %s (%s)" % (name, facing_word))
    return pos, nor, deg, name


def load_mdl(path: str, pose: str = "auto", facing: str = "auto", log=print) -> Subject:
    mdl = Mdl.load(path)
    notes = []
    texsrc = mdl
    in_t = False
    if mdl.h["numtextures"] == 0:
        tp = _tfile(path)
        if tp is None:
            raise ValueError("%s keeps no textures and there is no %sT.mdl beside it" % (path, os.path.splitext(os.path.basename(path))[0]))
        texsrc = Mdl.load(tp)
        in_t = True
        notes.append("textures read from %s" % os.path.basename(tp))
    textures = texsrc.textures
    skin = texsrc.skin
    if not textures:
        raise ValueError("%s has no textures" % path)
    sizes = [(t.width, t.height) for t in textures]
    parts = body_parts(mdl)
    if not parts:
        raise ValueError("%s has no body parts" % path)

    def geometry_for(bw):
        drawn, other = [], []
        for b, k, name, g in parts:
            arr = _tri_arrays(mdl, g, bw, skin, sizes)
            (drawn if k == 0 else other).append(arr)
        cat = lambda L, i: np.concatenate([a[i] for a in L]) if L else None
        return [cat(drawn, i) for i in range(4)], ([cat(other, i) for i in range(4)] if other else None)

    # the pose
    cands = []
    want = (pose or "auto").strip().lower()
    if want in ("auto", "rest"):
        cands.append(("rest", mdl.rest_world()))
    if want == "auto" and _seq_ok(mdl, 0):
        cands.append(("%s frame 0" % mdl.sequences[0]["label"], mdl.pose(0, 0.0)))
    if want.startswith("seq"):
        bits = want.replace(":", " ").split()
        si = int(bits[1]) if len(bits) > 1 else 0
        fr = float(bits[2]) if len(bits) > 2 else 0.0
        if not _seq_ok(mdl, si):
            raise ValueError("sequence %d cannot be posed (it is missing or kept in another file)" % si)
        cands.append(("%s frame %g" % (mdl.sequences[si]["label"], fr), mdl.pose(si, fr)))
    if not cands:
        raise ValueError("unknown pose %r (auto, rest or seq:N:FRAME)" % pose)

    rest_f = _mdl_facing_rest(mdl)
    best = None
    for label, bw in cands:
        (P, N, U, T), other = geometry_for(bw)
        if len(P) == 0:
            continue
        if facing != "auto":
            f, word = FACINGS[facing], "set by hand"
        elif label == "rest":
            f = rest_f
            word = "from the root bone"
            if f is None:
                f = _feet_facing(P) or (0.0, -1.0)
                word = "from the feet"
        else:
            f, word = (1.0, 0.0), "a sequence faces +X"
        nn = []
        Pp, Np, deg, name = _place(P, N, f, word, nn)
        score = upright(Pp)
        if best is None or score > best[0] + 1e-6:
            best = (score, label, Pp, Np, U, T, other, deg, name, nn, bw)
    if best is None:
        raise ValueError("%s has no triangles" % path)
    score, label, P, N, U, T, other, deg, name, nn, bw = best
    notes += nn
    if len(cands) > 1:
        notes.append("pose: %s (it stands straighter; %s)" % (label, ", ".join(c[0] for c in cands)))
    else:
        notes.append("pose: %s" % label)
    if score < 1.1:
        notes.append("this pose is not upright (height is %.2f of its width): pick another pose or facing if the pictures do not fit" % score)

    nrm = np.linalg.norm(N, axis=2, keepdims=True)
    N = N / np.maximum(nrm, 1e-12)
    slots = []
    counts = np.bincount(T, minlength=len(textures))
    other_cov = {}
    if other is not None and other[0] is not None and len(other[0]):
        for ti in np.unique(other[3]):
            other_cov[int(ti)] = coverage(other[2][other[3] == ti], sizes[int(ti)])
    for i, t in enumerate(textures):
        chrome = bool(t.flags & STUDIO_NF_CHROME)
        masked = bool(t.flags & STUDIO_NF_MASKED)
        s = TexSlot(t.name, t.width, t.height, t.rgb(), t.flags, i, in_t, masked,
                    (t.pixels == 255) if masked else None, None, generate=bool(counts[i]) and not chrome, tris=int(counts[i]))
        if i in other_cov:
            mine = coverage(U[T == i], sizes[i]) if counts[i] else np.zeros((t.height, t.width), dtype=bool)
            s.other_use = other_cov[i] & ~mine
        if chrome:
            s.note = "chrome: the game makes its UVs, so it is left alone"
        elif not counts[i]:
            s.note = "no triangle of the drawn body uses it"
        elif t.name.lower().startswith(("dm_base", "remap")):
            s.note = "the game recolours palette entries 160-223 of this texture by player colour; the new palette does not keep that"
        slots.append(s)
    seqs = ["%d  %s  (%d frames)" % (i, s["label"], s["numframes"]) for i, s in enumerate(mdl.sequences)]
    H = float(P.reshape(-1, 3)[:, 2].max())
    sub = Subject(path, "mdl", os.path.splitext(os.path.basename(path))[0], P.astype(np.float32), N.astype(np.float32),
                  U.astype(np.float32), T.astype(np.int32), slots, label, name, deg, H, notes, None, seqs)
    sub.preview = (sub.pos, sub.nor, sub.uv, sub.tex)
    return sub


def coverage(uv: np.ndarray, size) -> np.ndarray:
    """Texels whose centre lies inside any of the triangles (uv fractions (T, 3, 2)) on a picture of size (w, h)."""
    from core import render as R
    w, h = size
    out = np.zeros(w * h, dtype=bool)
    if len(uv) == 0:
        return out.reshape(h, w)
    sx = uv[:, :, 0].astype(np.float64) * w
    sy = uv[:, :, 1].astype(np.float64) * h
    sx, sy = _wrap(sx, sy, w, h)
    for tid, pidx, b0, b1, b2 in R._frags(sx, sy, np.ones_like(sx), w, h, lambda a: np.ones(len(a), dtype=bool)):
        out[pidx] = True
    return out.reshape(h, w)


def _wrap(sx, sy, w, h):
    """Moves a triangle whose UVs lie outside the picture by whole pictures, so it lands inside (a tiling UV)."""
    cx = np.floor(sx.mean(axis=1) / w)
    cy = np.floor(sy.mean(axis=1) / h)
    return sx - (cx * w)[:, None], sy - (cy * h)[:, None]


# ---- meshes --------------------------------------------------------------------------------------------------------------
def smooth_normals(pos: np.ndarray, faces: np.ndarray) -> np.ndarray:
    """Per corner unit normals (F, 3, 3), averaged over the faces that share a position (welded across UV seams)."""
    pos = np.asarray(pos, dtype=np.float64)
    diag = float(np.linalg.norm(pos.max(axis=0) - pos.min(axis=0))) or 1.0
    key = np.round(pos / (diag * 1e-6)).astype(np.int64)
    _, wid = np.unique(key, axis=0, return_inverse=True)
    wid = wid.reshape(-1)
    P = pos[faces]
    fn = np.cross(P[:, 1] - P[:, 0], P[:, 2] - P[:, 0])
    acc = np.zeros((int(wid.max()) + 1, 3))
    for k in range(3):
        np.add.at(acc, wid[faces[:, k]], fn)
    n = acc[wid]
    n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-12)
    out = n[faces]
    # a corner whose welded normal points against its own face (a fold, a sheet seen from both sides) takes the face's
    fu = fn / np.maximum(np.linalg.norm(fn, axis=1, keepdims=True), 1e-12)
    bad = np.einsum("fkc,fc->fk", out, fu) < 0.0
    out[bad] = np.repeat(fu[:, None, :], 3, axis=1)[bad]
    return out


def load_mesh(path: str, size: int = 512, picture: str | None = None, facing: str = "auto", preview_tris: int = 24000,
              log=print) -> Subject:
    from core import decimate as D
    from core import meshy_io

    m = meshy_io.load(path, picture)
    notes = list(m.notes)
    faces = np.asarray(m.faces, dtype=np.int64)
    pos = np.asarray(m.pos, dtype=np.float64)
    uv = np.asarray(m.uv, dtype=np.float64)
    if len(faces) == 0:
        raise ValueError("%s has no triangles" % path)
    if not np.isfinite(uv).all() or float(np.ptp(uv)) == 0.0:
        raise ValueError("%s has no UVs, so there is nothing to lay a picture out on" % path)
    P = pos[faces]
    N = smooth_normals(pos, faces)
    if facing != "auto":
        f, word = FACINGS[facing], "set by hand"
    else:
        f = _feet_facing(P)
        word = "from the feet"
        if f is None:
            f, word = (0.0, -1.0), "the file's own front"
    P, N, deg, name = _place(P, N, f, word, notes)
    U = uv[faces]
    cx = np.floor(U[:, :, 0].mean(axis=1))
    cy = np.floor(U[:, :, 1].mean(axis=1))
    U = U - np.stack([cx, cy], axis=1)[:, None, :]
    size = int(max(16, min(1024, size)))
    own = None
    if m.texture is not None:
        from PIL import Image
        own = np.asarray(m.texture.convert("RGB").resize((size, size), Image.LANCZOS), dtype=np.uint8)
    slot = TexSlot(os.path.splitext(os.path.basename(path))[0], size, size, own, tris=len(faces))
    H = float(P.reshape(-1, 3)[:, 2].max())
    sub = Subject(path, "mesh", os.path.splitext(os.path.basename(path))[0], P.astype(np.float32), N.astype(np.float32),
                  U.astype(np.float32), np.zeros(len(faces), dtype=np.int32), [slot], "as modelled", name, deg, H, notes)
    if len(faces) > preview_tris:
        rp, ru, rf = D.quick_reduce(_turned_positions(pos, deg, P, faces), uv, faces, preview_tris)
        rp = np.asarray(rp, dtype=np.float64)
        rN = smooth_normals(rp, rf)
        rU = np.asarray(ru, dtype=np.float64)[rf]
        rU = rU - np.floor(rU.mean(axis=1, keepdims=True))
        sub.preview = (rp[rf].astype(np.float32), rN.astype(np.float32), rU.astype(np.float32), np.zeros(len(rf), dtype=np.int32))
        notes.append("%d triangles; the window draws a %d triangle copy, the picture is made on all of them" % (len(faces), len(rf)))
    else:
        sub.preview = (sub.pos, sub.nor, sub.uv, sub.tex)
    return sub


def _turned_positions(pos: np.ndarray, deg: float, placed_tris: np.ndarray, faces: np.ndarray) -> np.ndarray:
    """The mesh's own vertices put where _place put its triangles (the same turn, the same shift)."""
    p = _turn(pos.astype(np.float64), deg)
    return p + (placed_tris[0, 0].astype(np.float64) - p[faces[0, 0]])


def load(path: str, pose: str = "auto", facing: str = "auto", size: int = 512, picture: str | None = None, log=print) -> Subject:
    ext = os.path.splitext(path)[1].lower()
    if ext == ".mdl":
        return load_mdl(path, pose, facing, log)
    if ext in (".glb", ".gltf", ".obj", ".fbx"):
        return load_mesh(path, size, picture, facing, log=log)
    raise ValueError("%s: expected .mdl, .glb, .gltf, .obj or .fbx" % path)

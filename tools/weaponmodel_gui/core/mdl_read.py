"""Reads a GoldSrc studio model (IDST, version 10): the skeleton, hitboxes, sequences, animation, mesh and textures.

Everything is numpy arrays. The raw bytes are kept (Mdl.data) because the direct writer (core/mdl_write.py) leaves every byte
before the body parts untouched: bones, hitboxes, sequences and the animation data are copied, never re-encoded.

Conventions, taken from the engine's studio renderer:
  * a bone's `value` (position, then x y z angles in radians) is its rest pose, the pose of the reference SMD it was compiled from;
  * an animation stores run length coded deltas from it, `raw * scale + value`;
  * vertices are stored in the space of the bone they follow, so world = bone_world * stored.
Reading only. ASCII only.
"""
from __future__ import annotations

import struct
from dataclasses import dataclass, field

import numpy as np

HEADER_NAMES = ["flags", "numbones", "boneindex", "numbonecontrollers", "bonecontrollerindex", "numhitboxes", "hitboxindex",
                "numseq", "seqindex", "numseqgroups", "seqgroupindex", "numtextures", "textureindex", "texturedataindex",
                "numskinref", "numskinfamilies", "skinindex", "numbodyparts", "bodypartindex", "numattachments",
                "attachmentindex", "soundtable", "soundindex", "soundgroups", "soundgroupindex", "numtransitions",
                "transitionindex"]
STUDIO_NF_FLATSHADE = 0x1
STUDIO_NF_CHROME = 0x2
STUDIO_NF_FULLBRIGHT = 0x4
STUDIO_NF_MASKED = 0x40


def cstr(b: bytes) -> str:
    return b.split(b"\x00")[0].decode("latin-1")


def euler_to_quat(ang: np.ndarray) -> np.ndarray:
    """The engine's AngleQuaternion. ang (..., 3) radians as (x, y, z); returns (..., 4) as (q0, q1, q2, q3)."""
    ang = np.asarray(ang, dtype=np.float64)
    sy, cy = np.sin(ang[..., 2] * 0.5), np.cos(ang[..., 2] * 0.5)
    sp, cp = np.sin(ang[..., 1] * 0.5), np.cos(ang[..., 1] * 0.5)
    sr, cr = np.sin(ang[..., 0] * 0.5), np.cos(ang[..., 0] * 0.5)
    q = np.empty(ang.shape[:-1] + (4,))
    q[..., 0] = sr * cp * cy - cr * sp * sy
    q[..., 1] = cr * sp * cy + sr * cp * sy
    q[..., 2] = cr * cp * sy - sr * sp * cy
    q[..., 3] = cr * cp * cy + sr * sp * sy
    return q


def quat_to_matrix(q: np.ndarray) -> np.ndarray:
    """The engine's QuaternionMatrix. q (..., 4) -> (..., 3, 3)."""
    q0, q1, q2, q3 = q[..., 0], q[..., 1], q[..., 2], q[..., 3]
    m = np.empty(q.shape[:-1] + (3, 3))
    m[..., 0, 0] = 1.0 - 2.0 * q1 * q1 - 2.0 * q2 * q2
    m[..., 1, 0] = 2.0 * q0 * q1 + 2.0 * q3 * q2
    m[..., 2, 0] = 2.0 * q0 * q2 - 2.0 * q3 * q1
    m[..., 0, 1] = 2.0 * q0 * q1 - 2.0 * q3 * q2
    m[..., 1, 1] = 1.0 - 2.0 * q0 * q0 - 2.0 * q2 * q2
    m[..., 2, 1] = 2.0 * q1 * q2 + 2.0 * q3 * q0
    m[..., 0, 2] = 2.0 * q0 * q2 + 2.0 * q3 * q1
    m[..., 1, 2] = 2.0 * q1 * q2 - 2.0 * q3 * q0
    m[..., 2, 2] = 1.0 - 2.0 * q0 * q0 - 2.0 * q1 * q1
    return m


def matrix_to_euler(m: np.ndarray) -> np.ndarray:
    """Inverse of the matrix built from euler_to_quat (the engine's AngleMatrix convention): (3, 3) -> (x, y, z) radians."""
    # R = Rz(z) * Ry(y) * Rx(x) for the matrix above
    sy = -m[2, 0]
    sy = max(-1.0, min(1.0, sy))
    y = float(np.arcsin(sy))
    if abs(sy) < 0.99999:
        x = float(np.arctan2(m[2, 1], m[2, 2]))
        z = float(np.arctan2(m[1, 0], m[0, 0]))
    else:
        x = float(np.arctan2(-m[1, 2], m[1, 1]))
        z = 0.0
    return np.array([x, y, z])


@dataclass
class Bone:
    name: str
    parent: int
    value: np.ndarray        # 6 floats: x y z, rot x y z
    scale: np.ndarray        # 6 floats


@dataclass
class Texture:
    name: str
    flags: int
    width: int
    height: int
    pixels: np.ndarray       # (h, w) uint8 palette indices
    palette: np.ndarray      # (256, 3) uint8

    def rgb(self) -> np.ndarray:
        return self.palette[self.pixels]


@dataclass
class Submesh:
    """One mesh of the model: triangles that share a texture. Indices point into the model's vertex and normal arrays."""
    skinref: int
    tris: np.ndarray         # (n, 3, 4) int32: vertex index, normal index, s, t (pixels)


@dataclass
class Geometry:
    verts: np.ndarray        # (n, 3) float32, bone space
    vbone: np.ndarray        # (n,) int
    norms: np.ndarray        # (m, 3) float32, bone space
    nbone: np.ndarray        # (m,) int
    meshes: list = field(default_factory=list)

    def triangle_count(self) -> int:
        return int(sum(len(m.tris) for m in self.meshes))


class Mdl:
    def __init__(self, data: bytes, path: str = ""):
        if len(data) < 244 or data[:4] != b"IDST":
            raise ValueError("not an IDST studio model: %s" % (path or "<bytes>"))
        self.data = bytes(data)
        self.path = path
        d = self.data
        self.version = struct.unpack_from("<i", d, 4)[0]
        if self.version != 10:
            raise ValueError("studio model version %d (only 10 is supported)" % self.version)
        self.name = cstr(d[8:72])
        self.length = struct.unpack_from("<i", d, 72)[0]
        self.eyeposition = np.array(struct.unpack_from("<3f", d, 76))
        self.hull_min = np.array(struct.unpack_from("<3f", d, 88))
        self.hull_max = np.array(struct.unpack_from("<3f", d, 100))
        self.bb_min = np.array(struct.unpack_from("<3f", d, 112))
        self.bb_max = np.array(struct.unpack_from("<3f", d, 124))
        self.h = dict(zip(HEADER_NAMES, struct.unpack_from("<%di" % len(HEADER_NAMES), d, 136)))
        self.bones = self._bones()
        self.hitboxes = self._hitboxes()
        self.sequences = self._sequences()
        self.controllers = self._controllers()
        self.attachments = self._attachments()
        self.textures = self._textures()
        self.skin = self._skin()
        self._anim_cache: dict = {}
        self.hand_edit = None               # a core/handpose.Edit played on top of the animations
        self._raw_cache: dict = {}
        self._rest = None

    @classmethod
    def load(cls, path: str) -> "Mdl":
        with open(path, "rb") as f:
            return cls(f.read(), path)

    # ---- tables ---------------------------------------------------------------------------------------------------
    def _bones(self):
        d, h = self.data, self.h
        out = []
        for i in range(h["numbones"]):
            o = h["boneindex"] + 112 * i
            name = cstr(d[o:o + 32])
            parent = struct.unpack_from("<i", d, o + 32)[0]
            value = np.array(struct.unpack_from("<6f", d, o + 64))
            scale = np.array(struct.unpack_from("<6f", d, o + 88))
            out.append(Bone(name, parent, value, scale))
        return out

    def _hitboxes(self):
        d, h = self.data, self.h
        out = []
        for i in range(h["numhitboxes"]):
            o = h["hitboxindex"] + 32 * i
            bone, group = struct.unpack_from("<2i", d, o)
            out.append({"bone": bone, "group": group,
                        "min": np.array(struct.unpack_from("<3f", d, o + 8)),
                        "max": np.array(struct.unpack_from("<3f", d, o + 20))})
        return out

    def _sequences(self):
        d, h = self.data, self.h
        out = []
        for i in range(h["numseq"]):
            o = h["seqindex"] + 176 * i
            fps = struct.unpack_from("<f", d, o + 32)[0]
            flags, activity, actweight, numevents, eventindex, numframes = struct.unpack_from("<6i", d, o + 36)
            numblends, animindex = struct.unpack_from("<2i", d, o + 120)
            seqgroup = struct.unpack_from("<i", d, o + 156)[0]
            numpivots = struct.unpack_from("<i", d, o + 60)[0]
            motiontype, motionbone = struct.unpack_from("<2i", d, o + 68)
            events = []
            for k in range(numevents):
                eo = eventindex + 76 * k
                fr, ev, ty = struct.unpack_from("<3i", d, eo)
                events.append({"frame": fr, "event": ev, "type": ty, "options": cstr(d[eo + 12:eo + 76])})
            out.append({"label": cstr(d[o:o + 32]), "fps": fps, "flags": flags, "activity": activity, "actweight": actweight,
                        "numframes": numframes, "numblends": max(1, numblends), "animindex": animindex,
                        "seqgroup": seqgroup, "bbmin": np.array(struct.unpack_from("<3f", d, o + 96)),
                        "bbmax": np.array(struct.unpack_from("<3f", d, o + 108)),
                        "motiontype": motiontype, "motionbone": motionbone, "numpivots": numpivots,
                        "linearmovement": np.array(struct.unpack_from("<3f", d, o + 76)),
                        "blendtype": struct.unpack_from("<2i", d, o + 128), "blendstart": struct.unpack_from("<2f", d, o + 136),
                        "blendend": struct.unpack_from("<2f", d, o + 144),
                        "entrynode": struct.unpack_from("<i", d, o + 160)[0], "exitnode": struct.unpack_from("<i", d, o + 164)[0],
                        "nodeflags": struct.unpack_from("<i", d, o + 168)[0], "events": events})
        return out

    def _controllers(self):
        d, h = self.data, self.h
        out = []
        for i in range(h["numbonecontrollers"]):
            o = h["bonecontrollerindex"] + 24 * i
            bone, ty, start, end, rest, index = struct.unpack_from("<2i2f2i", d, o)
            out.append({"bone": bone, "type": ty, "start": start, "end": end, "rest": rest, "index": index})
        return out

    def _attachments(self):
        d, h = self.data, self.h
        out = []
        for i in range(h["numattachments"]):
            o = h["attachmentindex"] + 88 * i
            ty, bone = struct.unpack_from("<2i", d, o + 32)
            out.append({"name": cstr(d[o:o + 32]), "type": ty, "bone": bone, "org": np.array(struct.unpack_from("<3f", d, o + 40))})
        return out

    def _textures(self):
        d, h = self.data, self.h
        out = []
        for i in range(h["numtextures"]):
            o = h["textureindex"] + 80 * i
            name = cstr(d[o:o + 64])
            flags, w, hh, idx = struct.unpack_from("<4i", d, o + 64)
            pix = np.frombuffer(d, dtype=np.uint8, count=w * hh, offset=idx).reshape(hh, w).copy()
            pal = np.frombuffer(d, dtype=np.uint8, count=768, offset=idx + w * hh).reshape(256, 3).copy()
            out.append(Texture(name, flags, w, hh, pix, pal))
        return out

    def _skin(self):
        h = self.h
        n = h["numskinref"] * h["numskinfamilies"]
        if n <= 0:
            return np.zeros((1, 1), dtype=np.int16)
        return np.array(struct.unpack_from("<%dh" % n, self.data, h["skinindex"]), dtype=np.int16).reshape(
            h["numskinfamilies"], h["numskinref"])

    # ---- the skeleton -----------------------------------------------------------------------------------------------
    @property
    def nbones(self) -> int:
        return len(self.bones)

    def bone_index(self, name: str) -> int:
        for i, b in enumerate(self.bones):
            if b.name == name:
                return i
        raise KeyError(name)

    def rest_world(self) -> np.ndarray:
        """(nbones, 3, 4) world matrices of the rest pose (the bones' own values)."""
        if self._rest is None:
            pos = np.array([b.value[:3] for b in self.bones])
            ang = np.array([b.value[3:] for b in self.bones])
            self._rest = self.compose(pos[None], euler_to_quat(ang)[None])[0]
        return self._rest

    def compose(self, pos: np.ndarray, quat: np.ndarray) -> np.ndarray:
        """Local (pos (f, nb, 3), quat (f, nb, 4)) to world matrices (f, nb, 3, 4) down the bone tree."""
        f, nb = pos.shape[:2]
        out = np.zeros((f, nb, 3, 4))
        rot = quat_to_matrix(quat)
        for i, b in enumerate(self.bones):
            if b.parent < 0:
                out[:, i, :, :3] = rot[:, i]
                out[:, i, :, 3] = pos[:, i]
            else:
                p = out[:, b.parent]
                out[:, i, :, :3] = np.einsum("fab,fbc->fac", p[:, :, :3], rot[:, i])
                out[:, i, :, 3] = np.einsum("fab,fb->fa", p[:, :, :3], pos[:, i]) + p[:, :, 3]
        return out

    # ---- animation --------------------------------------------------------------------------------------------------
    def _channel(self, anim_off: int, j: int, nf: int):
        """One run length coded channel as nf raw values, or None when the channel has no data."""
        d = self.data
        off = struct.unpack_from("<H", d, anim_off + 2 * j)[0]
        if off == 0:
            return None
        p = anim_off + off
        vals = np.zeros(nf, dtype=np.float64)
        f = 0
        while f < nf:
            valid, total = d[p], d[p + 1]
            if total < valid or total == 0:
                data = np.frombuffer(d, dtype="<i2", count=1, offset=p + 2)
                vals[f:] = data[0]
                break
            data = np.frombuffer(d, dtype="<i2", count=valid, offset=p + 2)
            n = min(total, nf - f)
            if valid >= n:
                vals[f:f + n] = data[:n]
            else:
                vals[f:f + valid] = data
                vals[f + valid:f + n] = data[valid - 1]
            f += n
            p += 2 * (valid + 1)
        return vals

    def animation(self, seq: int):
        """(pos (blends, frames, nb, 3), quat (blends, frames, nb, 4)) local transforms for a sequence, all frames."""
        if seq in self._anim_cache:
            return self._anim_cache[seq]
        s = self.sequences[seq]
        if s["seqgroup"] != 0:
            raise ValueError("sequence %d lives in another file" % seq)
        nf, nb, nbl = s["numframes"], self.nbones, s["numblends"]
        pos = np.zeros((nbl, nf, nb, 3))
        quat = np.zeros((nbl, nf, nb, 4))
        rawall = np.zeros((nbl, nf, nb, 6))
        off = self.hand_edit.offsets(seq, nf) if self.hand_edit is not None else {}
        for bl in range(nbl):
            for i, b in enumerate(self.bones):
                anim_off = s["animindex"] + (bl * nb + i) * 12
                v = np.tile(b.value, (nf, 1))
                for j in range(6):
                    raw = self._channel(anim_off, j, nf)
                    if raw is not None:
                        v[:, j] += raw * b.scale[j]
                if i in off:
                    v = v + off[i]
                rawall[bl, :, i] = v
                pos[bl, :, i] = v[:, :3]
                quat[bl, :, i] = euler_to_quat(v[:, 3:])
        self._anim_cache[seq] = (pos, quat)
        self._raw_cache[seq] = rawall
        return pos, quat

    def with_hand(self, edit):
        """A copy of this model that plays its animations with a hand pose (core/handpose.Edit, or {bone: offset}) added."""
        import copy
        from .handpose import as_edit
        m = copy.copy(self)
        m._anim_cache, m._raw_cache = {}, {}
        m.hand_edit = as_edit(edit)
        return m

    def raw_animation(self, seq: int):
        """(blends, frames, nb, 6): x y z and the rotation as euler angles in radians, as the file keeps them."""
        self.animation(seq)
        return self._raw_cache[seq]

    def pose(self, seq: int, frame: float = 0.0, blend: float = 0.0) -> np.ndarray:
        """World matrices (nb, 3, 4) of one sequence at a (fractional) frame and a blend in 0..1."""
        pos, quat = self.animation(seq)
        nbl, nf = pos.shape[:2]
        f0 = int(np.floor(frame)) % nf if nf else 0
        f1 = (f0 + 1) % nf if nf else 0
        t = frame - np.floor(frame)
        b = blend * (nbl - 1)
        b0 = int(np.floor(b))
        b1 = min(b0 + 1, nbl - 1)
        bt = b - b0

        def mix(bl, fr_a, fr_b, k):
            p = pos[bl, fr_a] * (1 - k) + pos[bl, fr_b] * k
            qa, qb = quat[bl, fr_a], quat[bl, fr_b]
            sign = np.where((qa * qb).sum(-1, keepdims=True) < 0, -1.0, 1.0)
            q = qa * (1 - k) + qb * sign * k
            q /= np.linalg.norm(q, axis=-1, keepdims=True)
            return p, q

        p0, q0 = mix(b0, f0, f1, t)
        if b1 != b0 and bt > 0:
            p1, q1 = mix(b1, f0, f1, t)
            sign = np.where((q0 * q1).sum(-1, keepdims=True) < 0, -1.0, 1.0)
            q0 = q0 * (1 - bt) + q1 * sign * bt
            q0 /= np.linalg.norm(q0, axis=-1, keepdims=True)
            p0 = p0 * (1 - bt) + p1 * bt
        return self.compose(p0[None], q0[None])[0]

    # ---- geometry ---------------------------------------------------------------------------------------------------
    def geometry(self, body: int = 0) -> Geometry:
        """The first body part's chosen model: vertices, normals and the meshes' triangles (strips and fans expanded)."""
        d, h = self.data, self.h
        if h["numbodyparts"] == 0:
            raise ValueError("model has no body part")
        o = h["bodypartindex"]
        nummodels, base, modelindex = struct.unpack_from("<3i", d, o + 64)
        idx = (body // base) % nummodels if nummodels else 0
        mo = modelindex + 112 * idx
        nmesh, meshindex, nverts, vinfo, vidx, nnorms, ninfo, nidx = struct.unpack_from("<8i", d, mo + 72)
        verts = np.frombuffer(d, dtype="<f4", count=nverts * 3, offset=vidx).reshape(nverts, 3).copy()
        vbone = np.frombuffer(d, dtype=np.uint8, count=nverts, offset=vinfo).astype(np.int32)
        norms = np.frombuffer(d, dtype="<f4", count=nnorms * 3, offset=nidx).reshape(nnorms, 3).copy()
        nbone = np.frombuffer(d, dtype=np.uint8, count=nnorms, offset=ninfo).astype(np.int32)
        g = Geometry(verts, vbone, norms, nbone)
        for j in range(nmesh):
            mo2 = meshindex + 20 * j
            ntris, triindex, skinref = struct.unpack_from("<3i", d, mo2)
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
                        tri = (pts[0], pts[k + 1], pts[k + 2])
                    elif k % 2 == 0:
                        tri = (pts[k], pts[k + 1], pts[k + 2])
                    else:
                        tri = (pts[k + 1], pts[k], pts[k + 2])
                    tris.append(tri)
            g.meshes.append(Submesh(skinref, np.array(tris, dtype=np.int32).reshape(-1, 3, 4)))
        return g

    def world_vertices(self, g: Geometry, bones_world: np.ndarray):
        """Vertices and normals of a geometry moved by (nb, 3, 4) world matrices."""
        wv = np.einsum("nab,nb->na", bones_world[g.vbone][:, :, :3], g.verts.astype(np.float64)) + bones_world[g.vbone][:, :, 3]
        wn = np.einsum("nab,nb->na", bones_world[g.nbone][:, :, :3], g.norms.astype(np.float64))
        return wv, wn

    def flat_mesh(self, g: Geometry, bones_world: np.ndarray):
        """Expanded for drawing, three corners per triangle, counter-clockwise outward: position, normal, uv in 0..1, texture index per
        corner, vertex index."""
        wv, wn = self.world_vertices(g, bones_world)
        pos, nor, uv, tex, vid = [], [], [], [], []
        for m in g.meshes:
            # the engine draws clockwise faces; the program everywhere else keeps counter-clockwise outward, so swap two corners
            t = m.tris[:, [0, 2, 1]].reshape(-1, 4)
            pos.append(wv[t[:, 0]])
            nor.append(wn[t[:, 1]])
            ti = int(self.skin[0][m.skinref]) if m.skinref < self.skin.shape[1] else 0
            tw, th = self.textures[ti].width, self.textures[ti].height
            uv.append(np.stack([t[:, 2] / float(tw), t[:, 3] / float(th)], axis=1))
            tex.append(np.full(len(t) // 3, ti, dtype=np.int32))
            vid.append(t[:, 0])
        return (np.concatenate(pos), np.concatenate(nor), np.concatenate(uv), np.concatenate(tex), np.concatenate(vid))

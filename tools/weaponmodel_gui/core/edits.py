"""Changes made by hand in the editors, kept as data on the stage, so the pipeline puts them back whenever it redoes a step (a refit,
the self-repair) instead of losing them:

    Stage.mesh_delta     (n, 3) per vertex of the fitted mesh, added after every fit             the mesh editor
    Stage.face_keep      (t,) bool, faces deleted in the mesh editor are False                   the mesh editor
    Stage.bone_moves     {bone: (dx, dy, dz)} a joint moved in its parent's space                 the bone editor
    Stage.skin_override  [(x, y, z, bone)]: the vertex nearest each point follows that bone       the bone editor's bone brush
    Stage.anim_edits     [{seq, bone, frame, spread, rot (degrees), pos}]                        the animation editor
The painted picture needs no record: it is Stage.baked itself, and "texture" in Stage.edits stops anything baking over it.

A moved joint changes the bone's value in the file, which is the bone's offset from its parent in the rest pose AND in every frame of
every animation (a frame's offset is value + delta * scale), so the whole skeleton moves the same way in every animation. The mesh is
written again in bone space from the new rest pose, so it stays where it is: only the pivot moves.

An animation edit turns a bone by an extra rotation (in its own space, after the animation's) and moves it by an extra offset, over one
frame with a smooth fall-off of `spread` frames on each side, or over the whole sequence (spread < 0). The sequences touched are
encoded again the way core/stance.py encodes a borrowed stance, and appended to the model's bytes for core/mdl_write.py to move.
ASCII only.
"""
from __future__ import annotations

import math
import struct

import numpy as np

from core import stance as STN
from core.mdl_read import Mdl, euler_to_quat, matrix_to_euler, quat_to_matrix

BONE_SIZE = 112
VALUE_AT = 64
SCALE_AT = 88
SEQ_SIZE = 176


def _keep(src: Mdl, m: Mdl) -> Mdl:
    for a in ("extra", "stance"):
        if getattr(src, a, None) is not None:
            setattr(m, a, getattr(src, a))
    return m


def move_bones(donor: Mdl, moves: dict) -> Mdl:
    """The donor with each bone in `moves` shifted by (dx, dy, dz) in its parent's space."""
    if not moves:
        return donor
    data = bytearray(donor.data)
    bi = donor.h["boneindex"]
    for b, d in moves.items():
        o = bi + BONE_SIZE * int(b) + VALUE_AT
        v = list(struct.unpack_from("<6f", data, o))
        for a in range(3):
            v[a] += float(d[a])
        struct.pack_into("<6f", data, o, *v)
    return _keep(donor, Mdl(bytes(data), donor.path or "<donor with moved joints>"))


def apply_skin_override(sk, override) -> int:
    """Each (x, y, z, bone) makes the skinned vertex nearest that point follow that bone. Returns how many vertices were set."""
    if not override or sk is None:
        return 0
    pts = np.array([o[:3] for o in override], dtype=np.float64)
    bones = np.array([int(o[3]) for o in override], dtype=np.int64)
    n = 0
    for a in range(0, len(pts), 2048):
        d = ((sk.pos[None, :, :] - pts[a:a + 2048, None, :]) ** 2).sum(axis=2)
        j = np.argmin(d, axis=1)
        close = d[np.arange(len(j)), j] < 1e-4
        sk.bone[j[close]] = bones[a:a + 2048][close]
        n += int(close.sum())
    return n


def _weights(nf: int, frame: float, spread: int, loop: bool) -> np.ndarray:
    if spread is None or spread < 0:
        return np.ones(nf)
    f = np.arange(nf, dtype=np.float64)
    d = np.abs(f - float(frame))
    if loop and nf > 1:
        d = np.minimum(d, nf - d)
    w = np.clip(1.0 - d / (float(spread) + 1.0), 0.0, 1.0)
    return 0.5 - 0.5 * np.cos(math.pi * w)            # a smooth rise and fall


def edited_raw(donor: Mdl, seq: int, edits) -> np.ndarray:
    """(blends, frames, nb, 6) of a sequence with the edits for it applied."""
    raw = donor.raw_animation(seq).copy()
    s = donor.sequences[seq]
    loop = bool(s["flags"] & STN.LOOPING)
    nf = raw.shape[1]
    for e in edits:
        if int(e["seq"]) != seq:
            continue
        b = int(e["bone"])
        w = _weights(nf, float(e.get("frame", 0)), int(e.get("spread", -1)), loop)
        pos = np.asarray(e.get("pos", (0, 0, 0)), dtype=np.float64)
        rot = np.radians(np.asarray(e.get("rot", (0, 0, 0)), dtype=np.float64))
        raw[:, :, b, :3] += w[None, :, None] * pos[None, None, :]
        if np.any(rot != 0):
            for f in range(nf):
                if w[f] <= 1e-6:
                    continue
                off = quat_to_matrix(euler_to_quat((rot * w[f])[None]))[0]
                for bl in range(raw.shape[0]):
                    m = quat_to_matrix(euler_to_quat(raw[bl, f, b, 3:][None]))[0] @ off
                    raw[bl, f, b, 3:] = matrix_to_euler(m)
    return raw


def rewrite_sequences(target: Mdl, new_raw: dict) -> Mdl:
    """The model with the sequences in new_raw ({index: (blends, frames, nb, 6)}) encoded again, with the same frame counts; bone
    channels that need a wider range get it (and every other sequence using them is encoded again with it). Keeps a borrowed
    stance's block and adds the new one after it."""
    if not new_raw:
        return target
    data = bytearray(target.data)
    nb = len(target.bones)
    value = np.array([b.value for b in target.bones])
    scale = np.array([b.scale for b in target.bones])
    widened = {}
    for ti, out in new_raw.items():
        dev = np.abs(out - value[None, None]).max(axis=(0, 1))
        need = dev / 32000.0
        for i, j in zip(*np.nonzero((need > scale) & (scale > 0))):
            widened[(int(i), int(j))] = max(widened.get((int(i), int(j)), 0.0), float(need[i, j]))
    new_scale = scale.copy()
    for (i, j), v in widened.items():
        new_scale[i, j] = v
        struct.pack_into("<f", data, target.h["boneindex"] + BONE_SIZE * i + SCALE_AT + 4 * j, float(v))
    todo = dict(new_raw)
    if widened:
        for ti, s_ in enumerate(target.sequences):
            if ti in todo or s_["seqgroup"]:
                continue
            ai = s_["animindex"]
            if any(struct.unpack_from("<H", target.data, ai + (bl * nb + i) * 12 + 2 * j)[0]
                   for bl in range(s_["numblends"]) for (i, j) in widened):
                todo[ti] = target.raw_animation(ti)
    old = getattr(target, "extra", None)
    base = old["base"] if old else len(data)
    fields = list(old["fields"]) if old else []
    blob = bytearray(data[base:]) if old else bytearray()
    data = data[:base]
    for ti in sorted(todo):
        s_ = target.sequences[ti]
        block = STN._encode_sequence(value, new_scale, todo[ti])
        if block is None:
            raise ValueError("%s is too long to encode" % s_["label"])
        while len(blob) % 4:
            blob.extend(b"\x00")
        start = base + len(blob)
        blob.extend(block)
        o = target.h["seqindex"] + SEQ_SIZE * ti
        struct.pack_into("<i", data, o + 124, start)
        fields.append(o + 124)
    m = Mdl(bytes(data + blob), target.path)
    m.extra = {"base": base, "blob": bytes(blob), "fields": sorted(set(fields))}
    if getattr(target, "stance", None) is not None:
        m.stance = target.stance
    return m


def apply_anim_edits(donor: Mdl, edits) -> Mdl:
    if not edits:
        return donor
    seqs = sorted({int(e["seq"]) for e in edits})
    return rewrite_sequences(donor, {s: edited_raw(donor, s, edits) for s in seqs})


def pose_with_edits(m: Mdl, seq: int, frame: float, edits) -> np.ndarray:
    """World matrices (nb, 3, 4) of a sequence at a frame with the animation edits applied (for the editor's live view)."""
    if not any(int(e["seq"]) == seq for e in edits):
        return m.pose(seq, frame)
    raw = edited_raw(m, seq, edits)
    nf = raw.shape[1]
    f0 = int(np.floor(frame)) % nf
    f1 = (f0 + 1) % nf
    t = frame - np.floor(frame)
    pos = raw[0, f0, :, :3] * (1 - t) + raw[0, f1, :, :3] * t
    qa, qb = euler_to_quat(raw[0, f0, :, 3:]), euler_to_quat(raw[0, f1, :, 3:])
    sign = np.where((qa * qb).sum(-1, keepdims=True) < 0, -1.0, 1.0)
    q = qa * (1 - t) + qb * sign * t
    q /= np.linalg.norm(q, axis=-1, keepdims=True)
    return m.compose(pos[None], q[None])[0]

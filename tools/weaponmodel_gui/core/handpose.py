"""Hand pose: turns and moves added to bones of a v_ model, for every animation, for one animation, or on single frames.

An Edit has three layers that add up:
    all    {bone: offset}                     every frame of every animation
    seq    {animation: {bone: offset}}        every frame of one animation
    keys   {animation: {bone: {frame: offset}}}   keyframes: the offset is held before the first key, blended between keys, held after
                                              the last (so one key on frame 12 of "reload" moves the hand in all of "reload")
An offset is (x, y, z, rotation x, rotation y, rotation z): units and radians, added to the bone's own values in the animation.

The preview and the file use the same numbers. Mdl.with_hand(edit) plays the animations with the offsets added (the live preview);
apply(mdl, edit) writes them into the animation data (the file). The head of the donor stays byte for byte, apart from the animation
pointers of the re-encoded animations and the scale of the bone channels that needed a wider range; the new animation blocks are
appended to the end of the donor's bytes and moved behind the rebuilt body by mdl_parts.write_parts (the same way core/stance.py of the
playermodel tool does it). ASCII only.
"""
from __future__ import annotations

import struct

import numpy as np

from .mdl_read import Mdl

SEQ_SIZE = 176


def _vec(v) -> np.ndarray:
    return np.asarray(v, dtype=np.float64).reshape(6).copy()


def _nz(v) -> bool:
    return bool(np.abs(np.asarray(v, dtype=np.float64)).max() > 1e-9)


class Edit:
    def __init__(self, all: dict | None = None, seq: dict | None = None, keys: dict | None = None):
        self.all = {int(b): _vec(v) for b, v in (all or {}).items() if _nz(v)}
        self.seq = {}
        for s, d in (seq or {}).items():
            d = {int(b): _vec(v) for b, v in d.items() if _nz(v)}
            if d:
                self.seq[int(s)] = d
        self.keys = {}
        for s, d in (keys or {}).items():
            out = {}
            for b, fr in d.items():
                fr = {int(f): _vec(v) for f, v in fr.items() if _nz(v)}
                if fr:
                    out[int(b)] = fr
            if out:
                self.keys[int(s)] = out

    def empty(self) -> bool:
        return not (self.all or self.seq or self.keys)

    def bones(self) -> set:
        out = set(self.all)
        for d in self.seq.values():
            out |= set(d)
        for d in self.keys.values():
            out |= set(d)
        return out

    def touches(self, seq: int) -> bool:
        return bool(self.all) or seq in self.seq or seq in self.keys

    def offsets(self, seq: int, nf: int) -> dict:
        """{bone: (nf, 6)} offsets this edit adds to an animation of nf frames."""
        out: dict = {}

        def add(b, a):
            out[b] = out[b] + a if b in out else a.copy()

        for b, v in self.all.items():
            add(b, np.tile(v, (nf, 1)))
        for b, v in self.seq.get(seq, {}).items():
            add(b, np.tile(v, (nf, 1)))
        for b, fr in self.keys.get(seq, {}).items():
            fs = sorted(fr)
            xs = np.clip(np.array(fs, dtype=np.float64), 0, max(0, nf - 1))
            arr = np.stack([fr[f] for f in fs])
            t = np.arange(nf, dtype=np.float64)
            add(b, np.stack([np.interp(t, xs, arr[:, j]) for j in range(6)], axis=1))
        return out


def as_edit(x) -> Edit:
    """An Edit, or {bone: offset} read as an all-animations edit."""
    return x if isinstance(x, Edit) else Edit(all=x)


# ---- names (projects, the command line) --------------------------------------------------------------------------------
def _seq_index(mdl: Mdl, name: str) -> int:
    name = str(name)
    if name.startswith("#"):
        return int(name[1:])
    for i, s in enumerate(mdl.sequences):
        if s["label"] == name:
            return i
    raise ValueError("this donor has no animation %r" % name)


def _seq_name(mdl: Mdl, i: int) -> str:
    lab = mdl.sequences[i]["label"]
    return lab if sum(1 for s in mdl.sequences if s["label"] == lab) == 1 and lab else "#%d" % i


def _bone_index(mdl: Mdl, name: str) -> int:
    for i, b in enumerate(mdl.bones):
        if b.name == name:
            return i
    raise ValueError("this donor has no bone %r" % name)


def _deg(v) -> np.ndarray:
    a = _vec(v)
    a[3:] = np.radians(a[3:])
    return a


def from_named(mdl: Mdl, named: dict) -> Edit:
    """The saved form to an Edit. Units and DEGREES: {"all": {bone: [x, y, z, rx, ry, rz]}, "animations": {name: {bone: [...]}},
    "keys": {name: {frame: {bone: [...]}}}}. A flat {bone: [...]} is read as "all"."""
    if not named:
        return Edit()
    if not any(k in named for k in ("all", "animations", "keys")):
        named = {"all": named}
    a = {_bone_index(mdl, b): _deg(v) for b, v in (named.get("all") or {}).items()}
    s = {_seq_index(mdl, n): {_bone_index(mdl, b): _deg(v) for b, v in d.items()} for n, d in (named.get("animations") or {}).items()}
    k: dict = {}
    for n, frames in (named.get("keys") or {}).items():
        si = _seq_index(mdl, n)
        for f, d in frames.items():
            for b, v in d.items():
                k.setdefault(si, {}).setdefault(_bone_index(mdl, b), {})[int(f)] = _deg(v)
    return Edit(a, s, k)


def to_named(mdl: Mdl, edit: Edit) -> dict:
    """The inverse of from_named."""
    def deg(v):
        a = _vec(v)
        a[3:] = np.degrees(a[3:])
        return [round(float(x), 4) for x in a]

    out: dict = {}
    if edit.all:
        out["all"] = {mdl.bones[b].name: deg(v) for b, v in edit.all.items()}
    if edit.seq:
        out["animations"] = {_seq_name(mdl, s): {mdl.bones[b].name: deg(v) for b, v in d.items()} for s, d in edit.seq.items()}
    if edit.keys:
        keys: dict = {}
        for s, d in edit.keys.items():
            for b, fr in d.items():
                for f, v in fr.items():
                    keys.setdefault(_seq_name(mdl, s), {}).setdefault(str(f), {})[mdl.bones[b].name] = deg(v)
        out["keys"] = keys
    return out


# ---- writing ------------------------------------------------------------------------------------------------------------
def _encode_channel(vals: np.ndarray) -> bytes:
    """Raw int16 values of one channel over all frames as the engine's run length blocks (255 frames at most per block)."""
    out = bytearray()
    n_all = len(vals)
    f = 0
    while f < n_all:
        n = min(255, n_all - f)
        run = vals[f:f + n]
        valid = n
        while valid > 1 and run[valid - 1] == run[valid - 2]:
            valid -= 1
        out += struct.pack("<BB", valid, n)
        out += np.asarray(run[:valid], dtype="<i2").tobytes()
        f += n
    return bytes(out)


def _encode_sequence(value: np.ndarray, scale: np.ndarray, absolute: np.ndarray):
    """absolute (blends, frames, nbones, 6) local values to the animation block of a sequence, or None when an offset would overflow."""
    nbl, nf, nb, _ = absolute.shape
    table = bytearray(12 * nbl * nb)
    data = bytearray()
    for bl in range(nbl):
        for i in range(nb):
            spos = (bl * nb + i) * 12
            for j in range(6):
                if scale[i, j] == 0:
                    continue
                raw = np.clip(np.round((absolute[bl, :, i, j] - value[i, j]) / scale[i, j]), -32768, 32767).astype(np.int64)
                if not raw.any():
                    continue
                off = len(table) + len(data) - spos
                if off > 65535:
                    return None
                struct.pack_into("<H", table, spos + 2 * j, off)
                data += _encode_channel(raw)
    return bytes(table + data)


def apply(mdl: Mdl, edit, log=print) -> Mdl:
    """The donor with the edit written into the animation data of every animation it touches."""
    edit = as_edit(edit)
    if edit.empty():
        return mdl
    edited = mdl.with_hand(edit)
    data = bytearray(mdl.data)
    base = len(data)
    value = np.array([b.value for b in mdl.bones])
    scale = np.array([b.scale for b in mdl.bones])
    planned = []
    for ti, st in enumerate(mdl.sequences):
        if st["seqgroup"] or not edit.touches(ti):
            continue
        planned.append((ti, edited.raw_animation(ti)))
    # one scale per bone channel in the file: an offset can need more range than the animations had
    new_scale = scale.copy()
    widened = []
    for i in sorted(edit.bones()):
        for j in range(6):
            dev = max(float(np.abs(a[:, :, i, j] - value[i, j]).max()) for _, a in planned)
            need = dev / 30000.0
            if need > scale[i, j] * 1.0000001 and need > 0:
                new_scale[i, j] = need
                widened.append((i, j))
                struct.pack_into("<f", data, mdl.h["boneindex"] + 112 * i + 88 + 4 * j, float(need))
    blob = bytearray()
    fields = []
    for ti, a in planned:
        block = _encode_sequence(value, new_scale, a)
        if block is None:
            raise ValueError("animation %s is too long to re-encode" % mdl.sequences[ti]["label"])
        while len(blob) % 4:
            blob.extend(b"\x00")
        start = base + len(blob)
        blob.extend(block)
        o = mdl.h["seqindex"] + SEQ_SIZE * ti
        struct.pack_into("<i", data, o + 124, start)
        fields.append(o + 124)
    # a widened channel changes how every other animation that uses it decodes: those are re-encoded unchanged
    if widened:
        did = {t for t, _ in planned}
        nb = len(mdl.bones)
        for ti, st in enumerate(mdl.sequences):
            if ti in did or st["seqgroup"]:
                continue
            ai = st["animindex"]
            if any(struct.unpack_from("<H", mdl.data, ai + (bl * nb + i) * 12 + 2 * j)[0]
                   for bl in range(st["numblends"]) for (i, j) in widened):
                block = _encode_sequence(value, new_scale, mdl.raw_animation(ti))
                if block is None:
                    raise ValueError("animation %s cannot be re-encoded with the wider range" % st["label"])
                while len(blob) % 4:
                    blob.extend(b"\x00")
                start = base + len(blob)
                blob.extend(block)
                o = mdl.h["seqindex"] + SEQ_SIZE * ti
                struct.pack_into("<i", data, o + 124, start)
                fields.append(o + 124)
    m = Mdl(bytes(data + blob), mdl.path)
    m.extra = {"base": base, "blob": bytes(blob), "fields": fields}
    m.hands = {"bones": sorted(edit.bones()), "animations": len(planned), "widened": widened}
    log("hand pose: %d bones, %d animations written%s" % (
        len(edit.bones()), len(planned), ", %d bone channels got a wider range" % len(widened) if widened else ""))
    return m


def check(original: Mdl, edit, written: Mdl) -> list:
    """[(ok, text)]: the written model plays the pose the preview showed, and the bones the pose does not touch move as before."""
    edit = as_edit(edit)
    res = []
    if edit.empty():
        return res
    want = original.with_hand(edit)
    bones = edit.bones()
    free = [i for i in range(len(original.bones)) if i not in bones and not _below(original, i, bones)]
    worst, worst_other = 0.0, 0.0
    for ti, st in enumerate(original.sequences):
        if st["seqgroup"]:
            continue
        nf = st["numframes"]
        for fr in sorted({0, nf // 3, nf // 2, max(0, nf - 1)}):
            a = want.pose(ti, float(fr))
            b = written.pose(ti, float(fr))
            o = original.pose(ti, float(fr))
            worst = max(worst, float(np.linalg.norm(a[:, :, 3] - b[:, :, 3], axis=1).max()))
            if free:
                worst_other = max(worst_other, float(np.linalg.norm(o[free][:, :, 3] - b[free][:, :, 3], axis=1).max()))
    res.append((worst < 0.05, "the written hand pose matches the preview within %.4f units" % worst))
    res.append((worst_other < 0.05, "the bones the pose does not touch move as before (within %.4f units)" % worst_other))
    return res


def _below(mdl: Mdl, bone: int, bones: set) -> bool:
    """True when `bone` hangs under one of the edited bones (it moves with them)."""
    b = mdl.bones[bone].parent
    while b >= 0:
        if b in bones:
            return True
        b = mdl.bones[b].parent
    return False

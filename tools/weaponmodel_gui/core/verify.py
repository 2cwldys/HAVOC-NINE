"""Checks a built weapon model against its donor and against what the engine takes.

check(data, donor, result=None) returns a list of (level, text), level one of "ok", "warn", "fail". Everything is read from the
bytes, so it checks the file and not the intermediate data. ASCII only.
"""
from __future__ import annotations

import struct

import numpy as np

from . import mdl_parts as MP
from .donor import Donor
from .mdl_read import Mdl

MAX_NORMS = 2048


def _patched_ranges(donor: Mdl):
    """Byte ranges of the head the program edits on purpose: attachment origins and event option texts."""
    out = []
    h = donor.h
    ai = h["attachmentindex"]
    for i in range(len(donor.attachments)):
        out.append((ai + 88 * i + 40, ai + 88 * i + 52))
    for si in range(len(donor.sequences)):
        s = h["seqindex"] + 176 * si
        ne, ei = struct.unpack_from("<2i", donor.data, s + 48)
        for e in range(ne):
            out.append((ei + 76 * e + 12, ei + 76 * e + 76))
    return out


def check(data: bytes, donor: Donor, result=None, placement_note: bool = True):
    res = []

    def ok(t):
        res.append(("ok", t))

    def warn(t):
        res.append(("warn", t))

    def fail(t):
        res.append(("fail", t))

    try:
        m = Mdl(data)
        parts = MP.read_parts(m)
    except Exception as e:
        return [("fail", "the file cannot be read back: %s" % e)]
    ok("the file reads back: %d bytes, %d bones, %d sequences" % (len(data), m.nbones, len(m.sequences)))
    dm = donor.mdl
    # head bytes
    hi = dm.h["bodypartindex"]
    if m.h["bodypartindex"] != hi:
        fail("the head moved: body parts start at %d, the donor's at %d" % (m.h["bodypartindex"], hi))
    else:
        mask = np.ones(hi, dtype=bool)
        for a, b in _patched_ranges(dm):
            mask[a:b] = False
        # the name, file length and the texture/skin/body counts live in the header block and are rewritten on purpose
        for a, b in ((8, 76), (180, 244)):
            mask[a:b] = False
        extra = getattr(dm, "extra", None)
        for q in (extra["fields"] if extra else []):
            mask[q:q + 4] = False
        a1 = np.frombuffer(data[:hi], dtype=np.uint8)
        a2 = np.frombuffer(dm.data[:hi], dtype=np.uint8)
        diff = int(((a1 != a2) & mask).sum())
        if diff:
            fail("%d bytes of the donor's bones, hitboxes or animations changed" % diff)
        else:
            ok("the donor's bones, hitboxes and all %d sequences are byte for byte the same%s" % (
                len(dm.sequences), " (apart from the hand pose you set)" if extra else ""))
            if extra:
                tail = data[len(data) - len(extra["blob"]):] if len(data) >= len(extra["blob"]) else b""
                (ok if tail == extra["blob"] else fail)("the re-encoded hand animations are in the file, unchanged")
    # limits
    worst_v = max((len(mo.verts) for b in parts.bodies for mo in b.models), default=0)
    worst_n = max((sum(len(me.norms) for me in mo.meshes) for b in parts.bodies for mo in b.models), default=0)
    worst_t = max((len(me.tris) for b in parts.bodies for mo in b.models for me in mo.meshes), default=0)
    (fail if worst_v > MP.MAX_VERTS else ok)("most vertices in a model: %d of %d" % (worst_v, MP.MAX_VERTS))
    (fail if worst_n > MAX_NORMS else ok)("most normals in a model: %d of %d" % (worst_n, MAX_NORMS))
    (fail if worst_t > MP.MAX_TRIS else ok)("most triangles in a mesh: %d of %d" % (worst_t, MP.MAX_TRIS))
    for t in parts.textures:
        h, w = t.pixels.shape
        if w > MP.MAX_TEX or h > MP.MAX_TEX:
            fail("picture %s is %dx%d, over %d" % (t.name, w, h, MP.MAX_TEX))
        elif w % 8 or h % 8:
            warn("picture %s is %dx%d: not a multiple of 8" % (t.name, w, h))
    ok("pictures: " + ", ".join("%s %dx%d" % (t.name, t.pixels.shape[1], t.pixels.shape[0]) for t in parts.textures))
    # every vertex bone exists, every normal index in range, every skinref in the table
    nb = m.nbones
    bad = 0
    for b in parts.bodies:
        for mo in b.models:
            if len(mo.vbone) and (mo.vbone.max() >= nb or mo.vbone.min() < 0):
                bad += 1
            for me in mo.meshes:
                if len(me.tris) and (me.tris[:, :, 1].max() >= len(me.norms) or me.tris[:, :, 0].max() >= len(mo.verts)):
                    bad += 1
                if parts.skin is None or me.skinref >= parts.skin.shape[1]:
                    bad += 1
    (fail if bad else ok)("bone, vertex, normal and skin references" + (" are broken in %d places" % bad if bad else " are all valid"))
    # arms kept
    def tname(pp, me):
        return pp.textures[int(pp.skin[0][me.skinref])].name if pp.skin is not None and me.skinref < pp.skin.shape[1] else ""
    wname = result.parts.textures[-1].name if result is not None else None
    if donor.kind == "v":
        arm_names = {donor.parts.textures[i].name for i in donor.arm_tex}
        dn = sum(len(me.tris) for me in donor.parts.bodies[0].models[0].meshes if tname(donor.parts, me) in arm_names)
        nn = sum(len(me.tris) for me in parts.bodies[0].models[0].meshes if tname(parts, me) in arm_names)
        (ok if nn == dn else warn)("arm triangles: %d (the donor has %d)" % (nn, dn))
    if placement_note and wname:
        pos, _ = m.world_vertices(m.geometry(), m.pose(0, 0))
        g = m.geometry()
        sel = [me for me in g.meshes if m.textures[m.skin[0][me.skinref]].name == wname]
        if sel:
            idx = np.unique(np.concatenate([me.tris[:, :, 0].ravel() for me in sel]))
            pts = pos[idx]
            c0, b0, u0, s0, len0, mz0 = donor.weapon_frame()
            lo, hi_ = pts.min(0), pts.max(0)
            ln = float(np.ptp((pts - c0) @ b0))
            ratio = ln / max(len0, 1e-6)
            (ok if 0.6 <= ratio <= 1.7 else warn)("the weapon is %.0f%% of the donor weapon's length" % (100 * ratio))
            far = float(np.linalg.norm(pts.mean(0) - c0))
            (ok if far <= 0.45 * len0 + 2 else warn)("the weapon's middle is %.1f units from where the donor's weapon was" % far)
            res.append(("info", "weapon box x %.1f..%.1f  y %.1f..%.1f  z %.1f..%.1f" % (lo[0], hi_[0], lo[1], hi_[1], lo[2], hi_[2])))
    return res


def verdict(results):
    if any(l == "fail" for l, _ in results):
        return "FAIL"
    if any(l == "warn" for l, _ in results):
        return "WARN"
    return "OK"

"""The donor's skeleton fitted to the model, instead of the model stretched to the donor.

The old way (align.warp_z) stretches the mesh up and down until its crotch, armpit and neck sit at the donor's joint heights. The
picture stretches with it. Here the mesh keeps its own shape (only scaled as a whole to the donor's height) and the DONOR's bones
move: each bone's offset from its parent is scaled, in the rest pose and in every frame of every animation, so the hips, the
shoulders and the neck stand where the model has them. The animations stay the donor's own: a GoldSrc bone's position in a frame
is value + frame delta * scale, per axis, so scaling both value and scale of a bone's position channels scales that offset in
every frame at once.

    legs   (ground to crotch)  the root's height, the calves and the feet
    torso  (crotch to armpit)  the spine bones, the neck and the clavicles; the arms go with it
    head   (armpit to top)     the head bone
The hip width, the shoulder width and the fingers are not changed. Factors are kept within 0.6 .. 1.6.
ASCII only.
"""
from __future__ import annotations

import struct

from core.mdl_read import Mdl

BONE_SIZE = 112        # mstudiobone_t: name[32], parent, flags, bonecontroller[6], value[6], scale[6]
VALUE_AT = 64
SCALE_AT = 88


def _k(a, b):
    if a is None or b is None or b <= 1e-3:
        return 1.0
    return max(0.6, min(1.6, a / b))


def factors(lm, dl) -> dict:
    """lm: the mesh's landmarks after the uniform scale (align.Landmarks); dl: the donor's (align.donor_landmarks)."""
    k = {"legs": 1.0, "torso": 1.0, "head": 1.0}
    if lm.crotch is not None:
        k["legs"] = _k(lm.crotch - lm.ground, dl["crotch"] - dl["ground"])
        if lm.apex is not None:
            k["torso"] = _k(lm.apex - lm.crotch, dl["apex"] - dl["crotch"])
    if lm.apex is not None:
        k["head"] = _k(lm.top - lm.apex, dl["top"] - dl["apex"])
    return k


def fit(donor: Mdl, roles, k: dict) -> Mdl:
    """A copy of the donor whose bone offsets are scaled by k (factors())."""
    data = bytearray(donor.data)
    bi = donor.h["boneindex"]
    per = {}
    # the root (and every bone above the pelvis) carries the pelvis height
    b = roles.pelvis
    while b >= 0:
        per[b] = k["legs"]
        b = donor.bones[b].parent
    for s in ("L", "R"):
        per[roles.legs[s]["calf"]] = k["legs"]
        per[roles.legs[s]["foot"]] = k["legs"]
        for part in ("clav", "fore", "hand"):
            per[roles.arms[s][part]] = k["torso"]
    # the spine: its hitbox bones up to the neck, and the bones between the pelvis and the first of them
    for b in list(roles.spine) + [roles.neck]:
        x = b
        while x >= 0 and x != roles.pelvis and x not in per:
            per[x] = k["torso"]
            x = donor.bones[x].parent
    per[roles.head] = k["head"]
    for b, f in per.items():
        if abs(f - 1.0) < 1e-6:
            continue
        o = bi + BONE_SIZE * b
        v = list(struct.unpack_from("<6f", data, o + VALUE_AT))
        sc = list(struct.unpack_from("<6f", data, o + SCALE_AT))
        for a in range(3):
            v[a] *= f
            sc[a] *= f
        struct.pack_into("<6f", data, o + VALUE_AT, *v)
        struct.pack_into("<6f", data, o + SCALE_AT, *sc)
    m = Mdl(bytes(data), "<donor fitted to the model>")
    # a borrowed stance (core/stance.py) lives in a block appended to the bytes; the writer must still move it into the file
    for a in ("extra", "stance"):
        if getattr(donor, a, None) is not None:
            setattr(m, a, getattr(donor, a))
    return m

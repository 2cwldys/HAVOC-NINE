"""Builds one variant (v_, p_ or w_) of the new weapon on its donor and returns the model file's bytes.

The donor's bones, hitboxes, animations, events and (v_) arms are kept byte for byte. The donor's weapon triangles go; the new weapon,
placed in the donor's world at its first pose, is turned into the weapon bone's own space and written as one mesh with one 8 bit
picture. v_ accessories that sit on the muzzle (flash, silencer) follow the new muzzle; the donor's scope body is emptied.
ASCII only.
"""
from __future__ import annotations

import copy
import re
from dataclasses import dataclass, field

import numpy as np

from . import mdl_parts as MP
from . import texture as TX
from . import topo
from .donor import Donor
from .mdl_read import Mdl
from .weapon import BUDGET, TEXSIZE, Fit, Placement, Weapon, smooth_normals

MAX_VERTS = MP.MAX_VERTS
MAX_NORMS = 2048
MUZZLE_BODY = re.compile(r"flash|sil", re.I)


@dataclass
class Options:
    kind: str = "v"
    name: str = "weapon"
    target: int = 0                  # triangles, 0 = the variant's default
    texsize: int = 0                 # 0 = the variant's default
    dither: bool = False
    brightness: float = 1.0          # picture brightness before it is cut to 256 colours
    assign: dict = field(default_factory=dict)      # island index -> bone index (default: the weapon bone)
    events: dict = field(default_factory=dict)      # (sequence, event) -> option text
    keep_muzzle_parts: bool = True


@dataclass
class Result:
    data: bytes
    parts: MP.Parts
    mesh: dict
    texture_rgb: np.ndarray
    stats: dict
    notes: list


def bone_frames(donor: Donor, seq: int = 0, frame: float = 0.0):
    w = donor.rest() if (seq == 0 and frame == 0.0) else donor.world(seq, frame)
    return w[:, :, :3], w[:, :, 3]


def island_bones(weapon: Weapon, target: int, donor: Donor, assign: dict):
    """Bone index per face of the reduced mesh."""
    p, u, f = weapon.reduce(target)
    isl = weapon.islands(target)
    bone = np.full(len(f), donor.weapon_bone, dtype=np.int32)
    for k, faces in enumerate(isl):
        b = assign.get(k)
        if b is not None:
            bone[faces] = int(b)
    return bone


def make_mesh(donor: Donor, weapon: Weapon, fit: Fit, pl: Placement, opts: Options, vert_room: int, norm_room: int):
    """The weapon as model data: (verts local, vbone, tris (t,3,4) in the engine's winding, norms local, nbone, tex size)."""
    target = opts.target or BUDGET[opts.kind]
    notes = []
    for attempt in range(8):
        p, u, f = weapon.reduce(target)
        wid, wpos = topo.weld(p, 1e-4)
        used = np.unique(wid[f])
        if len(used) <= vert_room:
            break
        target = int(target * 0.85)
        notes.append("too many vertices for the model: cut to %d triangles" % target)
    else:
        raise ValueError("the weapon cannot be brought under the vertex limit")
    bone_face = island_bones(weapon, target, donor, opts.assign)
    world = weapon.to_world(p, fit, pl)
    # bone per welded vertex: the bone of the first face that uses it (islands share no vertices, so it is unambiguous)
    remap = {int(w): i for i, w in enumerate(sorted(set(wid[f].reshape(-1).tolist())))}
    n_v = len(remap)
    vpos = np.zeros((n_v, 3))
    vbone = np.full(n_v, donor.weapon_bone, dtype=np.int32)
    for fi in range(len(f)):
        for k in range(3):
            w = int(wid[f[fi, k]])
            j = remap[w]
            vpos[j] = world[f[fi, k]]
            vbone[j] = bone_face[fi]
    R, T = bone_frames(donor)
    vloc = np.einsum("nba,nb->na", R[vbone], vpos - T[vbone])        # R^T (x - t)
    vid = np.array([[remap[int(wid[f[i, k]])] for k in range(3)] for i in range(len(f))], dtype=np.int64)
    # normals from the world mesh, then into each corner's bone space
    cn = smooth_normals(world, f)
    corner_bone = vbone[vid]
    nloc = np.einsum("fkba,fkb->fka", R[corner_bone], cn)
    for dec in (2, 1):
        key = np.round(nloc.reshape(-1, 3), dec)
        kb = np.concatenate([key, corner_bone.reshape(-1, 1)], axis=1)
        uniq, inv = np.unique(kb, axis=0, return_inverse=True)
        if len(uniq) <= norm_room:
            break
    if len(uniq) > norm_room:
        raise ValueError("the weapon needs %d normals; %d are left in the model" % (len(uniq), norm_room))
    norms = uniq[:, :3].astype(np.float32)
    nrm = np.linalg.norm(norms, axis=1, keepdims=True)
    norms = (norms / np.maximum(nrm, 1e-6)).astype(np.float32)
    nbone = uniq[:, 3].astype(np.int32)
    nidx = inv.reshape(-1, 3)
    return {"target": target, "verts": vloc.astype(np.float32), "vbone": vbone, "vid": vid, "norms": norms, "nbone": nbone, "nidx": nidx,
            "faces": f, "uv": u, "notes": notes, "world": world, "wpos": vpos}


def build_texture(weapon: Weapon, opts: Options):
    size = opts.texsize or TEXSIZE[opts.kind]
    img = weapon.src.texture
    if abs(opts.brightness - 1.0) > 1e-3:
        from PIL import ImageEnhance
        img = ImageEnhance.Brightness(img).enhance(opts.brightness)
    pix, pal, rgb = TX.prepare(img, size, opts.dither)
    return pix, pal, rgb


def build_variant(donor: Donor, weapon: Weapon, fit: Fit, pl: Placement, opts: Options) -> Result:
    parts = copy.deepcopy(donor.parts)
    kind = donor.kind
    opts.kind = kind
    notes = []
    R, T = bone_frames(donor)
    wb = donor.weapon_bone
    delta = weapon.muzzle_world(fit, pl) - np.asarray(donor.weapon_frame()[5])
    # 1. drop the donor weapon, handle the muzzle accessories and the scope
    for bi, body in enumerate(parts.bodies):
        for mo in body.models:
            if bi == 0:
                mo.meshes = [me for me in mo.meshes if kind == "v" and not donor.is_weapon_mesh(me)]
            elif kind == "v" and len(mo.verts):
                if MUZZLE_BODY.search(body.name + " " + mo.name) and opts.keep_muzzle_parts:
                    sh = np.einsum("nba,a->nb", R[mo.vbone], delta)
                    mo.verts = (mo.verts + sh).astype(np.float32)
                else:
                    mo.verts = np.zeros((0, 3), np.float32)
                    mo.vbone = np.zeros(0, np.int32)
                    mo.meshes = []
    MP.compact(parts)
    # 2. room left in the main models
    main = parts.bodies[0].models
    vert_room = MAX_VERTS - max(len(m.verts) for m in main)
    norm_room = MAX_NORMS - max(sum(len(me.norms) for me in m.meshes) for m in main)
    if vert_room < 64 or norm_room < 64:
        raise ValueError("the donor's own parts leave no room for a weapon (%d vertices, %d normals)" % (vert_room, norm_room))
    mesh = make_mesh(donor, weapon, fit, pl, opts, vert_room, norm_room)
    notes += mesh["notes"]
    pix, pal, rgb = build_texture(weapon, opts)
    th, tw = pix.shape
    # 3. the picture and the skin
    tname = (opts.name[:24] + ".bmp").lower()
    tex_index = len(parts.textures)
    parts.textures.append(MP.Tex(tname, 0, pix, pal))
    sk = parts.skin if parts.skin is not None and parts.skin.size else np.zeros((1, 0), np.int16)
    new_ref = sk.shape[1]
    parts.skin = np.concatenate([sk, np.full((sk.shape[0], 1), tex_index, dtype=np.int16)], axis=1)
    # 4. the triangles: engine winding, pixel UVs inside the picture
    vid, nidx, f, u = mesh["vid"], mesh["nidx"], mesh["faces"], mesh["uv"]
    uvc = u[f]
    shift = np.floor(uvc.mean(axis=1))
    uvc = uvc - shift[:, None, :]
    tris = np.zeros((len(f), 3, 4), dtype=np.int32)
    tris[:, :, 0] = vid
    tris[:, :, 1] = nidx
    tris[:, :, 2] = np.clip(np.round(uvc[:, :, 0] * (tw - 1)), 0, tw - 1)
    tris[:, :, 3] = np.clip(np.round(uvc[:, :, 1] * (th - 1)), 0, th - 1)
    tris = MP.engine_order(tris)
    for mo in main:
        base_v = len(mo.verts)
        t2 = tris.copy()
        t2[:, :, 0] += base_v
        mo.verts = np.concatenate([mo.verts, mesh["verts"]]).astype(np.float32)
        mo.vbone = np.concatenate([mo.vbone, mesh["vbone"]]).astype(np.int32)
        mo.meshes.append(MP.Mesh(new_ref, t2, mesh["norms"], mesh["nbone"]))
    MP.compact(parts)
    # 5. head: attachments follow the muzzle, events can carry new sound names
    head = bytearray(donor.mdl.data[:donor.mdl.h["bodypartindex"]])
    if kind == "v":
        org = {}
        for i, a in enumerate(donor.attachments()):
            b = a["bone"]
            old_w = R[b] @ np.asarray(a["org"], dtype=np.float64) + T[b]
            org[i] = R[b].T @ (old_w + delta - T[b])
        MP.patch_attachments(head, donor.mdl, org)
    if opts.events:
        MP.patch_event_options(head, donor.mdl, opts.events)
    data = MP.write_parts(donor.mdl, parts, head=bytes(head), name=opts.name)
    stats = {"tris": int(len(tris)), "verts": int(len(mesh["verts"])), "norms": int(len(mesh["norms"])), "texture": (tw, th), "target": mesh["target"],
             "bytes": len(data), "delta": delta}
    return Result(data, parts, mesh, rgb, stats, notes)

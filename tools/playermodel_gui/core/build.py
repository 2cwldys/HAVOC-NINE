"""The whole job, from a Meshy file to a playermodel: every step of the workflow in order, each one reporting what it did.

    result = make(path, Options(...), log)

Stages are separate functions so the window can run them one at a time and show each result in the viewer:
    load -> decimate -> align -> skin -> assemble -> write
ASCII only.
"""
from __future__ import annotations

import os
from dataclasses import dataclass, field

import numpy as np
from PIL import Image

from core import align as A
from core import decimate as D
from core import meshy_io
from core import skin as S
from core import skeleton as SK
from core import bake as BK
from core import unwrap as UW
from core import retarget as RT
from core import texture as T
from core import mdl_write as W
from core import edits as E
from core.mdl_read import Mdl


@dataclass
class Options:
    name: str = "player"
    target_tris: int = 3600
    texture_size: int = 512
    dither: bool = False
    turn: int | None = None            # quarter turns about Z, None = detect
    scale_mul: float = 1.0
    warp: bool = True
    params: dict = field(default_factory=dict)      # overrides of SkinParams fields
    strips: bool = True
    bake: bool = True                  # the picture baked from the original mesh onto the cut-down one (core/bake.py)
    head_detail: float = 2.2           # texels per unit on the head against the body, side for side (core/unwrap.py)
    head_shape: float = 6.0            # how much more a change of shape costs on the head when cutting down (0 = the same as the body)
    crease: float = 0.0                # sharp edges held like borders when cutting down, this strong (0 = off; 10 = as hard as a border)
    crease_deg: float = 55.0           # an edge the surface turns across by more than this is a sharp edge
    keep_shape: bool = True            # the donor's skeleton fitted to the model (core/retarget.py), not the model stretched to the donor
    auto_repair: bool = True           # after making: the look check, and the fixes that make it better (core/repair.py)
    upscale: bool = False              # the self-repair may make the original picture bigger first when it is too small (core/upscale.py)
    repair_model: bool = False         # the self-repair may fill texels still wrong from the picture around them (core/inpaint.py)
    repair_shape: bool = False         # the self-repair may cut the mesh down again when the head's outline is off (slow)


@dataclass
class Stage:
    """Everything the stages hand on, kept so the viewer can show any of them."""
    src: object = None                  # meshy_io.SourceMesh
    donor: Mdl = None                   # the donor the model is written on (fitted to the model when keep_shape)
    donor_base: Mdl = None              # the donor as loaded
    roles: object = None
    fit: dict = None                    # the skeleton fit's factors (legs, torso, head) when keep_shape
    src_neck: float = None              # the neck height of the original mesh, in its own units (for the head's detail when cutting down)
    donor_z: tuple = (0.0, 73.0)
    dec: tuple = None                   # (pos, uv, faces) after decimation
    aligned: np.ndarray = None
    info: object = None
    params: S.SkinParams = None
    skinned: S.Skinned = None
    baked: np.ndarray = None            # the picture as baked, full colour, before the palette (what the paint editor and the repair work on)
    baked_auto: np.ndarray = None       # the same as the tool last baked it, before any painting by hand (the paint editor's eraser)
    tex_pixels: np.ndarray = None
    tex_palette: np.ndarray = None
    tex_rgb: np.ndarray = None
    tuned: dict = field(default_factory=dict)   # what the self-repair settled on (face_weight, head_detail, picture), so a later bake keeps it
    edits: set = field(default_factory=set)     # what was changed by hand in the editors: "mesh", "texture", "bones", "animation"
    mesh_delta: np.ndarray = None       # the hand edits themselves, put back after every redone step (core/edits.py)
    face_keep: np.ndarray = None
    bone_moves: dict = field(default_factory=dict)
    skin_override: list = field(default_factory=list)
    anim_edits: list = field(default_factory=list)
    out_donor: Mdl = None               # the donor the file was written from: fitted, with the joints and animations as edited
    qa: dict = None                     # the latest look check (core/qa.py)
    pictures: dict = None               # texture from pictures (core/pictures.py): the bmp generator's options, work folder, fit state
    mesh: W.NewMesh = None
    mdl_bytes: bytes = None
    notes: list = field(default_factory=list)


def load_donor(path_or_bytes) -> Mdl:
    if isinstance(path_or_bytes, (bytes, bytearray)):
        return Mdl(bytes(path_or_bytes), "<donor>")
    return Mdl.load(path_or_bytes)


def stage_load(st: Stage, src_path: str, donor: Mdl, texture_path=None, log=print):
    st.src = meshy_io.load(src_path, texture_path)
    st.donor = st.donor_base = donor
    st.roles = SK.classify(donor)
    zmin, zmax, *_ = SK.donor_height(donor)
    st.donor_z = (zmin, zmax)
    log("read %s: %d vertices, %d triangles%s" % (os.path.basename(src_path), len(st.src.pos), st.src.tri_count,
                                                 "" if st.src.texture is not None else ", NO picture"))
    for n in st.src.notes:
        log("note: " + n)
    if st.src.texture is None:
        raise ValueError("no base colour picture found for %s; give one with 'Texture...'" % os.path.basename(src_path))
    return st


def stage_decimate(st: Stage, opt: Options, log=print):
    s = st.src
    detail = None
    if opt.head_shape and opt.head_shape > 1.0:
        if st.src_neck is None:
            qp, _, qf = D.quick_reduce(s.pos, s.uv, s.faces, 30000)
            st.src_neck = A.landmarks(qp, qf).neck
        if st.src_neck is not None:
            H = float(s.pos[:, 2].max() - s.pos[:, 2].min())
            detail = (st.src_neck - 0.03 * H, 2.5, float(opt.head_shape))
    crease = (float(opt.crease_deg), float(opt.crease)) if opt.crease and opt.crease > 0 else (float(opt.crease_deg), 0.0)
    p, u, f = D.decimate(s.pos, s.uv, s.faces, opt.target_tris, progress=lambda m: None, detail=detail, crease=crease)
    if opt.crease and opt.crease > 0:
        log("sharp edges (over %g degrees) held %g strong while cutting down" % (opt.crease_deg, opt.crease))
    st.dec = (p, u, f)
    # per-face settings belong to the faces they were made for
    st.tuned.pop("face_weight", None)
    st.tuned.pop("nearest_faces", None)
    log("decimated %d -> %d triangles" % (s.tri_count, len(f)))
    return st


def stage_align(st: Stage, opt: Options, log=print):
    p, u, f = st.dec
    base = st.donor_base if st.donor_base is not None else st.donor
    # always from the donor as loaded, so a second run (a lower triangle budget, a refit) does not fit a fitted skeleton
    st.donor = base
    st.roles = SK.classify(base)
    zmin, zmax, *_ = SK.donor_height(base)
    st.donor_z = (zmin, zmax)
    st.aligned, st.info = A.align(p, f, st.roles, zmax, zmin, opt.turn, opt.warp and not opt.keep_shape, opt.scale_mul)
    st.fit = None
    if opt.keep_shape:
        k = RT.factors(st.info.landmarks_src, st.info.landmarks_dst)
        st.fit = k
        st.donor = RT.fit(base, st.roles, k)
        st.roles = SK.classify(st.donor)
        st.info.landmarks_dst = A.donor_landmarks(st.roles, zmax, zmin)
        log("kept the model's shape: the donor's skeleton fitted to it (legs x%.2f, torso x%.2f, head x%.2f)" % (k["legs"], k["torso"], k["head"]))
    if st.bone_moves:
        st.donor = E.move_bones(st.donor, st.bone_moves)
        st.roles = SK.classify(st.donor)
        log("%d joints placed by hand" % len(st.bone_moves))
    if st.mesh_delta is not None and len(st.mesh_delta) == len(st.aligned):
        st.aligned = st.aligned + st.mesh_delta
    lm = st.info.landmarks_src
    log("scaled by %.3f%s; crotch %s, armpit %s, neck %s" % (
        st.info.scale, ", turned around" if st.info.turned else "",
        "%.1f" % lm.crotch if lm.crotch is not None else "not found", "%.1f" % lm.apex if lm.apex is not None else "not found",
        "%.1f" % lm.neck if lm.neck is not None else "not found"))
    for n in st.info.notes:
        log("note: " + n)
    st.params = S.auto_params(st.info, st.roles)
    for k, v in opt.params.items():
        if hasattr(st.params, k):
            setattr(st.params, k, v)
    return st


def stage_texture(st: Stage, opt: Options, log=print, face_weight=None, picture=None, nearest_faces=None):
    """The picture for the cut-down mesh: a new layout and the original picture baked into it, then the palette. face_weight (per
    face) gives faces more texels, picture replaces the original picture for the bake (a bigger copy), nearest_faces bakes those faces
    from the nearest point only; each defaults to what the self-repair settled on (Stage.tuned)."""
    if face_weight is None:
        face_weight = st.tuned.get("face_weight")
    if picture is None:
        picture = st.tuned.get("picture")
    if nearest_faces is None:
        nearest_faces = st.tuned.get("nearest_faces")
    img = picture if picture is not None else st.src.texture
    # only when the mesh was cut down: a mesh within the budget keeps its own mapping exactly (and a mirrored unwrap stays mirrored)
    if opt.bake and st.dec is not None and img is not None and st.dec[1] is not None and len(st.dec[2]) < st.src.tri_count:
        size = max(16, min(512, int(opt.texture_size)) // 8 * 8)
        s = st.src
        p, u, f = st.dec
        # a fresh layout (the head its own charts, with more texels), then the picture baked into it
        region = None
        if st.aligned is not None and st.info is not None and st.info.landmarks_src.neck is not None:
            fz = st.aligned[f][:, :, 2].mean(axis=1)
            region = (fz >= st.info.landmarks_src.neck - 0.5).astype(np.int64)
        fw = face_weight if face_weight is not None and len(face_weight) == len(f) else None
        nf = nearest_faces if nearest_faces is not None and len(nearest_faces) == len(f) else None
        head_detail = float(st.tuned.get("head_detail", opt.head_detail))
        p, u, f, src_i = UW.unwrap(p, f, region, {1: head_detail}, size, log, face_weight=fw)
        st.dec = (p, u, f)
        if st.aligned is not None:
            st.aligned = st.aligned[src_i]
        img = Image.fromarray(BK.bake(s.pos, s.uv, s.faces, img, p, u, f, size, log, nearest_faces=nf))
    st.baked = np.asarray(img.convert("RGB").resize((max(16, min(512, int(opt.texture_size)) // 8 * 8),) * 2, Image.LANCZOS))
    st.baked_auto = st.baked
    st.tex_pixels, st.tex_palette, st.tex_rgb = T.prepare(img, opt.texture_size, opt.dither, log)
    log("picture: %dx%d, 256 colours" % (st.tex_pixels.shape[1], st.tex_pixels.shape[0]))
    return st


def stage_skin(st: Stage, opt: Options, log=print):
    p, u, f = st.dec
    if st.tex_rgb is None:
        stage_texture(st, opt, log)
    if st.face_keep is not None and len(st.face_keep) == len(f):
        f = f[st.face_keep]
    st.skinned = S.skin(st.aligned, u, f, st.tex_rgb, st.donor, st.roles, st.params, st.info, log)
    n = E.apply_skin_override(st.skinned, st.skin_override)
    if n:
        log("%d vertices follow the bone painted by hand" % n)
    return st


def assemble(sk: S.Skinned, donor: Mdl, tex_w: int, tex_h: int, name: str) -> W.NewMesh:
    """Skinned vertices into the file's arrays: vertices by (bone, position), normals by (bone, normal), uv in pixels, bone space."""
    faces = sk.faces
    used = np.unique(faces)
    remap = np.full(len(sk.pos), -1, dtype=np.int64)
    remap[used] = np.arange(len(used))
    pos, nrm, bone, uv = sk.pos[used], sk.nrm[used], sk.bone[used].astype(np.int64), sk.uv[used]
    f = remap[faces]
    # positions and normals into bone space, one record per point
    lp, ln = W.bone_space_geometry(donor, pos, nrm, bone)
    vkey = np.concatenate([bone[:, None], np.round(pos / 1e-3).astype(np.int64)], axis=1)
    _, vfirst, vinv = np.unique(vkey, axis=0, return_index=True, return_inverse=True)
    vinv = vinv.reshape(-1)
    nkey = np.concatenate([bone[:, None], np.round(ln * 1000).astype(np.int64)], axis=1)
    _, nfirst, ninv = np.unique(nkey, axis=0, return_index=True, return_inverse=True)
    ninv = ninv.reshape(-1)
    verts, vbone = lp[vfirst], bone[vfirst]
    norms, nbone = ln[nfirst], bone[nfirst]
    nl = np.linalg.norm(norms, axis=1, keepdims=True)
    norms = norms / np.maximum(nl, 1e-9)
    s = np.clip(np.round(uv[:, 0] * tex_w), 0, tex_w - 1).astype(np.int64)
    t = np.clip(np.round(uv[:, 1] * tex_h), 0, tex_h - 1).astype(np.int64)
    tris = np.zeros((len(f), 3, 4), dtype=np.int64)
    tris[:, :, 0] = vinv[f]
    tris[:, :, 1] = ninv[f]
    tris[:, :, 2] = s[f]
    tris[:, :, 3] = t[f]
    keep = (tris[:, 0, 0] != tris[:, 1, 0]) & (tris[:, 1, 0] != tris[:, 2, 0]) & (tris[:, 0, 0] != tris[:, 2, 0])
    tris = tris[keep]
    return W.NewMesh(verts.astype(np.float32), vbone, norms.astype(np.float32), nbone, tris, name)


def stage_write(st: Stage, opt: Options, log=print):
    sk = st.skinned
    th, tw = st.tex_pixels.shape
    mesh = assemble(sk, st.donor, tw, th, opt.name)
    st.mesh = mesh
    log("model: %d triangles, %d vertices, %d normals" % (len(mesh.tris), len(mesh.verts), len(mesh.norms)))
    tex = W.NewTexture(opt.name + ".bmp", st.tex_pixels, st.tex_palette)
    donor = E.apply_anim_edits(st.donor, st.anim_edits)
    if st.anim_edits:
        log("%d animation edits written into %d sequences" % (len(st.anim_edits), len({int(e["seq"]) for e in st.anim_edits})))
    st.out_donor = donor
    st.mdl_bytes = W.write_mdl(donor, mesh, tex, strips=opt.strips)
    log("wrote %d bytes" % len(st.mdl_bytes))
    return st


def make(src_path: str, donor: Mdl, opt: Options | None = None, texture_path=None, log=print, stage: Stage | None = None) -> Stage:
    """All stages. If the result has too many vertices for the engine, the triangle budget is lowered and the job repeated."""
    opt = opt or Options()
    st = stage or Stage()
    stage_load(st, src_path, donor, texture_path, log)
    target = opt.target_tris
    for attempt in range(6):
        o = Options(**{**opt.__dict__, "target_tris": target})
        stage_decimate(st, o, log)
        stage_align(st, o, log)
        stage_texture(st, o, log)
        stage_skin(st, o, log)
        mesh = assemble(st.skinned, st.donor, st.tex_pixels.shape[1], st.tex_pixels.shape[0], opt.name)
        if len(mesh.verts) <= W.MAX_VERTS:
            break
        target = int(target * (W.MAX_VERTS / len(mesh.verts)) * 0.95)
        log("%d vertices is over the engine's %d: trying %d triangles" % (len(mesh.verts), W.MAX_VERTS, target))
    else:
        raise ValueError("could not get under %d vertices" % W.MAX_VERTS)
    stage_write(st, opt, log)
    if opt.auto_repair:
        from core import repair as RP
        RP.run(st, opt, log)
    return st

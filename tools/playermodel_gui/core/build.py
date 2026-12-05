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

from core import align as A
from core import decimate as D
from core import meshy_io
from core import skin as S
from core import skeleton as SK
from core import texture as T
from core import mdl_write as W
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


@dataclass
class Stage:
    """Everything the stages hand on, kept so the viewer can show any of them."""
    src: object = None                  # meshy_io.SourceMesh
    donor: Mdl = None
    roles: object = None
    donor_z: tuple = (0.0, 73.0)
    dec: tuple = None                   # (pos, uv, faces) after decimation
    aligned: np.ndarray = None
    info: object = None
    params: S.SkinParams = None
    skinned: S.Skinned = None
    tex_pixels: np.ndarray = None
    tex_palette: np.ndarray = None
    tex_rgb: np.ndarray = None
    mesh: W.NewMesh = None
    mdl_bytes: bytes = None
    notes: list = field(default_factory=list)


def load_donor(path_or_bytes) -> Mdl:
    if isinstance(path_or_bytes, (bytes, bytearray)):
        return Mdl(bytes(path_or_bytes), "<donor>")
    return Mdl.load(path_or_bytes)


def stage_load(st: Stage, src_path: str, donor: Mdl, texture_path=None, log=print):
    st.src = meshy_io.load(src_path, texture_path)
    st.donor = donor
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
    p, u, f = D.decimate(s.pos, s.uv, s.faces, opt.target_tris, progress=lambda m: None)
    st.dec = (p, u, f)
    log("decimated %d -> %d triangles" % (s.tri_count, len(f)))
    return st


def stage_align(st: Stage, opt: Options, log=print):
    p, u, f = st.dec
    zmin, zmax = st.donor_z
    st.aligned, st.info = A.align(p, f, st.roles, zmax, zmin, opt.turn, opt.warp, opt.scale_mul)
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


def stage_texture(st: Stage, opt: Options, log=print):
    st.tex_pixels, st.tex_palette, st.tex_rgb = T.prepare(st.src.texture, opt.texture_size, opt.dither)
    log("picture: %dx%d, 256 colours" % (st.tex_pixels.shape[1], st.tex_pixels.shape[0]))
    return st


def stage_skin(st: Stage, opt: Options, log=print):
    p, u, f = st.dec
    if st.tex_rgb is None:
        stage_texture(st, opt, log)
    st.skinned = S.skin(st.aligned, u, f, st.tex_rgb, st.donor, st.roles, st.params, st.info, log)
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
    st.mdl_bytes = W.write_mdl(st.donor, mesh, tex, strips=opt.strips)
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
    return st

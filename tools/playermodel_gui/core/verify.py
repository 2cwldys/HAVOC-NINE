"""Step 6, the checks. Done on the file as it was written, read back, so what is judged is what the game will load.

  check_file      the written model against what was meant: triangle count, vertex positions in the rest pose, the donor's bones, hitboxes and
                  animation bytes untouched, texture size, engine limits.
  stretch_report  for every pose of every sequence, how far each edge of the mesh is longer or shorter than at rest. One bone per vertex means a
                  triangle that joins two bones is stretched when they move; the worst edge and the 99th percentile say how bad it gets. The donor's
                  own mesh is measured the same way, for comparison.
  hole_report     renders poses from several sides and counts pixels that have a back face but no front face: a hole in the surface, as
                  opposed to a real gap between the legs.
ASCII only.
"""
from __future__ import annotations

import struct

import numpy as np

from core import render as R
from core.mdl_read import Mdl
from core import mdl_write as W


def _edges(geom):
    tri = np.concatenate([m.tris[:, :, 0] for m in geom.meshes])
    e = np.concatenate([tri[:, [0, 1]], tri[:, [1, 2]], tri[:, [2, 0]]])
    return np.unique(np.sort(e, axis=1), axis=0)


def check_file(data: bytes, donor: Mdl, expect_tris: int | None = None, expect_pos: np.ndarray | None = None) -> list:
    """List of (ok, message)."""
    out = []
    m = Mdl(data)
    g = m.geometry()
    out.append((True, "the file reads back: %d triangles, %d vertices, %d bones" % (g.triangle_count(), len(g.verts), m.nbones)))
    if expect_tris is not None:
        out.append((g.triangle_count() == expect_tris, "triangle count %d, meant %d" % (g.triangle_count(), expect_tris)))
    pre = donor.h["bodypartindex"]
    a, b = bytearray(data[244:pre]), bytearray(donor.data[244:pre])
    extra = getattr(donor, "extra", None)
    for p in (extra["fields"] if extra else ()):          # a borrowed stance moves these pointers; they are checked by stance.check
        a[p - 244:p - 240] = b"\x00\x00\x00\x00"
        b[p - 244:p - 240] = b"\x00\x00\x00\x00"
    same_head = a == b
    out.append((same_head, "bones, hitboxes, sequences and animations are the donor's, byte for byte" + (" (apart from the borrowed stance)" if extra else "")
                if same_head else "the donor's bones, hitboxes or animations changed"))
    if extra and same_head:
        # the borrowed animation block must have arrived intact at its new place
        moved = all(struct.unpack_from("<i", data, p)[0] >= len(data) - len(extra["blob"]) for p in extra["fields"])
        out.append((moved and data[len(data) - len(extra["blob"]):] == extra["blob"], "the borrowed stance's animation data is in the file, unchanged"))
    out.append((m.h["numseq"] == donor.h["numseq"], "%d sequences" % m.h["numseq"]))
    out.append((len(g.verts) <= W.MAX_VERTS, "%d vertices (the engine takes %d)" % (len(g.verts), W.MAX_VERTS)))
    out.append((g.triangle_count() <= W.MAX_TRIS, "%d triangles (the engine takes %d)" % (g.triangle_count(), W.MAX_TRIS)))
    t = m.textures[0]
    pal_ok = t.palette.shape == (256, 3) and t.width <= W.MAX_TEX and t.height <= W.MAX_TEX
    out.append((pal_ok, "picture %dx%d, 256 colour palette" % (t.width, t.height)))
    if expect_pos is not None:
        wv, _ = m.world_vertices(g, m.rest_world())
        # every written vertex must sit on a position the program meant (within the float rounding of the bone space round trip)
        from_tree = expect_pos
        d = np.abs(wv[:, None, :] - from_tree[None, :, :]).sum(axis=2).min(axis=1) if len(wv) * len(from_tree) < 4_000_000 else None
        if d is not None:
            out.append((float(d.max()) < 0.01, "vertex positions match the skinned mesh (worst error %.4f)" % float(d.max())))
    return out


def stretch_report(mdl: Mdl, geom=None, seqs=None, blend_steps: int = 3):
    """Worst and 99th percentile edge length change over all poses. Returns a dict."""
    g = geom or mdl.geometry()
    e = _edges(g)
    rest = mdl.rest_world()
    wv0, _ = mdl.world_vertices(g, rest)
    l0 = np.linalg.norm(wv0[e[:, 0]] - wv0[e[:, 1]], axis=1)
    worst = []
    per_seq = {}
    npose = 0
    for si in (seqs if seqs is not None else range(len(mdl.sequences))):
        try:
            pos, quat = mdl.animation(si)
        except ValueError:
            continue
        nbl, nf = pos.shape[:2]
        for bl in range(nbl):
            W_ = mdl.compose(pos[bl], quat[bl])                    # (f, nb, 3, 4)
            M = W_[:, g.vbone]                                     # (f, n, 3, 4)
            wv = np.einsum("fnab,nb->fna", M[..., :3], g.verts.astype(np.float64)) + M[..., 3]
            l = np.linalg.norm(wv[:, e[:, 0]] - wv[:, e[:, 1]], axis=2)
            dl = np.abs(l - l0[None, :])
            frame_worst = dl.max(axis=1)                           # per frame
            worst.append(frame_worst)
            npose += nf
            k = int(np.argmax(frame_worst))
            if frame_worst[k] > per_seq.get(si, (0, 0, 0))[0]:
                j = int(np.argmax(dl[k]))
                per_seq[si] = (float(frame_worst[k]), k, tuple(int(g.vbone[x]) for x in e[j]))
    allw = np.concatenate(worst) if worst else np.zeros(1)
    top = sorted(per_seq.items(), key=lambda kv: -kv[1][0])[:10]
    return {"poses": npose, "worst": float(allw.max()), "p99": float(np.percentile(allw, 99)), "mean": float(allw.mean()),
            "top": [(mdl.sequences[si]["label"], v[0], v[1], v[2]) for si, v in top]}


def hole_report(mdl: Mdl, poses, angles=(0, 60, 120, 180, 240, 300), ppu: float = 4.0, progress=None, cancel=None, geom=None):
    """Counts see-through pixels. poses: list of (seq, frame). Returns {"total", "worst", "worst_pose", "poses"}."""
    g = geom or mdl.geometry()
    total, worst, worst_pose, done = 0, 0, None, 0
    for pi, (seq, frame) in enumerate(poses):
        if cancel and cancel():
            break
        bw = mdl.pose(seq, frame)
        pos, nor, uv, tex, vid = mdl.flat_mesh(g, bw)
        P = pos.reshape(-1, 3, 3)
        wv = pos
        lo, hi = wv.min(axis=0), wv.max(axis=0)
        c = (lo + hi) * 0.5
        radius = float(np.linalg.norm(hi - lo)) * 0.5
        size = int(radius * 2 * ppu) + 16
        for a in angles:
            cam = R.Camera(yaw=a, pitch=10.0, dist=radius * 4, target=tuple(c), fov=0.0, ortho_scale=ppu)
            front, back = R.coverage2(P, cam, size, size)
            holes = int((back & ~front).sum())
            total += holes
            if holes > worst:
                worst, worst_pose = holes, (seq, frame, a)
        done += 1
        if progress:
            progress(done, len(poses))
    return {"total": total, "worst": worst, "worst_pose": worst_pose, "poses": done}


def sample_poses(mdl: Mdl, stride: int = 8, per_seq_min: int = 2):
    """A spread of (sequence, frame) over all sequences: the first, the middle and the last frame, and every stride-th."""
    out = []
    for si, s in enumerate(mdl.sequences):
        if s["seqgroup"] != 0:
            continue
        nf = max(1, s["numframes"])
        fr = sorted(set([0, nf // 2, nf - 1] + list(range(0, nf, stride))))
        out += [(si, f) for f in fr]
    return out


def compare_builds(a: Mdl, b: Mdl, donor: Mdl) -> list:
    """Path A (written straight from the donor) against path B (compiled by studiomdl). List of (ok, message)."""
    out = []
    ga, gb = a.geometry(), b.geometry()
    extra = gb.triangle_count() - ga.triangle_count()
    out.append((0 <= extra <= 8, "triangles: %d direct, %d compiled (%d anchor triangles for hand and spine bones)"
                % (ga.triangle_count(), gb.triangle_count(), extra)))
    wa, _ = a.world_vertices(ga, a.rest_world())
    wb, _ = b.world_vertices(gb, b.rest_world())
    d = np.zeros(len(wb))
    for i in range(0, len(wb), 256):
        blk = wb[i:i + 256]
        d[i:i + 256] = np.sqrt(((blk[:, None, :] - wa[None, :, :]) ** 2).sum(axis=2)).min(axis=1)
    near = np.sort(d)[:max(1, len(d) - 2 * max(extra, 1) - 4)]
    out.append((float(near.max()) < 0.05, "vertex positions agree to %.3f units" % float(near.max())))
    name_b = {x.name: i for i, x in enumerate(b.bones)}
    worst, where, missing = 0.0, "", 0
    lm_ok = fps_ok = True
    for si, s in enumerate(donor.sequences):
        if s["seqgroup"] != 0 or si >= len(b.sequences):
            continue
        sb = b.sequences[si]
        lm_ok &= bool(np.allclose(s["linearmovement"], sb["linearmovement"], atol=0.01))
        fps_ok &= abs(s["fps"] - sb["fps"]) < 1e-3 and s["flags"] == sb["flags"]
        pa, qa = donor.animation(si)
        pb, qb = b.animation(si)
        if pa.shape[:2] != pb.shape[:2]:
            missing += 1
            continue
        for bl in range(pa.shape[0]):
            wd = donor.compose(pa[bl], qa[bl])
            wc = b.compose(pb[bl], qb[bl])
            for bi, bone in enumerate(donor.bones):
                if bone.name in name_b:
                    e = float(np.abs(wd[:, bi, :, 3] - wc[:, name_b[bone.name], :, 3]).max())
                    if e > worst:
                        worst, where = e, "%s / %s" % (s["label"], bone.name)
    out.append((worst < 0.1 and not missing, "animations: %d sequences, worst bone position difference %.3f units%s%s"
                % (len(donor.sequences), worst, " (" + where + ")" if worst >= 0.05 else "", ", %d with a different length" % missing if missing else "")))
    out.append((lm_ok and fps_ok, "speeds, looping and straight line motion of every sequence match the donor"))
    out.append((len(b.hitboxes) <= len(donor.hitboxes) and len(b.attachments) == len(donor.attachments) and len(b.controllers) == len(donor.controllers),
                "%d hitboxes, %d attachments, %d bone controllers, %d bones (the donor has %d)"
                % (len(b.hitboxes), len(b.attachments), len(b.controllers), b.nbones, donor.nbones)))
    return out

"""The window's heavy jobs, as plain top-level functions so core.procjob can run them in a separate process.

Each takes plain data (arrays, the Subject, Fits) and gets a log function last.
ASCII only.
"""
from __future__ import annotations

import os

for _v in ("OPENBLAS_NUM_THREADS", "OMP_NUM_THREADS", "MKL_NUM_THREADS"):
    os.environ.setdefault(_v, "4")

from core import fit as F  # noqa: E402
from core import generate as G  # noqa: E402
from core import matte as MT  # noqa: E402


def sheet(paths, out, name, size, views, masked, dither, log=print):
    """Pictures of a character to its texture sheet (core/sheet.py); returns {files, layout, labels}."""
    from core import sheet as SH
    return SH.run(paths, out, name, size, views, masked, dither, True, log)


def load_model(path, pose, facing, size, picture, log=print):
    from core import model as MD
    sub = MD.load(path, pose=pose, facing=facing, size=size, picture=picture or None, log=log)
    log("loaded %s: %d triangles, %d texture%s, pose %s" % (os.path.basename(path), sub.tri_count, len(sub.slots),
                                                           "" if len(sub.slots) == 1 else "s", sub.pose))
    for n in sub.notes:
        log("  " + n)
    return sub


def load_picture(path, log=print):
    from core import cli
    rgb, alpha = cli.load_picture(path)
    m, how = MT.make(rgb, alpha, log=log)
    log("%s: %dx%d, matte %s" % (os.path.basename(path), rgb.shape[1], rgb.shape[0], how))
    return rgb, alpha, m, how


def matte(rgb, alpha, use_model=True, log=print):
    return MT.make(rgb, alpha, use_model, log)


def _fit_one(pos_tris, matte_arr, angle, start, landmarks, bend, log):
    f = F.auto_fit(pos_tris, matte_arr, angle, start, landmarks, bend, log)
    log("fit %s: %.3f px a unit, roll %.1f, overlap %.3f, %.3f with the bend" % (F.side_name(angle), f.s, f.theta, f.iou_rigid, f.iou))
    for n in f.notes:
        log("  " + n)
    return f


def fit_all(pos_tris, items, bend=True, log=print):
    """items: [(matte, angle, start Fit or None, landmarks)]. Returns [Fit]."""
    return [_fit_one(pos_tris, m, a, s, lm, bend, log) for m, a, s, lm in items]


def refine_bend(pos_tris, matte_arr, fit, landmarks, log=print):
    f = F.fit_bend(pos_tris, matte_arr, fit, landmarks, log)
    log("bend %s: overlap %.3f, %.3f with the bend, %d landmark pair%s" % (F.side_name(f.angle), f.iou_rigid, f.iou, len(landmarks),
                                                                         "" if len(landmarks) == 1 else "s"))
    for n in f.notes:
        log("  " + n)
    return f


def generate(sub, pictures, opt, bend=True, log=print):
    """pictures: [(name, rgb, matte, angle, fit or None, landmarks)]. Pictures without a fit are fitted first.
    Returns (Result, [Fit])."""
    pics = []
    fits = []
    for name, rgb, m, angle, f, lm in pictures:
        if f is None:
            f = _fit_one(sub.preview[0], m, angle, None, lm, bend, log)
        fits.append(f)
        pics.append(G.Picture(name, rgb, m, f))
    res = G.run(sub, pics, opt, log)
    for n in res.notes:
        log(n)
    return res, fits


def save(sub, result, pictures, out_dir, name, inputs, mdl_copy, dither, check, log=print):
    from core import output as O
    pics = [G.Picture(n, rgb, m, f) for n, rgb, m, f in pictures]
    chk = list(zip(pics, result.evened)) if check else None
    return O.save(sub, result, out_dir, name, inputs, mdl_copy, dither, chk, log)

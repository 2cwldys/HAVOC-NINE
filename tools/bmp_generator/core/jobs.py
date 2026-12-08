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


def figures(paths, log=print):
    """Every figure on the pictures, cut out, with the side guessed: [{"thumb": (h, w, 3) uint8 on a checker, "label": str,
    "source": name}] in reading order (the order `sheet` takes its views in)."""
    import numpy as np
    from PIL import Image
    from core import sheet as SH
    figs = []
    for p in paths:
        rgb, alpha = MT.split_alpha(Image.open(p))
        figs += SH.find(rgb, alpha, os.path.basename(p), log)
    labels = SH.facing(figs)
    out = []
    for f, l in zip(figs, labels):
        a = f.alpha[:, :, None]
        h, w = a.shape[:2]
        yy, xx = np.indices((h, w))
        chk = np.where(((yy // 10 + xx // 10) % 2) == 0, 60.0, 85.0)[:, :, None]
        img = (f.rgb * a + chk * (1 - a)).astype(np.uint8)
        k = 220.0 / max(h, 1)
        thumb = np.asarray(Image.fromarray(img).resize((max(8, int(w * k)), 220), Image.LANCZOS))
        out.append({"thumb": thumb, "label": l, "source": f.source})
    log("%d figure%s found" % (len(out), "" if len(out) == 1 else "s"))
    return out


def views(paths, views=None, log=print):
    """The figures on the pictures at their own size, each with its side, for cli.make: [((label, rgb, alpha), angle)]. views:
    one label per figure in reading order (as `figures` shows them; "skip" leaves one out), or None to guess."""
    from PIL import Image
    from core import sheet as SH
    figs = []
    for p in paths:
        rgb, alpha = MT.split_alpha(Image.open(p))
        figs += SH.find(rgb, alpha, os.path.basename(p), log)
    labels = list(views) if views else SH.facing(figs)
    if len(labels) != len(figs):
        raise ValueError("%d figures were found but %d sides were given" % (len(figs), len(labels)))
    out = []
    for f, label in zip(figs, labels):
        side = label.rstrip("0123456789")
        if label == "skip" or side not in SH.ANGLE:
            continue
        out.append(((label, f.rgb, f.alpha), SH.ANGLE[side]))
    if not out:
        raise ValueError("every figure was left out")
    return out


def textures(paths, sides=None, upscale=True, model=None, log=print):
    """The figures painted onto a TS model's textures (the stock TS model when model is None), by the same path as `make`: the
    pose most like the first figure, each figure fitted, then the self-repair (other poses, the bend, the head landmarks: the
    top of the head, the temples and the chin pinned on both outlines), then the look check. Returns (sub, pictures, result,
    look) with pictures = [(label, rgb, matte, angle, fit)]."""
    from core import cli
    from core import stock as ST
    model = model or ST.path()
    pics = views(paths, sides, log)
    r = cli.make(model, pics, None, 512, "character", True, True, "match", "auto", False, False, False, None, None, log,
                 repair=True, look=True, upscale=upscale)
    out = [(p.name, p.rgb, p.matte, p.fit.angle, p.fit) for p in r["pictures"]]
    return r["subject"], out, r["result"], r["look"]


def paint(sub, pictures, log=print):
    """The textures painted again from the pictures as they are placed now, and the look check of them against the pictures.
    pictures = [(label, rgb, matte, angle, fit)]. Returns (result, look)."""
    from core import look as LK
    res, fits = generate(sub, [(n, rgb, m, a, f, list(f.landmarks)) for n, rgb, m, a, f in pictures], G.Options(fill="character"),
                         False, log)
    texs = sub.textures_rgb({t.slot: t.rgb for t in res.textures})
    lk = LK.compare(sub, [G.Picture(n, rgb, m, f) for (n, rgb, m, a, _), f in zip(pictures, fits)], texs, res.evened)
    log(LK.summary(lk))
    return res, lk


def repair(sub, pictures, log=print):
    """The self-repair again, from the fits as they are placed now (by hand too): the bend (on, or off when it is on) and the head
    landmarks, each kept only when the outlines meet better; then painted and checked. Returns (fits, result, look)."""
    from core import repair as RP
    fits = [p[4] for p in pictures]
    rp = RP.run(sub, [p[2] for p in pictures], [p[3] for p in pictures], fits, all(f.tps is not None for f in fits), (), log,
                bend_by_hand=False, pose=sub.pose, pictures=[p[1] for p in pictures])
    placed = [(n, rgb, m, a, f) for (n, rgb, m, a, _), f in zip(pictures, rp["fits"])]
    res, lk = paint(sub, placed, log)
    return rp["fits"], res, lk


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

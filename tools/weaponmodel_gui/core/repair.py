"""The look check and the self-repair of a built weapon.

The look check (core/qa.py) draws the weapon as it came in (every triangle, the full colour picture) and as it was built (cut down,
256 colours), placed the same way in the donor's world, from six sides, and compares them pixel by pixel. A weapon has no head, so
everything counts as the body: qa's "body" numbers are the weapon's.

The self-repair builds the variant again with one change at a time and keeps a change only when the look score falls by at least
MIN_GAIN (1 percent); anything that makes it worse is thrown out:

    more triangles     when the shape is off (silhouette over SHAPE_OK): 1.5 and 2 times the triangles asked for
    a bigger picture   when the colour is off (bad over COLOUR_OK): the next size up, to 512
    dither             when the colour is off: the picture cut to 256 colours with dithering, or without it if it had it
    upscale            (opt in) a source picture smaller than the model's picture, made bigger by the H9 Upscaler beside this tool
                       or a plain enlargement (core/upscale.py)

A picture painted by hand is the source picture itself (the paint editor replaces it), so the repair never undoes it.
ASCII only.
"""
from __future__ import annotations

import copy
import dataclasses

import numpy as np

from core import qa as QA
from core.build import build_variant
from core.weapon import BUDGET, TEXSIZE

MIN_GAIN = 0.01
SHAPE_OK = 0.02
COLOUR_OK = 0.03
MAX_TEX = 512


def look(w, donor, fit, pl, r, images: bool = False, size: int = 256) -> dict:
    """qa.compare of the source weapon and the built one, plus "score"."""
    src = w.src
    sp = w.to_world(src.pos, fit, pl)
    tex = np.asarray(src.texture.convert("RGB"))
    m = r.mesh
    res = QA.compare(sp, src.uv, src.faces, tex, m["world"], m["uv"], m["faces"], r.texture_rgb, None, size, images)
    res["score"] = QA.score(res)
    return res


def text(q) -> str:
    b = q["body"]
    return "colour off %.1f, bad %.1f%%, shape off %.1f%% (score %.4f)" % (b["colour"], 100 * b["bad"], 100 * b["silhouette"], q["score"])


def run(w, donor, fit, pl, opts, log=print, upscale: bool = False):
    """(Result, Options, look, [what was kept]) for the best build found, starting from opts."""
    best_r = build_variant(donor, w, fit, pl, opts)
    best_q = look(w, donor, fit, pl, best_r)
    best_o, best_w = opts, w
    kept = []
    log("  look: " + text(best_q))

    def attempt(what, o, ww):
        nonlocal best_r, best_q, best_o, best_w
        try:
            r = build_variant(donor, ww, fit, pl, dataclasses.replace(o))
        except Exception as e:  # noqa: BLE001
            log("  repair: %s could not be built (%s)" % (what, e))
            return
        q = look(ww, donor, fit, pl, r)
        if q["score"] <= best_q["score"] * (1.0 - MIN_GAIN):
            log("  repair: %s kept: %s" % (what, text(q)))
            best_r, best_q, best_o, best_w = r, q, o, ww
            kept.append(what)
        else:
            log("  repair: %s thrown out: %s" % (what, text(q)))

    kind = donor.kind
    body = best_q["body"]
    if body["silhouette"] > SHAPE_OK:
        base = opts.target or BUDGET[kind]
        for k in (1.5, 2.0):
            attempt("%d triangles" % int(base * k), dataclasses.replace(best_o, target=int(base * k)), best_w)
    if body["bad"] > COLOUR_OK:
        size = best_o.texsize or TEXSIZE[kind]
        if size < MAX_TEX:
            attempt("a %d picture" % min(MAX_TEX, size * 2), dataclasses.replace(best_o, texsize=min(MAX_TEX, size * 2)), best_w)
        attempt("dither " + ("off" if best_o.dither else "on"), dataclasses.replace(best_o, dither=not best_o.dither), best_w)
    if upscale:
        size = best_o.texsize or TEXSIZE[kind]
        img = best_w.src.texture
        if max(img.width, img.height) < size:
            from core import upscale as UP
            big, how = UP.upscale(img, int(np.ceil(size / max(img.width, img.height))), 0.5, log)
            ww = copy.copy(best_w)
            ww.src = copy.copy(best_w.src)
            ww.src.texture = big
            attempt("the picture upscaled (%s)" % how, best_o, ww)
        else:
            log("  repair: the source picture is already as big as the model's (%dx%d), no upscale" % (img.width, img.height))
    return best_r, best_o, best_q, kept

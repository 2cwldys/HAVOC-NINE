"""A picture's own transparency: the main answer to what is the figure, but looked at before it is used.

    rgb, alpha, report = read(img)       alpha None: the picture has none that can be used, the ordinary cut-out does it
    rgb, alpha = solid_colours(...)      no colour from under the transparency is left, at the edge or behind it

What a background remover or an image generator leaves behind, and what is done about it:
    a frame       the transparency is only round a picture that still has its backdrop (a margin, rounded corners): its solid part
                  fills its own box. It is no cut-out: the backdrop is spread under it and the ordinary cut-out does the picture
    a haze        pixels at most half solid, further than EDGE from the figure: taken out
    specks        solid pieces smaller than SPECK of the picture: taken out
    edge colours  a pixel that is partly or fully transparent holds black, white or the old backdrop: it takes the nearest solid
                  colour. A pixel inside the figure that is a little transparent keeps its colour and becomes solid
    a checkerboard painted into a picture without transparency: checkerboard() knows it, so the caller can say so

A hole the remover made in the figure needs the other pictures to be judged: the H9 Model Generator does it (mg/views.py own_holes),
so read() leaves the colours under the transparency as they are. numpy and Pillow only. ASCII only.
"""
from __future__ import annotations

import numpy as np

from core import imgops as I

EDGE = 3                # pixels: the figure's soft edge is at most this wide
SOLID = 0.98            # a pixel this solid shows its own colour
SPECK = 0.0015          # a piece smaller than this share of the picture is noise (core/sheet.py's)
FRAME = 0.9             # a solid part that fills this much of its box is a picture with its backdrop, not a figure
BOARD = (0.9, 6.0)      # checkerboard(): this share of the edge must alternate, between two greys at least this far apart


def usable(img) -> bool:
    """Whether the picture has transparency at all: some of it clear, some of it solid."""
    if not (img.mode in ("RGBA", "LA", "PA") or (img.mode in ("P", "L", "RGB") and "transparency" in img.info)):
        return False
    a = np.asarray(img.convert("RGBA"))[:, :, 3]
    return bool((a < SOLID * 255).mean() > 0.01 and (a > SOLID * 255).mean() > 0.01)


def read(img, most: int | None = None):
    """(rgb uint8, alpha float32, report) of a picture with transparency, its longest side at most `most`. The colours under the
    transparency are kept. alpha None when it is only a frame."""
    from PIL import Image
    img = img.convert("RGBA")
    k = min(1.0, most / float(max(img.size))) if most else 1.0
    rgba = np.asarray(img)
    if k < 1.0:
        size = (max(1, round(img.width * k)), max(1, round(img.height * k)))
        # where the figure is, the colours weighed by their alpha (nothing hidden mixes in); where it is not, the hidden ones
        seen = np.asarray(img.resize(size, Image.LANCZOS))
        under = np.asarray(Image.fromarray(np.ascontiguousarray(rgba[:, :, :3])).resize(size, Image.LANCZOS))
        rgb = np.where(seen[:, :, 3:] > 127, seen[:, :, :3], under).astype(np.uint8)
        a = seen[:, :, 3].astype(np.float32) / 255.0
    else:
        rgb, a = np.ascontiguousarray(rgba[:, :, :3]), rgba[:, :, 3].astype(np.float32) / 255.0
    fig = a > 0.5
    lab, n = I.label(fig, 8)
    area = np.bincount(lab.reshape(-1), minlength=n + 1).astype(np.float64)
    area[0] = 0.0
    if n == 0:
        return rgb, None, {"why": "its transparency leaves nothing solid"}
    big = np.nonzero(area >= min(SPECK * fig.size, area.max()))[0]
    ys, xs = np.nonzero(fig)
    at = lab[ys, xs]
    box = np.zeros(n + 1)
    lo, hi = np.full((2, n + 1), 1 << 30), np.full((2, n + 1), -1)
    for i, q in enumerate((ys, xs)):
        np.minimum.at(lo[i], at, q)
        np.maximum.at(hi[i], at, q)
    box[big] = (hi[0][big] - lo[0][big] + 1.0) * (hi[1][big] - lo[1][big] + 1.0)
    if area[big].sum() > FRAME * box[big].sum():
        known = a >= SOLID
        known = known if known.any() else fig
        return I.to_uint8(I.push_pull(rgb * known[..., None].astype(np.float64), known.astype(np.float64))), None, \
            {"why": "its transparency is only a frame round a picture that still has its backdrop"}
    keep = np.zeros(n + 1, dtype=bool)
    keep[big] = True
    main = keep[lab] & fig
    near = I.dilate(main, EDGE)
    speck = fig & ~main
    haze = (a > 0.05) & ~fig & ~near
    a = np.where(main | (near & ~speck), a, 0.0).astype(np.float32)
    return rgb, a, {"haze": int(haze.sum()), "specks": int(speck.sum())}


def solid_colours(rgb: np.ndarray, alpha: np.ndarray):
    """(rgb, alpha) with no colour left that the transparency hid or thinned: see the top of this file."""
    fig = alpha > 0.5
    deep = I.erode(fig, EDGE)
    known = deep | (fig & (alpha >= SOLID))
    if not known.any():
        return rgb, alpha
    out, got = I.grow(rgb, known, 2 * EDGE)
    if not got.all():
        out = I.push_pull(out * got[..., None], got.astype(np.float64))
    out = np.where(known[..., None], rgb, I.to_uint8(out)).astype(np.uint8)
    return out, np.where(deep, 1.0, alpha).astype(np.float32)


def checkerboard(rgb: np.ndarray) -> int:
    """The tile's size in pixels when the picture's edge is a painted checkerboard (an editor's sign for transparency): two greys that
    change places at one even step along the top and a side. 0 when it is none."""
    H, W = rgb.shape[:2]
    x = rgb.astype(np.float64)
    if min(H, W) < 32:
        return 0
    lines = [x[2], x[:, 2], x[:, W - 3]]
    for L in lines[1:]:
        for a in (lines[0], L):
            if np.percentile(a.max(axis=1) - a.min(axis=1), 90) > 12.0:
                return 0                # not grey
        sizes = []
        for a in (lines[0], L):
            g = a.mean(axis=1)
            lo, hi = np.percentile(g, 10), np.percentile(g, 90)
            if hi - lo < BOARD[1]:
                break
            one = g > (lo + hi) / 2.0
            if (np.minimum(np.abs(g - lo), np.abs(g - hi)) < 0.25 * (hi - lo)).mean() < 0.8:
                break
            fit = [((one[s:] != one[:-s]).mean(), s) for s in range(4, min(96, len(one) // 4))]
            share = max(fit)[0]
            s = min(q for x_, q in fit if x_ >= share - 0.02)      # (three tiles on it alternates as well)
            if share < BOARD[0] or (one[2 * s:] == one[:-2 * s]).mean() < BOARD[0]:
                break
            sizes.append(s)
        if len(sizes) == 2 and abs(sizes[0] - sizes[1]) <= 1:
            return int(sizes[0])
    return 0


def describe(rep: dict) -> str:
    """One plain line of a figure cut out by its own transparency."""
    did = ["%s %d" % (w, rep[k]) for k, w in (("haze", "haze"), ("specks", "specks")) if rep.get(k)]
    s = "cut out by the picture's own transparency" + ("; taken out (pixels): " + ", ".join(did) if did else "; nothing left over in it")
    if rep.get("filled"):
        s += "; %d pixels of holes in the figure filled" % rep["filled"]
    if rep.get("open"):
        s += "; HOLES LEFT: %d pixels another picture shows solid hold no colour here (painted from the other pictures)" % rep["open"]
    return s

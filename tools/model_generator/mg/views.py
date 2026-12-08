"""The views: every figure on the pictures, cut off its backdrop, with its side.

The cut-out (in passes, core/cutout.py) and the guess of the sides are the H9 BMP Generator's (core/sheet.py: find, facing,
reading_order). A
sheet's .json (made by `h9bmpgen sheet`) is taken as it is: its views already carry their sides.

A view is the figure's crop at the picture's own resolution, its alpha, and the measures the carving needs: the top and the
bottom of the figure (rows, in the crop's pixel edges: pixel i spans i to i + 1) and its middle line (a column).
Angles: front 0, front-left 45, left 90 (his left side: his nose to the picture's left), back-left 135, back 180, back-right 225,
right 270, front-right 315.
ASCII only.
"""
from __future__ import annotations

import os
from dataclasses import dataclass

import numpy as np
from PIL import Image

from mg import paths

paths.bmpgen()
from core import matte as MT  # noqa: E402
from core import sheet as SH  # noqa: E402

ANGLE = dict(SH.ANGLE)
NAMES = tuple(SH.ORDER)
MAX_SIDE = 1600          # a picture is worked on at most this big (its longest side)


@dataclass
class View:
    label: str
    angle: float
    rgb: np.ndarray          # (h, w, 3) uint8
    alpha: np.ndarray        # (h, w) float32 0..1
    source: str = ""
    top: float = 0.0
    bottom: float = 0.0
    mid: float = 0.0
    like: np.ndarray | None = None    # (h, w) bool: pixels of the backdrop's own colour, wherever they are; None: not measured
    back: np.ndarray | None = None    # (h, w, 3) the backdrop's colour at every pixel; None: not measured
    matte: dict | None = None         # the cut-out's report (the BMP generator's core/cutout.py): passes, what each removed, what is left
    doubt: np.ndarray | None = None   # (h, w) bool: cut away, but the backdrop's colour and next to the figure (doubt_mask())

    @property
    def height_px(self) -> float:
        return self.bottom - self.top


def angle_of(label: str):
    base = label.strip().lower().rstrip("0123456789")
    if base in ANGLE:
        return ANGLE[base]
    try:
        return float(base.rstrip("deg").strip()) % 360.0
    except ValueError:
        return None


def measure(v: View) -> View:
    """top, bottom and the middle line: the mean column of the figure in its torso band (15% to 60% of its height from the top),
    where the body is and the arms, if any, sit on both sides of it. The carving searches a small shift on top of it."""
    m = v.alpha > 0.5
    rows = np.nonzero(m.any(axis=1))[0]
    if not len(rows):
        raise ValueError("the view %s has no figure in it" % v.label)
    v.top, v.bottom = float(rows.min()), float(rows.max() + 1)
    h = v.bottom - v.top
    band = m[int(v.top + 0.15 * h):int(v.top + 0.60 * h) + 1]
    ys, xs = np.nonzero(band)
    if len(xs) == 0:
        ys, xs = np.nonzero(m)
    v.mid = float(xs.mean()) + 0.5
    return v


DOUBT_COLOUR = 28.0     # a cut-away pixel at most this close to the backdrop's colour (0..255 a channel, mean of three;
                        # less when the backdrop is plainer: twice its own spread) ...
DOUBT_REACH = 0.02      # ... and within this share of the figure's height of it is doubtful


def doubt_mask(v: View) -> np.ndarray:
    """The pixels the cut-out took away that may be the figure after all: the backdrop's colour (the median of the crop's sure
    backdrop) and next to the figure, as dark boots on a dark backdrop are. A view's doubtful pixels do not carve on their own:
    the other views and TripoSR's guess decide them (fuse.allowed)."""
    a = v.alpha
    sure_bg = a < 0.05
    if sure_bg.sum() < 50:
        return np.zeros(a.shape, dtype=bool)
    px = v.rgb[sure_bg].reshape(-1, 3).astype(np.float64)
    bg = np.median(px, axis=0)
    # as close as the backdrop's own spread allows (a black backdrop is nearly one colour: a dark coat is not it)
    limit = min(DOUBT_COLOUR, max(3.0, 2.0 * float(np.percentile(np.abs(px - bg).mean(axis=1), 99))))
    close = np.abs(v.rgb.astype(np.float64) - bg).mean(axis=2) <= limit
    fig = a > 0.5
    r = max(1, int(round(DOUBT_REACH * v.height_px)))
    near = fig.copy()
    for _ in range(r):
        g = near.copy()
        g[1:] |= near[:-1]
        g[:-1] |= near[1:]
        g[:, 1:] |= near[:, :-1]
        g[:, :-1] |= near[:, 1:]
        near = g
    return near & ~fig & close


def fill_holes(v: View) -> int:
    """Holes in the cut-out that are closed all round by the figure and are not the backdrop's colour (a bright badge or a
    button the cut-out took for backdrop) become the figure. A closed hole of the backdrop's colour (the gap between an arm
    and the body) stays a hole. Returns the pixels filled."""
    from mg import parts as PT
    fig = v.alpha > 0.5
    holes, n = PT._components(~fig)
    if n <= 1:
        return 0
    h, w = fig.shape
    border = set(np.unique(np.concatenate([holes[0], holes[-1], holes[:, 0], holes[:, -1]])).tolist())
    bg, close = PT.backdrop_colour(v)
    filled = 0
    for k in range(1, n + 1):
        if k in border:
            continue
        m = holes == k
        if bg is not None:
            d = np.abs(v.rgb[m].astype(np.float64) - bg).mean(axis=1)
            if float(np.median(d)) <= close:
                continue
        v.alpha = np.where(m, 1.0, v.alpha).astype(np.float32)
        filled += int(m.sum())
    return filled


def _load(path: str):
    img = Image.open(path)
    img.load()
    k = min(1.0, MAX_SIDE / float(max(img.size)))
    if k < 1.0:
        img = img.resize((max(1, round(img.width * k)), max(1, round(img.height * k))), Image.LANCZOS)
    return MT.split_alpha(img)


def from_pictures(pictures: list, views: list | None = None, log=print) -> list:
    """Every figure on the pictures (paths of pictures, or of NAME_sheet.json files), in reading order, with its side: from
    `views` (one label a figure, "skip" leaves one out) or guessed. Returns [View]."""
    figs, fixed = [], []
    for p in pictures:
        if p.lower().endswith(".json"):
            for angle, rgb, alpha, label in SH.pictures_from_sheet(p):
                fixed.append(len(figs))
                figs.append((SH.Figure(rgb, alpha, (0, 0, rgb.shape[1], rgb.shape[0]), os.path.basename(p)), label))
            continue
        rgb, alpha = _load(p)
        for f in SH.find(rgb, alpha, os.path.basename(p), log):
            figs.append((f, None))
    if not figs:
        raise ValueError("no figure was found on the picture%s" % ("s" if len(pictures) > 1 else ""))
    if views:
        labels = [v.strip().lower() for v in views]
        if len(labels) != len(figs):
            raise ValueError("%d figures were found but %d views were named (%s)" % (len(figs), len(labels), ", ".join(labels)))
    else:
        loose = [i for i, (f, l) in enumerate(figs) if l is None]
        guess = SH.facing([figs[i][0] for i in loose]) if loose else []
        labels = [l for f, l in figs]
        for i, g in zip(loose, guess):
            labels[i] = g
        log("views guessed: %s (say them with --views when wrong)" % ", ".join(labels))
    out = []
    for (f, _), label in zip(figs, labels):
        if label == "skip":
            continue
        a = angle_of(label)
        if a is None:
            raise ValueError("unknown side %r: use %s, or degrees" % (label, ", ".join(NAMES)))
        v = measure(View(label, a, f.rgb, f.alpha.astype(np.float32), f.source))
        v.like, v.back, v.matte = f.like, f.back, f.matte
        nf = fill_holes(v) if v.like is None else 0      # the measured cut-out has decided its holes already
        if nf:
            log("views: %s: %d pixels of holes in the cut-out filled (closed all round, not the backdrop's colour)" % (label, nf))
        v.doubt = doubt_mask(v)
        out.append(v)
    if not out:
        raise ValueError("every figure was left out")
    return out

"""The views: every figure on the pictures, cut off its backdrop, with its side.

A picture with transparency is cut out by it, after a look at it (core/alpha.py, own_holes() here); pictures with and without it may
be mixed. The ordinary cut-out (in passes, core/cutout.py) and the guess of the sides are the H9 BMP Generator's (core/sheet.py: find, facing,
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
from core import alpha as AL  # noqa: E402
from core import cutout as CO  # noqa: E402
from core import imgops as I  # noqa: E402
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


HUE_STRONG = 40.0       # same_hue: a backdrop is a colour when its channels lie at least this far apart (0..255) ...
HUE_LIGHT = (0.7, 1.6)  # ... the same colour in a glow or a shadow is this many times as strong ...
HUE_WHITE = (-8.0, 40.0)    # ... with this much white light (0..255) on top ...
HUE_OFF = 6.0           # ... and at most this far from both together (more when the backdrop itself is noisier)
HUE_MOST = 0.6          # more than this share of the figure is not a leftover: the figure wears the backdrop's colour


def same_hue(v: View) -> int:
    """Backdrop left round the figure because it is lighter or darker than the rest (a glow, a shadow, a pose's gap): on a strongly
    coloured backdrop its colour gives it away, whatever its light. Only what hangs together with the cut-away backdrop goes, or a
    closed gap that is all of that colour. Returns the pixels taken off."""
    if v.back is None:
        return 0
    fig = v.alpha > 0.5
    B = v.back.astype(np.float64)
    if not fig.any() or float(np.median(B.max(axis=2) - B.min(axis=2))) < HUE_STRONG:
        return 0
    c = v.rgb.astype(np.float64)
    # c = k B + g white, by least squares at every pixel: k from what is left of both without their means
    b0, c0 = B - B.mean(axis=2, keepdims=True), c - c.mean(axis=2, keepdims=True)
    k = (c0 * b0).sum(axis=2) / np.maximum((b0 * b0).sum(axis=2), 1.0)
    g = c.mean(axis=2) - k * B.mean(axis=2)
    off = np.abs(c0 - k[..., None] * b0).mean(axis=2)
    out = v.alpha < 0.05
    sure = I.erode(out, 3)
    most = max(HUE_OFF, 1.5 * float(np.percentile(off[sure], 99))) if sure.sum() > 200 else HUE_OFF
    hue = (k >= HUE_LIGHT[0]) & (k <= HUE_LIGHT[1]) & (g >= HUE_WHITE[0]) & (g <= HUE_WHITE[1]) & (off <= min(most, 2.0 * HUE_OFF))
    lab, n = I.label(hue | out, 4)
    if not n:
        return 0
    joined = np.zeros(n + 1, dtype=bool)
    joined[np.unique(lab[out])] = True
    size = np.bincount(lab.reshape(-1), minlength=n + 1)
    joined |= size >= max(24.0, 4e-5 * v.height_px ** 2)
    joined[0] = False
    gone = fig & joined[lab]
    lost = int(gone.sum())
    if not lost or lost > HUE_MOST * fig.sum():
        return 0
    new = fig & ~gone
    # crumbs the cut leaves (mixed pixels round a gap) go with it
    fl, m = I.label(new, 8)
    keep = np.bincount(fl.reshape(-1), minlength=m + 1) >= max(12.0, 2e-4 * v.height_px ** 2)
    keep[0] = False
    new = keep[fl]
    a, c2 = CO._edge(new, c, B)
    v.alpha = np.where(I.dilate(gone, 2), np.where(I.dilate(new, 1), np.minimum(a, np.maximum(v.alpha, new)), 0.0), v.alpha).astype(np.float32)
    v.alpha[v.alpha < 0.05] = 0.0
    v.rgb = np.where(I.dilate(gone, 2)[..., None], np.clip(c2, 0, 255), v.rgb).astype(np.uint8)
    if v.like is not None:
        v.like = v.like | hue
    return lost


HOLE_SLACK = 0.015      # own_holes: two opposite pictures show a gap at the same place to within this share of the height
HOLE_OPEN = 0.25        # ... a hole is the figure's when the opposite picture is open over less than this share of it


def opposite(v: View, views: list):
    """The picture from the other side (front and back), or None."""
    got = [w for w in views if w is not v and abs((w.angle - v.angle) % 360.0 - 180.0) < 10.0]
    return got[0] if got else None


def own_holes(v: View, views: list) -> tuple:
    """Holes in a figure cut out by its picture's own transparency: a background remover also eats what looks like the backdrop (a white
    shirt, a belt). A hole closed all round by the figure is the figure's when its pixels still hold a colour, and
      * the picture from the other side (it sees the same outline, mirrored) shows the figure there, or
      * there is no such picture and the colour is not the one under the rest of the transparency.
    A gap the other side shows as well (between an arm and the body, between the legs) stays open. Returns (pixels filled, pixels the
    other side shows solid that hold no colour: those stay out and are painted from the other pictures)."""
    from core import imgops as I
    from mg import parts as PT
    fig = v.alpha > 0.5
    holes, n = I.label(~fig, 4)
    if n < 1:
        return 0, 0
    h, w = fig.shape
    border = np.unique(np.concatenate([holes[0], holes[-1], holes[:, 0], holes[:, -1]]))
    outside = np.isin(holes, border[border > 0])
    clear = ~PT._dil(fig, AL.EDGE)                                      # past the soft edge
    under = v.rgb[outside & clear].reshape(-1, 3).astype(np.float64)
    bg, spread, close = None, 0.0, 0.0
    if len(under) >= 50:
        bg = np.median(under, axis=0)
        spread = float(np.percentile(np.abs(under - bg).mean(axis=1), 99))
        close = max(PT.GAP_MIN, PT.GAP_SPREAD * spread)
    back = opposite(v, views)
    wide = None
    if back is not None:
        yy, xx = np.mgrid[0:h, 0:w]
        k = back.height_px / v.height_px
        X = np.floor(back.mid - (xx + 0.5 - v.mid) * k).astype(np.int64)
        Y = np.floor(back.top + (yy + 0.5 - v.top) * k).astype(np.int64)
        bh, bw = back.alpha.shape
        on = (X >= 0) & (X < bw) & (Y >= 0) & (Y < bh)
        there = np.zeros((h, w), dtype=bool)
        there[on] = back.alpha[Y[on], X[on]] > 0.5
        wide = PT._dil(~there, max(1, int(round(HOLE_SLACK * v.height_px))))
    filled = bare = 0
    for k in range(1, n + 1):
        if k in border:
            continue
        m = holes == k
        q = m & clear if (m & clear).any() else m
        off = np.abs(v.rgb[q].astype(np.float64) - bg).mean(axis=1) if bg is not None else np.full(int(q.sum()), 255.0)
        other = float(np.median(off)) > close                           # another colour than what is under the rest
        none = spread < 0.5 and float(np.percentile(off, 95)) < 1.0     # one flat filler under everything: nothing was kept
        if back is not None:
            solid = float(wide[m].mean()) < HOLE_OPEN
            if solid and none:
                bare += int(m.sum())
            if not solid or none:
                continue
        elif not other:
            continue
        v.alpha = np.where(m, 1.0, v.alpha).astype(np.float32)
        filled += int(m.sum())
    return filled, bare


FACE_SKIN = 0.05        # front_and_back: the face shows this much more skin (a share of the head) than the back of it
FACE_EVEN = 0.04        # ... and else the front's outline is this much more even left to right


def front_and_back(figs: list, guess: list) -> list:
    """Which of two figures is the front, when a sheet shows just the two. The one whose face shows more skin; with a covered face the one that
    stands more evenly (a front is drawn straight on, a back often a little turned); else the first guess (the head with more detail)."""
    from core import imgops as I
    skin, even = [], []
    for f in figs:
        a = f.alpha > 0.5
        ys, xs = np.nonzero(a)
        a, c = (q[ys.min():ys.max() + 1, xs.min():xs.max() + 1] for q in (a, f.rgb.astype(np.float64)))
        rows = slice(int(0.04 * len(a)), int(0.15 * len(a)))
        core = I.erode(a, 3)[rows]
        r, g, b = (c[rows][..., k] for k in range(3))
        skin.append(float(((r > 60) & (r > 1.15 * g) & (g >= 0.95 * b) & (r < 3.0 * g) & core).sum()) / max(1, int(core.sum())))
        even.append(float((a & a[:, ::-1]).sum()) / float((a | a[:, ::-1]).sum()))
    for q, least in ((skin, FACE_SKIN), (even, FACE_EVEN)):
        if abs(q[0] - q[1]) > least:
            return ["front", "back"] if q[0] > q[1] else ["back", "front"]
    return guess


def _load(path: str):
    """(rgb, alpha or None, what was found about the picture's own transparency)."""
    img = Image.open(path)
    img.load()
    if AL.usable(img):
        return AL.read(img, MAX_SIDE)
    k = min(1.0, MAX_SIDE / float(max(img.size)))
    if k < 1.0:
        img = img.resize((max(1, round(img.width * k)), max(1, round(img.height * k))), Image.LANCZOS)
    rgb, alpha = MT.split_alpha(img)
    tile = AL.checkerboard(rgb)
    return rgb, alpha, {"why": "its checkerboard is painted (tiles of %d pixels), there is no transparency in the file" % tile} if tile else {}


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
        rgb, alpha, own = _load(p)
        if own.get("why"):
            log("matte: %s: %s: cut out the ordinary way" % (os.path.basename(p), own["why"]))
        for f in SH.find(rgb, alpha, os.path.basename(p), log):
            if alpha is not None:
                f.matte.update(own)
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
        if sorted(guess) == ["back", "front"]:
            guess = front_and_back([figs[i][0] for i in loose], guess)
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
        if (v.matte or {}).get("how") == "own":
            out.append(v)                                 # its holes are judged once every picture is there
            continue
        nf = fill_holes(v) if v.like is None else 0      # the measured cut-out has decided its holes already
        if nf:
            log("views: %s: %d pixels of holes in the cut-out filled (closed all round, not the backdrop's colour)" % (label, nf))
        nh = same_hue(v)
        if nh:
            measure(v)
            log("views: %s: %d pixels more cut away: the backdrop's own colour, lighter or darker" % (label, nh))
        v.doubt = doubt_mask(v)
        out.append(v)
    if not out:
        raise ValueError("every figure was left out")
    clear = [v for v in out if (v.matte or {}).get("how") == "own"]
    for v in clear:
        v.matte["filled"], v.matte["open"] = own_holes(v, out)
    for v in clear:
        # what lies under the transparency is nothing of the figure's: no pixel has "the backdrop's colour", none is doubtful
        v.rgb, v.alpha = AL.solid_colours(v.rgb, v.alpha)
        v.like = v.doubt = np.zeros(v.alpha.shape, dtype=bool)
        log("matte: %s: %s" % (v.label, AL.describe(v.matte)))
    return out

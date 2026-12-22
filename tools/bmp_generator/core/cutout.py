"""The figure cut off its backdrop in passes, by what the backdrop itself measures. Shared: core/sheet.py (every figure of a
sheet), core/matte.py (a single picture) and, through core/sheet.py, the H9 Model Generator.

The first cut-out (core/sheet.py find(), core/matte.py builtin_matte()) finds the figure and asks whether a pixel is within a
fixed distance of the backdrop's colour. An image generator's backdrop varies by less than one level of 255, so that distance is
many times too wide for a dark coat on a near black backdrop (the coat is torn), and a closed gap between an arm and the body
was only cut when it was large against the whole picture, so on a sheet of several figures it stayed. refine() measures the
backdrop round the figure and asks every pixel whether it could be a piece of it. One pass:

  1. FIELD    the backdrop's colour as a smooth surface over the picture round the figure (quadratic across and up, and from the
              second pass on what is left over at a large scale too: a vignette, a soft light), fitted to the pixels away from
              the figure, without the odd ones; what is left over is its noise.
  2. TEST     a pixel's distance from that colour, counted in the noise's own spread (with the three channels' relation to each
              other: Mahalanobis), alone and as the mean of its neighbours that could be backdrop too. It can be backdrop when
              neither is more than the backdrop's own pixels reach (their 99.9th percentile, times SLACK).
              A JPEG's disturbed rim round the figure is measured and allowed for, where the figure stands out enough.
  3. PIECES   pixels that can be backdrop are backdrop when they are joined to the open backdrop, or when they are a closed piece
              of at least PIECE of the figure's height squared (between an arm and the body above a hand that rests on the
              hip, between the legs above where they touch). Smaller ones are the figure's.
  4. FLOOR    by the feet a soft shadow on the floor is backdrop too: its colour made darker, smooth, joined to it.
  5. EDGE     rim pixels that are more backdrop than figure by their colour are cut, and so are thin crumbs on the figure's edge a
              few levels off the backdrop's colour (compression noise beside dark clothes).

Each pass starts from the last one's figure, so it measures the backdrop closer to it. A pass is kept only when fewer pixels are
wrong under its own measure (backdrop inside the figure, figure outside it); the passes stop when one finds nothing more or is not
better, at PASSES at most (the report says so when that limit, not a finished search, ended them).

After the passes, on a strongly coloured backdrop only, its hue is asked too (_hue): a picture is often lit a little round the figure and in
its gaps, so what is left there is the backdrop's colour lighter or darker than anywhere it was measured, and no distance from the measured
colour catches it. Its hue does. The soft edge is drawn last (core/sheet.py _edge_matte).

The report says per pass what was removed and put back, and what is left: pixels of the backdrop's colour still in the figure, in
spots too small to tell from the figure's own. A backdrop that is not plain (a photo, a scene: more than PLAIN levels of spread)
cannot be judged this way: refine() returns None and the first cut-out stays. Nothing here is set per picture.
ASCII only.
"""
from __future__ import annotations

from dataclasses import dataclass

import numpy as np

from core import imgops as I

PASSES = 12           # at most this many passes over one figure
WHOLE = 30            # ... and over a whole sheet before it is split: each grows the measured backdrop a little into a vignette
PLAIN = 9.0           # the backdrop's spread (levels, the 99th percentile of the mean of three channels) up to which it is plain
SLACK = 1.35          # how far past its own pixels' reach a pixel may be and still be backdrop
FLOOR_SD = 0.5        # the noise is taken to be at least this much a channel (levels): a drawn backdrop has none
PIECE = 6e-5          # a closed piece of backdrop counts from this share of the figure's height squared (28 pixels at 680)
APART = 60.0          # the soft edge is read from the colours only where figure and backdrop are this far apart (the length of
                      # the difference of red, green and blue): nearer, the figure's own folds are as far from its colour
RIM = 0.4             # a rim pixel of the figure that is less than this much figure by its colour is cut before the edge is drawn
HALO_STANDS = 50.0    # a JPEG's rim is allowed for when half the figure is at least this far off the backdrop (levels) ...
HALO_MOST = 16.0      # ... and up to this many levels
CRUMB = 5.0           # a thin crumb (gone when the figure is shrunk by 2 and grown again) this near the backdrop's colour (levels,
                      # three times its spread when that is more) is noise on the figure's edge, not the figure
SHADOW_BAND = 0.10    # the floor's shadow is looked for in this lowest share of the figure ...
SHADOW_DARK = 0.55    # ... and is at least this share of the backdrop's brightness
DONE = 2e-5           # a pass that changes fewer pixels than this share of the figure's height squared found nothing more
SPOT = 6              # what is left is counted in spots of at least this many pixels
LEFT = 5e-4           # ... and is worth a warning from this share of the figure
HUE_STRONG = 40.0      # _hue: a backdrop is a colour when its channels lie at least this far apart (levels) ...
HUE_LIGHT = (0.7, 1.6)  # ... the same colour in a glow or a shadow is this many times as strong ...
HUE_WHITE = (-8.0, 40.0)  # ... with this much white light (levels) on top ...
HUE_OFF = 6.0          # ... and at most this far from both together (up to twice that when the backdrop itself is noisier)
HUE_WEAK = 0.4         # beside such pixels it is still backdrop down to this strength (a gap a few pixels wide is all mixed edges) ...
HUE_WEAK_WHITE = 80.0  # ... and with up to this much white light
HUE_MOST = 0.6         # more than this share of the figure is not a leftover: the figure wears the backdrop's colour
KINDS = ("open backdrop", "closed gaps", "rim", "shadow", "compression noise", "specks")


@dataclass
class Cut:
    rgb: np.ndarray          # (h, w, 3) uint8, the backdrop's colour taken out of the edge
    alpha: np.ndarray        # (h, w) float32 0..1
    like: np.ndarray         # (h, w) bool: the pixels that have the backdrop's own colour, wherever they are
    back: np.ndarray         # (h, w, 3) float32: the backdrop's colour at every pixel
    report: dict


def _basis(a, b):
    return np.stack([np.ones_like(a), a, b, a * a, a * b, b * b], axis=-1)


def _field(rgb, sure, x, y, fine: bool, tall: float):
    """(the backdrop's colour at every pixel, the noise's samples, its spread, the share of the sure pixels that fit)."""
    ys, xs = np.nonzero(sure)
    if len(ys) > 40000:
        pick = np.linspace(0, len(ys) - 1, 40000).astype(np.int64)
        ys, xs = ys[pick], xs[pick]
    A = _basis(x[ys, xs], y[ys, xs])
    c = rgb[ys, xs]
    med = np.median(c, axis=0)
    d = np.abs(c - med).mean(axis=1)
    ok = d <= max(3.0, 4.0 * float(np.median(d)) + 2.0)
    for _ in range(3):
        coef, *_ = np.linalg.lstsq(A[ok], c[ok], rcond=None)
        r = c - A @ coef
        e = np.abs(r).mean(axis=1)
        ok = e <= max(2.0, 4.0 * float(np.median(e[ok])))
    B = (_basis(x.reshape(-1), y.reshape(-1)) @ coef).reshape(rgb.shape)
    if fine:
        # what the surface misses at a large scale, from the sure pixels that fit it
        left = rgb - B
        good = sure & (np.abs(left).mean(axis=2) <= max(2.0, 4.0 * float(np.median(e[ok]))))
        if good.sum() > 400:
            sig = max(4.0, 0.04 * tall)
            w = I.blur(good.astype(np.float64), sig)
            slow = np.stack([I.blur(left[..., k] * good, sig) for k in range(3)], axis=-1) / np.maximum(w, 1e-3)[..., None]
            B = B + slow * np.clip(w / 0.05, 0.0, 1.0)[..., None]
            r = (rgb - B)[ys, xs]
            e = np.abs(r).mean(axis=1)
            ok = e <= max(2.0, 4.0 * float(np.median(e[ok])))
    return B, r[ok], float(np.percentile(e[ok], 99)), float(ok.mean())


def _test(res, sample):
    """Squared distances of the residuals res (h, w, 3) in the spread of the sample's (n, 3)."""
    S = np.cov(sample.T) + np.eye(3) * FLOOR_SD ** 2
    return np.einsum("...i,ij,...j->...", res, np.linalg.inv(S), res)


class _Flat:
    """A backdrop's colour per pixel of the crop, in the form core/sheet.py's edge matte reads."""

    def __init__(self, B):
        self.B = B.reshape(-1, 3)
        self.centres = []
        self.coef = np.eye(3)

    def _basis(self, x, y):
        return self.B


def _edge(fig, c, B):
    from core import sheet as SH
    h, w = fig.shape
    return SH._edge_matte(fig.astype(np.float32), c, _Flat(B), 0, 0, w, h, APART)


def _pass(c, start, first, tall, rows, fine, least=0.5):
    """One pass from the figure `start`. Returns (figure, what each pixel taken out was (an index of KINDS, -1 none), backdrop
    coloured pixels, field, spread) or None when the backdrop is not plain."""
    h, w = start.shape
    yy, xx = np.mgrid[0:h, 0:w]
    away = max(3, int(round(0.012 * tall)))
    # the first pass keeps away from all the first cut-out took; the later ones only from what is still the figure, so the
    # measured backdrop grows into what a vignette or a soft light had hidden from the first
    sure = ~I.dilate(start, away) & (np.ones((h, w), dtype=bool) if fine else ~I.dilate(first, away))
    if sure.sum() < 400:
        return None
    B, noise, spread, plain = _field(c, sure, (xx + 0.5) / w, (yy + 0.5) / h, fine, tall)
    if spread > PLAIN or plain < 0.9:
        return None
    res = c - B
    off = np.abs(res).mean(axis=2)
    inner = I.erode(sure, 3)
    ref = inner if inner.sum() >= 200 else sure
    fit = off[ref] <= max(2.0, 1.5 * spread)
    if fit.sum() < 100:
        return None
    d1 = _test(res, noise)
    t1 = SLACK ** 2 * max(9.0, float(np.percentile(d1[ref][fit], 99.9)))
    # the mean of the neighbours that could be backdrop themselves: the figure beside a narrow gap does not count into it
    one = (d1 <= t1).astype(np.float64)
    few = np.maximum(I.blur(one, 1.0), 1e-6)
    soft = np.stack([I.blur(res[..., k] * one, 1.0) / few for k in range(3)], axis=-1)
    d2 = _test(soft, soft[ref][fit])
    t2 = SLACK ** 2 * max(9.0, float(np.percentile(d2[ref][fit], 99.9)))
    like = (d1 <= t1) & (d2 <= t2)
    for _ in range(2):                      # next to backdrop a pixel passes on its own colour
        like = like | ((d1 <= t1) & I.dilate(like, 1))
    # a JPEG's rim: within a block (8 pixels) of the figure's edge the backdrop is disturbed. How much is read off the pixels
    # just outside the figure, and only where the figure stands out from the backdrop several times more than that
    stands = float(np.median(off[start]))
    ring = I.dilate(start, 8) & ~I.dilate(start, 2)
    halo = float(np.percentile(off[ring], 90)) if ring.any() else 0.0
    noisy = np.zeros((h, w), dtype=bool)
    if stands >= HALO_STANDS and halo > 1.0 + float(np.percentile(off[ref], 90)):
        tol = min(HALO_MOST, 2.0 * halo + spread)
        near_ = (off <= tol).astype(np.float64)
        # the disturbance goes both ways and evens out over a few pixels; cloth near the backdrop's colour stays off to one side
        wn = np.maximum(I.blur(near_, 2.0), 1e-6)
        lean = np.abs(np.stack([I.blur(res[..., q] * near_, 2.0) / wn for q in range(3)], axis=-1)).mean(axis=2)
        noisy = (off <= tol) & (lean <= 0.3 * tol) & I.dilate(off > 0.5 * stands, 9) & ~like
        like = like | noisy
    # the floor's shadow
    low = rows[1] - SHADOW_BAND * tall
    lum, lb = c.mean(axis=2), np.maximum(B.mean(axis=2), 1.0)
    k = np.clip(lum / lb, 0.0, 1.0)
    tint = np.abs(c - B * k[..., None]).mean(axis=2)
    grain = np.abs(lum - I.blur(lum, 1.5))                 # a shadow may be steep, but it has no more grain than the backdrop
    dark = (yy >= low) & (k >= SHADOW_DARK) & (lb > 40.0) & (tint <= max(2.0, spread)) & ~like
    shade = dark & (grain <= 1.0 + 2.0 * float(np.percentile(grain[ref], 95)))
    for _ in range(2):                      # up to the figure's edge, where the grain test sees the figure
        shade = shade | (dark & I.dilate(shade, 1))
    lab, n = I.label(like | shade, 4)
    if not n:
        return None
    area = np.bincount(lab[like].reshape(-1), minlength=n + 1)
    total = np.bincount(lab.reshape(-1), minlength=n + 1)
    joined = np.zeros(n + 1, dtype=bool)
    joined[np.unique(lab[sure & (lab > 0)])] = True
    joined[I.touching_border(lab)] = True
    closed = (area >= max(8.0, PIECE * tall * tall)) & (area >= 0.5 * total) & ~joined
    joined[0] = closed[0] = False
    fig = ~(joined[lab] | closed[lab])
    # specks off the figure go; only pieces the first cut-out had are the figure's (a box can reach into the next figure)
    fl, m = I.label(fig, 8)
    size = np.bincount(fl.reshape(-1), minlength=m + 1)
    hit = np.bincount(fl[first].reshape(-1), minlength=m + 1)
    keep = (hit >= 0.3 * np.maximum(size, 1)) & (size >= max(12.0, 2e-4 * tall * tall))
    keep[0] = False
    speck = fig & ~keep[fl]
    fig = keep[fl]
    if fig.sum() < least * first.sum():
        return None
    crumb = fig & ~I.dilate(I.erode(fig, 2), 2) & (off <= max(CRUMB, 3.0 * spread))
    fig = fig & ~crumb
    if shade.any():
        # in a shadow the backdrop is that much darker, for the edge's sake too
        wsh = I.blur((shade & ~fig).astype(np.float64), 3.0)
        ks = I.blur(k * (shade & ~fig), 3.0) / np.maximum(wsh, 1e-6)
        B = np.where((wsh > 0.02)[..., None], B * ks[..., None], B)
    a, _ = _edge(fig, c, B)
    rim = fig & (a < RIM) & I.dilate(~fig, 2)
    fig = fig & ~rim
    kind = np.full((h, w), -1, dtype=np.int8)
    kind[joined[lab]] = 0
    kind[closed[lab]] = 1
    kind[shade & ~fig] = 3
    kind[(noisy | crumb) & ~fig] = 4
    kind[speck] = 5
    kind[rim] = 2
    kind[(kind == 0) & I.dilate(start, 0) & I.dilate(~start, 2)] = 2
    return fig, kind, like, B, spread


def _pieces(m, least):
    """The pixels of m in connected pieces of at least `least` pixels, and how many pieces."""
    lab, n = I.label(m, 4)
    if not n:
        return np.zeros_like(m), 0
    size = np.bincount(lab.reshape(-1), minlength=n + 1)
    ok = size >= least
    ok[0] = False
    return ok[lab], int(ok.sum())


def _hue(c, fig, B, tall):
    """(the figure without what is left of a strongly coloured backdrop because it is lighter or darker than the rest: a glow, a shadow, a
    gap; the pixels of that hue; how many pixels went). A pixel is c = k B + white: the backdrop's colour k times as strong with white light on
    top. Only what hangs together with the backdrop goes, or a closed gap that is all of that hue."""
    none = np.zeros_like(fig)
    if not fig.any() or float(np.median(B.max(axis=2) - B.min(axis=2))) < HUE_STRONG:
        return fig, none, 0
    b0, c0 = B - B.mean(axis=2, keepdims=True), c - c.mean(axis=2, keepdims=True)      # (without white: least squares for k)
    k = (c0 * b0).sum(axis=2) / np.maximum((b0 * b0).sum(axis=2), 1.0)
    white = c.mean(axis=2) - k * B.mean(axis=2)
    off = np.abs(c0 - k[..., None] * b0).mean(axis=2)
    out = ~I.dilate(fig, 1)
    sure = I.erode(out, 3)
    most = max(HUE_OFF, 1.5 * float(np.percentile(off[sure], 99))) if sure.sum() > 200 else HUE_OFF
    weak = (k >= HUE_WEAK) & (k <= HUE_LIGHT[1]) & (white >= HUE_WHITE[0]) & (white <= HUE_WEAK_WHITE) & (off <= min(most, 2.0 * HUE_OFF))
    hue = weak & (k >= HUE_LIGHT[0]) & (white <= HUE_WHITE[1])
    lab, n = I.label(weak | out, 4)
    joined = np.zeros(n + 1, dtype=bool)
    joined[np.unique(lab[out])] = True
    # a closed gap: enough of it in all, and a part of it plainly the backdrop
    joined |= (np.bincount(lab.reshape(-1), minlength=n + 1) >= max(24.0, 0.5 * PIECE * tall * tall)) \
        & (np.bincount(lab[hue], minlength=n + 1) >= max(6.0, 0.1 * PIECE * tall * tall))
    joined[0] = False
    new = fig & ~joined[lab]
    if (fig & ~new).sum() > HUE_MOST * fig.sum():
        return fig, none, 0
    fl, m = I.label(new, 8)                     # crumbs the cut leaves (mixed pixels round a gap) go with it
    keep = np.bincount(fl.reshape(-1), minlength=m + 1) >= max(12.0, 2e-4 * tall * tall)
    keep[0] = False
    new = keep[fl]
    return new, hue, int((fig & ~new).sum())


def refine(rgb: np.ndarray, alpha: np.ndarray, box=None, passes: int = PASSES, least: float = 0.5):
    """One figure cut again, in passes. rgb (H, W, 3): the whole picture as it came; alpha (h, w): the first cut-out, of the box
    (x, y, w, h) (the whole picture when None). least: the figure may not shrink below this share of the first cut-out (then the
    backdrop cannot be told from it). Returns a Cut, or None when the backdrop is not plain enough to measure."""
    H, W = rgb.shape[:2]
    x0, y0, w, h = box or (0, 0, W, H)
    c = rgb[y0:y0 + h, x0:x0 + w].astype(np.float64)
    first = alpha > 0.5
    if not first.any():
        return None
    r = np.nonzero(first.any(axis=1))[0]
    rows = (int(r.min()), int(r.max()) + 1)
    tall = float(rows[1] - rows[0])
    fig, last, done, limit = first, None, [], False
    for n in range(max(1, int(passes))):
        got = _pass(c, fig, first, tall, rows, n > 0, least)
        if got is None:
            break
        new, kind, like, B, spread = got
        near = I.dilate(new | fig, 3)

        def wrong(f):
            inside, _ = _pieces(like & f, max(8.0, PIECE * tall * tall))
            return int(inside.sum()) + int((~like & ~f & near & (kind != 3) & (kind != 2) & (kind != 4) & (kind != 5)).sum())
        gone, back = fig & ~new, new & ~fig
        changed = int(gone.sum()) + int(back.sum())
        was, now = wrong(fig), wrong(new)
        row = {"removed": {KINDS[q]: int((gone & (kind == q)).sum()) for q in range(len(KINDS)) if (gone & (kind == q)).any()},
               "removed_total": int(gone.sum()), "put_back": int(back.sum()), "wrong_before": was, "wrong_after": now}
        if last is not None and (now >= was or changed <= DONE * tall * tall):
            row["kept"] = False
            done.append(row)
            break
        row["kept"] = True
        done.append(row)
        fig, last = new, (like, B, spread)
        if changed <= DONE * tall * tall:
            break
        limit = n == max(1, int(passes)) - 1 and gone.sum() > LEFT * fig.sum()
    if last is None:
        return None
    like, B, spread = last
    fig, hue, lost = _hue(c, fig, B, tall)
    if lost:
        like = like | hue
    a, c2 = _edge(fig, c, B)
    a = np.where(I.dilate(fig, 1), a, 0.0)
    a[a < 0.05] = 0.0
    spots, ns = _pieces(like & (a > 0.5), SPOT)
    left = int(spots.sum())
    rep = {"how": "measured", "spread": round(spread, 2), "passes": done, "left_pixels": left, "left_spots": ns,
           "left_share": round(left / float(max(1, int((a > 0.5).sum()))), 5)}
    rep["stopped_at_limit"] = bool(limit)
    rep["hue_removed"] = lost
    if limit:                               # what the next pass would find is taken to be as much as the last one found
        rep["left_share"] = max(rep["left_share"], round(done[-1]["removed_total"] / float(max(1, int((a > 0.5).sum()))), 5))
    rep["clean"] = rep["left_share"] <= LEFT and not limit
    return Cut(np.clip(c2, 0, 255).astype(np.uint8), a.astype(np.float32), like, B.astype(np.float32), rep)


def describe(rep: dict | None) -> str:
    """One plain line of a figure's report."""
    if rep is not None and rep.get("how") == "own":
        from core import alpha as AL
        return AL.describe(rep)
    if rep is None or rep.get("how") != "measured":
        why = (rep or {}).get("why") or "its backdrop is not plain"
        return "cut out once and NOT checked for leftover backdrop: %s" % why
    parts = []
    for n, p in enumerate(rep["passes"], 1):
        if not p["kept"]:
            parts.append("pass %d found nothing better" % n)
            continue
        what = ", ".join("%s %d" % (k, v) for k, v in p["removed"].items()) or "nothing"
        parts.append("pass %d removed %s%s" % (n, what, (", put back %d of the figure" % p["put_back"]) if p["put_back"] else ""))
    if rep.get("hue_removed"):
        parts.append("%d more by the backdrop's hue, lighter or darker" % rep["hue_removed"])
    end = ("no backdrop left" if rep["clean"] else
           "BACKDROP MAY BE LEFT: the last pass allowed was still finding some" if rep.get("stopped_at_limit") else
           "BACKDROP MAY BE LEFT: %d pixels of its colour in %d spots (or the figure's own colour)" % (rep["left_pixels"], rep["left_spots"]))
    return "%s (pixels); %s" % ("; ".join(parts), end)

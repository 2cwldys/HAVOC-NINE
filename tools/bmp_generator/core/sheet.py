"""The main job: pictures of a character (AI made, any pose or art style, usually on one flat background colour and often
several views of the same character side by side) in, the character's texture sheet out.

    figures = find(rgb)                      every figure on the picture, cut off its background
    labels  = facing(figures)                front, back, left or right for each (a guess; the caller may say)
    sheet   = pack(figures, labels, size)    the views scaled to one height, standing on one line, packed into one picture
    files   = run(pictures, out, name)       the whole job: NAME_sheet.bmp (8 bit, 256 colours), .png, .json, NAME_check/

The background. The colours along the picture's edge are the backdrop (core/matte.py's model of it: a few flat colours and a
smooth gradient). Every region of backdrop-like colour that touches the edge is background, and so is a large enclosed gap of
it (between an arm and the body). What is left is split into figures: pieces that stand apart from each other, with the small
pieces next to a figure (a hair strand, a weapon, a dropped prop) joined to it and specks too small to be anything left out.
Each figure is then cut again in passes by what the backdrop round it measures (core/cutout.py), which says what is left.
The figure's outline is soft, and the backdrop's colour is taken back out of its edge pixels so no halo of it stays.

The layout. Each view is scaled so every figure is the same height, its feet on the same line, and the views go left to right
in the order front, left, back, right, then any other. The sheet is SIZE wide (64 to 1024; a GoldSrc model
takes 512 at most) and as tall as its rows, a multiple of 8, and the empty part of it is filled with the nearest figure colours so the picture has no hard edge to
bleed at a smaller mip level. --masked keeps the empty part transparent instead: palette index 255, for a model's masked
texture (the texture name then starts with "{").

The .json says where each view sits in the sheet ({"views": [{"label", "box": [x, y, w, h], "source": ..., "scale"}]}), so
the projection (core/generate.py, `make --sheet`) and other tools (the playermodel maker) can use the views as pictures of
the front, the side and the back.
numpy and Pillow only. ASCII only.
"""
from __future__ import annotations

import json
import os
from dataclasses import dataclass, field

import numpy as np
from PIL import Image

from core import imgops as I
from core import matte as MT
from core import output as OUT

WORK = 1024                 # the backdrop and the figures are found on a copy this big at most
SPECK = 0.0015              # a piece smaller than this share of the picture is noise
FLAT_EDGE = 4.0             # a backdrop whose edge is this smooth (roughness, 95th percentile) is flat, an image generator's
ROUGH_ALWAYS = 0.6          # on a flat backdrop, a pixel this close to its colour (share of the tolerance) is backdrop however rough
JOIN = 0.02                 # a piece this close (share of the picture's height) to a figure belongs to it
ANGLE = {"front": 0.0, "front-left": 45.0, "left": 90.0, "back-left": 135.0, "back": 180.0, "back-right": 225.0, "right": 270.0,
         "front-right": 315.0}
ORDER = tuple(sorted(ANGLE, key=lambda k: ANGLE[k]))


@dataclass
class Figure:
    rgb: np.ndarray                     # (h, w, 3) uint8, the backdrop's colour taken out of the edge
    alpha: np.ndarray                   # (h, w) float32 0..1
    box: tuple                          # (x, y, w, h) in the source picture
    source: str = ""
    notes: list = field(default_factory=list)
    matte: dict | None = None           # the cut-out's report (core/cutout.py): its passes, what each removed, what is left
    like: np.ndarray | None = None      # (h, w) bool: the pixels of the backdrop's own colour; None: not measured
    back: np.ndarray | None = None      # (h, w, 3): the backdrop's colour at every pixel; None: not measured


def _roughness(work: np.ndarray) -> np.ndarray:
    """The local spread of the colour (its standard deviation over about 5 pixels, summed over red, green and blue)."""
    out = np.zeros(work.shape[:2])
    for c in range(3):
        x = work[:, :, c]
        m = I.blur(x, 1.2)
        out += np.sqrt(np.maximum(I.blur(x * x, 1.2) - m * m, 0.0))
    return out


def _bg_mask(work: np.ndarray, log=print):
    """(background bool (h, w), distance to the backdrop (h, w), tolerance, the backdrop) at the working size."""
    h, w = work.shape[:2]
    bd, ncol, noise = MT._backdrop(work, log)
    yy, xx = np.mgrid[0:h, 0:w]
    rough = _roughness(work)
    eb = max(2, int(round(0.012 * max(h, w))))
    edge = np.zeros((h, w), dtype=bool)
    edge[:eb], edge[-eb:], edge[:, :eb], edge[:, -eb:] = True, True, True, True
    edge_rough = float(np.percentile(rough[edge], 95))
    # An image generator's backdrop is flat: almost no noise and no texture along the edge. Then the tolerance follows that
    # noise down and a pixel is backdrop only when it is as flat as the backdrop too, so cloth or armour as dark as it (a black
    # coat on black) keeps its weave, folds and seams and is not taken for backdrop. A noisy backdrop (a photo) keeps the
    # colour test alone: its own grain would read as a figure's texture.
    flat = edge_rough < FLAT_EDGE
    if flat:
        bd.tol = float(np.clip(2.5 * noise + 4.0, 6.0, 70.0))
    d = bd.distance(work.reshape(-1, 3), ((xx + 0.5) / w).reshape(-1), ((yy + 0.5) / h).reshape(-1)).reshape(h, w)
    flat_lim = edge_rough * 1.6 + 1.0
    cand = (d < bd.tol) & ((rough <= flat_lim) | (d < ROUGH_ALWAYS * bd.tol)) if flat else (d < bd.tol)
    lab, n = I.label(cand, 4)
    bg = np.zeros((h, w), dtype=bool)
    if n:
        is_bg = np.zeros(n + 1, dtype=bool)
        is_bg[I.touching_border(lab)] = True
        area = np.bincount(lab.reshape(-1), minlength=n + 1)
        dsum = np.bincount(lab.reshape(-1), weights=d.reshape(-1), minlength=n + 1)
        rsum = np.bincount(lab.reshape(-1), weights=rough.reshape(-1), minlength=n + 1)
        # a gap between the limbs is backdrop seen through: large, of the backdrop's colour and as flat as it
        gap = (area >= (0.0005 if flat else 0.001) * h * w) & (dsum / np.maximum(area, 1) < 0.5 * bd.tol)
        if flat:
            gap &= rsum / np.maximum(area, 1) < 0.6 * flat_lim
        is_bg |= gap
        is_bg[0] = False
        bg = is_bg[lab]
    return bg, d, bd.tol, bd


def find(rgb: np.ndarray, alpha: np.ndarray | None = None, source: str = "", log=print) -> list:
    """Every figure on the picture, left to right."""
    H, W = rgb.shape[:2]
    k = min(1.0, WORK / float(max(H, W)))
    w, h = max(8, int(round(W * k))), max(8, int(round(H * k)))
    work = np.asarray(Image.fromarray(rgb).resize((w, h), Image.BOX), dtype=np.float64) if k < 1.0 else rgb.astype(np.float64)
    if alpha is not None:
        a_w = I.resize(alpha.astype(np.float32), w, h, smooth=True) if k < 1.0 else alpha
        fg = a_w > 0.5
        d, tol, bd = None, None, None
    else:
        bg, d, tol, bd = _bg_mask(work, log)
        # a closing (grow then shrink by 2) joins a figure that a dark seam split; it only groups the pieces: each figure is cut
        # with the unclosed mask, so the backdrop it bridged stays out
        fg_raw = ~bg
        if fg_raw.any():
            # the whole picture in passes first: a vignette or a soft light taken for the figures would join them into one
            from core import cutout as CO
            whole = CO.refine(work.astype(np.uint8), fg_raw.astype(np.float32), passes=CO.WHOLE, least=0.1)
            if whole is not None:
                fg_raw = whole.alpha > 0.5
                bg = ~fg_raw
        fg = I.erode(I.dilate(fg_raw, 2), 2) | fg_raw
    lab, n = I.label(fg, 8)
    if n == 0:
        log("sheet: no figure found on %s" % (source or "the picture"))
        return []
    area = np.bincount(lab.reshape(-1), minlength=n + 1)
    area[0] = 0
    big = [i for i in range(1, n + 1) if area[i] >= SPECK * h * w]
    if not big:
        big = [int(np.argmax(area))]
    boxes = {}
    for i in big:
        ys, xs = np.nonzero(lab == i)
        boxes[i] = [xs.min(), ys.min(), xs.max() + 1, ys.max() + 1]
    # the largest pieces are figures; a smaller piece joins the figure whose box it touches or nearly touches
    gapp = JOIN * h
    order = sorted(big, key=lambda i: -area[i])
    figs = []
    for i in order:
        x0, y0, x1, y1 = boxes[i]
        home = None
        if figs and area[i] < 0.25 * area[order[0]]:
            for f in figs:
                fx0, fy0, fx1, fy1 = f["box"]
                if x0 < fx1 + gapp and x1 > fx0 - gapp and y0 < fy1 + gapp and y1 > fy0 - gapp:
                    home = f
                    break
        if home is None:
            figs.append({"ids": [i], "box": [x0, y0, x1, y1]})
        else:
            home["ids"].append(i)
            b = home["box"]
            home["box"] = [min(b[0], x0), min(b[1], y0), max(b[2], x1), max(b[3], y1)]
    # a figure much smaller than the largest is a stray prop, not a view: it stays out
    tallest = max(f["box"][3] - f["box"][1] for f in figs)
    figs = [f for f in figs if f["box"][3] - f["box"][1] >= 0.35 * tallest]
    out = []
    for f in figs:
        m = np.isin(lab, f["ids"])
        if alpha is None:
            m = I.fill_holes(m) & ~bg
        else:
            m = I.fill_holes(m)
        if alpha is not None:
            am = alpha * (I.resize(m.astype(np.float32), W, H, smooth=False) > 0.5) if k < 1.0 else alpha * m
        else:
            soft = np.clip((d - 0.5 * tol) / tol, 0.0, 1.0)
            band = I.dilate(m, 2) & ~I.erode(m, 2)
            mw = np.where(band, np.where(m, np.maximum(soft, 0.5), soft * I.dilate(m, 1)), m.astype(np.float64))
            am = I.resize(mw.astype(np.float32), W, H, smooth=True) if k < 1.0 else mw.astype(np.float32)
            am = np.clip(am, 0.0, 1.0)
        x0, y0, x1, y1 = [int(round(v / k)) for v in f["box"]]
        pad = max(2, int(0.01 * H))
        x0, y0, x1, y1 = max(0, x0 - pad), max(0, y0 - pad), min(W, x1 + pad), min(H, y1 + pad)
        a = am[y0:y1, x0:x1].astype(np.float32)
        c = rgb[y0:y1, x0:x1].astype(np.float64)
        if bd is not None:
            a, c = _edge_matte(a, c, bd, x0, y0, W, H)
        a[a < 0.05] = 0.0
        g = Figure(c.astype(np.uint8), a, (x0, y0, x1 - x0, y1 - y0), source)
        if alpha is None:
            # the cut-out again, in passes, by what the backdrop round this figure measures
            from core import cutout as CO
            again = CO.refine(rgb, a, g.box)
            if again is not None:
                g.rgb, g.alpha, g.like, g.back, g.matte = again.rgb, again.alpha, again.like, again.back, again.report
            else:
                g.matte = {"how": "once", "why": "its backdrop is not plain enough to measure"}
        else:
            g.matte = {"how": "once", "why": "the picture's own transparency was used"}
        out.append(g)
    out = reading_order(out)
    if alpha is None:
        from core import cutout as CO
        for n, g in enumerate(out, 1):
            log("matte: figure %d: %s" % (n, CO.describe(g.matte)))
    log("sheet: %d figure%s on %s" % (len(out), "" if len(out) == 1 else "s", source or "the picture"))
    return out


def _edge_matte(a: np.ndarray, c: np.ndarray, bd, x0: int, y0: int, W: int, H: int, apart: float = 10.0):
    """The figure's outline matted properly: in a band of a few pixels round it, each pixel's colour is taken as a blend of the
    figure's colour there (the nearest colour well inside the outline) and the backdrop's, c = a * F + (1 - a) * B, and its
    alpha is where c falls between the two (the projection of c - B on F - B). The backdrop's colour is then taken out of it.
    A ring of backdrop-coloured pixels round the figure (a dark backdrop's shadow line) so gets alpha 0, not a black outline;
    where figure and backdrop are too alike to tell (closer than `apart`) the alpha is left as it was. (a, c) for the crop."""
    h, w = a.shape
    inside = I.erode(a > 0.5, 3)
    band = I.dilate(a > 0.5, 2) & ~inside
    if not inside.any() or not band.any():
        return a, c
    yy, xx = np.mgrid[y0:y0 + h, x0:x0 + w]
    B = _back_colour(bd, c.reshape(-1, 3), ((xx + 0.5) / W).reshape(-1), ((yy + 0.5) / H).reshape(-1)).reshape(c.shape)
    F = I.push_pull(c * inside[..., None], inside.astype(np.float64))
    FB = F - B
    den = (FB * FB).sum(2)
    est = np.clip(((c - B) * FB).sum(2) / np.maximum(den, 1e-6), 0.0, 1.0)
    tell = band & (den > apart * apart)
    a2 = a.astype(np.float64).copy()
    a2[tell] = est[tell]
    a2[inside] = np.maximum(a2[inside], a[inside])
    aa = np.maximum(a2[..., None], 0.05)
    clean = np.clip((c - (1.0 - aa) * B) / aa, 0, 255)
    edge = band & (a2 > 0.05) & (a2 < 0.98)
    c2 = np.where(edge[..., None], clean, c)
    return a2.astype(np.float32), c2


def _back_colour(bd, rgb, x, y):
    """The backdrop colour each pixel is nearest to (one of its flat colours or its gradient's at that place)."""
    best = np.full(len(rgb), np.inf)
    col = np.zeros((len(rgb), 3))
    for c in bd.centres:
        dd = ((rgb - c) ** 2).sum(1)
        pick = dd < best
        best[pick], col[pick] = dd[pick], c
    if bd.coef is not None:
        pred = bd._basis(x, y) @ bd.coef
        dd = ((rgb - pred) ** 2).sum(1)
        pick = dd < best
        col[pick] = pred[pick]
    return col


def _measures(f):
    """(width over height, left-right symmetry of the outline 0..1, head detail, head lean) of one figure."""
    a = f.alpha > 0.5
    rows = np.nonzero(a.any(1))[0]
    cols = np.nonzero(a.any(0))[0]
    if not len(rows) or not len(cols):
        return 0.0, 0.0, 0.0, 0.0
    a = a[rows.min():rows.max() + 1, cols.min():cols.max() + 1]
    rgb = f.rgb[rows.min():rows.max() + 1, cols.min():cols.max() + 1]
    hgt, wid = a.shape
    width = a.sum(1).max() / float(hgt)
    sym = float((a & a[:, ::-1]).sum()) / max(1.0, float((a | a[:, ::-1]).sum()))
    head = slice(0, max(2, int(0.14 * hgt)))
    m = a[head]
    g = rgb[head].astype(np.float64).mean(2)
    gx = np.abs(np.diff(g, axis=1))
    detail = (gx * (m[:, 1:] & m[:, :-1])).sum() / max(1, m.sum())
    hx = np.nonzero(m.any(0))[0]
    # the head against the middle of the shoulders: where the head sits over the body, as a share of the body's width
    body = a[int(0.18 * hgt):int(0.45 * hgt)]
    bx = np.nonzero(body.any(0))[0] if body.any() else cols - cols.min()
    lean = (((hx.min() + hx.max()) / 2.0 - (bx.min() + bx.max()) / 2.0) / max(1.0, bx.max() - bx.min() + 1)) if len(hx) and len(bx) else 0.0
    return width, sym, detail, lean


def facing(figs: list) -> list:
    """A guess at each figure's side, from its outline and its head (_measures):

      * a figure much narrower than the widest is a profile: "left" when the head sits toward the picture's left of the
        shoulders (the face looks that way, as `make --left` means it), else "right";
      * of the others, the heads with the most detail (a face: eyes, brows, mouth) face the viewer, the rest turn away;
      * in each of those two groups the widest figure is straight on (front, back) and a narrower one a three quarter view;
      * a three quarter view turns the way the sheet's profile does (a turnaround turns one way), else the way its head leans:
        front-left / front-right, and from behind back-left / back-right for the same side shown.

    It is a guess: an image generator lays its views out in many ways. The caller can always say instead (--views)."""
    if not figs:
        return []
    ms = [_measures(f) for f in figs]
    widest = max(m[0] for m in ms)
    profile = [len(figs) > 1 and m[0] < 0.62 * widest for m in ms]
    labels = [None] * len(figs)
    looks = []
    for i, (w, sym, det, lean) in enumerate(ms):
        if profile[i]:
            labels[i] = "left" if lean < 0 else "right"
            looks.append(labels[i])
    turn = max(set(looks), key=looks.count) if looks else None
    rest = [i for i in range(len(figs)) if not profile[i]]
    if rest:
        dets = [ms[i][2] for i in rest]
        cut = (max(dets) + min(dets)) / 2.0 if len(rest) > 1 else min(dets) - 1.0
        for group, word in (([i for i in rest if ms[i][2] >= cut], "front"), ([i for i in rest if ms[i][2] < cut], "back")):
            if not group:
                continue
            straight = max(group, key=lambda i: ms[i][0])
            for i in group:
                if i == straight or ms[i][0] >= 0.97 * ms[straight][0]:
                    labels[i] = word
                else:
                    side = turn or ("left" if ms[i][3] < 0 else "right")
                    labels[i] = "%s-%s" % (word, side)
    # two straight-on views cannot both be the front: the one with less detail in its head is the back
    fronts = [i for i, l in enumerate(labels) if l == "front"]
    if len(fronts) > 1 and "back" not in labels:
        keep = max(fronts, key=lambda i: ms[i][2])
        for i in fronts:
            if i != keep:
                labels[i] = "back"
    seen = {}
    for i, l in enumerate(labels):
        seen[l] = seen.get(l, 0) + 1
        if seen[l] > 1:
            labels[i] = "%s%d" % (l, seen[l])
    return labels


def reading_order(figs: list) -> list:
    """The figures in reading order: rows top to bottom (a figure whose middle is under the row's figures starts a new row),
    left to right in each."""
    if not figs:
        return figs
    mid = lambda f: f.box[1] + f.box[3] / 2.0  # noqa: E731
    order = sorted(figs, key=mid)
    rows, cur = [], [order[0]]
    for f in order[1:]:
        if f.box[1] > max(g.box[1] + 0.5 * g.box[3] for g in cur):
            rows.append(cur)
            cur = [f]
        else:
            cur.append(f)
    rows.append(cur)
    return [f for r in rows for f in sorted(r, key=lambda g: g.box[0])]


def _pow2(n: int, lo: int = 64, hi: int = 1024) -> int:
    p = lo
    while p < n and p < hi:
        p *= 2
    return p


def pack(figs: list, labels: list, size: int = 512, masked: bool = False, log=print):
    """(rgb (S, S2, 3) uint8, alpha (S, S2) float32, layout dict). The views stand side by side at one height."""
    order = sorted(range(len(figs)), key=lambda i: (ORDER.index(labels[i].rstrip("0123456789")) if labels[i].rstrip("0123456789") in ORDER
                                                     else len(ORDER), i))
    size = int(size)
    margin = max(2, size // 128)
    # one row while it fits, else as many rows as needed, the views as tall as the rows allow
    hts = [figs[i].alpha.shape[0] for i in order]
    wds = [figs[i].alpha.shape[1] for i in order]
    best = None
    for rows in range(1, len(order) + 1):
        per = int(np.ceil(len(order) / rows))
        row_h = (size - margin * (rows + 1)) / rows
        # every view scaled to row_h; the widest row must fit the width
        widths = []
        for r in range(rows):
            idx = list(range(r * per, min(len(order), (r + 1) * per)))
            widths.append(sum(wds[j] * row_h / hts[j] for j in idx) + margin * (len(idx) + 1))
        if max(widths) > size:
            row_h *= size / max(widths)
        if best is None or row_h > best[1]:
            best = (rows, row_h, per)
    rows, row_h, per = best
    row_h = max(8, int(row_h))
    W = H = size
    rgb = np.zeros((H, W, 3), dtype=np.float64)
    alpha = np.zeros((H, W), dtype=np.float32)
    views = []
    for r in range(rows):
        idx = list(range(r * per, min(len(order), (r + 1) * per)))
        x = margin
        y = margin + r * (row_h + margin)
        for j in idx:
            f = figs[order[j]]
            s = row_h / f.alpha.shape[0]
            nw, nh = max(1, int(round(f.alpha.shape[1] * s))), row_h
            c = np.asarray(Image.fromarray(f.rgb).resize((nw, nh), Image.LANCZOS), dtype=np.float64)
            a = np.clip(I.resize(f.alpha, nw, nh, smooth=True), 0, 1)
            nw = min(nw, W - x)
            rgb[y:y + nh, x:x + nw] = c[:, :nw] * a[:, :nw, None] + rgb[y:y + nh, x:x + nw] * (1 - a[:, :nw, None])
            alpha[y:y + nh, x:x + nw] = np.maximum(alpha[y:y + nh, x:x + nw], a[:, :nw])
            views.append({"label": labels[order[j]], "box": [int(x), int(y), int(nw), int(nh)], "source": f.source,
                          "source_box": [int(v) for v in f.box], "scale": float(s),
                          "angle": ANGLE.get(labels[order[j]].rstrip("0123456789"))})
            x += nw + margin
    # the empty part: the nearest figure colours, so a smaller mip level or a filter never pulls in a hard edge
    # rgb holds each view laid over black (colour times alpha); a pixel's own colour is rgb / alpha
    known = alpha > 0.5
    if known.any():
        own = rgb / np.maximum(alpha[..., None], 1e-3)
        filled = I.push_pull(own * known[..., None], known.astype(np.float64))
        rgb = rgb + (1.0 - alpha[..., None]) * filled
    # a GoldSrc model texture need not be square, only a multiple of 8 on each side: the sheet is cut to the height its rows use
    used = max(v["box"][1] + v["box"][3] for v in views) + margin if views else H
    H2 = min(H, max(16, int(np.ceil(used / 8.0)) * 8))
    rgb, alpha = rgb[:H2], alpha[:H2]
    layout = {"format": 1, "size": [W, H2], "masked": bool(masked), "views": views}
    return np.clip(rgb, 0, 255).astype(np.uint8), alpha, layout


def run(pictures: list, out_dir: str, name: str = "character", size: int = 512, views: list | None = None, masked: bool = False,
        dither: bool = False, check: bool = True, log=print) -> dict:
    """pictures: paths (or (path, rgb, alpha)). views: the labels left to right over all figures, or None to guess."""
    figs = []
    for p in pictures:
        img = Image.open(p)
        rgb, alpha = MT.split_alpha(img)
        figs += find(rgb, alpha, os.path.basename(p), log)
    if not figs:
        raise ValueError("no figure was found on the picture%s" % ("s" if len(pictures) > 1 else ""))
    labels = list(views) if views else facing(figs)
    if len(labels) != len(figs):
        raise ValueError("%d figures were found but %d views were named (%s)" % (len(figs), len(labels), ", ".join(labels)))
    # a figure named "skip" is left out of the sheet (a stray prop, a view not wanted)
    keep = [i for i, l in enumerate(labels) if l != "skip"]
    if not keep:
        raise ValueError("every figure was left out")
    figs, labels = [figs[i] for i in keep], [labels[i] for i in keep]
    log("sheet: views %s" % ", ".join(labels))
    rgb, alpha, layout = pack(figs, labels, size, masked, log)
    os.makedirs(out_dir, exist_ok=True)
    base = OUT.safe_name(name)
    stem = ("{" + base) if masked else base
    files = {}
    if masked:
        clear = alpha < 0.5
        idx, pal = OUT.quantize(rgb, 255, dither, None)
        idx = np.where(clear, 255, idx).astype(np.uint8)
        full = np.zeros((256, 3), np.uint8)
        full[:255] = pal
        full[255] = (0, 0, 255)
        idx_pal = (idx, full)
    else:
        idx_pal = OUT.quantize(rgb, 256, dither, None)
    for p in pictures:
        if os.path.abspath(os.path.join(out_dir, stem + "_sheet.bmp")).lower() == os.path.abspath(p).lower():
            raise ValueError("the output would write over an input picture: %s" % p)
    fb = os.path.join(out_dir, stem + "_sheet.bmp")
    open(fb, "wb").write(OUT.bmp_bytes(*idx_pal))
    files["bmp"] = fb
    fp = os.path.join(out_dir, base + "_sheet.png")
    Image.fromarray(np.dstack([rgb, (alpha * 255).astype(np.uint8)])).save(fp)
    files["png"] = fp
    layout["bmp"], layout["png"] = os.path.basename(fb), os.path.basename(fp)
    fj = os.path.join(out_dir, base + "_sheet.json")
    json.dump(layout, open(fj, "w"), indent=1)
    files["json"] = fj
    if check:
        cdir = os.path.join(out_dir, base + "_check")
        os.makedirs(cdir, exist_ok=True)
        for i, (f, l) in enumerate(zip(figs, labels)):
            g = np.full(f.rgb.shape, (255, 0, 255), np.float64)
            a = f.alpha[..., None]
            Image.fromarray((f.rgb * a + g * (1 - a)).astype(np.uint8)).save(os.path.join(cdir, "figure_%d_%s.png" % (i, l)))
        files["check"] = cdir
    log("sheet: %s (%dx%d, %d views)" % (fb, layout["size"][0], layout["size"][1], len(layout["views"])))
    return {"files": files, "layout": layout, "labels": labels}


def pictures_from_sheet(path_json: str):
    """The sheet's views as pictures for the projection: [(angle, rgb, alpha, label)] (views with no known side are left out)."""
    lay = json.load(open(path_json))
    png = os.path.join(os.path.dirname(path_json), lay["png"])
    rgba = np.asarray(Image.open(png).convert("RGBA"))
    out = []
    for v in lay["views"]:
        if v.get("angle") is None:
            continue
        x, y, w, h = v["box"]
        part = rgba[y:y + h, x:x + w]
        out.append((float(v["angle"]), np.ascontiguousarray(part[..., :3]), part[..., 3].astype(np.float32) / 255.0, v["label"]))
    return out

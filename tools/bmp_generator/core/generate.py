"""The whole job: pictures (each with its matte and fit) in, one full colour picture per texture slot out.

  1. each picture's light is evened out (optional, on by default),
  2. every texel's fragments are projected into every picture and blended by weight,
  3. the texels no picture sees well are filled: mirrored when asked and possible, else the model's own picture with its colours
     shifted toward the projected neighbours of like own colour ("own", the default when the slot has a picture of its own), else spread across the
     surface from the seen texels ("surface"); a texel seen only a little is a blend of the two,
  4. the UV islands are grown outward a few texels so filtering in the game never reaches the background; past that a mesh's
     picture is filled smoothly and an .mdl's keeps its own texels (other body variants may use them).
ASCII only.
"""
from __future__ import annotations

from dataclasses import dataclass, field

import numpy as np

from core import fill as FL
from core import imgops as I
from core import light as L
from core import project as PR

SEEN = 0.04          # a texel whose weight per fragment is at least this counts as seen
FULL = 0.25          # from this weight on a texel takes the pictures' colour alone; below it the fill joins in


@dataclass
class Options:
    fill: str = "auto"            # auto, own, surface, mirror, character (mirror, else surface: never the model's own picture)
    even_light: bool = True
    pad: int = -1                 # texels to grow the islands by; -1 = by the picture's size
    depth_px: int = 1024


@dataclass
class Picture:
    name: str
    rgb: np.ndarray               # (H, W, 3) uint8
    matte: np.ndarray             # (H, W) float32
    fit: object                   # core.fit.Fit


@dataclass
class TexOut:
    slot: int
    rgb: np.ndarray               # (h, w, 3) uint8, the full colour result
    source: np.ndarray            # (h, w) int8: 0 not on the model, 1 seen, 2 mirrored, 3 filled
    weight: np.ndarray            # (h, w) float32 weight per fragment
    stats: dict = field(default_factory=dict)


@dataclass
class Result:
    textures: list
    evened: list                  # the pictures as projected (after the light was evened)
    notes: list


def inner_matte(matte: np.ndarray) -> np.ndarray:
    """The matte with its edge pulled in and softened: a sample read right at the character's outline blends in the backdrop (a
    dark coat on a light backdrop comes out streaked), so the outline's last pixels get no weight. The margin is 3 pixels, or
    0.6% of the character's height in the picture when that is more (a fit a fraction of a percent off moves the top of a big
    figure by a pixel or two)."""
    ys = np.nonzero((matte > 0.5).any(axis=1))[0]
    px = max(3, int(round(0.006 * (ys.max() - ys.min() + 1)))) if len(ys) else 3
    core = I.erode(matte > 0.5, px)
    return np.minimum(matte, np.clip(I.blur(core.astype(np.float64), 0.7), 0.0, 1.0)).astype(np.float32)


def own_shift(fr, own, fcol, W, fseen, rest, lo, hi, groups: int = 6):
    """The colour shift for unseen fragments that keep the model's own texture: the difference between what the pictures show and
    the own texture, spread across the model from the nearest seen points. It is spread per group of like own colours, so cloth
    takes its shift from cloth and not from a hand or a strap that happens to be closer."""
    oc = own[fr.texel]
    off = fcol - oc
    pick = np.nonzero(fseen | rest)[0]
    sample = oc[pick[np.linspace(0, len(pick) - 1, min(len(pick), 6000)).astype(np.int64)]]
    cen, _ = I.kmeans(sample, groups, iters=8)
    lab = np.argmin(((oc[:, None, :] - cen[None]) ** 2).sum(axis=2), axis=1)
    out = np.zeros((int(rest.sum()), 3))
    ridx = np.nonzero(rest)[0]
    done = np.zeros(len(ridx), dtype=bool)
    for j in range(len(cen)):
        sj = fseen & (lab == j)
        rj = lab[ridx] == j
        if sj.sum() < 20 or not rj.any():
            continue
        out[rj] = FL.surface_fill(fr.P[sj], off[sj], W[sj], fr.P[ridx[rj]], lo, hi)
        done |= rj
    if (~done).any():
        out[~done] = FL.surface_fill(fr.P[fseen], off[fseen], W[fseen], fr.P[ridx[~done]], lo, hi)
    return out


def default_fill(slot) -> str:
    return "own" if slot.own is not None else "surface"


def run(sub, pictures: list, opt: Options | None = None, log=print, progress=None) -> Result:
    opt = opt or Options()
    notes = []
    evened = []
    for p in pictures:
        if opt.even_light:
            e, g = L.even(p.rgb, p.matte)
            log("light: %s evened (gain %.2f to %.2f)" % (p.name, float(g[p.matte > 0.5].min()) if (p.matte > 0.5).any() else 1.0,
                                                          float(g[p.matte > 0.5].max()) if (p.matte > 0.5).any() else 1.0))
            evened.append(e)
        else:
            evened.append(p.rgb)
    depths = []
    inner = []
    for p in pictures:
        depths.append(PR.depth_map(sub, p.fit.angle, opt.depth_px))
        inner.append(inner_matte(p.matte))
    allP = sub.pos.reshape(-1, 3).astype(np.float64)
    lo, hi = allP.min(axis=0), allP.max(axis=0)
    mid_x = float(np.median(allP[:, 0]))
    outs = []
    todo = [i for i, s in enumerate(sub.slots) if s.generate]
    for n_done, si in enumerate(todo):
        s = sub.slots[si]
        fr = PR.fragments(sub, si)
        nf = len(fr.tid)
        ntex = s.width * s.height
        C = np.zeros((nf, 3))
        W = np.zeros(nf)
        for p, e, dm, mi in zip(pictures, evened, depths, inner):
            c, w = PR.project(fr, dm, p.fit, e, mi, sub.height)
            C += c * w[:, None]
            W += w
        cnt = fr.count
        covered = cnt > 0
        Wt = np.bincount(fr.texel, weights=W, minlength=ntex)
        Ct = np.stack([np.bincount(fr.texel, weights=C[:, k], minlength=ntex) for k in range(3)], axis=1)
        per = np.where(covered, Wt / np.maximum(cnt, 1), 0.0)
        seen_t = covered & (per >= SEEN)
        # the colour each fragment would have from the pictures alone
        fcol = C / np.maximum(W, 1e-12)[:, None]
        fseen = W > 1e-6
        mode = opt.fill if opt.fill != "auto" else default_fill(s)
        # "character": mirrored where the other side was seen, else spread from the character's own seen colours; the model's
        # own picture is never kept (a stock model's coat must not show through the character's)
        base_mode = "surface" if mode == "character" else (mode if mode in ("own", "surface") else default_fill(s))
        if base_mode == "own" and s.own is None:
            base_mode = "surface"
        blend_t = covered & (per < FULL)
        need = blend_t[fr.texel]                 # fragments of texels that want a fill value
        Fv = np.zeros((nf, 3))
        mirrored_f = np.zeros(nf, dtype=bool)
        if need.any() and fseen.any():
            if mode in ("mirror", "character"):
                mc, found = FL.mirror_fill(fr.P[fseen], fcol[fseen], W[fseen], fr.P[need], lo, hi, mid_x)
                idx = np.nonzero(need)[0]
                Fv[idx[found]] = mc[found]
                mirrored_f[idx[found]] = True
            rest = need & ~mirrored_f
            if rest.any():
                if base_mode == "own":
                    own = s.own.reshape(-1, 3).astype(np.float64)
                    Fv[rest] = np.clip(own[fr.texel[rest]] + own_shift(fr, own, fcol, W, fseen, rest, lo, hi), 0, 255)
                else:
                    Fv[rest] = FL.surface_fill(fr.P[fseen], fcol[fseen], W[fseen], fr.P[rest], lo, hi)
        elif need.any():
            if s.own is not None:
                Fv[need] = s.own.reshape(-1, 3)[fr.texel[need]]
            else:
                Fv[need] = 128.0
            notes.append("%s: no picture sees any of it" % s.name)
        # per texel: the projected colour blended with the fill where it is seen only a little
        w0 = np.where(blend_t, SEEN * cnt, 0.0)
        Ft = np.stack([np.bincount(fr.texel, weights=Fv[:, k], minlength=ntex) for k in range(3)], axis=1) / np.maximum(cnt, 1)[:, None]
        final = (Ct + w0[:, None] * Ft) / np.maximum(Wt + w0, 1e-12)[:, None]
        mir_t = np.bincount(fr.texel, weights=mirrored_f.astype(np.float64), minlength=ntex) >= np.maximum(cnt, 1) * 0.5
        source = np.zeros(ntex, dtype=np.int8)
        source[covered] = 3
        source[covered & mir_t & ~seen_t] = 2
        source[seen_t] = 1
        img = np.zeros((ntex, 3))
        img[covered] = final[covered]
        img = img.reshape(s.height, s.width, 3)
        known = covered.reshape(s.height, s.width)
        clear = s.clear if (s.masked and s.clear is not None) else None
        if clear is not None:
            known = known & ~clear
        pad = opt.pad if opt.pad >= 0 else max(2, max(s.width, s.height) // 64)
        allowed = None if s.other_use is None else ~s.other_use
        img, grown = I.grow(img, known, pad, allowed)
        if sub.kind == "mdl" and s.own is not None:
            img = np.where(grown[:, :, None], img, s.own.astype(np.float64))
        else:
            img = FL.fill_flat(img, grown)
        if clear is not None and s.own is not None:
            img[clear] = s.own[clear]
        ncov = max(1, int(covered.sum()))
        st = {"texels": int(ntex), "covered": int(covered.sum()), "seen": float(seen_t.sum()) / ncov,
              "mirrored": float((source == 2).sum()) / ncov, "filled": float((source == 3).sum()) / ncov, "fill": mode,
              "rest": base_mode, "fragments": nf}
        log("%s (%dx%d): seen %.1f%%, mirrored %.1f%%, filled %.1f%% (%s) of the %d texels the model uses"
            % (s.name, s.width, s.height, 100 * st["seen"], 100 * st["mirrored"], 100 * st["filled"], base_mode, st["covered"]))
        outs.append(TexOut(si, I.to_uint8(img), source.reshape(s.height, s.width),
                           per.reshape(s.height, s.width).astype(np.float32), st))
        if progress:
            progress(n_done + 1, len(todo))
    return Result(outs, evened, notes)

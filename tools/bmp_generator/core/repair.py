"""The self-repair of the fit: after every picture is fitted, other fits are tried and each is kept only when the outlines meet
better, by at least MIN_GAIN of the score. The fits are cheap and the textures are made once, after the repair, from the fits it
kept; a try that makes anything worse is thrown away, so the repair can only leave the fits as good as it found them or better.

The score (lower is better), averaged over the pictures:

    (1 - overlap of the fitted model's outline with the picture's matte) + 2 x (1 - the same overlap in the head band)

where the head band is the top HEAD_BAND of the figure in the picture (from the matte's top down), and the overlap is the
intersection over the union, measured at the fit's middle size (640 pixels at most).

The tries, in order:
  1. the next best poses of the pose match (an .mdl whose pose was matched to the first picture), each fitted anew;
  2. the bend the other way: off when it is on (a bend that pulls the outline the wrong way), never on when it was turned off by
     hand;
  3. head landmarks: points found on both outlines (the top of the head, the chin where the head narrows to the neck, and
     the head's left and right edge at the temples, TEMPLE of the way from the top to the chin) paired, so the bend pulls the model's head onto the picture's (heads differ in
     size and shape more than anything else between a picture and a model); first all four, then without the chin.
ASCII only.
"""
from __future__ import annotations

import time

import numpy as np

from core import fit as F

MIN_GAIN = 0.01          # a try must lower the score by at least this share of it to be kept
HEAD_BAND = 0.16         # the top share of the figure that is the head band
HEAD_SURE = 0.11         # the top share of the figure that is the head on any figure (its widest row is looked for there)
TEMPLE = 0.4             # temple height: this share of the head's height (top to chin) below its top
POSES = 3                # the pose match's best this many are tried
ARMS_GAIN = 0.03         # the arms' turn is kept when the views agree on the colours at least this much better ...
ARMS_SLACK = 0.03        # ... and the outline score gets no more than this much worse


class Picture:
    """One picture's matte at the fit's middle size, with the rows of its head band."""

    def __init__(self, matte: np.ndarray, angle: float):
        self.matte = matte
        self.angle = angle
        self.box = F.matte_box(matte)
        self.lev = F._Level(matte, 640, self.box)
        top, bottom = (self.box[1], self.box[3]) if self.box else (0.0, float(matte.shape[0]))
        self.cut = int(round((top + HEAD_BAND * (bottom - top)) / self.lev.fy))


def picture_score(pos_tris: np.ndarray, pic: Picture, fit) -> tuple:
    """(score, overlap of the whole outline, overlap in the head band) of one fit."""
    lev = pic.lev
    sil = F.silhouette(pos_tris, fit, lev.w, lev.h, 1.0 / lev.fx).astype(np.float64)
    whole = F.iou(sil, lev.m)
    c = max(1, min(lev.h, pic.cut))
    head = F.iou(sil[:c], lev.m[:c])
    return (1.0 - whole) + 2.0 * (1.0 - head), whole, head


def score(pos_tris: np.ndarray, pics: list, fits: list) -> dict:
    rows = [picture_score(pos_tris, p, f) for p, f in zip(pics, fits)]
    return {"score": float(np.mean([r[0] for r in rows])) if rows else 0.0,
            "overlap": [round(float(r[1]), 4) for r in rows], "head": [round(float(r[2]), 4) for r in rows]}


# ---- head landmarks ---------------------------------------------------------------------------------------------------------
def _run_at(mask: np.ndarray, y: int, cx: float):
    """The run of mask pixels on row y that holds column cx (or the nearest run): (first, last) columns, or None."""
    cols = np.nonzero(mask[y])[0]
    if not len(cols):
        return None
    cut = np.nonzero(np.diff(cols) > 1)[0]
    starts = np.concatenate([[cols[0]], cols[cut + 1]])
    ends = np.concatenate([cols[cut], [cols[-1]]])
    inside = (starts <= cx) & (ends >= cx)
    k = int(np.argmax(inside)) if inside.any() else int(np.argmin(np.minimum(np.abs(starts - cx), np.abs(ends - cx))))
    return int(starts[k]), int(ends[k])


def head_points(mask: np.ndarray, fx: float, fy: float) -> dict | None:
    """Points of the head's outline in a mask (rows down, the figure standing), in full picture coordinates: top, chin (where the
    head narrows to the neck) and left and right (the head's edges at the temples, TEMPLE of the way from the top to the chin). Each is found from the head's
    own shape, so a bigger or smaller head gives the same points of it. None when no head stands out from the shoulders."""
    rows = np.nonzero(mask.any(axis=1))[0]
    if len(rows) < 24:
        return None
    r0, r1 = int(rows[0]), int(rows[-1])
    if r0 <= 0:
        return None                  # the head is cut off by the picture's top edge
    H = r1 - r0 + 1
    band = mask[r0:r0 + max(2, int(0.012 * H))]
    xs = np.nonzero(band.any(axis=0))[0]
    if not len(xs):
        return None
    cx = float(np.median(xs))
    ys, runs = [], []
    for y in range(r0, min(r1, r0 + int(0.3 * H)) + 1):
        r = _run_at(mask, y, cx)
        if r is None:
            break
        ys.append(y)
        runs.append(r)
    if len(ys) < 8:
        return None
    ws = np.array([b - a + 1 for a, b in runs], dtype=np.float64)
    early = max(2, int(HEAD_SURE * H))
    hw = float(ws[:early].max())
    end = len(ws)
    for i in range(int(np.argmax(ws[:early])), len(ws)):
        if ws[i] > 1.6 * hw:
            end = i
            break
    ws, ys, runs = ws[:end], ys[:end], runs[:end]
    j = int(np.argmax(ws[:early]))
    below = ws[j:]
    if len(below) < 4:
        return None
    neck = float(below.min())
    if hw - neck < 0.12 * hw:
        return None
    k = j + int(np.argmax(below <= neck + 0.3 * (hw - neck)))
    # the sides of a head run nearly straight down for a while, so its widest row says little about height: the temples are
    # taken at a share of the head's own height, from the top to the chin (both found sharply)
    w = min(k, max(0, int(round(TEMPLE * k))))
    a, b = runs[w]
    ca, cb = runs[k]
    return {"top": ((cx + 0.5) * fx, r0 * fy), "left": (a * fx, (ys[w] + 0.5) * fy), "right": ((b + 1) * fx, (ys[w] + 0.5) * fy),
            "chin": (0.5 * (ca + cb + 1) * fx, (ys[k] + 0.5) * fy)}


def head_landmarks(pos_tris: np.ndarray, pic: Picture, rigid, chin: bool = True) -> list:
    """Landmark pairs [(picture x, y, model x, y, z)] that pull the model's head outline onto the picture's, found on the matte
    and on the model's outline as the similarity puts it (no bend)."""
    lev = pic.lev
    mine = head_points(lev.m > 0.5, lev.fx, lev.fy)
    sil = F.silhouette(pos_tris, rigid, lev.w, lev.h, 1.0 / lev.fx, with_warp=False)
    model = head_points(sil, lev.fx, lev.fx)
    if mine is None or model is None:
        return []
    r, u, _ = F.view_axes(rigid.angle)
    out = []
    for k in ("top", "left", "right", "chin"):
        if k == "chin" and not chin:
            continue
        if k not in mine or k not in model:
            continue
        X, Y = model[k]
        x, y = rigid.sim_inverse(np.array([X]), np.array([Y]))
        P = float(x[0]) * r + float(y[0]) * u
        out.append((float(mine[k][0]), float(mine[k][1]), float(P[0]), float(P[1]), float(P[2])))
    return out


# ---- the repair ------------------------------------------------------------------------------------------------------------
def run(sub, mattes: list, angles: list, fits: list, bend: bool = True, alternatives=(), log=print, bend_by_hand: bool = False,
        pose: str = "auto", pictures=None) -> dict:
    """Tries other fits and keeps what makes the outlines meet better. pose: the pose the model was loaded in (as core.model.load
    takes it); alternatives: [(pose, label, subject or a function that loads it)] for the next best poses. bend_by_hand: the bend
    was turned off by hand, so no try turns it on.

    Returns {"sub", "fits", "pose", "bend", "score_before", "score", "tried": [(name, score, kept)], "kept": [names]}."""
    t0 = time.time()
    quiet = lambda m: None  # noqa: E731
    pics = [Picture(m, a) for m, a in zip(mattes, angles)]
    cur = {"sub": sub, "fits": list(fits), "pose": pose, "bend": bool(bend)}
    best = score(sub.preview[0], pics, cur["fits"])
    first = best["score"]
    tried, kept = [], []
    log("self-repair: the fit scores %.4f (outline overlap %s, head %s)"
        % (first, ", ".join("%.3f" % v for v in best["overlap"]), ", ".join("%.3f" % v for v in best["head"])))

    def attempt(name, make, judge=None):
        nonlocal cur, best
        t = time.time()
        try:
            cand = make()
        except Exception as e:  # noqa: BLE001  a try that fails is left out, the fits stay as they were
            log("self-repair: %s failed (%s); left out" % (name, e))
            return False
        if cand is None:
            return False
        r = score(cand["sub"].preview[0], pics, cand["fits"])
        gain = (best["score"] - r["score"]) / max(best["score"], 1e-9)
        ok = judge(best, r, cand) if judge else gain >= MIN_GAIN
        tried.append((name, round(r["score"], 4), ok))
        log("self-repair: %s -- %s (score %.4f to %.4f, head %s, %.1f s)"
            % (name, "better, kept" if ok else "not better, thrown out", best["score"], r["score"],
               ", ".join("%.3f" % v for v in r["head"]), time.time() - t))
        if ok:
            cur, best = cand, r
            kept.append(name)
        return ok

    # 1. the next best poses
    for pose, label, s in list(alternatives)[:POSES - 1]:
        def other(pose=pose, s=s):
            ss = s() if callable(s) else s
            fs = [F.auto_fit(ss.preview[0], m, a, bend=cur["bend"], log=quiet) for m, a in zip(mattes, angles)]
            return {"sub": ss, "fits": fs, "pose": pose, "bend": cur["bend"]}
        attempt("the pose %s" % label, other)

    # 2. the arms of an .mdl turned to stand as the pictures' arms do (core/armpose.py). With the pictures' colours the turn is
    # chosen and judged by how well the views agree on the colours (a hand on a sleeve's trim disagrees), and kept when they
    # agree at least ARMS_GAIN better while the outline score gets no more than ARMS_SLACK worse; without them, by the outlines.
    if getattr(cur["sub"], "kind", "") == "mdl":
        from core import armpose as AP
        from core import generate as G
        items = None
        if pictures is not None:
            inner = [G.inner_matte(m) for m in mattes]

        def arms():
            nonlocal items
            poser = AP.ArmPoser(cur["sub"])
            if pictures is not None:
                items = [(rgb, mi, f) for rgb, mi, f in zip(pictures, inner, cur["fits"])]
                params, before, after = AP.search_colour(poser, items, mattes, cur["fits"], log)
                if after >= before * (1.0 - ARMS_GAIN):
                    return None
            else:
                params, before, after = AP.search(poser, mattes, cur["fits"], quiet)
                if after <= before + 1e-3:
                    return None
            ss = poser.subject(params)
            P = ss.preview[0]
            fs = [F.fit_bend(P, m, f.copy_rigid(), f.landmarks, quiet) if cur["bend"] else f.copy_rigid()
                  for m, f in zip(mattes, cur["fits"])]
            return {**cur, "sub": ss, "fits": fs}

        def by_colour(b, r, cand):
            before = AP.agreement(cur["sub"], items)
            after = AP.agreement(cand["sub"], [(rgb, mi, f) for (rgb, mi, _), f in zip(items, cand["fits"])])
            log("self-repair: the views disagree on the colours %.1f before the arms were turned, %.1f after" % (before, after))
            return after < before * (1.0 - ARMS_GAIN) and r["score"] <= b["score"] * (1.0 + ARMS_SLACK)

        attempt("the arms turned to the pictures' arms", arms, by_colour if pictures is not None else None)

    # 3. the bend the other way
    if cur["bend"]:
        attempt("the fit without the bend", lambda: {**cur, "fits": [f.copy_rigid() for f in cur["fits"]], "bend": False})
    elif bend_by_hand:
        log("self-repair: the bend was turned off by hand, so it stays off (and no head landmarks are tried)")
    else:
        def with_bend():
            P = cur["sub"].preview[0]
            return {**cur, "fits": [F.fit_bend(P, m, f.copy_rigid(), f.landmarks, quiet) for m, f in zip(mattes, cur["fits"])], "bend": True}
        attempt("the fit with the bend", with_bend)

    # 4. head landmarks
    if not bend_by_hand:
        for chin, name in ((True, "head landmarks (top, temples, chin)"), (False, "head landmarks (top, temples)")):
            def heads(chin=chin):
                P = cur["sub"].preview[0]
                fs, n = [], 0
                for m, p, f in zip(mattes, pics, cur["fits"]):
                    rigid = f.copy_rigid()
                    lm = head_landmarks(P, p, rigid, chin)
                    if not lm:
                        fs.append(f)
                        continue
                    n += 1
                    fs.append(F.fit_bend(P, m, rigid, list(f.landmarks) + lm, quiet))
                return {**cur, "fits": fs, "bend": True} if n else None
            if attempt(name, heads):
                break

    log("self-repair: %s in %.1f s; the fit scores %.4f (was %.4f)"
        % ("kept " + ", ".join(kept) if kept else "nothing made it better", time.time() - t0, best["score"], first))
    return {**cur, "score_before": first, "score": best["score"], "overlap": best["overlap"], "head": best["head"],
            "tried": tried, "kept": kept}

"""Something worn on the back: a tank, a pack. The carving sees it from the side (how far it stands out) and from behind (all of the
back is behind it), so it comes out as a hump as wide as the back. Here

    * a side picture's outline that stands out behind the back's own line over a stretch of the trunk is found (find());
    * its width comes from the back picture: the two upright edges of colour that part it best from the back beside them;
    * the hump is cut to that width, round when the thing is about as deep as it is wide (cut()), where no picture's outline is lost;
    * its points are a part of their own ("worn" in the part outlines) and hang on the upper spine, all on the one bone (parts()).

Nothing is added: only what the pictures leave open is taken away. No thing found, or no clear edges behind: the carving stays as it is.
ASCII only.
"""
from __future__ import annotations

import math

import numpy as np

from mg import carve as C

OUT_LEAST = 0.03       # it stands out behind the back's line by this share of the height somewhere ...
OUT_FROM = 0.012       # ... and by this much wherever it is ...
TALL_LEAST = 0.08      # ... over at least this much of the height
BAND = (0.40, 0.90)    # where on the body it is looked for
BULGE = 0.03           # a back is no straight line from the hips to the neck: its shoulder blades lie this much of the height behind it
STEEP = 0.02           # its ends: the outline steps out by this share of the height ...
STEEP_OVER = 0.025     # ... within this much of the height (a back or a coat bends slower)
WIDE = (0.03, 0.26)    # its width, as a share of the height
EDGE_CLEAR = 1.7       # the edges behind are clear when they are this many times as strong as the usual place on the back
ROUND_TO = 1.7         # up to this many times as wide as deep (or as deep as wide) it is round


def _rear(c, views, labels, i):
    """Per height the back's outline in a side picture, in voxels towards the back; NaN where there is none. The arm is not looked at."""
    from mg import parts as PT
    v = views[i]
    s = C._Sampler(v, c.voxels)
    sd = 1.0 if math.sin(math.radians(v.angle)) > 0 else -1.0
    m = v.alpha > 0.5
    lab = labels[i] if labels is not None else None
    if lab is not None:
        m = m & ~np.isin(lab, [PT.INDEX[p] for p in PT.PARTS if p.startswith(("arm", "hand"))])
    out = np.full(c.voxels, np.nan)
    gap = np.full(c.voxels, np.nan)      # the front edge of the last piece of backdrop between the back and the thing
    for z in range(c.voxels):
        r = int(s.rows(z + 0.5))
        if not 0 <= r < m.shape[0]:
            continue
        x = np.nonzero(m[r])[0]
        if len(x) < 2:
            continue
        y = np.sort(sd * (np.array([x.min(), x.max() + 1]) - v.mid - c.shifts[i]) / s.k)
        out[z] = y[1]
        on = v.alpha[r] > 0.5
        q = sd * (np.nonzero(~on)[0] + 0.5 - v.mid - c.shifts[i]) / s.k
        q = q[(q < y[1]) & (q > 0.5 * (y[0] + y[1]))]
        if len(q) >= max(2, 0.5 * s.k):
            gap[z] = q.min()
    return out, gap


def _back(z, y0, y1, H):
    """The back's own line between two heights where nothing covers it."""
    t = (z - z[0]) / max(1.0, float(z[-1] - z[0]))
    return y0 + (y1 - y0) * t + BULGE * H * np.sin(np.pi * t) ** 0.7


def _steps(rear, H, lo, hi):
    """(the height where the outline steps out, going up, and the one where it steps back in), or None."""
    w = max(2, int(round(STEEP_OVER * H)))
    best = None
    up = [z for z in range(lo + w, hi - w) if rear[z + w // 2] - rear[z - (w - w // 2)] > STEEP * H]
    down = [z for z in range(lo + w, hi - w) if rear[z - w // 2] - rear[z + (w - w // 2)] > STEEP * H]
    for a in up:
        for b in down:
            if b - a < TALL_LEAST * H or b - a > 0.45 * H:
                continue
            a0, b0 = max(lo, a - w), min(hi - 1, b + w)
            line = _back(np.arange(a0, b0 + 1), rear[a0], rear[b0], H)
            over = rear[a0:b0 + 1] - line
            most = float(np.percentile(over, 90))
            if most < OUT_LEAST * H or (over[w:-w] > OUT_FROM * H).mean() < 0.85:
                continue
            score = float(np.maximum(over, 0.0).sum())
            if best is None or score > best[0]:
                best = (score, a0, b0)
    return best


def find(c, views, labels, neck, log=print):
    """The thing on the back, in the pictures' voxels: {"z": its heights, "back": the back's line behind it, "rear": its own, "x0", "x1":
    its two sides at each height, "round"}, or None. neck: the height of the neck."""
    from mg import body as BD
    from core import imgops as I
    from mg import parts as PT
    H = float(c.voxels)
    sides = [i for i, v in enumerate(views) if abs(math.sin(math.radians(v.angle))) > 0.98]
    behind = [i for i, v in enumerate(views) if round(v.angle) % 360 == 180]
    if not sides or not behind:
        return None
    got = [_rear(c, views, labels, i) for i in sides]
    rear, gap = np.fmin.reduce([g[0] for g in got]), np.fmin.reduce([g[1] for g in got])
    ok = np.isfinite(rear)
    if ok.sum() < 0.8 * H:
        return None
    z_all = np.arange(c.voxels)
    rear = np.interp(z_all, z_all[ok], rear[ok])
    st = _steps(rear, H, int(BAND[0] * H), int(BAND[1] * H))
    if st is None:
        log("  worn on the back: nothing stands out behind the back's line")
        return None
    _, a, b = st
    z = np.arange(a, b + 1)
    back = _back(z, rear[a], rear[b], H)
    # where a side picture shows the backdrop between the two, the back ends there at the latest
    g = gap[a:b + 1]
    see = np.isfinite(g) & (g < back)
    if see.any():
        back = np.minimum(back, np.interp(z, np.concatenate([[a], z[see], [b]]), np.concatenate([[rear[a]], g[see], [rear[b]]])))
    back = np.minimum(BD._even(back), rear[a:b + 1])
    own = rear[a:b + 1]
    # ---- the width, from behind: rows of the trunk where it stands out well
    v = views[behind[0]]
    lab = labels[behind[0]] if labels is not None else None
    s = C._Sampler(v, c.voxels)
    deep = own - back
    # its shoulders and its valve are narrower: the width is read where the body of it is
    tall = z[(deep > 0.6 * np.percentile(deep, 90)) & (z + 0.5 < neck - 0.02 * H)]
    if len(tall) < 0.05 * H:
        log("  worn on the back: something stands out from %.0f%% to %.0f%% of the height, but above the shoulders" % (100 * a / H, 100 * b / H))
        return None
    grid = np.arange(-0.2 * H, 0.2 * H + 0.25, 0.5)
    fig = (v.alpha > 0.5) & (~np.isin(lab, [PT.INDEX[p] for p in PT.PARTS if p.startswith(("arm", "hand"))]) if lab is not None else True)
    U = s.cols(-grid[None, :], c.shifts[behind[0]]) * np.ones((len(tall), 1))
    R = s.rows(tall + 0.5)[:, None] * np.ones((1, len(grid)))
    lit = np.log(v.rgb.astype(np.float64) + 8.0)
    col = np.stack([I.sample(I.blur(lit[..., q], 0.25 * s.k), U, R, fill=0.0)[0] for q in range(3)], axis=-1)
    on = I.sample(fig.astype(np.float64), U, R, fill=0.0)[0] > 0.5
    inside = on.mean(axis=0) > 0.8
    # only the piece of the figure round its middle: past a gap is an arm
    c0 = int(np.argmin(np.abs(grid)))
    if not inside[c0]:
        return None
    gaps = np.nonzero(~inside)[0]
    inside[:max([g for g in gaps if g < c0], default=-1) + 1] = False
    inside[min([g for g in gaps if g > c0], default=len(grid)):] = False
    if inside.sum() < 12:
        return None
    n = 4                                      # two voxels either side of an edge
    e = np.zeros(len(grid))
    m = np.median(col, axis=0)                 # the usual colour of each upright line: a strap across is not an edge
    for k in range(n, len(grid) - n):
        d = np.median(np.linalg.norm(col[:, k + 1:k + n].mean(axis=1) - col[:, k - n + 1:k].mean(axis=1), axis=1))
        e[k] = 0.5 * d + 0.5 * np.linalg.norm(m[k + 1:k + n].mean(axis=0) - m[k - n + 1:k].mean(axis=0))
    usual = float(np.median(e[inside])) + 1e-6
    D = float(np.percentile(deep, 80))
    best = None
    ks = np.nonzero(inside)[0]
    for k0 in ks[n:-n]:
        for k1 in ks[n:-n]:
            w = grid[k1] - grid[k0]
            if not WIDE[0] * H <= w <= WIDE[1] * H:
                continue
            mid = 0.5 * (grid[k0] + grid[k1])
            near = min(e[k0], e[k1])
            q = max(2, (k1 - k0) // 3)
            within, beside = m[k0 + 1:k1].mean(axis=0), 0.5 * (m[max(0, k0 - q):k0].mean(axis=0) + m[k1 + 1:k1 + 1 + q].mean(axis=0))
            val = (near + 0.25 * (e[k0] + e[k1]) + 0.5 * float(np.linalg.norm(within - beside))) / usual \
                - 0.6 * abs(math.log(max(w, 1.0) / max(D, 1.0))) - 0.5 * (mid / (0.05 * H)) ** 2
            if best is None or val > best[0]:
                best = (val, k0, k1, near / usual)
    if best is None or best[3] < EDGE_CLEAR:
        log("  worn on the back: it stands out from %.0f%% to %.0f%% of the height, but the back picture shows no two clear edges (%.2f)"
            % (100 * a / H, 100 * b / H, best[3] if best else 0.0))
        return None
    x0, x1 = float(grid[best[1]]), float(grid[best[2]])
    w = x1 - x0
    rnd = 1.0 / ROUND_TO <= w / max(D, 1e-6) <= ROUND_TO
    log("  worn on the back: from %.0f%% to %.0f%% of the height, %.1f%% deep, %.1f%% wide by the back picture (its edges %.1f times the usual); %s"
        % (100 * a / H, 100 * b / H, 100 * D / H, 100 * w / H, best[3], "round" if rnd else "flat"))
    return {"z": z, "back": back, "rear": own, "x0": np.full(len(z), x0), "x1": np.full(len(z), x1), "round": rnd, "neck": float(neck)}


def cut(c, item, views):
    """(the occupancy with the thing cut to its width, voxels taken away)."""
    from mg import shape as SH
    P = C.centres(c)
    ins = c.occupancy > 0
    nz = ins.shape[2]
    beside = np.zeros_like(ins)
    for seam in c.seams or []:
        low, hi, sg = seam[0], min(seam[1], nz), seam[5]
        Q = P[:, :, low:hi]
        beside[:, :, low:hi] |= sg * (Q[..., 0] - C.seam_x(seam, Q[..., 1], Q[..., 2])) > 0
    inner = np.full(ins.shape, np.inf)            # how far inside the thing's own section a voxel is (voxels)
    for k, back, rear, x0, x1 in zip(item["z"], item["back"], item["rear"], item["x0"], item["x1"]):
        if not 0 <= k < nz or rear - back < 1.0:
            continue
        X, Y = P[:, :, k, 0], P[:, :, k, 1]
        mx, rx = 0.5 * (x0 + x1), 0.5 * (x1 - x0)
        far = Y > back + 0.5
        if item["round"]:
            # a rod: round at the back, and carried straight on to the body in front of its middle
            ry = 0.5 * (rear - back)
            my = rear - ry
            q = np.sqrt(((X - mx) / rx) ** 2 + (np.maximum(Y - my, 0.0) / ry) ** 2)
            d = (1.0 - q) * min(rx, ry)
        else:
            d = np.minimum(rx - np.abs(X - mx), rear - Y + 0.5)
        d = np.where(np.abs(X - mx) < 1.01, np.maximum(d, 0.5), d)      # its spine stays to the last voxel, for the side pictures' outline
        inner[:, :, k] = np.where(far, d, inner[:, :, k])
    cand = ins & ~beside & (inner < 0.0)
    if not cand.any():
        return c.occupancy, 0
    bins = [b for b, v in zip(SH._ray_bins(c, views), views) if round(v.angle) % 90 == 0]
    rem = SH._removable(ins, cand, bins)
    soft = np.clip(inner, -0.5, 0.5)
    F = np.where(rem, np.minimum(c.occupancy, np.minimum(soft, -0.02)), np.where(ins & ~beside & (inner < 0.5) & (soft > 0), np.minimum(c.occupancy, soft), c.occupancy))
    return F.astype(np.float32), int(rem.sum())


def _in(item, x, y, z, slack=1.0):
    """The places (voxels) that are the thing's."""
    k = np.clip(np.round(z - 0.5 - item["z"][0]).astype(np.int64), 0, len(item["z"]) - 1)
    on = (z >= item["z"][0]) & (z <= item["z"][-1] + 1)
    out = item["rear"][k] - item["back"][k]
    return on & (out > 1.0) & (y > item["back"][k] + np.minimum(1.0, 0.3 * out)) & (x > item["x0"][k] - slack) & (x < item["x1"][k] + slack)


def parts(c, made, vparts):
    """The made points on the thing as the part "worn"."""
    from mg import parts as PT
    out = np.asarray(vparts, dtype=np.int8).copy()
    V = made.to_voxels(made.paint_pos())
    free = np.isin(out, [PT.INDEX[p] for p in ("none", "torso", "skirt", "head", "worn")])
    out[free & _in(c.worn, V[:, 0], V[:, 1], V[:, 2])] = PT.INDEX["worn"]
    return out


def labels_of(c, views, labels):
    """The part outlines with the thing in them, where a picture shows it: from behind between its two sides, from the side behind the
    back's line."""
    from mg import parts as PT
    item, out = c.worn, []
    ids = [PT.INDEX[p] for p in ("torso", "skirt", "head")]
    for i, (v, lab) in enumerate(zip(views, labels)):
        a = round(v.angle) % 360
        if lab is None or a not in (90, 180, 270):
            out.append(lab)
            continue
        s = C._Sampler(v, c.voxels)
        z = (v.bottom - (np.arange(lab.shape[0]) + 0.5)) / s.k
        u = (np.arange(lab.shape[1]) + 0.5 - v.mid - c.shifts[i]) / s.k
        Z, U = np.meshgrid(z, u, indexing="ij")
        big = np.full(Z.shape, 1e6)
        k = np.clip(np.round(Z - 0.5 - item["z"][0]).astype(np.int64), 0, len(item["z"]) - 1)
        if a == 180:
            on = _in(item, -U, big, Z, 0.0) & (Z < item["neck"])
        else:
            on = _in(item, 0.5 * (item["x0"][k] + item["x1"][k]), (1.0 if a == 90 else -1.0) * U, Z)
        lab = lab.copy()
        lab[on & np.isin(lab, ids)] = PT.INDEX["worn"]
        out.append(lab)
    return out

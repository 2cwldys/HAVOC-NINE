"""The picture: the map seen from straight above, worked out with numpy.

  spans()          the cells of a grid inside a convex polygon (every surface is drawn through it)
  play_bounds()    the square to draw: the map's extent less small far-off parts, and a margin
  reach_floors()   where players can stand, floor by floor, from the spawn points through the player hull
  Storeys          the storeys they reach, and the cutaway's heights
  render()         the overview in full colour

THE TRANSFORM (client.dll h9_strategy_calc.h OverviewUV): u = (x - cx + edge) / (2 edge), v = (cy + edge - y) / (2 edge), u and v from
the picture's top-left corner, (cx, cy) the centre.
"""
from __future__ import annotations

import math
import re

import numpy as np

from core.bspfile import colour_by_name, water_texture

DARK = np.array([14, 10, 24], np.float32)   # the radar's back (client.dll h9_strategy_draw.h Look::dark): the void and the faded border
FADE = 0.06                                   # the share of the side the sprite's edge fades over (as tools/strategy/overview_sprite.py)
SUN = np.array([-0.5, 0.66, 0.56]) / np.linalg.norm([-0.5, 0.66, 0.56])   # from the north-west, high
WALL = np.array([16, 14, 20], np.float32)     # a wall cut through (the cutaway): a dark line
WATER = np.array([34, 86, 124], np.float32)


def spans(xs, ys, gw, gh, chunk=384):
    """The cells (centres at i + 0.5, j + 0.5) of a gw x gh grid inside a convex polygon given in grid units: yields (row0, col0, mask)
    a block of rows at a time."""
    xs, ys = np.asarray(xs, np.float64), np.asarray(ys, np.float64)
    i0, i1 = max(0, math.ceil(xs.min() - 0.5)), min(gw - 1, math.floor(xs.max() - 0.5))
    j0, j1 = max(0, math.ceil(ys.min() - 0.5)), min(gh - 1, math.floor(ys.max() - 0.5))
    if i0 > i1 or j0 > j1:
        return
    x2, y2 = np.roll(xs, -1), np.roll(ys, -1)
    area = float((xs * y2 - x2 * ys).sum())
    if area == 0:
        return
    sg = 1.0 if area > 0 else -1.0
    cx = np.arange(i0, i1 + 1, dtype=np.float64) + 0.5
    for r0 in range(j0, j1 + 1, chunk):
        r1 = min(j1, r0 + chunk - 1)
        cy = (np.arange(r0, r1 + 1, dtype=np.float64) + 0.5)[:, None]
        inside = np.ones((r1 - r0 + 1, len(cx)), bool)
        for ax, ay, bx, by in zip(xs, ys, x2, y2):
            inside &= ((bx - ax) * (cy - ay) - (by - ay) * (cx - ax)) * sg >= -1e-9
        if inside.any():
            yield r0, i0, inside


def square_of(box, margin=None):
    """The square round a box: its middle (on a step of 8 units) and half its side with a margin (default: room for the faded border)."""
    x0, y0, x1, y1 = box
    half = max(x1 - x0, y1 - y0) / 2
    edge = math.ceil(half / (1 - 1.6 * FADE) + 32 if margin is None else half + margin)
    return {"cx": round((x0 + x1) / 2 / 8) * 8, "cy": round((y0 + y1) / 2 / 8) * 8, "edge": edge, "box": [round(v) for v in box]}


def play_bounds(surfaces, keep_all=False, margin=None, keep_share=0.04):
    """The square to draw: the extent of the surfaces seen from above, less small far-off parts (spectator boxes, test rooms) unless
    keep_all. {cx, cy, edge, box, dropped}."""
    allp = np.concatenate([s["pts"][:, :2] for s in surfaces]) if surfaces else np.zeros((0, 2))
    if not len(allp):
        raise ValueError("nothing in this map faces up to be seen from above")
    x0, y0 = allp.min(axis=0)
    x1, y1 = allp.max(axis=0)
    dropped = []
    if not keep_all and len(surfaces) > 3:
        G = 192
        cell = max(x1 - x0, y1 - y0, 64) / G
        gw, gh = math.ceil((x1 - x0) / cell) + 1, math.ceil((y1 - y0) / cell) + 1
        occ = np.zeros((gh, gw), bool)
        for s in surfaces:
            xs, ys = (s["pts"][:, 0] - x0) / cell, (s["pts"][:, 1] - y0) / cell
            occ[np.clip(ys.astype(int), 0, gh - 1), np.clip(xs.astype(int), 0, gw - 1)] = True
            for r0, c0, m in spans(xs, ys, gw, gh):
                occ[r0:r0 + m.shape[0], c0:c0 + m.shape[1]] |= m
        lab = -np.ones((gh, gw), np.int32)
        parts = []
        for start in zip(*np.nonzero(occ)):
            if lab[start] >= 0:
                continue
            pid, stack = len(parts), [start]
            lab[start] = pid
            cells, bx0, by0, bx1, by1 = 0, 1 << 30, 1 << 30, -1, -1
            while stack:
                qy, qx = stack.pop()
                cells += 1
                bx0, bx1, by0, by1 = min(bx0, qx), max(bx1, qx), min(by0, qy), max(by1, qy)
                for dy in range(-2, 3):
                    for dx in range(-2, 3):
                        ny, nx = qy + dy, qx + dx
                        if 0 <= ny < gh and 0 <= nx < gw and occ[ny, nx] and lab[ny, nx] < 0:
                            lab[ny, nx] = pid
                            stack.append((ny, nx))
            parts.append((cells, bx0, by0, bx1, by1))
        big = max(p[0] for p in parts)
        kept = [p for p in parts if p[0] >= big * keep_share]
        for p in parts:
            if p not in kept:
                dropped.append({"x": round(x0 + (p[1] + p[3] + 1) / 2 * cell), "y": round(y0 + (p[2] + p[4] + 1) / 2 * cell),
                                "size": round(max(p[3] - p[1] + 1, p[4] - p[2] + 1) * cell)})
        if dropped:
            nx0, nx1 = x0 + min(p[1] for p in kept) * cell, x0 + (max(p[3] for p in kept) + 1) * cell
            ny0, ny1 = y0 + min(p[2] for p in kept) * cell, y0 + (max(p[4] for p in kept) + 1) * cell
            x0, x1, y0, y1 = max(x0, nx0), min(x1, nx1), max(y0, ny0), min(y1, ny1)
    out = square_of([float(x0), float(y0), float(x1), float(y1)], margin)
    out["dropped"] = dropped
    return out


# ---- where players stand -----------------------------------------------------------------------------------------------------------------
KMAX = 8          # floors kept a cell (the highest ones)


START = re.compile(r"^info_player_|^info_ts_|.*spawn", re.I)
START_TOO = re.compile(r"^info_player_|^info_ts_|.*spawn|^info_ms_|^info_teleport_destination$|^info_h9_dock$|^(weapon|item|ammo|monster)_|^hostage_", re.I)


def _standing(hull, x, y, z, g):
    """Where a player stands: the hull's middle 36 above the feet, or 18 or 36 more (a stair's next steps are under the 32-unit box, which
    stands on the highest of them), more on a slope (the box's corner stands on the higher side)."""
    h = z.astype(np.float64) + 37 + 23 * g
    ok = np.zeros(len(z), bool)
    todo = np.nonzero(g <= 1.2)[0]
    for lift in (0, 18, 36):
        if not len(todo):
            break
        free = hull(x[todo], y[todo], h[todo] + lift) != -2
        ok[todo[free]] = True
        todo = todo[~free]
    return ok


def _floors_in(Z, OK, box, x0, y0, cell, gw, gh):
    """The floors (layer * cells + cell) a player can stand on inside a box (x, y, z low, x, y, z high)."""
    i0, i1 = max(0, int((box[0] - x0) // cell)), min(gw - 1, int((box[3] - x0) // cell))
    j0, j1 = max(0, int((box[1] - y0) // cell)), min(gh - 1, int((box[4] - y0) // cell))
    if i0 > i1 or j0 > j1:
        return np.zeros(0, np.int64)
    cc = (np.arange(j0, j1 + 1)[:, None] * gw + np.arange(i0, i1 + 1)[None, :]).ravel()
    z = Z[:, cc]
    k, i = np.nonzero(OK[:, cc] & (z >= box[2]) & (z <= box[5]))
    return k * Z.shape[1] + cc[i]


def reach_floors(surfaces, hull, entities, box, every=False, ways=()):
    """Where players can stand, floor by floor (a compiled map): every surface that faces up, on a grid of cells 16 to 40 units wide,
    tried with the standing player's hull (headroom, walls, clip brushes; the hull is 32 wide, so a wall shuts the cells beside it),
    then joined to a neighbouring cell's floor no more than a jump (48) higher or lower, and flooded from the spawn points, with drops
    (a floor any height lower) taken one way. None when it cannot be told (no hull, no spawn point, too little reached).
    {x0, y0, cell, gw, gh, K, Z (K, cells) highest first, REACH, top (each cell's highest surface), count, box}.
    every: beams, pipes and roofs nobody can stand on do not count among a cell's floors, which may be 16 then (core/levels.py), the ladders,
    lifts and teleports in ways join what they lead to, any entity a map maker puts where players go is a start too, and "near" is the pairs
    of floors one can walk between."""
    if hull is None:
        return None
    bx0, by0, bx1, by1 = box
    span = max(bx1 - bx0, by1 - by0, 64)
    cell = min(40.0, max(16.0, span / 1024))
    x0, y0 = bx0 - cell, by0 - cell
    gw, gh = math.ceil((bx1 - bx0) / cell) + 3, math.ceil((by1 - by0) / cell) + 3
    NC = gw * gh
    ec, ez, eg = [], [], []
    for s in surfaces:
        nx, ny, nz = s["n"]
        if nz <= 0.02 or s["kind"] == "water":
            continue
        g = math.hypot(nx, ny) / nz
        z0, z1 = s["pts"][:, 2].min(), s["pts"][:, 2].max()
        for r0, c0, m in spans((s["pts"][:, 0] - x0) / cell, (s["pts"][:, 1] - y0) / cell, gw, gh):
            jj, ii = np.nonzero(m)
            jj, ii = jj + r0, ii + c0
            z = np.clip((s["d"] - nx * (x0 + (ii + 0.5) * cell) - ny * (y0 + (jj + 0.5) * cell)) / nz, z0, z1)
            ec.append(jj * gw + ii)
            ez.append(z.astype(np.float32))
            eg.append(np.full(len(z), g, np.float32))
    if not ec:
        return None
    c, z, g = np.concatenate(ec), np.concatenate(ez), np.concatenate(eg)
    o = np.lexsort((-z, c))
    c, z, g = c[o], z[o], g[o]
    new = np.ones(len(c), bool)
    new[1:] = (c[1:] != c[:-1]) | (z[:-1] - z[1:] > 4)           # one floor for surfaces within 4 units of each other
    c, z, g = c[new], z[new], g[new]
    first = np.ones(len(c), bool)
    first[1:] = c[1:] != c[:-1]
    start = np.maximum.accumulate(np.where(first, np.arange(len(c)), 0))
    rank = np.arange(len(c)) - start
    if every:
        stand = _standing(hull, x0 + (c % gw + 0.5) * cell, y0 + (c // gw + 0.5) * cell, z, g) | first
        c, z, g, first = c[stand], z[stand], g[stand], first[stand]
        rank = np.arange(len(c)) - np.maximum.accumulate(np.where(first, np.arange(len(c)), 0))
    K = int(min(2 * KMAX if every else KMAX, rank.max() + 1))
    keep = rank < K
    c, z, g, rank = c[keep], z[keep], g[keep], rank[keep]
    ok = _standing(hull, x0 + (c % gw + 0.5) * cell, y0 + (c // gw + 0.5) * cell, z, g)
    Z = np.full((K, NC), np.nan, np.float32)
    OK = np.zeros((K, NC), bool)
    Z[rank, c] = z
    OK[rank, c] = ok
    # the floors joined: union-find over the grid's right and down neighbours, a jump apart at most; drops kept apart, one way
    parent = np.arange(K * NC, dtype=np.int64)
    Zg, OKg = Z.reshape(K, gh, gw), OK.reshape(K, gh, gw)
    ids = np.arange(NC, dtype=np.int64).reshape(gh, gw)
    us, vs, dh, dl = [], [], [], []
    for sa, sb in (((slice(None), slice(0, -1)), (slice(None), slice(1, None))), ((slice(0, -1), slice(None)), (slice(1, None), slice(None)))):
        ia, ib = ids[sa], ids[sb]
        for a in range(K):
            if not OK[a].any():
                continue
            za, oa = Zg[a][sa], OKg[a][sa]
            for b in range(K):
                if not OK[b].any():
                    continue
                zb, both = Zg[b][sb], oa & OKg[b][sb]
                if not both.any():
                    continue
                dz = za - zb
                near = both & (np.abs(dz) <= 48)
                us.append(a * NC + ia[near])
                vs.append(b * NC + ib[near])
                down = both & (dz > 48)               # a to b is a drop
                up = both & (dz < -48)                # b to a is a drop
                dh.append(np.concatenate([a * NC + ia[down], b * NC + ib[up]]))
                dl.append(np.concatenate([b * NC + ib[down], a * NC + ia[up]]))
    u = np.concatenate(us) if us else np.zeros(0, np.int64)
    v = np.concatenate(vs) if vs else np.zeros(0, np.int64)

    def compress(p):
        while True:
            pp = p[p]
            if np.array_equal(pp, p):
                return p
            p = pp
    for _ in range(200):
        ru, rv = parent[u], parent[v]
        m = ru != rv
        if not m.any():
            break
        u, v, ru, rv = u[m], v[m], ru[m], rv[m]
        np.minimum.at(parent, np.maximum(ru, rv), np.minimum(ru, rv))
        parent = compress(parent)
    parent = compress(parent)
    reached_root = np.zeros(K * NC, bool)
    seeds = 0
    for e in entities:
        if not (START_TOO if every else START).match(str(e.get("classname", ""))) or "origin" not in e:
            continue
        try:
            ex, ey, ez0 = (float(t) for t in str(e["origin"]).split()[:3])
        except ValueError:
            continue
        ci, cj = int((ex - x0) // cell), int((ey - y0) // cell)
        best, bz = -1, -1e30
        for r in range(3):
            for dj in range(-r, r + 1):
                for di in range(-r, r + 1):
                    i, j = ci + di, cj + dj
                    if not (0 <= i < gw and 0 <= j < gh):
                        continue
                    cc = j * gw + i
                    for k in range(K):
                        zz = Z[k, cc]
                        if OK[k, cc] and ez0 - 200 <= zz <= ez0 + 8 and zz > bz:
                            best, bz = k * NC + cc, zz
            if best >= 0:
                break
        if best >= 0:
            reached_root[parent[best]] = True
            seeds += 1
    if not seeds:
        return None
    joined = [[_floors_in(Z, OK, b, x0, y0, cell, gw, gh) for b in w["boxes"]] for w in ways] if every else []
    joined = [([parent[f] for f in fs], w.get("one_way")) for fs, w in zip(joined, ways)]
    hi, lo = (parent[np.concatenate(dh)], parent[np.concatenate(dl)]) if dh else (np.zeros(0, np.int64), np.zeros(0, np.int64))
    for _ in range(200):
        for _ in range(200):
            new = reached_root[hi] & ~reached_root[lo]
            if not new.any():
                break
            reached_root[lo[new]] = True
        more = False
        for fs, one_way in joined:
            if any(reached_root[f].any() for f in (fs[:1] if one_way else fs)):
                for f in fs:
                    more |= bool((~reached_root[f]).any())
                    reached_root[f] = True
        if not more:
            break
    REACH = (reached_root[parent] & OK.ravel()).reshape(K, NC)
    count = int(REACH.sum())
    if count < 16:
        return None
    rc = np.nonzero(REACH.any(axis=0))[0]
    ri, rj = rc % gw, rc // gw
    rbox = [x0 + (ri.min() - 1) * cell, y0 + (rj.min() - 1) * cell, x0 + (ri.max() + 2) * cell, y0 + (rj.max() + 2) * cell]
    return {"x0": x0, "y0": y0, "cell": cell, "gw": gw, "gh": gh, "K": K, "Z": Z, "REACH": REACH, "top": Z[0].copy(), "count": count,
            "box": [round(v) for v in rbox], "near": (np.concatenate(us), np.concatenate(vs)) if every and us else None}


class Storeys:
    """The storeys players reach, cell by cell: the reached floors from the lowest up, one storey for floors less than 96 units apart (a
    table's top and the floor under it). levels: the most storeys a cell has; stacked: cells with two or more. cut(-1) is the cutaway
    (each cell's highest storey under a roof: a walkable roof gives way to the rooms under it; else its highest), cut(k) the k-th
    storey from the lowest (a cell with fewer: its highest)."""

    def __init__(self, R):
        self.R = R
        K, NC = R["Z"].shape
        tops = np.full((K, NC), np.nan, np.float32)
        cnt = np.zeros(NC, np.int64)
        cols = np.arange(NC)
        for a in range(K - 1, -1, -1):             # the lowest layer first
            zz, r = R["Z"][a], R["REACH"][a]
            last = np.where(cnt > 0, tops[np.maximum(cnt - 1, 0), cols], np.nan)
            new = r & ((cnt == 0) | (zz - last > 96))
            same = r & ~new
            tops[cnt[new], cols[new]] = zz[new]
            cnt[new] += 1
            tops[cnt[same] - 1, cols[same]] = zz[same]
        self.tops, self.cnt = tops, cnt
        self.levels = int(cnt.max()) if NC else 0
        self.stacked = int((cnt > 1).sum())

    def cut(self, level=-1):
        R, tops, cnt = self.R, self.tops, self.cnt
        NC = len(cnt)
        cols = np.arange(NC)
        has = cnt > 0
        a = np.full(NC, np.nan, np.float32)
        if level < 0:
            hi = tops[np.maximum(cnt - 1, 0), cols]
            open_ = (cnt > 1) & (hi >= R["top"] - 4)       # its highest storey has nothing over it
            a[has] = tops[np.maximum(cnt - 1 - open_.astype(np.int64), 0), cols][has]
        else:
            a[has] = tops[np.minimum(level, np.maximum(cnt - 1, 0)), cols][has]
        roofed = has & (R["top"] > a + 64)                  # something over the floor drawn: a roof, a ceiling, a bridge
        gw, gh = R["gw"], R["gh"]
        A, RF = a.reshape(gh, gw), roofed.reshape(gh, gw)
        # into the walls beside a roofed floor (a room's walls, a building's own), not beside open ground: a wall in the open keeps its top
        A, RF = grow_heights(A, RF, 2)
        return {"x0": R["x0"], "y0": R["y0"], "cell": R["cell"], "gw": gw, "gh": gh, "cut": A.ravel().astype(np.float32)}


def grow_heights(A, mask, times):
    """The heights A (NaN where there is none) carried from the cells of mask into the empty ones beside them: (A, mask) grown."""
    for _ in range(times):
        best = np.full(A.shape, -np.inf, np.float32)
        for dj in (-1, 0, 1):
            for di in (-1, 0, 1):
                if dj or di:
                    best = np.maximum(best, shift(np.where(mask, A, -np.inf).astype(np.float32), dj, di, -np.inf))
        fill = np.isnan(A) & np.isfinite(best)
        A = np.where(fill, best, A)
        mask = mask | fill
    return A, mask


def shift(a, dy, dx, fill):
    """out[j, i] = a[j + dy, i + dx], fill where that is off the array."""
    out = np.full_like(a, fill)
    h, w = a.shape[:2]
    ys, yd = (slice(dy, h), slice(0, h - dy)) if dy >= 0 else (slice(0, h + dy), slice(-dy, h))
    xs, xd = (slice(dx, w), slice(0, w - dx)) if dx >= 0 else (slice(0, w + dx), slice(-dx, w))
    out[yd, xd] = a[ys, xs]
    return out


def _smooth(a, lo, hi):
    t = np.clip((a - lo) / (hi - lo), 0, 1)
    return t * t * (3 - 2 * t)


def smooth_heights(z, r):
    """A box blur of the heights (twice), passing over the void."""
    if r < 1:
        return z
    cur = z.copy()
    for _ in range(2):
        for axis in (1, 0):
            m = ~np.isnan(cur)
            v = np.where(m, cur, 0).astype(np.float64)
            pad = [(0, 0), (0, 0)]
            pad[axis] = (r + 1, r)
            cv = np.cumsum(np.pad(v, pad), axis=axis)
            cm = np.cumsum(np.pad(m.astype(np.float64), pad), axis=axis)
            n = cur.shape[axis]
            take = lambda c, s, e: c[s:e, :] if axis == 0 else c[:, s:e]
            sv = take(cv, 2 * r + 1, 2 * r + 1 + n) - take(cv, 0, n)
            sm = take(cm, 2 * r + 1, 2 * r + 1 + n) - take(cm, 0, n)
            cur = np.where(m, sv / np.maximum(sm, 1), np.nan).astype(np.float32)
    return cur


def blur3(a):
    s = np.zeros_like(a, np.float64)
    n = np.zeros_like(a, np.float64)
    ones = np.ones_like(a, np.float64)
    for dy in (-1, 0, 1):
        for dx in (-1, 0, 1):
            s += shift(a.astype(np.float64), dy, dx, 0)
            n += shift(ones, dy, dx, 0)
    return (s / n).astype(np.float32)


def nice_step(v):
    e = 10 ** math.floor(math.log10(max(v, 1)))
    m = v / e
    return max(32, (1 if m < 1.5 else 2 if m < 3.5 else 5 if m < 7.5 else 10) * e)


# ---- the picture ---------------------------------------------------------------------------------------------------------------------------
def render(surfaces, textures, light, view, size=1024, ss=2, style="terrain", use_light=True, shadows=True, zmax=None, zmin=None, cut=None):
    """The overview in full colour: {rgb (W, W, 3) uint8, cover, stats}. textures: {name: prep_texture()}; cut: Storeys.cut() or None."""
    W, SS = int(size), int(ss)
    N = W * SS
    cx, cy, edge = view["cx"], view["cy"], view["edge"]
    X0, Y1 = cx - edge, cy + edge
    step, px = 2 * edge / N, 2 * edge / W
    zmax = np.inf if zmax is None else zmax
    zmin = -np.inf if zmin is None else zmin
    tactical = style == "tactical"
    use_light = light is not None and len(light) and use_light and not tactical
    C = cut
    F = len(surfaces)
    names = sorted({s["tex"] for s in surfaces})
    tid_of = {n: i for i, n in enumerate(names)}
    TEX = [textures.get(n) or {"avg": np.array(colour_by_name(n), np.float64), "mips": None, "alpha": False} for n in names]
    AVG = np.array([t["avg"] for t in TEX], np.float32).reshape(-1, 3)
    STEX = np.array([tid_of[s["tex"]] for s in surfaces], np.int64)
    S = np.array([s["s"] for s in surfaces], np.float64).reshape(F, 4)
    T = np.array([s["t"] for s in surfaces], np.float64).reshape(F, 4)
    zTop = np.full((N, N), -np.inf, np.float32)
    fTop = np.full((N, N), -1, np.int32)
    zWat = np.full((N, N), -np.inf, np.float32)
    fWat = np.full((N, N), -1, np.int32)
    if C is not None:
        zFl = np.full((N, N), -np.inf, np.float32)
        fFl = np.full((N, N), -1, np.int32)
        xs = X0 + (np.arange(N) + 0.5) * step
        ys = Y1 - (np.arange(N) + 0.5) * step
        ci = np.floor((xs - C["x0"]) / C["cell"]).astype(np.int64)
        cj = np.floor((ys - C["y0"]) / C["cell"]).astype(np.int64)
        okc, okr = (ci >= 0) & (ci < C["gw"]), (cj >= 0) & (cj < C["gh"])
        cutS = np.full((N, N), np.nan, np.float32)
        cutS[np.ix_(okr, okc)] = C["cut"][(cj[okr][:, None] * C["gw"] + ci[okc][None, :])]
    else:
        zFl, fFl = zTop, fTop
    # 1. the highest surface over every sample (water kept apart, to lay over what is under it); with a cutaway, beside it the highest
    #    surface no higher than the floor players reach there
    for si, s in enumerate(surfaces):
        nx, ny, nz = s["n"]
        if nz <= 0.02:
            continue
        z0, z1 = s["pts"][:, 2].min(), s["pts"][:, 2].max()
        if z0 > zmax or z1 < zmin:
            continue
        water = s["kind"] == "water"
        tx = TEX[STEX[si]]
        holes = tx if tx["alpha"] and tx["mips"] else None
        tol = 20 + C["cell"] * 0.75 * math.hypot(nx, ny) / nz if C is not None else 0
        for r0, c0, m in spans((s["pts"][:, 0] - X0) / step, (Y1 - s["pts"][:, 1]) / step, N, N):
            h, w = m.shape
            X = X0 + (c0 + np.arange(w) + 0.5) * step
            Y = (Y1 - (r0 + np.arange(h) + 0.5) * step)[:, None]
            z = np.clip((s["d"] - nx * X - ny * Y) / nz, z0, z1).astype(np.float32)
            m = m & (z <= zmax) & (z >= zmin)
            if holes is not None:
                m &= _texel(holes, S[si], T[si], np.broadcast_to(X, z.shape), np.broadcast_to(Y, z.shape), z, 0)[..., 3] > 0
            zb, fb = (zWat, fWat) if water else (zTop, fTop)
            vz, vf = zb[r0:r0 + h, c0:c0 + w], fb[r0:r0 + h, c0:c0 + w]
            up = m & (z > vz)
            vz[up] = z[up]
            vf[up] = si
            if C is not None and not water:
                cz, cf, cs = zFl[r0:r0 + h, c0:c0 + w], fFl[r0:r0 + h, c0:c0 + w], cutS[r0:r0 + h, c0:c0 + w]
                upc = m & (z > cz) & (np.isnan(cs) | (z <= cs + tol))
                cz[upc] = z[upc]
                cf[upc] = si
    # 2. each sample's colour: its texture (detail as fine as the pixel allows, else its mean), pushed apart from the map's usual colour,
    #    its light; water over it
    area = np.bincount(STEX[fTop[fTop >= 0]], minlength=len(names)).astype(np.float64)
    MEAN = (AVG * area[:, None]).sum(axis=0) / area.sum() if area.sum() else np.full(3, 128.0)
    PUSH = 0.9 if tactical else 0.55
    sl = np.hypot(S[:, 0], S[:, 1])
    tl = np.hypot(T[:, 0], T[:, 1])
    lg = np.log2(np.maximum(np.maximum(sl, tl), 1e-6) * step)
    MIP = np.where(lg <= 3.25, np.clip(np.floor(lg + 0.5), 0, 3), -1).astype(np.int64)
    col = np.zeros((N * N, 3), np.float32)
    zS = np.full(N * N, np.nan, np.float32)
    fl = fFl.ravel()
    idx = np.flatnonzero(fl >= 0)
    if len(idx):
        f = fl[idx]
        xw = X0 + (idx % N + 0.5) * step
        yw = Y1 - (idx // N + 0.5) * step
        z = zFl.ravel()[idx].astype(np.float64)
        col[idx] = _colours(f, xw, yw, z, surfaces, S, T, STEX, TEX, AVG, MIP, MEAN, PUSH, tactical, light if use_light else None)
        zS[idx] = z
    fw = fWat.ravel()
    zw = zWat.ravel()
    below = np.where(fl >= 0, zFl.ravel(), -np.inf)
    widx = np.flatnonzero((fw >= 0) & (zw > below))
    if len(widx):
        wf = fw[widx]
        tint = AVG[STEX[wf]]
        liquid = np.array([water_texture(s["tex"]) or s["kind"] == "water" for s in surfaces])[wf]
        base = np.where(liquid[:, None], WATER[None, :], tint)
        wcol = base * 0.7 + tint * 0.3
        if tactical:
            wcol[:] = (40, 110, 170)
        has = fl[widx] >= 0
        depth = np.where(has, zw[widx] - below[widx], 1e9)
        a = np.where(has, 0.55 + 0.4 * _smooth(depth, 0, 192), 1.0).astype(np.float32)[:, None]
        col[widx] = col[widx] * (1 - a) + wcol * a
        zS[widx] = zw[widx]
    hasz = ~np.isnan(zS)
    ft = fTop.ravel()
    wall = np.zeros(N * N, bool)
    if C is not None:
        wall = ~hasz & (ft >= 0)                       # inside a wall the cutaway went through
        col[wall] = WALL
    covs = hasz | wall
    wtop = np.zeros(N * N, bool)
    wtop[widx] = True
    tpx_s = np.where(hasz, np.where(wtop | (fl < 0), -2, STEX[np.maximum(fl, 0)]), -1)   # the texture under each sample; -2 water
    ovs = np.zeros(N * N, bool)
    rcol = np.zeros((N * N, 3), np.float32)
    if C is not None and C.get("veil", True):
        ovs = hasz & (fl >= 0) & (ft >= 0) & (zTop.ravel() > np.nan_to_num(zS, nan=np.inf) + 40)   # a roof over this floor
        rcol[ovs] = AVG[STEX[ft[ovs]]]
    # into the picture's pixels
    acc = col.reshape(W, SS, W, SS, 3).sum(axis=(1, 3))
    cov = covs.reshape(W, SS, W, SS).sum(axis=(1, 3)).astype(np.float32)
    zn = hasz.reshape(W, SS, W, SS).sum(axis=(1, 3)).astype(np.float32)
    zsum = np.nan_to_num(zS, nan=0).reshape(W, SS, W, SS).sum(axis=(1, 3))
    zhi = np.where(hasz, zS, -np.inf).reshape(W, SS, W, SS).max(axis=(1, 3))
    tpx = tpx_s.reshape(W, SS, W, SS)[:, SS - 1, :, SS - 1]
    ovh = ovs.reshape(W, SS, W, SS).sum(axis=(1, 3)).astype(np.float32)
    racc = rcol.reshape(W, SS, W, SS, 3).sum(axis=(1, 3))
    if C is not None:
        tz = np.maximum(zTop, zWat)
        zhiTop = tz.reshape(W, SS, W, SS).max(axis=(1, 3))
    else:
        zhiTop = zhi
    del col, zS, tpx_s, rcol
    zf = np.where(zn > 0, zsum / np.maximum(zn, 1), np.nan).astype(np.float32)
    heights = np.sort(zf[zn > 0].ravel()[::8]) if (zn > 0).any() else np.zeros(1)
    q = lambda fr: float(heights[min(len(heights) - 1, int(fr * len(heights)))])
    z05, z95 = q(0.05), q(0.95)
    zrange = max(64.0, z95 - z05)
    # 3. relief, shadows, contours and outlines, from the heights at the picture's own pixels
    def Z(dy, dx, src=zf):
        s = shift(src, dy, dx, np.nan)
        return np.where(np.isnan(s), src, s)
    zsm = smooth_heights(zf, int(min(3, max(0, round(120 / px)))))
    cap, EX = 2.5 * px, (1.5 if tactical else 2.2)
    d = lambda a, b: np.clip(a - b, -cap, cap)
    dzx = (d(Z(0, 1, zsm), zsm) + d(zsm, Z(0, -1, zsm))) / (2 * px)
    dzy = (d(Z(-1, 0, zsm), zsm) + d(zsm, Z(1, 0, zsm))) / (2 * px)
    nl = np.sqrt((dzx * EX) ** 2 + (dzy * EX) ** 2 + 1)
    n0, n1, n2 = -dzx * EX / nl, -dzy * EX / nl, 1 / nl
    fac = 0.5 + 0.62 * np.maximum(0, n0 * SUN[0] + n1 * SUN[1] + n2 * SUN[2]) - 0.1 * (1 - n2)
    h01 = np.clip((zf - z05) / zrange, -0.2, 1.2)
    fac *= (0.72 + 0.5 * h01) if tactical else (0.88 + 0.24 * h01)
    under = (ovh * 2 > zn) & (zn > 0)
    shadow = np.zeros((W, W), np.float32)
    if shadows:
        hs = math.hypot(SUN[0], SUN[1])
        tan_sun, sdx, sdy = SUN[2] / hs, SUN[0] / hs, -SUN[1] / hs
        reach = min(int(math.ceil((q(1) - q(0)) / (px * tan_sun))) + 1, 256)
        recv = (zn > 0) & ~under
        base = np.where(np.isfinite(zhi), zhi, 0) + 6
        ZH = np.where(np.isfinite(zhiTop), zhiTop, -np.inf).astype(np.float32)
        hit = np.zeros((W, W), bool)
        for k in range(1, reach + 1):
            sh = shift(ZH, int(round(sdy * k)), int(round(sdx * k)), -np.inf)
            hit |= sh > base + k * px * tan_sun
        shadow = (hit & recv).astype(np.float32)
    soft = blur3(shadow)
    fac *= 1 - (0.25 if tactical else 0.34) * soft
    rise = np.zeros((W, W), np.float32)
    for dy, dx in ((0, 1), (0, -1), (1, 0), (-1, 0)):
        rise = np.maximum(rise, np.nan_to_num(Z(dy, dx) - zf, nan=0))
    wallfoot = rise > 40
    fac = np.where(wallfoot, fac * (0.45 if tactical else 0.72), fac)
    edge_t = np.zeros((W, W), bool)
    for dy, dx in ((0, 1), (1, 0)):
        t2 = shift(tpx, dy, dx, -1)
        edge_t |= (t2 != -1) & (t2 != tpx)
    fac = np.where(~wallfoot & (tpx >= 0) & edge_t, fac * (0.7 if tactical else 0.86), fac)
    interval = nice_step(zrange / 9)
    band = np.floor(zf / interval)
    cline = np.zeros((W, W), bool)
    for dy, dx in ((0, 1), (1, 0)):
        v = Z(dy, dx)
        cline |= (np.floor(v / interval) != band) & (np.abs(v - zf) < interval)
    fac = np.where(cline, fac * (0.8 if tactical else 0.9), fac)
    covp = np.maximum(cov, 1)[..., None]
    lin = acc / covp
    if C is not None:
        a = np.where(cov > 0, ovh / np.maximum(cov, 1), 0)
        outline = np.zeros((W, W), bool)
        for dy, dx in ((0, 1), (1, 0), (0, -1), (-1, 0)):
            outline |= (shift(under, dy, dx, False) != under) & (shift(zn, dy, dx, 0) > 0)
        rf = (ovh > 0)
        fac = np.where(rf & outline, fac * 0.74, fac)
        fac = np.where(rf, fac * (1 - 0.1 * a), fac)
        t = (0.2 * a)[..., None]
        roof = racc / np.maximum(ovh, 1)[..., None] * 0.9
        lin = np.where(rf[..., None], lin * (1 - t) + roof * t, lin)
    lin = np.where((zn > 0)[..., None], lin * np.nan_to_num(fac, nan=1.0)[..., None], lin)   # a wall's pixel keeps its dark
    cover = (cov / (SS * SS)).astype(np.float32)
    covered = cov > 0
    lum = (0.3 * lin[..., 0] + 0.59 * lin[..., 1] + 0.11 * lin[..., 2])[covered]
    l90 = float(np.quantile(lum, 0.9)) if len(lum) else 200.0
    gain = min(2.2, max(0.9, 205 / max(1.0, l90)))
    rgb = np.clip(lin * gain, 0, 255) * cover[..., None] + DARK * (1 - cover[..., None])
    stats = {"heights": [round(q(0)), round(q(1))], "contour": interval, "gain": round(gain, 2), "units_per_pixel": round(px, 2)}
    return {"rgb": np.round(rgb).astype(np.uint8), "cover": cover, "stats": stats, "z": zf}


def _texel(tx, s, t, X, Y, Z, mip):
    """The texels (rgba) of a texture at points of one surface, at a mip level."""
    sv = X * s[0] + Y * s[1] + Z * s[2] + s[3]
    tv = X * t[0] + Y * t[1] + Z * t[2] + t[3]
    a = tx["mips"][mip]
    h, w = a.shape[:2]
    u = np.floor(sv / (1 << mip)).astype(np.int64) % w
    v = np.floor(tv / (1 << mip)).astype(np.int64) % h
    return a[v, u]


def _colours(f, xw, yw, z, surfaces, S, T, STEX, TEX, AVG, MIP, MEAN, PUSH, tactical, light):
    """The colours of samples: f their surfaces, (xw, yw, z) where they are."""
    n = len(f)
    tid = STEX[f]
    avg = AVG[tid].astype(np.float64)
    c = avg.copy()
    Sf, Tf = S[f], T[f]
    sv = xw * Sf[:, 0] + yw * Sf[:, 1] + z * Sf[:, 2] + Sf[:, 3]
    tv = xw * Tf[:, 0] + yw * Tf[:, 1] + z * Tf[:, 2] + Tf[:, 3]
    if not tactical:
        mip = MIP[f]
        has = np.array([t["mips"] is not None for t in TEX])[tid] & (mip >= 0)
        sel = np.flatnonzero(has)
        if len(sel):
            key = tid[sel] * 4 + mip[sel]
            order = np.argsort(key, kind="stable")
            sel, key = sel[order], key[order]
            cuts = np.flatnonzero(np.diff(key)) + 1
            for grp in np.split(np.arange(len(sel)), cuts):
                k = int(key[grp[0]])
                tx, m = TEX[k // 4], k % 4
                a = tx["mips"][m]
                h, w = a.shape[:2]
                ii = sel[grp]
                u = np.floor(sv[ii] / (1 << m)).astype(np.int64) % w
                v = np.floor(tv[ii] / (1 << m)).astype(np.int64) % h
                px = a[v, u]
                ok = px[:, 3] > 0
                c[ii[ok]] = px[ok, :3]
    c = np.maximum(c + (avg - MEAN) * PUSH, 0)
    if tactical:
        m = c.mean(axis=1, keepdims=True)
        c = m + (c - m) * 0.6
    if light is not None:
        info = np.array([[s["light"]["ofs"], s["light"]["w"], s["light"]["h"], s["light"]["s0"], s["light"]["t0"], s["light"]["step"],
                          s["light"]["samples"]] if s["light"] else [-1, 1, 1, 0, 0, 16, 3] for s in surfaces], np.int64)
        L = info[f]
        lit = np.flatnonzero(L[:, 0] >= 0)
        if len(lit):
            Ll = L[lit]
            w, h, sp = Ll[:, 1], Ll[:, 2], Ll[:, 6]
            u = np.clip(sv[lit] / Ll[:, 5] - Ll[:, 3], 0, w - 1)
            v = np.clip(tv[lit] / Ll[:, 5] - Ll[:, 4], 0, h - 1)
            u0, v0 = np.floor(u).astype(np.int64), np.floor(v).astype(np.int64)
            u1, v1 = np.minimum(u0 + 1, w - 1), np.minimum(v0 + 1, h - 1)
            fu, fv = u - u0, v - v0
            lightarr = np.asarray(light)
            for ch in range(3):
                chn = np.where(sp == 3, ch, 0)
                g = lambda uu, vv: lightarr[np.minimum(Ll[:, 0] + (vv * w + uu) * sp + chn, len(lightarr) - 1)].astype(np.float64)
                val = (g(u0, v0) * (1 - fu) + g(u1, v0) * fu) * (1 - fv) + (g(u0, v1) * (1 - fu) + g(u1, v1) * fu) * fv
                c[lit, ch] *= 0.28 + 0.72 * np.minimum(1.3, (val / 255) ** 0.6 * 1.18)
    return c.astype(np.float32)

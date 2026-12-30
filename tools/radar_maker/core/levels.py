"""The levels of a map whose places lie over one another: a street, the street under it, the sewer under that.

    L = find(src, box, log)        src: bspfile.read_map_file(); None when it cannot be told (a .map, no player hull, no spawn point)
    L.count                        how many (1 to MOST), 0 the lowest
    L.cut(k)                       what raster.render() needs to draw level k alone, and what to dim
    L.at(x, y, z)                  the level of a player whose feet are at (x, y, z), -1 where nobody can stand
    encode(L, view) / decode(buf)  <map>.lvl, the file that tells the game the same
    core\\describe.py puts all of it into words and numbers (the command "describe")

HOW THE LEVELS ARE FOUND. raster.reach_floors() gives every floor a player can stand on, cell by cell. Floors less than 96 apart in one cell
are one (a table and the ground under it). The cells are then grown together:

  1. patches: neighbouring cells in one slab of 64 units that a player can walk between
  2. patches that touch are joined, the longest border first, as long as the result does not lie over itself. A ramp or a hill so stays
     with its room, however high it climbs; a stair to the storey above ends where that storey begins to lie over the room. Two places whose
     heights are far apart (FAR) stay two when only a narrow way joins them: a city and the one its ramp leads up to.
  3. what is left (rooms of the same storey with no way between them, other buildings) goes together when its height is alike and nothing
     lies over anything; and when there are more than MOST, the two whose joining spoils least: little of one over the other, few cells
     drawn with a height that is not theirs.

So two floors at one spot are never one level (but for scraps), and one floor is never torn in two.
"""
from __future__ import annotations

import math
import re
import struct

import numpy as np

from core import raster

MOST = 32             # levels at most: one sprite each, and what the game reads (h9_arpradar_calc.h LEVELS_MAX)
SAME = 96             # floors of one cell closer than this are one
SLAB = 64
ALIKE = 160           # groups with no way between them are one level when their mean heights differ by less
FAR = 320             # places joined by a narrow way are one level when their mean heights differ by less
GRID = 256            # the .lvl's cells a side
MAGIC = b"H9LV"


def _compress(p):
    while True:
        pp = p[p]
        if np.array_equal(pp, p):
            return p
        p = pp


def components(n, u, v):
    """The connected parts of n things joined by pairs (u, v): an array of n numbers, 0 up."""
    parent = np.arange(n, dtype=np.int64)
    for _ in range(400):
        ru, rv = parent[u], parent[v]
        m = ru != rv
        if not m.any():
            break
        u, v, ru, rv = u[m], v[m], ru[m], rv[m]
        np.minimum.at(parent, np.maximum(ru, rv), np.minimum(ru, rv))
        parent = _compress(parent)
    return np.unique(_compress(parent), return_inverse=True)[1].reshape(-1)


class Levels:
    def __init__(self, R):
        self.R = R
        self._nodes()
        self._patches()
        self._grow()
        self._gather()

    # one node a floor of a cell: its lowest and highest surface
    def _nodes(self):
        R = self.R
        K, NC = R["Z"].shape
        self.NC = NC
        node = np.full((K, NC), -1, np.int64)
        cur = np.full(NC, -1, np.int64)              # each cell's floor so far, from the lowest up
        hi = np.full(NC, -np.inf, np.float32)
        n = 0
        for a in range(K - 1, -1, -1):
            z, r = R["Z"][a], R["REACH"][a]
            new = np.flatnonzero(r & ((cur < 0) | (z - hi > SAME)))
            cur[new] = np.arange(n, n + len(new))
            n += len(new)
            node[a, r] = cur[r]
            hi[r] = z[r]
        k, c = np.nonzero(node >= 0)
        q, z = node[k, c], R["Z"][k, c].astype(np.float64)
        self.n = n
        self.cell = np.zeros(n, np.int64)
        self.cell[q] = c
        self.lo, self.hi = np.full(n, np.inf), np.full(n, -np.inf)
        np.minimum.at(self.lo, q, z)
        np.maximum.at(self.hi, q, z)
        flat = node.ravel()
        u, v = R["near"]
        ok = (flat[u] >= 0) & (flat[v] >= 0)
        u, v = flat[u[ok]], flat[v[ok]]
        m = u != v
        self.u, self.v = u[m], v[m]

    def _patches(self):
        slab = np.floor(self.lo / SLAB)
        m = slab[self.u] == slab[self.v]
        self.patch = components(self.n, self.u[m], self.v[m])

    def _grow(self):
        """Patches that touch, joined: the longest border first, never a group over itself."""
        import heapq
        P = int(self.patch.max()) + 1
        order = np.argsort(self.patch, kind="stable")
        cuts = np.searchsorted(self.patch[order], np.arange(P + 1))
        cells = [set(self.cell[order[cuts[i]:cuts[i + 1]]].tolist()) for i in range(P)]
        a, b = self.patch[self.u], self.patch[self.v]
        m = a != b
        lo, hi = np.minimum(a[m], b[m]), np.maximum(a[m], b[m])
        key, cnt = np.unique(lo * P + hi, return_counts=True)
        near = [dict() for _ in range(P)]
        heap = []
        for k, c in zip(key.tolist(), cnt.tolist()):
            i, j = divmod(k, P)
            near[i][j] = near[j][i] = c
            heap.append((-c, i, j))
        heapq.heapify(heap)
        root = list(range(P))
        alive = [True] * P
        size = np.bincount(self.patch, minlength=P).astype(float).tolist()
        mean = (np.bincount(self.patch, self.lo, minlength=P) / np.maximum(1, size)).tolist()
        while heap:
            c, i, j = heapq.heappop(heap)
            if not (alive[i] and alive[j]) or near[i].get(j) != -c:
                continue
            if len(cells[i]) < len(cells[j]):
                i, j = j, i
            over = len(cells[j] & cells[i])
            if over > min(4, 0.02 * len(cells[j])):          # they lie over one another: never one
                continue
            if abs(mean[i] - mean[j]) > FAR and -c < 0.5 * math.sqrt(min(size[i], size[j])):
                continue
            mean[i] = (mean[i] * size[i] + mean[j] * size[j]) / (size[i] + size[j])
            size[i] += size[j]
            cells[i] |= cells[j]
            cells[j] = set()
            alive[j] = False
            root[j] = i
            for k, w in near[j].items():
                near[k].pop(j, None)
                if k == i:
                    continue
                near[i][k] = near[k][i] = near[i].get(k, 0) + w
                heapq.heappush(heap, (-near[i][k], min(i, k), max(i, k)))
            near[j] = {}
        r = _compress(np.array(root, np.int64))
        self.group = np.unique(r[self.patch], return_inverse=True)[1].reshape(-1)

    def _gather(self):
        """The groups made into levels, MOST at most, 0 the lowest."""
        G = int(self.group.max()) + 1
        area = np.bincount(self.group, minlength=G).astype(np.float64)
        mean = np.bincount(self.group, self.lo, minlength=G) / area
        order = np.argsort(self.group, kind="stable")
        cuts = np.searchsorted(self.group[order], np.arange(G + 1))
        sets = {i: set(self.cell[order[cuts[i]:cuts[i + 1]]].tolist()) for i in range(G)}
        root = np.arange(G)
        alive = set(range(G))

        def over(i, j):
            a, b = (sets[i], sets[j]) if len(sets[i]) < len(sets[j]) else (sets[j], sets[i])
            return len(a & b) / max(1, len(a))

        def join(i, j):
            if area[i] < area[j]:
                i, j = j, i
            mean[i] = (mean[i] * area[i] + mean[j] * area[j]) / (area[i] + area[j])
            area[i] += area[j]
            sets[i] |= sets.pop(j)
            root[root == j] = i
            alive.discard(j)
        # scraps (a shelf, a roof's corner) to what is nearest in height and does not lie over them, else to the nearest
        scrap = max(12.0, 0.004 * self.n)
        for i in sorted(alive, key=lambda g: area[g]):
            if area[i] >= scrap or len(alive) == 1:
                continue
            others = sorted((g for g in alive if g != i and area[g] >= scrap), key=lambda g: abs(mean[g] - mean[i]))
            free = [g for g in others[:6] if over(i, g) < 0.1]
            if free or others:
                join((free or others)[0], i)
        while len(alive) > 1:
            best = None
            many = len(alive) > MOST
            A = sorted(alive, key=lambda g: mean[g])
            for x, i in enumerate(A):
                for j in A[x + 1:]:
                    d = mean[j] - mean[i]
                    if d >= ALIKE and not many:
                        break
                    o = over(i, j)
                    if o > 0.02 and not many:
                        continue
                    small = min(area[i], area[j])
                    cost = small * (o + d / 2000) if many else d
                    if best is None or cost < best[0]:
                        best = (cost, i, j)
            if best is None:
                break
            join(best[1], best[2])
        up = sorted(alive, key=lambda g: mean[g])
        num = {g: k for k, g in enumerate(up)}
        self.count = len(up)
        self.level = np.array([num[int(root[g])] for g in range(G)], np.int64)[self.group]
        self.mean = [float(mean[g]) for g in up]
        self.area = [float(area[g]) * self.R["cell"] ** 2 for g in up]

    # ---- what is drawn ----
    def heights(self, k, which=None):
        """Each cell's height in level k (NaN where it has none)."""
        z = self.hi if which is None else which
        m = self.level == k
        a = np.full(self.NC, np.nan, np.float32)
        o = np.argsort(z[m], kind="stable")          # the highest last
        a[self.cell[m][o]] = z[m][o]
        return a

    def cut(self, k):
        R = self.R
        gw, gh = R["gw"], R["gh"]
        A = self.heights(k).reshape(gh, gw)
        own = ~np.isnan(A)
        A, own2 = raster.grow_heights(A, own, 2)      # into the walls of its own rooms
        # beside it: what lies under this level is seen dim; where nothing does, the level's height goes on, so what is over it is cut off
        below = np.full(self.NC, -np.inf, np.float32)
        mine = np.maximum(_nearest(A), self.mean[k]).astype(np.float32)
        m = (self.level != k) & (self.lo <= mine.ravel()[self.cell] + SAME)
        np.maximum.at(below, self.cell[m], self.hi[m].astype(np.float32))
        below = below.reshape(gh, gw)
        A = np.where(np.isnan(A), np.where(np.isfinite(below), below, mine), A)
        return {"x0": R["x0"], "y0": R["y0"], "cell": R["cell"], "gw": gw, "gh": gh, "cut": A.ravel().astype(np.float32), "veil": False,
                "own": own2, "base": mine}

    # ---- what the game asks ----
    def at(self, x, y, z):
        R = self.R
        i, j = int((x - R["x0"]) // R["cell"]), int((y - R["y0"]) // R["cell"])
        if not (0 <= i < R["gw"] and 0 <= j < R["gh"]):
            return -1
        m = np.flatnonzero(self.cell == j * R["gw"] + i)
        return pick([(self.lo[q], int(self.level[q])) for q in m], z)

    def table(self, view):
        """For the .lvl: GRID x GRID cells over the picture's square, row 0 the north, each a list of (height, level), lowest first."""
        R, e = self.R, view["edge"]
        size = 2 * e / GRID
        x = R["x0"] + (self.cell % R["gw"] + 0.5) * R["cell"]
        y = R["y0"] + (self.cell // R["gw"] + 0.5) * R["cell"]
        gx = np.floor((x - view["cx"] + e) / size).astype(np.int64)
        gy = np.floor((view["cy"] + e - y) / size).astype(np.int64)
        ok = (gx >= 0) & (gx < GRID) & (gy >= 0) & (gy < GRID)
        c, lv, z = (gy * GRID + gx)[ok], self.level[ok], self.lo[ok]
        # one entry a cell and level: the middle of its heights (a level of a cell that spans more, a stair, keeps its lowest and highest)
        out = [[] for _ in range(GRID * GRID)]
        o = np.lexsort((z, lv, c))
        c, lv, z = c[o], lv[o], z[o]
        if len(c):
            b = np.flatnonzero(np.concatenate(([True], (c[1:] != c[:-1]) | (lv[1:] != lv[:-1]))))
            for s, t in zip(b, np.concatenate((b[1:], [len(c)]))):
                zz = z[s:t]
                out[int(c[s])].append((float(zz[0]), int(lv[s])))
                if zz[-1] - zz[0] > SAME:
                    out[int(c[s])].append((float(zz[-1]), int(lv[s])))
        # an empty cell beside a full one takes its neighbours' (a player at a wall stands over the wall's cell)
        full = [bool(v) for v in out]
        for j in range(GRID):
            for i in range(GRID):
                q = j * GRID + i
                if full[q]:
                    continue
                near = {}
                for dj in (-1, 0, 1):
                    for di in (-1, 0, 1):
                        if 0 <= j + dj < GRID and 0 <= i + di < GRID and full[q + dj * GRID + di]:
                            for h, l in out[q + dj * GRID + di]:
                                near.setdefault(l, []).append(h)
                if near:
                    out[q] = [(float(np.median(v)), l) for l, v in near.items()]
        return [sorted(v)[:15] for v in out]


def pick(floors, z):
    """The level of feet at height z over a cell's floors [(height, level)]: the highest floor not over the feet (a step of 40 allowed),
    else the lowest. The client does the same (h9_strategy_calc.h LevelAt)."""
    best = None
    for h, l in floors:
        if h <= z + 40 and (best is None or h > best[0]):
            best = (h, l)
    if best is None and floors:
        best = min(floors)
    return best[1] if best else -1


def _nearest(A):
    """The holes of A (NaN) filled from what is near them, roughly the nearest value."""
    A = A.copy()
    if not np.isfinite(A).any():
        return np.zeros_like(A)
    step = 1
    while np.isnan(A).any() and step < 4 * max(A.shape):
        for dy, dx in ((0, step), (0, -step), (step, 0), (-step, 0)):
            hole = np.isnan(A)
            if not hole.any():
                break
            if abs(dy) >= A.shape[0] or abs(dx) >= A.shape[1]:
                continue
            A = np.where(hole, raster.shift(A, dy, dx, np.nan), A)
        step *= 2
    return np.where(np.isnan(A), np.nanmean(A), A)


# ---- the .lvl ----------------------------------------------------------------------------------------------------------------------------
def encode(L, view) -> bytes:
    """"H9LV", version (1), levels, GRID, 0 (four 16-bit numbers), then each level's mean height (32-bit floats), then the cells row by row
    from the north-west: how many floors (a byte), and each floor's height / 4 (16-bit) and level (a byte), the lowest first. Little endian."""
    out = [MAGIC, struct.pack("<HHHH", 1, L.count, GRID, 0), struct.pack("<%df" % L.count, *L.mean)]
    for v in L.table(view):
        out.append(struct.pack("<B", len(v)) + b"".join(struct.pack("<hB", max(-32768, min(32767, round(h / 4))), l) for h, l in v))
    return b"".join(out)


def decode(buf: bytes) -> dict:
    if buf[:4] != MAGIC:
        raise ValueError("not a .lvl file")
    ver, n, grid, _ = struct.unpack_from("<HHHH", buf, 4)
    if ver != 1 or not 1 <= n <= MOST:
        raise ValueError("a .lvl of a version this program does not know")
    mean = list(struct.unpack_from("<%df" % n, buf, 12))
    o, cells = 12 + 4 * n, []
    for _ in range(grid * grid):
        if o >= len(buf) or o + 1 + 3 * buf[o] > len(buf):
            raise ValueError("the .lvl file is cut short")
        c = buf[o]
        o += 1
        cells.append([(h * 4.0, l) for h, l in (struct.unpack_from("<hB", buf, o + 3 * q) for q in range(c))])
        o += 3 * c
    if o != len(buf):
        raise ValueError("the .lvl file has the wrong length")
    return {"levels": n, "grid": grid, "mean": mean, "cells": cells}


def level_at(D, view, x, y, z):
    """The level the game finds in a decoded .lvl."""
    e, g = view["edge"], D["grid"]
    i, j = int((x - view["cx"] + e) / (2 * e) * g), int((view["cy"] + e - y) / (2 * e) * g)
    return pick(D["cells"][j * g + i], z) if 0 <= i < g and 0 <= j < g else -1


# ---- ways a player goes that no floor shows -----------------------------------------------------------------------------------------------
def ways(src) -> list:
    """Ladders, lifts and teleports: [{kind, name, box or boxes, one_way}]. Whoever is in one of the boxes gets to the others."""
    out = []
    boxes, ents = src.get("boxes", {}), src["entities"]
    named = {}
    for e in ents:
        if e.get("targetname"):
            named.setdefault(e["targetname"], []).append(e)

    def at(e):
        try:
            return [float(t) for t in str(e.get("origin", "")).split()[:3]]
        except ValueError:
            return []
    for q, e in enumerate(ents):
        c = str(e.get("classname", "")).lower()
        b = boxes.get(q)
        if b is None:
            continue
        lo, hi = b
        if c == "func_ladder":
            out.append({"kind": "ladder", "name": e.get("targetname", ""), "boxes": [[lo[0] - 40, lo[1] - 40, lo[2] - 24, hi[0] + 40, hi[1] + 40, hi[2] + 72]]})
        elif c == "trigger_teleport" and e.get("target"):
            to = [at(t) for t in named.get(e["target"], []) if len(at(t)) == 3]
            if to:
                out.append({"kind": "teleport", "name": e.get("targetname") or e["target"], "one_way": True,
                            "boxes": [[lo[0], lo[1], lo[2] - 72, hi[0], hi[1], hi[2]]] + [[t[0] - 32, t[1] - 32, t[2] - 120, t[0] + 32, t[1] + 32, t[2] + 16] for t in to]})
        elif c in ("func_door", "momentary_door", "func_plat", "func_platrot"):
            ang = str(e.get("angles", "0 0 0")).split()
            pitch = float(ang[0]) if ang and re.match(r"^-?[\d.]+$", ang[0]) else 0.0
            only = str(e.get("angle", "")).strip()
            way = 1 if only == "-1" or abs(pitch + 90) < 1 else -1 if only == "-2" or abs(pitch - 90) < 1 else 0
            if "plat" in c:
                way = -1
            flat = hi[2] - lo[2] < min(hi[0] - lo[0], hi[1] - lo[1])
            try:
                far = float(e.get("height") or 0) if "plat" in c else hi[2] - lo[2] - float(e.get("lip") or 0)
            except ValueError:
                far = 0
            if way and far > 60 and (flat or far > 128) and min(hi[0] - lo[0], hi[1] - lo[1]) >= 48:
                a, b2 = sorted((hi[2], hi[2] + way * far))
                out.append({"kind": "lift", "name": e.get("targetname", ""), "boxes": [[lo[0] - 24, lo[1] - 24, a - 24, hi[0] + 24, hi[1] + 24, a + 40],
                                                                                 [lo[0] - 24, lo[1] - 24, b2 - 24, hi[0] + 24, hi[1] + 24, b2 + 40]]})
        elif c in ("func_train", "func_tracktrain") and e.get("target"):
            stops, seen, t = [], set(), e["target"]
            while t and t not in seen and len(stops) < 32:
                seen.add(t)
                p = next((s for s in named.get(t, []) if len(at(s)) == 3), None)
                if p is None:
                    break
                stops.append(at(p))
                t = p.get("target")
            w, d, h = hi[0] - lo[0], hi[1] - lo[1], hi[2] - lo[2]
            if len(stops) > 1 and min(w, d) >= 48 and max(s[2] for s in stops) - min(s[2] for s in stops) > 60:
                out.append({"kind": "lift", "name": e.get("targetname", ""), "boxes": [
                    [s[0] - w / 2 - 24, s[1] - d / 2 - 24, s[2] - h / 2 - 24, s[0] + w / 2 + 24, s[1] + d / 2 + 24, s[2] + h / 2 + 40] for s in stops]})
    return out


def find(src, box, log=print):
    """The map's levels, or None. src: read_map_file()'s; box: the map's extent (raster.play_bounds)."""
    up = [s for s in src["surfaces"] if s["n"][2] > 0.02]
    if src["hull"] is None or not up:
        return None
    W = ways(src)
    R = raster.reach_floors(up, src["hull"], src["entities"], box, every=True, ways=W)
    if R is None:
        return None
    L = Levels(R)
    L.ways = W
    log("  levels: %d (%s)" % (L.count, ", ".join("%d at %d" % (k, round(m)) for k, m in enumerate(L.mean))))
    return L

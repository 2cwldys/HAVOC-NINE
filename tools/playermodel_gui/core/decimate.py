"""Cuts a mesh down to a triangle budget while keeping its picture mapping and keeping the surface closed.

Two passes. A grid clustering takes a Meshy mesh of a hundred thousand triangles down to a few times the target in one array
operation, then quadric error edge collapse (Garland and Heckbert) removes the rest one edge at a time, the cheapest first.

The surface is the welded one: a vertex at a seam of the picture (where Meshy duplicated it for two different uvs) is ONE point, so
both sides of a seam move together and no crack opens. The picture mapping is kept per triangle corner. When an edge collapses, each
triangle that had a corner at a moved point keeps its own texture mapping, evaluated at the new position. Clustering keeps
one copy of a point per piece of the unwrap ("chart"), so a seam stays a seam.
ASCII only.
"""
from __future__ import annotations

import heapq
import math

import numpy as np

CREASE_DEG = 55.0       # an edge the surface turns across by more than this is a sharp edge (crease_edges, and the option below)
CREASE_WEIGHT = 0.0     # how hard a sharp edge is held when cutting down; 0 = not at all (Options.crease, off unless chosen)


def _corner_charts(wfaces: np.ndarray, cuv: np.ndarray, tol: float = 1e-5) -> np.ndarray:
    """Chart id per face: faces that share an edge and agree on the uv of both its ends are one piece of the unwrap."""
    nf = len(wfaces)
    parent = np.arange(nf)

    def find(a):
        while parent[a] != a:
            parent[a] = parent[parent[a]]
            a = parent[a]
        return a

    edge_first: dict = {}
    for fi in range(nf):
        for k in range(3):
            a, b = int(wfaces[fi, k]), int(wfaces[fi, (k + 1) % 3])
            ua, ub = cuv[fi, k], cuv[fi, (k + 1) % 3]
            key = (b, a)                               # the neighbour walks the same edge the other way round
            hit = edge_first.get(key)
            if hit is not None:
                for fj, ua2, ub2 in hit:
                    # on the neighbour, a is at its own corner with uv ua2 and b with ub2
                    if np.abs(ua - ub2).max() < tol and np.abs(ub - ua2).max() < tol:
                        ra, rb = find(fi), find(fj)
                        if ra != rb:
                            parent[rb] = ra
            edge_first.setdefault((a, b), []).append((fi, ua, ub))
    roots = np.array([find(i) for i in range(nf)])
    _, ids = np.unique(roots, return_inverse=True)
    return ids.reshape(-1)


def cluster(wpos, wfaces, cuv, cell: float, chart=None, fine=None):
    """Merge points that share a grid cell. Returns (pos (n, 3), faces (m, 3), corner uv (m, 3, 2)).
    fine: per point, how many times finer its grid is (1 = the given cell); points on grids of different fineness never merge."""
    if chart is None:
        chart = _corner_charts(wfaces, cuv)
    if fine is None:
        key = np.floor(wpos / cell).astype(np.int64)
    else:
        fine = np.asarray(fine, dtype=np.float64)
        key = np.concatenate([np.floor(wpos * fine[:, None] / cell).astype(np.int64), np.round(fine * 16).astype(np.int64)[:, None]], axis=1)
    _, cid = np.unique(key, axis=0, return_inverse=True)
    cid = cid.reshape(-1)
    n = int(cid.max()) + 1
    cnt = np.bincount(cid, minlength=n).astype(np.float64)
    npos = np.stack([np.bincount(cid, weights=wpos[:, k], minlength=n) for k in range(3)], axis=1) / cnt[:, None]
    f = cid[wfaces]
    keep = (f[:, 0] != f[:, 1]) & (f[:, 1] != f[:, 2]) & (f[:, 0] != f[:, 2])
    f, cuv, chart = f[keep], cuv[keep], chart[keep]
    # the uv of a corner is the mean over the corners of the same chart that merged into the same point
    ck = (f.reshape(-1) * (int(chart.max()) + 1) + np.repeat(chart, 3)).astype(np.int64)
    _, inv = np.unique(ck, return_inverse=True)
    inv = inv.reshape(-1)
    m = int(inv.max()) + 1
    c = np.bincount(inv, minlength=m).astype(np.float64)
    uvs = cuv.reshape(-1, 2)
    avg = np.stack([np.bincount(inv, weights=uvs[:, k], minlength=m) for k in range(2)], axis=1) / c[:, None]
    return npos, f, avg[inv].reshape(-1, 3, 2)


def _plane_quadrics(pos, faces, nv, boundary_weight: float, crease=None):
    p0, p1, p2 = pos[faces[:, 0]], pos[faces[:, 1]], pos[faces[:, 2]]
    n = np.cross(p1 - p0, p2 - p0)
    area = np.linalg.norm(n, axis=1)
    nn = n / np.maximum(area[:, None], 1e-20)
    d = -(nn * p0).sum(axis=1)
    plane = np.concatenate([nn, d[:, None]], axis=1)
    q = plane[:, :, None] * plane[:, None, :] * (area[:, None, None] * 0.5)
    Q = np.zeros((nv, 4, 4))
    for k in range(3):
        np.add.at(Q, faces[:, k], q)
    e = np.concatenate([faces[:, [0, 1]], faces[:, [1, 2]], faces[:, [2, 0]]])
    fid = np.concatenate([np.arange(len(faces))] * 3)
    key = e[:, 0] * nv + e[:, 1]
    rkey = e[:, 1] * nv + e[:, 0]
    bmask = ~np.isin(key, rkey)
    be, bf = e[bmask], fid[bmask]
    boundary = np.zeros(nv, dtype=bool)
    boundary[be.ravel()] = True
    if len(be):
        ev = pos[be[:, 1]] - pos[be[:, 0]]
        pn = np.cross(ev, nn[bf])
        pl = np.linalg.norm(pn, axis=1)
        pn = pn / np.maximum(pl[:, None], 1e-20)
        pd = -(pn * pos[be[:, 0]]).sum(axis=1)
        bp = np.concatenate([pn, pd[:, None]], axis=1)
        bq = bp[:, :, None] * bp[:, None, :] * (boundary_weight * np.maximum(pl, 1e-9) ** 2)[:, None, None]
        for k in range(2):
            np.add.at(Q, be[:, k], bq)
    # creases (the surface turns by more than CREASE_DEG across the edge) are held like borders: on a thin plate (a cap's peak, a
    # boot sole, a collar) sliding a point along the plate costs nothing by the face planes alone, and the plate's rim is too thin to
    # count, so without this the plate shrinks back into whatever it sticks out of
    order = np.argsort(key, kind="stable")
    skey = key[order]
    at = np.minimum(np.searchsorted(skey, rkey), len(skey) - 1)
    has = skey[at] == rkey
    partner = fid[order[at]]
    deg, cw = crease if crease is not None else (CREASE_DEG, CREASE_WEIGHT)
    sharp = has & (np.einsum("ij,ij->i", nn[fid], nn[partner]) < math.cos(math.radians(deg)))
    ce, cf = e[sharp], fid[sharp]
    if len(ce) and cw > 0:
        ev = pos[ce[:, 1]] - pos[ce[:, 0]]
        pn = np.cross(ev, nn[cf])
        pl = np.linalg.norm(pn, axis=1)
        pn = pn / np.maximum(pl[:, None], 1e-20)
        pd = -(pn * pos[ce[:, 0]]).sum(axis=1)
        cp = np.concatenate([pn, pd[:, None]], axis=1)
        cq = cp[:, :, None] * cp[:, None, :] * (cw * np.maximum(pl, 1e-9) ** 2)[:, None, None]
        for k in range(2):
            np.add.at(Q, ce[:, k], cq)
    return Q, boundary


def crease_edges(pos, faces, degrees: float = CREASE_DEG) -> np.ndarray:
    """The sharp edges of a mesh, as (k, 2, 3) segments: the edges two faces share and turn across by more than `degrees`, the ones
    the decimator holds like borders. Seam copies (the same point twice for two uv) are joined first, so a uv seam is not an edge."""
    pos = np.asarray(pos, dtype=np.float64)
    faces = np.asarray(faces, dtype=np.int64)
    _, first, wid = np.unique(np.round(pos / 1e-4).astype(np.int64), axis=0, return_index=True, return_inverse=True)
    wid = wid.reshape(-1)
    wp, wf = pos[first], wid[faces]
    ok = (wf[:, 0] != wf[:, 1]) & (wf[:, 1] != wf[:, 2]) & (wf[:, 0] != wf[:, 2])
    wf = wf[ok]
    if not len(wf):
        return np.zeros((0, 2, 3))
    n = np.cross(wp[wf[:, 1]] - wp[wf[:, 0]], wp[wf[:, 2]] - wp[wf[:, 0]])
    nn = n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-20)
    nv = len(wp)
    e = np.concatenate([wf[:, [0, 1]], wf[:, [1, 2]], wf[:, [2, 0]]])
    fid = np.concatenate([np.arange(len(wf))] * 3)
    key, rkey = e[:, 0] * nv + e[:, 1], e[:, 1] * nv + e[:, 0]
    order = np.argsort(key, kind="stable")
    skey = key[order]
    at = np.minimum(np.searchsorted(skey, rkey), len(skey) - 1)
    has = (skey[at] == rkey) & (e[:, 0] < e[:, 1])
    partner = fid[order[at]]
    sharp = has & (np.einsum("ij,ij->i", nn[fid], nn[partner]) < math.cos(math.radians(degrees)))
    se = e[sharp]
    return np.stack([wp[se[:, 0]], wp[se[:, 1]]], axis=1)


def _affine_uv(pts, uvs, p):
    """The uv at position p of the (extended) plane through a triangle whose corners have these positions and uvs."""
    e1, e2 = pts[1] - pts[0], pts[2] - pts[0]
    d = p - pts[0]
    a, b, c = e1 @ e1, e1 @ e2, e2 @ e2
    det = a * c - b * b
    if abs(det) < 1e-20:
        return uvs[0]
    r1, r2 = d @ e1, d @ e2
    s = (c * r1 - b * r2) / det
    t = (a * r2 - b * r1) / det
    return uvs[0] + s * (uvs[1] - uvs[0]) + t * (uvs[2] - uvs[0])


def decimate(pos, uv, faces, target_tris: int, progress=None, boundary_weight: float = 50.0, detail=None, crease=None):
    """(pos, uv, faces) of a mesh with at most about target_tris triangles. Input vertices are (position, uv) pairs; the result is too,
    with seam copies at the same position. uv may be None.
    detail: (z_from, grid, weight) or None. Points at or above z_from (the head) are clustered on a grid `grid` times finer, so the two
    sides of a thin part there (a cap's peak, an ear) never share a cell and fold into one sheet, and their collapse errors count
    `weight` times, so the head keeps more of the triangle budget.
    crease: (degrees, weight) or None for (CREASE_DEG, CREASE_WEIGHT). An edge the surface turns across by more than `degrees` is
    held like a border, `weight` strong; weight 0 turns it off."""
    pos = np.asarray(pos, dtype=np.float64)
    faces = np.asarray(faces, dtype=np.int64)
    uv = np.zeros((len(pos), 2)) if uv is None else np.asarray(uv, dtype=np.float64)
    key = np.round(pos / 1e-5).astype(np.int64)
    _, first, wid = np.unique(key, axis=0, return_index=True, return_inverse=True)
    wid = wid.reshape(-1)
    wpos = pos[first]
    wfaces = wid[faces]
    cuv = uv[faces]
    ok = (wfaces[:, 0] != wfaces[:, 1]) & (wfaces[:, 1] != wfaces[:, 2]) & (wfaces[:, 0] != wfaces[:, 2])
    wfaces, cuv = wfaces[ok], cuv[ok]
    if len(wfaces) > target_tris:
        pre = max(target_tris * 3, 3000)
        if len(wfaces) > pre * 1.3:
            diag = float(np.linalg.norm(wpos.max(axis=0) - wpos.min(axis=0)))
            lo, hi = diag / 2000.0, diag / 8.0
            best = None
            chart0 = _corner_charts(wfaces, cuv)
            fine0 = None
            if detail is not None:
                fine0 = np.where(wpos[:, 2] >= detail[0], float(detail[1]), 1.0)
            for _ in range(14):
                mid = (lo * hi) ** 0.5
                r = cluster(wpos, wfaces, cuv, mid, chart0, fine0)
                if len(r[1]) > pre:
                    lo = mid
                else:
                    hi = mid
                    best = r
            if best is None:
                best = cluster(wpos, wfaces, cuv, hi, chart0, fine0)
            wpos, wfaces, cuv = best
            if progress:
                progress("clustered to %d triangles" % len(wfaces))
        weight = None
        if detail is not None:
            weight = np.where(wpos[:, 2] >= detail[0], float(detail[2]), 1.0)
        wpos, wfaces, cuv = _qem(wpos, wfaces, cuv, target_tris, progress, boundary_weight, weight, crease)
    return _split(wpos, wfaces, cuv)


def _split(wpos, wfaces, cuv):
    """Back to (position, uv) vertices: one per distinct (point, uv) pair."""
    nf = len(wfaces)
    key = np.concatenate([wfaces.reshape(-1, 1).astype(np.float64), np.round(cuv.reshape(-1, 2) / 1e-6)], axis=1)
    _, first, inv = np.unique(key, axis=0, return_index=True, return_inverse=True)
    inv = inv.reshape(-1)
    pts = wfaces.reshape(-1)[first]
    uvs = cuv.reshape(-1, 2)[first]
    used = np.unique(wfaces)
    return wpos[pts], uvs, inv.reshape(nf, 3)


def _qem(pos, faces, cuv, target_tris, progress, boundary_weight, weight=None, crease=None):
    used = np.unique(faces)
    remap = np.full(len(pos), -1, dtype=np.int64)
    remap[used] = np.arange(len(used))
    pos, faces = pos[used].copy(), remap[faces]
    cuv = cuv.copy()
    nv = len(pos)
    Q, boundary = _plane_quadrics(pos, faces, nv, boundary_weight, crease)
    if weight is not None:
        Q *= np.asarray(weight, dtype=np.float64)[used][:, None, None]
    vfaces = [set() for _ in range(nv)]
    for fi, f in enumerate(faces):
        for v in f:
            vfaces[v].add(fi)
    face_v = [list(map(int, f)) for f in faces]
    alive = np.ones(len(faces), dtype=bool)
    ver = np.zeros(nv, dtype=np.int64)
    nalive = int(len(faces))

    def nbrs(v):
        s = set()
        for fi in vfaces[v]:
            s.update(face_v[fi])
        s.discard(v)
        return s

    def is_open_edge(a, b):
        return sum(1 for fi in vfaces[a] if b in face_v[fi]) == 1

    def best_move(a, b):
        q = Q[a] + Q[b]
        ba, bb = boundary[a], boundary[b]
        if ba and bb:
            if not is_open_edge(a, b):
                return None
            cands = [pos[a], pos[b]]
        elif ba:
            cands = [pos[a]]
        elif bb:
            cands = [pos[b]]
        else:
            cands = [pos[a], pos[b], (pos[a] + pos[b]) * 0.5]
        best = None
        for p in cands:
            h = np.append(p, 1.0)
            c = float(h @ q @ h)
            if best is None or c < best[0]:
                best = (c, p)
        return best

    def flips(a, b, p):
        for v in (a, b):
            for fi in vfaces[v]:
                fv = face_v[fi]
                if a in fv and b in fv:
                    continue
                pts = [pos[x] for x in fv]
                n0 = np.cross(pts[1] - pts[0], pts[2] - pts[0])
                pts2 = [p if x in (a, b) else pos[x] for x in fv]
                n1 = np.cross(pts2[1] - pts2[0], pts2[2] - pts2[0])
                l0, l1 = np.linalg.norm(n0), np.linalg.norm(n1)
                if l0 < 1e-14:
                    continue
                if l1 < 1e-14 or (n0 @ n1) / (l0 * l1) < 0.2:
                    return True
        return False

    heap = []
    edges = set()
    for f in face_v:
        for i in range(3):
            a, b = f[i], f[(i + 1) % 3]
            edges.add((a, b) if a < b else (b, a))
    for a, b in edges:
        m = best_move(a, b)
        if m is not None:
            heapq.heappush(heap, (m[0], a, b, ver[a], ver[b]))
    last = nalive
    while heap and nalive > target_tris:
        cost, a, b, va, vb = heapq.heappop(heap)
        if ver[a] != va or ver[b] != vb or not vfaces[a] or not vfaces[b]:
            continue
        m = best_move(a, b)
        if m is None:
            continue
        cost, p = m
        if flips(a, b, p):
            continue
        shared = vfaces[a] & vfaces[b]
        # the uv of every surviving corner at a or b, evaluated on its own triangle's mapping at the new position
        updates = []
        for v in (a, b):
            for fi in vfaces[v]:
                if fi in shared:
                    continue
                fv = face_v[fi]
                k = fv.index(v)
                updates.append((fi, k, _affine_uv(np.array([pos[x] for x in fv]), cuv[fi], p)))
        for fi in shared:
            alive[fi] = False
            nalive -= 1
            for v in face_v[fi]:
                vfaces[v].discard(fi)
        for fi, k, newuv in updates:
            cuv[fi, k] = newuv
        for fi in list(vfaces[a]):
            face_v[fi] = [b if x == a else x for x in face_v[fi]]
            vfaces[b].add(fi)
        vfaces[a] = set()
        pos[b] = p
        Q[b] = Q[a] + Q[b]
        boundary[b] = boundary[a] or boundary[b]
        ver[a] += 1
        ver[b] += 1
        for n in nbrs(b):
            mm = best_move(b, n)
            if mm is not None:
                x, y = (b, n) if b < n else (n, b)
                heapq.heappush(heap, (mm[0], x, y, ver[x], ver[y]))
        if progress and nalive < last - 400:
            last = nalive
            progress("decimating: %d triangles" % nalive)
    keep = np.nonzero(alive)[0]
    nf = np.array([face_v[i] for i in keep], dtype=np.int64).reshape(-1, 3)
    used = np.unique(nf)
    remap = np.full(nv, -1, dtype=np.int64)
    remap[used] = np.arange(len(used))
    return pos[used], remap[nf], cuv[keep]


def quick_reduce(pos, uv, faces, max_tris: int):
    """A lighter copy for drawing only: clustering without the edge collapse. Returns (pos, uv, faces) as (position, uv) vertices."""
    pos = np.asarray(pos, dtype=np.float64)
    faces = np.asarray(faces, dtype=np.int64)
    if len(faces) <= max_tris:
        return pos, np.asarray(uv, dtype=np.float64), faces
    uv = np.asarray(uv, dtype=np.float64)
    key = np.round(pos / 1e-5).astype(np.int64)
    _, first, wid = np.unique(key, axis=0, return_index=True, return_inverse=True)
    wid = wid.reshape(-1)
    wpos, wfaces, cuv = pos[first], wid[faces], uv[faces]
    ok = (wfaces[:, 0] != wfaces[:, 1]) & (wfaces[:, 1] != wfaces[:, 2]) & (wfaces[:, 0] != wfaces[:, 2])
    wfaces, cuv = wfaces[ok], cuv[ok]
    chart = _corner_charts(wfaces, cuv)
    diag = float(np.linalg.norm(wpos.max(axis=0) - wpos.min(axis=0)))
    lo, hi = diag / 2000.0, diag / 6.0
    best = None
    for _ in range(10):
        mid = (lo * hi) ** 0.5
        r = cluster(wpos, wfaces, cuv, mid, chart)
        if len(r[1]) > max_tris:
            lo = mid
        else:
            hi = mid
            best = r
    if best is None:
        best = cluster(wpos, wfaces, cuv, hi, chart)
    return _split(*best)

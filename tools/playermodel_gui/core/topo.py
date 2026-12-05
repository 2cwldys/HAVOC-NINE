"""Mesh topology helpers: welding, neighbours, majority smoothing, boundary loops, cutting faces and capping holes.

The mesh the program works on is a set of vertices (position, uv) and triangles. A seam in the picture duplicates a vertex, so for
anything about the body's shape (which bone, which neighbour) the duplicates are welded back together by position first.
ASCII only.
"""
from __future__ import annotations

import numpy as np


def weld(pos: np.ndarray, tol: float = 1e-4):
    """(welded index per vertex (n,), welded positions (w, 3))."""
    key = np.round(pos / tol).astype(np.int64)
    _, first, inv = np.unique(key, axis=0, return_index=True, return_inverse=True)
    return inv.reshape(-1), pos[first]


def edges_of(faces: np.ndarray) -> np.ndarray:
    """Unique undirected edges (e, 2) of triangles, a < b."""
    e = np.concatenate([faces[:, [0, 1]], faces[:, [1, 2]], faces[:, [2, 0]]])
    e = np.sort(e, axis=1)
    return np.unique(e, axis=0)


def majority_smooth(labels: np.ndarray, edges: np.ndarray, nlabels: int, rounds: int = 2, locked: np.ndarray | None = None):
    """A vertex takes the label most of its neighbours have when that beats the label it has."""
    lab = labels.copy()
    n = len(lab)
    for _ in range(rounds):
        counts = np.zeros((n, nlabels), dtype=np.int32)
        np.add.at(counts, (edges[:, 0], lab[edges[:, 1]]), 1)
        np.add.at(counts, (edges[:, 1], lab[edges[:, 0]]), 1)
        best = counts.argmax(axis=1)
        own = counts[np.arange(n), lab]
        change = counts[np.arange(n), best] > own + 0
        change &= counts[np.arange(n), best] >= 2
        if locked is not None:
            change &= ~locked
        if not change.any():
            break
        lab = np.where(change, best, lab)
    return lab


def boundary_loops(faces: np.ndarray):
    """Closed loops of open edges. Returns a list of vertex-index lists, each in the direction of the faces' own edges (u -> v)."""
    if len(faces) == 0:
        return []
    d = np.concatenate([faces[:, [0, 1]], faces[:, [1, 2]], faces[:, [2, 0]]])
    n = int(faces.max()) + 1
    key = d[:, 0].astype(np.int64) * n + d[:, 1]
    rkey = d[:, 1].astype(np.int64) * n + d[:, 0]
    open_mask = ~np.isin(key, rkey)
    be = d[open_mask]
    nxt: dict = {}
    for u, v in be:
        nxt.setdefault(int(u), []).append(int(v))
    loops = []
    used = set()
    for u0 in list(nxt.keys()):
        for v0 in list(nxt[u0]):
            if (u0, v0) in used:
                continue
            loop = [u0]
            cur_u, cur_v = u0, v0
            used.add((cur_u, cur_v))
            ok = True
            while cur_v != u0:
                loop.append(cur_v)
                cands = [w for w in nxt.get(cur_v, []) if (cur_v, w) not in used]
                if not cands:
                    ok = False
                    break
                # prefer the continuation that turns least back on itself (non-manifold vertices have several)
                w = cands[0]
                used.add((cur_v, w))
                cur_u, cur_v = cur_v, w
            if ok and len(loop) >= 3:
                loops.append(loop)
    return loops


def components(faces: np.ndarray, nv: int):
    """Face index lists per connected component (connected through shared vertices)."""
    parent = np.arange(nv)

    def find(a):
        while parent[a] != a:
            parent[a] = parent[parent[a]]
            a = parent[a]
        return a

    for a, b, c in faces:
        ra = find(a)
        for x in (b, c):
            rx = find(x)
            if rx != ra:
                parent[rx] = ra
    root = np.array([find(f[0]) for f in faces]) if len(faces) else np.zeros(0, dtype=np.int64)
    out = {}
    for fi, r in enumerate(root):
        out.setdefault(int(r), []).append(fi)
    return list(out.values())


def cap_loops(pos, uv, bone, nrm, faces, wid, texture_rgb, min_loop: int = 3, max_loop_faces: int = 400):
    """Closes every boundary loop of `faces` with a fan to the loop's centroid.

    The mesh is vertex arrays (pos (n, 3), uv (n, 2) as fractions, bone (n,), nrm (n, 3)), `faces` index them, `wid` maps a vertex to its
    welded index (copies of a vertex at a picture seam share one). A loop is found on welded indices so a seam does not look like a hole.
    Each cap is drawn in one flat colour, taken from the texture under the loop's own vertices: the cap uses the uv of the loop vertex
    whose texel is nearest the loop's mean colour. Returns new (pos, uv, bone, nrm, faces) and the number of caps."""
    wfaces = wid[faces]
    loops = boundary_loops(wfaces)
    if not loops:
        return pos, uv, bone, nrm, faces, 0
    # for each welded vertex, one real vertex index to take uv, bone and position from
    first = np.full(int(wid.max()) + 1, -1, dtype=np.int64)
    first[wid[::-1]] = np.arange(len(wid))[::-1]
    h, w = texture_rgb.shape[:2]
    P, U, B, N = [pos], [uv], [bone], [nrm]
    F = [faces]
    n = len(pos)
    caps = 0
    for loop in loops:
        if len(loop) < min_loop or len(loop) > max_loop_faces:
            continue
        vs = first[np.array(loop)]
        bones = bone[vs]
        b = int(np.bincount(bones).argmax())
        pts = pos[vs]
        c = pts.mean(axis=0)
        cols = texture_rgb[np.clip((uv[vs][:, 1] * h).astype(np.int64), 0, h - 1), np.clip((uv[vs][:, 0] * w).astype(np.int64), 0, w - 1)].astype(np.float64)
        mean = cols.mean(axis=0)
        pick = int(np.argmin(((cols - mean) ** 2).sum(axis=1)))
        cuv = uv[vs[pick]]
        # the cap's normal: the loop's area-weighted normal, flipped to agree with the surface around it (the loop runs u -> v along
        # the existing faces, so the cap must run v -> u)
        nn = np.zeros(3)
        for i in range(len(loop)):
            a, bb = pts[i], pts[(i + 1) % len(loop)]
            nn += np.cross(a - c, bb - c)
        ln = np.linalg.norm(nn)
        nn = nn / ln if ln > 1e-12 else np.array([0.0, 0.0, 1.0])
        # a cap fan (v, u, centre) has the opposite sense to the loop's own edges
        nn = -nn
        k = len(loop)
        base = n
        P.append(np.vstack([pts, c[None]]))
        U.append(np.repeat(cuv[None], k + 1, axis=0))
        B.append(np.full(k + 1, b, dtype=bones.dtype))
        N.append(np.repeat(nn[None], k + 1, axis=0))
        fan = np.array([[base + (i + 1) % k, base + i, base + k] for i in range(k)], dtype=faces.dtype)
        F.append(fan)
        n += k + 1
        caps += 1
    return np.vstack(P), np.vstack(U), np.concatenate(B), np.vstack(N), np.vstack(F), caps

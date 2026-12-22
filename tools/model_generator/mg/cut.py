"""The carved surface cut down to the triangle budget without ever joining two sheets of it.

The BMP generator's decimation starts by merging every point that shares a grid cell. On a carving that cell is three to four
voxels wide, as wide as the space between a sleeve and the waist or between a hand and the thigh, so the two sides of such a gap
were welded together and the gap closed. Here only edges collapse, from the full surface down (quadric errors, Garland and
Heckbert), and an edge collapses only when

    its two ends have exactly the two neighbours in common that its two triangles have (the link condition: the surface stays a
    surface of the same topology, so a gap stays a gap and no edge is ever shared by more than two triangles), and
    no triangle round it turns over or becomes a sliver, and
    both its ends are of one group (an arm and the body it hangs against are nearly one flat wall to the errors: without this the
    armpit between them slides down to the belt, and the arm is joined to the body by long triangles).

To be fast in numpy the collapses are done in rounds: of the cheapest edges, all those that are the cheapest of their
neighbourhood go at once (none touches another's triangles).
ASCII only.
"""
from __future__ import annotations

import numpy as np

SHARE = 0.35          # a round looks at this share of the edges, the cheapest
FAR = 3.0             # while the mesh has more than this many times the target's triangles ...
MORE = 4              # ... a round picks edges this many times, each time away from those already picked
TURN = 0.2            # a triangle may turn by at most this much (the cosine between its old and new normal)
SLIVER = 0.04         # a triangle's least quality after a collapse (4 sqrt(3) area / sum of squared edges; 1: equilateral)
EVEN = 1e-3           # a small cost for long edges, so flat places are cut evenly


def _expand(start, count, which):
    """The entries of CSR rows `which`: (the position in `which` of each entry, the entry's index)."""
    n = count[which]
    own = np.repeat(np.arange(len(which)), n)
    first = np.repeat(start[which] - np.concatenate([[0], np.cumsum(n)[:-1]]), n) if len(which) else np.zeros(0, np.int64)
    return own, first + np.arange(len(own))


def _quadrics(P, F, weight):
    p0, p1, p2 = P[F[:, 0]], P[F[:, 1]], P[F[:, 2]]
    n = np.cross(p1 - p0, p2 - p0)
    a = np.linalg.norm(n, axis=1)
    nn = n / np.maximum(a, 1e-20)[:, None]
    d = -(nn * p0).sum(axis=1)
    pl = np.concatenate([nn, d[:, None]], axis=1)
    q = (pl[:, :, None] * pl[:, None, :] * (0.5 * a)[:, None, None]).reshape(-1, 16)
    Q = np.zeros((len(P), 16))
    area = np.zeros(len(P))
    for k in range(3):
        for c in range(16):
            Q[:, c] += np.bincount(F[:, k], weights=q[:, c], minlength=len(P))
        area += np.bincount(F[:, k], weights=0.5 * a, minlength=len(P))
    if weight is not None:
        Q *= weight[:, None]
        area = area * weight
    return Q.reshape(-1, 4, 4), area


def _place(P, Q, area, a, b):
    """The best point for every edge (a, b) and its cost."""
    q = Q[a] + Q[b]
    pa, pb = P[a], P[b]
    mid = 0.5 * (pa + pb)
    L2 = ((pa - pb) ** 2).sum(axis=1)
    A = q[:, :3, :3]
    tr = np.trace(A, axis1=1, axis2=2)
    reg = (1e-3 * tr + 1e-12)[:, None, None] * np.eye(3)[None]
    # the minimum of the quadric, held lightly to the edge's middle (flat and straight places have no single minimum)
    rhs = -(q[:, :3, 3] + np.einsum("nij,nj->ni", A, mid))
    best = mid + np.linalg.solve(A + reg, rhs[:, :, None])[:, :, 0]
    far = ((best - mid) ** 2).sum(axis=1) > L2
    best[far] = mid[far]

    def cost(p):
        h = np.concatenate([p, np.ones((len(p), 1))], axis=1)
        return np.einsum("ni,nij,nj->n", h, q, h)
    cs = np.stack([cost(best), cost(pa), cost(pb)])
    pick = cs.argmin(axis=0)
    p = np.where((pick == 0)[:, None], best, np.where((pick == 1)[:, None], pa, pb))
    c = cs.min(axis=0)
    return p, np.maximum(c, 0.0) + EVEN * L2 * (area[a] + area[b])


def _tri(P0, P1, P2):
    n = np.cross(P1 - P0, P2 - P0)
    l2 = ((P1 - P0) ** 2).sum(1) + ((P2 - P1) ** 2).sum(1) + ((P0 - P2) ** 2).sum(1)
    return n, 2.0 * np.sqrt(3.0) * np.linalg.norm(n, axis=1) / np.maximum(l2, 1e-20)


def cut(pos, faces, target: int, weight=None, progress=None, group=None, hold=(), reach=None):
    """(points, triangles) with at most `target` triangles where the rules allow it. weight (n,): how many times a point's
    errors count (the head's count more, so it keeps more of the budget). group (n,): a number per point; then the groups of the points
    that are left are returned as well. hold: groups whose points merge but never move (the ring an arm hangs from stays at its height).
    reach: held points farther apart than this do not merge (the ring stays round: down to one point, a hole opens over the armpit)."""
    P = np.asarray(pos, dtype=np.float64).copy()
    F = np.asarray(faces, dtype=np.int64).copy()
    Q, area = _quadrics(P, F, None if weight is None else np.asarray(weight, dtype=np.float64))
    n = len(P)
    stuck = 0
    share = SHARE
    while len(F) > target:
        # the edges, their triangles counted
        he = np.concatenate([F[:, [0, 1]], F[:, [1, 2]], F[:, [2, 0]]])
        he.sort(axis=1)
        key = he[:, 0] * n + he[:, 1]
        uk, cnt = np.unique(key, return_counts=True)
        a, b = uk // n, uk % n
        # neighbours and triangles of every point, as rows
        da, db = np.concatenate([a, b]), np.concatenate([b, a])
        o = np.lexsort((db, da))
        da, db = da[o], db[o]
        ncount = np.bincount(da, minlength=n)
        nstart = np.concatenate([[0], np.cumsum(ncount)[:-1]])
        dkey = da * n + db
        fv = F.reshape(-1)
        fo = np.argsort(fv, kind="stable")
        fcount = np.bincount(fv, minlength=n)
        fstart = np.concatenate([[0], np.cumsum(fcount)[:-1]])
        fid = fo // 3

        p, c = _place(P, Q, area, a, b)
        c[cnt != 2] = np.inf
        if group is not None:
            c[group[a] != group[b]] = np.inf
            if len(hold):
                q = np.isin(group[a], hold)
                p[q] = P[b[q]]
                if reach is not None:
                    c[q & (np.linalg.norm(P[a] - P[b], axis=1) > reach)] = np.inf
        m = min(len(c), max(64, int(share * len(c))))
        cand = np.argpartition(c, m - 1)[:m]
        cand = cand[np.isfinite(c[cand])]
        cand = cand[np.argsort(c[cand], kind="stable")]
        ca, cb, cp = a[cand], b[cand], p[cand]
        good = np.ones(len(cand), dtype=bool)
        # the link condition: exactly two common neighbours
        own, ent = _expand(nstart, ncount, ca)
        k2 = cb[own] * n + db[ent]
        at = np.minimum(np.searchsorted(dkey, k2), len(dkey) - 1)
        good &= np.bincount(own[dkey[at] == k2], minlength=len(cand)) == 2
        # no triangle turned over, no sliver made
        for me, other in ((ca, cb), (cb, ca)):
            own, ent = _expand(fstart, fcount, me)
            t = F[fid[ent]]
            stays = ~(t == other[own][:, None]).any(axis=1)
            own, t = own[stays], t[stays]
            T = P[t]
            N = np.where((t == me[own][:, None])[:, :, None], cp[own][:, None, :], T)
            n0, q0 = _tri(T[:, 0], T[:, 1], T[:, 2])
            n1, q1 = _tri(N[:, 0], N[:, 1], N[:, 2])
            dot = (n0 * n1).sum(1) / np.maximum(np.linalg.norm(n0, axis=1) * np.linalg.norm(n1, axis=1), 1e-20)
            bad = (dot < TURN) | ((q1 < SLIVER) & (q1 < q0))
            good &= np.bincount(own[bad], minlength=len(cand)) == 0
        cand, ca, cb, cp = cand[good], ca[good], cb[good], cp[good]
        if not len(cand):
            if share >= 1.0:
                break
            share = min(1.0, share * 2)
            continue
        # the cheapest of their neighbourhoods (rank: the place in the order of cost)
        rank = np.arange(len(cand))
        none = len(cand)
        open_ = np.ones(len(cand), dtype=bool)
        picked = []
        for _ in range(MORE if len(F) > FAR * target else 1):
            r_ = np.where(open_, rank, none)
            m1 = np.full(n, none)
            np.minimum.at(m1, ca, r_)
            np.minimum.at(m1, cb, r_)
            m2 = m1.copy()
            np.minimum.at(m2, da, m1[db])
            got = np.nonzero(open_ & (m2[ca] == rank) & (m2[cb] == rank))[0]
            if not len(got):
                break
            picked.append(got)
            # the neighbourhoods of these are done with for this round
            hit = np.zeros(n, dtype=bool)
            hit[ca[got]] = hit[cb[got]] = True
            near = hit.copy()
            near[da[hit[db]]] = True
            open_ &= ~(near[ca] | near[cb])
        go = np.sort(np.concatenate(picked))[:max(1, (len(F) - target + 1) // 2)]
        ga, gb, gp = ca[go], cb[go], cp[go]
        P[gb] = gp
        Q[gb] += Q[ga]
        area[gb] += area[ga]
        to = np.arange(n)
        to[ga] = gb
        F = to[F]
        F = F[(F[:, 0] != F[:, 1]) & (F[:, 1] != F[:, 2]) & (F[:, 0] != F[:, 2])]
        stuck = stuck + 1 if len(go) < 2 else 0
        if stuck > 400:
            break
        if progress:
            progress("cut down: %d triangles" % len(F))
    used = np.unique(F)
    re = np.full(n, -1, dtype=np.int64)
    re[used] = np.arange(len(used))
    if group is not None:
        return P[used], re[F], np.asarray(group)[used]
    return P[used], re[F]

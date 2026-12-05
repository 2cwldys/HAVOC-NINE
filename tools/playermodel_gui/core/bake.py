"""The picture, baked from the original mesh onto the cut-down one.

Cutting a mesh down moves its points, and the picture mapping it carries over drifts with them: on a Meshy mesh (a hundred thousand
tiny pieces of unwrap) pieces fold, flip and overlap, and the full picture laid on the cut-down mesh comes out torn and smeared. So the
cut-down mesh gets a picture layout of its own (core/unwrap.py) and the picture is BAKED into it: every texel of the new picture is
walked back to the point it covers on the cut-down surface, and from there to the ORIGINAL surface, whose picture gives the colour.

From the cut-down surface to the original: a ray along the cut-down surface's SMOOTH normal (blended across each triangle from its
corners), both ways, the nearest hit on an original triangle facing the same way. This is how every baking program does it ("cage"
or "ray distance"): the smooth normal changes gradually over the surface, so the mapping does too. The nearest point is the fallback,
only for rays that hit nothing within reach: taken everywhere, it jumps wherever two original surfaces are about as near (an armpit,
a fold, under a cap's brim) and the jumps come out as spikes and grain.

The original picture is read at its full size, the texel under each hit: SUPER x SUPER rays per texel are averaged, so a fine weave
averages into its colour. Never from a mipmap: an AI-made picture is cut into islands only a few texels wide, and a smaller level
blends every island with its neighbours and the gaps between them, which comes out as brown mud.

numpy only. ASCII only.
"""
from __future__ import annotations

import numpy as np
from PIL import Image

SUPER = 3  # rays per texel side
CHUNK = 40000

def _grid(centroids: np.ndarray, cell: float):
    lo = centroids.min(axis=0)
    key = np.floor((centroids - lo) / cell).astype(np.int64)
    dims = key.max(axis=0) + 3
    flat = (key[:, 0] + 1) + dims[0] * ((key[:, 1] + 1) + dims[1] * (key[:, 2] + 1))
    order = np.argsort(flat, kind="stable")
    return order, flat[order], dims, lo


def _closest_on(q, a, b, c):
    """Barycentric weights of the point of each triangle (a, b, c) nearest each q (pressed onto its plane, then into the triangle),
    and the squared distance to it."""
    v0, v1, v2 = b - a, c - a, q - a
    d00 = np.einsum("ij,ij->i", v0, v0)
    d01 = np.einsum("ij,ij->i", v0, v1)
    d11 = np.einsum("ij,ij->i", v1, v1)
    d20 = np.einsum("ij,ij->i", v2, v0)
    d21 = np.einsum("ij,ij->i", v2, v1)
    den = d00 * d11 - d01 * d01
    ok = np.abs(den) > 1e-24
    den = np.where(ok, den, 1.0)
    w1 = np.clip(np.where(ok, (d11 * d20 - d01 * d21) / den, 1.0 / 3.0), 0.0, 1.0)
    w2 = np.clip(np.where(ok, (d00 * d21 - d01 * d20) / den, 1.0 / 3.0), 0.0, 1.0)
    s = np.maximum(w1 + w2, 1.0)
    w1, w2 = w1 / s, w2 / s
    w0 = 1.0 - w1 - w2
    p = w0[:, None] * a + w1[:, None] * b + w2[:, None] * c
    return w0, w1, w2, np.einsum("ij,ij->i", p - q, p - q)


def _search(points, pnorm, tri, fn, cell, grid, pen):
    """For each point the original triangle nearest it of all those in the 27 grid cells around it: (index, weights, squared
    distance, with the penalty added for a triangle facing away). A result within one cell is the true nearest."""
    order, sflat, dims, lo = grid
    n = len(points)
    best = np.full(n, np.inf)
    out = np.zeros(n, dtype=np.int64)
    W = np.full((n, 3), 1.0 / 3.0)
    key = np.clip(np.floor((points - lo) / cell).astype(np.int64), -1, dims - 2)
    for a in (-1, 0, 1):
        for b in (-1, 0, 1):
            for c in (-1, 0, 1):
                flat = (key[:, 0] + 1 + a) + dims[0] * ((key[:, 1] + 1 + b) + dims[1] * (key[:, 2] + 1 + c))
                start = np.searchsorted(sflat, flat, side="left")
                end = np.searchsorted(sflat, flat, side="right")
                live = np.nonzero(start < end)[0]
                k = 0
                while len(live):
                    idx = order[start[live] + k]
                    t = tri[idx]
                    w0, w1, w2, d = _closest_on(points[live], t[:, 0], t[:, 1], t[:, 2])
                    d = np.where(np.einsum("ij,ij->i", fn[idx], pnorm[live]) > 0.1, d, d + pen)
                    take = d < best[live]
                    sel = live[take]
                    best[sel] = d[take]
                    out[sel] = idx[take]
                    W[sel] = np.stack([w0[take], w1[take], w2[take]], axis=1)
                    k += 1
                    live = live[start[live] + k < end[live]]
    return out, W, best


def _nearest(points, pnorm, tri, fn, cells, grids):
    """The nearest original triangle for each point: searched on the finest grid, and again on a grid three times coarser for every
    point whose answer is not yet sure (further than one cell), up to the coarsest. Returns (triangle index (n,), weights (n, 3))."""
    pen = 4.0 * cells[0] * cells[0]
    out, W, best = _search(points, pnorm, tri, fn, cells[0], grids[0], pen)
    for cell, grid in zip(cells[1:], grids[1:]):
        open_ = np.nonzero(best > (cell / 3.0) ** 2)[0]
        if not len(open_):
            break
        o2, w2, b2 = _search(points[open_], pnorm[open_], tri, fn, cell, grid, pen)
        better = b2 < best[open_]
        sel = open_[better]
        out[sel], W[sel], best[sel] = o2[better], w2[better], b2[better]
    return out, W


def _register(tri: np.ndarray, cell: float):
    """Every triangle listed in every grid cell its bounding box touches: (triangle ids, cell keys) sorted by key, dims, origin."""
    lo = tri.reshape(-1, 3).min(axis=0) - 1e-6
    tmin = np.floor((tri.min(axis=1) - lo) / cell).astype(np.int64)
    tmax = np.floor((tri.max(axis=1) - lo) / cell).astype(np.int64)
    dims = tmax.max(axis=0) + 1
    span = tmax - tmin
    ids, keys = [], []
    for dx in range(int(span[:, 0].max()) + 1):
        for dy in range(int(span[:, 1].max()) + 1):
            for dz in range(int(span[:, 2].max()) + 1):
                i = np.nonzero((span[:, 0] >= dx) & (span[:, 1] >= dy) & (span[:, 2] >= dz))[0]
                if not len(i):
                    continue
                ids.append(i)
                keys.append((tmin[i, 0] + dx) + dims[0] * ((tmin[i, 1] + dy) + dims[1] * (tmin[i, 2] + dz)))
    ids = np.concatenate(ids)
    keys = np.concatenate(keys)
    order = np.argsort(keys, kind="stable")
    return ids[order], keys[order], dims, lo


def _ray_hits(o, d, a, b, c):
    """Moller-Trumbore for rays (o, d) against triangles (a, b, c), both sides: (t, u, v, hit)."""
    e1, e2 = b - a, c - a
    pv = np.cross(d, e2)
    det = np.einsum("ij,ij->i", e1, pv)
    ok = np.abs(det) > 1e-14
    inv = 1.0 / np.where(ok, det, 1.0)
    tv = o - a
    u = np.einsum("ij,ij->i", tv, pv) * inv
    qv = np.cross(tv, e1)
    v = np.einsum("ij,ij->i", d, qv) * inv
    t = np.einsum("ij,ij->i", e2, qv) * inv
    eps = 1e-6
    hit = ok & (u >= -eps) & (v >= -eps) & (u + v <= 1.0 + eps)
    return t, u, v, hit


def _cast(o, d, tri, fn, reg, cell, maxd):
    """For each ray the nearest hit (either way along it, within maxd) on an original triangle facing the ray's way; a hit on one
    facing away counts only when nothing facing the right way is hit. Returns (triangle index or -1, weights (n, 3))."""
    ids, keys, dims, lo = reg
    n = len(o)
    best = np.full(n, np.inf)
    hit_tri = np.full(n, -1, dtype=np.int64)
    W = np.zeros((n, 3))
    step = 0.5 * cell
    for t0 in np.arange(-maxd, maxd + step * 0.5, step):
        c = np.floor((o + d * t0 - lo) / cell).astype(np.int64)
        valid = np.all((c >= 0) & (c < dims), axis=1)
        key = c[:, 0] + dims[0] * (c[:, 1] + dims[1] * c[:, 2])
        start = np.searchsorted(keys, key, side="left")
        end = np.searchsorted(keys, key, side="right")
        live = np.nonzero(valid & (start < end))[0]
        k = 0
        while len(live):
            ti = ids[start[live] + k]
            t, u, v, h = _ray_hits(o[live], d[live], tri[ti, 0], tri[ti, 1], tri[ti, 2])
            h &= np.abs(t) <= maxd
            score = np.abs(t) + np.where(np.einsum("ij,ij->i", fn[ti], d[live]) > 0.0, 0.0, 4.0 * maxd)
            better = h & (score < best[live])
            sel = live[better]
            best[sel] = score[better]
            hit_tri[sel] = ti[better]
            W[sel, 0] = 1.0 - u[better] - v[better]
            W[sel, 1] = u[better]
            W[sel, 2] = v[better]
            k += 1
            live = live[start[live] + k < end[live]]
    return hit_tri, W


def _smooth_normals(pos, faces):
    """Per vertex, the area-weighted normal of the faces around its POSITION (copies at a seam share one)."""
    key = np.round(pos / 1e-5).astype(np.int64)
    _, wid = np.unique(key, axis=0, return_inverse=True)
    wid = wid.reshape(-1)
    fnr = np.cross(pos[faces[:, 1]] - pos[faces[:, 0]], pos[faces[:, 2]] - pos[faces[:, 0]])
    acc = np.zeros((int(wid.max()) + 1, 3))
    for k in range(3):
        np.add.at(acc, wid[faces[:, k]], fnr)
    acc /= np.maximum(np.linalg.norm(acc, axis=1, keepdims=True), 1e-20)
    return acc[wid]


def texel_faces(new_uv, new_faces, size: int) -> np.ndarray:
    """(size, size) int: the face each texel's centre lies in, -1 where none (the gaps between the pieces of the layout)."""
    out = np.full((size, size), -1, dtype=np.int64)
    new_uv = np.asarray(new_uv, dtype=np.float64)
    for fi, f in enumerate(np.asarray(new_faces)):
        uvs = new_uv[f] * size
        x0, x1 = max(int(np.floor(uvs[:, 0].min())), 0), min(int(np.ceil(uvs[:, 0].max())), size - 1)
        y0, y1 = max(int(np.floor(uvs[:, 1].min())), 0), min(int(np.ceil(uvs[:, 1].max())), size - 1)
        if x1 < x0 or y1 < y0:
            continue
        xs, ys = np.meshgrid(np.arange(x0, x1 + 1) + 0.5, np.arange(y0, y1 + 1) + 0.5)
        (ax, ay), (bx, by), (cx, cy) = uvs
        den = (by - cy) * (ax - cx) + (cx - bx) * (ay - cy)
        if abs(den) < 1e-12:
            continue
        l1 = ((by - cy) * (xs - cx) + (cx - bx) * (ys - cy)) / den
        l2 = ((cy - ay) * (xs - cx) + (ax - cx) * (ys - cy)) / den
        inside = (l1 >= -0.02) & (l2 >= -0.02) & (1.0 - l1 - l2 >= -0.02)
        yy, xx = (ys[inside] - 0.5).astype(np.int64), (xs[inside] - 0.5).astype(np.int64)
        out[yy, xx] = fi
    return out


def bake(src_pos, src_uv, src_faces, src_img: Image.Image, new_pos, new_uv, new_faces, size: int = 512, log=print,
         nearest_faces=None) -> np.ndarray:
    """RGB uint8 (size, size, 3). src_uv / new_uv are 0..1 with (0, 0) at the top left, rows downward, as the rest of the program has
    them. nearest_faces (bool per new face): those faces take the nearest point of the original for every texel, no ray at all (the
    self-repair's second try at faces the rays got wrong)."""
    size = int(size)
    src_pos = np.asarray(src_pos, dtype=np.float64)
    src_faces = np.asarray(src_faces)
    src_uv = np.asarray(src_uv, dtype=np.float64)
    tex = np.asarray(src_img.convert("RGB"))
    th, tw = tex.shape[:2]

    tri = src_pos[src_faces]
    fn = np.cross(tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0])
    fn /= np.maximum(np.linalg.norm(fn, axis=1, keepdims=True), 1e-12)
    cent = tri.mean(axis=1)
    edge = float(np.median(np.linalg.norm(tri[:, 1] - tri[:, 0], axis=1)))
    extent = float(np.linalg.norm(cent.max(axis=0) - cent.min(axis=0)))
    cell = max(3.0 * edge, extent / 400.0)
    cells = [cell * 3.0 ** k for k in range(5)]
    grids = [_grid(cent, c) for c in cells]
    reg = _register(tri, cell)
    log("baking the picture: %d original triangles onto %d" % (len(src_faces), len(new_faces)))

    new_pos = np.asarray(new_pos, dtype=np.float64)
    new_uv = np.asarray(new_uv, dtype=np.float64)
    new_faces = np.asarray(new_faces)
    nfn = np.cross(new_pos[new_faces[:, 1]] - new_pos[new_faces[:, 0]], new_pos[new_faces[:, 2]] - new_pos[new_faces[:, 0]])
    nfn /= np.maximum(np.linalg.norm(nfn, axis=1, keepdims=True), 1e-12)
    vn = _smooth_normals(new_pos, new_faces)

    # how far the cut-down surface strays from the original: the reach of the rays
    vn_near, vW = _nearest(new_pos, vn, tri, fn, cells, grids)
    vq = (vW[:, :, None] * tri[vn_near]).sum(axis=1)
    off = np.linalg.norm(vq - new_pos, axis=1)
    maxd = float(np.clip(1.5 * np.percentile(off, 99.5) + cell, 2.0 * cell, 0.05 * extent))

    s_uv = src_uv[src_faces]

    S = size * SUPER
    acc = np.zeros((size, size, 3), dtype=np.float64)
    cnt = np.zeros((size, size), dtype=np.float64)
    pts, pix, nrm, owner = [], [], [], []
    for fi, f in enumerate(new_faces):
        uvs = new_uv[f] * S
        x0 = max(int(np.floor(uvs[:, 0].min())), 0)
        x1 = min(int(np.ceil(uvs[:, 0].max())), S - 1)
        y0 = max(int(np.floor(uvs[:, 1].min())), 0)
        y1 = min(int(np.ceil(uvs[:, 1].max())), S - 1)
        if x1 < x0 or y1 < y0:
            continue
        xs, ys = np.meshgrid(np.arange(x0, x1 + 1) + 0.5, np.arange(y0, y1 + 1) + 0.5)
        xs, ys = xs.ravel(), ys.ravel()
        (ax, ay), (bx, by), (cx, cy) = uvs
        den = (by - cy) * (ax - cx) + (cx - bx) * (ay - cy)
        if abs(den) < 1e-12:
            continue
        l1 = ((by - cy) * (xs - cx) + (cx - bx) * (ys - cy)) / den
        l2 = ((cy - ay) * (xs - cx) + (ax - cx) * (ys - cy)) / den
        l3 = 1.0 - l1 - l2
        inside = (l1 >= -0.02) & (l2 >= -0.02) & (l3 >= -0.02)  # a hair outside, so no seam texel stays empty
        if not inside.any():
            continue
        l1, l2, l3 = np.clip(l1[inside], 0, 1), np.clip(l2[inside], 0, 1), np.clip(l3[inside], 0, 1)
        s = l1 + l2 + l3
        l1, l2, l3 = l1 / s, l2 / s, l3 / s
        p = new_pos[f]
        pts.append(l1[:, None] * p[0] + l2[:, None] * p[1] + l3[:, None] * p[2])
        nv = l1[:, None] * vn[f[0]] + l2[:, None] * vn[f[1]] + l3[:, None] * vn[f[2]]
        bad = np.einsum("ij,j->i", nv, nfn[fi]) <= 0.05   # a corner normal against its face (a fold): the face normal
        nv[bad] = nfn[fi]
        nrm.append(nv / np.maximum(np.linalg.norm(nv, axis=1, keepdims=True), 1e-12))
        pix.append(np.stack([xs[inside] // SUPER, ys[inside] // SUPER], axis=1).astype(np.int64))
        owner.append(np.full(len(pix[-1]), fi, dtype=np.int64))
    if not pts:
        raise ValueError("the cut-down mesh has no picture mapping to bake into")
    pts = np.concatenate(pts)
    pix = np.concatenate(pix)
    nrm = np.concatenate(nrm)
    owner = np.concatenate(owner)
    near_only = np.zeros(len(pts), dtype=bool) if nearest_faces is None else np.asarray(nearest_faces, dtype=bool)[owner]
    missed = 0
    for a in range(0, len(pts), CHUNK):
        q, dn = pts[a:a + CHUNK], nrm[a:a + CHUNK]
        hit, W = _cast(q, dn, tri, fn, reg, cell, maxd)
        hit[near_only[a:a + CHUNK]] = -1
        miss = np.nonzero(hit < 0)[0]
        if len(miss):
            missed += int((~near_only[a:a + CHUNK][miss]).sum())
            m_near, m_W = _nearest(q[miss], dn[miss], tri, fn, cells, grids)
            hit[miss] = m_near
            W[miss] = m_W
        t = s_uv[hit]
        uv = W[:, 0:1] * t[:, 0] + W[:, 1:2] * t[:, 1] + W[:, 2:3] * t[:, 2]
        u = np.clip((np.mod(uv[:, 0], 1.0) * tw).astype(np.int64), 0, tw - 1)
        v = np.clip((np.mod(uv[:, 1], 1.0) * th).astype(np.int64), 0, th - 1)
        col = tex[v, u].astype(np.float64)
        np.add.at(acc, (pix[a:a + CHUNK, 1], pix[a:a + CHUNK, 0]), col)
        np.add.at(cnt, (pix[a:a + CHUNK, 1], pix[a:a + CHUNK, 0]), 1.0)
    covered = cnt > 0
    out = np.zeros((size, size, 3), dtype=np.float64)
    out[covered] = acc[covered] / cnt[covered][:, None]
    # texels no triangle covers take the nearest covered colour: bilinear reads and mip levels never meet black
    fill = covered.copy()
    for _ in range(24):
        if fill.all():
            break
        grown = np.zeros_like(out)
        weight = np.zeros(fill.shape)
        for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            grown += np.roll(np.roll(out * fill[..., None], dy, axis=0), dx, axis=1)
            weight += np.roll(np.roll(fill.astype(np.float64), dy, axis=0), dx, axis=1)
        new = (~fill) & (weight > 0)
        out[new] = grown[new] / weight[new][:, None]
        fill = fill | new
    if not fill.all() and covered.any():
        out[~fill] = out[covered].mean(axis=0)
    log("picture baked: %.0f%% of the texels covered; rays reach %.2f units, %.1f%% found nothing and took the nearest point"
        % (100.0 * covered.mean(), maxd, 100.0 * missed / max(len(pts), 1)))
    return np.clip(out + 0.5, 0, 255).astype(np.uint8)

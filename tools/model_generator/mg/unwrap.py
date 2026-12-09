"""A new picture layout for the cut-down mesh, so the picture can be baked onto it cleanly.

A copy of tools/playermodel_gui/core/unwrap.py (the two tools keep their own copies; change both).

Cutting a mesh down drags its points, and the picture mapping it carries over from the original drags with them: pieces of the layout
fold over, flip, and land on top of one another, so two parts of the body share the same texels and the bake writes both into them.
The cut-down mesh is therefore given a layout of its own:

 1. Charts. The surface is grown into pieces whose faces all look about the same way (within CONE_DEG of the piece's mean direction),
    never across a region border (the head is its own region), at most MAX_FACES faces each.
 2. Flattening. Each chart is laid flat with least squares conformal maps (angles kept, so the picture is not sheared). A chart that
    comes out with a flipped face, or lying partly on itself, is split in two along its long axis and tried again; one that still
    fails is projected flat onto its mean plane.
 3. Size. Each chart gets texture area in proportion to its surface area, times the square of its region's weight (the head gets
    more texels per unit than the body, as the face is what people look at).
 4. Packing. The charts are placed, largest first, like pieces in a game of falling blocks: each goes where its bottom edge rests
    lowest on what is already placed, turned or not, with PAD_TEXELS of gap on every side. The whole layout is scaled until it fills
    the square.

numpy only (no scipy, no mesh library). ASCII only.
"""
from __future__ import annotations

import math

import numpy as np

CONE_DEG = 55.0
MAX_FACES = 260
PAD_TEXELS = 2


def _weld(pos, tol=1e-5):
    key = np.round(pos / tol).astype(np.int64)
    _, inv = np.unique(key, axis=0, return_inverse=True)
    return inv.reshape(-1)


def _face_normals(pos, faces):
    n = np.cross(pos[faces[:, 1]] - pos[faces[:, 0]], pos[faces[:, 2]] - pos[faces[:, 0]])
    a = np.linalg.norm(n, axis=1)
    return n / np.maximum(a, 1e-20)[:, None], 0.5 * a


def _adjacency(wf):
    """Face neighbours: two faces are neighbours across an edge they run along in opposite directions (the two sides of a sheet,
    folded back on itself by the cut-down, are never neighbours, so each side gets its own picture)."""
    nf = len(wf)
    a = np.concatenate([wf[:, 0], wf[:, 1], wf[:, 2]]).astype(np.int64)
    b = np.concatenate([wf[:, 1], wf[:, 2], wf[:, 0]]).astype(np.int64)
    fi = np.tile(np.arange(nf), 3)
    M = int(wf.max()) + 1
    fwd = {}
    for k, (x, y) in enumerate(zip(a.tolist(), b.tolist())):
        fwd.setdefault(x * M + y, []).append(int(fi[k]))
    nb = [[] for _ in range(nf)]
    for key, fs in fwd.items():
        x, y = divmod(key, M)
        back = fwd.get(y * M + x)
        if not back or x > y:
            continue
        for f1 in fs:
            for f2 in back:
                if f1 != f2:
                    nb[f1].append(f2)
                    nb[f2].append(f1)
    return nb


def _charts(fn, area, nb, region):
    cosl = math.cos(math.radians(CONE_DEG))
    chart = np.full(len(fn), -1, dtype=np.int64)
    out = []
    for seed in np.argsort(-area):
        if chart[seed] >= 0:
            continue
        cid = len(out)
        members = [int(seed)]
        chart[seed] = cid
        acc = fn[seed] * area[seed]
        mean = fn[seed]
        frontier = list(nb[seed])
        head = 0
        while head < len(frontier) and len(members) < MAX_FACES:
            f = frontier[head]
            head += 1
            if chart[f] >= 0 or region[f] != region[seed]:
                continue
            if float(fn[f] @ mean) < cosl:
                continue
            chart[f] = cid
            members.append(f)
            acc = acc + fn[f] * area[f]
            mean = acc / max(np.linalg.norm(acc), 1e-20)
            frontier.extend(nb[f])
        out.append(np.array(members, dtype=np.int64))
    # a chart of a few faces (a sliver at a fold) joins the neighbouring chart that looks most its way, if any looks within 85 deg
    cos85 = math.cos(math.radians(85.0))
    for _ in range(3):
        means = np.array([(fn[c] * area[c][:, None]).sum(axis=0) for c in out])
        means /= np.maximum(np.linalg.norm(means, axis=1, keepdims=True), 1e-20)
        moved = False
        for cid, c in enumerate(out):
            if len(c) == 0 or len(c) >= 6:
                continue
            cand = {int(chart[g]) for f in c for g in nb[f]} - {cid}
            cand = [k for k in cand if len(out[k]) and region[out[k][0]] == region[c[0]]]
            if not cand:
                continue
            k = max(cand, key=lambda k: float(means[k] @ means[cid]))
            if float(means[k] @ means[cid]) < cos85 or len(out[k]) + len(c) > MAX_FACES + 40:
                continue
            out[k] = np.concatenate([out[k], c])
            chart[c] = k
            out[cid] = c[:0]
            moved = True
        if not moved:
            break
    return [c for c in out if len(c)]


def _basis(nrm):
    a = np.array([1.0, 0.0, 0.0]) if abs(nrm[0]) < 0.9 else np.array([0.0, 1.0, 0.0])
    u = np.cross(nrm, a)
    u /= np.linalg.norm(u)
    return u, np.cross(nrm, u)


def _lscm(pos, faces):
    """Flat coordinates (n, 2) of a chart's vertices (pos (n, 3), faces (t, 3) local), or None."""
    n = len(pos)
    if n < 3:
        return None
    rows_r, rows_i = [], []
    p0, p1, p2 = pos[faces[:, 0]], pos[faces[:, 1]], pos[faces[:, 2]]
    for t in range(len(faces)):
        e1 = p1[t] - p0[t]
        e2 = p2[t] - p0[t]
        l1 = np.linalg.norm(e1)
        nr = np.cross(e1, e2)
        a2 = np.linalg.norm(nr)
        if l1 < 1e-12 or a2 < 1e-16:
            continue
        x1 = l1
        ex = e1 / l1
        ey = np.cross(nr / a2, ex)
        x2, y2 = float(e2 @ ex), float(e2 @ ey)
        z = [complex(0.0, 0.0), complex(x1, 0.0), complex(x2, y2)]
        w = [z[2] - z[1], z[0] - z[2], z[1] - z[0]]
        s = 1.0 / math.sqrt(a2)
        rr = np.zeros(n)
        ri = np.zeros(n)
        for k in range(3):
            rr[faces[t, k]] += w[k].real * s
            ri[faces[t, k]] += w[k].imag * s
        rows_r.append(rr)
        rows_i.append(ri)
    if len(rows_r) < 1:
        return None
    Mr, Mi = np.array(rows_r), np.array(rows_i)
    # pin the two vertices farthest apart
    a = int(np.argmax(np.linalg.norm(pos - pos.mean(axis=0), axis=1)))
    b = int(np.argmax(np.linalg.norm(pos - pos[a], axis=1)))
    if a == b:
        return None
    d = float(np.linalg.norm(pos[b] - pos[a]))
    pinned = {a: (0.0, 0.0), b: (d, 0.0)}
    free = np.array([i for i in range(n) if i not in pinned], dtype=np.int64)
    # the energy |M u|^2 with u = U + iV: real part Mr U - Mi V, imaginary part Mi U + Mr V
    A = np.block([[Mr[:, free], -Mi[:, free]], [Mi[:, free], Mr[:, free]]])
    rhs = np.zeros(2 * len(Mr))
    for i, (pu, pv) in pinned.items():
        rhs -= np.concatenate([Mr[:, i] * pu - Mi[:, i] * pv, Mi[:, i] * pu + Mr[:, i] * pv])
    sol, *_ = np.linalg.lstsq(A, rhs, rcond=None)
    uv = np.zeros((n, 2))
    uv[free, 0] = sol[:len(free)]
    uv[free, 1] = sol[len(free):]
    for i, (pu, pv) in pinned.items():
        uv[i] = (pu, pv)
    if not np.all(np.isfinite(uv)):
        return None
    return uv


def _signed(uv, faces):
    a, b, c = uv[faces[:, 0]], uv[faces[:, 1]], uv[faces[:, 2]]
    return 0.5 * ((b[:, 0] - a[:, 0]) * (c[:, 1] - a[:, 1]) - (b[:, 1] - a[:, 1]) * (c[:, 0] - a[:, 0]))


def _project(pos, faces, fn, area):
    m = (fn * area[:, None]).sum(axis=0)
    m /= max(np.linalg.norm(m), 1e-20)
    u, v = _basis(m)
    return np.stack([pos @ u, pos @ v], axis=1)


def _components(local):
    """Face groups that share vertices: [(face indices)]."""
    par = list(range(int(local.max()) + 1))

    def find(x):
        while par[x] != x:
            par[x] = par[par[x]]
            x = par[x]
        return x

    for t in local:
        r0 = find(int(t[0]))
        for v in (int(t[1]), int(t[2])):
            r = find(v)
            if r != r0:
                par[r] = r0
    roots = np.array([find(int(t[0])) for t in local])
    return [np.nonzero(roots == r)[0] for r in np.unique(roots)]


OVER_GRID = 256        # _on_itself: the places looked at along a piece's longer side
OVER_MOST = 0.0002     # ... and the share of them that may lie under two faces (a sliver's rounding)


def _on_itself(uv, local):
    """Whether a flat piece without a flipped face still lies partly on itself (a strip that bends round and comes back over its start):
    the two places would share their texels, and one would be painted over the other."""
    lo = uv.min(axis=0)
    step = max(float((uv.max(axis=0) - lo).max()), 1e-12) / OVER_GRID
    q = (uv - lo) / step
    n = np.zeros((OVER_GRID + 2, OVER_GRID + 2), dtype=np.int32)
    for a, b, c in q[local]:
        x0, y0 = np.floor(np.minimum(np.minimum(a, b), c)).astype(np.int64)
        x1, y1 = np.ceil(np.maximum(np.maximum(a, b), c)).astype(np.int64)
        X, Y = np.meshgrid(np.arange(x0, x1) + 0.5, np.arange(y0, y1) + 0.5)
        side = lambda p, r: (r[0] - p[0]) * (Y - p[1]) - (r[1] - p[1]) * (X - p[0])            # noqa: E731
        n[y0:y1, x0:x1] += (side(a, b) > 0) & (side(b, c) > 0) & (side(c, a) > 0)
    return int((n > 1).sum()) > max(2, OVER_MOST * int((n > 0).sum()))


def _valid(uv, local, area):
    """A flattening is usable when it is finite, no face is flipped, it does not lie on itself, and every face keeps its share of the
    picture: none squeezed below 0.15 or swollen above 8 times the piece's typical texels per unit of surface."""
    if uv is None or not np.all(np.isfinite(uv)):
        return False, None
    s = _signed(uv, local)
    if s.sum() < 0:
        s = -s
        uv = uv.copy()
        uv[:, 1] = -uv[:, 1]
    if np.any(s <= 0):
        return False, None
    ratio = s / np.maximum(area, 1e-20)
    mid = float(np.median(ratio))
    if ratio.min() < 0.15 * mid or ratio.max() > 8.0 * mid:
        return False, None
    if len(local) > 2 and _on_itself(uv, local):
        return False, None
    return True, uv


def _exact(gpos, faces):
    """Every face its own piece, laid flat at its true shape: always possible, the last resort."""
    out = []
    for i, f in enumerate(faces):
        a, b, c = gpos[f[0]], gpos[f[1]], gpos[f[2]]
        e1, e2 = b - a, c - a
        l1 = float(np.linalg.norm(e1))
        if l1 < 1e-12:
            uv = np.array([[0.0, 0.0], [1e-3, 0.0], [0.0, 1e-3]])
        else:
            ex = e1 / l1
            nr = np.cross(e1, e2)
            ey = np.cross(nr / max(np.linalg.norm(nr), 1e-20), ex)
            uv = np.array([[0.0, 0.0], [l1, 0.0], [float(e2 @ ex), float(e2 @ ey)]])
            if abs(uv[2, 1]) < 1e-9 * l1:
                uv[2, 1] = 1e-3 * l1
        order = np.argsort(np.asarray(f), kind="stable")   # the caller finds vertices by searching the ids, so they go sorted
        out.append((np.array([i]), np.asarray(f)[order], uv[order]))
    return out


def _flatten(gpos, faces, fn, area, depth=0):
    """[(face indices into `faces`, vertex ids (k,) into gpos, flat coordinates (k, 2))] for one chart. A chart is flattened one
    connected piece at a time (least squares conformal maps need two pinned points in every piece: a piece without one has the
    collapsed answer, every point in one place, at no cost). A piece whose flattening flips or squeezes a face is split in two along
    its long axis and tried again; then projected flat onto its mean plane; then laid out face by face."""
    used, local = np.unique(faces, return_inverse=True)
    local = local.reshape(-1, 3)
    comps = _components(local)
    if len(comps) > 1:
        out = []
        for cf in comps:
            for fi, vids, fuv in _flatten(gpos, faces[cf], fn[cf], area[cf], depth):
                out.append((cf[fi], vids, fuv))
        return out
    p = gpos[used]
    ok, uv = _valid(_lscm(p, local), local, area)
    if not ok and depth < 6 and len(faces) > 1:
        c = gpos[faces].mean(axis=1)
        ax = np.linalg.svd(c - c.mean(axis=0), full_matrices=False)[2][0]
        side = (c - c.mean(axis=0)) @ ax > 0
        if side.any() and (~side).any():
            idx = np.arange(len(faces))
            out = []
            for sel in (side, ~side):
                for fi, vids, fuv in _flatten(gpos, faces[sel], fn[sel], area[sel], depth + 1):
                    out.append((idx[sel][fi], vids, fuv))
            return out
    if not ok:
        ok, uv = _valid(_project(p, local, fn, area), local, area)
    if not ok:
        return _exact(gpos, faces)
    return [(np.arange(len(faces)), used, uv)]


def _rotate_tight(uv):
    """Turned so its bounding box is smallest (tried every 5 degrees), then moved to start at 0."""
    best = None
    c = uv - uv.mean(axis=0)
    for deg in range(0, 90, 5):
        t = math.radians(deg)
        r = c @ np.array([[math.cos(t), -math.sin(t)], [math.sin(t), math.cos(t)]])
        ext = r.max(axis=0) - r.min(axis=0)
        a = ext[0] * ext[1]
        if best is None or a < best[0]:
            best = (a, r)
    r = best[1]
    r = r - r.min(axis=0)
    if r[:, 0].max() < r[:, 1].max():         # lying down: taller than wide packs worse
        r = r[:, ::-1].copy()
    return r


def _mask(uv, faces, cell, pad):
    """Occupancy of a chart on the packing grid (cells), dilated by pad cells: (mask (h, w) bool)."""
    w = int(math.ceil(uv[:, 0].max() / cell)) + 1 + 2 * pad
    h = int(math.ceil(uv[:, 1].max() / cell)) + 1 + 2 * pad
    m = np.zeros((h, w), dtype=bool)
    q = uv / cell + pad
    # every triangle sampled at better than half a cell; the pad dilation below covers the rest of the margin
    for f in faces:
        a, b, c = q[f[0]], q[f[1]], q[f[2]]
        L = max(np.linalg.norm(b - a), np.linalg.norm(c - b), np.linalg.norm(a - c))
        n = int(math.ceil(L / 0.5)) + 1
        i, j = np.meshgrid(np.arange(n + 1), np.arange(n + 1))
        k = (i + j) <= n
        i, j = i[k] / n, j[k] / n
        pts = a[None] * (1 - i - j)[:, None] + b[None] * i[:, None] + c[None] * j[:, None]
        xx = np.clip(pts[:, 0].astype(np.int64), 0, w - 1)
        yy = np.clip(pts[:, 1].astype(np.int64), 0, h - 1)
        m[yy, xx] = True
    for _ in range(pad):
        g = m.copy()
        g[1:] |= m[:-1]
        g[:-1] |= m[1:]
        g[:, 1:] |= m[:, :-1]
        g[:, :-1] |= m[:, 1:]
        m = g
    return m


def _pack(masks, W):
    """Places masks (bool (h, w)) in a W wide strip, each where it rests lowest; returns ([(x, y, turned)], height used)."""
    sky = np.zeros(W, dtype=np.int64)          # per column, the first free row from the top of the strip
    occ = np.zeros((4 * W, W), dtype=bool)
    places = []
    for m in masks:
        best = None
        for turned, mm in ((False, m), (True, m.T[::-1])):
            h, w = mm.shape
            if w > W:
                continue
            # first occupied row of each column of the piece (h when the column is empty)
            top = np.where(mm.any(axis=0), mm.argmax(axis=0), h)
            # for every x, the piece's row 0 sits at max over its columns of (sky - top)
            win = np.lib.stride_tricks.sliding_window_view(sky, w)
            ys = np.max(win - top[None, :], axis=1)
            ys = np.maximum(ys, 0)
            for x in np.argsort(ys + 1e-3 * np.arange(len(ys)))[:12]:
                y = int(ys[x])
                while y + h <= occ.shape[0] and (occ[y:y + h, x:x + w] & mm).any():
                    y += 1
                score = y + h
                if best is None or score < best[0]:
                    best = (score, int(x), y, turned, mm)
        if best is None:
            return None, None
        _, x, y, turned, mm = best
        h, w = mm.shape
        if y + h > occ.shape[0]:
            return None, None
        occ[y:y + h, x:x + w] |= mm
        col_bottom = np.where(mm.any(axis=0), h - np.argmax(mm[::-1], axis=0), 0)
        sky[x:x + w] = np.maximum(sky[x:x + w], np.where(col_bottom > 0, y + col_bottom, sky[x:x + w]))
        places.append((x, y, turned))
    return places, int(sky.max())


def unwrap(pos, faces, region=None, weight=None, size: int = 512, log=print, face_weight=None):
    """pos (n, 3), faces (t, 3); region (t,) int per face (charts never cross a region border); weight {region: texel density
    factor}; face_weight (t,) a further texel density factor per face (a chart gets the mean of its faces, by area): the self-repair
    gives the faces the look check finds wrong more texels. Returns (new_pos (m, 3), new_uv (m, 2) in 0..1 with (0, 0) at the top left,
    new_faces (t, 3), source (m,)): the faces in the same order as given, and for each new vertex the index of a given vertex at the
    same place."""
    pos = np.asarray(pos, dtype=np.float64)
    faces = np.asarray(faces, dtype=np.int64)
    region = np.zeros(len(faces), dtype=np.int64) if region is None else np.asarray(region, dtype=np.int64)
    weight = weight or {}
    fw = np.ones(len(faces)) if face_weight is None else np.asarray(face_weight, dtype=np.float64)
    wid = _weld(pos)
    wf = wid[faces]
    gpos = np.zeros((int(wid.max()) + 1, 3))
    gpos[wid] = pos
    rep = np.zeros(len(gpos), dtype=np.int64)
    rep[wid] = np.arange(len(pos))
    fn, area = _face_normals(gpos, wf)
    nb = _adjacency(wf)
    charts = _charts(fn, area, nb, region)
    pieces = []      # (face ids (global), vertex ids (welded), flat uv scaled to 3D units times weight)
    for ch in charts:
        for fi, vids, fuv in _flatten(gpos, wf[ch], fn[ch], area[ch]):
            gf = ch[fi]
            local = np.searchsorted(vids, wf[gf])
            a3 = float(area[gf].sum())
            a2 = float(np.abs(_signed(fuv, local)).sum())
            k = math.sqrt(a3 / max(a2, 1e-30)) * float(weight.get(int(region[gf[0]]), 1.0))
            k *= float((fw[gf] * area[gf]).sum() / max(a3, 1e-30))
            pieces.append((gf, vids, _rotate_tight(fuv * k), local))
    log("picture layout: %d charts" % len(pieces))
    # scale search: units per texel such that everything fits in size x size
    total = sum(float(np.abs(_signed(p[2], p[3])).sum()) for p in pieces)
    order = sorted(range(len(pieces)), key=lambda i: -(pieces[i][2][:, 0].max() * pieces[i][2][:, 1].max()))
    G = size                         # packing grid: one cell per texel
    best = None
    lo, hi = None, None
    texel = math.sqrt(total / (size * size * 0.9))    # optimistic start
    for it in range(14):
        cell = texel * (size / G)
        pad = max(1, int(math.ceil(PAD_TEXELS / (size / G))))
        masks = [_mask(pieces[i][2], pieces[i][3], cell, pad) for i in order]
        places, used = _pack(masks, G)
        fits = places is not None and used <= G
        if fits:
            best = (texel, places, masks, cell, pad)
            hi = texel
        else:
            lo = texel
        if hi is None:
            texel *= 1.12
        elif lo is None:
            texel /= 1.06
        else:
            if hi / lo < 1.01:
                break
            texel = math.sqrt(lo * hi)
    if best is None:
        raise ValueError("the picture layout did not fit")
    texel, places, masks, cell, pad = best
    new_pos, new_uv, source = [], [], []
    new_faces = np.zeros_like(faces)
    base = 0
    for rank, i in enumerate(order):
        gf, vids, fuv, local = pieces[i]
        x, y, turned = places[rank]
        q = fuv / cell + pad
        if turned:
            # the turned mask is m.T[::-1]: a point (x, y) of the unturned mask lands at (y, width - x)
            q = np.stack([q[:, 1], masks[rank].shape[1] - q[:, 0]], axis=1)
        uvc = (q + np.array([x, y])) * (size / G) / size
        new_pos.append(gpos[vids])
        source.append(rep[vids])
        new_uv.append(uvc)
        new_faces[gf] = local + base
        base += len(vids)
    new_pos = np.concatenate(new_pos)
    new_uv = np.clip(np.concatenate(new_uv), 0.0, 1.0)
    cover = total / (texel * texel) / (size * size)
    log("picture layout: %.0f%% of the picture used by the surface" % (100.0 * cover))
    # every face must get texture in proportion to its size on the model: a squeezed one would show one texel's colour all over
    uvt = new_uv[new_faces] * size
    got = 0.5 * np.abs((uvt[:, 1, 0] - uvt[:, 0, 0]) * (uvt[:, 2, 1] - uvt[:, 0, 1]) - (uvt[:, 1, 1] - uvt[:, 0, 1]) * (uvt[:, 2, 0] - uvt[:, 0, 0]))
    wgt = np.array([float(weight.get(int(r), 1.0)) for r in region]) * fw
    want = area * wgt * wgt / (texel * texel)
    squeezed = int(np.sum((want > 0.5) & (got < 0.1 * want)))
    if squeezed:
        log("picture layout: WARNING %d faces got under a tenth of their share of the picture" % squeezed)
    return new_pos, new_uv, new_faces, np.concatenate(source)

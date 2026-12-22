# Two of everything: each block makes the FINE shape (body.py: bevels, folds, bolts) and the PLAIN one that goes into the game, on the same
# surface, with its own flat chart in the texture and a bone for every corner. bake() paints the fine shapes and their shade onto the charts.
# At rest the figure faces -y, his left is +x, a unit is a unit of the game; the joints are those of The Specialists' skeleton.
import bpy, math, os, json, time, numpy as np
from mathutils import Vector as V, Matrix, noise
from body import *
CX = .23                                              # the skeleton's middle: the right side is the left one mirrored about it
SH, EL, WR = (9.31, -.69, 58.94), (10.52, -.69, 47.87), (11.61, -2.73, 37.82); HP, KN, AN = (3.95, .37, 39.53), (3.48, -.01, 21.49), (3.03, 1.75, 3.99)
B = lambda n: "Bip01 " + n
PIECES = []; GAMMA = 1.06; INNER = (.016, .016, .017); GLASS = []                  # the lenses and the visor, for the worn looks (worn.mjs): where the glass is
class Piece:
    """one part of the game's shape: corners, faces, a flat chart (in units), and the fine shapes that are painted on it"""
    def __init__(s, name, group, ext=1.1, dens=1.0, mirror=False, deep=1.6):
        s.name, s.group, s.ext, s.dens, s.mirror, s.deep = name, group, ext, dens, mirror, deep; s.v, s.b, s.f, s.uv, s.hi = [], [], [], [], []; s.w = s.h = 0; s.soft = False; s.twin = None                # twin: a skirt's part below this height is there from inside too
        PIECES.append(s)
    def add(s, p, bone): s.v.append(V(p)); s.b.append(bone(V(p)) if callable(bone) else bone); return len(s.v) - 1
    def face(s, idx, uv): s.f.append(tuple(idx)); s.uv.append([tuple(q) for q in uv])
    def chart(s):
        u = [q for f in s.uv for q in f]; x0, y0 = min(q[0] for q in u), min(q[1] for q in u); s.uv = [[(a - x0, b - y0) for a, b in f] for f in s.uv]; s.w, s.h = max(q[0] for q in u) - x0, max(q[1] for q in u) - y0
        return s
def piece(name): return next(p for p in PIECES if p.name == name)
def into(name, *objs):
    """fine shapes that have no plain one of their own: painted onto the piece `name`"""
    piece(name).hi += objs; return objs[-1]
def out(s):
    """the faces turned outward, seen from the piece's own middle (closed pieces only)"""
    import bmesh
    b = bmesh.new(); vs = [b.verts.new(p) for p in s.v]; b.verts.ensure_lookup_table(); m = {}
    for i, f in enumerate(s.f):
        if len(set(f)) > 2:
            try: m[b.faces.new([vs[k] for k in f])] = i
            except ValueError: pass
    bmesh.ops.recalc_face_normals(b, faces=b.faces); b.normal_update()
    for g, i in m.items():
        n = V((0, 0, 0)); p = [s.v[k] for k in s.f[i]]
        for q in range(len(p)): n += p[q].cross(p[(q + 1) % len(p)])
        if n.dot(g.normal) < 0: s.f[i] = s.f[i][::-1]; s.uv[i] = s.uv[i][::-1]
    b.free()
def per(tube, t, off=0, n=24):
    p = [tube.at(t, 360 * k / n, off) for k in range(n)]; return sum((p[k] - p[k - 1]).length for k in range(n))
def lo_loft(name, group, tube, ts, na, bone, off=0.0, seam=180, caps=(None, None), wide=None, **k):
    """rings of the tube at ts, na corners each; the chart is the surface unrolled, cut open at the angle `seam`; caps: how far the end's middle stands out"""
    o = off if callable(off) else (lambda t, a: off); s = Piece(name, group, **k); W = wide or sum(per(tube, t, o(t, 0)) for t in ts) / len(ts); L = [0]
    for a, b in zip(ts, ts[1:]): L.append(L[-1] + max((tube.at(b, q, o(b, q)) - tube.at(a, q, o(a, q))).length for q in (0, 90, 180, 270)))
    R = [[s.add(tube.at(t, seam + 360 * i / na, o(t, seam + 360 * i / na)), bone) for i in range(na)] for t in ts]
    for i in range(len(ts) - 1):
        for q in range(na): s.face((R[i][q], R[i][(q + 1) % na], R[i + 1][(q + 1) % na], R[i + 1][q]), [(q / na * W, L[i]), ((q + 1) / na * W, L[i]), ((q + 1) / na * W, L[i + 1]), (q / na * W, L[i + 1])])
    for e, h in enumerate(caps):
        if h is None: continue
        i = 0 if e == 0 else -1; c, _, _ = tube.frame(ts[i]); d = (tube.frame(ts[i])[0] - tube.frame(ts[1 if e == 0 else -2])[0]).normalized(); m = s.add(c + d * h, bone); rad = max((s.v[k] - c).length for k in R[i]) + h; y = L[i] + (-rad if e == 0 else rad)
        for q in range(na): s.face((R[i][q], R[i][(q + 1) % na], m), [(q / na * W, L[i]), ((q + 1) / na * W, L[i]), ((q + .5) / na * W, L[i] + (y - L[i]) * .5)])
    out(s); return s.chart()
def nrm(tube, t, a, o=0.0):
    """the surface's own normal, outward (at() moves a point level with the ring, which is not the same on a dome)"""
    t = min(max(t, .004), .996); n = (tube.at(t + .004, a, o) - tube.at(t - .004, a, o)).cross(tube.at(t, a + 1, o) - tube.at(t, a - 1, o)).normalized(); return n if n.dot(tube.at(t, a, o + .1) - tube.at(t, a, o)) > 0 else -n
def mix_(a, b, t): return a + (b - a) * t
def lo_plate(name, group, tube, t, a, bone, nu=2, nv=2, off=.25, th=.45, cut=(0, 0, 0, 0), cl=.22, bulge=0.0, ridge=0, sink=.25, us=None, vs=None, rims=(1, 1, 1, 1), **k):
    """the same piece of surface as plate(), its upper face and a rim down to the ground; rims: at t0, t1, a0, a1"""
    s = Piece(name, group, **k); vs = vs or ([0, 1] if nv == 1 else [0] + [cl + (1 - 2 * cl) * i / (nv - 2) for i in range(nv - 1)] + [1] if any(cut) and cl < .5 and nv > 2 else [i / nv for i in range(nv + 1)]); us = us or [i / nu for i in range(nu + 1)]
    lo_ = lambda v: max(cut[0] * max(0, 1 - v / cl), cut[2] * max(0, 1 - (1 - v) / cl)); hi_ = lambda v: max(cut[1] * max(0, 1 - v / cl), cut[3] * max(0, 1 - (1 - v) / cl)); G = []; Q = []; D = []
    for v in vs:
        r, q_, d_ = [], [], []
        for u0 in us:
            u = lo_(v) + (1 - hi_(v) - lo_(v)) * u0; T, A = mix_(t[0], t[1], v), mix_(a[0], a[1], u); o = off + bulge * math.sin(math.pi * u) * math.sin(math.pi * min(max(v, .02), .98)) + ridge * max(0, 1 - abs(u - .5) / .16)
            N = nrm(tube, T, A, o); r.append(s.add(tube.at(T, A, o) + N * th, bone)); d_.append(tube.at(T, A, off) - N * sink); q_.append(u)
        G.append(r); Q.append(q_); D.append(d_)
    W = sum((s.v[G[len(vs) // 2][i]] - s.v[G[len(vs) // 2][i + 1]]).length for i in range(len(us) - 1)) / max(.3, Q[len(vs) // 2][-1] - Q[len(vs) // 2][0]); H = [0]
    for i in range(len(vs) - 1): m = len(us) // 2; H.append(H[-1] + (s.v[G[i][m]] - s.v[G[i + 1][m]]).length)
    P = lambda i, j: (Q[i][j] * W, H[i]); rw = th + sink
    for i in range(len(vs) - 1):
        for j in range(len(us) - 1): s.face((G[i][j], G[i][j + 1], G[i + 1][j + 1], G[i + 1][j]), [P(i, j), P(i, j + 1), P(i + 1, j + 1), P(i + 1, j)])
    n, m = len(vs) - 1, len(us) - 1; ring = [(0, j) for j in range(m)] + [(i, m) for i in range(n)] + [(n, j) for j in range(m, 0, -1)] + [(i, 0) for i in range(n, 0, -1)]
    side = [0] * m + [3] * n + [1] * m + [2] * n; low = {}; c = (Q[0][0] * W * 0 + W / 2, H[-1] / 2)
    for q, (i, j) in enumerate(ring):
        x, y = P(i, j); i0, j0 = ring[q - 1]; i1, j1 = ring[(q + 1) % len(ring)]; ax, ay = P(i0, j0); bx, by = P(i1, j1); nx, ny = by - ay, ax - bx; l = math.hypot(nx, ny) or 1; low[(i, j)] = (s.add(D[i][j], bone), (x + nx / l * rw, y + ny / l * rw))
    for q, a_ in enumerate(ring):
        b_ = ring[(q + 1) % len(ring)]
        if rims[side[q]]: s.face((G[a_[0]][a_[1]], low[a_][0], low[b_][0], G[b_[0]][b_[1]]), [P(*a_), low[a_][1], low[b_][1], P(*b_)])
    f = s.f[0]; nn = (s.v[f[1]] - s.v[f[0]]).cross(s.v[f[3]] - s.v[f[0]]); cen = tube.frame((t[0] + t[1]) / 2)[0]
    if nn.dot((s.v[f[0]] + s.v[f[2]]) / 2 - cen) < 0: s.f = [q[::-1] for q in s.f]; s.uv = [q[::-1] for q in s.uv]
    if all(rims): s.low = [[low[(i, j)][0] for j in range(m + 1)] for i in (0, n)], [[low[(i, j)][0] for i in range(n + 1)] for j in (0, m)]
    return s.chart()
def seal(s):
    """The game does not draw the back of a face: an open part would be seen through. So every open edge gets faces on its inside, in the dark
    corner of the texture: a plate an underside that follows it, a hollow end or an open back a lid. Cloth is drawn from both sides instead."""
    if getattr(s, "both", False) or getattr(s, "open", False): return []
    key = {}; one = [key.setdefault(tuple(round(c, 3) for c in p), i) for i, p in enumerate(s.v)]; E = set()
    for f in s.f:
        q = [one[i] for i in f]; q = [a for i, a in enumerate(q) if a != q[i - 1]]; E |= {(q[i - 1], a) for i, a in enumerate(q)}
    way = {b: a for a, b in E if (b, a) not in E}; T = []                                     # the edges with one face only, turned round
    if getattr(s, "low", None):
        (A, D), (l, r) = s.low
        if len(l) > 2 and len({s.b[i] for i in A + D + l}) > 1:                                # it bends with the body: so does its underside, row by row
            rows = [A, *([a, b] for a, b in zip(l[1:-1], r[1:-1])), D]; T = []
            for P_, Q_ in zip(rows, rows[1:]):
                i = j = 0
                while i < len(P_) - 1 or j < len(Q_) - 1:
                    if j == len(Q_) - 1 or i < len(P_) - 1 and (i + 1) / (len(P_) - 1) <= (j + 1) / (len(Q_) - 1): T.append((P_[i], P_[i + 1], Q_[j])); i += 1
                    else: T.append((P_[i], Q_[j + 1], Q_[j])); j += 1
        else: T = [t for j in range(len(A) - 1) for t in ((A[j], A[j + 1], D[j + 1]), (A[j], D[j + 1], D[j]))] + [(l[0], l[i + 1], l[i]) for i in range(1, len(l) - 1)] + [(r[0], r[i], r[i + 1]) for i in range(1, len(r) - 1)]
        return T if sum((way.get(one[a]) == one[b]) - (way.get(one[b]) == one[a]) for a, b in zip(A, A[1:])) > 0 else [t[::-1] for t in T]
    while way:
        L = [next(iter(way))]
        while L[-1] in way:
            b = way.pop(L[-1])
            if b == L[0]: break
            L.append(b)
        lo, hi, flip = 0, len(L) - 1, True                                                    # a strip across, not a fan: no slivers
        while hi - lo > 1:
            if flip: T.append((L[lo], L[lo + 1], L[hi])); lo += 1
            else: T.append((L[lo], L[hi - 1], L[hi])); hi -= 1
            flip = not flip
    return T
def lo_box(name, group, c, size, bone, rot=None, taper=None, skip="", **k):
    """five or six faces, folded out round the outer one (+y of the box); skip: faces that nobody sees, of -y +y -x +x -z +z as b f l r d u"""
    s = Piece(name, group, **k); x, y, z = (q / 2 for q in size); M = Matrix.Translation(V(c)) @ (rot.to_4x4() if rot else Matrix.Identity(4)); tx, ty = taper or (1, 1); C = {}
    for i in (-1, 1):
        for j in (-1, 1):
            for q in (-1, 1): C[i, j, q] = s.add(M @ V((i * x * (tx if q > 0 else 1), j * y * (ty if q > 0 else 1), q * z)), bone)
    X, Y, Z = size
    F = {"f": (((-1, 1, -1), (1, 1, -1), (1, 1, 1), (-1, 1, 1)), ((0, 0), (X, 0), (X, Z), (0, Z))), "l": (((-1, -1, -1), (-1, 1, -1), (-1, 1, 1), (-1, -1, 1)), ((-Y, 0), (0, 0), (0, Z), (-Y, Z))), "r": (((1, 1, -1), (1, -1, -1), (1, -1, 1), (1, 1, 1)), ((X, 0), (X + Y, 0), (X + Y, Z), (X, Z))),
         "u": (((-1, 1, 1), (1, 1, 1), (1, -1, 1), (-1, -1, 1)), ((0, Z), (X, Z), (X, Z + Y), (0, Z + Y))), "d": (((-1, -1, -1), (1, -1, -1), (1, 1, -1), (-1, 1, -1)), ((0, -Y), (X, -Y), (X, 0), (0, 0))), "b": (((1, -1, -1), (-1, -1, -1), (-1, -1, 1), (1, -1, 1)), ((X + Y, 0), (2 * X + Y, 0), (2 * X + Y, Z), (X + Y, Z)))}
    ctr = M @ V((0, 0, 0))
    for q, (cs, uv) in F.items():
        if q in skip: continue
        idx = [C[t] for t in cs]; p = [s.v[i] for i in idx]; n = (p[1] - p[0]).cross(p[2] - p[0])
        if n.dot((p[0] + p[2]) / 2 - ctr) < 0: idx, uv = idx[::-1], uv[::-1]
        s.face(idx, uv)
    return s.chart()
def lo_cyl(name, group, a, b, r, bone, r2=None, n=6, caps=(1, 1), turn=0, **k):
    s = Piece(name, group, **k); a, b = V(a), V(b); d = (b - a).normalized(); e = d.orthogonal().normalized(); u = d.cross(e); r2 = r if r2 is None else r2; L = (b - a).length; w = 2 * math.pi * max(r, r2) / n
    R = [[s.add(p + (e * math.cos(2 * math.pi * (i + turn) / n) + u * math.sin(2 * math.pi * (i + turn) / n)) * q, bone) for i in range(n)] for p, q in ((a, r), (b, r2))]
    for i in range(n): s.face((R[0][i], R[0][(i + 1) % n], R[1][(i + 1) % n], R[1][i]), [(i * w, 0), ((i + 1) * w, 0), ((i + 1) * w, L), (i * w, L)])
    for q in (0, 1):
        if caps[q]: cx = (r, r2)[q] * 1.05 * (1 if q == 0 else 1) + (0 if q == 0 else 2.3 * r); s.face(R[q] if q else R[q][::-1], [(cx + (r, r2)[q] * math.cos(2 * math.pi * i / n), L + max(r, r2) * 1.1 + (r, r2)[q] * math.sin(2 * math.pi * i / n)) for i in (range(n) if q else range(n - 1, -1, -1))])
    out(s); return s.chart()
def lo_pipe(name, group, pts, r, bones, n=5, m=5, **k):
    """bones: one for each ring, or a function"""
    P = [np.array(p, float) for p in pts]; s = Piece(name, group, **k); T = Tube([(cr(P, i / 24), r, r) for i in range(25)], front=(0.13, -.9, .31)); R = []; L = 0; ls = []
    for i in range(m + 1):
        t = i / m; L += 0 if i == 0 else (T.frame(t)[0] - T.frame((i - 1) / m)[0]).length; ls.append(L); bn = bones[i] if isinstance(bones, (list, tuple)) else bones; R.append([s.add(T.at(t, 360 * q / n), bn) for q in range(n)])
    w = 2 * math.pi * r / n
    for i in range(m):
        for q in range(n): s.face((R[i][q], R[i][(q + 1) % n], R[i + 1][(q + 1) % n], R[i + 1][q]), [(q * w, ls[i]), ((q + 1) * w, ls[i]), ((q + 1) * w, ls[i + 1]), (q * w, ls[i + 1])])
    out(s); return s.chart()
# ---- both at once
def LOFT(name, group, tube, mat, bone, ts, na, off=.1, seam=180, caps=(None, None), hi={}, **k):
    s = lo_loft(name, group, tube, ts, na, bone, off, seam, caps, **k); s.hi.append(loft(name, tube, mat, **hi)); return s
def PLATE(name, group, tube, t, a, mat, bone, lo=(2, 2), hi={}, lok={}, ext=1.1, dens=1.0, mirror=False, deep=1.6, **k):
    s = lo_plate(name, group, tube, t, a, bone, lo[0], lo[1], deep=deep, ext=ext, dens=dens, mirror=mirror, **{q: k[q] for q in ("off", "th", "cut", "cl", "bulge", "ridge") if q in k}, **lok); s.hi.append(plate(name, tube, t, a, mat, **k, **hi)); return s
def BOX(name, group, c, size, mat, bone, bev=.15, rot=None, taper=None, skip="", **k):
    s = lo_box(name, group, c, size, bone, rot, taper, skip, **k); s.hi.append(box(name, c, size, mat, bev, rot, taper)); return s
def CYL(name, group, a, b, r, mat, bone, r2=None, n=6, bev=.06, caps=(1, 1), **k):
    s = lo_cyl(name, group, a, b, r * 1.04, bone, r2 and r2 * 1.04, n, caps, **k); s.hi.append(cyl(name, a, b, r, mat, r2, bev=bev)); return s
def PIPE(name, group, pts, r, mat, bones, n=5, m=5, wob=0, **k):
    s = lo_pipe(name, group, pts, r * 1.05, bones, n, m, **k); s.hi.append(pipe(name, pts, r, mat, wob=wob)); return s
def CLOTH(name, group, tube, mat, bone, span=(0, 360), hem=lambda a: 1.0, na=12, nt=5, lift=.15, wave=.7, waves=11, th=.28, both=False, fray=.05, fine=(44, 200), seed=0, ext=1.5, deep=2.4, **k):
    """hanging cloth on a tube, from its start down to hem(angle): folds that grow downward, a frayed edge; both: seen from inside too (the same picture)"""
    ring = span[1] - span[0] > 359; n1, n2 = fine; nm = lambda a, s_: noise.noise(V((math.cos(math.radians(a)) * s_, math.sin(math.radians(a)) * s_, seed + 1))); H = lambda a, f: min(1.0, hem(a) + f * fray * (nm(a, 9) - .9 * max(0, nm(a, 17))))
    A = lambda q, n: span[0] + (span[1] - span[0]) * q / (n if ring else n - 1); vs = []
    for i in range(n1 + 1):
        for q in range(n2):
            a = A(q, n2); t = i / n1 * H(a, 1); w = wave * (i / n1) ** 1.2; vs.append(tube.at(t, a, w * (math.sin(math.radians(a) * waves + 1.5 * math.sin(math.radians(a * 3) + seed)) * .5 + nm(a, 2.5)) + .45 * noise.noise(V(tube.at(t, a)) * .2)))
    o = obj(name, vs, [(i * n2 + q, i * n2 + (q + 1) % n2, (i + 1) * n2 + (q + 1) % n2, (i + 1) * n2 + q) for i in range(n1) for q in range(n2 if ring else n2 - 1)], mat); fixn(o); c = tube.frame(.5)[0]; f = o.data.polygons[len(o.data.polygons) // 2]
    if f.normal.dot(f.center - V((c.x, c.y, f.center.z))) < 0: o.data.flip_normals()
    mod(o, "SOLIDIFY", thickness=th, offset=0); mod(o, "SUBSURF", levels=1, render_levels=1)
    s = Piece(name, group, ext=ext, deep=deep, **k); s.both = both and "cloth"; R = []; L = sum((tube.at(.6, A(q + 1, na)) - tube.at(.6, A(q, na))).length for q in range(na if ring else na - 1)); D = (tube.at(1, (span[0] + span[1]) / 2) - tube.at(0, (span[0] + span[1]) / 2)).length
    for i in range(nt + 1):
        r = []
        for q in range(na): a = A(q, na); f = i / nt; h = H(a, .5) - (.02 if q % 2 and i == nt else 0); r.append((s.add(tube.at(f * h, a, lift + .2 * f), bone), (q / (na if ring else na - 1) * L, f * h * D)))
        R.append(r)
    for i in range(nt):
        for q in range(na if ring else na - 1):
            j = (q + 1) % na; x = (lambda p: (L, p[1])) if j == 0 else (lambda p: p); s.face((R[i][q][0], R[i][j][0], R[i + 1][j][0], R[i + 1][q][0]), [R[i][q][1], x(R[i][j][1]), x(R[i + 1][j][1]), R[i + 1][q][1]])
    f = s.f[len(s.f) // 2]; nn = (s.v[f[1]] - s.v[f[0]]).cross(s.v[f[2]] - s.v[f[0]])
    if nn.dot(s.v[f[0]] - V((c.x, c.y, s.v[f[0]].z))) < 0: s.f = [q[::-1] for q in s.f]; s.uv = [q[::-1] for q in s.uv]
    s.chart(); s.hi.append(o); return s
def SLAB(name, group, pts, d, mat, bone, bev=.12, back=True, ext=.8, **k):
    """a flat piece of any outline: pts round its one side, d = how it is thickened"""
    from mathutils.geometry import tessellate_polygon
    P = [V(p) for p in pts]; d = V(d); n = len(P); s = Piece(name, group, ext=ext, **k); a = [s.add(p, bone) for p in P]; b_ = [s.add(p + d, bone) for p in P]; T = tessellate_polygon([P]); z = d.normalized(); x = (P[1] - P[0]).normalized(); x = (x - z * x.dot(z)).normalized(); y = z.cross(x)
    U = [((p - P[0]).dot(x), (p - P[0]).dot(y)) for p in P]; w = max(u[0] for u in U) - min(u[0] for u in U) + .6; ym = max(u[1] for u in U) + .6; x0 = min(u[0] for u in U); L = 0
    for t in T:
        s.face([b_[q] for q in t], [U[q] for q in t])
        if back: s.face([a[q] for q in t], [(U[q][0] + w, U[q][1]) for q in t])
    for q in range(n): j = (q + 1) % n; l = (P[j] - P[q]).length; s.face((a[q], a[j], b_[j], b_[q]), [(x0 + L, ym), (x0 + L + l, ym), (x0 + L + l, ym + d.length), (x0 + L, ym + d.length)]); L += l
    out(s); s.chart(); o = obj(name, [*P, *(p + d for p in P)], [tuple(range(n)), tuple(range(n, 2 * n)), *[(q, (q + 1) % n, n + (q + 1) % n, n + q) for q in range(n)]], mat); fixn(o)
    if bev: mod(o, "BEVEL", width=min(bev, d.length * .4), segments=2, limit_method="ANGLE", angle_limit=.5); mod(o, "WEIGHTED_NORMAL")
    s.hi.append(o); return s
def on(tube, t, a, off=.8): p = tube.at(t, a, off); q = tube.at(t, a, off + 1); return V(p), V(q - p)
def facing(n): return V((0, 1, 0)).rotation_difference(V(n)).to_matrix()     # the turn that lays a box's +y along n
def pouch(name, group, tube, t, a, size, mats, bone, off=1.5, flap=1.2, rot=None, bev=.3, **k):
    """a pouch on a tube: the bag and its lid are one box in the game"""
    p, n = on(tube, t, a, off); R = rot or facing(n); w, d, h = size; s = lo_box(name, group, p + V((0, 0, .1)), (w + .15, d + .15, h + .1), bone, R, None, "b", **k)
    s.hi += [box(name, p, size, mats[0], bev, R), box(name + "f", p + V((0, 0, h / 2 - flap / 2 + .12)), (w + .18, d + .12, flap), mats[1], bev * .7, R)]; return s
# ---- the limbs of the figure's left side
def arm_tube(r, W=WR):
    """shoulder to wrist in one: r = five half widths"""
    S, E, W = (np.array(q, float) for q in (SH, EL, W)); m = lambda a, b, f: a + (b - a) * f
    return Tube([(m(S, E, -.12), r[0] * .62, r[0] * .66), (m(S, E, .06), r[0], r[0] * 1.08), (m(S, E, .45), r[1], r[1] * 1.06), (m(S, E, .88), r[2], r[2]), (m(E, W, .14), r[2] * 1.02, r[2] * 1.05), (m(E, W, .38), r[3], r[3]), (m(E, W, .8), r[4], r[4]), (m(E, W, 1.03), r[4] * .95, r[4] * .95)])
def leg_tube(r, ankle=1.02, side=1):
    """hip to ankle in one: r = five half widths; side -1: his right"""
    H, K_, A = (np.array((CX + side * (q[0] - CX), q[1], q[2]), float) for q in (HP, KN, AN)); m = lambda a, b, f: a + (b - a) * f
    return Tube([(m(H, K_, -.10), r[0] * .97, r[0] * 1.05), (m(H, K_, .15), r[0], r[0] * 1.1), (m(H, K_, .55), r[1], r[1] * 1.08), (m(H, K_, .92), r[2], r[2] * 1.05), (m(K_, A, .10), r[2] * .97, r[2] * .98), (m(K_, A, .32), r[3], r[3] * .92, r[3] * 1.18), (m(K_, A, .7), r[4], r[4] * 1.02), (m(K_, A, ankle), r[4] * .95, r[4] * .98)])
def knee_tube(r, side=1):
    k = np.array((CX + side * (KN[0] - CX), KN[1], KN[2]), float); return Tube([(tuple(k + (0, 0, 3.7)), r, r * 1.10), (tuple(k + (0, -.15, .2)), r * 1.06, r * 1.28), (tuple(k + (0, .2, -3.5)), r * .98, r * 1.02)], level=True)
thigh = lambda s="SX": (lambda p: B(f"{s} Coscia") if p.z > KN[2] + .2 else B(f"{s} Polpaccio") if p.z > 5.2 else B(f"{s} Piede"))
upper = lambda p: B("SX Braccio superiore") if p.z > EL[2] - .3 else B("SX Avambraccio")
def BOOT(name, mat, sole, h=8.0, top=2.25, toe=None, lod=8):
    """the left boot, toe to -y: shaft, foot and sole in one plain shape"""
    c = V((AN[0], AN[1] + .1, 0)); P = lambda k, z, x=0: tuple(c + V((x, -k, z))); hs = []
    hs.append(loft(name + "s", Tube([(P(.38, h), top + .2, top + .25), (P(.12, h * .7), top - .05, top), (P(.05, 4.2), 2.0, 2.05), (P(.2, 2.6), 2.0, 2.2, 2.3)]), mat, 12, 28, wob=.1))
    ft = Tube([(P(-2.75, 2.0), .9, .9, .9, 2.4), (P(-2.4, 2.1), 1.75, 1.5, 1.5, 2.6), (P(-.5, 2.35), 1.95, 1.9, 1.75, 2.6), (P(2.2, 2.2), 1.95, 1.75, 1.6, 2.6), (P(4.8, 1.85), 2.15, 1.15, 1.25, 2.7), (P(6.6, 1.7), 1.95, .95, 1.1, 2.7), (P(7.5, 1.55), 1.1, .6, .7, 2.4)], front=(0, 0, 1)); hs.append(loft(name + "f", ft, mat, 22, 24))
    PR = ((-3.1, 1.2), (-2.6, 1.8), (-1.2, 2.1), (1.4, 1.95), (3.2, 2.2), (5.2, 2.45), (6.8, 2.15), (7.7, 1.4), (8.0, .6))
    for n, prof, z0, z1 in (("o", PR, .45, 1.35), ("h", ((-3.0, 1.2), (-2.5, 1.7), (-1.2, 2.0), (.6, 1.95)), 0, .6), ("t", ((2.4, 2.05), (3.6, 2.25), (5.2, 2.35), (6.7, 2.05), (7.6, 1.3)), .05, .6)):
        ring = [c + V((w, -k, 0)) for k, w in prof] + [c + V((-w, -k, 0)) for k, w in prof[::-1]]; m = len(ring); o = obj(name + n, [p + V((0, 0, q)) for q in (z0, z1) for p in ring], [(k, (k + 1) % m, m + (k + 1) % m, m + k) for k in range(m)] + [tuple(range(m)), tuple(range(m, 2 * m))], sole); fixn(o); mod(o, "BEVEL", width=.2, segments=3, limit_method="ANGLE", angle_limit=.9); mod(o, "WEIGHTED_NORMAL"); hs.append(o)
    # plain: outline rings at the ground, over the welt, and the upper; from the heel round to the toe
    s = Piece(name, "boots", ext=1.5, deep=3, mirror=True); bn = lambda p: B("SX Piede") if p.z < 5.6 else B("SX Polpaccio"); K = [(-3.0, 1.35), (-1.2, 2.1), (1.6, 2.0), (4.6, 2.45), (6.9, 2.05), (8.0, .7)]
    def ring(z, scale, squash, shift=0): return [c + V((w * scale, -(k * squash + shift), z)) for k, w in K] + [c + V((-w * scale, -(k * squash + shift), z)) for k, w in K[::-1]]
    r0, r1 = ring(0, .97, .98), ring(1.45, 1.0, 1.0); up = []
    top_ = [(-2.85, 1.35, 2.9), (-1.4, 1.95, 3.9), (1.6, 1.85, 4.1), (4.2, 1.95, 3.15), (6.4, 1.7, 2.75), (7.6, .55, 2.0)]; r2 = [c + V((w, -k, z)) for k, w, z in top_] + [c + V((-w, -k, z)) for k, w, z in top_[::-1]]
    sh = Tube([(P(.05, 5.0), 2.15, 2.4), (P(.42, h), top + .40, top + .45)], level=True); R = [[s.add(p, bn) for p in r] for r in (r0, r1, r2)]; n = len(r0); cum = [0]
    for i in range(n): cum.append(cum[-1] + (r1[(i + 1) % n] - r1[i]).length)
    lv = [0, 1.6, 4.0]
    for q in range(2):
        for i in range(n): j = (i + 1) % n; s.face((R[q][i], R[q][j], R[q + 1][j], R[q + 1][i]), [(cum[i], lv[q]), (cum[i + 1], lv[q]), (cum[i + 1], lv[q + 1]), (cum[i], lv[q + 1])])
    for i in range(2, 5): j = n - 1 - i; a, b_ = i, i + 1; s.face((R[2][a], R[2][b_], R[2][n - 1 - b_], R[2][j]), [(cum[-1] + 3 + r2[q].x - c.x, -r2[q].y + c.y) for q in (a, b_, n - 1 - b_, j)])   # the toe cap's upper side
    ang = [180, 135, 45, -45, -135]; ang = [175, 110, 35, -35, -110, -175]; T0 = [s.add(sh.at(0, a_), bn) for a_ in ang]; T1 = [s.add(sh.at(1, a_), bn) for a_ in ang]; FR = s.add(sh.at(1, 0), bn); cen = V(P(.35, h - .25)); IN = [s.add(cen + (V(sh.at(1, a_)) - cen) * V((.6, .6, 0)), bn) for a_ in ang]
    lo_ = [R[2][0], R[2][1], R[2][2], R[2][n - 3], R[2][n - 2], R[2][n - 1]]; w = 2 * math.pi * 2.3 / 6; ox = 0; oy = 5.2
    for q in range(6): j = (q + 1) % 6; s.face((lo_[q], lo_[j], T0[j], T0[q]), [(ox + q * w, oy), (ox + (q + 1) * w, oy), (ox + (q + 1) * w, oy + 1.6), (ox + q * w, oy + 1.6)]); y0, y1 = oy + 1.6, oy + h - 3.4; m_ = q == 2; c4 = [(T0[q], (ox + q * w, y0)), (T0[j], (ox + (q + 1) * w, y0)), (T1[j], (ox + (q + 1) * w, y1)), (T1[q], (ox + q * w, y1))]; f4 = (FR, (ox + (q + .5) * w, y1)); [s.face([a_[0] for a_ in f], [a_[1] for a_ in f]) for f in ((c4[0], c4[1], f4), (c4[1], c4[2], f4), (c4[3], c4[0], f4)) if m_] or s.face([a_[0] for a_ in c4], [a_[1] for a_ in c4]); s.face((T1[q], *([FR] if m_ else []), T1[j], IN[j], IN[q]), [(ox + q * w, y1), *([(ox + (q + .5) * w, y1)] if m_ else []), (ox + (q + 1) * w, y1), (ox + (q + 1) * w, y1 + .8), (ox + q * w, y1 + .8)])
    sx = cum[-1] + 7.5
    for i in range(5): a, b_ = i, i + 1; s.face((R[0][b_], R[0][a], R[0][n - 1 - a], R[0][n - 1 - b_]), [(sx + r0[q].x - c.x, -r0[q].y + c.y) for q in (b_, a, n - 1 - a, n - 1 - b_)])
    out(s); s.chart(); s.hi += hs; return s, ft, P
def HAND(name, mat, back=None, r=.95):
    """a hand closed round a grip, as the game's weapons lie in it: the held axis runs forward through the fist"""
    d = V((.10, -.27, -.96)).normalized(); ax = V((.03, -.96, .26)); ax = (ax - d * ax.dot(d)).normalized(); inn = V((-1, 0, 0)); inn = (inn - d * inn.dot(d) - ax * inn.dot(ax)).normalized(); W = V(WR); c = W + d * 3.3 + inn * .75; bn = B("SX Mano"); n0 = len(bpy.data.objects); had = set(bpy.data.objects)
    hand(name, tuple(c), tuple(ax), tuple(-inn), r, mat, tuple(W - d * .3), tuple(d), back); hs = [o for o in bpy.data.objects if o not in had]
    s = Piece(name, "hands", ext=.9, deep=2.5, mirror=True); F = r + .52; X = lambda a, i, q: c + ax * a + inn * i + d * q
    # the palm: from the wrist over the back of the hand to the knuckles, then the four fingers as one band round the grip
    path = [(-.8, -4.4, 1.0, .85), (-.95, -3.0, 1.15, 1.0), (-1.35, -1.9, 1.85, 1.05), (-F - .4, .3, 2.3, .85), (-F * .75, F * .85, 2.35, .62), (F * .35, F + .1, 2.3, .56), (F + .1, F * .1, 2.2, .5), (F * .55, -F * .85, 2.05, .42)]
    R = []; L = [0]
    for i, (q, z, w, h) in enumerate(path):
        a, b_ = path[max(i - 1, 0)], path[min(i + 1, len(path) - 1)]; t = V((b_[0] - a[0], b_[1] - a[1], 0)).normalized(); nx, nz = -t.y, t.x; cen = .1 if i > 2 else -.1
        if i: L.append(L[-1] + math.hypot(q - path[i - 1][0], z - path[i - 1][1]))
        R.append([s.add(X(cen + e * w, q + nx * h * g, z + nz * h * g), bn) for e, g in ((1, 1), (-1, 1), (-1, -1), (1, -1))])
    ws = [4.5, 1.6, 4.5, 1.6]; xs = [0, 4.5, 6.1, 10.6, 12.2]
    for i in range(len(path) - 1):
        for q in range(4): j = (q + 1) % 4; s.face((R[i][q], R[i][j], R[i + 1][j], R[i + 1][q]), [(xs[q], L[i]), (xs[q + 1], L[i]), (xs[q + 1], L[i + 1]), (xs[q], L[i + 1])])
    s.face(R[-1], [(0, L[-1]), (4.5, L[-1]), (4.5, L[-1] + .9), (0, L[-1] + .9)])
    # the thumb, over the front of the grip
    th = [(1.0, -F - .5, -1.3, .75), (2.5, -F * .75, -F * .9, .62), (2.9, F * .1, -F - .35, .56), (2.6, F * .95, -F * .7, .5)]; Q = []; tl = [0]
    for i, (a, q, z, h) in enumerate(th):
        p = X(a, q, z); a0, b0 = th[max(i - 1, 0)], th[min(i + 1, 3)]; t = (X(*b0[:3]) - X(*a0[:3])).normalized(); u = (ax - t * ax.dot(t)).normalized(); v = t.cross(u); tl.append(tl[-1] + (0 if i == 0 else (p - X(*th[i - 1][:3])).length)); Q.append([s.add(p + (u * math.cos(k * math.pi / 2 + .785) + v * math.sin(k * math.pi / 2 + .785)) * h * 1.25, bn) for k in range(4)])
    tl = tl[1:]
    for i in range(3):
        for q in range(4): j = (q + 1) % 4; s.face((Q[i][q], Q[i][j], Q[i + 1][j], Q[i + 1][q]), [(13 + q * 1.2, tl[i]), (13 + (q + 1) * 1.2, tl[i]), (13 + (q + 1) * 1.2, tl[i + 1]), (13 + q * 1.2, tl[i + 1])])
    s.face(Q[-1], [(13, tl[-1]), (14.2, tl[-1]), (14.2, tl[-1] + 1.2), (13, tl[-1] + 1.2)])
    out(s); s.chart(); s.hi += hs; return s
# ---- the texture: charts packed, the fine shapes baked on them
def pack(size, pad=3):
    """places every chart in a square of `size` pixels, all at one scale (times its own dens): the largest that fits"""
    def fit(k):
        free = [(0, 0, size, size)]; put = {}
        for i in sorted(range(len(PIECES)), key=lambda i: -max(PIECES[i].w, PIECES[i].h) * PIECES[i].dens - .01 * min(PIECES[i].w, PIECES[i].h)):
            p = PIECES[i]; best = None
            for rot in (0, 1):
                w, h = (p.w, p.h) if not rot else (p.h, p.w); w, h = math.ceil(w * k * p.dens) + 2 * pad + 1, math.ceil(h * k * p.dens) + 2 * pad + 1
                for x, y, W, H in free:
                    if w <= W and h <= H and (best is None or (min(W - w, H - h), max(W - w, H - h)) < best[0]): best = ((min(W - w, H - h), max(W - w, H - h)), x, y, w, h, rot)
            if best is None: return None
            _, x, y, w, h, rot = best; put[i] = (x + pad, y + pad, rot); new = []
            for X, Y, W, H in free:
                if x >= X + W or x + w <= X or y >= Y + H or y + h <= Y: new.append((X, Y, W, H)); continue
                if x > X: new.append((X, Y, x - X, H))
                if x + w < X + W: new.append((x + w, Y, X + W - x - w, H))
                if y > Y: new.append((X, Y, W, y - Y))
                if y + h < Y + H: new.append((X, y + h, W, Y + H - y - h))
            new = [r for r in set(new) if r[2] > 8 and r[3] > 8]; free = [r for r in new if not any(q != r and q[0] <= r[0] and q[1] <= r[1] and q[0] + q[2] >= r[0] + r[2] and q[1] + q[3] >= r[1] + r[3] for q in new)]
        return put
    lo_, hi_ = 2.0, 60.0; best = None
    for _ in range(12):
        k = (lo_ + hi_) / 2; r = fit(k)
        if r: best, lo_ = (r, k), k
        else: hi_ = k
    r, k = best
    for i, (x, y, rot) in r.items():
        p = PIECES[i]; q = k * p.dens; p.px = [[((x + (v if rot else u) * q) / size, (y + (u if rot else v) * q) / size) for u, v in f] for f in p.uv]
    return k
def bake(path, size, samples, sky=(1.25, .42)):
    """the fine shapes with a plain dome of light over them, brighter from above: only shade that is right from every side"""
    s = Piece("inner", "inner"); s.ghost = True; s.f = [tuple(s.add(q, "") for q in ((0, -90, 0), (2.4, -90, 0), (2.4, -90, 2.4), (0, -90, 2.4)))]; s.uv = [[(0, 0), (2.4, 0), (2.4, 2.4), (0, 2.4)]]; s.chart(); s.hi.append(box("inner", (1.2, -89.5, 1.2), (3.4, 1, 3.4), plain("inner", INNER, .9), 0))      # what is seen inside a part
    for i, m_ in enumerate(dict.fromkeys(p.hi[0].data.materials[0] for p in PIECES if getattr(p, "both", 0) == "cloth" and p.hi)):         # the inside of cloth: a plain patch of it, without its emblem, in the shade (it looks down)
        x = 70 + 12 * i; s = Piece("in_" + m_.name, "in_" + m_.name); s.ghost = True; s.f = [tuple(s.add(q, "") for q in ((x, -84, 0), (x, -90, 0), (x + 6, -90, 0), (x + 6, -84, 0)))]; s.uv = [[(0, 6), (0, 0), (6, 0), (6, 6)]]; s.chart(); s.hi.append(box(s.name, (x + 3, -87, .5), (8, 8, 1), m_, 0))
    t0 = time.time(); k = pack(1024)
    if not samples: return               # only the shape and where it lies in the texture
    print("texture:", round(k, 1), "pixels a unit at 1024,", len(PIECES), "pieces")
    sc = bpy.context.scene; sc.render.engine = "CYCLES"; c = sc.cycles; c.device = "CPU"; c.samples = samples; c.use_denoising = False; c.max_bounces = 3; c.use_adaptive_sampling = False; sc.render.threads_mode = "FIXED"; sc.render.threads = 4; sc.view_settings.view_transform = "Standard"; sc.render.use_persistent_data = False
    w = bpy.data.worlds.new("w"); sc.world = w; w.use_nodes = True; nt = w.node_tree; bg = nt.nodes["Background"]; g = nt.nodes.new("ShaderNodeNewGeometry"); sp = nt.nodes.new("ShaderNodeSeparateXYZ"); mr = nt.nodes.new("ShaderNodeMapRange"); nt.links.new(g.outputs["Incoming"], sp.inputs[0]); nt.links.new(sp.outputs[2], mr.inputs[0]); mr.inputs[1].default_value = .8; mr.inputs[2].default_value = -.9; mr.inputs[3].default_value = sky[1]; mr.inputs[4].default_value = sky[0]; nt.links.new(mr.outputs[0], bg.inputs[1]); bg.inputs[0].default_value = (1, 1, 1, 1)
    m = bpy.data.materials.new("bake"); m.use_nodes = True; n = m.node_tree.nodes.new("ShaderNodeTexImage"); m.node_tree.nodes.active = n
    tr = m.node_tree.nodes.new("ShaderNodeBsdfTransparent"); m.node_tree.links.new(tr.outputs[0], next(q for q in m.node_tree.nodes if q.type == "OUTPUT_MATERIAL").inputs[0])   # or the plain shape would shade the fine one where it lies above it
    b = sc.render.bake; b.use_selected_to_active = True; b.use_clear = True; b.margin = 0; b.use_pass_direct = b.use_pass_indirect = True; a = np.zeros((size, size, 4), "f4")
    groups = list(dict.fromkeys(p.group for p in PIECES)); every = [o for p in PIECES for o in p.hi]
    for gr in groups:
        near = {id(o) for p in PIECES if p.group == gr for o in p.hi}   # arms, legs, hands, boots, head and trunk throw no shade on each other: they move
        for o in every: o.hide_render = id(o) not in near
        for p in [p for p in PIECES if p.group == gr]:
            if not p.hi: print("nothing to paint on", p.name); continue
            # a picture of its own, no larger than its chart: a bake costs by the picture's size
            U = [q for f in p.px for q in f]; x0, y0 = (max(0, int(min(q[i] for q in U) * size) - 2) for i in (0, 1)); x1, y1 = (min(size, int(max(q[i] for q in U) * size) + 3) for i in (0, 1)); w_, h_ = x1 - x0, y1 - y0; img = bpy.data.images.new("part", w_, h_, alpha=True); img.generated_color = (0, 0, 0, 0); n.image = img
            me = bpy.data.meshes.new("lo_" + p.name); me.from_pydata([tuple(v) for v in p.v], [], p.f); u = me.uv_layers.new(name="uv"); i = 0
            for f in p.px:
                for q in f: u.data[i].uv = ((q[0] * size - x0) / w_, (q[1] * size - y0) / h_); i += 1
            me.materials.append(m); me.polygons.foreach_set("use_smooth", [True] * len(me.polygons)); lo = bpy.data.objects.new("lo_" + p.name, me); sc.collection.objects.link(lo); bpy.context.view_layer.update()
            for o in list(bpy.context.view_layer.objects):
                if o: o.select_set(False)
            for o in p.hi: o.select_set(True)
            lo.select_set(True); bpy.context.view_layer.objects.active = lo; b.cage_extrusion = p.ext; b.max_ray_distance = p.ext + p.deep
            bpy.ops.object.bake(type="COMBINED"); bpy.data.objects.remove(lo); c_ = np.empty(w_ * h_ * 4, "f4"); img.pixels.foreach_get(c_); c_ = c_.reshape(h_, w_, 4); hit = c_[..., 3] > .5; a[y0:y1, x0:x1][hit] = c_[hit]; bpy.data.images.remove(img)
    ok = a[..., 3] > .5; print("painted", round(ok.mean() * 100), "% of the texture")
    # where a ray met nothing (and between the charts) the nearest colours go on; then to 1024, and a little lighter: the game shades it once more
    col = a[..., :3] * ok[..., None]; w_ = ok.astype("f4")
    for _ in range(size // 24):
        if w_.all(): break
        c_, n_ = np.zeros_like(col), np.zeros_like(w_)
        for d in ((0, 1), (0, -1), (1, 0), (-1, 0)): c_ += np.roll(col * w_[..., None], d, (0, 1)); n_ += np.roll(w_, d, (0, 1))
        new = (w_ == 0) & (n_ > 0); col[new] = c_[new] / n_[new][:, None]; w_[new] = 1
    q = size // 1024; col = col.reshape(1024, q, 1024, q, 3).mean((1, 3)) if q > 1 else col; col = np.clip(col, 0, 1) ** GAMMA; o_ = np.ones((1024, 1024, 4), "f4"); o_[..., :3] = col
    im2 = bpy.data.images.new("out", 1024, 1024, alpha=False); im2.pixels.foreach_set(o_.ravel()); im2.filepath_raw = path; im2.file_format = "PNG"; im2.save()
    if os.environ.get("MISSED"): o_[..., :3] = ok[::q, ::q, None]; im2.pixels.foreach_set(o_.ravel()); im2.filepath_raw = path[:-4] + "_missed.png"; im2.save()
    print("baked in", round(time.time() - t0), "s", flush=True)
def write(path):
    """every triangle of the figure: [[x, y, z, u, v, bone] * 3]; the pieces of the left side a second time, mirrored"""
    T = []; parts = []; inner = []; g = next(p for p in PIECES if p.name == "inner"); gu = [sum(q[i] for q in g.px[0]) / 4 for i in (0, 1)]; gr = .32 * (max(q[0] for q in g.px[0]) - min(q[0] for q in g.px[0]))
    for p in PIECES:
        U = [q for f in p.px for q in f]; parts.append(dict(name=p.name, material=p.hi[0].data.materials[0].name.split(".")[0] if p.hi else "", box=[round(q, 5) for q in (min(q[0] for q in U), 1 - max(q[1] for q in U), max(q[0] for q in U), 1 - min(q[1] for q in U))], left=[], right=[]))
        for f, uv in zip(p.f, p.px):
            t0 = len(T); q = [[*(round(c, 4) for c in p.v[i]), round(u, 6), round(1 - v, 6), p.b[i]] for i, (u, v) in zip(f, uv)]; tri = [[q[0], q[i], q[i + 1]] for i in range(1, len(q) - 1)]
            if len(q) == 4 and (V(q[0][:3]) - V(q[2][:3])).length > (V(q[1][:3]) - V(q[3][:3])).length: tri = [[q[1], q[2], q[3]], [q[1], q[3], q[0]]]
            tri = [t for t in tri if (V(t[1][:3]) - V(t[0][:3])).cross(V(t[2][:3]) - V(t[0][:3])).length > 1e-5]; T += tri
            n_ = len(tri); lay = lambda t: t
            if getattr(p, "both", 0) == "cloth" and p.hi:
                h = [q for q in next(q for q in PIECES if q.name == "in_" + p.hi[0].data.materials[0].name).px[0]]; b_ = [(min(q[i] for q in h), max(q[i] for q in h)) for i in (0, 1)]; a_ = [(min(q[i] for q in U), max(q[i] for q in U)) for i in (0, 1)]; at = lambda q, i: b_[i][0] + (b_[i][1] - b_[i][0]) * (.08 + .84 * (q - a_[i][0]) / (a_[i][1] - a_[i][0]))
                lay = lambda t: [[*c[:3], round(at(c[3], 0), 6), round(1 - at(1 - c[4], 1), 6), c[5]] for c in t]
            if getattr(p, "both", False) or p.twin and all(c[2] < p.twin for t in tri for c in t): tri = tri + [lay(t[::-1]) for t in tri]; T += tri[n_:]
            if getattr(p, "ghost", False): del T[t0:]; continue
            inner += range(t0 + n_, len(T))
            parts[-1]["left"] += range(t0, len(T)); t0 = len(T)
            if p.mirror: T += [[[round(2 * CX - c[0], 4), *c[1:5], c[5].replace("SX", "DX").replace("_l", "_r")] for c in t[::-1]] for t in tri]
            if p.mirror: inner += range(t0 + n_, len(T))
            parts[-1]["right"] += range(t0, len(T))
        for f in [] if getattr(p, "ghost", False) else seal(p):
            t = [[*(round(c, 4) for c in p.v[i]), round(gu[0] + gr * math.cos(2.1 * k), 6), round(1 - gu[1] - gr * math.sin(2.1 * k), 6), p.b[i]] for k, i in enumerate(f)]
            if (V(t[1][:3]) - V(t[0][:3])).cross(V(t[2][:3]) - V(t[0][:3])).length < 1e-4: continue
            parts[-1]["left"].append(len(T)); inner.append(len(T)); T.append(t)
            if p.mirror: parts[-1]["right"].append(len(T)); inner.append(len(T)); T.append([[round(2 * CX - c[0], 4), *c[1:5], c[5].replace("SX", "DX").replace("_l", "_r")] for c in t[::-1]])
    soft = [i for p, q in zip(PIECES, parts) if p.soft for i in q["left"] + q["right"]]
    json.dump(dict(tris=T, parts=parts, glass=GLASS, inner=inner, soft=soft), open(path, "w")); n = {}
    for p in PIECES: n[p.name] = sum(len(f) - 2 for f in p.f) * (2 if p.mirror else 1) * (2 if getattr(p, "both", False) else 1)
    print("triangles", len(T), "of them inside", len(inner), sorted(n.items(), key=lambda q: -q[1]))
# ---- used by both sides' classes
low = lambda p: B("Dorso3") if p.z > 57.5 else "pack" if p.z > 50 else B("Dorso1") if p.z > 46.4 else B("Dorso") if p.z > 42.4 else B("Bacino")      # what hangs down the back: the lower half goes with the hips
def stripes(n, a, b, bare, scale=1.75):
    """warning bands, straight as seen from the front or the back"""
    s = Mat(n); x = s.add("ShaderNodeSeparateXYZ"); s.link(s.co, x.inputs[0]); c = s.mix(s.ramp(s.math("SINE", s.math("MULTIPLY", s.math("ADD", x.outputs[0], x.outputs[2]), scale)), -.08, .08), b, a)
    e = s.edge(); c = s.mix(s.math("MULTIPLY", s.ramp(s.math("ADD", s.math("MULTIPLY", e, .55), s.math("MULTIPLY", s.noise(.8, 6, .65), .8)), .62, .66), 1), c, bare); return s.done(s.used(c), .5)

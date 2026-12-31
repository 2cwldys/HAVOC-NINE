"""The kit of the minigun mutants, on mut.py's: one body part at a time, not mirrored (no two sides are alike), fine enough for veins, stitches and wrinkles.
A part is a skin (volumes blended into each other) and hard pieces; its light is painted into the picture: soft light from above, what lies deep is dark, and metal
gets its shine there, as the game draws a model without any. x forward, y left, z up, one unit a game unit."""
import os, sys, math
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from mut import *
# material: base colour, second colour (patches), colour of the seams and hollows, cells, their size, bump, shine, how narrow it is, grime
STUFF = {
    'steel': ('46423C', '5A544B', '14110D', .0, 4.0, .12, 2.0, 9, .45), 'iron': ('1F1C1B', '37302B', '0A0808', .0, 5.0, .7, .42, 18, .5), 'edge': ('4A4036', '85755F', '17100B', .0, 3.0, .6, 1.1, 14, .9),
    'worn': ('2E211A', '5A4031', '0E0907', .0, 6.0, .9, .9, 14, .9), 'brass': ('3F2C16', '6F5229', '130B04', .0, 3.0, .5, 1.2, 14, .9), 'gold': ('4E3A1C', '94753F', '0E0803', .0, 1.0, 1.0, 1.6, 12, 1.),
    'pale': ('5E5149', '7D6E62', '1D120F', .0, 1.3, .55, .8, 9, .8), 'grey': ('4A4541', '6E675D', '14110F', .0, 5.0, .8, .4, 14, .8), 'flesh': ('5F473D', '7F6759', '200E0B', .0, 1.6, .6, .7, 10, .7),
    'torn': ('4E100D', '7C211A', '160303', .55, .7, 1.4, .75, 22, .4), 'vein': ('3E2A30', '6A4A4C', '180B0E', .0, 1.0, .2, .8, 16, .2), 'scar': ('6E4A40', '8A6457', '2A110E', .0, .8, .7, .45, 14, .3),
    'thread': ('120E0D', '2A211D', '050404', .0, .5, .5, .25, 10, .2), 'bone': ('857353', 'B09C75', '2A1C10', .1, 2.0, .7, .4, 16, .7), 'rubber': ('17151A', '2B282C', '060506', .0, 2.0, .3, .5, 16, .4),
    'void': ('020101', '030202', '000000', .0, 1.0, .0, .0, 10, .0), 'wet': ('030202', '050303', '000000', .0, 1.0, .0, 7.0, 90, .0), 'black': ('0B0A0A', '1B1817', '030303', .0, 3.0, .5, 1.3, 30, .4), 'crust': ('2A2523', '615850', '060505', .95, .5, 1.8, .8, 16, .7), 'raw': ('4A2E29', '6B4A41', '1A0A08', .0, 1.0, .9, .7, 14, .5),
    'eye': ('2A1D14', '40301F', '100503', .0, 1.0, .1, 4.0, 60, .2), 'dark': ('0C0808', '1A0E0C', '030202', .0, 1.0, .4, .2, 10, .2), 'glow': ('C8571A', 'F0A048', '7A2408', .0, 1.0, .1, .6, 10, .0),
    'cloth': ('1C1817', '2C2521', '080606', .0, 2.0, 1.0, .08, 6, .5), 'leather': ('2A1F19', '45332A', '0D0807', .35, 1.2, .8, .3, 12, .6), 'blood': ('3E0908', '5E120E', '160202', .0, 1.5, .5, .9, 26, .2)}
MATS.clear(); MATS.update(STUFF)


class Part(Creature):
    def __init__(s, name, seed=1): super().__init__(name); s.rng = np.random.default_rng(seed); s.marks, s.shades = [], []

    def all(s): return s.v              # nothing is mirrored

    def f(s, P):
        P = np.atleast_2d(P); D = np.full(len(P), 1e3)
        for q in s.v:
            if (min(q['ra'], q['rb']) if q['t'] == 'c' else q['r'].min()) < .38: continue
            d = s.dist(q, P); D = smin(D, d, q['k']) if q['op'] > 0 else -smin(-D, d, q['k'])
        return D

    def grad(s, P, e=.05): P = np.atleast_2d(P); g = np.stack([s.f(P + V(*[(e if i == j else 0) for j in range(3)])) - s.f(P - V(*[(e if i == j else 0) for j in range(3)])) for i in range(3)], 1); return g / np.maximum(np.linalg.norm(g, axis=1, keepdims=True), 1e-9)

    def onto(s, P, deep=0, n=5):
        """points laid onto the skin as it is now, `deep` under it"""
        P = np.atleast_2d(np.array(P, float))
        for _ in range(n): P = P - s.grad(P) * (s.f(P) + deep)[:, None] * .9
        return P

    def bone_at(s, p): return min((q for q in s.v if q['op'] > 0 and (q['t'] == 'e' or q['ra'] > .38)), key=lambda q: s.dist(q, np.atleast_2d(p))[0])['bone']

    def line(s, pts, r, mat, deep=None, k=.2, op=1, step=.5, taper=True):
        """a cord, a crease (op=-1) or a scar that follows the skin through pts"""
        pts = [V(*p) for p in pts]; X = [pts[0]]
        for a, b in zip(pts, pts[1:]): n = max(1, int(np.linalg.norm(b - a) / step)); X += [a + (b - a) * i / n for i in range(1, n + 1)]
        X = np.array(X); 
        for _ in range(2): X[1:-1] = (X[:-2] + 2 * X[1:-1] + X[2:]) / 4
        X = s.onto(X, r * .3 if deep is None else deep); n = len(X); R = [r * (math.sin(math.pi * (.12 + .76 * i / max(n - 1, 1))) ** .6 if taper else 1) for i in range(n)]
        return [dict(t='c', a=X[i], b=X[i + 1], ra=R[i], rb=R[i + 1], bone=s.bone_at(X[i]), mat=mat, k=k, sq=None, op=op) for i in range(n - 1)]

    def put(s, *ls):
        for l in ls: s.v += l

    def vein(s, p, d, length, r, turn=.5, fork=.12, mat='vein'):
        """a vein that wanders from p along d, thins and forks"""
        out = []; p = s.onto(V(*p), r * .2)[0]; d = nrm(V(*d)); L = 0
        while L < length and r > .07:
            n = s.grad(p)[0]; d = nrm(d - n * (d @ n) + np.cross(n, d) * s.rng.normal(0, turn)); q = s.onto(p + d * .7, r * .2)[0]; out.append(dict(t='c', a=p, b=q, ra=r, rb=r * .97, bone=s.bone_at(p), mat=mat, k=r * .9, sq=None, op=1)); d = nrm(d * .6 + nrm(q - p) * .4); p = q; r *= .975; L += .7
            if s.rng.random() < fork: out += s.vein(p, d + np.cross(n, d) * s.rng.choice([-1, 1]) * .9, (length - L) * .6, r * .7, turn, fork * .5, mat)
        return out

    def seam(s, pts, w=.9, gap=1.1, r=.16, crease=.22, mat='thread', step=.4):
        """a cut sewn shut: a furrow with swollen lips, and thick thread across it"""
        s.put(s.line(pts, crease * 1.9, 'scar', crease * .9, .5)); s.put(s.line(pts, crease, 'torn', -crease * .25, .15, -1)); X = [s.onto(V(*pts[0]))[0]]
        P = [V(*p) for p in pts]; T = np.array([a + (b - a) * i / 20 for a, b in zip(P, P[1:]) for i in range(20)] + [P[-1]]); T = s.onto(T); L = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(T, axis=0), axis=1))])
        for l in np.arange(gap * .5, L[-1], gap):
            i = min(int(np.searchsorted(L, l)), len(T) - 1); p = T[i]; t = nrm(T[min(i + 1, len(T) - 1)] - T[max(i - 1, 0)]); n = s.grad(p)[0]; c = nrm(np.cross(n, t) + t * s.rng.normal(0, .25)); h = w * s.rng.uniform(.8, 1.2); b = s.bone_at(p)
            E_ = s.onto(np.array([p - c * h, p + c * h]), r * .2); M = p + n * r * 1.5; s.horn([E_[0] - n * r, E_[0] + n * r * .8, M, E_[1] + n * r * .8, E_[1] - n * r], [r * .8, r, r, r, r * .8], b, mat, 5); s.hard[-1] = (*s.hard[-1][:3], 'fine')

    def patch(s, c, r, mat, power=3.): s.marks.append((V(*c), V(*(r if hasattr(r, '__len__') else (r, r, r))), mat, power))

    def shade(s, c, r, by): s.shades.append((V(*c), V(*(r if hasattr(r, '__len__') else (r, r, r))), by))     # little light comes there

    # ---- hard pieces
    def hose(s, pts, r, bone, mat='brass', rib=.0, pitch=.8, n=7, bones=None, low=None):
        """a hose through pts; rib: its rings stand out so far"""
        P = [V(*p) for p in pts]
        def at(t):
            t = min(max(t, 0), 1) * (len(P) - 1); j = min(int(t), len(P) - 2); f = t - j; a, b = P[j], P[j + 1]; p0, p3 = P[j - 1] if j else 2 * a - b, P[j + 2] if j + 2 < len(P) else 2 * b - a
            return .5 * (2 * a + (b - p0) * f + (2 * p0 - 5 * a + 4 * b - p3) * f * f + (3 * a - p0 - 3 * b + p3) * f ** 3)
        L = sum(np.linalg.norm(at((i + 1) / 60) - at(i / 60)) for i in range(60))
        def make(hi):
            N = 20 if hi else n; M = int(max(L / min(.12, pitch / 7 if rib else 1), 8)) if hi else (low or (len(P) - 1) * 3); vs, fs = [], []; up = None
            for i in range(M + 1):
                t = i / M; c = at(t); d = nrm(at(t + .01) - at(t - .01)); u = nrm(np.cross(d, V(0, .3, 1) if abs(d[2]) < .85 else V(1, 0, 0))) if up is None else nrm(up - d * (up @ d)); up = u; w = np.cross(d, u); q = r * (1 + (rib * (abs(math.sin(math.pi * t * L / pitch)) ** .7 - .5) if hi else rib * .3)) if rib else r
                for k in range(N): a = 2 * math.pi * k / N; vs.append(c + (u * math.cos(a) + w * math.sin(a)) * q)
            for i in range(M):
                for k in range(N): fs.append((i * N + k, i * N + (k + 1) % N, (i + 1) * N + (k + 1) % N, (i + 1) * N + k))
            return vs, fs + [tuple(range(N))[::-1], tuple(range(M * N, M * N + N))]
        s.add(make, bone, mat)

    def turned(s, a, b, prof, bone, mat='iron', n=8, hollow=0):
        """a turned piece on the line a-b: prof [(place along it 0..1, radius)]; hollow: a bore of that radius at its end b"""
        a, b = V(*a), V(*b); d = nrm(b - a); u = nrm(np.cross(d, V(0, 0, 1) if abs(d[2]) < .9 else V(1, 0, 0))); w = np.cross(d, u); pr = list(prof) + ([(prof[-1][0], hollow), (prof[-1][0] - .35, hollow)] if hollow else [])
        def make(hi):
            N = n * 4 if hi else n; vs, fs = [], []; Q = []
            for i, (t, r) in enumerate(pr):
                if hi and 0 < i < len(pr) - 1: # a small chamfer
                    (t0, r0), (t1, r1) = pr[i - 1], pr[i + 1]; L = np.linalg.norm(b - a); e = .09; p0, p, p1 = V(t0 * L, r0), V(t * L, r), V(t1 * L, r1); l0, l1 = np.linalg.norm(p0 - p), np.linalg.norm(p1 - p); q0, q1 = p + (p0 - p) * min(e / max(l0, 1e-6), .4), p + (p1 - p) * min(e / max(l1, 1e-6), .4); Q += [(q0[0] / L, q0[1]), (q1[0] / L, q1[1])]
                else: Q.append((t, r))
            for t, r in Q:
                for k in range(N): g = 2 * math.pi * k / N; vs.append(a + (b - a) * t + (u * math.cos(g) + w * math.sin(g)) * r)
            M = len(Q)
            for i in range(M - 1):
                for k in range(N): fs.append((i * N + k, i * N + (k + 1) % N, (i + 1) * N + (k + 1) % N, (i + 1) * N + k))
            return vs, fs + [tuple(range(N))[::-1], tuple(range((M - 1) * N, M * N))]
        s.add(make, bone, mat)

    def box(s, c, size, bone, mat='iron', rot=(0, 0, 0), taper=(1, 1), bev=.14):
        c, h = V(*c), V(*size) / 2; R = np.array(Euler([math.radians(x) for x in rot]).to_matrix())
        def make(hi):
            bm = bmesh.new(); bmesh.ops.create_cube(bm, size=2)
            for v in bm.verts: k = taper if v.co.x > 0 else (1, 1); v.co = Vector((v.co.x * h[0], v.co.y * h[1] * k[0], v.co.z * h[2] * k[1]))
            if hi: bmesh.ops.bevel(bm, geom=bm.edges[:] + bm.verts[:], offset=min(bev, h.min() * .6), segments=2, affect='EDGES', profile=.6)
            bm.verts.ensure_lookup_table(); vs = [c + R @ np.array(v.co) for v in bm.verts]; bm.verts.index_update(); fs = [tuple(v.index for v in f.verts) for f in bm.faces]; bm.free(); return vs, fs
        s.add(make, bone, mat)

    def rivet(s, p, n, r, bone, mat='steel', low=False):
        p, n = V(*p), nrm(V(*n)); s.turned(p - n * r * .3, p + n * r * .75, [(0, r * 1.05), (.45, r), (.8, r * .75), (1, r * .3)], bone, mat, 6)
        if not low: s.hard[-1] = (*s.hard[-1][:3], 'fine')

    def slab(s, fn, nu, nv, thick, bone, mat, rim=None, rimw=.12, dent=0, seed=3):
        """a curved plate: fn(u, v) -> place, u and v from 0 to 1; rim: the material of its edge"""
        rng = np.random.default_rng(seed); G_ = rng.normal(0, 1, (7, 7)) * dent; dents = [(rng.uniform(.1, .9), rng.uniform(.1, .9), rng.uniform(.05, .16), rng.uniform(.3, 1)) for _ in range(9)] if dent else []
        def make(hi):
            U, W = (nu * 8, nv * 8) if hi else (nu, nv); T = np.array([[fn(i / U, j / W) for j in range(W + 1)] for i in range(U + 1)]); du = np.gradient(T, axis=0); dv = np.gradient(T, axis=1); n = np.cross(du, dv); n /= np.maximum(np.linalg.norm(n, axis=2, keepdims=True), 1e-9); vs = []
            for lay in (0, 1):
                for i in range(U + 1):
                    for j in range(W + 1):
                        u, v = i / U, j / W; e = min(u, 1 - u, v, 1 - v); h = 0
                        if hi:
                            h = -sum(q * dent * max(0, 1 - ((u - a) ** 2 + (v - b) ** 2) / r_ ** 2) ** 2 for a, b, r_, q in dents); h -= thick * .5 * max(0, 1 - e / .025) ** 2
                            if rim and e < rimw: h += thick * .35 * min(1, (rimw - e) / .02)
                        vs.append(T[i, j] + n[i, j] * (h if lay == 0 else -thick))
            q = (U + 1) * (W + 1); I = lambda i, j, l=0: i * (W + 1) + j + q * l; fs = []
            for i in range(U):
                for j in range(W): fs += [(I(i, j), I(i + 1, j), I(i + 1, j + 1), I(i, j + 1)), (I(i, j, 1), I(i, j + 1, 1), I(i + 1, j + 1, 1), I(i + 1, j, 1))]
            for i in range(U): fs += [(I(i, 0), I(i, 0, 1), I(i + 1, 0, 1), I(i + 1, 0)), (I(i, W), I(i + 1, W), I(i + 1, W, 1), I(i, W, 1))]
            for j in range(W): fs += [(I(0, j), I(0, j + 1), I(0, j + 1, 1), I(0, j, 1)), (I(U, j), I(U, j, 1), I(U, j + 1, 1), I(U, j + 1))]
            return vs, fs
        def mats(m):
            """each fine point's material: the rim, or the plate"""
            U, W = nu * 8, nv * 8; return [mat if not rim or min(i / U, 1 - i / U, j / W, 1 - j / W) > rimw else rim for _ in (0, 1) for i in range(U + 1) for j in range(W + 1)]
        make.mats = mats; s.add(make, bone, mat)


def weights(c, P):
    """points x materials, from the volumes near each point"""
    mats = list(MATS); m = np.full(len(P), 1e3); w = np.zeros((len(P), len(mats)), np.float32); near = []
    for q in c.v:
        X = np.array([q['a'], q['b']]) if q['t'] == 'c' else q['c'][None]; R = (max(q['ra'], q['rb']) if q['t'] == 'c' else q['r'].max()) + 1.2; I = np.where(((P > X.min(0) - R) & (P < X.max(0) + R)).all(1))[0]
        if not len(I): continue
        d = c.dist(q, P[I]); near.append((q, I, d))
        if q['op'] > 0: m[I] = np.minimum(m[I], d)
    who = np.zeros(len(P), int); names = []
    for q, I, d in near:
        if q['op'] > 0:
            if q['bone'] not in names: names.append(q['bone'])
            t = d <= m[I] + 1e-9; who[I[t]] = names.index(q['bone'])
    c.who = [names[i] for i in who]
    for q, I, d in near:
        s_ = .3 if (q['ra'] if q['t'] == 'c' else q['r'].min()) > .5 else .1; w[I, mats.index(q['mat'])] += np.exp(-np.clip(d - m[I], 0, 50) / s_) * (2 if s_ < .3 else 1) if q['op'] > 0 else 6 * np.exp(-np.abs(d) / (s_ * (.7 if s_ > .2 else .3)))
    w[w.sum(1) < 1e-6, 0] = 1; w /= w.sum(1, keepdims=True)
    for p, r, mat, power in c.marks: # a stain, a graze, bare metal: with a ragged edge
        d = (((P - p) / r) ** 2).sum(1); t = (np.sin(P[:, 0] * 2.1 + P[:, 2] * 1.3) * np.cos(P[:, 1] * 2.7 - P[:, 2] * 1.9) + .5 * np.sin(P[:, 1] * 5.3 + P[:, 0] * 4.1)) * .35; k = np.clip((1 - d + t) * power, 0, 1)[:, None]; one = np.zeros(len(mats)); one[mats.index(mat)] = 1; w = w * (1 - k) + one * k
    return w


def dye(o, w):
    P = np.empty(len(o.data.vertices) * 3); o.data.vertices.foreach_get('co', P); a = o.data.attributes.new('rest', 'FLOAT_COLOR', 'POINT'); a.data.foreach_set('color', np.concatenate([P.reshape(-1, 3), np.ones((len(P) // 3, 1))], 1).astype(np.float32).ravel())
    mats = list(MATS); A = [np.array([hx(MATS[m][i]) for m in mats]) for i in range(3)]; X = np.array([MATS[m][3:6] for m in mats], float); S = np.array([(MATS[m][6], MATS[m][7] / 100, MATS[m][8]) for m in mats])
    for n, t in (('cA', A[0]), ('cB', A[1]), ('cC', A[2]), ('cX', X), ('cS', S)): a = o.data.attributes.new(n, 'FLOAT_COLOR', 'POINT'); a.data.foreach_set('color', np.concatenate([w @ t, np.ones((len(w), 1))], 1).astype(np.float32).ravel())

    k = lambda *n: sum(w[:, mats.index(m)] for m in n); a = o.data.attributes.new('cM', 'FLOAT_COLOR', 'POINT'); a.data.foreach_set('color', np.stack([k('vein'), k('torn', 'blood', 'raw'), k('glow'), np.ones(len(w))], 1).astype(np.float32).ravel())     # what a strain colours: veins, wounds, lamps


def owner(o, who):
    from gunrig import NAMES; a = o.data.attributes.new('bone', 'INT', 'POINT'); a.data.foreach_set('value', [NAMES.index(b) if b in NAMES else -1 for b in who])


def dim(o, c):
    P = np.empty(len(o.data.vertices) * 3); o.data.vertices.foreach_get('co', P); P = P.reshape(-1, 3); L = np.ones(len(P))
    for p, r, by in c.shades: L *= 1 - by * np.exp(-(((P - p) / r) ** 2).sum(1))
    a = o.data.attributes.new('cL', 'FLOAT', 'POINT'); a.data.foreach_set('value', L.astype(np.float32))


LIGHTS = (((.52, -.42, .74), 1.0), ((.2, .92, .3), .22), ((-.7, .2, .68), .4)) # where the shine comes from: above and before him, and from both sides
def enamel(top=2.05, low=.035, ao=5.0):
    """the colour with its light painted in, as an emission: the same from every side"""
    m = bpy.data.materials.new('enamel'); m.use_nodes = True; N, L = m.node_tree.nodes, m.node_tree.links; N.clear()
    def node(t, **k):
        x = N.new('ShaderNode' + t)
        for a, v in k.items(): setattr(x, a, v)
        return x
    lk = lambda v, i: L.new(v, i) if hasattr(v, 'node') else setattr(i, 'default_value', v)
    def M(op, a, b=0., c=False): x = node('Math', operation=op, use_clamp=c); lk(a, x.inputs[0]); lk(b, x.inputs[1]); return x.outputs[0]
    def mx(f, a, b, t='MIX'): x = node('Mix', data_type='RGBA', blend_type=t); lk(f, x.inputs[0]); lk(a, x.inputs[6]); lk(b, x.inputs[7]); return x.outputs[2]
    def rmp(v, a, b, c=0., d=1.): x = node('MapRange'); lk(v, x.inputs[0]); [setattr(x.inputs[i + 1], 'default_value', q) for i, q in enumerate((a, b, c, d))]; return x.outputs[0]
    at = lambda n: node('Attribute', attribute_name=n).outputs['Color']
    def sep(v): x = node('SeparateColor'); L.new(v, x.inputs[0]); return x.outputs
    geo = node('NewGeometry'); pos = at('rest'); cells, size, bump = sep(at('cX')); shine, nar, grime = sep(at('cS'))
    def noise(sc, det=5, dist=0., rough=.6): x = node('TexNoise'); L.new(pos, x.inputs['Vector']); x.inputs['Scale'].default_value = sc; x.inputs['Detail'].default_value = det; x.inputs['Distortion'].default_value = dist; x.inputs['Roughness'].default_value = rough; return x.outputs[0]
    big, mid, fine, pit = noise(.17, 4, .5), noise(.7, 7, .6), noise(3.2, 5), noise(9, 3)
    vor = node('TexVoronoi', feature='DISTANCE_TO_EDGE'); L.new(pos, vor.inputs['Vector']); L.new(M('DIVIDE', 1., size), vor.inputs['Scale']); crack = rmp(vor.outputs[0], 0, .14)
    c = mx(rmp(mid, .36, .68), at('cA'), at('cB')); c = mx(M('MULTIPLY', M('SUBTRACT', 1., crack), cells), c, at('cC')); c = mx(M('MULTIPLY', M('MULTIPLY', rmp(big, .46, .7), grime), .8), c, at('cC')); c = mx(M('MULTIPLY', M('MULTIPLY', rmp(fine, .52, .74), grime), .6), c, at('cC'))
    pt = geo.outputs['Pointiness']; edge_ = mx(1., mx(.6, at('cB'), (0, 0, 0, 1)), mx(1., (.36, .32, .26, 1), M('MULTIPLY', shine, .55, True), 'MULTIPLY'), 'ADD'); c = mx(M('MULTIPLY', rmp(pt, .54, .63), .8), c, edge_); c = mx(M('MULTIPLY', rmp(pt, .47, .39), .8), c, at('cC'))
    h = M('ADD', M('MULTIPLY', M('SUBTRACT', crack, 1.), cells), M('ADD', M('MULTIPLY', mid, .7), M('ADD', M('MULTIPLY', fine, .35), M('MULTIPLY', pit, .08)))); b = node('Bump'); L.new(h, b.inputs['Height']); L.new(M('MULTIPLY', bump, .5), b.inputs['Strength']); b.inputs['Distance'].default_value = .5; nn = b.outputs[0]
    A = node('AmbientOcclusion', samples=12); A.inputs['Distance'].default_value = ao; L.new(nn, A.inputs['Normal']); occ = M('POWER', A.outputs['AO'], 1.9)
    def dot(v): x = node('VectorMath', operation='DOT_PRODUCT'); L.new(nn, x.inputs[0]); x.inputs[1].default_value = tuple(nrm(V(*v))); return x.outputs['Value']
    up = rmp(dot((.46, -.36, .81)), -.75, 1., 0., 1.); light = M('ADD', low, M('MULTIPLY', M('MULTIPLY', M('POWER', up, 3.2), occ), top)); dl = node('Attribute', attribute_name='cL').outputs['Fac']; light = M('MULTIPLY', light, dl); out = mx(1., c, light, 'MULTIPLY'); sp = 0.
    for d, k in LIGHTS: sp = M('ADD', sp, M('MULTIPLY', M('POWER', M('MAXIMUM', dot(d), 0.), M('MULTIPLY', nar, 100.)), k))
    sp = M('MULTIPLY', M('MULTIPLY', M('MULTIPLY', sp, shine), dl), M('MULTIPLY', M('POWER', occ, 1.5), rmp(fine, .66, .42, .5, 1.))); out = mx(1., out, mx(1., mx(.45, at('cB'), (1, .93, .82, 1)), sp, 'MULTIPLY'), 'ADD')
    nz = dot((.30, -.22, .93)); metal = rmp(shine, 1., 1.8); sky = M('ADD', M('MULTIPLY', M('POWER', rmp(nz, .30, 1.), 3.4), 1.9), M('MULTIPLY', M('MULTIPLY', rmp(nz, -.65, -.25), rmp(nz, .15, -.25)), .22)); mir = M('MULTIPLY', M('MULTIPLY', M('MULTIPLY', sky, occ), dl), M('MULTIPLY', metal, rmp(big, .75, .25, .45, 1.)))
    out = mx(M('MULTIPLY', metal, .35), out, (0, 0, 0, 1)); out = mx(1., out, mx(1., (.40, .365, .30, 1), mir, 'MULTIPLY'), 'ADD')
    e = node('Emission'); L.new(out, e.inputs[0]); o = node('OutputMaterial'); L.new(e.outputs[0], o.inputs[0]); return m


def marks():
    """only where the veins (red), the wounds (green) and the lamps (blue) are: a strain colours these and nothing else"""
    m = bpy.data.materials.new('marks'); m.use_nodes = True; N, L = m.node_tree.nodes, m.node_tree.links; N.clear(); a = N.new('ShaderNodeAttribute'); a.attribute_name = 'cM'; e = N.new('ShaderNodeEmission'); L.new(a.outputs['Color'], e.inputs[0]); o = N.new('ShaderNodeOutputMaterial'); L.new(e.outputs[0], o.inputs[0]); return m


def cycles(samples=16):
    sc = bpy.context.scene; sc.render.engine = 'CYCLES'; sc.render.threads_mode = 'FIXED'; sc.render.threads = 4; sc.cycles.samples = samples; sc.cycles.use_denoising = False; sc.view_settings.view_transform = 'Standard'; p = bpy.context.preferences.addons['cycles'].preferences
    try: p.compute_device_type = 'OPTIX'; p.refresh_devices(); [setattr(d, 'use', d.type == 'OPTIX') for d in p.devices]; sc.cycles.device = 'GPU'
    except Exception as e: print('no graphics card for this:', e); sc.cycles.device = 'CPU'
    return sc


def fine(c, vox=.2):
    """-> the fine objects of a part (skin first)"""
    out = []
    if c.v: P, F = c.skin(vox); o = mesh('skin', P, F); dye(o, weights(c, P)); owner(o, c.who); out.append(o); print(c.name, 'skin', len(P), 'points', flush=True)
    names = list(MATS)
    for make, bone, mat, _ in c.hard:
        vs, fs = make(1); o = mesh('hard', vs, fs); bm = bmesh.new(); bm.from_mesh(o.data); bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:]); bm.to_mesh(o.data); bm.free(); w = np.zeros((len(vs), len(names))); ms = make.mats(1) if hasattr(make, 'mats') else [mat] * len(vs); w[np.arange(len(vs)), [names.index(m) for m in ms]] = 1; dye(o, w); owner(o, [bone] * len(vs)); out.append(o)
    m = enamel()
    for o in out: dim(o, c); o.data.materials.append(m); o.data.polygons.foreach_set('use_smooth', [True] * len(o.data.polygons))
    return out


def shoot(path, target, yaw=0, pitch=5, dist=60, lens=85, size=(700, 700), back=(.012, .010, .010)):
    sc = bpy.context.scene; cam = sc.camera
    if not cam: cam = bpy.data.objects.new('cam', bpy.data.cameras.new('cam')); bpy.context.collection.objects.link(cam); sc.camera = cam; w = bpy.data.worlds.new('w'); w.use_nodes = True; w.node_tree.nodes['Background'].inputs[0].default_value = (*back, 1); sc.world = w
    a, b = math.radians(yaw), math.radians(pitch); t = Vector(target); d = Vector((math.cos(a) * math.cos(b), math.sin(a) * math.cos(b), math.sin(b))); cam.location = t + d * dist; cam.rotation_euler = (-d).to_track_quat('-Z', 'Y').to_euler(); cam.data.lens = lens; sc.render.resolution_x, sc.render.resolution_y = size; sc.render.filepath = path; bpy.ops.render.render(write_still=True)

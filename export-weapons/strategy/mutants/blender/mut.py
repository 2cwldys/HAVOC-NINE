"""Creature kit. A body is a list of muscle volumes (capsules, ellipsoids) blended into one skin, each with its bone and its material; hard parts (plates, horns, claws,
teeth, scrap iron) are own meshes. The fine model gives the 512 texture of the low one by baking; the low one is built as a half and mirrored, both halves share the picture.
x forward, y left, z up, one unit a game unit."""
import bpy, bmesh, math, os, sys, json
import numpy as np
from mathutils import Matrix, Vector, Euler
HERE = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'source')
V = lambda *a: np.array(a, np.float64)
nrm = lambda v: v / (np.linalg.norm(v) or 1)
def hx(s): c = [int(s[i:i + 2], 16) / 255 for i in (0, 2, 4)]; return [x / 12.92 if x <= .04045 else ((x + .055) / 1.055) ** 2.4 for x in c]
# material: colour A, colour B (patches), seams, strength of the cells, their size, bump, roughness of the patches
MATS = {
    'chitin': ('3B271D', '6A452E', '170C08', .7, 7.0, 1.0), 'iron': ('4A3A30', '8A4B22', '1A1210', .25, 9.0, .8), 'flesh': ('7E3527', 'AE5F45', '3A120E', .35, 2.6, .8), 'raw': ('7C2A20', 'AE5642', '43100C', .28, 2.4, .9),
    'bone': ('B59B72', 'D9C39A', '5C4427', .1, 4.0, .4), 'claw': ('2A211B', '6A563C', '0E0A08', .1, 3.0, .3), 'sand': ('927249', 'B99A68', '54391F', .6, 8.0, 1.0), 'hide': ('6E4A30', '94683F', '2E1A10', .28, 3.4, .9),
    'glow': ('4CB82C', '86E04A', '1F5E14', .0, 3.0, .1), 'dark': ('15100E', '2A1B16', '050303', .1, 3.0, .5)}


def smin(a, b, k): h = np.maximum(k - np.abs(a - b), 0) / k; return np.minimum(a, b) - h * h * k * .25


class Creature:
    def __init__(s, name): s.name, s.v, s.hard, s.bones = name, [], [], {}

    def bone(s, name, parent, at): s.bones[name] = (parent, V(*at)); return name

    # ---- volumes; a name that ends in L is on the left (y > 0) and gets its mirror image
    def cap(s, a, b, ra, rb, bone, mat='hide', k=4, sq=None, op=1): s.v.append(dict(t='c', a=V(*a), b=V(*b), ra=ra, rb=rb, bone=bone, mat=mat, k=k, sq=sq, op=op))

    def ell(s, c, r, bone, mat='hide', k=4, rot=(0, 0, 0), op=1): s.v.append(dict(t='e', c=V(*c), r=V(*r), R=np.array(Euler([math.radians(x) for x in rot]).to_matrix()), bone=bone, mat=mat, k=k, op=op))

    def path(s, pts, rs, bones, mat='hide', k=4, sq=None):
        for i in range(len(pts) - 1): s.cap(pts[i], pts[i + 1], rs[i], rs[i + 1], bones[i] if isinstance(bones, (list, tuple)) else bones, mat, k, sq)

    @staticmethod
    def dist(q, P):
        if q['t'] == 'c':
            a, b = q['a'], q['b']; ab = b - a; t = np.clip(((P - a) @ ab) / max(ab @ ab, 1e-9), 0, 1); d = P - a - t[..., None] * ab
            if q['sq']:
                u, f = V(*q['sq'][:3]), q['sq'][3]; du = d @ u; d = d + (du * (1 / f - 1))[..., None] * u
            return np.sqrt((d * d).sum(-1)) - (q['ra'] + (q['rb'] - q['ra']) * t)
        d = (P - q['c']) @ q['R']; r = q['r']; k0 = np.sqrt(((d / r) ** 2).sum(-1)); k1 = np.sqrt(((d / r ** 2) ** 2).sum(-1)); return np.where(k0 < 1e-6, -r.min(), k0 * (k0 - 1) / np.maximum(k1, 1e-9))

    def all(s):
        out = []
        for q in s.v:
            out.append(q)
            if q['bone'].endswith('L'):
                m = dict(q); f = V(1, -1, 1); m['bone'] = q['bone'][:-1] + 'R'
                if q['t'] == 'c': m['a'], m['b'] = q['a'] * f, q['b'] * f; m['sq'] = q['sq'] and (q['sq'][0], -q['sq'][1], q['sq'][2], q['sq'][3])
                else: m['c'] = q['c'] * f; F = np.diag(f); m['R'] = F @ q['R'] @ F
                out.append(m)
        return out

    def skin(s, h=.8):
        """the blended surface as a mesh (surface nets)"""
        vs = s.all(); lo, hi = V(1e9, 1e9, 1e9), V(-1e9, -1e9, -1e9)
        for q in vs:
            if q['op'] < 0: continue
            R = max(q['ra'], q['rb']) if q['t'] == 'c' else q['r'].max(); c = [q['a'], q['b']] if q['t'] == 'c' else [q['c']]
            for x in c: lo = np.minimum(lo, x - R - 3); hi = np.maximum(hi, x + R + 3)
        lo = np.floor(lo / h) * h; n = np.ceil((hi - lo) / h).astype(int) + 1; D = np.full(n, 50., np.float32)
        ax = [lo[i] + h * np.arange(n[i]) for i in range(3)]
        for q in vs:
            R = max(q['ra'], q['rb']) if q['t'] == 'c' else q['r'].max(); pad = R + q['k'] + 3 * h; c = np.array([q['a'], q['b']] if q['t'] == 'c' else [q['c']])
            i0 = np.maximum(((c.min(0) - pad - lo) / h).astype(int), 0); i1 = np.minimum(((c.max(0) + pad - lo) / h).astype(int) + 2, n); sl = tuple(slice(a, b) for a, b in zip(i0, i1))
            P = np.stack(np.meshgrid(*[ax[i][sl[i]] for i in range(3)], indexing='ij'), -1); d = s.dist(q, P)
            D[sl] = smin(D[sl], d, q['k']) if q['op'] > 0 else -smin(-D[sl], d, q['k'])
        I = D < 0; C = np.zeros(n - 1, int); offs = [(i, j, k) for i in (0, 1) for j in (0, 1) for k in (0, 1)]
        g = lambda A, o: A[o[0]:n[0] - 1 + o[0], o[1]:n[1] - 1 + o[1], o[2]:n[2] - 1 + o[2]]
        for o in offs: C += g(I, o)
        act = (C > 0) & (C < 8); idx = np.full(n - 1, -1); ids = np.argwhere(act); idx[act] = np.arange(len(ids)); S = np.zeros((len(ids), 3)); W = np.zeros(len(ids))
        for a in offs:
            for x in range(3):
                if a[x]: continue
                b = list(a); b[x] = 1; da, db = g(D, a)[act], g(D, b)[act]; m = (da < 0) != (db < 0); t = np.where(m, da / np.where(m, da - db, 1), 0)
                p = np.tile(np.array(a, float), (len(ids), 1)); p[:, x] = t; S[m] += p[m]; W[m] += 1
        P = lo + h * (ids + S / W[:, None]); F = []
        for x in range(3):
            y, z = (x + 1) % 3, (x + 2) % 3; s0 = [slice(1, -1)] * 3; s0[x] = slice(0, -1); s1 = [slice(1, -1)] * 3; s1[x] = slice(1, None); A, B = I[tuple(s0)], I[tuple(s1)]; e = np.argwhere(A != B)
            if not len(e): continue
            sg = A[tuple(e.T)]; e = e + 1; e[:, x] -= 1; q = []
            for dy, dz in ((1, 1), (0, 1), (0, 0), (1, 0)): c = e.copy(); c[:, y] -= dy; c[:, z] -= dz; q.append(idx[tuple(c.T)])
            q = np.stack(q, 1); q[~sg] = q[~sg][:, ::-1]; F.append(q)
        return P, np.concatenate(F)

    # ---- hard parts: both a low and a fine form
    def add(s, make, bone, mat, solo=False): s.hard.append((make, bone, mat, solo))

    def horn(s, pts, rs, bone, mat='bone', n=5, flat=None, solo=False, seg=None):
        """a horn, claw, spine or blade along points; flat: (direction, factor) squashes its section"""
        P = [V(*p) for p in pts]
        def make(hi):
            N = n * 3 if hi else n; M = (len(P) - 1) * 4 + 1 if hi else len(P); vs, fs = [], []; up = None
            for i in range(M):
                t = i / (M - 1) * (len(P) - 1); j = min(int(t), len(P) - 2); f = t - j; a, b = P[j], P[j + 1]
                if hi: p0, p3 = P[max(j - 1, 0)], P[min(j + 2, len(P) - 1)]; c = .5 * (2 * a + (b - p0) * f + (2 * p0 - 5 * a + 4 * b - p3) * f * f + (3 * a - p0 - 3 * b + p3) * f ** 3)
                else: c = a + (b - a) * f
                r = rs[j] + (rs[j + 1] - rs[j]) * f; d = nrm(P[min(j + 1 + (f > .5), len(P) - 1)] - P[max(j - (f < .5), 0)]) if hi else nrm(P[min(i + 1, len(P) - 1)] - P[max(i - 1, 0)])
                u = nrm(np.cross(d, V(0, 1, 0) if abs(d[1]) < .8 else V(1, 0, 0))) if up is None else nrm(up - d * (up @ d)); up = u; w = np.cross(d, u)
                for k in range(N):
                    a_ = 2 * math.pi * k / N; o = (u * math.cos(a_) + w * math.sin(a_)) * r
                    if flat: ax = nrm(V(*flat[0])); o = o - ax * (o @ ax) * (1 - flat[1])
                    vs.append(c + o)
            for i in range(M - 1):
                for k in range(N): a_, b_ = i * N + k, i * N + (k + 1) % N; fs.append((a_, b_, b_ + N, a_ + N))
            if rs[-1] < .25: # a point: the last ring falls together
                e = len(vs) - N; tip = np.mean(vs[e:], 0); vs = vs[:e] + [tip]; fs = [f for f in fs if max(f) < e] + [((M - 2) * N + k, (M - 2) * N + (k + 1) % N, e) for k in range(N)]
            else: fs.append(tuple(range(len(vs) - N, len(vs))))
            return vs, fs
        s.add(make, bone, mat, solo)

    def plate(s, a, b, w, up, bone, mat='chitin', arch=.35, bulge=.12, thick=1.6, nu=3, nv=4, solo=False, rough=.5, point=0):
        """a curved plate from a to b (its middle line), w: half widths along it; arch: how far its sides bend down, bulge: how far its middle stands up"""
        a, b, up = V(*a), V(*b), nrm(V(*up)); d = b - a; L = np.linalg.norm(d); d = d / L; up = nrm(up - d * (up @ d)); sd = np.cross(up, d); rng = np.random.default_rng(int(abs(a.sum() * 100 + L * 10)))
        def make(hi):
            U, W = (nu * 5, nv * 5) if hi else (nu, nv); J = rng.normal(0, 1, (U + 1, W + 1)) if hi else None; vs, fs = [], []
            for lay in (0, 1):
                for i in range(U + 1):
                    t = i / U; x = t * (len(w) - 1); j = min(int(x), len(w) - 2); hw = w[j] + (w[j + 1] - w[j]) * (x - j)
                    for k in range(W + 1):
                        v = 2 * k / W - 1; p = a + d * L * (t + point * abs(v) * (t - .5)) + sd * hw * v - up * arch * hw * v * v + up * bulge * L * (1 - (2 * t - 1) ** 2)
                        edge = max(abs(v), abs(2 * t - 1))
                        if hi: p = p - up * thick * .55 * max(0, (edge - .86) / .14) ** 2 + up * J[i, k] * .10 * rough + (sd * (v > 0 or -1) + d * (t > .5 or -1)) * J[i, k] * .22 * rough * (edge > .97)
                        vs.append(p - up * thick * lay)
            q = (U + 1) * (W + 1); id_ = lambda i, k, l=0: i * (W + 1) + k + q * l
            for i in range(U):
                for k in range(W):
                    fs.append((id_(i, k), id_(i, k + 1), id_(i + 1, k + 1), id_(i + 1, k)))
                    if hi: fs.append((id_(i, k, 1), id_(i + 1, k, 1), id_(i + 1, k + 1, 1), id_(i, k + 1, 1)))
            for i in range(U): fs += [(id_(i, 0), id_(i + 1, 0), id_(i + 1, 0, 1), id_(i, 0, 1)), (id_(i + 1, W), id_(i, W), id_(i, W, 1), id_(i + 1, W, 1))]
            for k in range(W): fs += [(id_(0, k + 1), id_(0, k), id_(0, k, 1), id_(0, k + 1, 1)), (id_(U, k), id_(U, k + 1), id_(U, k + 1, 1), id_(U, k, 1))]
            return vs, [f[::-1] for f in fs]
        s.add(make, bone, mat, solo)

    # ---- meshes
    def bone_of(s, P, body_only=True):
        """each point's bone: that of the volume it lies nearest to"""
        best, who = np.full(len(P), 1e9), np.zeros(len(P), int); names = list(s.names()); vs = [q for q in s.all() if q['op'] > 0]
        for q in vs: d = s.dist(q, P); m = d < best; best[m] = d[m]; who[m] = names.index(q['bone'])
        return who

    def names(s):
        out = []
        for b in s.bones: out += [b, b[:-1] + 'R'] if b.endswith('L') else [b]
        return out

    def pivot(s, b): return s.bones[b][1] if b in s.bones else s.bones[b[:-1] + 'L'][1] * V(1, -1, 1)

    def parent(s, b):
        if b in s.bones: return s.bones[b][0]
        p = s.bones[b[:-1] + 'L'][0]; return p[:-1] + 'R' if p and p.endswith('L') else p

    def pose(s, rot, move={}):
        """rot: bone -> (x, y, z) degrees about the world axes at rest, applied at its joint, parents first; one without L or R is given as named"""
        M = {}
        def of(b):
            if b in M: return M[b]
            up = of(s.parent(b)) if s.parent(b) else Matrix(); c = Vector(s.pivot(b)); r = Euler([math.radians(x) for x in rot.get(b, (0, 0, 0))], 'XYZ').to_matrix().to_4x4()
            M[b] = up @ Matrix.Translation(c + Vector(move.get(b, (0, 0, 0)))) @ r @ Matrix.Translation(-c); return M[b]
        return [of(b) for b in s.names()]


def mesh(name, P, F):
    m = bpy.data.meshes.new(name); m.from_pydata([tuple(map(float, p)) for p in P], [], [tuple(int(i) for i in f) for f in F]); m.validate(); m.update(); o = bpy.data.objects.new(name, m); bpy.context.collection.objects.link(o); return o


def only(o): bpy.ops.object.select_all(action='DESELECT'); o.select_set(True); bpy.context.view_layer.objects.active = o


def colours(o, mats, w):
    """w: vertices x materials -> the shader's attributes"""
    A, B, C = (np.array([hx(MATS[m][i]) for m in mats]) for i in range(3)); X = np.array([MATS[m][3:6] for m in mats])
    for n, t in (('cA', A), ('cB', B), ('cC', C), ('cX', X)):
        a = o.data.attributes.new(n, 'FLOAT_COLOR', 'POINT'); a.data.foreach_set('color', np.concatenate([w @ t, np.ones((len(w), 1))], 1).astype(np.float32).ravel())


def paint(tint=None):
    m = bpy.data.materials.new('fine'); m.use_nodes = True; N, L = m.node_tree.nodes, m.node_tree.links; N.clear(); at = lambda n: (lambda x: (setattr(x, 'attribute_name', n), x)[1])(N.new('ShaderNodeAttribute')).outputs['Color']
    def node(t, **k):
        x = N.new('ShaderNode' + t)
        for a, v in k.items():
            if a.startswith('i_'): x.inputs[int(a[2:])].default_value = v
            else: setattr(x, a, v)
        return x
    def mixc(f, a, b, t='MIX'):
        x = node('Mix', data_type='RGBA', blend_type=t); L.new(f, x.inputs[0]) if hasattr(f, 'node') else setattr(x.inputs[0], 'default_value', f)
        for i, v in ((6, a), (7, b)): L.new(v, x.inputs[i]) if hasattr(v, 'node') else setattr(x.inputs[i], 'default_value', v)
        return x.outputs[2]
    def math_(op, a, b=0, c=False):
        x = node('Math', operation=op, use_clamp=c)
        for i, v in enumerate((a, b)): L.new(v, x.inputs[i]) if hasattr(v, 'node') else setattr(x.inputs[i], 'default_value', v)
        return x.outputs[0]
    def ramp(v, a, b): x = node('MapRange'); L.new(v, x.inputs[0]); x.inputs[1].default_value = a; x.inputs[2].default_value = b; return x.outputs[0]
    geo = node('NewGeometry'); pos = geo.outputs['Position']; X = node('SeparateColor'); L.new(at('cX'), X.inputs[0]); cells, size, bump = X.outputs
    def noise(sc, det=5, dist=0): x = node('TexNoise'); L.new(pos, x.inputs['Vector']); x.inputs['Scale'].default_value = sc; x.inputs['Detail'].default_value = det; x.inputs['Distortion'].default_value = dist; return x.outputs[0]
    big, mid, fine = noise(.055, 3), noise(.24, 6, .4), noise(1.3, 4)
    vor = node('TexVoronoi', feature='DISTANCE_TO_EDGE'); L.new(pos, vor.inputs['Vector']); L.new(math_('DIVIDE', 1.0, size), vor.inputs['Scale']); seam = ramp(vor.outputs[0], .0, .12)
    c = mixc(ramp(mid, .38, .66), at('cA'), at('cB')); c = mixc(math_('MULTIPLY', ramp(big, .55, .72), .45), c, at('cC'))
    c = mixc(math_('MULTIPLY', math_('SUBTRACT', 1, seam), cells), c, at('cC')); c = mixc(math_('MULTIPLY', ramp(fine, .5, .8), .25), c, at('cC'))
    edge = ramp(geo.outputs['Pointiness'], .53, .62); c = mixc(math_('MULTIPLY', edge, .5), c, at('cB'), 'SCREEN'); hol = ramp(geo.outputs['Pointiness'], .47, .38); c = mixc(math_('MULTIPLY', hol, .7), c, at('cC'))
    h = math_('ADD', math_('MULTIPLY', seam, math_('MULTIPLY', cells, .9)), math_('ADD', math_('MULTIPLY', mid, .8), math_('MULTIPLY', fine, .25))); b = node('Bump'); L.new(h, b.inputs['Height']); L.new(math_('MULTIPLY', bump, .55), b.inputs['Strength']); b.inputs['Distance'].default_value = 1.2
    d = node('BsdfDiffuse'); L.new(c, d.inputs[0]); L.new(b.outputs[0], d.inputs['Normal']); out = node('OutputMaterial'); L.new(d.outputs[0], out.inputs[0]); return m


def dome(top=1.25, low=.32, col=(1, .97, .92)):
    w = bpy.data.worlds.new('dome'); bpy.context.scene.world = w; w.use_nodes = True; N, L = w.node_tree.nodes, w.node_tree.links; N.clear(); g = N.new('ShaderNodeTexCoord'); s = N.new('ShaderNodeSeparateXYZ'); L.new(g.outputs['Generated'], s.inputs[0])
    r = N.new('ShaderNodeMapRange'); L.new(s.outputs[2], r.inputs[0]); r.inputs[1].default_value = -.5; r.inputs[2].default_value = .9; r.inputs[3].default_value = low; r.inputs[4].default_value = top; b = N.new('ShaderNodeBackground'); b.inputs[0].default_value = (*col, 1); L.new(r.outputs[0], b.inputs[1]); o = N.new('ShaderNodeOutputWorld'); L.new(b.outputs[0], o.inputs[0]); return w


def build(c, tris=1000, size=512, vox=.8, samples=48):
    """-> the low model as an object with its picture (tex_<name>.png) and mesh_<name>.json"""
    sc = bpy.context.scene; sc.render.engine = 'CYCLES'; sc.cycles.device = 'CPU'; sc.render.threads_mode = 'FIXED'; sc.render.threads = 4
    P, F = c.skin(vox); body = mesh('body', P, F); only(body); print('skin', len(P), 'points', flush=True)
    mats = list(MATS); vs = [q for q in c.all() if q['op'] > 0]; w = np.zeros((len(P), len(mats))); D = np.stack([c.dist(q, P) for q in vs], 1); D -= D.min(1, keepdims=True)
    for j, q in enumerate(vs): w[:, mats.index(q['mat'])] += np.exp(-D[:, j] / .32)
    for q in [q for q in c.all() if q['op'] < 0]: w[:, mats.index(q['mat'])] += 6 * np.exp(-np.abs(c.dist(q, P)) / .5)
    colours(body, mats, w / w.sum(1, keepdims=True)); body.data.polygons.foreach_set('use_smooth', [True] * len(body.data.polygons))
    fine, low, names = [body], [], c.names(); f = V(1, -1, 1)
    for make, bone, mat, solo in c.hard:
        for hi in (1, 0):
            vs_, fs_ = make(hi)
            for side in ((1, -1) if bone.endswith('L') and hi and not solo else (1,)):
                o = mesh('h', [p * (f if side < 0 else 1) for p in vs_], fs_ if side > 0 else [x[::-1] for x in fs_])
                if hi: one = np.zeros((len(o.data.vertices), len(mats))); one[:, mats.index(mat)] = 1; colours(o, mats, one); o.data.polygons.foreach_set('use_smooth', [True] * len(o.data.polygons)); fine.append(o); o.visible_diffuse = o.visible_shadow = not bone.startswith(('arm', 'fore')) # a plate that moves away leaves no dark patch
                else: a = o.data.attributes.new('bone', 'INT', 'POINT'); a.data.foreach_set('value', [names.index(bone)] * len(o.data.vertices)); a = o.data.attributes.new('solo', 'INT', 'POINT'); a.data.foreach_set('value', [int(solo)] * len(o.data.vertices)); low.append(o)
    # the low half of the skin
    half = body.copy(); half.data = body.data.copy(); bpy.context.collection.objects.link(half); only(half)
    for a in ('cA', 'cB', 'cC', 'cX'): half.data.attributes.remove(half.data.attributes[a])
    bm = bmesh.new(); bm.from_mesh(half.data); bmesh.ops.bisect_plane(bm, geom=bm.verts[:] + bm.edges[:] + bm.faces[:], plane_co=(0, 0, 0), plane_no=(0, 1, 0), clear_inner=True, dist=1e-4); bmesh.ops.triangulate(bm, faces=bm.faces[:])
    for v in bm.verts:
        if any(e.is_boundary for e in v.link_edges): v.co.y = 0
    bm.to_mesh(half.data); bm.free(); mod = half.modifiers.new('d', 'DECIMATE'); mod.ratio = tris / 2 / len(half.data.polygons); mod.use_collapse_triangulate = True; bpy.ops.object.modifier_apply(modifier='d')
    bm = bmesh.new(); bm.from_mesh(half.data)
    for v in bm.verts:
        if v.co.y < .35 or any(e.is_boundary for e in v.link_edges): v.co.y = 0
    bmesh.ops.dissolve_degenerate(bm, edges=bm.edges[:], dist=.02); bm.to_mesh(half.data); bm.free()
    Q = np.array([v.co for v in half.data.vertices]); a = half.data.attributes.new('bone', 'INT', 'POINT'); a.data.foreach_set('value', c.bone_of(Q + V(0, .05, 0)))
    # skin that lies under a hard part is never seen: it goes
    from mathutils.bvhtree import BVHTree
    trees = [(BVHTree.FromPolygons([v.co for v in o.data.vertices], [tuple(p.vertices) for p in o.data.polygons]), o.data.attributes['bone'].data[0].value) for o in low]; bm = bmesh.new(); bm.from_mesh(half.data); gone = []; bl = bm.verts.layers.int['bone'] # only under a part of the same bone: the others move away
    for f_ in bm.faces:
        m_ = f_.calc_center_median(); pts = [m_] + [m_.lerp(v.co, 1.12) for v in f_.verts]
        if all(any((lambda r: r[0] is not None and r[1].dot(f_.normal) > .2)(t.ray_cast(p + f_.normal * .01, f_.normal, 3.2)) for t, b_ in trees if all(v[bl] == b_ for v in f_.verts)) for p in pts): gone.append(f_)
    print('hidden', len(gone) * 2, 'of', len(bm.faces) * 2, flush=True); bmesh.ops.delete(bm, geom=gone, context='FACES'); bm.to_mesh(half.data); bm.free()
    bpy.ops.object.select_all(action='DESELECT')
    for o in low + [half]: o.select_set(True)
    bpy.context.view_layer.objects.active = half; bpy.ops.object.join(); lo = half; lo.name = c.name
    bm = bmesh.new(); bm.from_mesh(lo.data); bmesh.ops.bisect_plane(bm, geom=bm.verts[:] + bm.edges[:] + bm.faces[:], plane_co=(0, 0, 0), plane_no=(0, 1, 0), clear_inner=True, dist=1e-3); bmesh.ops.triangulate(bm, faces=bm.faces[:]); bm.to_mesh(lo.data); bm.free()
    only(lo); bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT'); bpy.ops.uv.smart_project(angle_limit=math.radians(72), island_margin=.004, area_weight=.4); bpy.ops.uv.average_islands_scale(); bpy.ops.uv.pack_islands(margin=.004, rotate=True, scale=True, shape_method='CONCAVE'); bpy.ops.object.mode_set(mode='OBJECT')
    lo.data.polygons.foreach_set('use_smooth', [True] * len(lo.data.polygons)); bpy.ops.object.shade_auto_smooth(angle=math.radians(52)) if 0 else None
    # the picture
    img = bpy.data.images.new('tex', size, size); m = bpy.data.materials.new('low'); m.use_nodes = True; t = m.node_tree.nodes.new('ShaderNodeTexImage'); t.image = img; m.node_tree.nodes.active = t; lo.data.materials.clear(); lo.data.materials.append(m)
    pm = paint(); bpy.ops.object.select_all(action='DESELECT')
    for o in fine: o.data.materials.clear(); o.data.materials.append(pm); o.select_set(True)
    lo.select_set(True); bpy.context.view_layer.objects.active = lo; dome(); sc.cycles.samples = samples; b = sc.render.bake; b.use_pass_direct = b.use_pass_indirect = b.use_pass_color = True; b.margin = 8
    bpy.ops.object.bake(type='DIFFUSE', use_selected_to_active=True, cage_extrusion=2.2, max_ray_distance=6.0); img.filepath_raw = f'{HERE}/tex_{c.name}.png'; img.file_format = 'PNG'; img.save()
    # whole again
    mod = lo.modifiers.new('m', 'MIRROR'); mod.use_axis = (False, True, False); mod.use_clip = True; mod.merge_threshold = .01; only(lo); bpy.ops.object.modifier_apply(modifier='m')
    bm = bmesh.new(); bm.from_mesh(lo.data); sl = bm.verts.layers.int.get('solo'); bmesh.ops.delete(bm, geom=[v for v in bm.verts if sl and v[sl] and v.co.y < 0], context='VERTS'); bm.to_mesh(lo.data); bm.free() # what sits on one side only
    d = lo.data; b = np.zeros(len(d.vertices), int); d.attributes['bone'].data.foreach_get('value', b); y = np.array([v.co.y for v in d.vertices]); nm = names
    b = [nm.index(nm[i][:-1] + 'R') if nm[i].endswith('L') and yy < -.001 else i for i, yy in zip(b, y)]
    uv = d.uv_layers.active.data; T = [[(li, d.loops[li].vertex_index) for li in p.loop_indices] for p in d.polygons]
    json.dump(dict(name=c.name, bones=[dict(name=n, parent=c.parent(n), at=[float(x) for x in c.pivot(n)]) for n in nm], v=[[round(x, 3) for x in v.co] for v in d.vertices], b=[int(x) for x in b], t=[[[v, round(uv[l].uv.x, 5), round(uv[l].uv.y, 5)] for l, v in p] for p in T]), open(f'{HERE}/mesh_{c.name}.json', 'w'))
    P = np.array([v.co for v in d.vertices]); print(c.name, len(T), 'triangles', len(P), 'points, box', P.min(0).round(), P.max(0).round(), flush=True)

"""The picture of a mutant is baked with the body at rest, so what a plate or a limb covers there came out black, and shows black once the plate moves away.
This paints those parts: the low model's own colours without light, taken as a dim light would show them, wherever the baked picture is darker.
   blender --background --factory-startup --python relight.py -- hound|breaker|reaper     after creatures.py; changes ../source/tex_<name>.png, a second run changes nothing"""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from creatures import *
from mathutils.kdtree import KDTree
DIM = float(os.environ.get('DIM', '.3'))


def relight(n):
    bpy.ops.wm.read_factory_settings(use_empty=True); sc = bpy.context.scene; sc.render.engine = 'CYCLES'; sc.cycles.device = 'CPU'; sc.render.threads_mode = 'FIXED'; sc.render.threads = 4; sc.cycles.samples = 8
    c = KINDS[n][0](); d = json.load(open(f'{HERE}/mesh_{n}.json')); P = np.array(d['v'], float); mats = list(MATS)
    # which piece of the mesh a point belongs to, and which hard part that piece is: the rest is skin
    up = list(range(len(P)))
    def root(i):
        while up[i] != i: up[i] = up[up[i]]; i = up[i]
        return i
    for t in d['t']:
        for k in (1, 2): up[root(t[k][0])] = root(t[0][0])
    R = np.array([root(i) for i in range(len(P))]); tree = KDTree(sum(len(m(0)[0]) for m, *_ in c.hard)); own = []
    for h, (make, *_) in enumerate(c.hard):
        for v in make(0)[0]: tree.insert(Vector(v), len(own)); own.append(h)
    tree.balance(); w = np.zeros((len(P), len(mats))); vs = [q for q in c.all() if q['op'] > 0]; D = np.stack([c.dist(q, P) for q in vs], 1); D -= D.min(1, keepdims=True)
    for j, q in enumerate(vs): w[:, mats.index(q['mat'])] += np.exp(-D[:, j] / .32)
    for q in [q for q in c.all() if q['op'] < 0]: w[:, mats.index(q['mat'])] += 6 * np.exp(-np.abs(c.dist(q, P)) / .5)
    hard = 0
    for r in set(R):
        I = np.where(R == r)[0]; hit = []
        for i in I:
            for f in (1, -1):
                _, k, dist = tree.find((P[i][0], P[i][1] * f, P[i][2]))
                if dist < .06: hit.append(own[k]); break
        if len(hit) > .6 * len(I): h = max(set(hit), key=hit.count); w[I] = 0; w[I, mats.index(c.hard[h][2])] = 1; hard += 1
    print(n, len(set(R)), 'pieces,', hard, 'of them hard parts,', len(c.hard), 'made', flush=True)
    solo = {i for i in range(len(P)) if P[i][1] < -.01}; T = [t for t in d['t'] if not all(v[0] in solo or P[v[0]][1] < .001 for v in t)]; seen = {tuple(round(x, 4) for v in t for x in v[1:]) for t in T}
    T += [t for t in d['t'] if all(v[0] in solo or P[v[0]][1] < .001 for v in t) and not seen & {tuple(round(x, 4) for v in o for x in v[1:]) for o in (t, t[::-1], [t[1], t[0], t[2]], [t[0], t[2], t[1]], t[1:] + t[:1], t[2:] + t[:2])}] # a mirrored half has the same picture: only the left one is painted
    o = mesh(n, P, [[v[0] for v in t] for t in T]); assert len(o.data.polygons) == len(T); u = o.data.uv_layers.new(name='u')
    for p, t in zip(o.data.polygons, T):
        k = {v[0]: v[1:] for v in t}
        for l in p.loop_indices: u.data[l].uv = k[o.data.loops[l].vertex_index]
    colours(o, mats, w / w.sum(1, keepdims=True)); m = paint(); N, L = m.node_tree.nodes, m.node_tree.links
    for l in [l for l in L if l.from_socket.name == 'Pointiness']: s = l.to_socket; L.remove(l); s.default_value = .5 # the low model's corners are no wrinkles
    size = 512; img = bpy.data.images.new('c', size, size); t = N.new('ShaderNodeTexImage'); t.image = img; N.active = t; o.data.materials.append(m); only(o); b = sc.render.bake; b.use_pass_direct = b.use_pass_indirect = False; b.use_pass_color = True; b.margin = 6
    bpy.ops.object.bake(type='DIFFUSE'); C = np.array(img.pixels[:]).reshape(size, size, 4)[..., :3]
    f = f'{HERE}/tex_{n}.png'; I = bpy.data.images.load(f); X = np.array(I.pixels[:]).reshape(size, size, 4); lin = lambda a: np.where(a <= .04045, a / 12.92, ((a + .055) / 1.055) ** 2.4); srgb = lambda a: np.where(a <= .0031308, a * 12.92, 1.055 * np.maximum(a, 1e-9) ** (1 / 2.4) - .055)
    old, low = lin(X[..., :3]), lin(C) * DIM; y = lambda a: a @ V(.3, .59, .11); g = (y(old) < y(low))[..., None]; print(n, f'{g.mean() * 100:.1f}% painted; light of the rest {np.median((y(old) / np.maximum(y(lin(C)), 1e-4))[~g[..., 0]]):.2f}', flush=True)
    X[..., :3] = np.where(g, srgb(low), X[..., :3]); I.pixels[:] = X.ravel(); I.filepath_raw = f; I.file_format = 'PNG'; I.save()
    if os.environ.get('COLOUR'): img.filepath_raw = os.environ['COLOUR']; img.file_format = 'PNG'; img.save()


if __name__ == '__main__':
    for n in sys.argv[sys.argv.index('--') + 1].split(','): relight(n)

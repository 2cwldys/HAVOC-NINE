"""Pictures and films of the minigun mutants as the game has them (gunbake.py's parts, gunmoves.py's movements).
blender --background --factory-startup --python gunfilm.py -- sheet <parts folder> <picture prefix> <movements,...> [frames]"""
import os, sys, json; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from gunkit import *
from gunrig import NAMES, PIV
import gunmoves
SETS = { # head, arms, trunk, shoulder plates, weapon
    'butcher': ('head4', 'arms1', 'trunk4', 'pads4', 'gun'), 'juggernaut': ('head4', 'arms3', 'trunk4', 'pads6', 'gun'), 'warlord': ('head2', 'arms3', 'trunk2', 'pads2', 'launcher'), 'stitched': ('head1', 'arms1', 'trunk1', 'pads1', 'gun'), 'plague': ('head3', 'arms2', 'trunk3', 'pads3', 'gun'),
    'crusher': ('head1', 'arms2', 'trunk5', 'pads5', 'hammer'), 'crusher2': ('head2', 'arms3', 'trunk5', 'pads1', 'hammer'), 'ripper': ('head2', 'arms2', 'trunk5', None, 'machetes'), 'ripper1': ('head1', 'arms3', 'trunk5', None, 'machetes'), 'brute': ('head1', 'arms1', 'trunk5', None, None)}
TALL = {'warlord': 1.08}     # slightly taller than the others
LOW = {}


def picture(path, alpha=False): i = bpy.data.images.load(path); i.alpha_mode = 'CHANNEL_PACKED' if alpha else 'NONE'; return i


def glow_mat(name, img, power=1., lit=.0, tint=(1, 1, 1), interp='Linear'):
    """the picture as it is; lit: so much of a real light (a muzzle flash) shows on it too"""
    m = bpy.data.materials.new(name); m.use_nodes = True; N, L = m.node_tree.nodes, m.node_tree.links; N.clear(); t = N.new('ShaderNodeTexImage'); t.image = img; t.interpolation = interp; e = N.new('ShaderNodeEmission'); e.inputs[1].default_value = power; x = N.new('ShaderNodeMix'); x.data_type = 'RGBA'; x.blend_type = 'MULTIPLY'; x.inputs[0].default_value = 1; x.inputs[7].default_value = (*tint, 1); L.new(t.outputs[0], x.inputs[6]); L.new(x.outputs[2], e.inputs[0]); o = N.new('ShaderNodeOutputMaterial'); out = e.outputs[0]
    if lit: d = N.new('ShaderNodeBsdfDiffuse'); g = N.new('ShaderNodeMix'); g.data_type = 'RGBA'; g.blend_type = 'ADD'; g.inputs[0].default_value = 1; g.inputs[7].default_value = (lit, lit, lit, 1); L.new(x.outputs[2], g.inputs[6]); L.new(g.outputs[2], d.inputs[0]); a = N.new('ShaderNodeAddShader'); L.new(out, a.inputs[0]); L.new(d.outputs[0], a.inputs[1]); out = a.outputs[0]
    L.new(out, o.inputs[0]); return m


def part(folder, n, tint=(1, 1, 1), power=1.35, lit=.06, strain=None):
    k = (n, tint, strain)
    if k not in LOW:
        d = json.load(open(f'{folder}/{n}.json')); d['t'] = list({tuple(sorted(c[0] for c in t)): t for t in reversed(d['t'])}.values()); m = glow_mat(n, picture(f'{folder}/{n}_{strain}.png' if strain and os.path.exists(f'{folder}/{n}_{strain}.png') else f'{folder}/{n}.png'), power, lit, tint); LOW[k] = (np.array(d['v']), np.array([NAMES.index(b) for b in d['b']]), [[c[0] for c in t] for t in d['t']], np.array([c[1:] for t in d['t'] for c in t], np.float32), m)
    return LOW[k]


class Mutant:
    def __init__(s, folder, kind, scale=1.25, tint=(1, 1, 1), strain=None):
        s.o, s.scale, s.kind, s.parts, s.gone = [], scale * (TALL.get(kind, 1) if isinstance(kind, str) else 1), kind, SETS[kind] if isinstance(kind, str) else kind, set()
        for n in [x for x in s.parts if x] + ['legs']:
            v, b, t, uv, m = part(folder, n, tint, strain=strain); o = mesh(n, v, t); u = o.data.uv_layers.new(name='uv'); u.data.foreach_set('uv', uv.ravel()); o.data.materials.append(m); o.data.polygons.foreach_set('use_smooth', [True] * len(o.data.polygons)); s.o.append((o, v, b))
        w = s.parts[4]; s.w = {'gun': 'gun', 'launcher': 'gun', 'hammer': 'hammer'}.get(w, 'blades')

    def shape(s, p):
        """points of all its parts in pose p, before scale and place"""
        G = [(p.turn(b), p.place(b)) for b in NAMES]; R = np.array([g[0] for g in G]); T = np.array([g[1] for g in G]); P = np.array([PIV[b] for b in NAMES]); return [np.einsum('nij,nj->ni', R[b], v - P[b]) + T[b] for _, v, b in s.o]

    def show(s, p, at=(0, 0, 0), yaw=0., floor=True, spin=None, tilt=None):
        if spin is not None and s.w == 'gun': a = math.radians(spin); c, n = math.cos(a), math.sin(a); p.R['rotor'] = p.R['gun'] @ np.array([[1, 0, 0], [0, c, -n], [0, n, c]]); p.P['rotor'] = p.P['gun']
        X = s.shape(p); z = min(x[:, 2].min() for (o, _, b), x in zip(s.o, X) if o.name.split('.')[0] not in ('hammer', 'machetes', 'gun', 'launcher')) if floor else 0; M = gunmoves.E(0, 0, yaw); s.M, s.at, s.up = M, V(*at), -z if floor and (z < 0 or floor == 2) else 0
        for (o, _, b), x in zip(s.o, X):
            y = (x + V(0, 0, s.up)) @ M.T * s.scale + s.at
            for g in s.gone: m = b == NAMES.index(g); y[m] = s.spot(p, s.gone[g] if isinstance(s.gone, dict) else g if g != 'jaw' else 'head')
            o.data.vertices.foreach_set('co', y.ravel()); o.data.update()
        s.p = p

    def spot(s, p, b, off=(0, 0, 0)): return s.M @ (p.place(b) + p.turn(b) @ V(*off) + V(0, 0, s.up)) * s.scale + s.at


def plain(back=(.02, .02, .025)):
    sc = bpy.context.scene; w = bpy.data.worlds.new('w'); w.use_nodes = True; w.node_tree.nodes['Background'].inputs[0].default_value = (*back, 1); sc.world = w; cam = bpy.data.objects.new('cam', bpy.data.cameras.new('cam')); bpy.context.collection.objects.link(cam); sc.camera = cam; o = mesh('floor', [V(-3000, -3000, -.2), V(3000, -3000, -.2), V(3000, 3000, -.2), V(-3000, 3000, -.2)], [(0, 1, 2, 3)]); m = bpy.data.materials.new('f'); m.use_nodes = True; N = m.node_tree.nodes; N.clear(); e = N.new('ShaderNodeEmission'); e.inputs[0].default_value = (.05, .05, .055, 1); u = N.new('ShaderNodeOutputMaterial'); m.node_tree.links.new(e.outputs[0], u.inputs[0]); o.data.materials.append(m)


if __name__ == '__main__':
    a = sys.argv[sys.argv.index('--') + 1:]
    if a[0] == 'sheet':
        bpy.ops.wm.read_factory_settings(use_empty=True); cycles(8); plain(); n = int(a[4]) if len(a) > 4 else 8; WHO = {'gun': 'butcher', 'hammer': 'crusher', 'blades': 'ripper'}
        for mv in a[3].split(','):
            m = gunmoves.M[mv]; who = os.environ.get('WHO', WHO[m['w']]); L = []
            for i in range(n):
                x = Mutant(a[1], who, 1.); x.show(m['f'](m['sec'] * i / (n if m['loop'] else n - 1)), (0, (n / 2 - .5 - i) * 82, 0), 28, 2 if 'die' in mv or 'roll' in mv else True, spin=0); L += [o for o, _, _ in x.o]
            shoot(f'{a[2]}_{mv}.png', (0, 0, 38), 0, 8, 900, 50 * 1000 / (82 * n + 30) * .78, (n * 230, 300))
            for o in L: bpy.data.objects.remove(o)

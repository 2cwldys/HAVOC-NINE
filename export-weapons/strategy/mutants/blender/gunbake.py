"""The game's version of a part of the minigun mutants: a low mesh and its picture, baked from the fine one (gunner.py), light and all.
blender --background --factory-startup --python gunbake.py -- <parts,...> <folder>     -> <folder>/<part>.json (points at rest, bones, triangles) and <part>.png"""
import json, os, sys; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from gunner import *
from gunrig import NAMES, PIV, HEAD
SKIN = {'head': 1500, 'arms': 760, 'trunk': 900, 'legs': 300}; SIZE = {'head': 512, 'arms': 512, 'trunk': 512, 'gun': 512, 'launcher': 512}

HARD = {'head': 1200, 'trunk': 1300, 'legs': 420, 'gun': 700, 'pads': 640, 'launcher': 1100, 'arms': 160, 'hammer': 620, 'machetes': 400}     # triangles of the hard pieces of one piece of it


def outside(o): bm = bmesh.new(); bm.from_mesh(o.data); bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:]); bm.to_mesh(o.data); bm.free()     # a plate made the other way round looks into itself


def low(c, tris, hard=1000):
    L, G = [], {}
    if c.v:
        P, F = c.skin(.3); o = mesh('low', P, F); only(o); bm = bmesh.new(); bm.from_mesh(o.data); bmesh.ops.triangulate(bm, faces=bm.faces[:]); bm.to_mesh(o.data); bm.free(); m = o.modifiers.new('d', 'DECIMATE'); m.ratio = tris / len(o.data.polygons); bpy.ops.object.modifier_apply(modifier='d')
        Q = np.empty(len(o.data.vertices) * 3); o.data.vertices.foreach_get('co', Q); weights(c, Q.reshape(-1, 3)); owner(o, c.who); L.append(o)
    for make, bone, mat, kind in c.hard:
        if kind == 'fine': continue
        G.setdefault(bone, []).append(make(0))
    n = sum(max(1, len(f) - 2) for x in G.values() for _, F in x for f in F)
    for bone, x in G.items():
        vs, fs = [], []
        for v, f in x: fs += [tuple(i + len(vs) for i in q) for q in f]; vs += list(v)
        o = mesh('low', vs, fs); outside(o)
        if n > hard: only(o); m = o.modifiers.new('d', 'DECIMATE'); m.ratio = hard / n; bpy.ops.object.modifier_apply(modifier='d')
        owner(o, [bone] * len(o.data.vertices)); L.append(o)
    only(L[0]); [o.select_set(True) for o in L]; bpy.ops.object.join(); o = L[0]; bm = bmesh.new(); bm.from_mesh(o.data); bmesh.ops.triangulate(bm, faces=bm.faces[:]); bm.to_mesh(o.data); bm.free(); return o


def bake(n, folder):
    bpy.ops.wm.read_factory_settings(use_empty=True); sc = cycles(24); fn, vox = PARTS[n]; C = fn(); C = C if isinstance(C, list) else [C]; kind = n.rstrip('0123456789'); size = SIZE.get(kind, 256); hi, lo = [], []
    for i, c in enumerate(C):
        off = Vector((0, 60. * i, 0)); H = fine(c, vox); o = low(c, SKIN.get(kind, 300), HARD.get(kind, 1000)); a = o.data.attributes.new('part', 'INT', 'POINT'); a.data.foreach_set('value', [i] * len(o.data.vertices))
        only(H[0]); [x.select_set(True) for x in H]; bpy.ops.object.join(); H = H[:1]   # one piece: a bake over hundreds of stitches takes minutes
        for x in H + [o]: x.data.transform(__import__('mathutils').Matrix.Translation(off))
        hi += H; lo.append(o)
    only(lo[0]); [o.select_set(True) for o in lo]; bpy.ops.object.join(); o = lo[0]; d = o.data; d.polygons.foreach_set('use_smooth', [True] * len(d.polygons)); only(o); bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT'); bpy.ops.uv.smart_project(angle_limit=math.radians(66), island_margin=.003, area_weight=.3); bpy.ops.uv.average_islands_scale()
    bpy.ops.object.mode_set(mode='OBJECT')
    bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.uv.pack_islands(margin=.003, rotate=True, scale=True, shape_method='CONCAVE'); bpy.ops.object.mode_set(mode='OBJECT')
    img = bpy.data.images.new('tex', size * 2, size * 2); m = bpy.data.materials.new('low'); m.use_nodes = True; t = m.node_tree.nodes.new('ShaderNodeTexImage'); t.image = img; m.node_tree.nodes.active = t; d.materials.clear(); d.materials.append(m)
    only(o); [x.select_set(True) for x in hi]; bpy.context.view_layer.objects.active = o; o.visible_shadow = False; o.visible_diffuse = False; sc.render.bake.margin = 6; sc.render.bake.use_clear = True; bpy.ops.object.bake(type='EMIT', use_selected_to_active=True, cage_extrusion=1.2, max_ray_distance=2.6)
    img.scale(size, size); img.filepath_raw = f'{folder}/{n}.png'; img.file_format = 'PNG'; img.save()
    if kind in ('head', 'arms', 'trunk'):
        two = bpy.data.images.new('marks', size, size); two.colorspace_settings.name = 'Non-Color'; t.image = two; mm = marks(); sc.cycles.samples = 8
        for x in hi: x.data.materials.clear(); x.data.materials.append(mm)
        bpy.ops.object.bake(type='EMIT', use_selected_to_active=True, cage_extrusion=1.2, max_ray_distance=2.6); two.filepath_raw = f'{folder}/{n}_m.png'; two.file_format = 'PNG'; two.save()
    N = len(d.vertices); P = np.empty(N * 3); d.vertices.foreach_get('co', P); P = P.reshape(-1, 3); part, b = np.empty(N, int), np.empty(N, int); d.attributes['part'].data.foreach_get('value', part); d.attributes['bone'].data.foreach_get('value', b); P[:, 1] -= 60. * part; assert b.min() >= 0
    if kind == 'head': P = P * HEAD + PIV['head']
    if kind == 'arms': P = P + np.where(part[:, None] == 0, PIV['uarmL'], PIV['uarmR'])
    uv = d.uv_layers.active.data; T = [[[d.loops[l].vertex_index, round(uv[l].uv.x, 5), round(uv[l].uv.y, 5)] for l in p.loop_indices] for p in d.polygons]
    json.dump(dict(name=n, size=size, v=P.round(3).tolist(), b=[NAMES[i] for i in b], t=T), open(f'{folder}/{n}.json', 'w')); print('baked', n, len(T), 'triangles', N, 'points', flush=True)


a = sys.argv[sys.argv.index('--') + 1:]
for n in a[0].split(','): bake(n, a[1])

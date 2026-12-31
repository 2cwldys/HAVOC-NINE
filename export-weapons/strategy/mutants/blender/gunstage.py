"""The stage of the minigun mutants' films: a piece of a real map with its own light (tools' hive.npz), figures cut out of the game's models, rounds, blood."""
import os, sys; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from gunfilm import *


def world(npz, bright=2.2):
    """the map's faces, each with its picture times its light"""
    z = np.load(npz, allow_pickle=True); F = z['faces']; li = z['light']; H = li.shape[0]; I = bpy.data.images.new('light', H, H); a = np.ones((H, H, 4), np.float32); a[..., :3] = .05 + (li / 255.) ** .75; I.colorspace_settings.name = 'Non-Color'; I.pixels.foreach_set(a.ravel()); I.update(); by = {}
    for p, m, s, l in F: by.setdefault(int(m), []).append((p, s, l))
    names = list(z['names']); out = []
    for m, L in by.items():
        nm, px, on = z['tex'][names.index(m)]; h, w = px.shape[:2]; img = bpy.data.images.new(str(nm), w, h); q = np.ones((h, w, 4), np.float32); q[..., :3] = px[..., :3] / 255.; q[..., 3] = on; img.pixels.foreach_set(q.ravel())
        vs, fs, uv, lv = [], [], [], []
        for p, s, l in L: fs.append(tuple(range(len(vs), len(vs) + len(p)))); vs += list(p); uv += list(s); lv += list(l if l is not None else np.full((len(p), 2), -1.))
        o = mesh(str(nm), vs, fs)
        for n, v in (('uv', uv), ('light', lv)): u = o.data.uv_layers.new(name=n); u.data.foreach_set('uv', np.array(v, np.float32).ravel())
        t = bpy.data.materials.new(str(nm)); t.use_nodes = True; N, K = t.node_tree.nodes, t.node_tree.links; N.clear(); nd = lambda x: N.new('ShaderNode' + x)
        a, b, ua, ub, e, x, o2 = nd('TexImage'), nd('TexImage'), nd('UVMap'), nd('UVMap'), nd('Emission'), nd('Mix'), nd('OutputMaterial'); a.image, b.image = img, I; ua.uv_map, ub.uv_map = 'uv', 'light'; b.extension = 'EXTEND'; K.new(ua.outputs[0], a.inputs[0]); K.new(ub.outputs[0], b.inputs[0])
        x.data_type = 'RGBA'; x.blend_type = 'MULTIPLY'; x.inputs[0].default_value = 1; K.new(a.outputs[0], x.inputs[6]); K.new(b.outputs[0], x.inputs[7]); K.new(x.outputs[2], e.inputs[0]); e.inputs[1].default_value = bright
        d, g = nd('BsdfDiffuse'), nd('AddShader'); K.new(a.outputs[0], d.inputs[0]); K.new(e.outputs[0], g.inputs[0]); K.new(d.outputs[0], g.inputs[1]); end = g.outputs[0]
        if str(nm).startswith('{'): tr, mi = nd('BsdfTransparent'), nd('MixShader'); K.new(a.outputs[1], mi.inputs[0]); K.new(tr.outputs[0], mi.inputs[1]); K.new(end, mi.inputs[2]); end = mi.outputs[0]
        K.new(end, o2.inputs[0]); o.data.materials.append(t); out.append(o)
    return out


def ground(npz, x, y, top=60.):
    """how high the floor is there"""
    best = None
    for p, m, s, l in GROUND.setdefault(npz, [f for f in np.load(npz, allow_pickle=True)['faces'] if np.ptp(f[0][:, 2]) < 40]):
        n = np.cross(p, np.roll(p, -1, 0)).sum(0); n = n / (np.linalg.norm(n) + 1e-9)
        if abs(n[2]) < .7: continue
        q = p[:, :2] - [x, y]; r = np.roll(q, -1, 0); c = q[:, 0] * r[:, 1] - q[:, 1] * r[:, 0]
        if (c >= -1e-3).all() or (c <= 1e-3).all(): z = p[0, 2] - (n[0] * (x - p[0, 0]) + n[1] * (y - p[0, 1])) / n[2]; best = z if z < top and (best is None or z > best) else best
    return best
GROUND = {}


def stage(w=1280, h=720, fov=78):
    bpy.ops.wm.read_factory_settings(use_empty=True); sc = bpy.context.scene; E_ = [i.identifier for i in bpy.types.RenderSettings.bl_rna.properties['engine'].enum_items]; sc.render.engine = 'BLENDER_EEVEE' if 'BLENDER_EEVEE' in E_ or True else E_[0]
    try: sc.eevee.taa_render_samples = 8
    except AttributeError: pass
    sc.render.resolution_x, sc.render.resolution_y = w, h; sc.view_settings.view_transform = 'Standard'; sc.render.threads_mode = 'FIXED'; sc.render.threads = 4; W_ = bpy.data.worlds.new('w'); W_.use_nodes = True; W_.node_tree.nodes['Background'].inputs[0].default_value = (.012, .010, .010, 1); sc.world = W_
    c = bpy.data.objects.new('cam', bpy.data.cameras.new('cam')); bpy.context.collection.objects.link(c); sc.camera = c; c.data.angle = math.radians(fov); c.data.clip_start, c.data.clip_end = .5, 6000; return sc, c


def aim(cam, eye, yaw, pitch=0., roll=0.):
    """yaw and pitch as the game counts them, pitch up"""
    from mathutils import Matrix
    y, p, r = map(math.radians, (yaw, pitch, roll)); f = V(math.cos(y) * math.cos(p), math.sin(y) * math.cos(p), math.sin(p)); s = V(math.sin(y), -math.cos(y), 0); u = np.cross(s, f); s, u = s * math.cos(r) + u * math.sin(r), u * math.cos(r) - s * math.sin(r); M = Matrix.Identity(4)
    for i in range(3): M[i][0], M[i][1], M[i][2], M[i][3] = s[i], u[i], -f[i], eye[i]
    cam.matrix_world = M; return f, s, u


if __name__ == '__main__':
    a = sys.argv[sys.argv.index('--') + 1:]; sc, cam = stage(960, 540); world(a[0]); z = ground(a[0], 0, 0); print('floor', z)
    print('grid', [[None if (g := ground(a[0], x, y)) is None else int(g) for x in range(-700, 701, 200)] for y in range(-700, 701, 200)], flush=True); import time
    for i, (x, y, w) in enumerate(((0, 60, 90), (20, 40, 62), (440, 60, 110), (0, 800, -80), (220, 470, 200), (60, 400, 45))): t = time.time(); aim(cam, V(x, y, 64), w); sc.render.filepath = f'{a[1]}{i}.png'; bpy.ops.render.render(write_still=True); print('picture', round(time.time() - t, 2), flush=True)

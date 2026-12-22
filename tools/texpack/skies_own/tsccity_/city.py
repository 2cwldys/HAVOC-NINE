# The HD sky of ts_lobby (materials/gfx/env/tsccity_*.tga), made because the upscaled 256 px original looked wrong: a real city round the
# camera, drawn with six 90 degree cameras, so the faces meet. skies.py takes the six pictures beside this file.
#   blender --background --factory-startup --threads 4 --python city.py -- <out folder> 1024 64
# Faces as the engine lays them: rt +X, bk +Y, lf -X, ft -Y; up: the picture's top is -X; dn: its top is +X.
import bpy, math, random, sys, os
import numpy as np
from mathutils import Vector, Matrix
a = sys.argv[sys.argv.index("--")+1:]
OUT = a[0]; SIZE = int(a[1]) if len(a) > 1 else 1024; SAMPLES = int(a[2]) if len(a) > 2 else 48
FACES = a[3].split(",") if len(a) > 3 else ["rt","bk","lf","ft","up","dn"]
rnd = random.Random(9); npr = np.random.default_rng(9)
bpy.ops.wm.read_factory_settings(use_empty=True)
sc = bpy.context.scene

def facade(name, wall, glass, bay, floor, style):
    """8 x 8 windows on one picture; bay and floor in metres."""
    N = 1024; c = N // 8
    im = np.ones((N, N, 3), np.float32) * np.array(wall, np.float32)
    noise = npr.normal(0, 1, (N // 8, N // 8)); noise = np.kron(noise, np.ones((8, 8)))
    im *= (1 + 0.025 * noise)[..., None]
    for r in range(8):
        for k in range(8):
            y0, x0 = r * c, k * c
            if style == "band": l, rr, b, t = 2, c - 2, int(c * .34), int(c * .86)
            elif style == "slim": l, rr, b, t = int(c * .30), int(c * .70), int(c * .16), int(c * .86)
            else: l, rr, b, t = int(c * .20), int(c * .80), int(c * .28), int(c * .82)
            im[y0 + b - 5:y0 + b, x0 + l - 3:x0 + rr + 3] = np.array(wall) * 1.22          # sill
            im[y0 + t:y0 + t + 5, x0 + l:x0 + rr] = np.array(wall) * .55                    # shadow over the window
            g = np.array(glass) * (0.55 + 0.75 * npr.random())
            grad = np.linspace(.75, 1.25, t - b)[:, None, None]
            im[y0 + b:y0 + t, x0 + l:x0 + rr] = g * grad
            u = npr.random()
            if u < .30:                                                                      # blinds, part of the way down
                h = int((t - b) * (.25 + .6 * npr.random())); im[y0 + t - h:y0 + t, x0 + l:x0 + rr] = np.array((.40, .40, .38)) * (.7 + .4 * npr.random())
            elif u < .325: im[y0 + b:y0 + t, x0 + l:x0 + rr] = np.array((.78, .62, .38)) * (.6 + .5 * npr.random())   # a lamp on
            m = (l + rr) // 2
            for x in ([m] if style != "band" else range(l, rr, c // 3)): im[y0 + b:y0 + t, x0 + x - 2:x0 + x + 2] = np.array(wall) * .6
        im[r * c:r * c + 4] = np.array(wall) * .8                                            # the floor's line
    img = bpy.data.images.new(name, N, N); px = np.ones((N, N, 4), np.float32); px[..., :3] = np.clip(im, 0, 1); img.pixels.foreach_set(px.ravel()); img.pack()
    m = bpy.data.materials.new(name); m.use_nodes = True; nt = m.node_tree; bs = nt.nodes["Principled BSDF"]; tx = nt.nodes.new("ShaderNodeTexImage"); tx.image = img
    bs.inputs["Roughness"].default_value = .8
    var = nt.nodes.new("ShaderNodeObjectInfo"); mul = nt.nodes.new("ShaderNodeMixRGB"); mul.blend_type = "MULTIPLY"; mul.inputs[0].default_value = 1
    nt.links.new(tx.outputs[0], mul.inputs[1]); nt.links.new(var.outputs["Color"], mul.inputs[2]); haze(nt, bs, mul.outputs[0]); m["bay"], m["floor"] = bay, floor
    return m
HAZE = (.335, .375, .43)
def haze(nt, bs, col):
    """Distance haze toward the horizon's colour (no volume: quick and without grain)."""
    nt.links.new(col, bs.inputs["Base Color"])
    cam = nt.nodes.new("ShaderNodeCameraData"); f = nt.nodes.new("ShaderNodeMapRange"); f.inputs[1].default_value = 60; f.inputs[2].default_value = 2300; f.inputs[3].default_value = .03; f.inputs[4].default_value = .93
    pw = nt.nodes.new("ShaderNodeMath"); pw.operation = "POWER"; pw.inputs[1].default_value = .74
    em = nt.nodes.new("ShaderNodeEmission"); em.inputs[0].default_value = (*HAZE, 1); mx = nt.nodes.new("ShaderNodeMixShader")
    nt.links.new(cam.outputs["View Distance"], f.inputs[0]); nt.links.new(f.outputs[0], pw.inputs[0]); nt.links.new(pw.outputs[0], mx.inputs[0])
    nt.links.new(bs.outputs[0], mx.inputs[1]); nt.links.new(em.outputs[0], mx.inputs[2]); nt.links.new(mx.outputs[0], nt.nodes["Material Output"].inputs[0])
def plain(name, col):
    m = bpy.data.materials.new(name); m.use_nodes = True; nt = m.node_tree; rgb = nt.nodes.new("ShaderNodeRGB"); rgb.outputs[0].default_value = (*col, 1); haze(nt, nt.nodes["Principled BSDF"], rgb.outputs[0]); nt.nodes["Principled BSDF"].inputs["Roughness"].default_value = .95; return m
WALLS = [facade("conc", (.46,.47,.49), (.10,.14,.19), 3.4, 3.3, "std"), facade("dark", (.30,.32,.355), (.13,.18,.24), 3.0, 3.4, "band"),
         facade("pale", (.58,.58,.565), (.09,.12,.16), 3.2, 3.2, "slim"), facade("brick", (.42,.345,.305), (.08,.11,.15), 3.6, 3.3, "std")]
ROOF, METAL, GROUND = plain("roof", (.20,.205,.21)), plain("metal", (.33,.34,.35)), plain("street", (.105,.108,.112))

def block(x, y, w, d, h, rot, mat, tint, z0=0):
    me = bpy.data.meshes.new("b"); X, Y = w / 2, d / 2
    v = [(-X,-Y,z0),(X,-Y,z0),(X,Y,z0),(-X,Y,z0),(-X,-Y,h),(X,-Y,h),(X,Y,h),(-X,Y,h)]
    me.from_pydata(v, [], [(0,1,5,4),(1,2,6,5),(2,3,7,6),(3,0,4,7),(4,5,6,7)]); uv = me.uv_layers.new()
    bay, fl = mat.get("bay", 3) * 8, mat.get("floor", 3) * 8; ou = rnd.randrange(8) / 8
    for f, L in enumerate((w, d, w, d)):
        n = max(1, round(L / (bay / 8))) / 8; t = max(1, round((h - z0) / (fl / 8))) / 8
        for i, q in zip(me.polygons[f].loop_indices, ((0,0),(n,0),(n,t),(0,t))): uv.data[i].uv = (q[0] + ou + f * .375, q[1])
    me.materials.append(mat); me.materials.append(ROOF); me.polygons[4].material_index = 1 if 'bay' in mat else 0
    o = bpy.data.objects.new("b", me); o.location = (x, y, 0); o.rotation_euler = (0, 0, rot); o.color = (*tint, 1); sc.collection.objects.link(o); return o
def tower(x, y, w, d, h, rot, mat):
    g = rnd.uniform(.82, 1.12); tint = (g * rnd.uniform(.97,1.03), g, g * rnd.uniform(.97,1.05)); c, s = math.cos(rot), math.sin(rot)
    at = lambda px, py: (x + px * c - py * s, y + px * s + py * c)
    block(x, y, w, d, h, rot, mat, tint)
    if h > 60 and rnd.random() < .55:                                            # set back at the top
        k = rnd.uniform(.55, .8); h2 = h + rnd.uniform(8, 26); block(x, y, w * k, d * k, h2, rot, mat, tint, h); w, d, h = w * k, d * k, h2
    for px, py, ww, dd in ((0, d/2, w+.6, .6), (0, -d/2, w+.6, .6), (w/2, 0, .6, d+.6), (-w/2, 0, .6, d+.6)): block(*at(px, py), ww, dd, h + 1.3, rot, METAL, tint, h - .8)   # parapet
    for _ in range(rnd.randint(2, 5)):
        q = at(rnd.uniform(-.34, .34) * w, rnd.uniform(-.34, .34) * d); block(*q, rnd.uniform(2, 6), rnd.uniform(2, 6), h + rnd.uniform(1.8, 5), rot, METAL, tint, h)
    if rnd.random() < .4: block(*at(0, 0), .35, .35, h + rnd.uniform(9, 24), rot, METAL, tint, h)
EYE = 46.0
# the streets: a grid; the square round the camera is free. Heights: low near, towers here and there, taller to the middle distance
PAVE = plain("pave", (.26, .26, .255)); LINE = plain("line", (.5, .5, .48))
CARS = [plain(f"car{k}", c) for k, c in enumerate(((.5,.5,.5), (.06,.06,.07), (.32,.05,.04), (.07,.12,.26), (.6,.58,.52)))]
P = 61.0                                                                 # the camera stands over a crossing; the four blocks at it are low
for i in range(-23, 23):
    for j in range(-23, 23):
        x, y = (i + .5) * P, (j + .5) * P; r = math.hypot(x, y)
        if r > 1420: continue
        if r < 330: block(x, y, 51, 51, .25, 0, PAVE, (1, 1, 1))
        x += rnd.uniform(-1.5, 1.5); y += rnd.uniform(-1.5, 1.5)
        w, d = rnd.uniform(37, 45), rnd.uniform(37, 45)
        h = rnd.uniform(15, 25) if r < 60 else rnd.uniform(30, 47) if r < 200 else rnd.uniform(28, 60)
        if rnd.random() < (0 if r < 60 else .12 if r < 330 else .17): h = rnd.uniform(72, 128); w *= .70; d *= .70
        tower(x, y, w, d, h, 0 if r < 200 else rnd.choice((0, 0, 0, .04, -.05)), rnd.choice(WALLS))
        if r < 60:                                                       # near roofs: more on them
            for _ in range(14): block(x + rnd.uniform(-.4, .4) * w, y + rnd.uniform(-.4, .4) * d, rnd.uniform(1, 4.5), rnd.uniform(1, 4.5), h + rnd.uniform(.5, 2.6), 0, rnd.choice((METAL, METAL, PAVE)), (1, 1, 1), h)
for k in range(-5, 6):                                                   # lanes and cars on the near streets
    for t in range(-300, 300, 9):
        if abs((t / P) - round(t / P)) * P < 6: continue
        for along in (0, 1):
            at = (t, k * P) if along else (k * P, t); size = (3, .22) if along else (.22, 3)
            block(*at, *size, .06, 0, LINE, (1, 1, 1))
            if rnd.random() < .42:
                o = rnd.choice((-2.6, 2.6)); q = (t, k * P + o) if along else (k * P + o, t); z = (4.4, 1.8) if along else (1.8, 4.4); m = rnd.choice(CARS)
                block(*q, *z, .95, 0, m, (1, 1, 1), .3); block(*q, z[0] * (.5 if along else .86), z[1] * (.86 if along else .5), 1.5, 0, CARS[1], (1, 1, 1), .95)
bpy.ops.mesh.primitive_plane_add(size=30000); bpy.context.object.data.materials.append(GROUND)

# the sky: the original's blue-grey day, thin clouds, a pale horizon
w = bpy.data.worlds.new("w"); sc.world = w; w.use_nodes = True; nt = w.node_tree; bg = nt.nodes["Background"]; N = nt.nodes.new; L = nt.links.new
tc = N("ShaderNodeTexCoord"); sp = N("ShaderNodeSeparateXYZ"); L(tc.outputs["Generated"], sp.inputs[0])
cr = N("ShaderNodeValToRGB"); L(sp.outputs[2], cr.inputs[0]); e = cr.color_ramp.elements
e[0].position, e[0].color = 0.0, (*HAZE, 1); e[1].position, e[1].color = 1.0, (.115, .175, .315, 1)
for p, col in ((.07, (.31,.36,.425)), (.22, (.215,.28,.39)), (.5, (.15,.215,.35))): q = e.new(p); q.color = (*col, 1)
mx = N("ShaderNodeMath"); mx.operation = "MAXIMUM"; mx.inputs[1].default_value = .06; L(sp.outputs[2], mx.inputs[0])       # flat cloud layer: xy / z
cb = N("ShaderNodeCombineXYZ")
for k in (0, 1): dv = N("ShaderNodeMath"); dv.operation = "DIVIDE"; L(sp.outputs[k], dv.inputs[0]); L(mx.outputs[0], dv.inputs[1]); L(dv.outputs[0], cb.inputs[k])
mp = N("ShaderNodeMapping"); mp.inputs["Scale"].default_value = (.55, 1.0, 1); mp.inputs["Rotation"].default_value = (0, 0, .5); L(cb.outputs[0], mp.inputs[0])
ns = N("ShaderNodeTexNoise"); ns.inputs["Scale"].default_value = 1.15; ns.inputs["Detail"].default_value = 9; ns.inputs["Roughness"].default_value = .58; ns.inputs["Distortion"].default_value = .35; L(mp.outputs[0], ns.inputs["Vector"])
cl = N("ShaderNodeMapRange"); cl.inputs[1].default_value = .50; cl.inputs[2].default_value = .78; cl.interpolation_type = "SMOOTHSTEP"; L(ns.outputs[0], cl.inputs[0])
fd = N("ShaderNodeMapRange"); fd.inputs[1].default_value = .03; fd.inputs[2].default_value = .28; fd.inputs[4].default_value = .62; L(sp.outputs[2], fd.inputs[0])
ml = N("ShaderNodeMath"); ml.operation = "MULTIPLY"; L(cl.outputs[0], ml.inputs[0]); L(fd.outputs[0], ml.inputs[1])
mc = N("ShaderNodeMixRGB"); mc.inputs[2].default_value = (.50, .545, .61, 1); L(ml.outputs[0], mc.inputs[0]); L(cr.outputs[0], mc.inputs[1]); L(mc.outputs[0], bg.inputs[0]); bg.inputs[1].default_value = 1.0
bpy.ops.object.light_add(type="SUN", rotation=(math.radians(52), 0, math.radians(40))); s = bpy.context.object.data; s.energy = 1.7; s.angle = math.radians(12); s.color = (1, .96, .9)

sc.render.engine = "CYCLES"; sc.cycles.samples = SAMPLES; sc.cycles.use_denoising = False; sc.cycles.max_bounces = 3; sc.cycles.sample_clamp_indirect = 2
try:
    pr = bpy.context.preferences.addons["cycles"].preferences
    for t in ("OPTIX", "CUDA"):
        try: pr.compute_device_type = t; pr.get_devices(); break
        except TypeError: pass
    for d in pr.devices: d.use = d.type != "CPU"
    sc.cycles.device = "GPU"
except Exception as ex: print("no gpu", ex)
sc.view_settings.view_transform = "Standard"; sc.render.resolution_x = sc.render.resolution_y = SIZE; sc.render.image_settings.file_format = "PNG"
cd = bpy.data.cameras.new("c"); cd.sensor_width = 36; cd.lens = 18; cd.clip_end = 40000; cam = bpy.data.objects.new("c", cd); sc.collection.objects.link(cam); sc.camera = cam
for f in FACES:
    look, up = {"rt": ((1,0,0),(0,0,1)), "bk": ((0,1,0),(0,0,1)), "lf": ((-1,0,0),(0,0,1)), "ft": ((0,-1,0),(0,0,1)), "up": ((0,0,1),(-1,0,0)), "dn": ((0,0,-1),(1,0,0))}[f]
    look, up = Vector(look), Vector(up); right = look.cross(up)
    cam.matrix_world = Matrix.Translation((0, 0, EYE)) @ Matrix((right, up, -look)).transposed().to_4x4()
    sc.render.filepath = os.path.join(OUT, f"{f}.png"); bpy.ops.render.render(write_still=True)

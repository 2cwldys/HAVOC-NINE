# the fine shapes (never in the game: what the textures are baked from) and their materials, as in the concept pictures: lofted tubes, plates
# cut from the same surfaces, rounded boxes, closed hands
import bpy, math, os, numpy as np
from mathutils import Vector as V, Matrix, noise
GLOW = .09
HERE = os.path.dirname(os.path.abspath(__file__))
def obj(name, verts, faces, mat, smooth=True):
    me = bpy.data.meshes.new(name); me.from_pydata([tuple(v) for v in verts], [], faces); me.validate(); me.update()
    o = bpy.data.objects.new(name, me); bpy.context.scene.collection.objects.link(o)
    if mat: me.materials.append(mat)
    if smooth: me.polygons.foreach_set("use_smooth", [True] * len(me.polygons))
    return o
def mod(o, kind, **k):
    m = o.modifiers.new(kind.lower(), kind)
    for a, b in k.items(): setattr(m, a, b)
    return m
def cr(p, t):
    """Catmull-Rom through a list of arrays, t in 0..1"""
    n = len(p) - 1; s = min(max(t, 0), 1) * n; i = min(int(s), n - 1); f = s - i
    a, b, c, d = p[max(i - 1, 0)], p[i], p[i + 1], p[min(i + 2, n)]
    return 0.5 * (2 * b + (c - a) * f + (2 * a - 5 * b + 4 * c - d) * f * f + (3 * b - a - 3 * c + d) * f ** 3)
class Tube:
    """rings: (centre, side radius, front radius, back radius, squareness). angle 0 = front, 90 = the figure's left (+x)"""
    def __init__(s, rings, front=(0, -1, 0), level=False):
        s.c = [np.array(r[0], float) for r in rings]; s.r = [np.array([r[1], r[2], r[3] if len(r) > 3 else r[2], r[4] if len(r) > 4 else 2.0], float) for r in rings]
        s.front = V(front); s.level = level; s.up = s.c[-1][2] > s.c[0][2]   # one answer for the whole tube, or it would twist where its slope turns
    def frame(s, t):
        e = 0.01; d = V(cr(s.c, min(t + e, 1)) - cr(s.c, max(t - e, 0))).normalized()
        if s.level: d = V((0, 0, 1 if s.up else -1))
        f = (s.front - d * s.front.dot(d)).normalized(); side = d.cross(f) if s.up else f.cross(d)
        return V(cr(s.c, t)), f, side
    def at(s, t, a, off=0.0):
        c, f, l = s.frame(t); rs, rf, rb, ex = cr(s.r, t); a = math.radians(a); ca, sa = math.cos(a), math.sin(a)
        g = lambda q: math.copysign(abs(q) ** (2 / ex), q)
        return c + f * (g(ca) * ((rf if ca > 0 else rb) + off)) + l * (g(sa) * (rs + off))
    def tz(s, z):
        return min((abs(cr(s.c, k / 200)[2] - z), k / 200) for k in range(201))[1]
def loft(name, tube, mat, nt=24, na=32, caps=True, sub=1, wob=0, ws=0.35, seed=0, folds=0, fs=1.2):
    vs = []
    for i in range(nt + 1):
        for k in range(na):
            p = tube.at(i / nt, 360 * k / na); o = 0
            if wob: o += wob * noise.noise(V((p.x * ws + seed, p.y * ws, p.z * ws * 1.7)))
            if folds: o += folds * (abs(noise.noise(V((p.x * .16 + seed, p.y * .16, p.z * fs + 2 * noise.noise(p * .2))))) - .25)
            vs.append(tube.at(i / nt, 360 * k / na, o) if o else p)
    fs_ = [(i * na + k, i * na + (k + 1) % na, (i + 1) * na + (k + 1) % na, (i + 1) * na + k) for i in range(nt) for k in range(na)]
    if caps: fs_ += [tuple(range(na))[::-1], tuple(range(nt * na, nt * na + na))]
    o = obj(name, vs, fs_, mat); fixn(o)
    if sub: mod(o, "SUBSURF", levels=sub, render_levels=sub)
    return o
def fixn(o):
    import bmesh
    b = bmesh.new(); b.from_mesh(o.data); bmesh.ops.recalc_face_normals(b, faces=b.faces)
    if b.calc_volume(signed=True) < 0: bmesh.ops.reverse_faces(b, faces=b.faces)   # a face seen from its back is baked black
    b.to_mesh(o.data); b.free()
def plate(name, tube, t, a, mat, off=0.25, th=0.45, cut=(0, 0, 0, 0), cl=0.22, nt=14, na=18, bev=0.13, bulge=0.0, wob=0, ridge=0, seed=0):
    """a piece of the tube's surface lifted off it: t0..t1 along, a0..a1 round; cut = how far the corners are taken off (start-lo, start-hi, end-lo, end-hi), cl = over what length"""
    vs = []
    for i in range(nt + 1):
        v = i / nt; lo = max(cut[0] * max(0, 1 - v / cl), cut[2] * max(0, 1 - (1 - v) / cl)); hi = max(cut[1] * max(0, 1 - v / cl), cut[3] * max(0, 1 - (1 - v) / cl))
        for k in range(na + 1):
            u = lo + (1 - hi - lo) * k / na; T = t[0] + (t[1] - t[0]) * v; A = a[0] + (a[1] - a[0]) * u
            o = off + bulge * math.sin(math.pi * u) * math.sin(math.pi * min(max(v, 0.02), .98)) + ridge * max(0, 1 - abs(u - .5) / .16)
            if wob: p = tube.at(T, A); o += wob * noise.noise(p * 0.45 + V((seed, 0, 0)))
            vs.append(tube.at(T, A, o))
    w = na + 1; o = obj(name, vs, [(i * w + k, i * w + k + 1, (i + 1) * w + k + 1, (i + 1) * w + k) for i in range(nt) for k in range(na)], mat)
    p = o.data.polygons[len(o.data.polygons) // 2]; c = tube.frame((t[0] + t[1]) / 2)[0]
    if p.normal.dot(p.center - c) < 0: o.data.flip_normals()
    mod(o, "SOLIDIFY", thickness=th, offset=1); 
    if bev: mod(o, "BEVEL", width=bev, segments=3, limit_method="ANGLE", angle_limit=math.radians(50)); mod(o, "WEIGHTED_NORMAL", keep_sharp=False)
    return o
def box(name, c, size, mat, bev=0.15, rot=None, taper=None, seg=3):
    x, y, z = (q / 2 for q in size); vs = [V((i * x, j * y, k * z)) for i in (-1, 1) for j in (-1, 1) for k in (-1, 1)]
    if taper: vs = [V((v.x * (taper[0] if v.z > 0 else 1), v.y * (taper[1] if v.z > 0 else 1), v.z)) for v in vs]
    M = Matrix.Translation(V(c)) @ (rot.to_4x4() if rot else Matrix.Identity(4))
    o = obj(name, [M @ v for v in vs], [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)], mat); fixn(o)
    if bev: mod(o, "BEVEL", width=min(bev, min(size) * .45), segments=seg); mod(o, "WEIGHTED_NORMAL")
    return o
def cyl(name, a, b, r, mat, r2=None, n=24, bev=0.06):
    a, b = V(a), V(b); d = (b - a).normalized(); s = d.orthogonal().normalized(); u = d.cross(s); r2 = r if r2 is None else r2; vs = []
    for p, q in ((a, r), (b, r2)): vs += [p + (s * math.cos(2 * math.pi * k / n) + u * math.sin(2 * math.pi * k / n)) * q for k in range(n)]
    o = obj(name, vs, [(k, (k + 1) % n, n + (k + 1) % n, n + k) for k in range(n)] + [tuple(range(n))[::-1], tuple(range(n, 2 * n))], mat); fixn(o)
    if bev: mod(o, "BEVEL", width=bev, segments=2, limit_method="ANGLE", angle_limit=.7); mod(o, "WEIGHTED_NORMAL")
    return o
def pipe(name, pts, r, mat, n=10, res=8, wob=0):
    P = [np.array(p, float) for p in pts]; m = (len(P) - 1) * res
    return loft(name, Tube([(cr(P, i / m), r * (1 + wob * noise.noise(V((i * .7, r, 0)))), r) for i in range(m + 1)], front=(0.13, -.9, .31)), mat, nt=m, na=n, sub=0)
def ball(name, c, r, mat, scale=(1, 1, 1), rot=None):
    n, m = 24, 16; M = Matrix.Translation(V(c)) @ (rot.to_4x4() if rot else Matrix.Identity(4))
    vs = [M @ V((r * scale[0] * math.sin(math.pi * i / m) * math.cos(2 * math.pi * k / n), r * scale[1] * math.sin(math.pi * i / m) * math.sin(2 * math.pi * k / n), r * scale[2] * math.cos(math.pi * i / m))) for i in range(m + 1) for k in range(n)]
    o = obj(name, vs, [(i * n + k, i * n + (k + 1) % n, (i + 1) * n + (k + 1) % n, (i + 1) * n + k) for i in range(m) for k in range(n)], mat); fixn(o); return o
def hand(name, c, axis, palm, r, mat, wrist, through, back=None):
    """a closed hand: c on the held axis, palm = where the palm lies from it, r = radius of the held thing, wrist = where the arm ends, through = the way the fingers go round"""
    ax = V(axis).normalized(); p = (V(palm) - ax * V(palm).dot(ax)).normalized(); q = ax.cross(p); q = q if q.dot(V(through)) > 0 else -q; c = V(c); fr = 0.52
    for k in range(4):
        base = c + ax * (1.75 - k * 1.12); pts = []; R = r + fr
        for i, g in enumerate((-10, 35, 80, 125, 170, 205 - 8 * k)): 
            t = math.radians(g); rr = R + (0.25 if i in (1, 2) else 0); pts.append(base + p * math.cos(t) * rr + q * math.sin(t) * rr)
        pipe(f"{name}f{k}", pts, fr * (1 - .05 * abs(k - 1)), mat, res=4)
        if back: box(f"{name}n{k}", base + p * math.cos(.75) * (R + .7) + q * math.sin(.75) * (R + .7), (.85, .9, .5), back, .12, V((0, 0, 1)).rotation_difference(p * math.cos(.75) + q * math.sin(.75)).to_matrix())
    t0 = c + ax * 2.2 - q * .3 + p * (r + .4); pipe(name + "th", [c + ax * .6 - q * 1.1 + p * (r + .7), t0 - q * (r * .8 + .5) + ax * .3, t0 - q * (r + .55) - p * (r + .5) + ax * .7, t0 - q * (r * .55 + .2) - p * (2 * r + .75) + ax * .6], .56, mat, res=5)
    pc = c + p * (r + .75); w = V(wrist); d = (w - pc).normalized()
    loft(name + "p", Tube([(pc - d * 1.9, .7, 1.3), (pc - d * 1.5, 1.0, 1.95, 1.95, 2.6), (pc, 1.05, 2.15, 2.15, 2.8), (pc + d * 1.6, 1.05, 1.7), (pc + d * 3.0, 1.15, 1.35), (w, 1.35, 1.45)], front=tuple(ax)), mat, 14, 20)
    if back: box(name + "bk", pc + p * .95 + d * .1, (2.6, 2.9, .5), back, .2, V((0, 0, 1)).rotation_difference(p).to_matrix())
# ---- materials
class Mat:
    def __init__(s, name):
        s.m = bpy.data.materials.new(name); s.m.use_nodes = True; s.n = s.m.node_tree.nodes; s.l = s.m.node_tree.links; s.b = next(n for n in s.n if n.type == "BSDF_PRINCIPLED"); s.co = s.add("ShaderNodeTexCoord").outputs["Object"]
    def add(s, t, **k):
        n = s.n.new(t)
        for a, b in k.items():
            if a.startswith("i_"): n.inputs[a[2:].replace("_", " ")].default_value = b
            else: setattr(n, a, b)
        return n
    def link(s, a, b): s.l.new(a, b)
    def noise(s, scale, detail=4, rough=.55, vec=None, stretch=None):
        n = s.add("ShaderNodeTexNoise"); n.inputs["Scale"].default_value = scale; n.inputs["Detail"].default_value = detail; n.inputs["Roughness"].default_value = rough
        v = vec or s.co
        if stretch: mp = s.add("ShaderNodeMapping"); mp.inputs["Scale"].default_value = stretch; s.link(v, mp.inputs[0]); v = mp.outputs[0]
        s.link(v, n.inputs["Vector"]); return n.outputs[0]
    def ramp(s, x, a, b, lo=0.0, hi=1.0):
        n = s.add("ShaderNodeMapRange"); n.clamp = True; n.inputs[1].default_value = a; n.inputs[2].default_value = b; n.inputs[3].default_value = lo; n.inputs[4].default_value = hi; s.link(x, n.inputs[0]); return n.outputs[0]
    def mix(s, f, a, b):
        n = s.add("ShaderNodeMix", data_type="RGBA"); I = [i for i in n.inputs if i.enabled]
        for v, i in ((f, I[0]), (a, I[1]), (b, I[2])):
            if hasattr(v, "is_linked"): s.link(v, i)
            else: i.default_value = v if isinstance(v, (int, float)) else (*v, 1)
        return next(o for o in n.outputs if o.enabled)
    def math(s, op, a, b=0.0):
        n = s.add("ShaderNodeMath", operation=op)
        for v, i in ((a, n.inputs[0]), (b, n.inputs[1])):
            if hasattr(v, "is_linked"): s.link(v, i)
            else: i.default_value = v
        return n.outputs[0]
    def edge(s, r=.35):
        bv = s.add("ShaderNodeBevel", samples=6); bv.inputs[0].default_value = r; g = s.add("ShaderNodeNewGeometry"); d = s.add("ShaderNodeVectorMath", operation="DOT_PRODUCT"); s.link(bv.outputs[0], d.inputs[0]); s.link(g.outputs["Normal"], d.inputs[1]); return s.ramp(d.outputs["Value"], .97, .80)
    def bump(s, h, dist=.1, strength=1.0, prev=None):
        n = s.add("ShaderNodeBump"); n.inputs["Distance"].default_value = dist; n.inputs["Strength"].default_value = strength; s.link(h, n.inputs["Height"])
        if prev: s.link(prev, n.inputs["Normal"])
        return n.outputs[0]
    def used(s, col, soot=.55, dust=.55, blotch=.45):
        """what wear does to every stuff: soot where things meet, dark runs downward, uneven tone, dust from the ground up to the knees"""
        k = lambda f, q: s.math("SUBTRACT", 1.0, s.math("MULTIPLY", f, q)); g = s.add("ShaderNodeAmbientOcclusion", samples=5); g.inputs["Distance"].default_value = 4.5; z = s.add("ShaderNodeSeparateXYZ"); s.link(s.co, z.inputs[0]); z = z.outputs[2]
        f = s.math("MULTIPLY", k(s.ramp(g.outputs["AO"], .95, .35), soot), k(s.ramp(s.noise(.33, 5, .62), .42, .66), blotch)); f = s.math("MULTIPLY", f, k(s.ramp(s.noise(.75, 6, .7, stretch=(1.5, 1.5, .16)), .54, .72), blotch * .8))
        col = s.mix(f, (.004, .004, .004), col); d = s.math("MULTIPLY", s.math("MULTIPLY", s.ramp(z, 21, 1), s.ramp(s.noise(.6, 7, .72), .36, .66)), dust); return s.mix(d, col, (.070, .056, .038))
    def done(s, col, rough=.6, metal=0.0, nrm=None):
        for v, k in ((col, "Base Color"), (rough, "Roughness"), (metal, "Metallic")):
            if hasattr(v, "is_linked"): s.link(v, s.b.inputs[k])
            else: s.b.inputs[k].default_value = v if isinstance(v, (int, float)) else (*v, 1)
        if nrm: s.link(nrm, s.b.inputs["Normal"])
        if hasattr(col, "is_linked"): s.link(col, s.b.inputs["Emission Color"]); s.b.inputs["Emission Strength"].default_value = GLOW   # so that what lies in full shade keeps its colour when an arm or a plate moves away
        return s.m
    def decal(s, col, dec):
        """dec: list of (image path, colour, centre, normal, size, roll, wear)"""
        for path, c, at, nrm, size, roll, wear in dec:
            e = bpy.data.objects.new("dec", None); bpy.context.scene.collection.objects.link(e); z = V(nrm).normalized(); x = V((0, 0, 1)).cross(z).normalized(); y = z.cross(x); R = Matrix((x, y, z)).transposed() @ Matrix.Rotation(math.radians(roll), 3, "Z")
            e.matrix_world = Matrix.Translation(V(at)) @ R.to_4x4() @ Matrix.Scale(size, 4)
            tc = s.add("ShaderNodeTexCoord", object=e); mp = s.add("ShaderNodeMapping"); mp.inputs["Location"].default_value = (.5, .5, 0); mp.inputs["Scale"].default_value = (.5, .5, 1); s.link(tc.outputs["Object"], mp.inputs[0])
            im = s.add("ShaderNodeTexImage", extension="CLIP", interpolation="Cubic"); im.image = bpy.data.images.load(path, check_existing=True); s.link(mp.outputs[0], im.inputs[0])
            sep = s.add("ShaderNodeSeparateXYZ"); s.link(tc.outputs["Object"], sep.inputs[0]); f = s.math("MULTIPLY", im.outputs["Alpha"], s.ramp(s.math("ABSOLUTE", sep.outputs[2]), .72, .70))
            f = s.math("MULTIPLY", f, s.ramp(s.noise(1.6, 6, .7), .36 + wear * .16, .42 + wear * .16)); col = s.mix(f, col, c)
        return col
def armour(name, col, wear=.6, rough=.42, dirt=.5, dec=(), metal=(.33, .33, .34), rust=0.0):
    s = Mat(name); n = s.noise(.8, 6, .65); c = s.mix(s.ramp(s.noise(.22, 3), .35, .7), col, tuple(q * .86 for q in col)); c = s.decal(c, dec)
    if rust: c = s.mix(s.ramp(s.noise(.55, 8, .7), .56 - rust * .12, .60 - rust * .12), c, s.mix(s.noise(2.5, 5), (.045, .020, .011), (.15, .062, .026)))
    e = s.edge(); w = s.math("MULTIPLY", s.ramp(s.math("ADD", s.math("MULTIPLY", e, .55), s.math("MULTIPLY", n, .8)), .86 - wear * .28, .90 - wear * .28), 1.0); c = s.mix(w, c, metal); sc_ = s.math("MULTIPLY", s.ramp(s.noise(2.2, 3, .5, stretch=(1, 1, .10)), .69, .71), s.ramp(s.noise(.35, 3), .5, .6)); c = s.mix(s.math("MULTIPLY", sc_, wear * .8), c, metal)   # long thin scratches
    ao = s.add("ShaderNodeAmbientOcclusion", samples=6); ao.inputs["Distance"].default_value = 2.2; d = s.math("MULTIPLY", s.ramp(ao.outputs["AO"], .9, .35), dirt); d = s.math("ADD", d, s.math("MULTIPLY", s.ramp(s.noise(.5, 7, .7, stretch=(1.6, 1.6, .35)), .55, .8), dirt * .5)); c = s.used(s.mix(s.math("MINIMUM", d, .9), c, (.022, .019, .016)), .5, .6, .4)
    return s.done(c, s.ramp(s.noise(1.5, 4), .2, .8, rough - .08, rough + .2), s.math("MULTIPLY", w, .7), s.bump(n, .03, .5))
def cloth(name, cols, scale=.19, weave=9.0, rough=.92, wr=.22, dec=(), dirt=.45, patchy=.5, st=(1, 1, 1.2)):
    s = Mat(name); c = cols[0]; 
    for i, k in enumerate(cols[1:]): c = s.mix(s.ramp(s.noise(scale * (1 + .35 * i), 3, .6, stretch=(1, 1, 1.2 + .3 * i)), .52 + .03 * i, .545 + .03 * i), c, k)
    c = s.decal(c, dec); c = s.mix(s.math("MULTIPLY", s.ramp(s.noise(.4, 6, .7), .4, .75), patchy), c, tuple(q * .62 for q in cols[0]))
    ao = s.add("ShaderNodeAmbientOcclusion", samples=6); ao.inputs["Distance"].default_value = 1.8; c = s.mix(s.math("MULTIPLY", s.ramp(ao.outputs["AO"], .85, .3), dirt), c, (.014, .012, .009)); c = s.mix(s.math("MULTIPLY", s.math("MULTIPLY", s.edge(.3), s.ramp(s.noise(1.1, 5), .35, .6)), .55), c, tuple(min(1, q * 1.9 + .02) for q in cols[0])); c = s.used(c, .55, .6, .45)   # worn pale where it is bent
    w1 = s.add("ShaderNodeTexWave"); w1.inputs["Scale"].default_value = weave * .33; w1.bands_direction = "Z"; s.link(s.co, w1.inputs[0]); w2 = s.add("ShaderNodeTexWave"); w2.inputs["Scale"].default_value = weave * .33; w2.bands_direction = "X"; s.link(s.co, w2.inputs[0])
    b = s.bump(s.math("ADD", w1.outputs["Fac"], w2.outputs["Fac"]), .025, .5); b = s.bump(s.noise(.45, 5, .5, stretch=st), wr * 3.2, .6, b); s.b.inputs["Sheen Weight"].default_value = .15
    return s.done(c, rough, 0.0, b)
def ribbed(name, col, scale=1.1, rough=.6):
    s = Mat(name); w = s.add("ShaderNodeTexWave", bands_direction="Z", wave_profile="SIN"); w.inputs["Scale"].default_value = scale; w.inputs["Distortion"].default_value = .4; s.link(s.co, w.inputs[0]); c = s.mix(w.outputs["Fac"], tuple(q * .55 for q in col), col); return s.done(s.used(c), rough, 0.0, s.bump(w.outputs["Fac"], .16, .8))
def plain(name, col, rough=.6, metal=0.0, emit=0):
    s = Mat(name)
    if emit: s.b.inputs["Emission Color"].default_value = (*col, 1); s.b.inputs["Emission Strength"].default_value = emit
    return s.done(s.used(s.mix(s.ramp(s.noise(1.2, 6, .7), .3, .75), col, tuple(q * .6 for q in col))), rough, metal, s.bump(s.noise(5, 3), .02, .4)) if not emit else s.done(col, rough, metal)

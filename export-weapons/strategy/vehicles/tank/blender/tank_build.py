# HAVOC 9 Strategy mode: the main battle tank (st_tank), modelled and painted by script in Blender.
#
#   blender --background --factory-startup --python tank_build.py -- [--out <source folder>] [--work <folder>] [--blend <file>]
#
# What it makes (into ../source unless told):
#   st_tank.obj, st_tank.mtl     the tank in GoldSrc's own axes and units (+x front, +y left, +z up, 1 unit about an inch; the
#                                ground at z 0), one object per part named "<bone>__<part>", triangulated, with UVs and normals
#   rig.json                     the bones (pivots), attachments, sizes, the parts each bone carries, the parts the wreck loses
# and into the work folder (../work unless told; not kept in git, the build makes them again):
#   paint_<skin>.png             the body's 512x512 paint for each skin: neutral, msr, ins, burnt
#   track_<skin>_<phase>.png     the track band's 512x64 paint: normal and burnt, three tread phases each
# The .mdl is made from these by ../build/tank.mjs (SMAK). Everything here is our own design: no other game's shapes or art.
#
# The design: an apocalyptic-era main battle tank. A low wedge hull with slab sides and a shallow glacis; big road wheels and the
# track runs open below partial side skirts (one skirt panel gone, a scrap plate welded in its place); a flat, wide turret set well
# back with a long gun, a fume extractor and a muzzle brake; stowage boxes on the turret sides, a bustle rack with a tarp roll, an
# open commander's hatch with a pintle gun, two tall whip antennas; scrap armour plates welded on the glacis and turret cheeks;
# fuel drums on the rear. Worn, desaturated paint with light edge wear, rust, scorch and hazard stripes, and big team-colour panels
# on the turret sides, the stowage boxes, the skirts and the roofs (the roof panels are for the commander's view from above).
import bpy, bmesh, math, json, os, sys, struct, zlib
import numpy as np
from mathutils import Vector

HERE = os.path.dirname(os.path.abspath(__file__))
args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
def opt(name, default):
    return args[args.index(name) + 1] if name in args else default
OUT = os.path.abspath(opt("--out", os.path.join(HERE, "..", "source")))
WORK = os.path.abspath(opt("--work", os.path.join(HERE, "..", "work")))
BLEND = opt("--blend", None)
os.makedirs(OUT, exist_ok=True)
os.makedirs(WORK, exist_ok=True)

ATLAS = 512                 # the body's texture, square
TRACK_W, TRACK_H = 512, 64  # the track band's texture

# ============================================================================================ the numbers (GoldSrc units)
HULL_TOP = 62.0             # the hull roof
TURRET_AT = (-20.0, 0.0, HULL_TOP)   # the turret bone: the turret ring's middle on the roof, well back
GUN_AT = (48.0, 0.0, 19.0)  # the gun bone (the trunnions), in the turret's space
HULL_PIVOT = (0.0, 0.0, 30.0)        # the hull bone, a rocking point over the suspension
TRACK_Y = 64.0              # the middle of each track
ROAD_X = [-100.0, -60.0, -20.0, 20.0, 60.0, 100.0]
ROAD_R, ROAD_Z = 12.5, 16.0
SPROCKET = (-128.0, 21.0, 14.5)      # x, z, r: the drive sprocket at the rear
IDLER = (130.0, 23.0, 12.5)          # the idler at the front
TRACK_T = 3.5               # the band's thickness
TRACK_IN, TRACK_OUT = 51.0, 77.0     # the band's sides (|y|)

def add(a, b): return tuple(x + y for x, y in zip(a, b))
def sub(a, b): return tuple(x - y for x, y in zip(a, b))
def mul(a, s): return tuple(x * s for x in a)
def norm(a):
    l = math.sqrt(sum(x * x for x in a)) or 1.0
    return tuple(x / l for x in a)
def cross(a, b): return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])
def dot(a, b): return sum(x * y for x, y in zip(a, b))
TURRET_W = lambda p: add(p, TURRET_AT)                       # turret space -> world (at rest)
GUN_W = lambda p: add(add(p, GUN_AT), TURRET_AT)             # gun space -> world (at rest)

# ============================================================================================ building blocks (bmesh)
PARTS = []   # { name, bone, zone, bm, bevel, track }

def part(bone, name, zone, bevel=0.0, smooth=True):
    p = {"name": f"{bone}__{name}", "bone": bone, "zone": zone, "bm": bmesh.new(), "bevel": bevel, "track": False, "smooth": smooth}
    PARTS.append(p)
    return p

def loft(p, rings, cap0=True, cap1=True, skip=()):
    """Rings joined in order; `skip`: the sides (from point i to i+1) left open, faces nobody sees."""
    bm = p["bm"]
    vs = [[bm.verts.new(q) for q in r] for r in rings]
    n = len(rings[0])
    for a, b in zip(vs, vs[1:]):
        for i in range(n):
            if i in skip: continue
            j = (i + 1) % n
            bm.faces.new((a[i], a[j], b[j], b[i]))
    if cap0: bm.faces.new(list(reversed(vs[0])))
    if cap1: bm.faces.new(vs[-1])

def prism(p, poly, d):
    """A flat outline (3-D points in one plane, in order) pushed along d."""
    loft(p, [poly, [add(q, d) for q in poly]])

def xz_prism(p, poly_xz, y0, y1, lean=0.0, z0=0.0, skip=()):
    """An outline in (x, z) pushed across y; `lean`: the sides come in by that share of |y| a unit above z0."""
    sq = lambda y, z: y * (1 - lean * max(0.0, z - z0))
    loft(p, [[(x, sq(y0, z), z) for x, z in poly_xz], [(x, sq(y1, z), z) for x, z in poly_xz]], skip=skip)

def box(p, x0, x1, y0, y1, z0, z1, xf=lambda q: q):
    ring = lambda z: [xf((x0, y0, z)), xf((x1, y0, z)), xf((x1, y1, z)), xf((x0, y1, z))]
    loft(p, [ring(z0), ring(z1)])

def basis(axis):
    a = norm(axis)
    h = (0, 0, 1) if abs(a[2]) < 0.9 else (1, 0, 0)
    u = norm(cross(a, h))
    v = cross(a, u)
    return a, u, v

def lathe(p, base, axis, profile, n=8, phase=0.0, cap0=True, cap1=True):
    """Rings about an axis: profile [(t along the axis, radius)], n sides."""
    a, u, v = basis(axis)
    rings = []
    for t, r in profile:
        c = add(base, mul(a, t))
        rings.append([add(c, add(mul(u, r * math.cos(phase + 2 * math.pi * k / n)), mul(v, r * math.sin(phase + 2 * math.pi * k / n)))) for k in range(n)])
    loft(p, rings, cap0, cap1)

def plate(p, centre, normal, right, outline, thick):
    """A flat plate: a 2-D outline [(a, b)] on the plane through centre (a along `right`, b along normal x right), thick out along
    the normal."""
    n = norm(normal)
    r = norm(sub(right, mul(n, dot(right, n))))
    up = cross(n, r)
    poly = [add(centre, add(mul(r, a), mul(up, b))) for a, b in outline]
    prism(p, poly, mul(n, thick))

def finish(p):
    bm = p["bm"]
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=0.01)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    if p["bevel"] > 0:
        bmesh.ops.bevel(bm, geom=[e for e in bm.edges if e.is_manifold], offset=p["bevel"], offset_type="OFFSET", segments=1, profile=0.5,
                        affect="EDGES", clamp_overlap=True)
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)

# ============================================================================================ the hull
def hull():
    # the upper hull: slab sides over the tracks, a shallow wedge glacis, the rear plate leaning in at its top
    up = part("hull", "upper", "hull", bevel=1.6)
    UPPER = [(151, 43), (98, HULL_TOP), (-58, HULL_TOP), (-138, 54), (-150, 50), (-150, 40), (147, 37.5)]
    xz_prism(up, UPPER, -80, 80, lean=0.0018, z0=37.5, skip=(5,))
    # its underside only where it overhangs the tracks (the middle is inside, over the tub)
    for s in (1, -1):
        y0, y1 = s * 50.0, s * 80.0
        bm = up["bm"]
        bm.faces.new([bm.verts.new(q) for q in ((147, y0, 37.5), (147, y1, 37.5), (-150, y1, 40), (-150, y0, 40))])
    # the lower hull (the tub between the tracks): a steep lower glacis, the belly, a sloped rear
    tub = part("hull", "tub", "tub", bevel=1.2)
    xz_prism(tub, [(147, 37.5), (126, 12), (-130, 12), (-149, 27), (-149.5, 40)], -50, 50, skip=(4,))
    # the engine deck, raised at the rear, its front sloped up to it
    deck = part("hull", "deck", "deck", bevel=0.8)
    xz_prism(deck, [(-58, HULL_TOP), (-68, HULL_TOP + 4.5), (-126, HULL_TOP + 4.5 - 5.8), (-136, 54.2)], -52, 52, skip=(3,))
    # the turret ring's collar
    ring = part("hull", "collar", "collar")
    lathe(ring, (TURRET_AT[0], 0, HULL_TOP - 0.5), (0, 0, 1), [(0, 47), (3.5, 46)], n=12, cap0=False, cap1=False)
    # the driver's hatch and his periscopes, front left
    dh = part("hull", "driver_hatch", "hatch")
    lathe(dh, (86, 22, HULL_TOP - 0.5), (0, 0, 1), [(0, 10), (2.2, 9.2)], n=8, phase=math.pi / 8)
    for k, y in enumerate((14, 22, 30)):
        pe = part("hull", f"periscope{k}", "sight")
        box(pe, 97, 102, y - 2.6, y + 2.6, HULL_TOP - 1.5, HULL_TOP + 2.6,
            xf=lambda q: (q[0], q[1], q[2] - (q[0] - 97) * 0.33 if q[0] > 99 else q[2]))
    # headlights in guards on the glacis corners
    for s in (1, -1):
        lg = part("hull", f"lamp_{'l' if s > 0 else 'r'}", "lamp")
        y0, y1 = sorted((s * 61, s * 73))
        box(lg, 128, 138, y0, y1, 44, 52, xf=lambda q: (q[0], q[1], q[2] + (138 - q[0]) * 0.33 - 4))
    # exhausts: a muffler box on the rear plate each side, its pipe out to the back
    for s, tag in ((1, "l"), (-1, "r")):
        mf = part("hull", f"muffler_{tag}", "exhaust")
        y0, y1 = sorted((s * 47, s * 70))
        box(mf, -160, -149, y0, y1, 40.5, 51.5)
        pp = part("hull", f"pipe_{tag}", "exhaust")
        lathe(pp, (-159, s * 58.5, 46.0), (-1, 0, 0.12), [(0, 3.6), (8, 3.6)], n=8, phase=math.pi / 8)
    # fuel drums on rear brackets, standing
    for s, tag in ((1, "l"), (-1, "r")):
        dr = part("hull", f"drum_{tag}", "drum")
        lathe(dr, (-160, s * 33, 24), (0, 0, 1), [(0, 7.6), (1.0, 8.2), (23.4, 8.2), (24.4, 7.6)],
              n=8, phase=math.pi / 8)
        br = part("hull", f"drum_bracket_{tag}", "rack")
        y0, y1 = sorted((s * 23, s * 43))
        box(br, -169.5, -151, y0, y1, 22, 24)
    # tow hooks at the front
    for s, tag in ((1, "l"), (-1, "r")):
        th = part("hull", f"towhook_{tag}", "exhaust")
        box(th, 143, 152, s * 40 - 3, s * 40 + 3, 26, 32, xf=lambda q: (q[0] + (32 - q[2]) * 0.2, q[1], q[2]))
    # side skirts: hung on the hull side, their bottoms tipped out; they cover the top of the track and the wheels' tops only.
    # Five panels a side; on the right the middle one is gone and a scrap plate is welded over the gap, askew.
    xs = [-141, -88, -34, 20, 74, 143]
    for s, tag in ((1, "l"), (-1, "r")):
        for k in range(5):
            if s < 0 and k == 2:
                continue
            x0, x1 = xs[k] + 0.8, xs[k + 1] - 0.8
            if k == 4:
                outline = [(x0, 26), (x1 - 12, 26), (x1, 37), (x1, 45), (x0, 45)]
            elif k == 0:
                outline = [(x0, 33), (x0 + 8, 26), (x1, 26), (x1, 45), (x0, 45)]
            else:
                outline = [(x0, 26), (x1, 26), (x1, 45), (x0, 45)]
            sk = part("hull", f"skirt_{tag}{k}", "skirt")
            tip = lambda z: (45 - z) * 0.15
            ring0 = [(x, s * (80.2 + tip(z)), z) for x, z in outline]
            ring1 = [(x, s * (82.6 + tip(z)), z) for x, z in outline]
            loft(sk, [ring0, ring1])
    # scrap armour plates welded on: glacis (two, overlapping), right skirt gap, left upper hull side, rear deck
    gl_n = norm((18.0, 0, 53.0))
    gl_c = lambda x, y: (x, y, 43 + (151 - x) * (19.0 / 53.0))
    sc = part("hull", "scrap_glacis_a", "scrap")
    plate(sc, add(gl_c(126, 24), mul(gl_n, 0.2)), gl_n, (0, -1, 0), [(-24, -14), (18, -17), (26, 6), (10, 15), (-22, 12)], 1.6)
    sc = part("hull", "scrap_glacis_b", "scrap")
    plate(sc, add(gl_c(118, -30), mul(gl_n, 0.6)), gl_n, (0, -1, 0.15), [(-20, -12), (22, -13), (19, 13), (-12, 16), (-23, 2)], 1.6)
    sc = part("hull", "scrap_skirt_r", "scrap")
    plate(sc, (-6, -82.0, 37), (0.02, -1, 0.06), (1, 0, 0.06), [(-29, -12), (27, -13), (30, 10), (-4, 12), (-30, 9)], 1.8)
    sc = part("hull", "scrap_side_l", "scrap")
    plate(sc, (36, 80.1, 55), (0, 1, 0), (1, 0, -0.04), [(-28, -6), (26, -5), (30, 5), (-24, 6)], 1.4)
    sc = part("hull", "scrap_deck", "scrap")
    plate(sc, (-100, -30, HULL_TOP + 4.6 - 3.2), (0.1, 0, 1), (1, 0.2, -0.1), [(-14, -10), (15, -12), (17, 9), (-12, 12)], 1.2)
    # the spare track links hung on the lower glacis (a short run of band)
    sl = part("hull", "spare_links", "links")
    lg_n = norm((26.0, 0, -21.0))
    plate(sl, (139.5, 0, 27), lg_n, (0, 1, 0), [(-30, -6), (30, -6), (30, 6), (-30, 6)], 2.0)

# ============================================================================================ the running gear (track bones)
def convex_hull(pts):
    pts = sorted(set(pts))
    def half(seq):
        h = []
        for q in seq:
            while len(h) >= 2 and (h[-1][0] - h[-2][0]) * (q[1] - h[-2][1]) - (h[-1][1] - h[-2][1]) * (q[0] - h[-2][0]) <= 0:
                h.pop()
            h.append(q)
        return h
    lo, hi = half(pts), half(reversed(pts))
    return lo[:-1] + hi[:-1]

def simplify(poly, keep):
    """Drops the points that turn least until `keep` are left (a closed outline)."""
    poly = list(poly)
    while len(poly) > keep:
        best, at = 9, 0
        for i in range(len(poly)):
            a, b, c = poly[i - 1], poly[i], poly[(i + 1) % len(poly)]
            u, v = norm((b[0] - a[0], b[1] - a[1], 0)), norm((c[0] - b[0], c[1] - b[1], 0))
            turn = math.acos(max(-1, min(1, u[0] * v[0] + u[1] * v[1]))) * min(math.dist(a, b), math.dist(b, c))
            if turn < best: best, at = turn, i
        poly.pop(at)
    return poly

def track_outline():
    pts = []
    sx, sz, sr = SPROCKET
    ix, iz, ir = IDLER
    for k in range(48):
        a = 2 * math.pi * k / 48
        pts.append((sx + (sr + TRACK_T) * math.cos(a), sz + (sr + TRACK_T) * math.sin(a)))
        pts.append((ix + (ir + TRACK_T) * math.cos(a), iz + (ir + TRACK_T) * math.sin(a)))
    for x in ROAD_X:   # the band wraps under each road wheel
        pts.append((x, ROAD_Z - ROAD_R - TRACK_T))
    hull2 = convex_hull([(round(x, 3), round(z, 3)) for x, z in pts])
    outer = simplify(hull2, 18)
    # counter-clockwise in (x, z); the inner line is the outer pushed in by the thickness (mitred)
    area = sum(outer[i - 1][0] * outer[i][1] - outer[i][0] * outer[i - 1][1] for i in range(len(outer)))
    if area < 0: outer.reverse()
    inner = []
    n = len(outer)
    for i in range(n):
        a, b, c = outer[i - 1], outer[i], outer[(i + 1) % n]
        e1 = norm((b[0] - a[0], b[1] - a[1], 0)); e2 = norm((c[0] - b[0], c[1] - b[1], 0))
        n1 = (-e1[1], e1[0]); n2 = (-e2[1], e2[0])           # inward normals of a counter-clockwise outline
        m = norm((n1[0] + n2[0], n1[1] + n2[1], 0))
        d = TRACK_T / max(0.3, m[0] * n1[0] + m[1] * n1[1])
        inner.append((b[0] + m[0] * d, b[1] + m[1] * d))
    return outer, inner

def running_gear():
    outer, inner = track_outline()
    n = len(outer)
    s = [0.0]
    for i in range(n):
        s.append(s[-1] + math.dist(outer[i], outer[(i + 1) % n]))
    perim = s[-1]
    for side, tag in ((1, "l"), (-1, "r")):
        bone = f"track_{tag}"
        tr = part(bone, "band", "track", smooth=False)
        tr["track"] = True
        bm = tr["bm"]
        uv = bm.loops.layers.uv.new("UVMap")
        yi, yo = side * TRACK_IN, side * TRACK_OUT
        O_in = [bm.verts.new((x, yi, z)) for x, z in outer]
        O_out = [bm.verts.new((x, yo, z)) for x, z in outer]
        I_in = [bm.verts.new((x, yi, z)) for x, z in inner]
        I_out = [bm.verts.new((x, yo, z)) for x, z in inner]
        # texture rows (from the top): 0..40 the tread (across the width), 40..56 the inner face, 56..64 the sides
        def put(face, coords):
            for loop, (u, v) in zip(face.loops, coords):
                loop[uv].uv = (u, 1.0 - v)
        for i in range(n):
            j = (i + 1) % n
            u0, u1 = s[i] / perim, s[i + 1] / perim
            f = bm.faces.new((O_in[i], O_in[j], O_out[j], O_out[i]))
            put(f, [(u0, 0.0), (u1, 0.0), (u1, 40 / 64), (u0, 40 / 64)])
            f = bm.faces.new((I_in[i], I_out[i], I_out[j], I_in[j]))
            put(f, [(u0, 40 / 64), (u0, 56 / 64), (u1, 56 / 64), (u1, 40 / 64)])
            f = bm.faces.new((O_out[i], O_out[j], I_out[j], I_out[i]))
            put(f, [(u0, 56 / 64), (u1, 56 / 64), (u1, 63 / 64), (u0, 63 / 64)])
            f = bm.faces.new((O_in[i], I_in[i], I_in[j], O_in[j]))
            put(f, [(u0, 56 / 64), (u0, 63 / 64), (u1, 63 / 64), (u1, 56 / 64)])
        # road wheels, the sprocket and the idler: a tyre, a coned face, a hub disc; open on the hull's side
        wheels = [(x, ROAD_Z, ROAD_R, "road") for x in ROAD_X] + [(SPROCKET[0], SPROCKET[1], SPROCKET[2], "sprocket"), (IDLER[0], IDLER[1], IDLER[2], "idler")]
        for k, (x, z, r, kind) in enumerate(wheels):
            wh = part(bone, f"wheel{k}_{kind}", "wheel")
            base = (x, side * (TRACK_IN + 3), z)
            prof = [(0, r), (TRACK_OUT - TRACK_IN - 6.5, r), (TRACK_OUT - TRACK_IN - 4.5, r * 0.62)]
            lathe(wh, base, (0, side, 0), prof, n=10, cap0=False, cap1=True)
    # the wreck's thrown track (the wreck model only): the right band, broken and lying flat on the ground beside the hull, trailing
    # forward where the tank ran off it, guide horns up. Its texture is the band's: the inner face on top, the tread underneath.
    tt = part("root", "thrown_track_r", "track", smooth=False)
    tt["track"] = True
    bm = tt["bm"]
    uv = bm.loops.layers.uv.new("UVMap")
    n, length = 12, 270.0
    path = []
    for k in range(n + 1):
        t = k / n
        x = -70 + t * length
        y = -98 - 14 * math.sin(t * math.pi * 1.3) - 6 * t
        path.append((x, y))
    rows = {"top": (40 / 64, 56 / 64), "bottom": (0.0, 40 / 64), "side": (56 / 64, 63 / 64)}
    def put(face, coords):
        for loop, (u, v) in zip(face.loops, coords):
            loop[uv].uv = (u, 1.0 - v)
    ring = []
    for k, (x, y) in enumerate(path):
        a = path[min(k + 1, n)]; b = path[max(k - 1, 0)]
        d = norm((a[0] - b[0], a[1] - b[1], 0)); side = (-d[1], d[0])
        h = (TRACK_OUT - TRACK_IN) / 2
        z = 0.4 + 1.2 * math.sin(k * 1.7) ** 2          # a little uneven on the ground
        ring.append([bm.verts.new((x + side[0] * w, y + side[1] * w, z + dz)) for w in (-h, h) for dz in (0, TRACK_T)])
    s_len = [0.0]
    for k in range(n):
        s_len.append(s_len[-1] + math.dist(path[k], path[k + 1]))
    for k in range(n):
        u0, u1 = s_len[k] / s_len[-1] * 0.42, s_len[k + 1] / s_len[-1] * 0.42
        A, B = ring[k], ring[k + 1]       # each: [w-, bottom], [w-, top], [w+, bottom], [w+, top]
        r = rows["top"]; put(bm.faces.new((A[1], A[3], B[3], B[1])), [(u0, r[0]), (u0, r[1]), (u1, r[1]), (u1, r[0])])
        r = rows["bottom"]; put(bm.faces.new((A[0], B[0], B[2], A[2])), [(u0, r[0]), (u1, r[0]), (u1, r[1]), (u0, r[1])])
        r = rows["side"]; put(bm.faces.new((A[0], A[1], B[1], B[0])), [(u0, r[0]), (u0, r[1]), (u1, r[1]), (u1, r[0])])
        put(bm.faces.new((A[2], B[2], B[3], A[3])), [(u0, r[0]), (u1, r[0]), (u1, r[1]), (u0, r[1])])
    for A, flip in ((ring[0], True), (ring[-1], False)):
        f = bm.faces.new((A[0], A[2], A[3], A[1]) if flip else (A[1], A[3], A[2], A[0]))
        put(f, [(0, 56 / 64), (0.01, 56 / 64), (0.01, 63 / 64), (0, 63 / 64)])
    return perim

# ============================================================================================ the turret
def turret():
    T = TURRET_W
    B = [(54, 18), (34, 60), (-60, 64), (-86, 56), (-92, 40), (-92, -40), (-86, -56), (-60, -64), (34, -60), (54, -18)]
    U = [(44, 14), (26, 52), (-58, 56.5), (-82, 50), (-88, 36), (-88, -36), (-82, -50), (-58, -56.5), (26, -52), (44, -14)]
    body = part("turret", "body", "turret", bevel=1.2)
    loft(body, [[T((x * 0.9 - 4, y * 0.88, 3.0)) for x, y in B], [T((x, y, 8.0)) for x, y in B], [T((x, y, 33.0)) for x, y in U]])
    # the mantlet and the gun (gun bone)
    G = GUN_W
    mt = part("gun", "mantlet", "mantlet")
    def oct_ring(x, hy, hz, c):
        return [G((x, hy - c, -hz)), G((x, hy, -hz + c)), G((x, hy, hz - c)), G((x, hy - c, hz)),
                G((x, -hy + c, hz)), G((x, -hy, hz - c)), G((x, -hy, -hz + c)), G((x, -hy + c, -hz))]
    loft(mt, [oct_ring(-6, 21, 12, 4), oct_ring(6, 19, 10.5, 4), oct_ring(13, 14, 8, 4)])
    gun = part("gun", "barrel", "barrel")
    lathe(gun, G((12, 0, 0)), (1, 0, 0),
          [(0, 6.2), (40, 6.2), (40.5, 4.7), (76, 4.5), (81, 6.4), (100, 6.4), (105, 4.3), (164, 4.0), (164.5, 6.2), (181, 6.2), (183, 5.3)],
          n=8, phase=math.pi / 8)
    coax = part("gun", "coax", "mg")
    lathe(coax, G((12, -11, -3)), (1, 0, 0), [(0, 1.6), (9, 1.2)], n=6)
    # the commander's cupola (left rear) with its hatch open, standing up behind it, and a pintle gun at its front
    cu = part("turret", "cupola", "cupola")
    lathe(cu, T((-34, 25, 32.5)), (0, 0, 1), [(0, 12.5), (6.5, 12.5), (7.5, 11.0)], n=10, cap0=False)
    lid = part("turret", "hatch_open", "hatch")
    hinge = (-45.5, 25, 40.0)
    tilt = math.radians(102)   # the lid stands, leaning back a little
    ring_pts = []
    for k in range(10):
        a = 2 * math.pi * k / 10
        x, y = 10.5 * math.cos(a) + 10.5, 10.5 * math.sin(a)
        # the lid turned up about its hinge (the y axis through hinge)
        ring_pts.append(T((hinge[0] + x * math.cos(tilt) * 1, hinge[1] + y, hinge[2] + x * math.sin(tilt))))
    # thickness toward the back
    prism(lid, ring_pts, (-1.6 * math.sin(tilt), 0, 1.6 * math.cos(tilt)))
    pin = part("turret", "pintle_mg", "mg")
    box(pin, T((-26, 0, 0))[0], T((-14, 0, 0))[0], 29 - 2.2, 29 + 2.2, T((0, 0, 43))[2], T((0, 0, 47.5))[2])
    lathe(pin, T((-14, 29, 45.5)), (1, 0, 0.03), [(0, 0.9), (22, 0.8)], n=6)
    post = part("turret", "pintle_post", "mg")
    lathe(post, T((-21, 29, 39.5)), (0, 0, 1), [(0, 1.3), (4, 1.3)], n=6)
    ammo = part("turret", "pintle_ammo", "box")
    box(ammo, T((-24, 0, 0))[0], T((-17, 0, 0))[0], 32, 37, T((0, 0, 40))[2], T((0, 0, 45.5))[2])
    # the loader's hatch, shut
    lh = part("turret", "hatch_shut", "hatch")
    lathe(lh, T((-34, -25, 32.6)), (0, 0, 1), [(0, 10.5), (2.0, 9.6)], n=10)
    # the gunner's sight, right front of the roof
    sg = part("turret", "sight", "sight")
    box(sg, T((8, 0, 0))[0], T((24, 0, 0))[0], -30, -18, T((0, 0, 32.5))[2], T((0, 0, 40.5))[2],
        xf=lambda q: (q[0] - (q[2] - (TURRET_AT[2] + 32.5)) * 0.35 if q[0] > TURRET_AT[0] + 20 else q[0], q[1], q[2]))
    # stowage boxes on both sides of the turret's rear half
    for s, tag in ((1, "l"), (-1, "r")):
        for k, (x0, x1) in enumerate(((-82, -50), (-48, -16))):
            sb = part("turret", f"stowage_{tag}{k}", "box")
            y0, y1 = sorted((s * 54.5, s * 68.5))
            box(sb, T((x0, 0, 0))[0], T((x1, 0, 0))[0], y0, y1, T((0, 0, 9.0))[2], T((0, 0, 27.0))[2])
    # smoke dischargers on the cheeks: three tubes a side, aimed forward, up and out
    for s, tag in ((1, "l"), (-1, "r")):
        for k in range(3):
            sm = part("turret", f"smoke_{tag}{k}", "smoke")
            base = T((22 - k * 5.5, s * (51 + k * 1.6), 20.5 + k * 0.6))
            lathe(sm, base, (0.72, s * 0.42, 0.55), [(0, 2.4), (8.5, 2.4)], n=6, cap0=False)
    # two tall whip antennas at the rear corners
    for s, tag in ((1, "l"), (-1, "r")):
        ab = part("turret", f"antenna_base_{tag}", "mg")
        lathe(ab, T((-80, s * 42, 32.5)), (0, 0, 1), [(0, 2.4), (4.5, 1.8)], n=6)
        aw = part("turret", f"antenna_whip_{tag}", "antenna", smooth=False)
        lathe(aw, T((-80, s * 42, 37)), (-0.14, s * 0.04, 1), [(0, 0.75), (88, 0.3)], n=3)
    # the bustle rack at the back: rails and posts, with a tarp roll in it
    rk = part("turret", "rack", "rack", smooth=False)
    for z in (11, 25):
        box(rk, T((-104, 0, 0))[0], T((-101.5, 0, 0))[0], -50, 50, T((0, 0, z))[2], T((0, 0, z + 2.2))[2])
    for y in (-50, -17, 17, 50):
        box(rk, T((-104, 0, 0))[0], T((-101.5, 0, 0))[0], y - 1.2, y + 1.2, T((0, 0, 6))[2], T((0, 0, 27.2))[2])
        if abs(y) > 20:
            box(rk, T((-101.5, 0, 0))[0], T((-89, 0, 0))[0], y - 1.2, y + 1.2, T((0, 0, 6))[2], T((0, 0, 8.2))[2])
    tp = part("turret", "tarp", "tarp")
    lathe(tp, T((-96, -44, 15.5)), (0, 1, 0), [(0, 6.5), (88, 6.5)], n=8)
    # scrap plates welded on the turret's cheeks
    for s, tag in ((1, "l"), (-1, "r")):
        # the cheek's wall at z 19: between the bottom ring's edge (34, 60)-(54, 18) and the top ring's (26, 52)-(44, 14)
        t = (19.0 - 8.0) / 25.0
        mid = (44 * (1 - t) + 35 * t, s * (39 * (1 - t) + 33 * t))
        along = norm((20.0, -s * 42.0, 0))
        out = norm((0.9, s * 0.43, 0.30))
        sc = part("turret", f"scrap_cheek_{tag}", "scrap")
        plate(sc, add(T((mid[0], mid[1], 19.0)), mul(out, 0.6)), out, (along[0], along[1], 0.12 * s),
              [(-20, -9), (18, -11), (22, 7), (-6, 11), (-21, 6)], 1.6)

# ============================================================================================ build, smooth, UV
def build_objects():
    hull(); perim = running_gear(); turret()
    coll = bpy.context.scene.collection
    objs = []
    for p in PARTS:
        finish(p)
        me = bpy.data.meshes.new(p["name"])
        for f in p["bm"].faces:
            f.smooth = p["smooth"]
        if p["smooth"]:
            for e in p["bm"].edges:
                e.smooth = not (e.is_manifold and e.calc_face_angle(0) > math.radians(38))
        p["bm"].to_mesh(me)
        p["bm"].free()
        ob = bpy.data.objects.new(p["name"], me)
        ob["bone"], ob["zone"], ob["track"] = p["bone"], p["zone"], p["track"]
        coll.objects.link(ob)
        objs.append(ob)
    return objs, perim

def unwrap(objs):
    atlas = [o for o in objs if not o["track"]]
    bpy.ops.object.select_all(action="DESELECT")
    for o in atlas:
        if not o.data.uv_layers: o.data.uv_layers.new(name="UVMap")
        o.select_set(True)
    bpy.context.view_layer.objects.active = atlas[0]
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.smart_project(angle_limit=math.radians(50), island_margin=0.004, area_weight=0.0, correct_aspect=True, scale_to_bounds=False)
    bpy.ops.uv.pack_islands(rotate=True, margin=0.0035, shape_method="CONCAVE")
    bpy.ops.object.mode_set(mode="OBJECT")

# ============================================================================================ rasterising the UV layout
def surface_samples(objs, width, height, want_track):
    """For each texel a triangle covers: the world point, the face normal, the object it is on."""
    P = np.zeros((height, width, 3), np.float32)
    N = np.zeros((height, width, 3), np.float32)
    OBJ = np.full((height, width), -1, np.int32)
    for oi, ob in enumerate(objs):
        if bool(ob["track"]) != want_track: continue
        me = ob.data
        me.calc_loop_triangles()
        uvl = me.uv_layers.active.data
        for lt in me.loop_triangles:
            uv = np.array([[uvl[l].uv[0] * width, (1 - uvl[l].uv[1]) * height] for l in lt.loops], np.float64)
            co = np.array([tuple(me.vertices[v].co) for v in lt.vertices], np.float64)
            nrm = np.array(tuple(lt.normal), np.float32)
            x0, y0 = np.floor(uv.min(0)).astype(int) - 1
            x1, y1 = np.ceil(uv.max(0)).astype(int) + 1
            x0, y0 = max(x0, 0), max(y0, 0)
            x1, y1 = min(x1, width - 1), min(y1, height - 1)
            if x1 < x0 or y1 < y0: continue
            gx, gy = np.meshgrid(np.arange(x0, x1 + 1) + 0.5, np.arange(y0, y1 + 1) + 0.5)
            a, b, c = uv
            den = (b[1] - c[1]) * (a[0] - c[0]) + (c[0] - b[0]) * (a[1] - c[1])
            if abs(den) < 1e-9: continue
            w0 = ((b[1] - c[1]) * (gx - c[0]) + (c[0] - b[0]) * (gy - c[1])) / den
            w1 = ((c[1] - a[1]) * (gx - c[0]) + (a[0] - c[0]) * (gy - c[1])) / den
            w2 = 1 - w0 - w1
            eps = 0.02 if want_track else -0.0
            inside = (w0 >= -eps) & (w1 >= -eps) & (w2 >= -eps)
            if not inside.any(): continue
            pts = w0[..., None] * co[0] + w1[..., None] * co[1] + w2[..., None] * co[2]
            sl = (slice(y0, y1 + 1), slice(x0, x1 + 1))
            P[sl][inside] = pts[inside]
            N[sl][inside] = nrm
            OBJ[sl][inside] = oi
    return P, N, OBJ

# ============================================================================================ noise and paint
def hash3(ix, iy, iz, seed):
    h = (ix.astype(np.uint32) * np.uint32(73856093)) ^ (iy.astype(np.uint32) * np.uint32(19349663)) ^ (iz.astype(np.uint32) * np.uint32(83492791)) ^ np.uint32(seed * 2654435761 & 0xffffffff)
    h = (h ^ (h >> np.uint32(13))) * np.uint32(1274126177)
    h = h ^ (h >> np.uint32(16))
    return (h & np.uint32(0xffff)).astype(np.float32) / 65535.0

def vnoise(p, seed=0):
    i = np.floor(p).astype(np.int64)
    f = (p - i).astype(np.float32)
    u = f * f * (3 - 2 * f)
    out = np.zeros(p.shape[0], np.float32)
    for dx in (0, 1):
        for dy in (0, 1):
            for dz in (0, 1):
                w = (u[:, 0] if dx else 1 - u[:, 0]) * (u[:, 1] if dy else 1 - u[:, 1]) * (u[:, 2] if dz else 1 - u[:, 2])
                out += w * hash3(i[:, 0] + dx, i[:, 1] + dy, i[:, 2] + dz, seed)
    return out

def fbm(p, scale, seed=0, octaves=4):
    out, amp, tot = np.zeros(p.shape[0], np.float32), 1.0, 0.0
    q = p * np.float32(scale)
    for o in range(octaves):
        out += amp * vnoise(q, seed + o * 17)
        tot += amp
        amp *= 0.5
        q = q * 2.03 + 7.1
    return out / tot

def mix(a, b, t):
    t = np.clip(t, 0, 1)[:, None]
    return a * (1 - t) + b * t

def C(*rgb):
    return np.array(rgb, np.float32)

def smooth(e0, e1, x):
    t = np.clip((x - e0) / (e1 - e0), 0, 1)
    return t * t * (3 - 2 * t)

# a 5x7 stencil font: digits, a dash and a few letters
FONT = {
    "0": ["01110", "10001", "10011", "10101", "11001", "10001", "01110"], "1": ["00100", "01100", "00100", "00100", "00100", "00100", "01110"],
    "2": ["01110", "10001", "00001", "00110", "01000", "10000", "11111"], "3": ["11110", "00001", "00001", "01110", "00001", "00001", "11110"],
    "4": ["00010", "00110", "01010", "10010", "11111", "00010", "00010"], "5": ["11111", "10000", "11110", "00001", "00001", "10001", "01110"],
    "6": ["00110", "01000", "10000", "11110", "10001", "10001", "01110"], "7": ["11111", "00001", "00010", "00100", "01000", "01000", "01000"],
    "8": ["01110", "10001", "10001", "01110", "10001", "10001", "01110"], "9": ["01110", "10001", "10001", "01111", "00001", "00010", "01100"],
    "-": ["00000", "00000", "00000", "11111", "00000", "00000", "00000"], "H": ["10001", "10001", "10001", "11111", "10001", "10001", "10001"],
    "M": ["10001", "11011", "10101", "10101", "10001", "10001", "10001"], "R": ["11110", "10001", "10001", "11110", "10100", "10010", "10001"],
    "S": ["01111", "10000", "10000", "01110", "00001", "00001", "11110"], "I": ["01110", "00100", "00100", "00100", "00100", "00100", "01110"],
    "N": ["10001", "11001", "10101", "10011", "10001", "10001", "10001"], " ": ["00000"] * 7,
}

def text_mask(a, b, text, height):
    """Stencil letters centred on (0, 0) of a face's own 2-D coordinates (a to the right, b up), `height` units tall."""
    cell = height / 7.0
    width = (len(text) * 6 - 1) * cell
    col = np.floor((a + width / 2) / cell).astype(int)
    row = np.floor((height / 2 - b) / cell).astype(int)
    fa = (a + width / 2) / cell - col
    fb = (height / 2 - b) / cell - row
    hit = np.zeros(a.shape, bool)
    ch = col // 6
    cc = col % 6
    ok = (col >= 0) & (ch < len(text)) & (row >= 0) & (row < 7) & (cc < 5)
    for k, t in enumerate(text):
        g = np.array([[c == "1" for c in r] for r in FONT[t]])
        sel = ok & (ch == k)
        hit[sel] = g[row[sel], cc[sel]]
    # the stencil's bridges: thin breaks across the strokes at a third and two thirds of the height
    hit &= ~((np.abs(fb - 0.5) > 0.42) & ((row == 2) | (row == 4)) & (fb > 0.5) )
    return hit

def emblem(a, b, team, r):
    """The side's badge, centred on (0, 0), radius r: MSR a ring with two chevrons, the Insurrection a ring with three claw slashes."""
    d = np.sqrt(a * a + b * b) / r
    ring = (d > 0.82) & (d < 1.0)
    if team == "msr":
        x, y = a / r, b / r
        chev = np.zeros(a.shape, bool)
        for off in (0.28, -0.22):
            yy = y - off + np.abs(x) * 0.75
            chev |= (np.abs(yy) < 0.13) & (np.abs(x) < 0.55)
        return ring | chev
    if team == "ins":
        x, y = a / r, b / r
        claw = np.zeros(a.shape, bool)
        for off in (-0.36, 0.0, 0.36):
            xx = x - off - y * 0.38
            claw |= (np.abs(xx) < 0.09 + 0.05 * (1 - np.abs(y))) & (np.abs(y) < 0.62)
        return ring | claw
    return np.zeros(a.shape, bool)

SKINS = {
    # base paint, the second camouflage colour, the team panels' colour, the stencil and badge colour, the unit number
    "neutral": dict(base=C(0.25, 0.26, 0.18), camo=C(0.31, 0.31, 0.29), panel=C(0.43, 0.42, 0.37), mark=C(0.86, 0.84, 0.76), number="07", team=None),
    "msr":     dict(base=C(0.23, 0.26, 0.29), camo=C(0.18, 0.20, 0.23), panel=C(0.20, 0.36, 0.58), mark=C(0.90, 0.92, 0.94), number="1-24", team="msr"),
    "ins":     dict(base=C(0.29, 0.22, 0.18), camo=C(0.21, 0.17, 0.15), panel=C(0.58, 0.15, 0.09), mark=C(0.93, 0.88, 0.80), number="2-66", team="ins"),
}
HAZ_Y, HAZ_K = C(0.78, 0.60, 0.10), C(0.07, 0.07, 0.06)
RUST, RUST_D = C(0.42, 0.20, 0.08), C(0.22, 0.10, 0.05)
SOOT = C(0.05, 0.045, 0.04)
WEAR = C(0.56, 0.54, 0.50)
DUST = C(0.46, 0.40, 0.31)
STEEL = C(0.34, 0.33, 0.31)
RUBBER = C(0.10, 0.10, 0.10)

def paint_body(skin, P, N, OBJ, objs, edge):
    H, W = OBJ.shape
    m = OBJ >= 0
    p = P[m].astype(np.float32)
    n = N[m]
    oi = OBJ[m]
    zones = np.array([objs[i]["zone"] for i in range(len(objs))])
    names = [objs[i].name for i in range(len(objs))]
    zone = zones[oi]
    ed = edge[m]
    cnt = p.shape[0]
    burnt = skin == "burnt"
    aged = skin.startswith("rust")                 # an old wreck: rust through faded paint (rust, rust_msr, rust_ins)
    S = SKINS["neutral" if skin in ("burnt", "rust") else skin.split("_")[-1]]
    tl = p - np.array(TURRET_AT, np.float32)    # turret space at rest
    is_t = np.array([objs[i]["bone"] in ("turret", "gun") for i in range(len(objs))])[oi]

    # ---------- the base: paint with big soft camouflage blotches
    camo = fbm(p, 1 / 64.0, 3, 3)
    col = mix(np.tile(S["base"], (cnt, 1)), np.tile(S["camo"], (cnt, 1)), smooth(0.50, 0.56, camo))
    painted = np.isin(zone, ["hull", "tub", "deck", "collar", "skirt", "turret", "box", "mantlet", "barrel", "hatch", "cupola", "wheel", "lamp", "sight", "drum", "smoke"])
    # unpainted things
    col[zone == "scrap"] = STEEL
    col[np.isin(zone, ["exhaust"])] = C(0.20, 0.17, 0.14)
    col[np.isin(zone, ["mg", "antenna", "rack"])] = C(0.15, 0.15, 0.15)
    col[zone == "tarp"] = C(0.33, 0.31, 0.22)
    col[zone == "links"] = C(0.19, 0.18, 0.17)
    drum = zone == "drum"
    col[drum] = mix(np.tile(C(0.20, 0.27, 0.16), (drum.sum(), 1)), np.tile(C(0.52, 0.12, 0.08), (drum.sum(), 1)), (oi[drum] % 2).astype(np.float32))

    # ---------- the team's big panels (read at a distance): turret sides, stowage boxes, the skirts' upper band, the roofs
    side = np.abs(n[:, 1]) > 0.55
    top = n[:, 2] > 0.8
    pan = np.zeros(cnt, bool)
    pan |= (zone == "turret") & side & (tl[:, 0] > -84) & (tl[:, 0] < 30) & (tl[:, 2] > 9)
    pan |= (zone == "box") & (np.abs(n[:, 1]) > 0.8)
    pan |= (zone == "skirt") & side & (p[:, 2] > 30) & (p[:, 2] < 43.5)
    pan |= (zone == "turret") & top & (tl[:, 0] > -78) & (tl[:, 0] < 16) & (np.abs(tl[:, 1]) < 30)
    pan |= (zone == "hull") & top & (p[:, 0] > 34) & (p[:, 0] < 92) & (np.abs(p[:, 1]) < 66)
    pan |= (zone == "barrel") & (tl[:, 0] - GUN_AT[0] > 88) & (tl[:, 0] - GUN_AT[0] < 117.5)   # the fume extractor's band
    col[pan] = mix(col[pan], np.tile(S["panel"], (pan.sum(), 1)), np.full(pan.sum(), 0.92, np.float32))
    # the panels' painted edge: a dark rim where the roof panels end
    # ---------- markings: the unit number and the badge, stencilled
    mk = np.zeros(cnt, bool)
    for s in (1, -1):
        # turret sides: the number forward, the badge behind it (a = to the viewer's right)
        f = (zone == "turret") & (n[:, 1] * s > 0.55)
        a = -s * (tl[:, 0] - (-4)); b = tl[:, 2] - 20
        mk |= f & text_mask(a, b, S["number"], 12.0)
        if S["team"]:
            fb = (zone == "box") & (n[:, 1] * s > 0.8)
            a2 = -s * (tl[:, 0] - (-32)); b2 = tl[:, 2] - 18
            mk |= fb & emblem(a2, b2, S["team"], 8.6)
        # skirts: the number big on the middle panels
        f = (zone == "skirt") & (n[:, 1] * s > 0.55)
        a = -s * (p[:, 0] - (-60)); b = p[:, 2] - 36.8
        mk |= f & text_mask(a, b, S["number"], 10.5)
        if S["team"]:
            a3 = -s * (p[:, 0] - 46); b3 = p[:, 2] - 36.8
            mk |= f & emblem(a3, b3, S["team"], 6.9)
    # roofs: the badge on the turret roof and on the hull's front roof panel, the number on the engine deck (read from above,
    # the front at the top of the picture: right is -y)
    if S["team"]:
        mk |= (zone == "turret") & top & emblem(-(tl[:, 1]), tl[:, 0] - (-30), S["team"], 21.0)
        mk |= (zone == "hull") & top & emblem(-p[:, 1], p[:, 0] - 63, S["team"], 19.0)
    mk |= (zone == "deck") & (n[:, 2] > 0.8) & text_mask(-p[:, 1], p[:, 0] - (-100), S["number"], 14.0)
    # the rear plate's number
    mk |= (zone == "hull") & (n[:, 0] < -0.7) & text_mask(-p[:, 1], p[:, 2] - 43.4, S["number"], 5.6)
    col[mk] = mix(col[mk], np.tile(S["mark"], (mk.sum(), 1)), np.full(mk.sum(), 0.9, np.float32))

    # ---------- hazard stripes: the lower glacis' lip, the rear plate's top band, the bustle rack, the front skirts' noses
    def stripes(sel, u, width=5.0):
        k = (np.floor(u / width).astype(int) % 2) == 0
        col[sel & k] = HAZ_Y
        col[sel & ~k] = HAZ_K
    stripes((zone == "tub") & (n[:, 0] > 0.5) & (p[:, 2] > 25), p[:, 1] + p[:, 2] * 1.2)
    stripes((zone == "hull") & (n[:, 0] < -0.7) & (p[:, 2] > 47.2), p[:, 1] - p[:, 2])
    stripes((zone == "hull") & (n[:, 0] > 0.6) & (n[:, 2] < 0.6), p[:, 1] - p[:, 2] * 1.3, 4.0)   # the nose's front edge
    stripes((zone == "skirt") & (p[:, 0] > 120) & (np.abs(n[:, 1]) > 0.55) & (p[:, 2] < 44), p[:, 0] * 0.7 + p[:, 2], 4.0)
    stripes((zone == "rack") & (np.abs(tl[:, 2] - 12) < 1.5), tl[:, 1], 6.0)
    stripes((zone == "barrel") & (tl[:, 0] - GUN_AT[0] > 177.5), (tl[:, 1] + tl[:, 2]) * 1.0, 2.5)

    # ---------- details: panel seams and bolt rows, the engine grille, glass, lamps, wheel hubs
    seam = np.zeros(cnt, bool)
    big = np.isin(zone, ["hull", "turret", "deck"])
    seam |= big & top & ((np.abs(((p[:, 0] + 6) / 66.0) % 1.0 - 0.5) > 0.49) | (np.abs(((p[:, 1]) / 52.0) % 1.0 - 0.5) > 0.491))
    seam |= big & side & (np.abs(((p[:, 0] + 20) / 64.0) % 1.0 - 0.5) > 0.489)
    col[seam] *= 0.7
    bolts = (zone == "skirt") & side & (np.abs(p[:, 2] - 43.2) < 0.9) & (np.abs((p[:, 0] / 8.0) % 1.0 - 0.5) < 0.12)
    bolts |= (zone == "box") & (np.abs(n[:, 1]) > 0.8) & (tl[:, 2] > 24.5)
    col[bolts] = col[bolts] * 0.55 + 0.06
    grille = (zone == "deck") & (n[:, 2] > 0.8) & (p[:, 0] < -78) & (p[:, 0] > -122) & (np.abs(p[:, 1]) > 16) & (np.abs(p[:, 1]) < 46)
    slat = (p[:, 0] / 3.2) % 1.0 < 0.5
    col[grille & slat] = C(0.05, 0.05, 0.05)
    col[grille & ~slat] *= 0.75
    glass = (zone == "sight") & ((n[:, 0] > 0.5) | ((n[:, 0] > 0.2) & (n[:, 2] > 0.2)))
    col[glass] = C(0.10, 0.16, 0.20) + 0.12 * (fbm(p, 0.5, 8, 2)[glass, None] > 0.6)
    lens = (zone == "lamp") & (n[:, 0] > 0.6)
    col[lens] = C(0.78, 0.75, 0.55)
    wheel = zone == "wheel"
    if wheel.any():
        # each wheel's own middle, from its object's bounds
        cx = np.zeros(cnt, np.float32); cz = np.zeros(cnt, np.float32)
        for i in np.unique(oi[wheel]):
            bb = np.array([tuple(v.co) for v in objs[i].data.vertices])
            sel = oi == i
            cx[sel] = (bb[:, 0].min() + bb[:, 0].max()) / 2
            cz[sel] = (bb[:, 2].min() + bb[:, 2].max()) / 2
        r = np.sqrt((p[:, 0] - cx) ** 2 + (p[:, 2] - cz) ** 2)
        ang = np.arctan2(p[:, 2] - cz, p[:, 0] - cx)
        tyre = wheel & (np.abs(n[:, 1]) < 0.5)
        col[tyre] = RUBBER
        face = wheel & ~tyre
        col[face] = col[face] * 0.85
        col[face & (r > ROAD_R * 0.86)] = RUBBER * 1.4
        hub = face & (r < 4.2)
        col[hub] = col[hub] * 0.7
        bolt = face & (np.abs(r - 5.8) < 0.8) & (np.abs(((ang / (2 * np.pi) * 8) % 1.0) - 0.5) < 0.14)
        col[bolt] = col[bolt] * 0.5 + 0.1
    smoke_mouth = (zone == "smoke") & (np.abs(n @ np.array([0.72, 0, 0.55], np.float32)) > 0.8)
    col[smoke_mouth] = C(0.05, 0.05, 0.05)
    mg = zone == "barrel"
    bore = mg & (np.abs(tl[:, 0] - GUN_AT[0] - 195) < 0.6) & (np.sqrt(tl[:, 1] ** 2 + (tl[:, 2] - GUN_AT[2]) ** 2) < 3.0)
    col[bore] = C(0.02, 0.02, 0.02)
    tarp_band = (zone == "tarp") & (np.abs(((p[:, 1] + 44) / 29.0) % 1.0 - 0.5) > 0.46)
    col[tarp_band] = C(0.12, 0.10, 0.08)

    # ---------- scrap plates: bare, old paint of another colour in patches, welds round the edge, rust
    scrap = zone == "scrap"
    if scrap.any():
        olds = [C(0.55, 0.47, 0.20), C(0.48, 0.50, 0.46), C(0.26, 0.33, 0.20), C(0.45, 0.18, 0.12)]
        for i in np.unique(oi[scrap]):
            sel = oi == i
            old = fbm(p[sel], 1 / 9.0, 40 + int(i), 3) > 0.5
            c = col[sel]
            c[old] = olds[int(i) % len(olds)] * 0.95
            col[sel] = c
        weld = scrap & (ed <= 2)
        col[weld] = C(0.18, 0.14, 0.11) + 0.08 * fbm(p, 0.9, 12, 2)[weld, None]

    # ---------- weather: rust spots and streaks, dust low down and on the roofs, soot, edge wear
    weatherable = ~np.isin(zone, ["track"])
    rust_n = fbm(p, 1 / 14.0, 21, 4)
    rust_amt = smooth(0.66, 0.75, rust_n) * (0.6 if not burnt else 1.0)
    rust_amt[scrap] = np.maximum(rust_amt[scrap], smooth(0.45, 0.62, rust_n[scrap]))
    streak = fbm(p * np.array([1.0, 1.0, 0.07], np.float32), 0.55, 33, 3)
    vert = 1 - np.abs(n[:, 2])
    rust_amt = np.maximum(rust_amt, smooth(0.64, 0.76, streak) * vert * 0.55)
    rc = mix(np.tile(RUST, (cnt, 1)), np.tile(RUST_D, (cnt, 1)), fbm(p, 1 / 4.0, 5, 2))
    col = mix(col, rc, rust_amt * weatherable)
    # dust: the lower parts, and a film on the upward faces
    dust = smooth(30, 4, p[:, 2]) * 0.35 + np.clip(n[:, 2], 0, 1) * 0.10 * smooth(0.4, 0.7, fbm(p, 1 / 20.0, 44, 3))
    col = mix(col, np.tile(DUST, (cnt, 1)), dust * weatherable)
    # soot: round the exhausts' mouths, the gun's muzzle, and a few scorch blotches
    soot = np.zeros(cnt, np.float32)
    for s in (1, -1):
        d = np.sqrt((p[:, 0] + 162) ** 2 + (p[:, 1] - s * 58.5) ** 2 + (p[:, 2] - 46.5) ** 2)
        soot = np.maximum(soot, smooth(26, 4, d) * 0.9)
    gx = tl[:, 0] - GUN_AT[0]
    soot = np.maximum(soot, (zone == "barrel") * smooth(140, 195, gx) * 0.75)
    scorch = smooth(0.71, 0.79, fbm(p, 1 / 26.0, 61, 4)) * 0.7
    soot = np.maximum(soot, scorch * (~np.isin(zone, ["wheel"])))
    col = mix(col, np.tile(SOOT, (cnt, 1)), soot * weatherable)
    # light edge wear: the bare metal along the island edges (the model's hard edges), broken up
    wear = (ed == 1) * smooth(0.50, 0.64, fbm(p, 1 / 3.0, 71, 2)) * 0.6
    wear *= np.isin(zone, ["hull", "tub", "deck", "skirt", "turret", "box", "mantlet", "hatch", "cupola", "barrel", "drum", "sight", "lamp"])
    col = mix(col, np.tile(WEAR, (cnt, 1)), wear)
    # chips: small specks of bare metal over the paint
    chips = (fbm(p, 1 / 1.6, 83, 2) > 0.80) & painted
    col[chips] = col[chips] * 0.7 + WEAR * 0.3

    if burnt:
        col = burn(col, p, n, zone, ed)
    if aged:
        col = age(col, p, n, zone, ed)
    # a little light from above baked in, so the lower faces read darker in the game's flat model light
    col *= (0.82 + 0.18 * np.clip(n[:, 2] * 0.5 + 0.5, 0, 1))[:, None]
    img = np.zeros((H, W, 3), np.float32)
    img[m] = np.clip(col, 0, 1)
    return img

def burn(col, p, n, zone, ed):
    """The wreck: the paint burnt off to black and rust, ash on the roofs, the team colour gone, heat tint by the turret ring."""
    cnt = col.shape[0]
    char = mix(np.tile(C(0.06, 0.055, 0.05), (cnt, 1)), np.tile(C(0.24, 0.12, 0.06), (cnt, 1)), smooth(0.52, 0.80, fbm(p, 1 / 16.0, 91, 4)) * 0.85)
    keep = smooth(0.70, 0.80, fbm(p, 1 / 18.0, 93, 3)) * 0.45   # a few ghosts of the paint
    out = mix(char, col * 0.6, keep)
    ash = np.clip(n[:, 2], 0, 1) * smooth(0.45, 0.65, fbm(p, 1 / 12.0, 95, 3)) * 0.45 + 0.08
    out = mix(out, np.tile(C(0.42, 0.40, 0.37), (cnt, 1)), ash)
    heat = smooth(56, 6, np.sqrt((p[:, 0] - TURRET_AT[0]) ** 2 + p[:, 1] ** 2 * 0.4 + (p[:, 2] - HULL_TOP) ** 2 * 4))
    out = mix(out, np.tile(C(0.20, 0.17, 0.25), (cnt, 1)), heat * 0.5)
    edges = (ed == 1) * 0.35
    out = mix(out, np.tile(C(0.30, 0.15, 0.07), (cnt, 1)), edges)
    rubber = zone == "wheel"
    out[rubber] = out[rubber] * 0.6
    return out

def age(col, p, n, zone, ed):
    """An old wreck: the paint faded and dusty, rust come through over most of it, the markings ghosts."""
    cnt = col.shape[0]
    grey = col.mean(1, keepdims=True)
    out = col * 0.7 + grey * 0.3
    out = mix(out, np.tile(DUST, (cnt, 1)), np.full(cnt, 0.22, np.float32) + np.clip(n[:, 2], 0, 1) * 0.2)
    rc = mix(np.tile(C(0.40, 0.19, 0.08), (cnt, 1)), np.tile(C(0.20, 0.10, 0.05), (cnt, 1)), fbm(p, 1 / 5.0, 123, 2))
    rust = smooth(0.46, 0.66, fbm(p, 1 / 13.0, 121, 4)) * 0.85
    streak = fbm(p * np.array([1.0, 1.0, 0.06], np.float32), 0.5, 125, 3)
    rust = np.maximum(rust, smooth(0.50, 0.68, streak) * (1 - np.abs(n[:, 2])) * 0.8)
    rust = np.maximum(rust, (ed <= 2) * 0.7)
    out = mix(out, rc, rust)
    out[zone == "wheel"] = out[zone == "wheel"] * 0.8
    return out

def paint_track(phase, burnt, perim):
    """The track band: links of pitch about 7 units; `phase` (0, 1, 2) moves them a third of a link (the tread's turning)."""
    H, W = TRACK_H, TRACK_W
    links = int(round(perim / 7.0))
    pitch = perim / links
    yy, xx = np.mgrid[0:H, 0:W].astype(np.float32) + 0.5
    s = xx / W * perim + phase * pitch / 3.0
    f = (s / pitch) % 1.0
    img = np.zeros((H, W, 3), np.float32)
    base = C(0.12, 0.115, 0.11)
    tread = yy < 40
    w = yy / 40.0 * (TRACK_OUT - TRACK_IN)          # across the band
    p = np.stack([s.ravel() / 3, w.ravel() / 3, yy.ravel() * 0], 1).astype(np.float32)
    nz = fbm(p, 1.0, 101, 3).reshape(H, W)
    c = np.tile(base, (H, W, 1)) * (0.85 + 0.3 * nz[..., None])
    # the outer face: a gap between links, a raised grouser bar across each, the end connectors at both edges
    gap = (f < 0.10)
    grouser = (np.abs(f - 0.55) < 0.14)
    ends = (w < 3.2) | (w > (TRACK_OUT - TRACK_IN) - 3.2)
    c[tread & gap] = C(0.03, 0.03, 0.03)
    c[tread & grouser & ~gap] = c[tread & grouser & ~gap] * 1.3 + 0.03
    c[tread & ends & ~gap] = C(0.21, 0.20, 0.19)
    c[tread & ends & (np.abs(f - 0.55) < 0.06)] = C(0.08, 0.08, 0.08)
    # the inner face: the guide horns in the middle
    inner = (yy >= 40) & (yy < 56)
    horn = inner & (np.abs(yy - 48) < 2.6) & (f > 0.25) & (f < 0.75)
    c[inner & (f < 0.08)] = C(0.04, 0.04, 0.04)
    c[horn] = C(0.33, 0.32, 0.30)
    # the side edge
    edge = yy >= 56
    c[edge & ((f < 0.2) | (f > 0.8))] = C(0.06, 0.06, 0.06)
    c[edge & (f >= 0.2) & (f <= 0.8)] = C(0.26, 0.25, 0.23)
    # mud and rust
    mud = (fbm(p, 0.5, 103, 3).reshape(H, W) > 0.52)
    c[mud] = c[mud] * 0.6 + DUST * 0.3
    rust = fbm(p, 0.8, 107, 3).reshape(H, W)
    c = c * (1 - 0.35 * smooth(0.55, 0.7, rust))[..., None] + RUST[None, None] * (0.35 * smooth(0.55, 0.7, rust))[..., None]
    if burnt:
        c = c * 0.5 + RUST_D * 0.5 * smooth(0.4, 0.7, nz)[..., None]
    return np.clip(c, 0, 1)

def edge_distance(OBJ):
    """How many texels each texel is from the edge of its island (1 on the edge, 2 and 3 inside it, 9 farther)."""
    F = OBJ >= 0
    d = np.full(F.shape, 9, np.int32)
    d[~F] = 0
    def near(mask):
        out = np.zeros_like(mask)
        out[1:] |= mask[:-1]; out[:-1] |= mask[1:]; out[:, 1:] |= mask[:, :-1]; out[:, :-1] |= mask[:, 1:]
        return out
    diff = np.zeros(F.shape, bool)
    diff[1:] |= OBJ[1:] != OBJ[:-1]; diff[:-1] |= OBJ[:-1] != OBJ[1:]
    diff[:, 1:] |= OBJ[:, 1:] != OBJ[:, :-1]; diff[:, :-1] |= OBJ[:, :-1] != OBJ[:, 1:]
    d[F & (near(~F) | diff)] = 1
    for k in (2, 3):
        d[F & (d == 9) & near(d == k - 1)] = k
    return d

def bleed(img, filled, steps=8):
    """Spreads the painted texels into the empty ones round each island, so no seam shows the background."""
    img = img.copy(); f = filled.copy()
    for _ in range(steps):
        acc = np.zeros_like(img); cnt = np.zeros(f.shape, np.float32)
        for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1), (1, 1), (-1, -1), (1, -1), (-1, 1)):
            src = np.roll(np.roll(img, dy, 0), dx, 1); fs = np.roll(np.roll(f, dy, 0), dx, 1)
            acc += src * fs[..., None]; cnt += fs
        grow = (~f) & (cnt > 0)
        img[grow] = acc[grow] / cnt[grow][:, None]
        f = f | grow
    img[~f] = img[f].mean(0)
    return img

def write_png(path, img):
    h, w, _ = img.shape
    data = (np.clip(img, 0, 1) * 255 + 0.5).astype(np.uint8)
    raw = b"".join(b"\x00" + data[y].tobytes() for y in range(h))
    def chunk(t, d):
        return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d) & 0xffffffff)
    with open(path, "wb") as fh:
        fh.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))

# ============================================================================================ the rig and the attachments
def rig_json(objs, perim):
    tw = lambda p: [round(v, 3) for v in TURRET_W(p)]
    gw = lambda p: [round(v, 3) for v in GUN_W(p)]
    bones = [
        {"name": "root", "parent": None, "at": [0, 0, 0]},
        {"name": "hull", "parent": "root", "at": list(HULL_PIVOT)},
        {"name": "track_l", "parent": "root", "at": [0, TRACK_Y, ROAD_Z]},
        {"name": "track_r", "parent": "root", "at": [0, -TRACK_Y, ROAD_Z]},
        {"name": "turret", "parent": "hull", "at": list(TURRET_AT)},
        {"name": "gun", "parent": "turret", "at": gw((0, 0, 0))},
    ]
    # attachments, in the order the game asks for them by number (the client knows the first four: cl_entity_t.attachment[4])
    att = [
        {"name": "muzzle", "bone": "gun", "at": gw((197, 0, 0))},
        {"name": "exhaust_l", "bone": "hull", "at": [-166.5, 58.5, 46.8]},
        {"name": "exhaust_r", "bone": "hull", "at": [-166.5, -58.5, 46.8]},
        {"name": "gunner_eye", "bone": "turret", "at": tw((17, -24, 36.5))},
        {"name": "driver_eye", "bone": "hull", "at": [100, 22, 59]},
        {"name": "driver_seat", "bone": "hull", "at": [88, 22, 30]},
        {"name": "gunner_seat", "bone": "turret", "at": tw((-2, -24, -14))},
        {"name": "commander_mg", "bone": "turret", "at": tw((8.5, 29, 45.8))},
    ]
    lo = np.array([np.inf] * 3); hi = -lo
    tris = 0
    for o in objs:
        if "thrown" in o.name: continue
        co = np.array([tuple(v.co) for v in o.data.vertices])
        lo = np.minimum(lo, co.min(0)); hi = np.maximum(hi, co.max(0))
        o.data.calc_loop_triangles()
        tris += len(o.data.loop_triangles)
    return {
        "bones": bones, "attachments": att,
        "parts": {o.name: {"bone": o["bone"], "zone": o["zone"]} for o in objs},
        # what the wreck model leaves off: the antennas, the open hatch's lid and the pintle gun, the tarp, a drum, two skirt panels
        "wreck_drops": [o.name for o in objs if any(k in o.name for k in ("antenna_whip", "hatch_open", "pintle", "tarp", "drum_l", "skirt_l3", "skirt_r4", "lamp_r", "track_r__band"))],
        # what only the wreck has: the thrown track
        "wreck_only": [o.name for o in objs if "thrown" in o.name],
        "size": {"min": [round(v, 2) for v in lo], "max": [round(v, 2) for v in hi]},
        "triangles": tris, "track_perimeter": round(perim, 3),
        "atlas": ATLAS, "track_texture": [TRACK_W, TRACK_H],
    }

# ============================================================================================ main
def main():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    objs, perim = build_objects()
    unwrap(objs)
    rig = rig_json(objs, perim)
    print(f"st_tank: {len(objs)} parts, {rig['triangles']} triangles, {rig['size']}")
    # the paint
    P, N, OBJ = surface_samples(objs, ATLAS, ATLAS, False)
    edge = edge_distance(OBJ)
    filled = OBJ >= 0
    print(f"atlas: {filled.mean() * 100:.1f}% of the texels used")
    for skin in ("neutral", "msr", "ins", "burnt", "rust", "rust_msr", "rust_ins"):
        img = paint_body(skin, P, N, OBJ, objs, edge)
        write_png(os.path.join(WORK, f"paint_{skin}.png"), bleed(img, filled))
    for burnt in (False, True):
        for ph in range(3):
            write_png(os.path.join(WORK, f"track_{'burnt' if burnt else 'std'}_{ph}.png"), paint_track(ph, burnt, perim))
    # the materials the .obj names: the body's atlas and the track band
    mats = {}
    for key in ("st_tank", "st_tank_track"):
        mats[key] = bpy.data.materials.new(key)
    for o in objs:
        o.data.materials.clear()
        o.data.materials.append(mats["st_tank_track" if o["track"] else "st_tank"])
    bpy.ops.object.select_all(action="SELECT")
    obj_path = os.path.join(OUT, "st_tank.obj")
    bpy.ops.wm.obj_export(filepath=obj_path, export_selected_objects=True, export_uv=True, export_normals=True, export_materials=True,
                          export_triangulated_mesh=True, forward_axis="Y", up_axis="Z", apply_modifiers=True, path_mode="STRIP",
                          export_object_groups=False, export_smooth_groups=False)
    # the .mtl names the BMPs SMAK writes next to it (neutral skin, track phase 0)
    with open(os.path.join(OUT, "st_tank.mtl"), "w", newline="\n") as fh:
        fh.write("# st_tank: the body's atlas and the track band; the other skins are st_tank_<skin>.bmp and st_tank_track_<n>.bmp\n")
        fh.write("newmtl st_tank\nKd 1 1 1\nmap_Kd st_tank.bmp\n\nnewmtl st_tank_track\nKd 1 1 1\nmap_Kd st_tank_track.bmp\n")
    with open(os.path.join(OUT, "rig.json"), "w", newline="\n") as fh:
        json.dump(rig, fh, indent=1)
    if BLEND:
        bpy.ops.wm.save_as_mainfile(filepath=os.path.abspath(BLEND))
    print(f"wrote {obj_path}, rig.json, and the paints in {WORK}")

main()

# HAVOC 9 Strategy mode: the shared library of the vehicles' Blender scripts (tank, APC, truck, ...).
#
# A vehicle's script (vehicles/<name>/blender/<name>_build.py) imports this, makes its parts with the shape helpers, and hands
# itself to vehlib.main(vehicle). main() then smooths and unwraps the parts, paints every skin from each texel's place on the model,
# exports <name>.obj/.mtl and rig.json into ../source and the 32-bit paints into ../work, where the SMAK side (lib/vehicle.mjs) reads
# them. Everything is in GoldSrc's axes and units: +x the front, +y the left, +z up, the ground at z 0, a player 72 tall.
#
# What a vehicle module gives main():
#   NAME              "st_tank"
#   ATLAS             the body texture's side (512)
#   build()           makes the parts (vehlib.part ...) and returns a dict of what rig() needs (e.g. the track's length)
#   rig(objs, info)   the rig.json dict: bones, attachments, fx points, parts lost by the wreck (see vehicle.mjs for its keys)
#   markings(pc)      paints what is its own on top of the base paint: team panels, numbers, badges, hazard stripes, grilles
#   NUMBERS           { "neutral": "07", "msr": "1-24", "ins": "2-66" }  (the stencilled unit number per side)
#   SOOT              [((x, y, z), radius, strength)]: soot round exhausts and the like
#   TORN              the zones that tear open when damaged (thin plates: "skirt"); their bottom edges and shell holes become holes
#   IMPACT_SEED       a number: where the shell hits land (the same for every colour)
#   TRACK             None, or { "perimeter": ..., "width": ... } for a tracked vehicle's band texture
#   WRECK_PAINTS      True to paint the wreck's old rusted paints too
#
# The skins (vehicle.mjs puts them in this order): paint = colour + 3 x damage (colour 0 neutral, 1 MSR, 2 Insurrection; damage 0
# whole, 1 damaged, 2 heavily damaged), paint 9 burnt; a tracked vehicle's skin = paint + 10 x tread phase (0..2).
import bpy, bmesh, math, json, os, sys, struct, zlib
import numpy as np
from mathutils import Vector
import crew

ARGS = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
def opt(name, default):
    return ARGS[ARGS.index(name) + 1] if name in ARGS else default

# ============================================================================================ vector helpers and building blocks (bmesh)
def add(a, b): return tuple(x + y for x, y in zip(a, b))
def sub(a, b): return tuple(x - y for x, y in zip(a, b))
def mul(a, s): return tuple(x * s for x in a)
def norm(a):
    l = math.sqrt(sum(x * x for x in a)) or 1.0
    return tuple(x / l for x in a)
def cross(a, b): return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])
def dot(a, b): return sum(x * y for x, y in zip(a, b))

# ============================================================================================ building blocks (bmesh)
PARTS = []   # { name, bone, zone, bm, bevel, track, smooth, crease }

def part(bone, name, zone, bevel=0.0, smooth=True, crease=38):
    """`crease`: faces meeting at more than this many degrees keep a hard edge (a round tube of few sides wants more)."""
    p = {"name": f"{bone}__{name}", "bone": bone, "zone": zone, "bm": bmesh.new(), "bevel": bevel, "track": False, "smooth": smooth,
         "crease": crease}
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

def box(p, x0, x1, y0, y1, z0, z1, xf=lambda q: q, bottom=True, top=True):
    """A box (each corner through xf); `bottom`/`top` False leave that face off (one nobody sees: a crate's on the bed)."""
    ring = lambda z: [xf((x0, y0, z)), xf((x1, y0, z)), xf((x1, y1, z)), xf((x0, y1, z))]
    loft(p, [ring(z0), ring(z1)], cap0=bottom, cap1=top)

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

def spade_grips(bone, name, back, forward, reach=3.4, spread=3.2, length=6.0, radius=0.9):
    """A machine gun's two spade grips: `back` the middle of the gun's back face, `forward` the way the gun points (level). Upright
    handles `reach` behind the back and `spread` to each side, on a yoke; lib/crew.py says the same places to the game's code."""
    f = norm(forward)
    left = (-f[1], f[0], 0.0)
    at = lambda a, b, z=0.0: add(back, add(mul(f, a), add(mul(left, b), (0.0, 0.0, z))))
    p = part(bone, name, "mg", smooth=False)
    e = spread + 0.6
    prism(p, [at(0.3, -e, -0.8), at(0.3, e, -0.8), at(0.3, e, 0.8), at(0.3, -e, 0.8)], mul(f, -0.9))
    for s in (1, -1):
        lathe(p, at(-0.4, s * spread), mul(f, -1), [(0, 0.75), (reach - 0.8, 0.75)], n=4, phase=math.pi / 4, cap0=False, cap1=False)
        lathe(p, at(-reach, s * spread, -length / 2), (0, 0, 1), [(0, radius * 0.75), (0.7, radius), (length - 0.7, radius), (length, radius * 0.75)], n=6)
    return p

def ring_sight(bone, name, foot, forward, height, radius=3.4, thick=0.7):
    """The sight a machine gunner looks through: a ring `radius` wide on a post, its middle `height` over `foot` (on the gun's top)."""
    f = norm(forward)
    p = part(bone, name, "mg", smooth=False)
    lathe(p, foot, (0, 0, 1), [(0, 0.7), (height - radius + 0.2, 0.55)], n=4, phase=math.pi / 4)
    c = add(foot, (0, 0, height))
    lathe(p, add(c, mul(f, -thick / 2)), f, [(0, radius - 0.75), (0, radius), (thick, radius), (thick, radius - 0.75), (0, radius - 0.75)], n=10, cap0=False, cap1=False)
    return p

def finish(p):
    bm = p["bm"]
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=0.01)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    if p["bevel"] > 0:
        bmesh.ops.bevel(bm, geom=[e for e in bm.edges if e.is_manifold], offset=p["bevel"], offset_type="OFFSET", segments=1, profile=0.5,
                        affect="EDGES", clamp_overlap=True)
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)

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


def quad(p, pts):
    """One face of these corners (in order)."""
    bm = p["bm"]
    bm.faces.new([bm.verts.new(q) for q in pts])

# ============================================================================================ objects and UVs
def build_objects():
    """Every part made so far as a Blender object, smoothed (faces under its crease, 38 degrees unless told, share normals), named
    <bone>__<part>."""
    coll = bpy.context.scene.collection
    objs = []
    for p in PARTS:
        finish(p)
        me = bpy.data.meshes.new(p["name"])
        for f in p["bm"].faces:
            f.smooth = p["smooth"]
        if p["smooth"]:
            for e in p["bm"].edges:
                e.smooth = not (e.is_manifold and e.calc_face_angle(0) > math.radians(p.get("crease", 38)))
        p["bm"].to_mesh(me)
        p["bm"].free()
        ob = bpy.data.objects.new(p["name"], me)
        ob["bone"], ob["zone"], ob["track"] = p["bone"], p["zone"], p["track"]
        coll.objects.link(ob)
        objs.append(ob)
    PARTS.clear()
    return objs

def unwrap(objs, angle=50):
    atlas = [o for o in objs if not o["track"]]
    bpy.ops.object.select_all(action="DESELECT")
    for o in atlas:
        if not o.data.uv_layers: o.data.uv_layers.new(name="UVMap")
        o.select_set(True)
    bpy.context.view_layer.objects.active = atlas[0]
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.smart_project(angle_limit=math.radians(angle), island_margin=0.004, area_weight=0.0, correct_aspect=True, scale_to_bounds=False)
    bpy.ops.uv.pack_islands(rotate=True, margin=0.0035, shape_method="CONCAVE")
    bpy.ops.object.mode_set(mode="OBJECT")

# ============================================================================================ rasterising the UV layout
def surface_samples(objs, width, height, want_track):
    """For each texel a triangle covers: the world point, the face normal, the object it is on."""
    P = np.zeros((height, width, 3), np.float32)
    N = np.zeros((height, width, 3), np.float32)
    OBJ = np.full((height, width), -1, np.int32)
    thin = []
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
            if not inside.any():
                thin.append((uv, co, nrm, oi))
                continue
            pts = w0[..., None] * co[0] + w1[..., None] * co[1] + w2[..., None] * co[2]
            sl = (slice(y0, y1 + 1), slice(x0, x1 + 1))
            P[sl][inside] = pts[inside]
            N[sl][inside] = nrm
            OBJ[sl][inside] = oi
            thin.append((uv, co, nrm, oi)) if abs(den) < 1.6 * max(math.dist(a, b), math.dist(b, c), math.dist(c, a)) else None
    # a sliver (an antenna's side) may lie between the texels' middles and own none: it would then show its neighbour's paint. Give it
    # the texels it runs through that nobody has
    for uv, co, nrm, oi in thin:
        steps = int(max(math.dist(uv[i], uv[i - 1]) for i in range(3)) * 2) + 2
        for i in range(steps + 1):
            for j in range(steps + 1 - i):
                w = (i / steps, j / steps, 1 - (i + j) / steps)
                x, y = (int(math.floor(sum(w[k] * uv[k][ax] for k in range(3)))) for ax in (0, 1))
                if 0 <= x < width and 0 <= y < height and OBJ[y, x] < 0:
                    P[y, x] = sum(w[k] * co[k] for k in range(3)); N[y, x] = nrm; OBJ[y, x] = oi
    return P, N, OBJ

# ============================================================================================ noise, letters, badges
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

# ============================================================================================ the atlas's island edges and bleeding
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

# ============================================================================================ tracks
def track_outline(sprocket, idler, road_x, road_z, road_r, t, keep=18):
    """A track's band in (x, z): the outer line round the sprocket, the idler and under the road wheels, and the inner line t in."""
    pts = []
    for (cx, cz, r) in (sprocket, idler):
        for k in range(48):
            a = 2 * math.pi * k / 48
            pts.append((cx + (r + t) * math.cos(a), cz + (r + t) * math.sin(a)))
    for x in road_x:
        pts.append((x, road_z - road_r - t))
    outer = simplify(convex_hull([(round(x, 3), round(z, 3)) for x, z in pts]), keep)
    area = sum(outer[i - 1][0] * outer[i][1] - outer[i][0] * outer[i - 1][1] for i in range(len(outer)))
    if area < 0: outer.reverse()
    inner = []
    n = len(outer)
    for i in range(n):
        a, b, c = outer[i - 1], outer[i], outer[(i + 1) % n]
        e1 = norm((b[0] - a[0], b[1] - a[1], 0)); e2 = norm((c[0] - b[0], c[1] - b[1], 0))
        n1 = (-e1[1], e1[0]); n2 = (-e2[1], e2[0])
        m = norm((n1[0] + n2[0], n1[1] + n2[1], 0))
        d = t / max(0.3, m[0] * n1[0] + m[1] * n1[1])
        inner.append((b[0] + m[0] * d, b[1] + m[1] * d))
    return outer, inner

# the band texture's rows (from the top, of 64): the tread across the width, the inner face, the sides
TRACK_ROWS = {"tread": (0.0, 40 / 64), "inner": (40 / 64, 56 / 64), "side": (56 / 64, 63 / 64)}

def track_band(bone, name, outer, inner, y_in, y_out):
    """The closed band between two y planes (signed: the right track's are negative). Returns its length (the texture's u)."""
    tr = part(bone, name, "track", smooth=False)
    tr["track"] = True
    bm = tr["bm"]
    uv = bm.loops.layers.uv.new("UVMap")
    n = len(outer)
    s = [0.0]
    for i in range(n):
        s.append(s[-1] + math.dist(outer[i], outer[(i + 1) % n]))
    perim = s[-1]
    O_in = [bm.verts.new((x, y_in, z)) for x, z in outer]
    O_out = [bm.verts.new((x, y_out, z)) for x, z in outer]
    I_in = [bm.verts.new((x, y_in, z)) for x, z in inner]
    I_out = [bm.verts.new((x, y_out, z)) for x, z in inner]
    def put(face, coords):
        for loop, (u, v) in zip(face.loops, coords):
            loop[uv].uv = (u, 1.0 - v)
    T, I, S = TRACK_ROWS["tread"], TRACK_ROWS["inner"], TRACK_ROWS["side"]
    for i in range(n):
        j = (i + 1) % n
        u0, u1 = s[i] / perim, s[i + 1] / perim
        put(bm.faces.new((O_in[i], O_in[j], O_out[j], O_out[i])), [(u0, T[0]), (u1, T[0]), (u1, T[1]), (u0, T[1])])
        put(bm.faces.new((I_in[i], I_out[i], I_out[j], I_in[j])), [(u0, I[0]), (u0, I[1]), (u1, I[1]), (u1, I[0])])
        put(bm.faces.new((O_out[i], O_out[j], I_out[j], I_out[i])), [(u0, S[0]), (u1, S[0]), (u1, S[1]), (u0, S[1])])
        put(bm.faces.new((O_in[i], I_in[i], I_in[j], O_in[j])), [(u0, S[0]), (u0, S[1]), (u1, S[1]), (u1, S[0])])
    return perim

def thrown_track(bone, name, path, width, t, u_span=0.42):
    """A broken band lying flat along a path [(x, y)] on the ground, its inner face (the guide horns) up."""
    tt = part(bone, name, "track", smooth=False)
    tt["track"] = True
    bm = tt["bm"]
    uv = bm.loops.layers.uv.new("UVMap")
    def put(face, coords):
        for loop, (u, v) in zip(face.loops, coords):
            loop[uv].uv = (u, 1.0 - v)
    n = len(path) - 1
    ring = []
    for k, (x, y) in enumerate(path):
        a = path[min(k + 1, n)]; b = path[max(k - 1, 0)]
        d = norm((a[0] - b[0], a[1] - b[1], 0)); side = (-d[1], d[0])
        z = 0.4 + 1.2 * math.sin(k * 1.7) ** 2
        ring.append([bm.verts.new((x + side[0] * w, y + side[1] * w, z + dz)) for w in (-width / 2, width / 2) for dz in (0, t)])
    s = [0.0]
    for k in range(n):
        s.append(s[-1] + math.dist(path[k], path[k + 1]))
    T, I, S = TRACK_ROWS["tread"], TRACK_ROWS["inner"], TRACK_ROWS["side"]
    for k in range(n):
        u0, u1 = s[k] / s[-1] * u_span, s[k + 1] / s[-1] * u_span
        A, B = ring[k], ring[k + 1]
        put(bm.faces.new((A[1], A[3], B[3], B[1])), [(u0, I[0]), (u0, I[1]), (u1, I[1]), (u1, I[0])])
        put(bm.faces.new((A[0], B[0], B[2], A[2])), [(u0, T[0]), (u1, T[0]), (u1, T[1]), (u0, T[1])])
        put(bm.faces.new((A[0], A[1], B[1], B[0])), [(u0, S[0]), (u0, S[1]), (u1, S[1]), (u1, S[0])])
        put(bm.faces.new((A[2], B[2], B[3], A[3])), [(u0, S[0]), (u1, S[0]), (u1, S[1]), (u0, S[1])])
    for A, flip in ((ring[0], True), (ring[-1], False)):
        put(bm.faces.new((A[0], A[2], A[3], A[1]) if flip else (A[1], A[3], A[2], A[0])), [(0, S[0]), (0.01, S[0]), (0.01, S[1]), (0, S[1])])

# ============================================================================================ the looks
# base paint, its camouflage colour, the team panels' colour, the stencil and badge colour; the badge
LOOKS = {
    "neutral": dict(base=C(0.25, 0.26, 0.18), camo=C(0.31, 0.31, 0.29), panel=C(0.43, 0.42, 0.37), mark=C(0.86, 0.84, 0.76), team=None),
    "msr":     dict(base=C(0.23, 0.26, 0.29), camo=C(0.18, 0.20, 0.23), panel=C(0.20, 0.36, 0.58), mark=C(0.90, 0.92, 0.94), team="msr"),
    "ins":     dict(base=C(0.29, 0.22, 0.18), camo=C(0.21, 0.17, 0.15), panel=C(0.58, 0.15, 0.09), mark=C(0.93, 0.88, 0.80), team="ins"),
}
COLOURS = ("neutral", "msr", "ins")
HAZ_Y, HAZ_K = C(0.78, 0.60, 0.10), C(0.07, 0.07, 0.06)
RUST, RUST_D = C(0.42, 0.20, 0.08), C(0.22, 0.10, 0.05)
SOOT = C(0.05, 0.045, 0.04)
WEAR = C(0.56, 0.54, 0.50)
BARE = C(0.50, 0.49, 0.46)
DUST = C(0.46, 0.40, 0.31)
STEEL = C(0.34, 0.33, 0.31)
RUBBER = C(0.10, 0.10, 0.10)
HOT, HOT_RIM = C(1.0, 0.62, 0.18), C(0.72, 0.18, 0.05)
# the zones that wear the base paint (the rest have their own colour below or from the vehicle's markings)
PAINTED = {"hull", "tub", "deck", "collar", "skirt", "turret", "box", "mantlet", "barrel", "hatch", "cupola", "wheel", "lamp", "sight",
           "drum", "smoke", "body", "cab", "bed", "door", "ramp", "fender", "panel", "roof", "hub", "frame"}
ZONE_COLOUR = {"scrap": STEEL, "exhaust": C(0.20, 0.17, 0.14), "mg": C(0.15, 0.15, 0.15), "antenna": C(0.15, 0.15, 0.15),
               "rack": C(0.15, 0.15, 0.15), "tarp": C(0.33, 0.31, 0.22), "links": C(0.19, 0.18, 0.17), "tyre": RUBBER,
               "glass": C(0.08, 0.11, 0.13), "chassis": C(0.13, 0.12, 0.11), "crate": C(0.36, 0.30, 0.20), "grille": C(0.08, 0.08, 0.08)}
# the zones of people, not metal (an open vehicle's crew figures, painted by the vehicle's markings): no rust or scorching, untouched
# by the damage states; in the burnt and aged paints they are holes (nobody rides a burnt-out wreck)
CLEAN = {"crew"}
# the zones the edge wear shows on
WORN = {"hull", "tub", "deck", "skirt", "turret", "box", "mantlet", "hatch", "cupola", "barrel", "drum", "sight", "lamp", "body", "cab",
        "bed", "door", "ramp", "fender", "panel", "roof"}

# ============================================================================================ the atlas's texels
class Surface:
    """Every texel of the body's atlas that a triangle covers: where it is on the model (at rest), its face's normal, its object."""
    def __init__(self, objs, size):
        P, N, OBJ = surface_samples(objs, size, size, False)
        self.size, self.objs = size, objs
        self.filled = OBJ >= 0
        edge = edge_distance(OBJ)
        m = self.filled
        self.p = P[m].astype(np.float32)
        self.n = N[m]
        self.oi = OBJ[m]
        self.ed = edge[m]
        self.zone = np.array([o["zone"] for o in objs])[self.oi]
        self.bone = np.array([o["bone"] for o in objs])[self.oi]
        self.name = np.array([o.name for o in objs])[self.oi]
        self.cnt = len(self.p)
        # each texel's object's box, for coordinates of its own (a wheel's middle, a plate's bottom edge)
        lo = np.zeros((len(objs), 3), np.float32); hi = np.zeros((len(objs), 3), np.float32)
        for i, o in enumerate(objs):
            co = np.array([tuple(v.co) for v in o.data.vertices], np.float32)
            lo[i], hi[i] = co.min(0), co.max(0)
        self.lo, self.hi = lo[self.oi], hi[self.oi]
        # a texel's width on the model, in units (the atlas has one scale for all)
        same = (OBJ[:, 1:] >= 0) & (OBJ[:, 1:] == OBJ[:, :-1])
        self.texel = float(np.median(np.linalg.norm(P[:, 1:][same] - P[:, :-1][same], axis=1)))

    def rgba(self, col, hole):
        H = W = self.size
        img = np.zeros((H, W, 3), np.float32)
        img[self.filled] = np.clip(col, 0, 1)
        img = bleed(img, self.filled)
        a = np.ones((H, W), np.float32)
        if hole is not None and hole.any():
            alpha = np.ones(self.cnt, np.float32); alpha[hole] = 0
            a[self.filled] = alpha
        return np.concatenate([img, a[..., None]], 2)

class Paint:
    """One skin being painted: the surface's arrays, the colour `col` (one row a texel), `hole` (the texels torn away), the look."""
    def __init__(self, s, look, number):
        self.s, self.look, self.number = s, look, number
        self.p, self.n, self.zone, self.oi, self.ed, self.cnt = s.p, s.n, s.zone, s.oi, s.ed, s.cnt
        self.col = np.zeros((s.cnt, 3), np.float32)
        self.hole = np.zeros(s.cnt, bool)
        self.side = np.abs(self.n[:, 1]) > 0.55
        self.top = self.n[:, 2] > 0.8
    def z(self, *zones):
        return np.isin(self.zone, zones)
    def put(self, mask, colour, amount=1.0):
        if mask.any():
            self.col[mask] = mix(self.col[mask], np.tile(colour, (int(mask.sum()), 1)), np.full(int(mask.sum()), amount, np.float32))
    def panel(self, mask):
        self.put(mask, self.look["panel"], 0.92)
    def mark(self, mask):
        self.put(mask, self.look["mark"], 0.9)
    def stripes(self, mask, u, width=5.0):
        k = (np.floor(u / width).astype(int) % 2) == 0
        self.col[mask & k] = HAZ_Y
        self.col[mask & ~k] = HAZ_K
    def drawn(self, mask, a, b, shape):
        """Paints a mark whose strokes may be about a texel wide: each texel gets the share of it that the shape covers, so that no
        stroke falls between the texels' middles."""
        i = np.flatnonzero(mask)
        if not len(i): return
        t = self.s.texel
        cover = sum(shape(a[i] + dx * t, b[i] + dy * t).astype(np.float32) for dx in (-0.4, -0.2, 0, 0.2, 0.4) for dy in (-0.4, -0.2, 0, 0.2, 0.4)) / 25
        self.col[i] = mix(self.col[i], np.tile(self.look["mark"], (len(i), 1)), 0.9 * np.clip((cover - 0.12) / 0.6, 0, 1))
    def text(self, mask, a, b, height, text=None):
        self.drawn(mask, a, b, lambda u, v: text_mask(u, v, text or self.number, height))
    def badge(self, mask, a, b, r):
        if self.look["team"]:
            self.drawn(mask, a, b, lambda u, v: emblem(u, v, self.look["team"], r))

def base_paint(pc):
    s = pc.s
    camo = fbm(pc.p, 1 / 64.0, 3, 3)
    pc.col[:] = mix(np.tile(pc.look["base"], (pc.cnt, 1)), np.tile(pc.look["camo"], (pc.cnt, 1)), smooth(0.50, 0.56, camo))
    for zone, colour in ZONE_COLOUR.items():
        pc.col[pc.zone == zone] = colour
    drum = pc.zone == "drum"
    if drum.any():
        pc.col[drum] = mix(np.tile(C(0.20, 0.27, 0.16), (drum.sum(), 1)), np.tile(C(0.52, 0.12, 0.08), (drum.sum(), 1)), (pc.oi[drum] % 2).astype(np.float32))

def details(pc):
    """What every vehicle's parts have: wheels with tyres and bolted hubs, glass, lamp lenses, tarp straps, scrap plates' old
    paint and welds."""
    p, n = pc.p, pc.n
    wheel = pc.zone == "wheel"
    if wheel.any():
        c = (pc.s.lo + pc.s.hi) / 2
        rad = (pc.s.hi[:, 2] - pc.s.lo[:, 2]) / 2
        r = np.sqrt((p[:, 0] - c[:, 0]) ** 2 + (p[:, 2] - c[:, 2]) ** 2)
        ang = np.arctan2(p[:, 2] - c[:, 2], p[:, 0] - c[:, 0])
        tyre = wheel & (np.abs(n[:, 1]) < 0.5)
        pc.col[tyre] = RUBBER
        face = wheel & ~tyre
        pc.col[face] = pc.col[face] * 0.85
        pc.col[face & (r > rad * 0.86)] = RUBBER * 1.4
        hub = face & (r < rad * 0.34)
        pc.col[hub] = pc.col[hub] * 0.7
        bolt = face & (np.abs(r - rad * 0.46) < 0.8) & (np.abs(((ang / (2 * np.pi) * 8) % 1.0) - 0.5) < 0.14)
        pc.col[bolt] = pc.col[bolt] * 0.5 + 0.1
    tyre = pc.zone == "tyre"
    if tyre.any():
        # a rubber tyre (a wheel's object on its own): tread blocks round its face, a lighter bead ring on its side
        c = (pc.s.lo + pc.s.hi) / 2
        rad = (pc.s.hi[:, 2] - pc.s.lo[:, 2]) / 2
        r = np.sqrt((p[:, 0] - c[:, 0]) ** 2 + (p[:, 2] - c[:, 2]) ** 2)
        ang = np.arctan2(p[:, 2] - c[:, 2], p[:, 0] - c[:, 0])
        face = tyre & (np.abs(n[:, 1]) < 0.5)
        groove = face & ((((ang / (2 * np.pi)) * 28 + (np.abs(p[:, 1] - c[:, 1]) > 3) * 0.5) % 1.0) < 0.3)
        pc.col[groove] = RUBBER * 0.45
        bead = tyre & ~face & (np.abs(r - rad * 0.8) < 0.7)
        pc.col[bead] = RUBBER * 1.8
    glass = pc.z("sight") & ((n[:, 0] > 0.5) | ((n[:, 0] > 0.2) & (n[:, 2] > 0.2)))
    pc.col[glass] = C(0.10, 0.16, 0.20) + 0.12 * (fbm(p, 0.5, 8, 2)[glass, None] > 0.6)
    lens = pc.z("lamp") & (n[:, 0] > 0.6)
    pc.col[lens] = C(0.78, 0.75, 0.55)
    tarp = pc.z("tarp") & (np.abs(((p[:, 1] + 44) / 29.0) % 1.0 - 0.5) > 0.46)
    pc.col[tarp] = C(0.12, 0.10, 0.08)
    scrap = pc.zone == "scrap"
    if scrap.any():
        olds = [C(0.55, 0.47, 0.20), C(0.48, 0.50, 0.46), C(0.26, 0.33, 0.20), C(0.45, 0.18, 0.12)]
        for i in np.unique(pc.oi[scrap]):
            sel = pc.oi == i
            old = fbm(p[sel], 1 / 9.0, 40 + int(i), 3) > 0.5
            cc = pc.col[sel]
            cc[old] = olds[int(i) % len(olds)] * 0.95
            pc.col[sel] = cc
        weld = scrap & (pc.ed <= 2)
        pc.col[weld] = C(0.18, 0.14, 0.11) + 0.08 * fbm(p, 0.9, 12, 2)[weld, None]

def weather(pc, soot_points, burnt):
    """Rust spots and streaks, dust low down and on the roofs, soot round the exhausts and in a few scorch blotches, light edge
    wear and chips."""
    p, n, cnt = pc.p, pc.n, pc.cnt
    weatherable = ~pc.z("track")
    scrap = pc.zone == "scrap"
    rust_n = fbm(p, 1 / 14.0, 21, 4)
    rust_amt = smooth(0.66, 0.75, rust_n) * (0.6 if not burnt else 1.0)
    rust_amt[scrap] = np.maximum(rust_amt[scrap], smooth(0.45, 0.62, rust_n[scrap]))
    streak = fbm(p * np.array([1.0, 1.0, 0.07], np.float32), 0.55, 33, 3)
    vert = 1 - np.abs(n[:, 2])
    rust_amt = np.maximum(rust_amt, smooth(0.64, 0.76, streak) * vert * 0.55)
    clean = np.isin(pc.zone, list(CLEAN))
    rust_amt[clean] = 0
    rc = mix(np.tile(RUST, (cnt, 1)), np.tile(RUST_D, (cnt, 1)), fbm(p, 1 / 4.0, 5, 2))
    pc.col = mix(pc.col, rc, rust_amt * weatherable)
    dust = smooth(30, 4, p[:, 2]) * 0.35 + np.clip(n[:, 2], 0, 1) * 0.10 * smooth(0.4, 0.7, fbm(p, 1 / 20.0, 44, 3))
    pc.col = mix(pc.col, np.tile(DUST, (cnt, 1)), dust * weatherable)
    soot = np.zeros(cnt, np.float32)
    for (c, radius, strength) in soot_points:
        d = np.sqrt(((p - np.array(c, np.float32)) ** 2).sum(1))
        soot = np.maximum(soot, smooth(radius, radius * 0.15, d) * strength)
    soot = np.maximum(soot, getattr(pc, "extra_soot", np.zeros(cnt, np.float32)))
    scorch = smooth(0.71, 0.79, fbm(p, 1 / 26.0, 61, 4)) * 0.7
    soot = np.maximum(soot, scorch * ~pc.z("wheel"))
    soot[clean] = 0
    pc.col = mix(pc.col, np.tile(SOOT, (cnt, 1)), soot * weatherable)
    wear = (pc.ed == 1) * smooth(0.50, 0.64, fbm(p, 1 / 3.0, 71, 2)) * 0.6
    wear *= np.isin(pc.zone, list(WORN))
    pc.col = mix(pc.col, np.tile(WEAR, (cnt, 1)), wear)
    chips = (fbm(p, 1 / 1.6, 83, 2) > 0.80) & np.isin(pc.zone, list(PAINTED))
    pc.col[chips] = pc.col[chips] * 0.7 + WEAR * 0.3

# ============================================================================================ damage
def impacts(s, seed, zones, count):
    """Where shells and bullets struck: `count` texels picked at random (by area) on the given zones, each with its normal and a
    size. The same seed gives the same list, so a heavier state's hits are the lighter one's and more."""
    rng = np.random.default_rng(seed)
    pool = np.nonzero(np.isin(s.zone, zones))[0]
    pick = rng.choice(pool, size=count, replace=False)
    return [(s.p[i].copy(), s.n[i].copy(), float(rng.uniform(3.5, 8.5)), bool(rng.uniform() < 0.3)) for i in pick]

def damage(pc, level, hits, torn):
    """The damaged (1) and heavily damaged (2) states: dents with bare metal round them, scorched panels and soot streaks up from each
    hit, torn edges and shell holes in the thin plates (`torn` zones: real holes, a masked texture), exposed metal; at 2, far more
    of each, paint burnt away, and hot spots glowing at the newest hits."""
    if level <= 0: return
    p, n, cnt = pc.p, pc.n, pc.cnt
    k = 1.0 if level == 1 else 1.6
    # scorched panels and exposed metal, broad
    sc = smooth(0.62 if level == 1 else 0.57, 0.72 if level == 1 else 0.67, fbm(p, 1 / 30.0, 141, 4))
    pc.col = mix(pc.col, np.tile(SOOT, (cnt, 1)), sc * (0.5 if level == 1 else 0.65) * ~pc.z("track"))
    # exposed metal in a few broad scrapes, not a speckle
    bare = smooth(0.70 if level == 1 else 0.64, 0.76 if level == 1 else 0.70, fbm(p, 1 / 11.0, 143, 3)) * np.isin(pc.zone, list(PAINTED))
    pc.col = mix(pc.col, np.tile(BARE * 0.82, (cnt, 1)), bare * 0.6)
    if level == 2:
        gone = smooth(0.61, 0.70, fbm(p, 1 / 22.0, 145, 4)) * np.isin(pc.zone, list(PAINTED))
        char = mix(np.tile(C(0.07, 0.06, 0.055), (cnt, 1)), np.tile(C(0.28, 0.13, 0.06), (cnt, 1)), fbm(p, 1 / 6.0, 147, 3))
        pc.col = mix(pc.col, char, gone * 0.8)
    # the hits
    tear = np.isin(pc.zone, torn)
    for j, (c, nn, r, hot) in enumerate(hits):
        d = np.sqrt(((p - c) ** 2).sum(1))
        near = d < r * 3.0
        if not near.any(): continue
        facing = (n @ nn) > 0.3
        # soot round it, and streaks rising up the vertical faces above it
        pc.col[near] = mix(pc.col[near], np.tile(SOOT, (int(near.sum()), 1)), smooth(r * 2.4, r * 0.6, d[near]) * 0.65)
        up = p[:, 2] - c[2]
        across = np.sqrt((p[:, 0] - c[0]) ** 2 + (p[:, 1] - c[1]) ** 2)
        streak = (up > 0) & (up < 28 * k) & (across < r * (0.5 + up / 30.0)) & (np.abs(n[:, 2]) < 0.5)
        if streak.any():
            amt = (1 - up[streak] / (28 * k)) * smooth(0.3, 0.6, fbm(p[streak] * np.array([1, 1, 0.15], np.float32), 0.4, 150 + j, 2)) * 0.6
            pc.col[streak] = mix(pc.col[streak], np.tile(SOOT, (int(streak.sum()), 1)), amt)
        # the dent: lit below its middle, shadowed above it; bare scraped metal in a ring
        dent = facing & (d < r)
        if dent.any():
            shade = 1 - 0.35 * np.clip((p[dent, 2] - c[2]) / r, -1, 1) * (1 - d[dent] / r)
            pc.col[dent] *= shade[:, None]
        ring = facing & (d > 0.45 * r) & (d < 0.9 * r) & (fbm(p, 0.7, 160 + j, 2) > 0.42)
        pc.col[ring] = mix(pc.col[ring], np.tile(BARE, (int(ring.sum()), 1)), np.full(int(ring.sum()), 0.7, np.float32))
        crater = facing & (d < 0.45 * r)
        pc.col[crater] = C(0.05, 0.045, 0.04)
        rim = facing & (d >= 0.35 * r) & (d < 0.5 * r)
        pc.col[rim] = C(0.62, 0.60, 0.55)
        # through a thin plate it is a hole
        pc.hole |= tear & (d < 0.42 * r)
        if level == 2 and hot:
            core = d < 0.32 * r
            pc.col[core] = HOT
            glow = (d >= 0.32 * r) & (d < 0.75 * r)
            pc.col[glow] = mix(pc.col[glow], np.tile(HOT_RIM, (int(glow.sum()), 1)), smooth(0.75 * r, 0.32 * r, d[glow]))
    # torn bottom edges of the thin plates: ragged, deeper where the noise says, more at 2
    if tear.any():
        h = p[:, 2] - pc.s.lo[:, 2]
        span = pc.s.hi[:, 2] - pc.s.lo[:, 2]
        jag = fbm(np.stack([p[:, 0] * 0.35, p[:, 1] * 0.05, np.zeros(cnt, np.float32)], 1), 1.0, 170, 3)
        reach = np.clip((jag - (0.55 if level == 1 else 0.42)) * (2.2 if level == 1 else 2.6), 0, 1) * span * (0.45 if level == 1 else 0.75)
        torn_away = tear & (h < reach)
        pc.hole |= torn_away
        lip = tear & ~torn_away & (h < reach + 1.6) & (reach > 0)
        pc.col[lip] = mix(pc.col[lip], np.tile(BARE, (int(lip.sum()), 1)), np.full(int(lip.sum()), 0.8, np.float32))

def burn(pc):
    """Burnt out: the paint gone to black and rust, ash on the roofs, the team colour gone, a heat tint by the middle."""
    p, n, cnt = pc.p, pc.n, pc.cnt
    char = mix(np.tile(C(0.06, 0.055, 0.05), (cnt, 1)), np.tile(C(0.24, 0.12, 0.06), (cnt, 1)), smooth(0.52, 0.80, fbm(p, 1 / 16.0, 91, 4)) * 0.85)
    keep = smooth(0.70, 0.80, fbm(p, 1 / 18.0, 93, 3)) * 0.45
    out = mix(char, pc.col * 0.6, keep)
    ash = np.clip(n[:, 2], 0, 1) * smooth(0.45, 0.65, fbm(p, 1 / 12.0, 95, 3)) * 0.45 + 0.08
    out = mix(out, np.tile(C(0.42, 0.40, 0.37), (cnt, 1)), ash)
    out = mix(out, np.tile(C(0.30, 0.15, 0.07), (cnt, 1)), (pc.ed == 1) * 0.35)
    out[pc.zone == "wheel"] *= 0.6
    pc.col = out

def age(pc):
    """An old wreck: the paint faded and dusty, rust come through over most of it, the markings ghosts."""
    p, n, cnt = pc.p, pc.n, pc.cnt
    grey = pc.col.mean(1, keepdims=True)
    out = pc.col * 0.7 + grey * 0.3
    out = mix(out, np.tile(DUST, (cnt, 1)), np.full(cnt, 0.22, np.float32) + np.clip(n[:, 2], 0, 1) * 0.2)
    rc = mix(np.tile(C(0.40, 0.19, 0.08), (cnt, 1)), np.tile(C(0.20, 0.10, 0.05), (cnt, 1)), fbm(p, 1 / 5.0, 123, 2))
    rust = smooth(0.46, 0.66, fbm(p, 1 / 13.0, 121, 4)) * 0.85
    streak = fbm(p * np.array([1.0, 1.0, 0.06], np.float32), 0.5, 125, 3)
    rust = np.maximum(rust, smooth(0.50, 0.68, streak) * (1 - np.abs(n[:, 2])) * 0.8)
    rust = np.maximum(rust, (pc.ed <= 2) * 0.7)
    out = mix(out, rc, rust)
    out[pc.zone == "wheel"] *= 0.8
    pc.col = out

def paint(s, v, colour, level=0, final=None):
    """One skin: `colour` neutral, msr or ins; `level` 0 whole, 1 damaged, 2 heavily damaged; `final` None, "burnt" or "aged"."""
    pc = Paint(s, LOOKS[colour], v.NUMBERS[colour])
    base_paint(pc)
    v.markings(pc)
    details(pc)
    weather(pc, v.SOOT, final == "burnt")
    hits = impacts(s, v.IMPACT_SEED, v.IMPACT_ZONES, 36)
    crew = np.isin(pc.zone, list(CLEAN))
    if level:
        kept = pc.col[crew].copy()
        damage(pc, level, hits[: 12 if level == 1 else 36], v.TORN)
        if crew.any():
            # the crew as they were, a little dirtier; never torn
            pc.col[crew] = kept * (1 - 0.06 * level)
            pc.hole[crew] = False
    if final and crew.any():
        pc.hole[crew] = True
    if final == "burnt":
        burn(pc)
    elif final == "aged":
        age(pc)
    # an open hatch's floor is the dark inside of the vehicle, in every paint
    inside = pc.zone == "inside"
    pc.col[inside] = C(0.035, 0.035, 0.035); pc.hole[inside] = False
    # a little light from above baked in, so the lower faces read darker in the game's flat model light
    pc.col *= (0.82 + 0.18 * np.clip(pc.n[:, 2] * 0.5 + 0.5, 0, 1))[:, None]
    return s.rgba(pc.col, pc.hole)

def paint_track(phase, burnt, perim, width):
    """The track band (512x64): links of pitch about 7 units; `phase` (0, 1, 2) moves them a third of a link (the tread turning)."""
    H, W = 64, 512
    links = int(round(perim / 7.0))
    pitch = perim / links
    yy, xx = np.mgrid[0:H, 0:W].astype(np.float32) + 0.5
    s = xx / W * perim + phase * pitch / 3.0
    f = (s / pitch) % 1.0
    tread = yy < 40
    w = yy / 40.0 * width
    p = np.stack([s.ravel() / 3, w.ravel() / 3, yy.ravel() * 0], 1).astype(np.float32)
    nz = fbm(p, 1.0, 101, 3).reshape(H, W)
    c = np.tile(C(0.12, 0.115, 0.11), (H, W, 1)) * (0.85 + 0.3 * nz[..., None])
    gap = f < 0.10
    grouser = np.abs(f - 0.55) < 0.14
    ends = (w < 3.2) | (w > width - 3.2)
    c[tread & grouser & ~gap] = c[tread & grouser & ~gap] * 1.3 + 0.03
    c[tread & ends & ~gap] = C(0.21, 0.20, 0.19)
    c[tread & ends & (np.abs(f - 0.55) < 0.06)] = C(0.08, 0.08, 0.08)
    c[tread & gap] = C(0.03, 0.03, 0.03)
    inner = (yy >= 40) & (yy < 56)
    c[inner & (f < 0.08)] = C(0.04, 0.04, 0.04)
    c[inner & (np.abs(yy - 48) < 2.6) & (f > 0.25) & (f < 0.75)] = C(0.33, 0.32, 0.30)
    edge = yy >= 56
    c[edge & ((f < 0.2) | (f > 0.8))] = C(0.06, 0.06, 0.06)
    c[edge & (f >= 0.2) & (f <= 0.8)] = C(0.26, 0.25, 0.23)
    mud = fbm(p, 0.5, 103, 3).reshape(H, W) > 0.52
    c[mud] = c[mud] * 0.6 + DUST * 0.3
    rust = smooth(0.55, 0.7, fbm(p, 0.8, 107, 3).reshape(H, W))
    c = c * (1 - 0.35 * rust)[..., None] + RUST[None, None] * (0.35 * rust)[..., None]
    if burnt:
        c = c * 0.5 + RUST_D * 0.5 * smooth(0.4, 0.7, nz)[..., None]
    return np.concatenate([np.clip(c, 0, 1), np.ones((H, W, 1), np.float32)], 2)

def write_png(path, img):
    """An RGBA picture (floats 0..1) as a 32-bit PNG; alpha 0 is a hole."""
    h, w, ch = img.shape
    data = (np.clip(img, 0, 1) * 255 + 0.5).astype(np.uint8)
    raw = b"".join(b"\x00" + data[y].tobytes() for y in range(h))
    def chunk(t, d):
        return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d) & 0xffffffff)
    with open(path, "wb") as fh:
        fh.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6 if ch == 4 else 2, 0, 0, 0))
                 + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))

# ============================================================================================ measures, export, the whole run
def measure(objs, skip=lambda name: False):
    """The model's box and its triangles (the parts `skip` names left out)."""
    lo = np.array([np.inf] * 3); hi = -lo
    tris = 0
    for o in objs:
        if skip(o.name): continue
        co = np.array([tuple(v.co) for v in o.data.vertices])
        lo = np.minimum(lo, co.min(0)); hi = np.maximum(hi, co.max(0))
        o.data.calc_loop_triangles()
        tris += len(o.data.loop_triangles)
    return {"min": [round(float(v), 2) for v in lo], "max": [round(float(v), 2) for v in hi]}, tris

def main(v, script_dir):
    """Builds, paints and exports the vehicle `v` (a module, see the top of this file) into script_dir/../source and ../work."""
    out = os.path.abspath(opt("--out", os.path.join(script_dir, "..", "source")))
    work = os.path.abspath(opt("--work", os.path.join(script_dir, "..", "work")))
    os.makedirs(out, exist_ok=True); os.makedirs(work, exist_ok=True)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    info = v.build() or {}
    objs = build_objects()
    unwrap(objs)
    rig = v.rig(objs, info)
    size, tris = measure(objs, lambda name: name in rig.get("wreck_only", []))
    rig.update({"size": size, "triangles": tris, "atlas": v.ATLAS, "name": v.NAME,
                "parts": {o.name: {"bone": o["bone"], "zone": o["zone"]} for o in objs}})
    crew.add(rig, v.NAME)            # where the crew's hands and bodies go (crew.py)
    print(f"{v.NAME}: {len(objs)} parts, {tris} triangles, {size}")
    s = Surface(objs, v.ATLAS)
    print(f"atlas: {s.filled.mean() * 100:.1f}% of the texels used")
    for colour in COLOURS:
        for level in (0, 1, 2):
            write_png(os.path.join(work, f"paint_{colour}_{level}.png"), paint(s, v, colour, level))
    write_png(os.path.join(work, "paint_burnt.png"), paint(s, v, "neutral", 2, "burnt"))
    if getattr(v, "WRECK_PAINTS", False):
        for colour in COLOURS:
            write_png(os.path.join(work, f"paint_aged_{colour}.png"), paint(s, v, colour, 2, "aged"))
    if getattr(v, "TRACK", None):
        for burnt in (False, True):
            for ph in range(3):
                write_png(os.path.join(work, f"track_{'burnt' if burnt else 'std'}_{ph}.png"),
                          paint_track(ph, burnt, v.TRACK["perimeter"], v.TRACK["width"]))
    mats = {key: bpy.data.materials.new(key) for key in (v.NAME, f"{v.NAME}_track")}
    for o in objs:
        o.data.materials.clear()
        o.data.materials.append(mats[f"{v.NAME}_track" if o["track"] else v.NAME])
    bpy.ops.object.select_all(action="SELECT")
    obj_path = os.path.join(out, f"{v.NAME}.obj")
    bpy.ops.wm.obj_export(filepath=obj_path, export_selected_objects=True, export_uv=True, export_normals=True, export_materials=True,
                          export_triangulated_mesh=True, forward_axis="Y", up_axis="Z", apply_modifiers=True, path_mode="STRIP",
                          export_object_groups=False, export_smooth_groups=False)
    with open(os.path.join(out, f"{v.NAME}.mtl"), "w", newline="\n") as fh:
        fh.write(f"# {v.NAME}: the body's atlas and the track band (neutral, whole); the other skins are the {v.NAME}_*.bmp files\n")
        fh.write(f"newmtl {v.NAME}\nKd 1 1 1\nmap_Kd {v.NAME}.bmp\n\nnewmtl {v.NAME}_track\nKd 1 1 1\nmap_Kd {v.NAME}_track.bmp\n")
    with open(os.path.join(out, "rig.json"), "w", newline="\n") as fh:
        json.dump(rig, fh, indent=1)
    print(f"wrote {obj_path}, rig.json, and the paints in {work}")

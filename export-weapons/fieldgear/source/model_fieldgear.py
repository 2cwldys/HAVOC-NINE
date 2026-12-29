# The Strategy maps' own frag, sabre and knife, built in Blender in the space of the donor's gun bone (v_m61, v_katana, v_knife) turned a
# quarter: x along the thing (the fuse, the blade's point ahead), z up is the bone's y (a blade's edge looks down, -z), y across it.
# Original designs, in the blocky look of the ten army guns; shared by both sides, as the Warden and the Breaker are. Run by run_fieldgear.py.
# Part "bone" names the donor's bone it rides on. LOW: the lighter copy for the p_ and w_ models.
import math
import bpy
import numpy as np

name = WHAT + ("_p" if LOW else "")
coll = bpy.data.collections.new(name)
bpy.context.scene.collection.children.link(coll)
mats = class_materials(name)
B = (lambda b: b if b >= 0.1 else 0.0) if LOW else (lambda b: b)


def sides(bm, outline, inner, outer, cls, bevel=0.0):
    prism(bm, outline, inner, outer, cls, B(bevel))
    prism(bm, outline, -outer, -inner, cls, B(bevel))


def lathe(bm, rings, cls, n=8, turn=0.5):
    """A solid about x from [(x, r), ...], n-sided, flat ends."""
    rows = [[bm.verts.new((x, r * math.cos((k + turn) * 2 * math.pi / n), r * math.sin((k + turn) * 2 * math.pi / n))) for k in range(n)] for x, r in rings]
    faces = [bm.faces.new(rows[0]), bm.faces.new(list(reversed(rows[-1])))]
    for a, b in zip(rows, rows[1:]):
        for k in range(n):
            faces.append(bm.faces.new([a[k], b[k], b[(k + 1) % n], a[(k + 1) % n]]))
    for f in faces:
        f.material_index = cls


def pads(bm, x0, x1, r0, r1, cls, n=8, turn=0.5, half=0.4, up=0.15, slope=0.09):
    """Raised plates round x with sloped sides, one on each flat of an n-sided body of radius r0 (at x0) and r1 (at x1)."""
    flat = math.cos(math.pi / n)
    for k in range(n):
        a = (k + turn + 0.5) * 2 * math.pi / n
        ca, sa = math.cos(a), math.sin(a)
        pts = []
        for x, r, s in ((x0, r0, slope), (x1, r1, -slope)):
            for d, t in ((r * flat - 0.05, 0.0), (r * flat + up, 1.0)):
                for w in (-1, 1):
                    y = w * (half * r - t * slope)
                    pts.append(bm.verts.new((x + s * t, d * ca - y * sa, d * sa + y * ca)))
        for q in ((0, 1, 3, 2), (4, 6, 7, 5), (0, 2, 6, 4), (1, 5, 7, 3), (2, 3, 7, 6), (0, 4, 5, 1)):
            bm.faces.new([pts[i] for i in q]).material_index = cls


def frag():
    def body(bm):
        lathe(bm, [(-2.20, 0.80), (-1.95, 1.02), (-1.30, 1.27), (1.05, 1.27), (1.55, 0.92), (1.80, 0.62)], 0)
        pads(bm, -1.22, -0.55, 1.26, 1.27, 0)     # two rows of cast plates, a band between them
        pads(bm, 0.30, 0.97, 1.27, 1.26, 0)
        lathe(bm, [(-0.36, 1.33), (0.12, 1.33)], 2)
        lathe(bm, [(-2.32, 0.62), (-2.10, 0.62)], 1)
        lathe(bm, [(1.60, 0.72), (1.95, 0.72)], 1)                    # the fuse's collar and block
        block(bm, (1.90, -0.36, -0.46), (2.75, 0.36, 0.42), 1, bevel=B(0.10))
        block(bm, (2.70, -0.24, -0.34), (2.98, 0.24, 0.20), 3, bevel=B(0.05))
        block(bm, (2.22, -0.50, 0.42), (2.70, 0.50, 0.92), 1, bevel=B(0.07))

    def lever(bm):
        # a flat plate over the head and down the side, a slot along it
        sides(bm, [(2.86, -0.42), (3.10, -0.42), (3.10, 0.98), (2.86, 0.80)], 0.0, 0.36, 3, bevel=0.04)
        prism(bm, [(2.10, 1.00), (3.02, 0.78), (3.10, 0.96), (2.16, 1.20)], -0.36, 0.36, 3, B(0.04))
        prism(bm, [(1.05, 1.52), (2.10, 1.00), (2.20, 1.18), (1.12, 1.72)], -0.36, 0.36, 3, B(0.04))
        prism(bm, [(-1.60, 1.50), (1.05, 1.52), (1.12, 1.72), (-1.55, 1.72)], -0.36, 0.36, 3, B(0.04))
        prism(bm, [(-2.02, 1.62), (-1.60, 1.50), (-1.55, 1.72), (-1.96, 1.84)], -0.36, 0.36, 3, B(0.04))
        if not LOW:
            for x in (-1.1, -0.55, 0.0, 0.55):
                block(bm, (x, -0.24, 1.70), (x + 0.28, 0.24, 1.76), 1, bevel=0.02)

    def pin(bm):
        block(bm, (2.47, -0.12, 0.70), (2.65, 0.62, 0.88), 1)

    def ring(bm):
        # a square ring, eight bars
        r, t, cx, cz = 0.62, 0.085, 2.05, 0.82
        P = [(cx + r * math.cos(a), cz + r * math.sin(a)) for a in [(k + 0.5) * math.pi / 4 for k in range(8)]]
        Q = [(cx + (r - 2 * t) * math.cos(a), cz + (r - 2 * t) * math.sin(a)) for a in [(k + 0.5) * math.pi / 4 for k in range(8)]]
        for k in range(8):
            j = (k + 1) % 8
            prism(bm, [P[k], P[j], Q[j], Q[k]], 0.60, 0.76, 1)

    return [("body", "m61", body), ("lever", "safe", lever), ("pin", "circle", pin), ("ring", "Bone50", ring)]


def blade(bm, back, edge, thick, n0, cls=1, ridge=0.45):
    """A blade from two lists of (x, z) of the same length: the back and the edge; a six-sided section (flat back, ridge, thin edge)."""
    rows = []
    for (xb, zb), (xe, ze) in zip(back, edge):
        xm, zm = xb + (xe - xb) * ridge, zb + (ze - zb) * ridge
        rows.append([bm.verts.new(p) for p in ((xb, -thick * 0.7, zb), (xb, thick * 0.7, zb), (xm, thick, zm), (xe, 0.012, ze), (xe, -0.012, ze), (xm, -thick, zm))])
    fs = [(bm.faces.new(rows[0]), cls), (bm.faces.new(list(reversed(rows[-1]))), cls)]
    for i, (a, b) in enumerate(zip(rows, rows[1:])):
        for k in range(6):
            fs.append((bm.faces.new([a[k], b[k], b[(k + 1) % 6], a[(k + 1) % 6]]), 5 if k in (2, 3, 4) else cls))
    for f, c in fs:
        f.material_index = c


def saber():
    curve = lambda x: 0.0014 * (x - 11.0) ** 2 - 0.20     # the donor's sweep

    def all_(bm):
        # the blade: dark back plate, bright edge, a slanted point; its middle follows the donor's curve
        xs = [1.6, 4.0, 8.0, 12.0, 16.0, 20.0, 24.0, 26.3]
        back = [(x, curve(x) + 0.44) for x in xs] + [(28.1, curve(28.1) + 0.42)]
        edge = [(x, curve(x) - 0.72) for x in xs] + [(27.85, curve(28.1) + 0.30)]
        blade(bm, back, edge, 0.105, 0)
        # a spine rail along the first half, in lengths: what makes it one of ours
        for a, b in ((1.7, 5.2), (5.5, 9.0), (9.3, 12.8)):
            prism(bm, [(a, curve(a) + 0.30), (b, curve(b) + 0.30), (b - 0.12, curve(b) + 0.58), (a, curve(a) + 0.58)], -0.13, 0.13, 3, B(0.03))
        # the collar, a squared guard with cut corners, its foot toward the edge
        block(bm, (1.05, -0.30, -0.95), (2.10, 0.30, 0.72), 3, bevel=B(0.08))
        prism(bm, [(0.62, -1.62), (1.02, -1.62), (1.10, 1.25), (0.62, 1.25)], -0.62, 0.62, 1, 0.16)
        prism(bm, [(0.66, -2.05), (0.98, -2.05), (1.02, -1.55), (0.62, -1.55)], -0.34, 0.34, 1, 0.1)
        # the handle in the hands: a dark core and proud wrapped blocks
        hx = [0.7, -2.4, -5.5, -8.6, -11.4]
        zm = lambda x: 0.05 - 0.080 * min(x, 0) - 0.0008 * x * x
        for a, b in zip(hx, hx[1:]):
            prism(bm, [(b, zm(b) - 0.74), (a, zm(a) - 0.74), (a, zm(a) + 0.74), (b, zm(b) + 0.74)], -0.40, 0.40, 2, B(0.12) or 0.12)
        if not LOW:
            for k in range(9):
                x = -0.35 - 1.12 * k
                sides(bm, [(x - 0.62, zm(x) - 0.60), (x - 0.10, zm(x) - 0.60), (x + 0.02, zm(x) + 0.60), (x - 0.50, zm(x) + 0.60)], 0.36, 0.47, 0, bevel=0.04)
        prism(bm, [(-12.0, zm(-11.7) - 0.78), (-11.3, zm(-11.3) - 0.86), (-11.3, zm(-11.3) + 0.86), (-12.0, zm(-11.7) + 0.78)], -0.50, 0.50, 1, 0.12)

    return [("all", "katana", all_)]


def trenchknife():
    def all_(bm):
        # a broad slab of a blade with a dropped point; a saw back in square teeth
        back = [(2.2, 0.62), (6.7, 0.62), (7.0, 0.42), (9.75, 0.10)]
        edge = [(2.2, -0.62), (6.7, -0.80), (7.9, -0.72), (9.72, 0.02)]
        blade(bm, back, edge, 0.13, 0, ridge=0.42)
        if not LOW:
            for k in range(5):
                x = 3.0 + 0.72 * k
                prism(bm, [(x, 0.52), (x + 0.44, 0.52), (x + 0.36, 0.80), (x, 0.80)], -0.085, 0.085, 1, 0.0)
        block(bm, (1.95, -0.26, -0.72), (2.75, 0.26, 0.60), 3, bevel=B(0.07))
        # guard, finger hook toward the edge
        prism(bm, [(1.45, -1.50), (1.95, -1.50), (2.02, 1.02), (1.45, 1.02)], -0.46, 0.46, 1, 0.12)
        prism(bm, [(1.75, -1.62), (2.35, -1.80), (2.42, -1.50), (1.95, -1.30)], -0.26, 0.26, 1, B(0.05))
        # grip: rubber with proud plates
        prism(bm, [(-3.0, -0.76), (1.5, -0.80), (1.5, 0.80), (-3.0, 0.76)], -0.40, 0.40, 2, 0.12)
        if not LOW:
            for k in range(5):
                x = -2.72 + 0.84 * k
                sides(bm, [(x, -0.56), (x + 0.56, -0.56), (x + 0.66, 0.56), (x + 0.10, 0.56)], 0.36, 0.47, 0, bevel=0.04)
        prism(bm, [(-3.75, -0.62), (-2.95, -0.90), (-2.95, 0.90), (-3.75, 0.62)], -0.46, 0.46, 1, 0.12)

    return [("all", "knife", all_)]


# olive drab iron with an amber band on the frag; tan polymer, dark steel and a ground edge (class 5, painted as steel) on the blades
BASE.update({0: (92, 96, 74) if WHAT == "frag" else (134, 120, 96), 1: (74, 77, 82), 2: (196, 138, 40) if WHAT == "frag" else (32, 32, 33), 3: (48, 50, 54), 5: (205, 211, 217), 6: (8, 8, 9)})
WORN.update({0: (150, 152, 128) if WHAT == "frag" else (184, 172, 146), 1: (140, 145, 152), 2: (236, 196, 110) if WHAT == "frag" else (66, 66, 66), 3: (112, 116, 122), 5: (245, 248, 250), 6: (24, 24, 26)})
GLOW = (4,)
BLOOD = False


def decals(P, n, cls, col, dist):
    x, y, z = P[:, 0], P[:, 1], P[:, 2]
    if cls == 0:
        g = np.floor((x + 30) / 0.11).astype(int) * 7 + np.floor((z + 30) / 0.11).astype(int) * 13 + np.floor((y + 30) / 0.11).astype(int) * 5
        col *= (0.96 + 0.08 * ((g % 5) / 4.0))[:, None]
    if WHAT == "frag" and cls == 2:
        # the band: black slashes
        a = np.arctan2(z, y) / math.pi * 8
        col[((a + x * 2.2) % 1.0) < 0.36] = (30, 29, 27)
    if WHAT != "frag" and cls == 1 and abs(n.y) > 0.6 and x.mean() > 2.3:
        # the flat: a grey coat, a lighter line where the grind begins, rubbed toward the point
        col *= 1.18
        lim = 26 if WHAT == "saber" else 9
        rub = (_vnoise(P + 1.7, 0.5) > 0.80) & (x > lim * 0.6)
        col[rub] = col[rub] * 0.6 + np.array(WORN[1]) * 0.4
    if cls == 5:
        col *= (0.92 + 0.16 * _vnoise(P, 0.35))[:, None]
    if BLOOD and x.mean() > 2.3 and cls in (1, 3, 5):
        far = 8.0 if WHAT == "saber" else 3.6
        v = _vnoise(P + 5.0, 0.30) * 0.6 + _vnoise(P, 0.9) * 0.4
        m = v > np.clip(0.72 - (x - far) * (0.022 if WHAT == "saber" else 0.07), 0.30, 0.95)
        col[m] = col[m] * 0.25 + np.array((104, 12, 10)) * 0.75
    return col


made = {"frag": frag, "saber": saber, "trenchknife": trenchknife}[WHAT]()
obs = [part(name + "_" + n, bone, build, coll, mats) for n, bone, build in made]
unwrap(obs, margin=0.012 if LOW else 0.006)
size = 128 if LOW else (256 if WHAT == "frag" else 512)
paint(obs, size, OUT_DIR + "/" + name + ".png", decals=decals)
if WHAT != "frag" and not LOW:
    BLOOD = True
    paint(obs, size, OUT_DIR + "/" + name + "_d.png", decals=decals)
print(name, export(obs, OUT_DIR + "/" + name + ".json", lambda ob: "main"))

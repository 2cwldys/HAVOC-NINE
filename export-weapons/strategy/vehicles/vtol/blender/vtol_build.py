# HAVOC 9 Strategy mode: the VTOL gunship (st_vtol), modelled and painted by script in Blender with the gunship's build
# (../../gunship/blender/gunship_build.py: its helpers, its unwrapping, the baked shade, the paints' steps) and lib/vehlib.py.
#
#   blender --background --factory-startup --python-exit-code 1 --python vtol_build.py -- [--shape] [--out <folder>] [--work <folder>]
#   (or: node ../build/run.mjs ...)     --shape: the shape and flat colours only, for a quick look (seconds)
#
# Our own design, no copy of any game's aircraft: a narrow armoured hull for two in tandem, the gunner in the nose and the pilot a step
# above and behind him, shoulder wings that end in two ducted fans, two engines on the back between them, a butterfly tail with a keel
# under it, a three-barrelled cannon under the nose and a rocket pod on each side, three wheels.
# GoldSrc's axes and units: origin on the ground, +x the nose, +y the left, +z up, a player 72 tall. The fans' tilt is about y through
# (0, +-PIVOT_Y, 88): 0 they blow down, 90 straight back.
import os, sys, math
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "lib"))
SRC = os.path.join(HERE, "..", "..", "gunship", "blender", "gunship_build.py")
G = {"__name__": "gunship_build", "__file__": os.path.abspath(__file__)}
text = open(SRC, encoding="utf8").read().rstrip()
assert text.endswith("\nmain()")
exec(compile(text[: -len("main()")], SRC, "exec"), G)
import numpy as np
V = G["V"]
from vehlib import part, loft, box, lathe, prism, xz_prism, add, sub, mul, norm, cross, dot, C, smooth, fbm, mix
P, twin, turn, move, rod, beam, cbox, skin, ring, skin_cells, side_y = (G[k] for k in ("P", "twin", "turn", "move", "rod", "beam", "cbox", "skin", "ring", "skin_cells", "side_y"))
line, mark, soft, letters, finish_paint = (G[k] for k in ("line", "mark", "soft", "letters", "finish_paint"))

FAN = (0.0, 101.0, 88.0)             # the left fan's middle
PIVOT_Y = 50.0                       # where the nacelle turns on the wing's end
R_OUT, R_IN = 47.0, 41.0             # the duct
CHIN, CHIN_P = (126.0, 0.0, 27.0), (126.0, 0.0, 20.5)
POD = (44.0, 40.0, 42.0)
FLOOR_G, FLOOR_P = 27.0, 40.0        # the gunner's floor and the pilot's
ST = [
    (174, 46.5, 2.0, 48, 3.4, 51, 4.0, 53.5, 3.4, 55, 2.0, 0.3),
    (160, 38, 6, 42, 9, 50, 10.5, 56, 9, 59.5, 5, 0.4),
    (140, 28.5, 10, 35, 14.5, 52, 16.5, 60, 14, 64, 8, 0.5),
    (120, 25.5, 12, 32, 17.5, 57, 19, 62.5, 17, 67, 10, 0.6),
    (100, 24, 13, 31, 19, 59, 21, 77, 17, 88, 9, 0.9),
    (74, 24, 13.5, 31, 20, 61, 22, 80, 18, 91, 9.5, 0.9),
    (61, 24, 14, 31, 20.5, 72, 22.5, 91, 18.5, 104, 9.5, 0.9),
    (28, 24, 14.5, 31, 21.5, 74, 23.5, 93, 19, 106, 10, 0.9),
    (10, 24, 15, 31, 23, 76, 25, 93, 21, 103, 12, 0.9),
    (-30, 25, 15.5, 32, 24, 70, 27, 91, 23, 100, 13, 0.9),
    (-68, 31, 13, 38, 20.5, 68, 24, 88, 20, 96, 11, 0.8),
    (-104, 50, 8, 55, 12.5, 70, 15, 84, 13, 90, 7, 0.6),
    (-150, 64, 5, 68, 8, 75, 9.5, 82, 8.5, 86.5, 5, 0.4),
    (-204, 72, 3, 74, 5, 78, 6, 82, 5.4, 84.5, 3.2, 0.3),
    (-220, 75, 1.6, 76, 3, 78.5, 3.6, 81, 3.2, 82.5, 2, 0.2),
]
SX = [s[0] for s in ST]
G.update(NAME="st_vtol", ST=ST, SX=SX, CHIN=CHIN, CHIN_P=CHIN_P, POD=POD, SEED=6142,
         NUMBERS={"neutral": "70", "msr": "7-03", "ins": "9-14"},
         SOOTS=[((-86, 24, 104), 16, 0.8), ((-86, -24, 104), 16, 0.8), ((-110, 18, 92), 30, 0.35), ((-110, -18, 92), 30, 0.35), ((70, 40, 42), 12, 0.5), ((70, -40, 42), 12, 0.5)])
NUMBERS = G["NUMBERS"]
C0, C1 = SX.index(120), SX.index(28)                                    # the glass: from the nose's top to behind the pilot
def is_glass(r, i): return C0 <= r < C1 and i in (3, 4, 5, 6, 7, 8)

def build_hull():
    rings = [ring(s) for s in ST]
    b = P("hull", "body", "hull", "hull", crease=30)
    v = skin_cells(b, rings, lambda r, i: not is_glass(r, i))
    b["bm"].faces.new([v(0, i) for i in range(12)])
    b["bm"].faces.new([v(len(rings) - 1, i) for i in range(11, -1, -1)])
    g = P("hull", "canopy", "glass", "glass", crease=20)
    skin_cells(g, rings, is_glass)
    i1 = SX.index(10)
    inner = [ring(s, 2.0) for s in ST[C0:i1 + 1]]
    ln = P("hull", "liner", "liner", den=0.55, crease=30)
    skin_cells(ln, inner, lambda r, i: 1 <= i <= 10 and not is_glass(r + C0, i), out=False)
    bk = P("hull", "bulkhead", "liner", den=0.55); bk["manual"] = True
    bk["bm"].faces.new([bk["bm"].verts.new(inner[-1][i]) for i in range(10, 1, -1)])
    def floor(name, xs, z):
        f = P("hull", name, "floor", den=0.6); f["manual"] = True
        e = [(x, side_y(x, z + 1) - 1.6) for x in xs]
        f["bm"].faces.new([f["bm"].verts.new((x, -y, z)) for x, y in e] + [f["bm"].verts.new((x, y, z)) for x, y in reversed(e)])
    floor("floor_g", (72, 100, 119), FLOOR_G); floor("floor_p", (10, 28, 61, 73), FLOOR_P)
    p = P("hull", "step", "liner", den=0.55, smooth=False); cbox(p, (73, 0, 48), (1.4, 40, 42))     # between the two
    # the canopy's frames
    k = 0
    pt = lambda r, i: rings[r][i % 12]
    segs = [((r, i), (r + 1, i)) for r in range(C0, C1) for i in ((3, 4, 8, 9) if r in (C0, C0 + 2) else (3, 4, 5, 7, 8, 9))]
    segs += [((r, i), (r, i + 1)) for r in range(C0, C1 + 1) for i in (3, 4, 5, 6, 7, 8)]
    for a, c in segs:
        p = P("hull", f"pane{k}", "trim", den=0.8, smooth=False); k += 1
        rod(p, pt(*a), pt(*c), 1.05, caps=False)
    for s in (1, -1):
        t = "l" if s > 0 else "r"
        for nm, pts in (("fore", ((76, 33), (76, 56), (100, 55), (112, 51), (112, 36), (106, 33))), ("aft", ((16, 36), (16, 69), (56, 67), (62, 60), (62, 36)))):
            a = P("hull", f"armour_{nm}_{t}", "armour", "hull", smooth=False)
            loft(a, [[skin(x, z, s, off) for x, z in pts] for off in (0.2, 1.7)])
        for x, z in ((66, 38), (36, 33)):
            e = P("hull", f"step_{x}_{t}", "trim", den=0.8, smooth=False); beam(e, skin(x, z - 6, s, 0), add(skin(x, z - 6, s, 0), (0, s * 5, -1)), (1, 0, 0), 8, 1.2)
        p = P("hull", f"flare_box_{t}", "flares", den=1.2, smooth=False); beam(p, skin(-88, 72, s, 0.6), skin(-72, 68, s, 0.6), (0, 0, 1), 8, 3.2)
        # the scoops at the hull's shoulders, before the wings
        p = P("hull", f"scoop_{t}", "cowl", "hull", crease=34)
        S = lambda x, w, h: [(x, s * 21, 70 - h), (x, s * (21 + w), 70 - h * 0.8), (x, s * (21 + w), 70 + h * 0.8), (x, s * 21, 70 + h)]
        loft(p, [S(28, 6.4, 7), S(8, 8.6, 8.5), S(-34, 6.5, 7), S(-60, 3, 4)])
        p = P("hull", f"scoop_mouth_{t}", "throat", den=0.8, smooth=False); prism(p, [(28.1, s * 21.8, 64.4), (28.1, s * 26.6, 65.4), (28.1, s * 26.6, 74.6), (28.1, s * 21.8, 75.6)], (0.4, 0, 0))
    p = P("hull", "antenna_blade", "black", smooth=False); xz_prism(p, [(-120, 87), (-134, 86.5), (-141, 100), (-135, 100)], -0.6, 0.6)
    p = P("hull", "antenna", "antenna"); rod(p, (-20, 6, 108), (-40, 9, 142), 0.35)
    p = P("hull", "pitot", "black", smooth=False); rod(p, (166, 5, 55), (186, 5.4, 56), 0.45)
    # the sight: a flat-sided turret on the nose, over the cannon
    p = P("hull", "sight_neck", "dark"); lathe(p, (154, 0, 58), (0, 0, 1), [(0, 5.0), (2.6, 4.4)], n=10)
    p = P("hull", "sight_head", "sensor", den=1.4, bevel=0.8, smooth=False); cbox(p, (154, 0, 65.4), (9, 11, 8.4))
    for y, w in ((2.6, 4.2), (-2.9, 3.2)):
        p = P("hull", f"sight_eye_{'l' if y > 0 else 'r'}", "eye", den=1.4, smooth=False); cbox(p, (158.8, y, 65.8), (0.8, w, 4.6))

def build_top():
    prof = [(2, 6.4, 98, 6.2), (-3, 8.2, 98.5, 8.0), (-24, 9.8, 99, 9.4), (-54, 9.4, 98.5, 9.0), (-74, 7.4, 98, 7.2), (-82, 5.6, 98, 5.6)]
    for n, y in (("engine_l", 17.0), ("engine_r", -17.0)):
        p = P("hull", n, "cowl", "hull", crease=34)
        loft(p, [[(x, y + hw * math.copysign(abs(math.cos(a)) ** 0.7, math.cos(a)), z + hh * math.copysign(abs(math.sin(a)) ** 0.7, math.sin(a)))
                  for a in [math.pi / 8 + 2 * math.pi * k / 12 for k in range(12)]] for x, hw, z, hh in prof])
    p = P("hull", "intake_l", "steel", den=1.2); lathe(p, (1.4, 17, 98), (1, 0, 0), [(0, 6.6), (3.0, 6.9), (3.6, 6.0), (1.0, 5.2)], n=12, cap0=False, cap1=False)
    p = P("hull", "intake_in_l", "throat", den=1.0); lathe(p, (2.2, 17, 98), (1, 0, 0), [(0, 5.4), (3.6, 0.6)], n=10, cap0=False)
    for n in ("intake", "intake_in"): twin("hull", f"{n}_r", f"hull__{n}_l", move(0, -34, 0))
    for s in (1, -1):
        d = norm((-0.88, s * 0.42, 0.24))
        p = P("hull", f"exhaust_{'l' if s > 0 else 'r'}", "exhaust", den=1.1); lathe(p, (-76, s * 18, 98), d, [(0, 5.4), (16, 6.2), (16.2, 5.3), (6, 4.2)], n=12, cap0=False)
    p = P("hull", "spine", "cowl", "hull", crease=34)
    sec = lambda x, w, zt: [(x, -w, 90), (x, w, 90), (x, w * 0.92, zt - 4), (x, w * 0.5, zt), (x, -w * 0.5, zt), (x, -w * 0.92, zt - 4)]
    loft(p, [sec(30, 5, 106), sec(8, 8, 111), sec(-40, 8, 110), sec(-84, 5, 100), sec(-124, 3, 90)])
    p = P("hull", "beacon", "lamp_red"); lathe(p, (-66, 0, 104), (0, 0, 1), [(0, 2.2), (2.2, 1.8), (3.2, 0.7)], n=6)

def wing_section(y, lead, trail, z, h, s):
    q = lambda t, k: (lead + (trail - lead) * t, s * y, z + h * k)
    return [q(0, 0), q(0.14, 0.75), q(0.4, 1), q(0.75, 0.6), q(1, 0.08), q(1, -0.08), q(0.75, -0.5), q(0.4, -0.8), q(0.14, -0.6)]
def build_wings():
    for s in (1, -1):
        t = "l" if s > 0 else "r"
        w = P("hull", f"wing_{t}", "wing", "hull", crease=30)
        loft(w, [wing_section(21, 30, -48, 83, 7.0, s), wing_section(34, 24, -34, 86.5, 6.2, s), wing_section(47, 18, -20, 88, 6.2, s)])
        p = P("hull", f"wing_ring_{t}", "steel"); lathe(p, (0, s * 45.5, 88), (0, s, 0), [(0, 8.4), (3.6, 8.4)], n=14)
        # a rocket pod on a short stub under it
        p = P("hull", f"pod_stub_{t}", "wing", "hull", smooth=False)
        S = lambda y, a, b, z, h: [(a, s * y, z), ((a + b) / 2, s * y, z + h), (b, s * y, z), ((a + b) / 2, s * y, z - h)]
        loft(p, [S(20, 66, 26, 48, 2.6), S(36, 58, 32, 50, 1.8)])
    x, y, z = POD
    p = P("hull", "pod_l", "pod", "hull", crease=34); lathe(p, (x - 27, y, z), (1, 0, 0), [(0, 5.4), (6, 8.6), (52, 8.6)], n=14, cap1=False)
    p = P("hull", "pod_face_l", "podface", den=1.8); lathe(p, (x + 25, y, z), (1, 0, 0), [(0, 8.6), (1.0, 8.2), (0.2, 7.6)], n=14, cap0=False)
    p = P("hull", "rockets_l", "rocket", den=1.6)
    for k in range(7):
        a = 2 * math.pi * k / 6
        dy, dz = (0, 0) if k == 6 else (5.0 * math.cos(a), 5.0 * math.sin(a))
        lathe(p, (x + 24.6, y + dy, z + dz), (1, 0, 0), [(0, 1.75), (2.0, 1.6), (5.0, 0.3)], n=5, cap0=False)
    for n in ("pod", "pod_face", "rockets"): twin("hull", f"{n}_r", f"hull__{n}_l", move(0, -2 * y, 0))

BLADES = 5
def build_fans():
    X, Y, Z = FAN
    n = "nacelle_l"
    d = P(n, "duct", "duct", "hull", crease=36)
    lathe(d, (X, Y, Z), (0, 0, 1), [(-15, R_IN + 0.5), (-15, R_OUT - 3.2), (-7, R_OUT - 0.6), (3, R_OUT), (10, R_OUT - 0.8), (14, R_OUT - 3.0), (12.5, R_IN + 0.6)], n=24, cap0=False, cap1=False)
    i = P(n, "duct_in", "ductin", den=0.6, crease=50)
    i["manual"] = True
    bm = i["bm"]; rows = [[bm.verts.new((X + r * math.cos(2 * math.pi * k / 24), Y + r * math.sin(2 * math.pi * k / 24), Z + z)) for k in range(24)] for z, r in ((12.5, R_IN + 0.6), (6, R_IN), (-15, R_IN + 0.5))]
    # lathe's rings start along its own u: the duct's inside is made on the same 24 sides so no gap shows
    a, u, v = V.basis((0, 0, 1))
    for (z, r), row in zip(((12.5, R_IN + 0.6), (6, R_IN), (-15, R_IN + 0.5)), rows):
        for k, q in enumerate(row):
            q.co = add((X, Y, Z + z), add(mul(u, r * math.cos(2 * math.pi * k / 24)), mul(v, r * math.sin(2 * math.pi * k / 24))))
    for A, B in zip(rows, rows[1:]):
        for k in range(24): bm.faces.new((A[k], A[(k + 1) % 24], B[(k + 1) % 24], B[k]))
    # the arm from the wing's end, a gearbox where it meets the duct
    p = P(n, "arm", "steel"); lathe(p, (0, PIVOT_Y - 1.4, Z), (0, 1, 0), [(0, 7.2), (8, 7.2)], n=12)
    p = P(n, "arm_box", "nacelle", "hull", bevel=1.4, smooth=False); cbox(p, (0, PIVOT_Y + 4.6, Z - 1), (30, 9, 17))
    p = P(n, "fin_out", "nacelle", "hull", smooth=False)                 # a guard and a light on the outer side
    xz_prism(p, [(18, Z - 8), (-20, Z - 11), (-28, Z + 3), (-16, Z + 8), (14, Z + 6)], Y + R_OUT - 1.6, Y + R_OUT + 2.2)
    p = P(n, "lamp", "lamp", den=1.0, smooth=False); cbox(p, (12, Y + R_OUT + 2.4, Z), (5, 1.4, 2.4))
    # the stator: three struts under the fan, the motor in the middle
    for k in range(3):
        a = math.radians(30 + 120 * k)
        c, s_ = math.cos(a), math.sin(a)
        p = P(n, f"strut{k}", "steel", den=0.7, smooth=False); beam(p, (X + 6 * c, Y + 6 * s_, Z - 8), (X + (R_IN + 1) * c, Y + (R_IN + 1) * s_, Z - 8), (-s_, c, 0), 1.6, 9)
    p = P(n, "motor", "dark"); lathe(p, (X, Y, Z), (0, 0, 1), [(-22, 2.0), (-17, 6.4), (-6, 8.6), (-1, 8.6)], n=12)
    f = "fan_l"
    p = P(f, "hub", "hub"); lathe(p, (X, Y, Z), (0, 0, 1), [(-0.6, 8.4), (4, 8.2), (8, 5.8), (10.5, 1.4)], n=12)
    def blade(name, zone, r0, r1):
        p = P(f, name, zone, den=0.8, smooth=False)
        def B(r):
            q = (r - 8) / 32.0; w = 5.4 + 3.2 * math.sin(math.pi * min(1, q * 0.85)); tw = math.radians(46 - 26 * q)
            e = lambda a, h: (X + r, Y + a * math.cos(tw) - h * math.sin(tw), Z + 2.6 + a * math.sin(tw) + h * math.cos(tw))
            return [e(-w, 0), e(-w * 0.1, -0.7), e(w, 0), e(w * 0.2, 0.7)]
        loft(p, [B(r) for r in ((r0, (r0 + r1) / 2, r1) if r1 - r0 > 12 else (r0, r1))])
    blade("blade0", "blade", 7.4, 34.0); blade("tip0", "fantip", 34.0, 39.6)
    for k in range(1, BLADES):
        for b in ("blade", "tip"): twin(f, f"{b}{k}", f"{f}__{b}0", turn("Z", 360 / BLADES * k, FAN))
    # the right one: the left turned half round, so its light and guard are outside as well
    half = turn("Z", 180)
    for q in list(V.PARTS):
        if q["bone"] in (n, f): twin(q["bone"][:-1] + "r", q["name"].split("__")[1], q["name"], half)
    for name, bone, of, m in list(G["TWINS"]):
        if bone == f: twin("fan_r", name.split("__")[1], of, half @ m)

def build_tail():
    for s in (1, -1):
        t = "l" if s > 0 else "r"
        p = P("hull", f"fin_{t}", "fin", "hull", crease=30)
        up = (0, math.cos(math.radians(38)) * s, math.sin(math.radians(38))); out = (0, -up[2] * s, abs(up[1]))
        def F(u, lead, trail, h):
            c = add((0, s * 2.5, 81), mul(up, u)); q = lambda a, k: add((lead + (trail - lead) * a, c[1], c[2]), mul(out, h * k))
            return [q(0, 0), q(0.35, 1), q(1, 0.1), q(1, -0.1), q(0.35, -1)]
        loft(p, [F(0, -152, -208, 3.4), F(24, -176, -216, 2.6), F(56, -204, -230, 1.4)])
        p = P("hull", f"fin_cap_{t}", "black", smooth=False)
        a, b = add((0, s * 2.5, 81), mul(up, 56)), (0, 0, 0)
        beam(p, (-200, a[1], a[2]), (-236, a[1], a[2]), out, 3.0, 1.8)
    k = P("hull", "keel", "fin", "hull", crease=30)
    F = lambda xl, xt, z, h: [(xl, 0, z), (xl + (xt - xl) * 0.35, h, z), (xt, 0.2, z), (xt, -0.2, z), (xl + (xt - xl) * 0.35, -h, z)]
    loft(k, [F(-140, -196, 70, 2.6), F(-172, -206, 44, 1.2)])
    p = P("hull", "keel_skid", "steel", smooth=False); beam(p, (-170, 0, 43.6), (-208, 0, 43.6), (0, 1, 0), 3.0, 1.6)
    p = P("hull", "tail_lamp", "lamp_red", smooth=False); cbox(p, (-221, 0, 78.6), (2.4, 2.4, 3.2))

def build_gear():
    def wheel(name, c, r, w):
        p = P("hull", name, "tyre", den=1.2, crease=50)
        lathe(p, (c[0], c[1] - w / 2, c[2]), (0, 1, 0), [(0, r * 0.80), (w * 0.2, r), (w * 0.8, r), (w, r * 0.80)], n=14)
        return p["name"]
    a = wheel("nose_wheel_l", (90, 4.2, 7.0), 7.0, 4.2); twin("hull", "nose_wheel_r", a, move(0, -8.4, 0))
    m = wheel("main_wheel_l", (-40, 37, 9.0), 9.0, 6.2); twin("hull", "main_wheel_r", m, turn("Z", 180, (-40, 0, 0)))
    p = P("hull", "nose_axle", "steel"); lathe(p, (90, -7.2, 7), (0, 1, 0), [(0, 1.3), (14.4, 1.3)], n=6)
    p = P("hull", "nose_leg", "steel"); lathe(p, (90, 0, 7), (0.1, 0, 1), [(0, 1.5), (5, 1.5), (5.2, 2.3), (19, 2.3)], n=8)
    p = P("hull", "nose_brace", "dark", smooth=False); beam(p, (90, 0, 11), (76, 0, 25), (0, 1, 0), 2.2, 1.2)
    for s in (1, -1):
        t = "l" if s > 0 else "r"
        p = P("hull", f"main_arm_{t}", "dark", smooth=False); beam(p, (-18, s * 20, 31), (-40, s * 33, 9), (0, 0, 1), 3.2, 2.4)
        p = P("hull", f"main_leg_{t}", "steel"); lathe(p, (-40, s * 32.5, 9), sub((-44, s * 22, 42), (-40, s * 32.5, 9)), [(0, 1.5), (13, 1.5), (13.2, 2.4), (32, 2.4)], n=8)
        p = P("hull", f"main_axle_{t}", "steel"); lathe(p, (-40, s * 31, 9), (0, s, 0), [(0, 2.2), (10, 2.0), (10.6, 1.0)], n=8)

SEATS = []
def build_inside():
    at, up = (90, 0, 41), move(-44, 0, FLOOR_P - FLOOR_G)                 # the gunner's; the pilot's the same, 44 behind and 13 above
    x, y, z = at
    p = P("hull", "seat_pan0", "seat", den=0.75, smooth=False); box(p, x - 8.5, x + 9.5, y - 9, y + 9, z - 3.5, z)
    p = P("hull", "seat_back0", "seat", den=0.75, smooth=False); box(p, x - 13, x - 9.8, y - 9, y + 9, z - 3, z + 27, xf=lambda q: (q[0] - (q[2] - z + 3) * 0.05, q[1], q[2]))
    p = P("hull", "seat_frame0", "dark", den=0.5, smooth=False); box(p, x - 7, x + 7, y - 6.5, y + 6.5, FLOOR_G, z - 3.5, bottom=False, top=False)
    p = P("hull", "seat_head0", "seat", den=0.75, smooth=False); box(p, x - 15, x - 12.6, y - 4.5, y + 4.5, z + 28, z + 36)
    p = P("hull", "dash0", "console", den=1.0, smooth=False); prism(p, [(x + 27, -13, FLOOR_G + 9), (x + 18.5, -13, FLOOR_G + 13), (x + 17.5, -13, FLOOR_G + 27), (x + 25, -13, FLOOR_G + 31)], (0, 26, 0))
    for k, yy in enumerate((-7.6, 0, 7.6)):
        p = P("hull", f"screen0{k}", "screen", den=1.0, smooth=False); prism(p, [(x + 17.5, yy - 3, FLOOR_G + 16), (x + 17.5, yy + 3, FLOOR_G + 16), (x + 16.9, yy + 3, FLOOR_G + 24.5), (x + 16.9, yy - 3, FLOOR_G + 24.5)], (0.7, 0, 0))
    p = P("hull", "stick0", "black", den=0.9)
    rod(p, (x + 13, 0, FLOOR_G), (x + 11, 0, z + 5), 0.7, n=5); lathe(p, (x + 11, 0, z + 5), (-0.1, 0, 1), [(0, 1.0), (4.4, 1.2), (5.0, 0.8)], n=6)
    p = P("hull", "collective0", "black", den=0.9); rod(p, (x - 9, 11.4, FLOOR_G + 5), (x + 1.4, 11.4, z + 9.6), 0.7, n=5); lathe(p, (x - 0.6, 11.4, z + 6.2), (0.53, 0, 0.85), [(0, 1.1), (5.4, 1.1)], n=6)
    for n in ("seat_pan", "seat_back", "seat_frame", "seat_head", "dash", "stick", "collective", "screen0", "screen1", "screen2"):
        of = f"hull__screen0{n[-1]}" if n.startswith("screen") else f"hull__{n}0"
        twin("hull", f"{n}_p", of, up)
    SEATS.append(("pilot", (x - 44, 0, z + 13), FLOOR_P)); SEATS.append(("gunner", at, FLOOR_G))

def build():
    build_hull(); build_top(); build_wings(); build_fans(); build_tail(); build_gear(); G["build_chin"](); build_inside()

# ------------------------------------------------------------------------------------------------ the paint
ZONES = ("hull", "door", "armour", "cowl", "fin", "wing", "pod", "duct", "nacelle")
V.PAINTED |= set(ZONES); V.WORN |= {"armour", "cowl", "fin", "wing", "pod", "duct", "nacelle"}
G["GEAR"].update({"throat": C(0.03, 0.03, 0.035), "ductin": C(0.14, 0.145, 0.15), "fantip": C(0.72, 0.55, 0.10), "eye": C(0.10, 0.25, 0.36), "screen": C(0.06, 0.30, 0.20), "lamp": C(0.85, 0.80, 0.62)})

def panels(pc):
    p, n, z = pc.p, pc.n, pc.zone
    dark = np.zeros(pc.cnt, np.float32)
    side = np.abs(n[:, 1]) > 0.5
    body = z == "hull"
    for x in (150, 130, 94, 66, 22, -6, -34, -62, -88, -118, -142, -168, -190):
        dark = np.maximum(dark, body * line(p[:, 0] - x, 0.8))
    for h, x0, x1 in ((42, -60, 160), (80, -200, 10)):
        dark = np.maximum(dark, (body & side & (p[:, 0] > x0) & (p[:, 0] < x1)) * line(p[:, 2] - h, 0.8))
    def hatch(m, u, v, w, h):
        return m * line(np.maximum(np.abs(u) - w / 2, np.abs(v) - h / 2), 0.75)
    for m, u, v, w, h in ((body & side, p[:, 0] - 141, p[:, 2] - 49, 13, 9), (body & side, p[:, 0] + 48, p[:, 2] - 56, 20, 14), ((z == "cowl") & side, p[:, 0] + 30, p[:, 2] - 99, 34, 10),
                          (body & (n[:, 2] < -0.5), p[:, 0] - 10, p[:, 1], 30, 16)):
        dark = np.maximum(dark, hatch(m, u, v, w, h))
    dark = np.maximum(dark, (z == "wing") * line(p[:, 0] + 14, 0.7))      # the flaps
    dark = np.maximum(dark, (z == "fin") * line(p[:, 0] + 206, 0.7))
    dark = np.maximum(dark, (z == "pod") * np.maximum(line(p[:, 0] - 26, 0.6), line(p[:, 0] - 62, 0.6)))
    a = np.arctan2(p[:, 1] - FAN[1], p[:, 0] - FAN[0]) / (2 * np.pi) * 8
    dark = np.maximum(dark, (z == "duct") * (np.abs(a - np.round(a)) < 0.016))
    dark = np.maximum(dark, (z == "duct") * line(p[:, 2] - FAN[2] - 4, 0.6))
    vent = (z == "cowl") & side & (np.abs(p[:, 0] + 62) < 5) & (np.abs(p[:, 2] - 99) < 5.5)
    return np.maximum(dark, (vent & ((p[:, 2] / 2.0) % 1.0 < 0.5)) * 1.0)
G["panels"] = panels

def paint_hull(s, colour, level, final):
    pc = V.Paint(s, V.LOOKS[colour], NUMBERS[colour])
    look, p, n, z = pc.look, pc.p, pc.n, pc.zone
    base = np.tile(look["base"], (pc.cnt, 1)); camo = np.tile(look["camo"], (pc.cnt, 1))
    warp = p + np.stack([np.zeros(pc.cnt), np.zeros(pc.cnt), 14 * fbm(p, 1 / 40.0, 7, 2)], 1).astype(np.float32)
    f = fbm(warp * np.array([0.7, 1.0, 1.3], np.float32), 1 / 40.0, 13, 3)
    pc.col[:] = mix(base * 1.06, camo * 0.84, smooth(0.505, 0.525, f))
    pc.col = mix(pc.col, np.tile(look["camo"] * 1.25 + 0.03, (pc.cnt, 1)), smooth(-0.35, -0.6, n[:, 2]) * 0.8)
    pc.col *= (0.94 + 0.12 * fbm(p, 1 / 9.0, 17, 3))[:, None]
    side = np.abs(n[:, 1]) > 0.5
    # the side's colour: the pilot's armour, the ducts' front rim, the tail's upper half, a band round the boom, the engines' and the pods' fronts
    team = ((z == "armour") & (p[:, 0] < 70)) | ((z == "hull") & (p[:, 0] < -143) & (p[:, 0] > -154)) | ((z == "fin") & (p[:, 2] > 99))
    team |= ((z == "duct") & (p[:, 2] > FAN[2] + 4)) | (z == "nacelle") | ((z == "cowl") & (p[:, 0] > -10) & (np.abs(p[:, 1]) > 9) & (p[:, 2] > 86)) | ((z == "pod") & (p[:, 0] > 62))
    pc.panel(team)
    for sgn in (1, -1):
        sd = n[:, 1] * sgn > 0.45
        rx = -sgn * p[:, 0]
        mark(pc, (z == "hull") & sd & (p[:, 0] < -90) & (p[:, 0] > -142), soft(lambda a, b: letters(a, b, NUMBERS[colour], 11.0), rx - sgn * 116, p[:, 2] - 73.5 + (p[:, 0] + 116) * 0.08))
        if look["team"]: mark(pc, (z == "armour") & sd & (p[:, 0] < 70), soft(lambda a, b: V.emblem(a, b, look["team"], 10.5), rx + sgn * 37, p[:, 2] - 52))
    pc.stripes((z == "wing") & (n[:, 2] > 0.5) & (np.abs(p[:, 1]) > 43.2), p[:, 0], 4.0)                                  # keep off the fans
    pc.stripes((z == "duct") & (p[:, 2] < FAN[2] - 9), np.arctan2(p[:, 1] - FAN[1], p[:, 0]) * 24, 6.283)
    V.details(pc)
    pc.col *= (1 - 0.5 * panels(pc))[:, None]
    pc.col *= (1 + 0.05 * np.sin(p[:, 0] / 14.0 * np.pi) * side)[:, None]
    return finish_paint(pc, level, final)
G["paint_hull"] = paint_hull

# ------------------------------------------------------------------------------------------------ the rig
def rig(objs):
    fx_, fy, fz = FAN
    bones = [("root", None, (0, 0, 0)), ("hull", "root", (0, 0, 0)), ("nacelle_l", "hull", (0, PIVOT_Y, fz)), ("nacelle_r", "hull", (0, -PIVOT_Y, fz)),
             ("fan_l", "nacelle_l", FAN), ("fan_r", "nacelle_r", (fx_, -fy, fz)), ("chin_yaw", "hull", CHIN), ("chin_pitch", "chin_yaw", CHIN_P)]
    world = {n: at for n, _, at in bones}
    loc = lambda b, at: [round(a - w, 3) for a, w in zip(at, world[b])]
    A = lambda n, b, *at: {"name": n, "bone": b, "at": [round(float(c), 3) for c in at]}
    px, py, pz = POD
    att = [A("muzzle_chin", "chin_pitch", CHIN_P[0] + 40, 0, CHIN_P[2]), A("rocket_l", "hull", px + 31, py, pz), A("rocket_r", "hull", px + 31, -py, pz), A("jet_l", "nacelle_l", fx_, fy, fz - 16),
           A("jet_r", "nacelle_r", fx_, -fy, fz - 16), A("pipe_l", "hull", -91, 25, 102), A("pipe_r", "hull", -91, -25, 102)]
    seats = []
    for name, (x, y, z), floor in SEATS:
        hip, eye, foot = (x - 3, y, z + 4), (x + 3, y, z + 33), (x + 20, y, floor)
        q = {k: [round(c, 2) for c in v] for k, v in (("hip", hip), ("eye", eye), ("foot", foot))}
        seats.append({"name": name, "bone": "hull", "pose": "sit", "hidden": False, "face": 0, **q, "hold": name, "lean": -4, "feet": {"l": [-2, 4, 0, 4], "r": [-2, -4, 0, -4]}, "local": q})
        att += [A(f"seat_{name}", "hull", *hip), A(f"eye_{name}", "hull", *eye)]
    fx = [("engine_l", "hull", (-40, 17, 109), (0, 0, 1), "smoke"), ("engine_r", "hull", (-40, -17, 109), (0, 0, 1), "smoke"), ("pipe_l", "hull", (-91, 25, 102), (-0.88, 0.42, 0.24), "smoke"),
          ("pipe_r", "hull", (-91, -25, 102), (-0.88, -0.42, 0.24), "smoke"), ("boom", "hull", (-130, 0, 88), (0, 0, 1), "smoke"), ("nose", "hull", (142, 0, 62), (0, 0, 1), "sparks"),
          ("fan_l", "nacelle_l", (fx_, fy, fz), (0, 0, 1), "sparks"), ("fan_r", "nacelle_r", (fx_, -fy, fz), (0, 0, 1), "sparks")]
    att += [A(f"fx_{n}", b, *at) for n, b, at, _, _ in fx if n in ("engine_l", "engine_r", "boom")]
    H = lambda n, at, axis: {"name": n, "bone": "hull", "local": loc("hull", at), "at": [round(c, 3) for c in at], "axis": axis, "radius": 1.05, "length": 5.8, "modelled": True}
    hold = []
    for name, (x, y, z), _ in SEATS:
        hold += [H(f"{name}_stick", (x + 10.8, 0, z + 7.4), [-0.1, 0, 1]), H(f"{name}_collective", (x + 0.8, 11.4, z + 8.5), [0.53, 0, 0.85])]
    names = [o.name for o in objs]
    gone = lambda n: n in ("hull__canopy", "hull__antenna", "hull__pitot", "hull__nose_wheel_l", "hull__nose_wheel_r", "hull__nose_axle", "hull__main_wheel_r", "hull__main_axle_r", "hull__fin_r", "hull__fin_cap_r", "nacelle_l__lamp", "nacelle_r__lamp",
                                "fan_r__blade1", "fan_r__tip1", "fan_r__blade2", "fan_r__tip2", "fan_l__blade3", "fan_l__tip3", "fan_l__tip0")
    return {"bones": [{"name": n, "parent": p, "at": list(at)} for n, p, at in bones], "attachments": att,
            "fx": [{"name": n, "bone": b, "at": list(at), "local": loc(b, at), "out": list(out), "for": k} for n, b, at, out, k in fx],
            "crew_points": {"grips": hold, "wheels": [], "seats": seats, "guns": []},
            "wreck_drops": [n for n in names if gone(n)], "wreck_only": []}
G["build"], G["rig"] = build, rig
G["main"]()

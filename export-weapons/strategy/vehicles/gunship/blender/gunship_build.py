# HAVOC 9 Strategy mode: the gunship (st_gunship), modelled and painted by script in Blender with the vehicles' library
# (../../lib/vehlib.py: the shape helpers, the noise, the letters and badges, the damage states).
#
#   blender --background --factory-startup --python-exit-code 1 --python gunship_build.py -- [--shape] [--out <folder>] [--work <folder>]
#   (or: node ../build/run.mjs ...)     --shape: the shape and flat colours only, for a quick look (seconds)
#
# Our own design: a twin-engined assault gunship on fixed wheels. A faceted hull with a stepped, see-through cockpit for two side by
# side, a turreted three-barrelled gun under the nose, stub wings before the doors with a rocket pod under each, wide open side doors
# with a machine gun and its gunner's seat each, a bench for two passengers at the cabin's back, five blades.
# GoldSrc's axes and units: origin on the ground under the rotor, +x the nose, +y the left, +z up, a player 72 tall.
#
# THREE TEXTURES. hull (the outside's sheet metal: one for every colour and damage), gear (guns, wheels, rotors, engines' pipes, the
# whole inside: one, and one burnt) and glass (additive: the crew is seen through it). Parts alike are unwrapped once ("twins": the
# blades, the wheels, the seats, the right gun, the right pod), so they share the picture.
# Shade in the corners (rays from every other texel) and bare metal on the real edges are baked in.
import os, sys, math, json
import numpy as np
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "lib"))
import bpy, bmesh
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree
import vehlib as V
from vehlib import part, loft, box, lathe, prism, xz_prism, add, sub, mul, norm, cross, dot, C, smooth, fbm, mix

NAME = "st_gunship"
ATLAS = 512
HUB = (0.0, 0.0, 136.0)
TAIL = (-250.0, 9.0, 118.0)
CHIN = (120.0, 0.0, 29.0)            # where the chin turret turns (yaw); its gun tilts at CHIN_P
CHIN_P = (120.0, 0.0, 20.5)
DOOR = (16.0, 26.5, 54.0)            # the left door gun's pin, on top of its column and right under its grips: the column turns here with the
                                     # gunner's seat on it, the gun tilts here; the right one is the same turned half round
BORE = 57.4                          # the door gun's barrel over the ground
POD = (79.0, 55.0, 30.0)             # the middle of the left rocket pod
FLOOR = 25.0
DOOR_X = (-30.0, 46.0)

INFO = {}                            # part name -> mat, den (how fine its picture is), twin of
def P(bone, name, zone, mat="gear", den=1.0, **k):
    p = part(bone, name, zone, **k)
    INFO[p["name"]] = {"mat": mat, "den": den}
    return p
TWINS = []                           # (new name, bone, of, matrix)
def twin(bone, name, of, m):
    TWINS.append((f"{bone}__{name}", bone, of, m))
def turn(axis, deg, at=(0, 0, 0)):
    return Matrix.Translation(at) @ Matrix.Rotation(math.radians(deg), 4, axis) @ Matrix.Translation(tuple(-c for c in at))
def move(*d):
    return Matrix.Translation(d)

# ------------------------------------------------------------------------------------------------ the hull: stations and their chines
# x: bottom z, half-width there; lower chine z, w; belt z, w; upper chine z, w; roof z, w; the roof's crown
ST = [
    (161, 45, 2.5, 47, 4.2, 50, 4.8, 53, 4.2, 54.5, 2.2, 0.3),
    (154, 38, 6, 42, 9, 48, 10.5, 54, 9.5, 57, 5, 0.5),
    (138, 30, 11, 36, 18, 48, 20.5, 57, 18, 60.5, 10, 0.6),
    (118, 25, 16, 32, 26, 52, 29, 60, 27, 63.5, 16, 0.8),
    (92, 19, 21, 27, 33, 55, 36, 78, 33, 94, 21, 1.2),
    (64, 16.5, 24, 25, 36, 56, 39, 79, 36, 98, 24, 1.5),
    (46, 16, 25, 25, 37, 56, 40, 80, 37, 99, 25, 1.5),
    (-30, 16, 25, 25, 37, 56, 40, 80, 37, 99, 25, 1.5),
    (-64, 21, 22, 30, 33.5, 57, 36.5, 80, 33.5, 98, 21, 1.4),
    (-92, 40, 13, 47, 22, 63, 25, 80, 23, 95, 13, 1.0),
    (-122, 64, 7.5, 68, 13, 77, 15, 87, 13.5, 94.5, 7.5, 0.7),
    (-180, 77, 5, 80, 9, 86, 10.5, 92, 9.5, 96.5, 5.5, 0.5),
    (-238, 84, 3.5, 86, 6.2, 90.5, 7, 95, 6.4, 98, 3.8, 0.3),
    (-262, 88, 2, 89.5, 4, 92, 4.5, 95, 4, 96.5, 2.4, 0.2),
]
SX = [s[0] for s in ST]
def ring(s, inset=0.0):
    x, zb, wb, z1, w1, z2, w2, z3, w3, zt, wr, cr = s
    i = inset
    half = [(0, zb + i), (wb, zb + i), (w1 - i, z1 + i * 0.4), (w2 - i, z2), (w3 - i, z3 - i * 0.2), (wr - i * 0.6, zt - i), (0, zt + cr - i)]
    pts = half + [(-y, z) for y, z in half[5:0:-1]]
    return [(x, y, z) for y, z in pts]
def at_x(x, k):
    """The hull's half section at x: k 0..5 the bottom's edge, the lower chine, the belt, the upper chine, the roof's edge: (y, z)."""
    xs, col = SX[::-1], lambda c: [s[c] for s in ST][::-1]
    return float(np.interp(x, xs, col(2 + 2 * k))), float(np.interp(x, xs, col(1 + 2 * k)))
def side_y(x, z):
    """The hull's half-width at x and height z."""
    zs, ys = [], []
    for k in range(5):
        y, zz = at_x(x, k)
        zs.append(zz); ys.append(y)
    return float(np.interp(z, zs, ys))
def skin(x, z, s=1, out=0.0):
    return (x, s * (side_y(x, z) + out), z)

WS0, WS1, WIN1 = SX.index(118), SX.index(92), SX.index(64)
DOOR0, DOOR1 = SX.index(46), SX.index(-30)
def is_glass(r, i):
    if r == WS0: return i in (3, 4, 5, 6, 7, 8)          # the windscreen and its quarter panes
    if r == WS1: return i in (3, 8)                      # the crew doors' windows
    return False
def is_door(r, i):
    return r == DOOR0 and i in (2, 3, 8, 9)

def skin_cells(p, rings, keep, out=True):
    """The quads of the hull's rings that keep(station, strip) takes; station r is from ring r to r + 1 (toward the tail)."""
    bm, vs = p["bm"], {}
    p["manual"] = True
    def v(r, i):
        i %= 12
        if (r, i) not in vs: vs[(r, i)] = bm.verts.new(rings[r][i])
        return vs[(r, i)]
    for r in range(len(rings) - 1):
        for i in range(12):
            if not keep(r, i): continue
            f = [v(r, i), v(r, i + 1), v(r + 1, i + 1), v(r + 1, i)]
            bm.faces.new(f[::-1] if out else f)
    return v

def rod(p, a, b, w, n=4, caps=True):
    """A straight bar from a to b, w wide (its half diagonal for four sides); n sides."""
    lathe(p, a, sub(b, a), [(0, w), (math.dist(a, b), w)], n=n, phase=math.pi / 4 if n == 4 else 0.0, cap0=caps, cap1=caps)
def beam(p, a, b, side, w, h):
    """A rectangular bar from a to b: w across `side`, h across the other way."""
    d = norm(sub(b, a)); s = norm(sub(side, mul(d, dot(side, d)))); u = cross(d, s)
    R = lambda c: [add(c, add(mul(s, w / 2 * i), mul(u, h / 2 * j))) for i, j in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
    loft(p, [R(a), R(b)])
def cbox(p, c, size, xf=lambda q: q):
    box(p, c[0] - size[0] / 2, c[0] + size[0] / 2, c[1] - size[1] / 2, c[1] + size[1] / 2, c[2] - size[2] / 2, c[2] + size[2] / 2, xf=xf)

# ------------------------------------------------------------------------------------------------ the parts
def build_hull():
    rings = [ring(s) for s in ST]
    b = P("hull", "body", "hull", "hull", crease=30)
    v = skin_cells(b, rings, lambda r, i: not is_glass(r, i) and not is_door(r, i))
    b["bm"].faces.new([v(0, i) for i in range(12)])                    # the nose's tip
    b["bm"].faces.new([v(len(rings) - 1, i) for i in range(11, -1, -1)])
    g = P("hull", "canopy", "glass", "glass", crease=20)
    skin_cells(g, rings, is_glass)
    # the inside: walls and roof from the cockpit's front to the cabin's back wall, seen through the doors and the glass
    i0, i1 = WS0, SX.index(-64)
    inner = [ring(s, 2.2) for s in ST[i0:i1 + 1]]
    ln = P("hull", "liner", "liner", den=0.55, crease=30)
    v = skin_cells(ln, inner, lambda r, i: 2 <= i <= 9 and not is_glass(r + i0, i) and not is_door(r + i0, i), out=False)
    bk = P("hull", "bulkhead", "liner", den=0.55)
    last = inner[-1]
    bk["manual"] = True
    bk["bm"].faces.new([bk["bm"].verts.new(last[i]) for i in range(10, 1, -1)])
    fl = P("hull", "floor", "floor", den=0.6)
    fl["manual"] = True
    edge = [(x, side_y(x, FLOOR + 2) - 1.4) for x in (-62, -30, 46, 64, 92, 112)]
    fl["bm"].faces.new([fl["bm"].verts.new((x, -y, FLOOR)) for x, y in edge] + [fl["bm"].verts.new((x, y, FLOOR)) for x, y in reversed(edge)])
    # the frames: round the glass, round the doors
    fr = lambda name: P("hull", name, "trim", den=0.8, smooth=False)
    pts = lambda r, i: ring(ST[r])[i % 12]
    k = 0
    for a, c in [((WS0, 6), (WS1, 6)), ((WS0, 5), (WS1, 5)), ((WS0, 7), (WS1, 7)), ((WS0, 4), (WS1, 4)), ((WS0, 8), (WS1, 8)),
                 ((WS1, 5), (WS1, 7)), ((WS1, 4), (WS1, 5)), ((WS1, 7), (WS1, 8)), ((WS1, 3), (WS1, 4)), ((WS1, 8), (WS1, 9)),
                 ((WS1, 4), (WIN1, 4)), ((WS1, 8), (WIN1, 8)), ((WIN1, 3), (WIN1, 4)), ((WIN1, 8), (WIN1, 9)), ((WS1, 3), (WIN1, 3)), ((WS1, 9), (WIN1, 9)),
                 ((WS0, 3), (WS1, 3)), ((WS0, 9), (WS1, 9)), ((WS0, 4), (WS0, 5)), ((WS0, 5), (WS0, 7)), ((WS0, 7), (WS0, 8))]:
        p = fr(f"pane{k}"); k += 1
        rod(p, pts(*a), pts(*c), 1.15, caps=False)
    for s in (1, -1):
        t = "l" if s > 0 else "r"
        for nm, x in (("fore", DOOR_X[1]), ("aft", DOOR_X[0])):
            for j, (z0, z1) in enumerate(((25, 56), (56, 80))):
                p = fr(f"jamb_{nm}_{t}{j}")
                beam(p, skin(x, z0, s, -1.0), skin(x, z1, s, -1.0), (1, 0, 0), 2.6, 3.4)
        p = fr(f"door_top_{t}"); beam(p, skin(-32, 80, s, -0.6), skin(48, 80, s, -0.6), (0, 0, 1), 3.0, 3.6)
        p = fr(f"door_sill_{t}"); beam(p, skin(-32, 25, s, -0.8), skin(48, 25, s, -0.8), (0, 0, 1), 2.4, 4.6)
        # the sliding door, open, slid back along the hull on its rails, its own window in it
        d = P("hull", f"slide_door_{t}", "door", "hull", smooth=False)
        X0, X1 = -84, -34
        def lay(x0, x1, z0, z1, o0, o1, part_):
            grid = [(z, [(x, z) for x in (x0, x1)]) for z in (z0, 56, z1)] if z0 < 56 < z1 else [(z, [(x, z) for x in (x0, x1)]) for z in (z0, z1)]
            outer = [skin(x0, z, s, o1) for z, _ in grid] + [skin(x1, z, s, o1) for z, _ in reversed(grid)]
            inner_ = [skin(x0, z, s, o0) for z, _ in grid] + [skin(x1, z, s, o0) for z, _ in reversed(grid)]
            loft(part_, [inner_, outer])
        # (the door follows the hull's side between two stations, so it lies flat on it)
        lay(-63, -34, 29, 78, 0.4, 2.0, d)
        w = P("hull", f"slide_window_{t}", "pane", den=0.7, smooth=False)
        lay(-57, -40, 58, 74, 1.9, 2.4, w)
        r = fr(f"rail_{t}"); beam(r, skin(-64, 81, s, 1.2), skin(46, 81, s, 1.2), (0, 0, 1), 1.6, 2.0)
        h = P("hull", f"door_handle_{t}", "black", smooth=False); lay(-38, -36, 50, 57, 1.9, 3.0, h)
    # armour plates bolted beside the cockpit, steps below them, the nose's hatch, the wire cutter, the pitot tubes, the antennas
    for s in (1, -1):
        t = "l" if s > 0 else "r"
        a = P("hull", f"armour_{t}", "armour", "hull", smooth=False)
        o = lambda off: [skin(x, z, s, off) for x, z in ((60, 31), (60, 52), (88, 52), (96, 47), (96, 33), (92, 31))]
        loft(a, [o(0.2), o(1.6)])
        e = fr(f"step_{t}"); beam(e, skin(76, 26, s, 0), add(skin(76, 26, s, 0), (0, s * 7, -2)), (1, 0, 0), 9, 1.2)
        q = P("hull", f"pitot_{t}", "black", smooth=False); rod(q, (150, s * 7, 55), (168, s * 7.5, 56), 0.45)
    p = P("hull", "wire_cutter", "black", smooth=False)
    xz_prism(p, [(96, 92.5), (84, 95.5), (80, 107), (85, 107), (91, 99)], -0.5, 0.5)
    p = P("hull", "antenna_blade", "black", smooth=False)
    xz_prism(p, [(-128, 95), (-140, 95.5), (-146, 108), (-141, 108)], -0.6, 0.6)
    p = P("hull", "antenna", "antenna"); rod(p, (-150, 5, 94), (-168, 9, 128), 0.35, n=4)
    for s in (1, -1):
        p = P("hull", f"flare_box_{'l' if s > 0 else 'r'}", "flares", den=1.2, smooth=False)
        beam(p, skin(-114, 74, s, 1.0), skin(-97, 68, s, 1.0), (0, 0, 1), 8, 3.4)
    # the sensor ball under the nose's tip
    p = P("hull", "sensor_neck", "dark"); lathe(p, (148, 0, 37), (0, 0, -1), [(0, 4.2), (3, 3.6)], n=10)
    p = P("hull", "sensor", "sensor", den=1.4); lathe(p, (142.6, 0, 31.6), (1, 0, 0), [(0, 2.6), (2, 4.6), (5.4, 5.4), (8.8, 4.6), (10, 3.4)], n=10)

def build_top():
    # two engines side by side on the roof, the gearbox's fairing between them, the pipes turned out at the back
    prof = [(47, 6.4, 107.5, 6.4), (43, 8.0, 107.8, 8.2), (22, 9.8, 108, 10.2), (-24, 10.2, 108, 10.6), (-46, 8.6, 107.4, 9.0), (-58, 6.0, 106.8, 6.4)]
    def cowl(name, y):
        p = P("hull", name, "cowl", "hull", crease=34)
        loft(p, [[(x, y + hw * math.copysign(abs(math.cos(a)) ** 0.75, math.cos(a)), z + hh * math.copysign(abs(math.sin(a)) ** 0.75, math.sin(a)))
                  for a in [math.pi / 8 + 2 * math.pi * k / 12 for k in range(12)]] for x, hw, z, hh in prof])
    cowl("engine_l", 15.0); cowl("engine_r", -15.0)
    p = P("hull", "intake_l", "intake", den=1.2)
    lathe(p, (46.4, 15, 107.5), (1, 0, 0), [(0, 6.6), (2.6, 6.9), (3.2, 6.1), (0.6, 5.2), (0.5, 2.4), (4.0, 0.3)], n=12, cap0=False)
    twin("hull", "intake_r", "hull__intake_l", move(0, -30, 0))
    for s in (1, -1):
        t = "l" if s > 0 else "r"
        d = norm((-0.75, s * 0.62, 0.22))
        p = P("hull", f"exhaust_{t}", "exhaust", den=1.1)
        lathe(p, (-48, s * 18, 108), d, [(0, 5.6), (17, 6.6), (17.2, 5.7), (6, 4.6)], n=12, cap0=False)
    p = P("hull", "spine", "cowl", "hull", crease=34)
    sec = lambda x, w, zt: [(x, -w, 96), (x, w, 96), (x, w * 0.92, zt - 4), (x, w * 0.5, zt), (x, -w * 0.5, zt), (x, -w * 0.92, zt - 4)]
    loft(p, [sec(36, 5, 104), sec(20, 8, 119), (sec(-14, 9, 123)), sec(-52, 8, 116), sec(-90, 5, 104), sec(-118, 3, 97.6)])
    # the mast, the swash plate and its rods, the hub
    p = P("hull", "mast", "steel"); lathe(p, (0, 0, 120), (0, 0, 1), [(0, 6.5), (3, 3.2), (12, 3.2)], n=10, cap0=False, cap1=False)
    p = P("hull", "swash", "steel"); lathe(p, (0, 0, 125.2), (0, 0, 1), [(0, 8.8), (2.6, 8.8)], n=14)
    p = P("rotor", "hub", "hub"); lathe(p, (0, 0, 131), (0, 0, 1), [(0, 5.5), (1.6, 8.6), (6.5, 8.6), (8.6, 4.4)], n=15)
    p = P("rotor", "grip0", "hub", smooth=False)
    R = lambda x, w, h: [(x, -w, 135.6 - h), (x, w, 135.6 - h), (x, w, 135.6 + h), (x, -w, 135.6 + h)]
    loft(p, [R(7, 3.4, 2.6), R(18, 3.0, 2.0), R(27, 4.2, 1.4)])
    p = P("rotor", "link0", "steel", smooth=False); rod(p, (11, 5.0, 126), (12, 4.6, 134), 0.8)
    # a blade: a thin wing section, its root narrow, its tip swept back; it hangs a little toward the tip
    p = P("rotor", "blade0", "blade", den=0.62, smooth=False)
    B = lambda r, lead, trail, z, h: [(r, trail, z), (r, lead * 0.55, z - h), (r, lead, z), (r, lead * 0.45, z + h)]
    loft(p, [B(24, 3.4, -3.6, 135.6, 0.9), B(36, 6.4, -7.0, 135.5, 1.1), B(130, 6.2, -6.8, 134.4, 0.9), B(214, 6.0, -6.6, 132.8, 0.7), B(230, 1.6, -7.6, 132.4, 0.4)])
    for k in range(1, 5):
        for n in ("grip", "link", "blade"):
            twin("rotor", f"{n}{k}", f"rotor__{n}0", turn("Z", 72 * k))

def build_tail():
    fin = P("hull", "fin", "fin", "hull", crease=30)
    # a swept fin with a wing's section: (x lead, x trail, z), thick in the middle
    F = lambda xl, xt, z, h: [(xl, 0, z), (xl + (xt - xl) * 0.35, h, z), (xt, 0.3, z), (xt, -0.3, z), (xl + (xt - xl) * 0.35, -h, z)]
    loft(fin, [F(-196, -262, 94, 3.4), F(-226, -266, 110, 3.0), F(-240, -272, 128, 2.4), F(-255, -276, 143, 1.6)])
    v = P("hull", "fin_low", "fin", "hull", crease=30)
    loft(v, [F(-222, -258, 90, 2.4), F(-238, -262, 72, 1.4)])
    tp = P("hull", "tailplane", "tailplane", "hull", crease=30)
    W = lambda y, xl, xt, h: [(xl, y, 91.5), (xl + (xt - xl) * 0.35, y, 91.5 + h), (xt, y, 91.7), (xl + (xt - xl) * 0.35, y, 91.5 - h)]
    loft(tp, [W(-44, -212, -232, 1.0), W(-6, -200, -234, 1.8), W(6, -200, -234, 1.8), W(44, -212, -232, 1.0)])
    for s in (1, -1):
        e = P("hull", f"endplate_{'l' if s > 0 else 'r'}", "fin", "hull", smooth=False)
        xz_prism(e, [(-204, 88), (-236, 84), (-243, 104), (-222, 106)], s * 44 - 0.7, s * 44 + 0.7)
    p = P("hull", "tail_box", "steel"); lathe(p, (TAIL[0], 1.5, TAIL[2]), (0, 1, 0), [(0, 6.4), (4.4, 5.6), (6.4, 3.0)], n=10)
    p = P("tailrotor", "hub", "hub"); lathe(p, (TAIL[0], 7.6, TAIL[2]), (0, 1, 0), [(0, 4.2), (2.6, 4.2), (4.0, 1.6)], n=10)
    p = P("tailrotor", "blade0", "tblade", den=0.8, smooth=False)
    X, Y, Z = TAIL
    B = lambda r, a, b, h: [(X + a, Y - 0.3, Z + r), (X + a * 0.3, Y + h, Z + r), (X + b, Y + 0.3, Z + r), (X + a * 0.3, Y - h, Z + r)]
    loft(p, [B(3, 1.6, -1.6, 0.8), B(9, 3.2, -3.4, 0.7), B(30, 3.0, -3.2, 0.5), B(33, 1.6, -2.4, 0.3)])
    for k in range(1, 4):
        twin("tailrotor", f"blade{k}", "tailrotor__blade0", turn("Y", 90 * k, TAIL))
    p = P("hull", "tail_lamp", "lamp_red", smooth=False); cbox(p, (-263.5, 0, 92.5), (2.4, 2.2, 3.4))
    p = P("hull", "beacon", "lamp_red"); lathe(p, (-84, 0, 104), (0, 0, 1), [(0, 2.2), (2.2, 1.8), (3.2, 0.7)], n=6)

def build_gear():
    # the wheels: two at the nose, one a side at the back on a braced leg
    def wheel(bone, name, c, r, w):
        p = P(bone, name, "tyre", den=1.2, crease=50)
        lathe(p, (c[0], c[1] - w / 2, c[2]), (0, 1, 0), [(0, r * 0.80), (w * 0.2, r), (w * 0.8, r), (w, r * 0.80)], n=14)
        return p["name"]
    a = wheel("hull", "nose_wheel_l", (82, 4.6, 7.5), 7.5, 4.6)
    twin("hull", "nose_wheel_r", a, move(0, -9.2, 0))
    m = wheel("hull", "main_wheel_l", (-46, 47, 9.5), 9.5, 6.6)
    twin("hull", "main_wheel_r", m, turn("Z", 180, (-46, 0, 0)))
    p = P("hull", "nose_axle", "steel"); lathe(p, (82, -7.8, 7.5), (0, 1, 0), [(0, 1.3), (15.6, 1.3)], n=6)
    p = P("hull", "nose_leg", "steel"); lathe(p, (82, 0, 7.5), (0.1, 0, 1), [(0, 1.5), (5, 1.5), (5.2, 2.3), (14, 2.3)], n=8)
    p = P("hull", "nose_brace", "dark", smooth=False); beam(p, (82, 0, 11), (98, 0, 24), (0, 1, 0), 2.2, 1.2)
    for s in (1, -1):
        t = "l" if s > 0 else "r"
        p = P("hull", f"main_arm_{t}", "dark", smooth=False); beam(p, (-24, s * 31, 21), (-46, s * 43, 9.5), (0, 0, 1), 3.4, 2.4)
        p = P("hull", f"main_arm_b_{t}", "dark", smooth=False); beam(p, (-52, s * 28, 23), (-46, s * 43, 9.5), (0, 0, 1), 2.6, 2.0)
        p = P("hull", f"main_leg_{t}", "steel"); lathe(p, (-46, s * 42.5, 9.5), sub((-46, s * 35, 40), (-46, s * 42.5, 9.5)), [(0, 1.5), (13, 1.5), (13.2, 2.4), (31, 2.4)], n=8)
        p = P("hull", f"main_axle_{t}", "steel"); lathe(p, (-46, s * 41, 9.5), (0, s, 0), [(0, 2.2), (10.4, 2.0), (11, 1.0)], n=8)

def build_wings():
    for s in (1, -1):
        t = "l" if s > 0 else "r"
        w = P("hull", f"wing_{t}", "wing", "hull", crease=30)
        S = lambda y, xl, xt, z, h: [(xl, s * y, z), (xl + (xt - xl) * 0.3, s * y, z + h), (xt, s * y, z + 0.4), (xt, s * y, z - 0.4), (xl + (xt - xl) * 0.3, s * y, z - h)]
        loft(w, [S(34, 94, 60, 46.5, 2.6), S(62, 88, 66, 44.5, 1.8)])
        p = P("hull", f"wing_brace_{t}", "steel", smooth=False); beam(p, (79, s * 35.5, 29), (78, s * 50, 43.6), (1, 0, 0), 3.0, 1.3)
        p = P("hull", f"wing_lamp_{t}", "lamp_red" if s > 0 else "lamp_green", smooth=False); cbox(p, (84, s * 62.6, 44.5), (4.0, 1.4, 1.4))
        p = P("hull", f"pylon_{t}", "dark", smooth=False)
        xz_prism(p, [(92, 44.4), (66, 44.4), (68, 37.5), (90, 37.5)], s * POD[1] - 1.5, s * POD[1] + 1.5)
    x, y, z = POD
    p = P("hull", "pod_l", "pod", "hull", crease=34)
    lathe(p, (x - 27, y, z), (1, 0, 0), [(0, 5.4), (6, 8.6), (52, 8.6)], n=14, cap1=False)
    p = P("hull", "pod_face_l", "podface", den=1.8)
    lathe(p, (x + 25, y, z), (1, 0, 0), [(0, 8.6), (1.0, 8.2), (0.2, 7.6)], n=14, cap0=False)
    p = P("hull", "rockets_l", "rocket", den=1.6)
    for k in range(7):
        a = 2 * math.pi * k / 6
        dy, dz = (0, 0) if k == 6 else (5.0 * math.cos(a), 5.0 * math.sin(a))
        lathe(p, (x + 24.6, y + dy, z + dz), (1, 0, 0), [(0, 1.75), (2.0, 1.6), (5.0, 0.3)], n=5, cap0=False)
    for n in ("pod", "pod_face", "rockets"):
        twin("hull", f"{n}_r", f"hull__{n}_l", move(0, -2 * y, 0))

def build_chin():
    x, y, z = CHIN
    p = P("hull", "chin_ring", "dark"); lathe(p, (x, 0, 25), (0, 0, 1), [(0, 9.6), (4, 9.6)], n=14)
    p = P("chin_yaw", "chin_drum", "gun"); lathe(p, (x, 0, 25.6), (0, 0, -1), [(0, 8.6), (3.6, 8.6), (5.0, 7.0)], n=14)
    for s in (1, -1):
        p = P("chin_yaw", f"chin_cheek_{'l' if s > 0 else 'r'}", "gun", smooth=False)
        xz_prism(p, [(x - 6.5, 24), (x - 5, 16.5), (x + 3, 15.5), (x + 6.5, 19), (x + 6.5, 24)], s * 5.8 - 0.9, s * 5.8 + 0.9)
    x, y, z = CHIN_P
    p = P("chin_pitch", "chin_block", "gun", bevel=0.7, smooth=False); box(p, x - 8, x + 10, -4.4, 4.4, z - 4.2, z + 3.6)
    p = P("chin_pitch", "chin_sleeve", "gun"); lathe(p, (x + 9.5, 0, z), (1, 0, 0), [(0, 3.6), (7, 3.2), (7.4, 2.4)], n=10)
    p = P("chin_pitch", "chin_barrels", "gun", den=1.1)
    for k in range(3):
        a = math.pi / 2 + 2 * math.pi * k / 3
        lathe(p, (x + 12, 1.5 * math.cos(a), z + 1.5 * math.sin(a)), (1, 0, 0), [(0, 0.85), (27, 0.85)], n=6)
    p = P("chin_pitch", "chin_clamp", "gun"); lathe(p, (x + 30, 0, z), (1, 0, 0), [(0, 2.7), (2.4, 2.7)], n=10)
    p = P("chin_pitch", "chin_clamp_b", "gun"); lathe(p, (x + 36.4, 0, z), (1, 0, 0), [(0, 2.8), (2.4, 2.8)], n=10)

def build_door_gun():
    X, Y, Z = DOOR
    # the column's foot, fixed on the floor; the column turns in it and carries the gunner's seat (build_inside)
    p = P("hull", "pintle_l", "dark", den=1.2); lathe(p, (X, Y, FLOOR), (0, 0, 1), [(0, 4.6), (1.0, 4.2), (1.0, 2.4)], n=8, cap0=False, cap1=False)
    y = "door_l_yaw"; g = "door_l_pitch"
    p = P(y, "gun_column", "dark", den=1.2); lathe(p, (X, Y, FLOOR), (0, 0, 1), [(0, 1.8), (25.0, 1.7), (25.2, 2.5), (26.6, 2.5)], n=8, cap0=False)
    p = P(y, "gun_cradle", "gun", den=1.6, smooth=False)
    cbox(p, (X, Y, Z - 2.6), (5.8, 3.0, 0.8))
    for s in (1, -1): cbox(p, (X + s * 2.5, Y, Z - 0.7), (0.8, 3.0, 3.8))
    p = P(g, "gun_arm", "gun", den=1.6, smooth=False)
    prism(p, [(X - 1.7, Y - 1.4, Z - 1.0), (X - 1.7, Y + 13.0, Z - 0.4), (X - 1.7, Y + 13.0, BORE - 2.4), (X - 1.7, Y + 3.8, BORE - 2.4), (X - 1.7, Y - 1.4, Z + 1.0)], (3.4, 0, 0))
    p = P(g, "gun_pin", "steel"); lathe(p, (X - 3.6, Y, Z), (1, 0, 0), [(0, 0.9), (7.2, 0.9)], n=8)
    # the gun, along +y, all of it in front of its grips, which are over the pin
    Y, Z = Y + 14.2, BORE - 0.3
    M = 1.9
    def G(name, zone="gun", **k): return P(g, name, zone, den=k.pop("den", M), **k)
    p = G("gun_receiver", bevel=0.35, smooth=False); box(p, X - 2.5, X + 2.5, Y - 10, Y + 5, Z - 2.6, Z + 2.4)
    p = G("gun_cover", bevel=0.3, smooth=False); box(p, X - 2.2, X + 2.2, Y - 8, Y + 3.4, Z + 2.3, Z + 3.7)
    p = G("gun_jacket", "jacket"); lathe(p, (X, Y + 4.8, Z + 0.3), (0, 1, 0), [(0, 1.9), (0.4, 1.7), (14, 1.6), (14.4, 1.0)], n=10)
    p = G("gun_barrel"); lathe(p, (X, Y + 18, Z + 0.3), (0, 1, 0), [(0, 0.9), (8.6, 0.85), (8.8, 1.5), (12.8, 1.7), (13.0, 0.8)], n=8)
    p = G("gun_sight", smooth=False); cbox(p, (X, Y + 17.4, Z + 3.0), (0.5, 1.0, 3.2))
    p = G("gun_ring_sight", "steel", smooth=False)                      # the ring he looks through: on a post, its middle 11 over the barrel
    rod(p, (X, Y - 6.4, Z + 3.4), (X, Y - 6.4, Z + 7.4), 0.55)
    lathe(p, (X, Y - 6.7, Z + 11.2), (0, 1, 0), [(0, 3.3), (0, 4.0), (0.7, 4.0), (0.7, 3.3), (0, 3.3)], n=12, cap0=False, cap1=False)
    p = G("gun_plate", smooth=False); cbox(p, (X, Y - 10.4, Z), (6.4, 0.9, 5.6))
    p = G("gun_grips", "rubber")
    for s in (1, -1): lathe(p, (X + s * 3.6, Y - 14.2, Z - 2.9), (0, 0, 1), [(0, 1.05), (5.8, 1.05)], n=7)
    p = G("gun_arms", "steel", smooth=False)
    for s in (1, -1):
        for zz in (-2.5, 2.5): beam(p, (X + s * 2.4, Y - 10.6, Z + zz), (X + s * 3.6, Y - 14.4, Z + zz * 1.08), (0, 0, 1), 0.8, 0.8)
    p = G("gun_trigger", "steel", smooth=False); cbox(p, (X, Y - 11.6, Z + 0.4), (1.8, 1.6, 0.7))
    p = G("gun_ammo", "ammo", smooth=False, den=1.3); box(p, X + 4.6, X + 11.6, Y - 6.6, Y + 3.0, Z - 8.4, Z - 0.6)
    p = G("gun_ammo_arm", "steel", smooth=False); cbox(p, (X + 3.8, Y - 2, Z - 3.2), (3.0, 3.0, 1.2))
    p = G("gun_belt", "belt", smooth=False)
    pts = [(X + 8.4, Z - 0.8), (X + 7.8, Z + 1.6), (X + 5.4, Z + 2.4), (X + 2.0, Z + 1.4)]
    for a, b in zip(pts, pts[1:]): beam(p, (a[0], Y - 2.4, a[1]), (b[0], Y - 2.4, b[1]), (0, 1, 0), 4.6, 0.9)
    half = turn("Z", 180, (X, 0, 0))
    twin("hull", "pintle_r", "hull__pintle_l", half)
    for q in list(V.PARTS):
        if q["bone"] in (y, g):
            twin(q["bone"].replace("_l_", "_r_"), q["name"].split("__")[1], q["name"], half)

SEATS = []
def build_inside():
    # one bucket seat, made at the pilot's place facing the nose; the others are its twins. The door gunners' hang on their guns' columns
    def seat(name, at, face, head, bone="hull"):
        SEATS.append((name, at, face, bone))
        if len(SEATS) == 1:
            x, y, z = at
            p = P("hull", "seat_pan0", "seat", den=0.75, smooth=False); box(p, x - 8.5, x + 9.5, y - 9, y + 9, 35.5, 39)
            p = P("hull", "seat_back0", "seat", den=0.75, smooth=False)
            box(p, x - 13.0, x - 9.8, y - 9, y + 9, 36, 66, xf=lambda q: (q[0] - (q[2] - 36) * 0.07, q[1], q[2]))
            p = P("hull", "seat_frame0", "dark", den=0.5, smooth=False)
            box(p, x - 7, x + 7, y - 6.5, y + 6.5, FLOOR, 35.5, bottom=False, top=False)
            p = P("hull", "seat_head0", "seat", den=0.75, smooth=False); box(p, x - 16.8, x - 14.2, y - 4.5, y + 4.5, 68, 76)
        else:
            k = len(SEATS) - 1
            a = SEATS[0][1]
            m = Matrix.Translation(at) @ Matrix.Rotation(math.radians(face), 4, "Z") @ Matrix.Translation((-a[0], -a[1], -a[2]))
            for n in ("pan", "back", "frame") + (("head",) if head else ()):
                twin("hull", f"seat_{n}{k}", f"hull__seat_{n}0", m)
    def swing_seat(name, s):
        """A door gunner's seat (s 1 the left door), narrower, on an arm of the gun's column, with a plate for his feet."""
        X, Y = DOOR[0], DOOR[1]
        SEATS.append((name, (X, s * 13.0, 39), 90 * s, "door_l_yaw" if s > 0 else "door_r_yaw"))
        if s < 0:
            for n in ("pan", "back", "arm", "foot"): twin("door_r_yaw", f"seat_{n}", f"door_l_yaw__seat_{n}", turn("Z", 180, (X, 0, 0)))
            return
        h = Y - 16.5          # the hips' y: 16.5 behind the grips
        p = P("door_l_yaw", "seat_pan", "seat", den=0.75, smooth=False); box(p, X - 7.4, X + 7.4, h - 5.5, h + 12, 35.5, 39, xf=lambda q: (q[0], q[1], q[2] + max(0.0, q[1] - h) * 0.13))
        p = P("door_l_yaw", "seat_back", "seat", den=0.75, smooth=False); box(p, X - 7.2, X + 7.2, h - 9.2, h - 6.2, 36, 64)
        p = P("door_l_yaw", "seat_arm", "dark", den=0.6, smooth=False); box(p, X - 2.2, X + 2.2, h - 4, Y - 1.0, 32.4, 35.5)
        p = P("door_l_yaw", "seat_foot", "dark", den=0.7, smooth=False); box(p, X - 9, X + 9, Y - 3.5, Y + 7, FLOOR + 0.4, FLOOR + 1.3)
    # hips: x, y, the seat's top; the way the seat faces (degrees, 0 the nose)
    seat("pilot", (72, 17, 39), 0, True)
    seat("gunner", (72, -17, 39), 0, True)
    swing_seat("door_l", 1)
    swing_seat("door_r", -1)
    seat("passenger_l", (-46, 15, 39), 0, False)
    seat("passenger_r", (-46, -15, 39), 0, False)
    p = P("hull", "dash", "dash", den=1.1, smooth=False)
    prism(p, [(112, -23, 34), (102, -23, 38), (100, -23, 52), (106, -23, 58.5), (114, -22, 60)], (0, 46, 0))
    p = P("hull", "console", "console", den=1.0, smooth=False); prism(p, [(103, -4.5, 25.2), (74, -4.5, 25.2), (76, -4.5, 37), (100, -4.5, 43)], (0, 9, 0))
    p = P("hull", "overhead", "console", den=1.0, smooth=False); cbox(p, (80, 0, 92.5), (20, 12, 2.6))
    for s, t in ((1, "l"), (-1, "r")):
        p = P("hull", f"stick_{t}", "black", den=0.9)
        y = s * 17
        for a, b in (((89, y, 25), (84, y, 38)), ((84, y, 38), (83, y, 46.5))): rod(p, a, b, 0.7, n=5)
        lathe(p, (83, y, 46), (-0.1, 0, 1), [(0, 1.0), (4.4, 1.2), (5.0, 0.8)], n=6)
        p = P("hull", f"collective_{t}", "black", den=0.9); rod(p, (61, y + 11, 30), (72.8, y + 11, 48.8), 0.7, n=5)
        lathe(p, (70.6, y + 11, 45.3), (0.53, 0, 0.85), [(0, 1.1), (5.4, 1.1)], n=6)
    # the ammunition for the door guns between the gunners' seats, a first-aid box and a fire bottle on the back wall
    p = P("hull", "ammo_stack", "ammo", den=0.9, smooth=False); box(p, 32, 44, -9, 9, FLOOR, 34)
    p = P("hull", "aid_box", "aid", den=1.0, smooth=False); cbox(p, (-60, 0, 66), (3.4, 11, 9))
    p = P("hull", "bottle", "bottle", den=0.8); lathe(p, (-58, 26, 44), (0, 0, 1), [(0, 2.4), (11, 2.4), (13, 1.0), (15, 1.0)], n=8)

def build_wreck_only():
    p = P("rotor", "stub0", "blade", den=0.62, smooth=False)
    B = lambda r, lead, trail, z, h: [(r, trail, z), (r, lead * 0.55, z - h), (r, lead, z), (r, lead * 0.45, z + h)]
    loft(p, [B(24, 3.4, -3.6, 135.6, 0.9), B(36, 6.4, -7.0, 135.5, 1.1), B(74, 6.2, -6.8, 133.0, 0.9), B(88, 3.0, -5.8, 129.0, 0.6)])
    twin("rotor", "stub2", "rotor__stub0", turn("Z", 144))
    p = P("root", "fallen_blade", "blade", den=0.62, smooth=False)
    B = lambda x, y, z: [(x - 6, y, z), (x, y, z - 0.6), (x + 6, y, z), (x, y, z + 1.0)]
    loft(p, [B(30, -70, 1.2), B(24, -130, 2.6), B(10, -196, 1.2)])

def build():
    build_hull(); build_top(); build_tail(); build_gear(); build_wings(); build_chin(); build_door_gun(); build_inside(); build_wreck_only()

# ------------------------------------------------------------------------------------------------ objects, UVs, bakes
_finish = V.finish
def finish(p):
    if p.get("manual"):
        bmesh.ops.remove_doubles(p["bm"], verts=p["bm"].verts, dist=0.01)
        return
    _finish(p)
V.finish = finish

def make_objects():
    objs = V.build_objects()
    by = {o.name: o for o in objs}
    for o in objs: o["mat"], o["den"] = INFO[o.name]["mat"], INFO[o.name]["den"]
    return objs, by
def make_twins(by):
    out = []
    for name, bone, of, m in TWINS:
        src = by[of]
        me = src.data.copy(); me.transform(m); me.update()
        o = bpy.data.objects.new(name, me)
        for k in ("zone", "mat", "den", "track"): o[k] = src[k]
        o["bone"] = bone
        bpy.context.scene.collection.objects.link(o)
        out.append(o)
    return out

def unwrap(objs, angle=46):
    """Every island at the same scale times its object's `den`, packed into one square."""
    bpy.ops.object.select_all(action="DESELECT")
    for o in objs:
        if not o.data.uv_layers: o.data.uv_layers.new(name="UVMap")
        o.select_set(True)
    bpy.context.view_layer.objects.active = objs[0]
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.smart_project(angle_limit=math.radians(angle), island_margin=0.0, area_weight=0.0, correct_aspect=True, scale_to_bounds=False)
    bpy.ops.uv.average_islands_scale()
    bpy.ops.object.mode_set(mode="OBJECT")
    for o in objs:
        for l in o.data.uv_layers.active.data: l.uv = l.uv * o["den"]
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.select_all(action="SELECT")
    # the packer's ways differ a lot from shape to shape: the one that leaves the islands largest is kept
    o = max(objs, key=lambda q: sum(f.area for f in q.data.polygons)); at = np.argmax([f.area for f in o.data.polygons])
    def size():
        bpy.ops.object.mode_set(mode="OBJECT")
        uv = [o.data.uv_layers.active.data[i].uv for i in o.data.polygons[at].loop_indices]
        a = abs(sum(uv[i - 1][0] * uv[i][1] - uv[i][0] * uv[i - 1][1] for i in range(len(uv))))
        bpy.ops.object.mode_set(mode="EDIT")
        return a
    ways = [dict(shape_method=a, margin_method=b) for a in ("CONCAVE", "CONVEX") for b in ("FRACTION", "SCALED")]
    pack = lambda w: bpy.ops.uv.pack_islands(rotate=True, margin=0.0022, **w)
    best = max(ways, key=lambda w: (pack(w), size())[1])
    pack(best)
    print("packed", best)
    bpy.ops.object.mode_set(mode="OBJECT")

def glass_uv(o):
    if not o.data.uv_layers: o.data.uv_layers.new(name="UVMap")
    uv = o.data.uv_layers.active.data
    for l in o.data.loops:
        x, y, z = o.data.vertices[l.vertex_index].co
        uv[l.index].uv = ((x - 62 + y * 0.12) / 64.0 + 0.02, (z - 48) / 54.0)

def shade(s, blockers, rays=20, reach=26.0):
    """How open each texel is to its surroundings (0 shut in, 1 open): rays over the hemisphere, one texel in four asked."""
    co, tri = [], []
    for o in blockers:
        n = len(co)
        co += [tuple(v.co) for v in o.data.vertices]
        o.data.calc_loop_triangles()
        tri += [tuple(n + i for i in t.vertices) for t in o.data.loop_triangles]
    tree = BVHTree.FromPolygons(co, tri)
    ys, xs = np.nonzero(s.filled)
    key = ((ys // 2).astype(np.int64) * 4096 + xs // 2) * 4096 + s.oi
    _, first, inv = np.unique(key, return_index=True, return_inverse=True)
    g = (1 + 5 ** 0.5) / 2
    i = np.arange(rays) + 0.5
    ph, zz = 2 * np.pi * i / g, 1 - i / rays * 0.96
    base = np.stack([np.cos(ph) * np.sqrt(1 - zz * zz), np.sin(ph) * np.sqrt(1 - zz * zz), zz], 1)
    out = np.zeros(len(first), np.float32)
    for j, t in enumerate(first):
        n = s.n[t]
        h = np.array([0, 0, 1.0]) if abs(n[2]) < 0.9 else np.array([1.0, 0, 0])
        u = np.cross(n, h); u /= np.linalg.norm(u) + 1e-9
        w = np.cross(n, u)
        D = base[:, :1] * u + base[:, 1:2] * w + base[:, 2:] * n
        at = Vector((s.p[t] + n * 0.15).tolist())
        hit = 0.0
        for d in D.tolist():
            r = tree.ray_cast(at, Vector(d), reach)
            if r[0] is not None: hit += 1.0 - 0.5 * (r[3] / reach)
        out[j] = 1 - hit / rays
    # softened over the neighbouring texels of the same part, so the one-in-four asking does not show as teeth along the edges
    H = np.zeros(s.filled.shape, np.float32); H[s.filled] = out[inv]
    O = np.full(s.filled.shape, -1, np.int64); O[s.filled] = s.oi
    N = np.zeros(s.filled.shape + (3,), np.float32); N[s.filled] = s.n
    for _ in range(2):
        total, weight = np.zeros_like(H), np.zeros_like(H)
        for dy in (-1, 0, 1):
            for dx in (-1, 0, 1):
                h, o, n = (np.roll(np.roll(a, dy, 0), dx, 1) for a in (H, O, N))
                same = (o == O) & (O >= 0) & ((n * N).sum(2) > 0.7)
                total += h * same; weight += same
        H = np.where(weight > 0, total / np.maximum(weight, 1), H)
    return H[s.filled]

def edge_near(s, objs):
    """Each texel's distance to the nearest outward edge of its own part (9 when there is none)."""
    out = np.full(s.cnt, 9.0, np.float32)
    for oi, o in enumerate(objs):
        m = np.nonzero(s.oi == oi)[0]
        if not len(m): continue
        bm = bmesh.new(); bm.from_mesh(o.data)
        seg = [(tuple(e.verts[0].co), tuple(e.verts[1].co)) for e in bm.edges if e.is_manifold and e.calc_face_angle_signed(0) > math.radians(24)]
        bm.free()
        for a, b in seg:
            a, b = np.array(a, np.float32), np.array(b, np.float32)
            ab = b - a
            q = s.p[m]
            t = np.clip(((q - a) @ ab) / max(1e-6, ab @ ab), 0, 1)
            d = np.sqrt(((q - a - t[:, None] * ab) ** 2).sum(1))
            out[m] = np.minimum(out[m], d)
    return out

# ------------------------------------------------------------------------------------------------ the paint
NUMBERS = {"neutral": "31", "msr": "4-12", "ins": "6-27"}
SOOTS = [((-62, 29, 111), 15, 0.75), ((-62, -29, 111), 15, 0.75), ((-92, 24, 100), 34, 0.35), ((-92, -24, 100), 34, 0.35), ((106, 55, 30), 12, 0.5), ((106, -55, 30), 12, 0.5)]
HULL_ZONES = ("hull", "door", "armour", "cowl", "fin", "tailplane", "wing", "pod")
V.PAINTED |= set(HULL_ZONES)
V.WORN |= {"armour", "cowl", "fin", "tailplane", "wing", "pod"}
SEED = 9127

def letters(a, b, text, height):
    """As vehlib's text_mask, without the thin bridges (they break up at this picture's fineness)."""
    cell = height / 7.0
    col = np.floor((a + (len(text) * 6 - 1) * cell / 2) / cell).astype(int); row = np.floor((height / 2 - b) / cell).astype(int)
    hit = np.zeros(a.shape, bool)
    for k, t in enumerate(text):
        g = np.array([[c == "1" for c in q] for q in V.FONT[t]])
        m = (col // 6 == k) & (col >= 0) & (col % 6 < 5) & (row >= 0) & (row < 7)
        hit[m] = g[row[m], col[m] % 6]
    return hit

def soft(shape, a, b, step=0.28):
    """How much of each texel the shape covers (nine samples), so a mark's slanting edges do not break into steps."""
    return sum(shape(a + i * step, b + j * step).astype(np.float32) for i in (-1, 0, 1) for j in (-1, 0, 1)) / 9.0

def mark(pc, where, share):
    pc.col = mix(pc.col, np.tile(pc.look["mark"], (pc.cnt, 1)), where * share * 0.92)

def line(d, w):
    return np.clip(1 - np.abs(d) / w, 0, 1)

def panels(pc):
    """The sheet metal's joints, hatches and vents: how dark each texel is, in the model's own units."""
    p, n, z = pc.p, pc.n, pc.zone
    dark = np.zeros(pc.cnt, np.float32)
    side, flat = np.abs(n[:, 1]) > 0.5, np.abs(n[:, 2]) >= 0.5
    body = z == "hull"
    for x in (146, 128, 104, 78, 55, -18, 8, -46, -78, -108, -136, -160, -182, -206, -228):
        d = p[:, 0] - x
        dark = np.maximum(dark, body * line(d, 0.8))
    for h, x0, x1 in ((40, -66, 160), (90, -120, 90), (88, -240, -120)):
        d = p[:, 2] - h
        m = body & side & (p[:, 0] > x0) & (p[:, 0] < x1)
        dark = np.maximum(dark, m * line(d, 0.8))
    def hatch(m, u, v, w, h):
        a, b = np.abs(u) - w / 2, np.abs(v) - h / 2
        return m * line(np.maximum(a, b), 0.75)
    for m, u, v, w, h in ((body & side, p[:, 0] - 140, p[:, 2] - 47, 15, 9), 
                          ((z == "cowl") & side, p[:, 0] - 10, p[:, 2] - 108, 34, 11), ((z == "cowl") & side, p[:, 0] + 26, p[:, 2] - 108, 26, 11),
                          (body & (n[:, 2] > 0.5), p[:, 0] - 128, p[:, 1], 14, 12), (body & (n[:, 2] < -0.5), p[:, 0] - 8, p[:, 1], 30, 22)):
        dark = np.maximum(dark, hatch(m, u, v, w, h))
    fin = (z == "fin")
    dark = np.maximum(dark, fin * line(p[:, 0] + 262 - (p[:, 2] - 94) * -0.28, 0.7))            # the rudder's hinge
    dark = np.maximum(dark, (z == "tailplane") * line(p[:, 0] + 226, 0.7)); dark = np.maximum(dark, (z == "wing") * line(p[:, 0] - 71, 0.7))
    dark = np.maximum(dark, (z == "pod") * (np.maximum(line(p[:, 0] - 60, 0.6), line(p[:, 0] - 98, 0.6))))
    # the engines' cooling slots
    vent = (z == "cowl") & side & (p[:, 0] > -48) & (p[:, 0] < -41) & (np.abs(p[:, 2] - 108) < 6)
    dark = np.maximum(dark, (vent & (((p[:, 2]) / 2.0) % 1.0 < 0.5)) * 1.0)
    return dark

def paint_hull(s, colour, level, final):
    pc = V.Paint(s, V.LOOKS[colour], NUMBERS[colour])
    look, p, n, z = pc.look, pc.p, pc.n, pc.zone
    # three tones: the base, the camouflage's hard-edged patches, a lighter belly
    base = np.tile(look["base"], (pc.cnt, 1)); camo = np.tile(look["camo"], (pc.cnt, 1))
    warp = p + np.stack([np.zeros(pc.cnt), np.zeros(pc.cnt), 14 * fbm(p, 1 / 40.0, 7, 2)], 1).astype(np.float32)
    f = fbm(warp * np.array([0.7, 1.0, 1.3], np.float32), 1 / 46.0, 3, 3)
    pc.col[:] = mix(base, camo * 0.86, smooth(0.505, 0.525, f))
    belly = smooth(-0.35, -0.6, n[:, 2]) * (p[:, 0] > -262)
    pc.col = mix(pc.col, np.tile(look["camo"] * 1.25 + 0.03, (pc.cnt, 1)), belly * 0.8)
    pc.col *= (0.94 + 0.12 * fbm(p, 1 / 9.0, 17, 3))[:, None]
    side = np.abs(n[:, 1]) > 0.5
    # the side's colour: the cockpit's armour, a band round the boom, the fin's upper half, the engines' front, the wing tips, the pods' noses
    team = (z == "armour") | ((z == "hull") & (p[:, 0] < -192) & (p[:, 0] > -206)) | ((z == "fin") & (p[:, 2] > 112))
    team |= ((z == "fin") & (np.abs(p[:, 1]) > 30)) | ((z == "cowl") & (p[:, 0] > 26) & (np.abs(p[:, 1]) > 4)) | ((z == "pod") & (p[:, 0] > 93)) | ((z == "wing") & (np.abs(p[:, 1]) > 56))
    team |= (z == "door") & (p[:, 2] < 54) & (p[:, 2] > 33)
    pc.panel(team)
    for sgn in (1, -1):
        sd = n[:, 1] * sgn > 0.45
        rx = -sgn * p[:, 0]                                                    # to the right as one looks at that side
        # (the number stands on the boom's sloping side: drawn along the slope, so the letters keep their height)
        along = lambda x0, z0: p[:, 2] - z0 - (p[:, 0] - x0) * -0.10
        mark(pc, (z == "hull") & sd & (p[:, 0] < -112) & (p[:, 0] > -190), soft(lambda a, b: letters(a, b, NUMBERS[colour], 13.0), rx - sgn * 152, along(-152, 84.6)))
        mark(pc, (z == "fin") & sd & (np.abs(p[:, 1]) < 10), soft(lambda a, b: letters(a, b, NUMBERS[colour][-2:], 11.0), rx - sgn * 262.5, p[:, 2] - 128))
        if look["team"]: mark(pc, (z == "door") & sd, soft(lambda a, b: V.emblem(a, b, look["team"], 8.6), rx - sgn * 48.5, p[:, 2] - 43.5))
    # stencils: the no-step strips on the wings, a warning band before the tail rotor, the door sill's stripes
    pc.stripes((z == "hull") & side & (p[:, 0] < -240) & (p[:, 0] > -252), p[:, 0] + p[:, 2], 3.0)
    ns = (z == "wing") & (n[:, 2] > 0.6) & (np.abs(p[:, 0] - 66.5) < 1.0)
    pc.put(ns, V.HAZ_Y, 0.8)
    V.details(pc)
    pc.col *= (1 - 0.5 * panels(pc))[:, None]
    # the sheets between the frames bow a little: a soft light and dark across each bay
    pc.col *= (1 + 0.05 * np.sin(p[:, 0] / 13.0 * np.pi) * side)[:, None]
    return finish_paint(pc, level, final)

def weather(pc):
    """Dust low down and on what faces up, soot behind the exhausts and before the pods, rust only creeping out of the joints."""
    p, n = pc.p, pc.n
    T = lambda c: np.tile(c, (pc.cnt, 1))
    dust = smooth(34, 8, p[:, 2]) * 0.28 + np.clip(n[:, 2], 0, 1) * 0.16 * smooth(0.4, 0.7, fbm(p, 1 / 18.0, 44, 3))
    pc.col = mix(pc.col, T(V.DUST), dust)
    joints = np.maximum(smooth(3.4, 0.4, pc.s.edge), 0.8 * panels(pc))
    pc.col = mix(pc.col, T(V.RUST), joints * smooth(0.55, 0.68, fbm(p, 1 / 9.0, 21, 3)) * 0.55)
    drip = fbm(p * np.array([1.0, 1.0, 0.05], np.float32), 0.45, 33, 3)
    pc.col = mix(pc.col, T(V.RUST_D), smooth(0.66, 0.78, drip) * (np.abs(n[:, 2]) < 0.7) * 0.32)
    for at, radius, strength in SOOTS:
        d = np.sqrt(((p - np.array(at, np.float32)) ** 2).sum(1))
        pc.col = mix(pc.col, T(V.SOOT), smooth(radius, radius * 0.15, d) * strength)

def finish_paint(pc, level, final):
    s = pc.s
    weather(pc)
    # streaks of oil and rain back along the boom and down the sides
    st = fbm(pc.p * np.array([0.12, 1.0, 1.0], np.float32), 0.5, 211, 3)
    pc.col *= (1 - 0.22 * smooth(0.56, 0.72, st) * (np.abs(pc.n[:, 2]) < 0.7))[:, None]
    # lighter paint on the edges, bare metal here and there
    e = smooth(1.5, 0.2, s.edge)
    pc.col = pc.col * (1 + 0.28 * e)[:, None]
    if level:
        hits = V.impacts(s, SEED, [z for z in ("hull", "cowl", "armour", "fin", "wing", "pod", "door") if (pc.zone == z).any()] or list(np.unique(pc.zone)), 34)
        V.damage(pc, level, hits[: 11 if level == 1 else 34], ("fin", "tailplane") if level == 2 else ())      # only the heavy stage tears the tail
    if final == "burnt": V.burn(pc)
    elif final == "aged": V.age(pc)
    pc.col *= (0.45 + 0.55 * s.open)[:, None] * 1.08
    pc.col *= (0.84 + 0.16 * np.clip(pc.n[:, 2] * 0.5 + 0.5, 0, 1))[:, None]
    return s.rgba(pc.col, pc.hole)

GEAR = {"gun": C(0.135, 0.135, 0.14), "jacket": C(0.15, 0.15, 0.155), "steel": C(0.36, 0.355, 0.34), "dark": C(0.17, 0.17, 0.165), "black": C(0.07, 0.07, 0.07),
        "rubber": C(0.075, 0.072, 0.07), "tyre": C(0.095, 0.092, 0.088), "hub": C(0.24, 0.235, 0.22), "blade": C(0.115, 0.118, 0.115), "tblade": C(0.12, 0.12, 0.12),
        "exhaust": C(0.27, 0.215, 0.17), "intake": C(0.21, 0.205, 0.2), "liner": C(0.235, 0.255, 0.225), "floor": C(0.17, 0.17, 0.16), "seat": C(0.23, 0.215, 0.16),
        "belts": C(0.36, 0.33, 0.24), "dash": C(0.09, 0.09, 0.095), "console": C(0.11, 0.11, 0.115), "ammo": C(0.235, 0.26, 0.145), "belt": C(0.52, 0.38, 0.15),
        "aid": C(0.62, 0.61, 0.56), "bottle": C(0.52, 0.09, 0.06), "trim": C(0.15, 0.155, 0.15), "pane": C(0.075, 0.10, 0.12), "antenna": C(0.1, 0.1, 0.1),
        "sensor": C(0.13, 0.135, 0.14), "flares": C(0.2, 0.2, 0.19), "podface": C(0.10, 0.10, 0.10), "rocket": C(0.30, 0.31, 0.24), "lamp_red": C(0.75, 0.10, 0.06), "lamp_green": C(0.10, 0.62, 0.28)}

def paint_gear(s, burnt):
    pc = V.Paint(s, V.LOOKS["neutral"], "")
    p, n, z = pc.p, pc.n, pc.zone
    for k, c in GEAR.items(): pc.col[z == k] = c
    pc.col *= (0.88 + 0.24 * fbm(p, 1 / 3.0, 5, 3))[:, None]
    q = lambda *names: np.isin(z, names)
    rad = np.hypot(p[:, 0], p[:, 1])
    # the blades: yellow and black at the tips, a worn leading edge, a grey root
    b = q("blade"); pc.stripes(b & (rad > 206) & (rad < 226), rad, 6.7)
    lead = b & (p[:, 1] > 5.2) & (rad > 60) & (p[:, 1] < 12)
    pc.col[lead] = pc.col[lead] * 0.5 + 0.16
    t = np.hypot(p[:, 0] - TAIL[0], p[:, 2] - TAIL[2]); pc.stripes(q("tblade") & (t > 24), t, 3.2)
    # the wheels: a treaded tyre, a steel rim with its bolts (each wheel about its own middle)
    c = (s.lo + s.hi) / 2; R = (s.hi[:, 2] - s.lo[:, 2]) / 2
    r = np.hypot(p[:, 0] - c[:, 0], p[:, 2] - c[:, 2]) / np.maximum(R, 1e-3); a = np.arctan2(p[:, 2] - c[:, 2], p[:, 0] - c[:, 0])
    ty = q("tyre")
    pc.col[ty & (r > 0.93) & (((a / (2 * np.pi) * 26) % 1.0) < 0.3)] *= 0.5
    pc.col[ty & (np.abs(r - 0.8) < 0.03)] *= 0.55
    rim = ty & (r < 0.60); pc.col[rim] = C(0.33, 0.33, 0.30)
    pc.col[ty & (np.abs(r - 0.60) < 0.035)] = C(0.05, 0.05, 0.05)
    pc.col[rim & (r < 0.2)] = C(0.16, 0.16, 0.15)
    pc.col[rim & (np.abs(r - 0.4) < 0.07) & (np.abs((a / (2 * np.pi) * 6) % 1.0 - 0.5) < 0.16)] = C(0.08, 0.08, 0.08)
    # the gun's jacket: rows of cooling holes; the ammunition boxes' stencils; the belt's rounds
    j = q("jacket"); aa = np.arctan2(p[:, 2] - DOOR[2] - 0.3, p[:, 0] - DOOR[0]) / (2 * np.pi)
    pc.col[j & (np.abs((p[:, 1] / 2.6) % 1.0 - 0.5) < 0.24) & (np.abs((aa * 6) % 1.0 - 0.5) < 0.2) & (p[:, 1] > DOOR[1] + 6)] = C(0.02, 0.02, 0.02)
    am = q("ammo"); pc.col[am & (np.abs(p[:, 2] - s.hi[:, 2] + 2.0) < 0.35)] *= 0.45
    pc.put(am & (np.abs(n[:, 2]) < 0.5) & (np.abs(p[:, 2] - (s.lo[:, 2] + s.hi[:, 2]) / 2 + 0.6) < 0.8), V.HAZ_Y, 0.75)
    bl = q("belt"); pc.col[bl & ((((p[:, 0] + p[:, 2]) / 1.1) % 1.0) < 0.3)] = C(0.10, 0.09, 0.07)
    # the exhausts' burnt lips, the intakes' dark throats
    ex = q("exhaust"); inner = ex & (np.einsum("ij,ij->i", n, np.stack([np.zeros(pc.cnt), np.sign(p[:, 1]), np.zeros(pc.cnt)], 1)) < 0) & (np.abs(p[:, 1]) > 22)
    heat = smooth(20, 32, np.abs(p[:, 1])) * ex; pc.col = mix(pc.col, np.tile(C(0.16, 0.10, 0.09), (pc.cnt, 1)), heat * 0.8)
    it = q("intake"); ir = np.hypot(p[:, 1] - 15, p[:, 2] - 107.5)
    pc.col[it & (ir < 5.6) & (ir > 2.4)] = C(0.03, 0.03, 0.03)
    fan = it & (ir < 5.4) & (ir > 2.4) & ((np.arctan2(p[:, 2] - 107.5, p[:, 1] - 15) / (2 * np.pi) * 14) % 1.0 < 0.35); pc.col[fan] = C(0.17, 0.17, 0.17)
    pc.put(it & (ir > 6.3), C(0.55, 0.13, 0.08), 0.7)
    # the pod's face: a tube's dark rim round each rocket; the rockets' noses
    pf = q("podface"); y, zz = p[:, 1] - POD[1], p[:, 2] - POD[2]
    for k in range(7):
        an = 2 * np.pi * k / 6; dy, dz = (0, 0) if k == 6 else (5.0 * math.cos(an), 5.0 * math.sin(an))
        d = np.hypot(y - dy, zz - dz)
        pc.col[pf & (d < 2.25)] = C(0.02, 0.02, 0.02); pc.col[pf & (np.abs(d - 2.3) < 0.35)] = C(0.42, 0.41, 0.38)
    rk = q("rocket"); pc.col[rk & (p[:, 0] > POD[0] + 27.6)] = C(0.40, 0.33, 0.12)
    # the sensor's eye, the flare box's mouths, the sliding door's window
    se = q("sensor") & (n[:, 0] > 0.75); pc.col[se] = C(0.03, 0.045, 0.06)
    pc.col[se & (np.hypot(p[:, 1] - 1.4, p[:, 2] - 32.6) < 1.0)] = C(0.45, 0.22, 0.16); pc.col[se & (np.hypot(p[:, 1] + 1.6, p[:, 2] - 30.8) < 0.9)] = C(0.16, 0.30, 0.42)
    fl = q("flares") & (np.abs(n[:, 1]) > 0.6); pc.col[fl & (((p[:, 0] / 3.0) % 1.0) > 0.28) & (((p[:, 2] / 2.4) % 1.0) > 0.28)] = C(0.05, 0.05, 0.05)
    pn = q("pane"); pc.col[pn & (np.abs((p[:, 0] * 0.8 + p[:, 2]) % 14 - 7) < 1.4)] += 0.06
    # the inside: quilted lining with its ribs, a floor plate's ridges and worn paths, the dash's instruments
    li = q("liner"); pc.col[li & (np.abs((p[:, 0] / 12.0) % 1.0 - 0.5) > 0.46)] *= 0.62; pc.col[li & (np.abs((p[:, 2] / 10.0) % 1.0 - 0.5) > 0.46)] *= 0.72
    fo = q("floor"); ridge = ((np.floor(p[:, 0] / 2.0) + np.floor(p[:, 1] / 2.0)) % 2) == 0; pc.col[fo & ridge] *= 1.18
    pc.put(fo & (np.abs(np.abs(p[:, 1]) - 33) < 1.6) & (p[:, 0] > -30) & (p[:, 0] < 46), V.HAZ_Y, 0.6)
    seam = q("seat") & ((np.abs((p[:, 1] / 4.5) % 1.0 - 0.5) > 0.44)); pc.col[seam] *= 0.7
    da = q("dash") & (n[:, 0] < -0.3)
    u, v = p[:, 1], p[:, 2]
    for cy in (-17, 17):
        for ky, kz, rr in ((-5.5, 52.6, 2.6), (0, 52.6, 2.6), (5.5, 52.6, 2.6), (-5.5, 46.4, 2.6), (5.5, 46.4, 2.6)):
            d = np.hypot(u - cy - ky, v - kz)
            pc.col[da & (d < rr)] = C(0.02, 0.03, 0.03); pc.col[da & (np.abs(d - rr) < 0.4)] = C(0.38, 0.38, 0.36)
            pc.col[da & (d < rr * 0.8) & (np.abs((v - kz) - 0.6 * (u - cy - ky)) < 0.35)] = C(0.80, 0.78, 0.60)
    scr = da & (np.abs(u) < 7) & (np.abs(v - 49.5) < 4.2); pc.col[scr] = C(0.05, 0.22, 0.15)
    pc.col[scr & ((np.abs(v - 49.5) < 0.4) | (np.abs(u) < 0.4))] = C(0.24, 0.75, 0.42)
    co = q("console") & (np.abs(n[:, 2]) > 0.4); grid = co & (np.abs((p[:, 0] / 2.6) % 1.0 - 0.5) < 0.22) & (np.abs((p[:, 1] / 2.2) % 1.0 - 0.5) < 0.24)
    pc.col[grid] = C(0.33, 0.32, 0.29); hot = grid & (V.hash3(np.floor(p[:, 0] / 2.6).astype(np.int64), np.floor(p[:, 1] / 2.2).astype(np.int64), np.zeros(pc.cnt, np.int64), 4) > 0.8); pc.col[hot] = C(0.72, 0.30, 0.10)
    ai = q("aid"); pc.col[ai & (((np.abs(p[:, 1]) < 1.1) & (np.abs(p[:, 2] - 66) < 3)) | ((np.abs(p[:, 2] - 66) < 1.1) & (np.abs(p[:, 1]) < 3)))] = C(0.60, 0.08, 0.06)
    # wear: bright metal on the guns' and the metal parts' edges, grease in the corners, dust on what is near the ground
    e = smooth(0.9, 0.1, s.edge) * smooth(0.42, 0.62, fbm(p, 1 / 6.0, 71, 2))
    metal = q("gun", "jacket", "steel", "hub", "dark", "exhaust", "ammo", "intake", "black") * 1.0 + q("trim") * 0.35
    pc.col = mix(pc.col, np.tile(C(0.47, 0.46, 0.44), (pc.cnt, 1)), e * metal * 0.5)
    rust = smooth(0.66, 0.78, fbm(p, 1 / 7.0, 23, 3)) * q("steel", "dark", "hub", "exhaust") * 0.4; pc.col = mix(pc.col, np.tile(V.RUST, (pc.cnt, 1)), rust)
    low = smooth(16, 1, p[:, 2]) * 0.4 + 0.18 * q("floor") * smooth(0.45, 0.65, fbm(p, 1 / 8.0, 44, 3)); pc.col = mix(pc.col, np.tile(V.DUST, (pc.cnt, 1)), low)
    if burnt:
        s.ed_burn = None
        V.burn(pc)
    lamp = q("lamp_red", "lamp_green")
    ao = 0.35 + 0.65 * s.open; ao[lamp] = 1
    # inside, the light comes in at the doors and the glass: brighter there than the rays alone say
    inside = q("liner", "floor", "seat", "belts", "dash", "console", "aid", "bottle"); ao[inside] = 0.55 + 0.45 * s.open[inside]
    pc.col *= (ao * 1.1)[:, None] * (0.86 + 0.14 * np.clip(n[:, 2] * 0.5 + 0.5, 0, 1))[:, None]
    return s.rgba(pc.col, None)

def paint_glass(state):
    """64 x 64, added to what is behind it: a faint blue sheen, two bands of sky in it; 1 cracked, 2 shattered (0 nothing where it fell out)."""
    H = W = 64
    y, x = np.mgrid[0:H, 0:W].astype(np.float32)
    v = 1 - y / H
    c = np.tile(C(0.045, 0.075, 0.095), (H, W, 1)) * (0.7 + 0.9 * v)[..., None]
    band = np.maximum(line((x + y * 0.8) % 48 - 14, 5), 0.6 * line((x + y * 0.8) % 48 - 25, 2.5))
    c += band[..., None] * C(0.10, 0.13, 0.15)
    if state:
        rng = np.random.default_rng(5)
        for k in range(3 if state == 1 else 8):
            cx, cy = rng.uniform(6, 58, 2)
            d, a = np.hypot(x - cx, y - cy), np.arctan2(y - cy, x - cx)
            f = np.abs(((a / (2 * np.pi)) * 9 + 0.15 * np.sin(d * 0.9)) % 1.0 - 0.5) * d
            star = (f > 0.5 * d - 0.45) & (d < (9 if state == 1 else 14)); rings = (np.abs(d % 4.2 - 2) < 0.4) & (d < 6)
            c[star | rings] += 0.26
            if state == 2: c[d < 3.2 + 2.0 * np.sin(a * 5)] = 0
    return np.concatenate([np.clip(c, 0, 1), np.ones((H, W, 1), np.float32)], 2)

# ------------------------------------------------------------------------------------------------ the rig
def rig(objs):
    X, Y, Z = DOOR
    bones = [("root", None, (0, 0, 0)), ("hull", "root", (0, 0, 0)), ("rotor", "hull", HUB), ("tailrotor", "hull", TAIL),
             ("chin_yaw", "hull", CHIN), ("chin_pitch", "chin_yaw", CHIN_P), ("door_l_yaw", "hull", DOOR), ("door_l_pitch", "door_l_yaw", DOOR),
             ("door_r_yaw", "hull", (X, -Y, Z)), ("door_r_pitch", "door_r_yaw", (X, -Y, Z))]
    world = {n: at for n, _, at in bones}
    loc = lambda b, at: [round(a - w, 3) for a, w in zip(at, world[b])]
    A = lambda n, b, *at: {"name": n, "bone": b, "at": [round(float(c), 3) for c in at]}
    px, py, pz = POD
    att = [A("muzzle_chin", "chin_pitch", CHIN_P[0] + 40, 0, CHIN_P[2]), A("muzzle_door_l", "door_l_pitch", X, Y + 45.2, BORE), A("muzzle_door_r", "door_r_pitch", X, -Y - 45.2, BORE),
           A("rocket_l", "hull", px + 31, py, pz), A("rocket_r", "hull", px + 31, -py, pz), A("pipe_l", "hull", -61, 29, 112), A("pipe_r", "hull", -61, -29, 112)]
    seats = []
    CREW = {"pilot": {"hold": "pilot", "lean": -4, "feet": {"l": [-2, 3.5, 0, 0], "r": [-2, -5, 0, -6]}}, "gunner": {"hold": "gunner", "lean": -4, "feet": {"l": [-2, 5, 0, 6], "r": [-2, -3.5, 0, 0]}}, "passenger_l": {"lean": -4}, "passenger_r": {"lean": 6},
            **{f"door_{t}": {"gun": f"door_{t}", "lean": 12, "leanDown": 0.1, "splay": 0.42, "feet": {"l": [0, 7, 0, 10], "r": [0, -7, 0, -10]}} for t in "lr"}}
    for name, (x, y, z), face, bone in SEATS:
        d = (math.cos(math.radians(face)), math.sin(math.radians(face)))
        hip = (x - d[0] * 3, y - d[1] * 3, z + 4)
        ahead, up, reach = (10, 29, 20) if bone != "hull" else (6, 29, 25)
        eye = (hip[0] + d[0] * ahead, hip[1] + d[1] * ahead, hip[2] + up)
        foot = (hip[0] + d[0] * reach, hip[1] + d[1] * reach, FLOOR + (1.3 if bone != "hull" else 0))
        q = {k: [round(c, 2) for c in v] for k, v in (("hip", hip), ("eye", eye), ("foot", foot))}
        seats.append({"name": name, "bone": bone, "pose": "sit", "hidden": False, "face": face, **q, **CREW[name], "local": {k: loc(bone, v) for k, v in q.items()}})
        att += [A(f"seat_{name}", bone, *hip), A(f"eye_{name}", bone, *eye)]
    fx = [("engine_l", "hull", (-20, 15, 119), (0, 0, 1), "smoke"), ("engine_r", "hull", (-20, -15, 119), (0, 0, 1), "smoke"), ("pipe_l", "hull", (-61, 29, 112), (-0.75, 0.62, 0.22), "smoke"),
          ("pipe_r", "hull", (-61, -29, 112), (-0.75, -0.62, 0.22), "smoke"), ("boom", "hull", (-150, 0, 97), (0, 0, 1), "smoke"), ("cabin_l", "hull", (8, 38, 80), (0, 1, 0), "sparks"),
          ("cabin_r", "hull", (8, -38, 80), (0, -1, 0), "sparks"), ("nose", "hull", (140, 0, 61), (0, 0, 1), "sparks"), ("tail_rotor", "tailrotor", TAIL, (0, 1, 0), "sparks"), ("main_rotor", "rotor", HUB, (0, 0, 1), "sparks")]
    att += [A(f"fx_{n}", b, *at) for n, b, at, _, _ in fx if n in ("engine_l", "engine_r", "boom", "tail_rotor")]
    G = lambda n, b, at, axis: {"name": n, "bone": b, "local": loc(b, at), "at": [round(c, 3) for c in at], "axis": axis, "radius": 1.05, "length": 5.8, "modelled": True}
    # the gunner faces out: on the left gun his left hand is toward the tail... (looking along +y, the left is -x)
    GZ = BORE - 0.3
    hold = [G("door_l_left", "door_l_pitch", (X - 3.6, Y, GZ), [0, 0, 1]), G("door_l_right", "door_l_pitch", (X + 3.6, Y, GZ), [0, 0, 1]),
            G("door_r_left", "door_r_pitch", (X + 3.6, -Y, GZ), [0, 0, 1]), G("door_r_right", "door_r_pitch", (X - 3.6, -Y, GZ), [0, 0, 1]),
            G("pilot_stick", "hull", (82.8, 17, 48.4), [-0.1, 0, 1]), G("pilot_collective", "hull", (72, 28, 47.6), [0.53, 0, 0.85]),
            G("gunner_stick", "hull", (82.8, -17, 48.4), [-0.1, 0, 1]), G("gunner_collective", "hull", (72, -6, 47.6), [0.53, 0, 0.85])]
    gone = lambda n: (n.startswith("rotor__") and n not in ("rotor__hub", "rotor__grip0", "rotor__grip2", "rotor__stub0", "rotor__stub2")) or n.startswith("tailrotor__blade") \
        or n in ("hull__antenna", "hull__canopy", "hull__nose_wheel_l", "hull__nose_wheel_r", "hull__nose_axle", "hull__main_wheel_r", "hull__main_axle_r", "hull__endplate_r", "hull__slide_door_r", "hull__slide_window_r", "hull__door_handle_r") \
        or "gun_belt" in n
    names = [o.name for o in objs]
    return {"bones": [{"name": n, "parent": p, "at": list(at)} for n, p, at in bones], "attachments": att,
            "fx": [{"name": n, "bone": b, "at": list(at), "local": loc(b, at), "out": list(out), "for": k} for n, b, at, out, k in fx],
            "crew_points": {"grips": hold, "wheels": [], "seats": seats,
                "guns": [{"name": f"door_{t}", "yaw": f"door_{t}_yaw", "pitch": f"door_{t}_pitch", "axis": "x", "sign": -k, "pivot": [X, k * Y, Z], "bore": BORE, "muzzle": [X, k * (Y + 45.2), BORE]} for k, t in ((1, "l"), (-1, "r"))]},   # the form: ../../lib/crew.py
            "wreck_drops": [n for n in names if gone(n)], "wreck_only": ["rotor__stub0", "rotor__stub2", "root__fallen_blade"]}

# ------------------------------------------------------------------------------------------------ the whole run
def main():
    out = os.path.abspath(V.opt("--out", os.path.join(HERE, "..", "source"))); work = os.path.abspath(V.opt("--work", os.path.join(HERE, "..", "work")))
    quick = "--shape" in V.ARGS
    os.makedirs(out, exist_ok=True); os.makedirs(work, exist_ok=True)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    build()
    first, by = make_objects()
    sets = {m: [o for o in first if o["mat"] == m] for m in ("hull", "gear", "glass")}
    for m in ("hull", "gear"): unwrap(sets[m])
    for o in sets["glass"]: glass_uv(o)
    objs = first + make_twins(by)
    r = rig(objs)
    size, tris = V.measure(objs, lambda n: n in r["wreck_only"])
    r.update({"size": size, "triangles": tris, "atlas": ATLAS, "name": NAME, "parts": {o.name: {"bone": o["bone"], "zone": o["zone"], "mat": o["mat"]} for o in objs}})
    print(f"{NAME}: {len(objs)} parts, {tris} triangles, {size}")
    save = lambda n, img: V.write_png(os.path.join(work, n), img)
    blockers = [o for o in objs if o["bone"] not in ("rotor", "tailrotor", "root") and o["mat"] != "glass"]
    for m in ("hull", "gear"):
        s = V.Surface(sets[m], ATLAS)
        s.edge = edge_near(s, sets[m])
        s.ed = np.where(s.edge < 0.55, 1, np.where(s.edge < 1.2, 2, 9))
        s.open = np.ones(s.cnt, np.float32) if quick else shade(s, blockers)
        A = sum(f.area * o["den"] ** 2 for o in sets[m] for f in o.data.polygons)
        print(f"{m}: {s.filled.mean() * 100:.0f}% of the picture used, {math.sqrt(s.filled.sum() / A):.2f} texels a unit at 1")
        if m == "gear":
            save("gear.png", paint_gear(s, False)); save("gear_burnt.png", paint_gear(s, True))
            continue
        for colour in ("neutral", "msr", "ins"):
            for level in ((0, 1, 2) if not quick or "--all" in V.ARGS else (0,)): save(f"paint_{colour}_{level}.png", paint_hull(s, colour, level, None))
            if not quick or "--all" in V.ARGS: save(f"paint_aged_{colour}.png", paint_hull(s, colour, 2, "aged"))
        if not quick or "--all" in V.ARGS: save("paint_burnt.png", paint_hull(s, "neutral", 2, "burnt"))
    for k in (0, 1, 2): save(f"glass_{k}.png", paint_glass(k))
    mats = {k: bpy.data.materials.new(f"{NAME}_{k}") for k in ("hull", "gear", "glass")}
    for o in objs:
        o.data.materials.clear(); o.data.materials.append(mats[o["mat"]])
    bpy.ops.object.select_all(action="SELECT")
    bpy.ops.wm.obj_export(filepath=os.path.join(out, f"{NAME}.obj"), export_selected_objects=True, export_uv=True, export_normals=True, export_materials=True,
                          export_triangulated_mesh=True, forward_axis="Y", up_axis="Z", apply_modifiers=True, path_mode="STRIP", export_object_groups=False, export_smooth_groups=False)
    with open(os.path.join(out, f"{NAME}.mtl"), "w", newline="\n") as fh:
        for k in mats: fh.write(f"newmtl {NAME}_{k}\nKd 1 1 1\nmap_Kd {NAME}{'' if k == 'hull' else '_' + k}.bmp\n\n")
    with open(os.path.join(out, "rig.json"), "w", newline="\n") as fh: json.dump(r, fh, indent=1)
main()

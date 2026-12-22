# HAVOC 9 Strategy mode: the self-propelled artillery piece (st_arty), modelled and painted by script in Blender, with the vehicles'
# library (../../lib/vehlib.py).
#
#   node ../../run.mjs arty     (or: blender --background --factory-startup --python-exit-code 1 --python arty_build.py)
#
# Writes ../source/st_arty.obj, .mtl and rig.json, and the paints into ../work (see vehlib.py's header for the list).
#
# The design, our own: an apocalyptic-era wheeled 6x6 self-propelled howitzer. An armoured cab at the front (the windscreen plated
# over, vision slits cut in the plate) with a travel lock on its roof; a long, low hull with the engine deck behind the cab, a spare
# wheel, storage boxes and a side exhaust; at the rear a gun house on a turntable, open at the back, carrying a long-barrelled
# howitzer: a thick breech, a cradle with two recuperator cylinders over the barrel and a buffer under it, an elevating arc, a
# fume extractor and a double-baffle muzzle brake. A gunner's cupola with its hatch standing open on the gun house roof, ammunition
# boxes on its left side and an open shell rack on its right, a loader's step at its back. Two hydraulic stabiliser legs stand at
# the rear corners and swing out and down to the ground; a big earth spade stands folded up at the tail and swings down to dig in.
#
# The legs and the spade are modelled as they stand when deployed (on the ground, the hull raised a little on them) and turned back
# to their travel place: rig.json "deploy" holds the very turns (and the hull's lift) that put them on the ground again.
import os, sys, math
import numpy as np
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "lib"))
import vehlib as V
from vehlib import part, loft, prism, xz_prism, box, lathe, plate, add, sub, mul, norm, cross, C, smooth

NAME = "st_arty"
ATLAS = 512

# ============================================================================================ the numbers (GoldSrc units)
HULL_PIVOT = (0.0, 0.0, 40.0)
HULL_TOP = 78.0                     # the long hull's roof
DECK_TOP = 86.0                     # the engine deck behind the cab
CAB_ROOF = 100.0
TURRET_AT = (-60.0, 0.0, 80.0)      # the gun house's turntable: its middle, on the hull roof
GUN_AT = (30.0, 0.0, 30.0)          # the trunnions, in the gun house's space (world -30, 0, 110)
HOUSE_ROOF = 45.0                   # the gun house roof, in its space (world 125)
WHEEL_X = [110.0, -40.0, -90.0]     # the front axle (steers), then the rear tandem
WHEEL_R = 21.0
WHEEL_N = 12
WHEEL_Z = WHEEL_R * math.cos(math.pi / WHEEL_N)   # a twelve-sided tyre stands on a flat
WHEEL_Y = 52.0
TYRE_W = 18.0
MUZZLE_X = 230.0                    # the brake's mouth, along the bore from the trunnions
LEG_AT = (-128.0, 60.0, 40.0)       # the left leg's hinge (the right's mirrored), about y, just behind the rear wheel
LEG_BACK = 15.0                     # deployed: the legs lean back this far from upright
SPADE_AT = (-181.0, 0.0, 36.0)      # the spade's hinge, about y
SPADE_BACK = 40.0                   # deployed: the spade leans back this far from straight down
DEPLOY_DZ, DEPLOY_RY = 1.5, 0.8     # deployed: the hull raised this much and its rear up (degrees; + takes the nose down)
PAD_T = 3.2                         # a leg's foot pad
EXHAUST = (-3.0, -60.0, 75.0)       # the side exhaust's outlet

T = lambda q: add(q, TURRET_AT)                         # gun house space -> model
G = lambda q: add(add(q, GUN_AT), TURRET_AT)            # gun space (from the trunnions, along the bore) -> model
TX = lambda x: x + TURRET_AT[0]
TZ = lambda z: z + TURRET_AT[2]

# ---- turns (right-handed, as the engine's bones: + about y takes +x down; + about x takes +y up; + about z takes +x to +y)
def rot_y(v, deg):
    a = math.radians(deg); c, s = math.cos(a), math.sin(a)
    return (v[0] * c + v[2] * s, v[1], -v[0] * s + v[2] * c)
def rot_x(v, deg):
    a = math.radians(deg); c, s = math.cos(a), math.sin(a)
    return (v[0], v[1] * c - v[2] * s, v[1] * s + v[2] * c)
def rot_z(v, deg):
    a = math.radians(deg); c, s = math.cos(a), math.sin(a)
    return (v[0] * c - v[1] * s, v[0] * s + v[1] * c, v[2])
def hull_deployed(p):
    """A point on the hull at rest -> where it is with the hull raised on its legs."""
    return add(add(rot_y(sub(p, HULL_PIVOT), DEPLOY_RY), HULL_PIVOT), (0, 0, DEPLOY_DZ))
def hull_rest(w):
    """The other way."""
    return add(rot_y(sub(sub(w, (0, 0, DEPLOY_DZ)), HULL_PIVOT), -DEPLOY_RY), HULL_PIVOT)
def remap(p, f):
    for v in p["bm"].verts:
        v.co = f(tuple(v.co))
def section(c, e1, e2, a, b):
    """A rectangle round c, a along e1 and b along e2 each way."""
    return [add(c, add(mul(e1, sa * a), mul(e2, sb * b))) for sa, sb in ((-1, -1), (1, -1), (1, 1), (-1, 1))]

# ============================================================================================ the hull
def hull():
    # the lower hull between the wheels, and the long upper hull over them (its rear sloped down to the tail)
    # the lower hull: a V-shaped belly against mines, its nose and tail raked up
    tub = part("hull", "tub", "tub", bevel=1.0)
    ring = lambda x, zb: [(x, -40, 46), (x, -40, zb + 9), (x, 0, zb), (x, 40, zb + 9), (x, 40, 46)]
    loft(tub, [ring(152, 38), ring(138, 24), ring(-156, 24), ring(-177, 33)], skip=(4,))
    # the upper hull over the wheels; underneath it only where it overhangs the belly
    up = part("hull", "upper", "hull", bevel=1.4)
    xz_prism(up, [(60, 45), (60, HULL_TOP), (-142, HULL_TOP), (-176, 50), (-176, 45)], -58, 58, lean=0.0022, z0=45, skip=(4,))
    for s in (1, -1):
        V.quad(up, [(60, s * 40, 45), (60, s * 58, 45), (-176, s * 58, 45), (-176, s * 40, 45)])
    # the engine deck behind the cab
    dk = part("hull", "engine_deck", "deck", bevel=0.8)
    xz_prism(dk, [(58, HULL_TOP - 1), (58, DECK_TOP), (18, DECK_TOP), (10, HULL_TOP - 1)], -50, 50, skip=(3,))
    # the gun house's ring
    rg = part("hull", "collar", "collar")
    lathe(rg, (TURRET_AT[0], 0, HULL_TOP - 0.3), (0, 0, 1), [(0, 56), (2.2, 55)], n=16, cap0=False, cap1=False)
    # the armoured cab: a nose, the windscreen slope (plated over), its upper sides leaning in
    cab = part("hull", "cab", "cab", bevel=1.4)
    xz_prism(cab, [(152, 45), (152, 62), (139, 83), (129, CAB_ROOF), (66, CAB_ROOF), (59, 93), (59, 45)], -56, 56, lean=0.0030, z0=62, skip=(6,))
    ws = part("hull", "windscreen_plate", "scrap", bevel=0.3)
    wn = norm((17.0, 0, 10.0))
    plate(ws, add((134.0, 0, 91.5), mul(wn, 0.2)), wn, (0, -1, 0), [(-45, -9), (45, -9), (43, 9), (-43, 9)], 1.5)
    for s, tag in ((1, "l"), (-1, "r")):
        gw = part("hull", f"vision_{tag}", "glass")
        yz = lambda z: 56.0 * (1 - 0.0030 * (z - 62))
        plate(gw, (104, s * (yz(82) + 0.1), 82), norm((0, s, 56 * 0.0030)), (1, 0, 0), [(-13, -3.5), (13, -3.5), (13, 3.5), (-13, 3.5)], 0.8)
    # the bumper with a winch drum, tow hooks, headlights in guards
    bp = part("hull", "bumper", "hull", bevel=0.8)
    box(bp, 150, 161, -60, 60, 28, 45)
    wd = part("hull", "winch", "rack")
    lathe(wd, (163, -16, 36), (0, 1, 0), [(0, 5), (32, 5)], n=8, phase=math.pi / 8)
    for s, tag in ((1, "l"), (-1, "r")):
        th = part("hull", f"towhook_{tag}", "exhaust")
        box(th, 160, 168, s * 40 - 3, s * 40 + 3, 30, 36, xf=lambda q: (q[0] + (36 - q[2]) * 0.2, q[1], q[2]))
        lg = part("hull", f"lamp_{tag}", "lamp")
        y0, y1 = sorted((s * 40, s * 51))
        box(lg, 151, 157, y0, y1, 50, 59)
    # fenders over the wheels: angular, thin (they tear)
    def fender(name, x0, x1, s):
        fd = part("hull", name, "skirt")
        y0, y1 = sorted((s * 40.5, s * 63.0))
        prof = [(x0, 41), (x0 + 6, 48.5), (x0 + 16, 52), (x1 - 16, 52), (x1 - 6, 48.5), (x1, 41),
                (x1, 44.5), (x1 - 6, 52), (x1 - 16, 55.5), (x0 + 16, 55.5), (x0 + 6, 52), (x0, 44.5)]
        loft(fd, [[(x, y0, z) for x, z in prof], [(x, y1, z) for x, z in prof]])
    for s, tag in ((1, "l"), (-1, "r")):
        fender(f"skirt_fender_f{tag}", 84, 137, s)
        fender(f"skirt_fender_r{tag}", -118, -12, s)
    # the left side: a spare wheel on its bracket and a tool box; the right: storage boxes, the exhaust's muffler along their top
    sw = part("hull", "spare_tyre", "tyre")
    lathe(sw, (22, 58.5, 63), (0, 1, 0), [(0, 13.5), (1.6, 16), (6.4, 16), (8, 13.5)], n=8, phase=math.pi / 8)
    sh = part("hull", "spare_hub", "hub")
    lathe(sh, (22, 66.3, 63), (0, 1, 0), [(0, 10), (1.8, 6)], n=8)
    tb = part("hull", "toolbox_l", "box")
    box(tb, -10, 4, 57, 63, 50, 66)
    for k, (x0, x1) in enumerate(((-6, 20), (22, 50))):
        sb = part("hull", f"stowage_r{k}", "box", bevel=0.5)
        box(sb, x0, x1, -64, -57, 50, 70)
    # stowage bins along both sides over the rear wheels, between the fenders and the hull's top edge
    for s, tag in ((1, "l"), (-1, "r")):
        for k, (x0, x1) in enumerate(((-114, -68), (-64, -18))):
            bn = part("hull", f"bin_{tag}{k}", "box")
            ys = lambda z: 58.0 * (1 - 0.0022 * (z - 45))
            box(bn, x0, x1, 0, 1, 57, 73, xf=lambda q, s=s: (q[0], s * (ys(q[2]) - 0.5 + q[1] * 5.5), q[2]))
    mf = part("hull", "muffler", "exhaust")
    lathe(mf, (50, -60.5, 75), (-1, 0, 0), [(0, 3), (2, 4.6), (44, 4.6), (46, 3), (52.5, 2.6)], n=6)
    # tail lights, the legs' hinge brackets on the hull sides, the spade's hinge lugs
    for s, tag in ((1, "l"), (-1, "r")):
        tl = part("hull", f"taillamp_{tag}", "lamp")
        y0, y1 = sorted((s * 36, s * 46))
        box(tl, -179, -175, y0, y1, 40, 46)
        br = part("hull", f"leg_bracket_{tag}", "rack")
        y0, y1 = sorted((s * 40, s * 53.5))
        box(br, -136, -120, y0, y1, 33, 45.5)
        lug = part("hull", f"spade_lug_{tag}", "rack")
        y0, y1 = sorted((s * 27, s * 32))
        box(lug, -184, -172, y0, y1, 30, 42)
    # the driver's roof hatch, and the travel lock: a saddle and two arms the barrel rests between, straight ahead
    dh = part("hull", "driver_hatch", "hatch")
    lathe(dh, (84, 24, CAB_ROOF - 0.4), (0, 0, 1), [(0, 9.5), (2.0, 8.6)], n=8, phase=math.pi / 8)
    lk = part("hull", "travel_lock", "lock")
    box(lk, 95, 105, -11, 11, CAB_ROOF - 0.5, 104.4)
    for s in (1, -1):
        y0, y1 = sorted((s * 6.2, s * 10.5))
        box(lk, 96.5, 103.5, y0, y1, 104.4, 109.0)

# ============================================================================================ the gun house (turret bone)
def gun_house():
    lean = 0.0032
    # the floor on the turntable, the side walls (thin, open at the back), the front cheeks either side of the gun's slot
    fl = part("turret", "floor", "deck")
    box(fl, TX(-58), TX(42), -46, 46, TZ(0), TZ(3), bottom=False)
    wall = [(-58, 3), (40, 3), (45, 16), (36, HOUSE_ROOF), (-52, HOUSE_ROOF), (-58, HOUSE_ROOF - 6)]
    cheek = [(10, 3), (40, 3), (45, 16), (36, HOUSE_ROOF), (10, HOUSE_ROOF)]
    W = lambda poly: [(TX(x), TZ(z)) for x, z in poly]
    for s, tag in ((1, "l"), (-1, "r")):
        w = part("turret", f"wall_{tag}", "turret")
        y0, y1 = sorted((s * 42.5, s * 47.0))
        xz_prism(w, W(wall), y0, y1, lean=lean, z0=TZ(3))
        ch = part("turret", f"cheek_{tag}", "turret", bevel=0.8)
        y0, y1 = sorted((s * 14.0, s * 43.0))
        xz_prism(ch, W(cheek), y0, y1, lean=lean, z0=TZ(3))
    # the roof: over the back of the house; in front of it the slot the gun rises through
    for k, (x0, x1) in enumerate(((-52, -16), (-16, 10))):
        rf = part("turret", f"roof_{'ab'[k]}", "turret")
        box(rf, TX(x0), TX(x1), -41.8, 41.8, TZ(HOUSE_ROOF - 3.5), TZ(HOUSE_ROOF))
    # the gunner's cupola (open), its hatch lid standing behind it, two vision blocks; the gun-layer's sight on the left cheek
    cu = part("turret", "cupola", "cupola")
    cc = (0.0, 25.0)
    lathe(cu, T((cc[0], cc[1], HOUSE_ROOF - 0.4)), (0, 0, 1), [(0, 13.6), (4.8, 13.6), (5.5, 12.8), (5.5, 11.6), (0.9, 11.6)], n=10, cap0=False, cap1=False)
    lathe(part("turret", "cupola_floor", "inside"), T((cc[0], cc[1], HOUSE_ROOF)), (0, 0, 1), [(0, 11.6), (0.5, 11.6)], n=10, cap0=False)
    for k, a in enumerate((-30.0, 30.0)):
        vb = part("turret", f"cupola_block{k}", "sight")
        c = (cc[0] + 13.7 * math.cos(math.radians(a)), cc[1] + 13.7 * math.sin(math.radians(a)))
        box(vb, TX(c[0] - 1.6), TX(c[0] + 1.6), c[1] - 2.2, c[1] + 2.2, TZ(HOUSE_ROOF + 1.5), TZ(HOUSE_ROOF + 4.5))
    lid = part("turret", "cupola_lid", "hatch")
    hinge = (cc[0] - 13.4, cc[1], HOUSE_ROOF + 6.0)
    tilt = math.radians(150)   # it lies well back, out of the gunner's way
    ring = []
    for k in range(10):
        a = 2 * math.pi * k / 10
        x, y = 11.8 * math.cos(a) + 11.8, 11.8 * math.sin(a)
        ring.append(T((hinge[0] - x * math.cos(math.pi - tilt), hinge[1] + y, hinge[2] + x * math.sin(tilt))))
    prism(lid, ring, (-1.4 * math.sin(tilt), 0, 1.4 * math.cos(tilt)))
    sg = part("turret", "layer_sight", "sight")
    box(sg, TX(20), TX(30), 29, 37, TZ(HOUSE_ROOF - 0.5), TZ(HOUSE_ROOF + 6),
        xf=lambda q: (q[0] - (q[2] - TZ(HOUSE_ROOF)) * 0.4 if q[0] > TX(25) else q[0], q[1], q[2]))
    # the trunnions' bosses on the cheeks outside
    for s, tag in ((1, "l"), (-1, "r")):
        tb = part("turret", f"trunnion_boss_{tag}", "collar")
        yz = 47.0 * (1 - 0.0032 * (GUN_AT[2] - 3))
        lathe(tb, T((GUN_AT[0], s * (yz - 0.6), GUN_AT[2])), (0, s, 0), [(0, 7.5), (2.6, 5.5)], n=8, phase=math.pi / 8, cap0=False)
    # applique plates over the front of the walls (thin: they tear), with the team's panel, number and badge
    for s, tag in ((1, "l"), (-1, "r")):
        ap = part("turret", f"skirt_house_{tag}", "skirt")
        zc = 23.0
        yc = 47.0 * (1 - 0.0032 * (zc - 3)) + 0.15
        plate(ap, T((5, s * yc, zc)), (0, s, 47.0 * 0.0032), (1, 0, 0), [(-17, -17), (16, -17), (16, 17), (-17, 17)], 1.3)
    # the left side's ammunition boxes; the right side's open shell rack, three rounds in it
    for k, (x0, x1, z1) in enumerate(((-55, -34, 30), (-32, -13, 27))):
        ab = part("turret", f"ammo_box{k}", "box", bevel=0.5)
        box(ab, TX(x0), TX(x1), 44.5, 56.5, TZ(7), TZ(z1))
    rk = part("turret", "shell_rack", "rack", smooth=False)
    for x0 in (-55, -14):
        box(rk, TX(x0), TX(x0 + 2.2), -57, -44.5, TZ(6), TZ(34))
    for z in (6, 32):
        box(rk, TX(-53), TX(-14), -57.5, -55.5, TZ(z), TZ(z + 2))
    for k, z in enumerate((13.0, 21.0, 29.0)):
        sl = part("turret", f"shell{k}", "shell")
        lathe(sl, T((-52.5, -51.0, z)), (1, 0, 0), [(0, 3.5), (24, 3.5), (32, 2.1), (37, 0.6)], n=6)
    # inside: the elevating gear's box and pinion
    gb = part("turret", "elevating_box", "mg")
    box(gb, TX(26), TX(38), -14, -9.6, TZ(3), TZ(12))
    # the loader's step at the open back, with hand rails; two whip antennas at the rear corners
    st = part("turret", "step", "deck")
    box(st, TX(-70), TX(-57), -40, 40, TZ(0.5), TZ(3))
    rl = part("turret", "rails", "rack", smooth=False)
    for s in (1, -1):
        y0, y1 = sorted((s * 37.5, s * 40))
        box(rl, TX(-70), TX(-58), y0, y1, TZ(20), TZ(22.2))
        box(rl, TX(-70), TX(-67.6), y0, y1, TZ(3), TZ(20))
    for s, tag in ((1, "l"), (-1, "r")):
        ab = part("turret", f"antenna_base_{tag}", "mg")
        lathe(ab, T((-49, s * 40, HOUSE_ROOF)), (0, 0, 1), [(0, 2.2), (4, 1.7)], n=6)
        aw = part("turret", f"antenna_whip_{tag}", "antenna", smooth=False)
        lathe(aw, T((-49, s * 40, HOUSE_ROOF + 4)), (-0.13, s * 0.04, 1), [(0, 0.7), (72, 0.28)], n=3)

# ============================================================================================ the gun (gun bone) and barrel (barrel bone)
def oct_ring(x, hy, hz, c):
    return [G((x, hy - c, -hz)), G((x, hy, -hz + c)), G((x, hy, hz - c)), G((x, hy - c, hz)),
            G((x, -hy + c, hz)), G((x, -hy, hz - c)), G((x, -hy, -hz + c)), G((x, -hy + c, -hz))]

def gun():
    cr = part("gun", "cradle", "mantlet")
    loft(cr, [oct_ring(-20, 10, 9, 3), oct_ring(16, 10, 9, 3)])
    mt = part("gun", "mantlet", "mantlet")
    loft(mt, [oct_ring(16, 15.5, 15, 5), oct_ring(22, 14, 13.5, 4.5), oct_ring(27, 9.5, 9, 3)])
    for s, tag in ((1, "l"), (-1, "r")):
        tn = part("gun", f"trunnion_{tag}", "mg")
        lathe(tn, G((0, s * 9.5, 0)), (0, s, 0), [(0, 4.4), (4.8, 4.4)], n=8, cap0=False)
        # the recuperators over the barrel
        rc = part("gun", f"recuperator_{tag}", "barrel")
        lathe(rc, G((-18, s * 5.6, 9.6)), (1, 0, 0), [(0, 3.4), (78, 3.4), (84, 2.6)], n=6)
    bf = part("gun", "buffer", "barrel")
    lathe(bf, G((-14, 0, -9.6)), (1, 0, 0), [(0, 3.0), (52, 3.0), (54, 2.2)], n=6)
    yk = part("gun", "yoke", "mantlet")
    box(yk, G((60, 0, 0))[0], G((66, 0, 0))[0], -9.5, 9.5, G((0, 0, 5.2))[2], G((0, 0, 13.8))[2])
    # the elevating arc: a toothed sector under the cradle's right side, meshing with the pinion in the box below
    arc = part("gun", "elevating_arc", "gear")
    a0, a1, n = -152.0, -73.0, 5
    outer = [(23 * math.cos(math.radians(a0 + (a1 - a0) * k / n)), 23 * math.sin(math.radians(a0 + (a1 - a0) * k / n))) for k in range(n + 1)]
    inner = [(15 * math.cos(math.radians(a0 + (a1 - a0) * k / n)), 15 * math.sin(math.radians(a0 + (a1 - a0) * k / n))) for k in range(n, -1, -1)]
    prism(arc, [G((x, -10.8, z)) for x, z in outer + inner], (0, -2.6, 0))

def barrel():
    bb = part("barrel", "breech", "breech", bevel=1.0)
    box(bb, G((-26, 0, 0))[0], G((-6, 0, 0))[0], -9, 9, G((0, 0, -9))[2], G((0, 0, 9))[2])
    lv = part("barrel", "breech_lever", "mg")
    box(lv, G((-24, 0, 0))[0], G((-12, 0, 0))[0], -12.5, -9, G((0, 0, -2))[2], G((0, 0, 2))[2])
    br = part("barrel", "breech_ring", "barrel")
    lathe(br, G((-6, 0, 0)), (1, 0, 0), [(0, 8.2), (11, 8.2), (12, 6.6)], n=8, phase=math.pi / 8)
    ti = part("barrel", "tube_in", "barrel")
    lathe(ti, G((6, 0, 0)), (1, 0, 0), [(0, 6.4), (44, 5.8), (72, 5.4), (74, 7.0), (94, 7.0), (96, 5.3), (98, 5.3)],
          n=8, phase=math.pi / 8, cap0=False)
    to = part("barrel", "tube_out", "barrel")
    lathe(to, G((104, 0, 0)), (1, 0, 0), [(-6, 5.3), (102, 4.7)], n=8, phase=math.pi / 8, cap0=False, cap1=False)
    mb = part("barrel", "brake", "barrel")
    lathe(mb, G((206, 0, 0)), (1, 0, 0), [(0, 4.7), (0, 8.4), (9, 8.4), (9, 6.0), (13, 6.0), (13, 8.4), (24, 8.4), (24, 4.4)],
          n=8, phase=math.pi / 8, cap0=False)

# ============================================================================================ the wheels
def wheels():
    for s, tag in ((1, "l"), (-1, "r")):
        for k, x in enumerate(WHEEL_X):
            bone = f"wheel_{tag}{k + 1}"
            ty = part(bone, "tyre", "tyre")
            y0 = s * (WHEEL_Y - TYRE_W / 2)
            lathe(ty, (x, y0, WHEEL_Z), (0, s, 0), [(0, 17.5), (2.4, WHEEL_R), (TYRE_W - 2.4, WHEEL_R), (TYRE_W, 17.5)],
                  n=WHEEL_N, phase=math.pi / WHEEL_N)
            hb = part(bone, "hub", "hub")
            lathe(hb, (x, s * (WHEEL_Y + TYRE_W / 2 - 0.2), WHEEL_Z), (0, s, 0), [(0, 13), (1.8, 9.5), (3.8, 4.4)],
                  n=8, phase=math.pi / 8, cap0=False)

# ============================================================================================ the stabilisers: two legs and the spade
DEPLOY = {}
FEET = {}

def legs():
    """Each leg made where it stands deployed (its pad flat on the ground under the raised hull), then turned back up to travel:
    folded back, lying level along the hull's rear quarter behind the rear wheels."""
    for s, tag in ((1, "l"), (-1, "r")):
        bone = f"leg_{tag}"
        H = (LEG_AT[0], s * LEG_AT[1], LEG_AT[2])
        Hw = hull_deployed(H)
        a = math.radians(LEG_BACK)
        d = (-math.sin(a), 0.0, -math.cos(a))              # down the leg, deployed, in the world: leaning back against the recoil
        ey = (0.0, 1.0, 0.0)
        en = norm(cross(d, ey))
        L = (Hw[2] - PAD_T) / math.cos(a)
        F = add(Hw, mul(d, L))
        ps = []
        sl = part(bone, "sleeve", "leg")
        loft(sl, [section(add(Hw, mul(d, t)), ey, en, 4.2, w) for t, w in ((-6, 5.0), (27, 5.0), (30, 3.8))])
        ps.append(sl)
        kn = part(bone, "knuckle", "rack")
        lathe(kn, add(Hw, (0, -s * 6.5, 0)), (0, s, 0), [(0, 5.0), (13, 5.0)], n=8, phase=math.pi / 8)
        ps.append(kn)
        rd = part(bone, "rod", "rod")
        lathe(rd, add(Hw, mul(d, 28)), d, [(0, 2.7), (L - 28 - 1.0, 2.7), (L - 28 - 0.5, 4.0), (L - 28 + 0.6, 4.0)], n=6)
        ps.append(rd)
        pd = part(bone, "pad", "leg")
        box(pd, F[0] - 9.5, F[0] + 9.5, F[1] - 6.5, F[1] + 6.5, -0.3, PAD_T)
        ps.append(pd)
        # the turn back: deployed (hull space) -> travel, about y through the hinge
        dh = rot_y(d, -DEPLOY_RY)
        theta = math.degrees(math.atan2(dh[2], -dh[0]))     # rot_y((-1, 0, 0), theta) = (-cos, 0, sin) = the leg's way, deployed
        stow = lambda w, H=H, theta=theta: add(rot_y(sub(hull_rest(w), H), -theta), H)
        for p in ps:
            remap(p, stow)
        DEPLOY[bone] = [0, 0, 0, 0, round(theta, 3), 0]
        FEET[bone] = stow((F[0], F[1], 0.0))

def spade():
    bone = "spade"
    H = SPADE_AT
    Hw = hull_deployed(H)
    a = math.radians(SPADE_BACK)
    d = (-math.sin(a), 0.0, -math.cos(a))
    eb = (math.cos(a), 0.0, -math.sin(a))                 # across the blade: to the hull's side of it, travelling: behind
    L = (Hw[2] + 4.0) / math.cos(a)                       # its teeth 4 into the ground
    ps = []
    hg = part(bone, "hinge", "rack")
    lathe(hg, add(Hw, (0, -26, 0)), (0, 1, 0), [(0, 4.4), (52, 4.4)], n=8, phase=math.pi / 8)
    ps.append(hg)
    arms = part(bone, "arms", "spade")
    for y in (-22.0, 22.0):
        loft(arms, [section(add(add(Hw, (0, y, 0)), mul(d, t)), eb, (0, 1, 0), 3.2, 3.2) for t in (-3, L - 18)])
    br = part(bone, "brace", "spade")
    loft(br, [[add(add(Hw, mul(d, t)), add(mul(eb, e), (0, y, 0))) for t, e in ((14, -2.6), (20, -2.6), (20, 2.6), (14, 2.6))] for y in (-22, 22)])
    ps.append(arms); ps.append(br)
    bl = part(bone, "blade", "spade")
    # its outline across (y) and along the arms (t): the heel, then the five teeth from left to right
    teeth = []
    for k in range(6):
        y = 34 - k * 68 / 5.0
        teeth.append((y, L))
        if k < 5:
            teeth.append((y - 68 / 10.0, L - 5.5))
    outline = [(-34, L - 26), (34, L - 26)] + teeth
    poly = [add(add(Hw, mul(d, t)), add((0, y, 0), mul(eb, 3.2))) for y, t in outline]
    prism(bl, poly, mul(eb, 3.0))
    ps.append(bl)
    dh = rot_y(d, -DEPLOY_RY)
    theta = math.degrees(math.atan2(dh[0], dh[2]))         # rot_y((0, 0, 1), theta) = (sin, 0, cos)
    stow = lambda w: add(rot_y(sub(hull_rest(w), H), -theta), H)
    for p in ps:
        remap(p, stow)
    DEPLOY[bone] = [0, 0, 0, 0, round(theta, 3), 0]
    FEET[bone] = stow(add(Hw, mul(d, L)))

# ============================================================================================ the wreck's own pieces (on the ground)
def wreck_pieces():
    # the barrel's outer half and its brake, broken off and lying on the ground by the left front wheel
    yaw = math.radians(12)
    ax = norm((math.cos(yaw), math.sin(yaw), 0.026))
    base = (52.0, 92.0, 4.9)
    wb = part("root", "wreck_barrel", "barrel")
    lathe(wb, base, ax, [(0, 3.6), (1.2, 5.3), (102, 4.7)], n=8, phase=math.pi / 8, cap1=False)
    wm = part("root", "wreck_brake", "barrel")
    lathe(wm, add(base, mul(ax, 102)), ax, [(0, 4.7), (0, 8.4), (9, 8.4), (9, 6.0), (13, 6.0), (13, 8.4), (24, 8.4), (24, 4.4)], n=8, phase=math.pi / 8, cap0=False)
    # the gun house roof's front plate, blown off, lying bent on the ground on the right
    wr = part("root", "wreck_roof", "turret")
    c0 = (-70.0, -104.0)
    a = math.radians(-24)
    pts = lambda x, y, z: (c0[0] + x * math.cos(a) - y * math.sin(a), c0[1] + x * math.sin(a) + y * math.cos(a), z)
    rise = lambda x: max(0.0, x - 6) * 0.9      # bent up along its front edge
    loft(wr, [[pts(x, -44, 0.3 + rise(x)), pts(x, 44, 2.8 + rise(x)), pts(x, 44, 6.3 + rise(x)), pts(x, -44, 3.8 + rise(x))] for x in (-13, 6, 13)])

# ============================================================================================ what vehlib.main asks of a vehicle
NUMBERS = {"neutral": "52", "msr": "1-31", "ins": "2-47"}
SOOT = [(EXHAUST, 18, 0.9), ((G((228, 0, 0))), 14, 0.5)]
TORN = ("skirt",)
IMPACT_SEED = 4417
IMPACT_ZONES = ("cab", "hull", "skirt", "turret", "box", "deck")
WRECK_PAINTS = True
TRACK = None

def build():
    hull(); gun_house(); gun(); barrel(); wheels(); legs(); spade(); wreck_pieces()
    return {}

def markings(pc):
    p, n, zone = pc.p, pc.n, pc.zone
    bone = pc.s.bone
    side, top = pc.side, pc.top
    tl = p - np.array(TURRET_AT, np.float32)
    gl = tl - np.array(GUN_AT, np.float32)
    house = bone == "turret"
    # the zones of their own colour: the legs' chromed rods, the breech's bare steel, the elevating arc, the rounds in the rack
    pc.col[zone == "rod"] = C(0.62, 0.62, 0.59)
    pc.col[zone == "breech"] = C(0.30, 0.30, 0.29)
    gear = zone == "gear"
    pc.col[gear] = C(0.15, 0.14, 0.13)
    r = np.sqrt(gl[:, 0] ** 2 + gl[:, 2] ** 2)
    ang = np.arctan2(gl[:, 2], gl[:, 0])
    pc.col[gear & (r > 21) & (((ang / np.pi * 60) % 1.0) < 0.45)] = C(0.30, 0.29, 0.27)
    shell = zone == "shell"
    u = (p[:, 0] - pc.s.lo[:, 0]) / np.maximum(1e-3, pc.s.hi[:, 0] - pc.s.lo[:, 0])
    pc.col[shell] = C(0.60, 0.46, 0.20)
    pc.col[shell & (u > 0.62)] = C(0.24, 0.27, 0.17)
    pc.col[shell & (np.abs(u - 0.80) < 0.03)] = C(0.80, 0.62, 0.12)
    pc.col[shell & (u < 0.03)] = C(0.42, 0.32, 0.14)
    # the team's big panels: the cab doors, the gun house's applique plates and its ammunition boxes, the roofs
    pan = np.zeros(pc.cnt, bool)
    pan |= (zone == "cab") & side & (p[:, 0] > 66) & (p[:, 0] < 126) & (p[:, 2] > 49) & (p[:, 2] < 77)
    pan |= (zone == "skirt") & house & side
    pan |= (zone == "box") & house & (np.abs(n[:, 1]) > 0.8)
    pan |= (zone == "box") & (bone == "hull") & side & (p[:, 0] < -60) & (p[:, 0] > -116)
    roof_badge = np.sqrt((tl[:, 0] - 2) ** 2 + (tl[:, 1] - 25) ** 2) > 12
    pan |= (zone == "turret") & house & top & (tl[:, 0] > -50) & (tl[:, 0] < 9) & roof_badge
    pan |= (zone == "cab") & top & (p[:, 0] > 108)
    pan |= (zone == "barrel") & (gl[:, 0] > 76) & (gl[:, 0] < 99)
    pc.panel(pan)
    for s in (1, -1):
        door = (zone == "cab") & (n[:, 1] * s > 0.55)
        pc.badge(door, -s * (p[:, 0] - 96), p[:, 2] - 63, 10.5)
        ap = (zone == "skirt") & house & (n[:, 1] * s > 0.55)
        pc.text(ap, -s * (tl[:, 0] - 5), tl[:, 2] - 31, 8.0)
        pc.badge(ap, -s * (tl[:, 0] - 5), tl[:, 2] - 15.5, 7.6)
        bn = (zone == "box") & (bone == "hull") & (n[:, 1] * s > 0.55) & (p[:, 0] < -60)
        pc.text(bn, -s * (p[:, 0] + 91), p[:, 2] - 65, 7.5)
        bx = (zone == "box") & house & (n[:, 1] * s > 0.8)
        pc.text(bx, -s * (tl[:, 0] + 44.5), tl[:, 2] - 19, 5.5, "155")
    # read from above (the front at the top of the picture): the gun house roof's badge, the number on the cab roof
    pc.badge((zone == "turret") & house & top, -tl[:, 1], tl[:, 0] + 24, 17.0)
    pc.text((zone == "cab") & top & (p[:, 0] > 108), -p[:, 1], p[:, 0] - 118, 8.0)
    pc.text((zone == "cab") & (n[:, 0] > 0.7) & (p[:, 2] < 62), p[:, 1], p[:, 2] - 53.5, 7.0)
    # hazard stripes: the bumper, the legs, the spade's blade, the travel lock, the muzzle brake, the step's edge
    pc.stripes((zone == "hull") & (p[:, 0] > 149), p[:, 1] + p[:, 2])
    pc.stripes(zone == "leg", p[:, 0] + p[:, 2] + 0.5 * np.abs(p[:, 1]), 4.5)
    blade = (zone == "spade") & (pc.s.bone == "spade")
    pc.stripes(blade & (p[:, 2] > 82), p[:, 2] + p[:, 1], 4.5)
    pc.stripes(zone == "lock", p[:, 1] + p[:, 2], 3.0)
    pc.stripes((zone == "barrel") & (gl[:, 0] > 205) & (bone == "barrel"), tl[:, 1] + tl[:, 2], 2.6)
    pc.stripes((zone == "deck") & house & (tl[:, 0] < -58), tl[:, 1], 5.0)
    # the number on the spade's back, read from behind, under its stripes
    pc.text(blade & (n[:, 0] < -0.7) & (p[:, 2] < 81), -p[:, 1], p[:, 2] - 74, 7.5)
    # the engine deck's grille, the windscreen plate's slits, seams on the hull and the cab, the bore, the tail lamps' red
    deckg = (zone == "deck") & (bone == "hull") & top & (p[:, 0] > 21) & (p[:, 0] < 55) & (np.abs(p[:, 1]) > 6) & (np.abs(p[:, 1]) < 44)
    slat = (p[:, 0] / 3.0) % 1.0 < 0.5
    pc.col[deckg & slat] = C(0.05, 0.05, 0.05)
    pc.col[deckg & ~slat] *= 0.75
    slit = (zone == "scrap") & (p[:, 0] > 128) & (np.abs(p[:, 2] - 93.5) < 1.5) & (np.abs(np.abs(p[:, 1]) - 22) < 15)
    pc.col[slit] = C(0.02, 0.02, 0.02)
    big = np.isin(zone, ["hull", "cab", "turret"])
    seam = big & side & (np.abs(((p[:, 0] + 8) / 46.0) % 1.0 - 0.5) > 0.488)
    seam |= (zone == "cab") & side & ((np.abs(p[:, 0] - 66) < 0.6) | (np.abs(p[:, 0] - 126) < 0.6) | (np.abs(p[:, 2] - 49) < 0.6)) & (p[:, 2] < 88)
    pc.col[seam] *= 0.62
    bolts = (zone == "skirt") & side & (np.abs(np.abs(tl[:, 2] - 23) - 15.5) < 0.9) & (np.abs((tl[:, 0] / 6.0) % 1.0 - 0.5) < 0.14) & house
    pc.col[bolts] = pc.col[bolts] * 0.5 + 0.06
    pc.col[(zone == "barrel") & (bone == "barrel") & (np.abs(gl[:, 0] - MUZZLE_X) < 0.6) & (np.sqrt(gl[:, 1] ** 2 + gl[:, 2] ** 2) < 3.4)] = C(0.02, 0.02, 0.02)
    ports = (zone == "barrel") & (bone == "barrel") & (gl[:, 0] > 206) & (np.abs(n[:, 1]) > 0.8) & (np.abs(gl[:, 2]) < 4.5) \
        & ((np.abs(gl[:, 0] - 210.5) < 3.2) | (np.abs(gl[:, 0] - 224) < 4.2))
    pc.col[ports] = C(0.03, 0.03, 0.03)
    pc.col[(zone == "lamp") & (n[:, 0] < -0.6)] = C(0.55, 0.08, 0.05)
    # the muzzle end and the brake sooted
    pc.extra_soot = ((zone == "barrel") * (bone == "barrel") * smooth(150, 225, gl[:, 0]) * 0.7).astype(np.float32)

def rig(objs, info):
    r3 = lambda q: [round(float(v), 3) for v in q]
    if "--count" in V.ARGS:   # each part's triangles, the costliest first
        counts = []
        for o in objs:
            o.data.calc_loop_triangles()
            counts.append((len(o.data.loop_triangles), o.name))
        for c, nm in sorted(counts, reverse=True)[:60]:
            print(f"  {c:5d} {nm}")
    tw = lambda q: r3(T(q))
    gw = lambda q: r3(G(q))
    bones = [
        {"name": "root", "parent": None, "at": [0, 0, 0]},
        {"name": "hull", "parent": "root", "at": list(HULL_PIVOT)},
        {"name": "turret", "parent": "hull", "at": list(TURRET_AT)},
        {"name": "gun", "parent": "turret", "at": gw((0, 0, 0))},
        {"name": "barrel", "parent": "gun", "at": gw((0, 0, 0))},
    ] + [{"name": f"wheel_{tag}{k + 1}", "parent": "root", "at": [x, s * WHEEL_Y, round(WHEEL_Z, 3)]}
         for s, tag in ((1, "l"), (-1, "r")) for k, x in enumerate(WHEEL_X)] + [
        {"name": "leg_l", "parent": "hull", "at": list(LEG_AT)},
        {"name": "leg_r", "parent": "hull", "at": [LEG_AT[0], -LEG_AT[1], LEG_AT[2]]},
        {"name": "spade", "parent": "hull", "at": list(SPADE_AT)},
    ]
    att = [
        {"name": "muzzle", "bone": "barrel", "at": gw((MUZZLE_X + 1, 0, 0))},
        {"name": "exhaust", "bone": "hull", "at": [EXHAUST[0] - 1, EXHAUST[1], EXHAUST[2]]},
        {"name": "gunner_eye", "bone": "turret", "at": tw((10, 24, 51))},
        {"name": "driver_eye", "bone": "hull", "at": [100, 24, 94]},
        {"name": "driver_seat", "bone": "hull", "at": [98, 24, 58]},
        {"name": "gunner_seat", "bone": "turret", "at": tw((6, 24, 12))},
        {"name": "fx_engine", "bone": "hull", "at": [36, 22, DECK_TOP + 1]},
        {"name": "foot_l", "bone": "leg_l", "at": r3(FEET["leg_l"])},
        {"name": "foot_r", "bone": "leg_r", "at": r3(FEET["leg_r"])},
        {"name": "spade_tip", "bone": "spade", "at": r3(FEET["spade"])},
        {"name": "breech", "bone": "barrel", "at": gw((-27, 0, 0))},
        {"name": "fx_house", "bone": "turret", "at": tw((-30, 0, HOUSE_ROOF + 1))},
    ]
    fx = [
        ("engine", "hull", [36, 22, DECK_TOP + 1], [0, 0, 1], "smoke"), ("exhaust", "hull", [EXHAUST[0] - 1, EXHAUST[1], EXHAUST[2]], [-1, -0.4, 0.3], "smoke"),
        ("cab_roof", "hull", [80, -20, CAB_ROOF + 0.5], [0, 0, 1], "smoke"), ("cab_side_l", "hull", [96, 55, 66], [0, 1, 0], "sparks"),
        ("cab_side_r", "hull", [96, -55, 66], [0, -1, 0], "sparks"), ("house_l", "turret", tw((5, 47.5, 23)), [0, 1, 0], "sparks"),
        ("house_r", "turret", tw((5, -47.5, 23)), [0, -1, 0], "sparks"), ("ammo_l", "turret", tw((-34, 57, 20)), [0, 1, 0.3], "smoke"),
        ("shell_rack_r", "turret", tw((-34, -57, 20)), [0, -1, 0.3], "sparks"), ("house_roof", "turret", tw((-30, 0, HOUSE_ROOF + 0.5)), [0, 0, 1], "smoke"),
        ("wheel_l1", "root", [WHEEL_X[0], WHEEL_Y + 10, WHEEL_Z], [0, 1, 0], "smoke"), ("hull_side_r", "hull", [-64, -63, 54], [0, -1, 0], "sparks"),
    ]
    world = {b["name"]: b["at"] for b in bones}
    fx_list = [{"name": nm, "bone": b, "at": r3(at), "local": [round(a - w, 3) for a, w in zip(at, world[b])], "out": out, "for": kind}
               for nm, b, at, out, kind in fx]
    return {
        "bones": bones, "attachments": att, "fx": fx_list,
        # the stabilisers' turns (degrees, as frame() takes them: [dx, dy, dz, about x, about y, about z]) and the hull's lift that put
        # the legs' pads and the spade's teeth on the ground; deploy plays them in, undeploy out
        "deploy": {"hull": [0, 0, DEPLOY_DZ, 0, DEPLOY_RY, 0], **DEPLOY},
        "turret_pivot": list(TURRET_AT), "gun_pivot": gw((0, 0, 0)), "muzzle_rest": gw((MUZZLE_X + 1, 0, 0)),
        "wheels": {"radius": WHEEL_R, "x": WHEEL_X, "y": WHEEL_Y, "z": round(WHEEL_Z, 3), "width": TYRE_W, "steer": "front axle (wheel_l1, wheel_r1)"},
        # the ground points for the code: the front axle frontDist ahead of the origin, the rear axle rearDist behind it (the tandem's
        # middle at tandemDist), the wheels' middles track apart; deployed, the legs' pads and the spade's teeth
        "ground": {"frontDist": WHEEL_X[0], "rearDist": -WHEEL_X[2], "tandemDist": -(WHEEL_X[1] + WHEEL_X[2]) / 2, "track": 2 * WHEEL_Y,
                   "deployed_feet": [r3(hull_deployed_leg) for hull_deployed_leg in DEPLOYED_FEET]},
        # the wreck: the barrel broken (its outer half and brake lie on the ground: wreck_only), the gun house's front roof blown off
        # (on the ground), the cupola's lid, the antennas, an ammunition box, the right applique plate and two rounds gone, a fender,
        # a lamp, and the right rear tyre burnt away
        "wreck_drops": [o.name for o in objs if any(k in o.name for k in ("barrel__tube_out", "barrel__brake", "roof_b", "cupola_lid", "antenna_whip",
                                                                          "ammo_box1", "skirt_house_r", "turret__shell0", "turret__shell2", "skirt_fender_fl",
                                                                          "lamp_l", "wheel_r3__tyre"))],
        "wreck_only": [o.name for o in objs if "wreck_" in o.name],
    }

DEPLOYED_FEET = []

def _deployed_feet():
    """Where the pads and the spade's teeth end up deployed (to check they are on the ground)."""
    out = []
    for bone in ("leg_l", "leg_r", "spade"):
        at = {"leg_l": LEG_AT, "leg_r": (LEG_AT[0], -LEG_AT[1], LEG_AT[2]), "spade": SPADE_AT}[bone]
        rx, ry = DEPLOY[bone][3], DEPLOY[bone][4]
        q = sub(FEET[bone], at)
        q = rot_x(q, rx) if rx else rot_y(q, ry)
        out.append(hull_deployed(add(q, at)))
    return out

_build = build
def build():
    _build()
    DEPLOYED_FEET.extend(_deployed_feet())
    print("deployed feet (want z 0, 0, -4):", [tuple(round(v, 2) for v in f) for f in DEPLOYED_FEET])
    return {}

if "--count" in V.ARGS:
    # a quick look at the shape's cost alone (no paint, nothing written): blender ... --python arty_build.py -- --count
    import bpy
    bpy.ops.wm.read_factory_settings(use_empty=True)
    build()
    objs = V.build_objects()
    rig(objs, {})
    print("total", V.measure(objs, lambda nm: "wreck_" in nm))
else:
    V.main(sys.modules[__name__], HERE)

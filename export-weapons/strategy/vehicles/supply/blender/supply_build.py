# HAVOC 9 Strategy mode: the supply truck (st_supply), modelled and painted by script in Blender, with the vehicles' library
# (../../lib/vehlib.py). It carries supplies to the outposts; what lies on its bed shows how much is left.
#
#   node ../../run.mjs supply model mdl     (or: blender --background --factory-startup --python-exit-code 1 --python supply_build.py)
#
# Writes ../source/st_supply.obj, .mtl and rig.json, the paints into ../work, and the load's own picture (load.png, load_burnt.png).
#
# The design, our own: a huge old eight-wheeler, the cab over its front axle. A rounded cab with a split windscreen (open: the driver
# and the man beside him are seen in it), a snub nose with a slatted grille, a heavy bumper with a winch; behind the cab the engine's
# deck with the spare wheel standing on it, an exhaust stack and an air cleaner; a long flatbed with plank sides (one replaced by a
# sheet of scrap) and a short canvas hood on hoops. The load is apart from the truck: three loads, each the one before and more
# (crates, sacks, drums, jerrycans; the full one under half a net), with a picture of their own that no side and no damage changes.
import os, sys, math
import numpy as np
import bpy
from mathutils import Vector
from mathutils.bvhtree import BVHTree
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "lib"))
import vehlib as V
from vehlib import part, loft, prism, xz_prism, box, lathe, plate, quad, add, norm, C, smooth, fbm, mix

NAME = "st_supply"
ATLAS = 512

# ============================================================================================ the numbers (GoldSrc units)
HULL_PIVOT = (0.0, 0.0, 50.0)
WHEEL_X = [142.0, 80.0, -84.0, -146.0]   # the first two steer
WHEEL_R, WHEEL_Y, TYRE_W, SIDES = 25.0, 51.0, 20.0, 12
WHEEL_Z = WHEEL_R * math.cos(math.pi / SIDES)   # the tyre stands on its flat
BELT, EAVES, ROOF = 96.0, 131.0, 141.0   # the cab: the windows' bottom and top, the roof
BED_Z, BED_X0, BED_X1 = 66.0, -188.0, 50.0
SIDE_H = 24.0                            # the bed's plank sides
HOOP_TOP = 150.0
HOOPS = (-22.0, 11.5, BED_X1 - 5)          # the canvas goes from the first to the last
EXHAUST_TOP = (90.0, -51.0, 156.0)
BURST = "wheel_r3__tyre"                 # the tyre that hangs in shreds in the second damage stage

def rounded(z, xb, xf, hw, c):
    """The cab's outline seen from above at a height: square behind, its front corners cut."""
    return [(xb, -hw, z), (xf - c, -hw, z), (xf - c * 0.3, -hw + c * 0.3, z), (xf, -hw + c, z), (xf, hw - c, z), (xf - c * 0.3, hw - c * 0.3, z), (xf - c, hw, z), (xb, hw, z)]

# ============================================================================================ the body
def cab():
    tub = part("hull", "cab_tub", "cab")
    loft(tub, [rounded(52, 104, 184, 58, 13), rounded(60, 104, 187, 60, 13), rounded(BELT - 5, 104, 187, 60, 13), rounded(BELT, 104, 185, 58.5, 13)], cap1=False)
    quad(part("hull", "cab_deck", "inside"), [(q[0], q[1], BELT) for q in rounded(BELT, 104, 185, 58.5, 13)])
    # the posts lean back and in toward the roof
    top = lambda x, y, z: (x - (z - BELT) * 0.24 * max(0.0, (x - 120) / 65), y * (1 - (z - BELT) * 0.0016), z)
    def post(name, sec, zone="cab"):
        loft(part("hull", name, zone), [[top(x, y, BELT - 0.5) for x, y in sec], [top(x, y, EAVES + 0.5) for x, y in sec]], cap0=False, cap1=False)
    for s, tag in ((1, "l"), (-1, "r")):
        f = (lambda q: q) if s > 0 else (lambda q: [(x, -y) for x, y in reversed(q)])
        post(f"post_a_{tag}", f([(170, 58.5), (170, 54.5), (178.5, 45), (185, 44), (185, 45.5), (181, 54.6), (172, 58.5)]))
        post(f"post_b_{tag}", f([(104, 58.5), (104, 54.5), (127, 54.5), (127, 58.5)]))
    post("post_mid", [(185, -2.2), (185, 2.2), (181.5, 2.2), (181.5, -2.2)])
    box(part("hull", "cab_back", "cab"), 104, 107, -55, 55, BELT - 0.5, EAVES + 0.5, bottom=False, top=False)
    rf = part("hull", "cab_roof", "cab")
    loft(rf, [rounded(EAVES, 102, 179, 56.5, 13), rounded(EAVES + 3.5, 102, 180.5, 57, 13), rounded(ROOF - 2.2, 105, 171, 50, 12), rounded(ROOF, 112, 160, 40, 10)])
    # an old sun visor over the windscreen, bars over its right half where the glass was, the seats' backs, the steering wheel
    vs = part("hull", "skirt_visor", "skirt")
    prism(vs, [(176, -43, EAVES + 1), (176, 43, EAVES + 1), (187, 40, EAVES - 3.5), (187, -40, EAVES - 3.5)], (0.3, 0, 1.1))
    bars = part("hull", "bars", "rack", smooth=False)
    for y in (-12, -22, -32):
        a, b = top(185.6, y, BELT), top(185.6, y, EAVES)
        loft(bars, [[(q[0] - 0.7, q[1] - 0.8, q[2]), (q[0] + 0.7, q[1] - 0.8, q[2]), (q[0] + 0.7, q[1] + 0.8, q[2]), (q[0] - 0.7, q[1] + 0.8, q[2])] for q in (a, b)], cap0=False, cap1=False)
    for s, tag in ((1, "l"), (-1, "r")):
        box(part("hull", f"seat_{tag}", "seat", bevel=0.8), 128.5, 132.5, s * 28 - 13, s * 28 + 13, BELT - 1, BELT + 23, bottom=False)
    sw = part("hull", "steering", "rack", smooth=False)
    ax = norm((-0.62, 0, 0.78))
    lathe(sw, add((167, 28, 103), V.mul(ax, -0.6)), ax, [(0, 8.4), (0, 9.8), (1.2, 9.8), (1.2, 8.4), (0, 8.4)], n=10, cap0=False, cap1=False)
    lathe(sw, add((167, 28, 103), V.mul(ax, -9)), ax, [(0, 1.0), (9, 1.0)], n=4, cap0=False)
    for a in (0, 1):
        d = (0, 8.8, 0) if a else V.mul(V.cross(ax, (0, 1, 0)), 8.8)
        w = V.mul(V.cross(ax, norm(d)), 0.8)
        c = (167, 28, 103)
        for up in (0.5, -0.5):
            u = V.mul(ax, up)
            q = [add(add(c, V.sub(d, w)), u), add(add(c, add(d, w)), u), add(add(c, V.sub(w, d)), u), add(add(c, V.mul(add(d, w), -1)), u)]
            quad(sw, q if up > 0 else q[::-1])
    # the nose: a snub engine cover with the grille, round lamps in guards, the bumper with a winch and its hooks
    sn = part("hull", "nose", "body", bevel=1.4)
    xz_prism(sn, [(185, 54), (193, 56), (194, 82), (190, 90), (185, 91)], -31, 31, skip=(4,))
    box(part("hull", "grille", "grille"), 193.4, 194.8, -25, 25, 59, 81)
    for s, tag in ((1, "l"), (-1, "r")):
        lp = part("hull", f"lamp_{tag}", "lamp")
        lathe(lp, (184, s * 43.5, 71), (1, 0, 0), [(0, 6.2), (5, 7.6), (8, 7.6)], n=10, cap0=False)
        gd = part("hull", f"lampguard_{tag}", "rack", smooth=False)
        for z in (67.5, 74.5):
            box(gd, 192.6, 193.8, s * 43.5 - 8, s * 43.5 + 8, z - 0.7, z + 0.7)
        # the front corners' little lamps, a mirror on its arm, the step and the door's handle rail
        box(part("hull", f"lamp_small_{tag}", "lamp"), 182, 186.6, s * 50 - 3, s * 50 + 3, 83, 88)
        mr = part("hull", f"mirror_{tag}", "rack", smooth=False)
        box(mr, 171, 172.4, *sorted((s * 57, s * 65)), 121.5, 123)
        box(part("hull", f"mirror_glass_{tag}", "mirror"), 169.8, 172.2, *sorted((s * 59.5, s * 66.5)), 104, 121.5)
        st = part("hull", f"step_{tag}", "chassis")
        box(st, 108, 118, *sorted((s * 56, s * 65)), 41, 44)
        box(st, 108, 118, *sorted((s * 57, s * 60)), 44, 54, top=False)
        # the mudguard over the first axle: angular and thin
        fd = part("hull", f"skirt_guard_{tag}", "skirt", bevel=0.3)
        prof = [(112, 40), (119, 51), (165, 51), (174, 42), (174, 45), (166, 54.5), (118, 54.5), (112, 44)]
        y0, y1 = sorted((s * 56, s * 66))
        loft(fd, [[(x, y0, z) for x, z in prof], [(x, y1, z) for x, z in prof]])
    bp = part("hull", "bumper", "hull", bevel=1.0)
    loft(bp, [[(x, y, z) for x, y in ((176, -64), (184, -64), (194, -50), (194, 50), (184, 64), (176, 64))] for z in (29, 46)])
    wn = part("hull", "winch", "rack")
    lathe(wn, (192, -13, 38), (0, 1, 0), [(0, 6.5), (3, 6.5), (3, 4.4), (23, 4.4), (23, 6.5), (26, 6.5)], n=8)
    for s in (1, -1):
        box(part("hull", f"hook_{s}", "rack"), 193.5, 198, s * 36 - 2, s * 36 + 2, 34, 42)
    # on the roof: three marker lamps, a search lamp on the right, a rolled bedroll tied down behind
    for k, y in enumerate((-9, 0, 9)):
        box(part("hull", f"marker{k}", "lamp"), 168, 172, y - 2.2, y + 2.2, ROOF - 3.5, ROOF + 1.5, bottom=False)
    lathe(part("hull", "searchlamp", "lamp"), (157, -33, 146), (1, 0, 0.05), [(0, 3), (3, 5.4), (8, 5.4)], n=8)
    box(part("hull", "searchlamp_foot", "rack"), 159, 161, -34, -32, ROOF - 3, 142, bottom=False, top=False)
    lathe(part("hull", "bedroll", "seat"), (116, -30, ROOF + 3.6), (0, 1, 0), [(0, 3.6), (1, 4.6), (59, 4.6), (60, 3.6)], n=7)

def middle():
    # behind the cab: the engine's deck, the spare wheel on it, the exhaust stack with its silencer, the air cleaner
    en = part("hull", "engine_deck", "body", bevel=1.2)
    box(en, 56, 102, -44, 44, 50, 86, bottom=False)
    sp = part("hull", "spare_tyre", "tyre_spare")
    sp["track"] = True
    lathe(sp, (60, 8, 86 + 24), (1, 0, 0), [(0, 21), (2.5, WHEEL_R), (17.5, WHEEL_R), (20, 21)], n=12, phase=math.pi / 12)
    lathe(part("hull", "spare_hub", "hub"), (79.5, 8, 110), (1, 0, 0), [(0, 13), (1.6, 9)], n=8, cap0=False)
    box(part("hull", "spare_rack", "rack", smooth=False), 80.5, 82.5, 5.5, 10.5, 86, 124, bottom=False)
    ex = part("hull", "exhaust_stack", "exhaust")
    lathe(ex, (EXHAUST_TOP[0], EXHAUST_TOP[1], 54), (0, 0, 1), [(0, 3), (22, 3), (24, 6.4), (58, 6.4), (60, 3), (EXHAUST_TOP[2] - 54, 3)], n=8)
    ac = part("hull", "air_cleaner", "body")
    lathe(ac, (88, 47, 78), (0, 0, 1), [(0, 6), (4, 9.5), (34, 9.5), (37, 5), (44, 5), (45, 8), (50, 8), (52, 5)], n=8)
    ch = part("hull", "chassis", "chassis")
    for y in (-26, 26):
        box(ch, -186, 178, y - 5, y + 5, 36, 50)
    ax = part("hull", "axles", "chassis")
    for x in WHEEL_X:
        lathe(ax, (x, -44, WHEEL_Z), (0, 1, 0), [(0, 4), (32, 4), (37, 10), (51, 10), (56, 4), (88, 4)], n=6, cap0=False, cap1=False)
    # between the axles: two fuel drums on the left, a tool chest on the right, jerrycans in a rack over the tank
    for k, x in enumerate((-46, 4)):
        lathe(part("hull", f"tank{k}", "body"), (x, 44, 40), (1, 0, 0), [(0, 13), (1.5, 14.5), (44.5, 14.5), (46, 13)], n=10)
    tc = part("hull", "toolchest", "scrap", bevel=0.8)
    box(tc, -44, 6, -62, -32, 28, 53)
    lathe(part("hull", "air_tank", "body"), (12, -48, 40), (1, 0, 0), [(0, 6), (3, 9.5), (31, 9.5), (34, 6)], n=8)

def hoop_path(n=10):
    pts = [(-57.0, BED_Z + 2)]
    for k in range(n + 1):
        a = math.pi * (1 - k / n)
        pts.append((57 * math.copysign(abs(math.cos(a)) ** 0.72, math.cos(a)), 126 + (HOOP_TOP - 126) * math.sin(a) ** 0.8))
    return pts + [(57.0, BED_Z + 2)]

def bed():
    bd = part("hull", "bed", "bed")
    sec = [(-61, BED_Z), (61, BED_Z), (61, 60), (34, 50), (-34, 50), (-61, 60)]
    loft(bd, [[(BED_X0, y, z) for y, z in sec], [(BED_X1, y, z) for y, z in sec]])
    # plank sides in three lengths between posts (the middle one on the left is a sheet of scrap now), the tailgate, the headboard
    xs = [(BED_X0 + 2, -112), (-108, -33), (-29, BED_X1 - 4)]
    for s, tag in ((1, "l"), (-1, "r")):
        for k, (x0, x1) in enumerate(xs):
            scrap = s > 0 and k == 1
            y0, y1 = sorted((s * 58.6, s * 61.0))
            box(part("hull", f"side_{tag}{k}", "scrap" if scrap else "board"), x0, x1, y0, y1, BED_Z + (0 if scrap else 1.2), BED_Z + SIDE_H + (3 if scrap else 0), bottom=scrap)
        po = part("hull", f"stakes_{tag}", "rack", smooth=False)
        for x in (BED_X0 + 1, -110, -31):
            box(po, x - 1.8, x + 1.8, *sorted((s * 57.8, s * 62.2)), 57, BED_Z + SIDE_H + 4)
        for x in (-179, -119, -90, -52, -18, 34):     # the straps that hold the planks
            box(po, x - 1, x + 1, *sorted((s * 60.8, s * 61.8)), BED_Z - 4, BED_Z + SIDE_H - 1, bottom=False)
        # the mud flaps behind the last wheels
        box(part("hull", f"skirt_flap_{tag}", "skirt"), -181, -179.6, *sorted((s * 40, s * 62)), 22, 58, top=False)
        box(part("hull", f"lamp_tail_{tag}", "taillamp"), BED_X0 - 2.6, BED_X0, *sorted((s * 48, s * 58)), 54, 60)
    box(part("hull", "tailgate", "board"), BED_X0 - 2.2, BED_X0, -57.5, 57.5, BED_Z + 0.5, BED_Z + SIDE_H)
    po = part("hull", "stakes_tail", "rack", smooth=False)
    for y in (-40, 0, 40):
        box(po, BED_X0 - 3.2, BED_X0 - 2, y - 1.2, y + 1.2, BED_Z - 6, BED_Z + SIDE_H - 1)
    box(part("hull", "headboard", "board"), BED_X1 - 2.5, BED_X1, -58, 58, BED_Z, BED_Z + 44, bottom=False)
    # the hood: two hoops and a canvas over them, its sides ending short
    path = hoop_path()
    for k, x in enumerate(HOOPS):
        hp = part("hull", f"hoop{k}", "rack", smooth=False)
        rings = []
        for i, (y, z) in enumerate(path):
            a, b = path[max(i - 1, 0)], path[min(i + 1, len(path) - 1)]
            d = norm((b[0] - a[0], b[1] - a[1], 0)); nn = (-d[1], d[0])
            rings.append([(x - 1, y - nn[0], z - nn[1]), (x + 1, y - nn[0], z - nn[1]), (x + 1, y + nn[0], z + nn[1]), (x - 1, y + nn[0], z + nn[1])])
        loft(hp, rings, cap0=False, cap1=False)
    cv = part("hull", "canvas", "canvas", crease=60)
    arc = [(-58.6, 112)] + path[1:-1] + [(58.6, 112)]
    def ring(x, sag, hem):
        def at(t):
            out = []
            for i, (y, z) in enumerate(arc):
                l = math.hypot(y, (z - 100) * 1.2)
                o = t - sag * math.sin(math.pi * i / (len(arc) - 1))
                zz = z + (hem if i in (0, len(arc) - 1) else 0)
                out.append((x, y * (1 + o / l), zz + o * (z - 100) / l))
            return out
        return at(2.6) + at(1.2)[::-1]
    loft(cv, [ring(-29, 1.8, 4), ring(-22, 0, -2), ring(-6, 2.8, 2), ring(11.5, 0, -3), ring(28, 2.8, 1), ring(BED_X1 - 5, 0, -3), ring(BED_X1 + 1, 0.8, 0)])

def wheels():
    for s, tag in ((1, "l"), (-1, "r")):
        for k, x in enumerate(WHEEL_X):
            bone = f"wheel_{tag}{k + 1}"
            y0 = s * (WHEEL_Y - TYRE_W / 2)
            ph = math.pi / SIDES
            ty = part(bone, "tyre", "tyre")
            ty["track"] = f"{bone}__tyre" != BURST      # on the second picture, with the loads
            lathe(ty, (x, y0, WHEEL_Z), (0, s, 0), [(0, 20), (3, WHEEL_R), (TYRE_W - 3, WHEEL_R), (TYRE_W, 21), (TYRE_W - 1.2, 14.5)], n=SIDES, phase=ph, cap1=False)
            # a dished rim with its hub standing out
            lathe(part(bone, "hub", "hub"), (x, s * (WHEEL_Y + TYRE_W / 2 - 1.4), WHEEL_Z), (0, s, 0), [(-6, 14.6), (0, 14.6), (-4.5, 10.5), (-4.5, 6), (2.6, 5), (3.4, 2.5)], n=8)
            if f"{bone}__tyre" == BURST:
                lathe(part(bone, "rim_drum", "hub"), (x, y0 + s * 1.5, WHEEL_Z), (0, s, 0), [(0, 15.5), (2, 14), (TYRE_W - 5, 14), (TYRE_W - 3, 15.5)], n=10)

def fallen():
    """The wreck's own: crates burst off the bed onto the ground, a drum on its side, a few planks."""
    for k, (x, y, yaw, tip, w, d, h) in enumerate(((-38, -98, 24, 0, 52, 44, 30), (-104, -90, -14, 10, 38, 36, 24), (-60, 92, 34, -7, 42, 36, 28))):
        cr = part("root", f"fallen_crate{k}", "crate")
        c, s_, tl = math.cos(math.radians(yaw)), math.sin(math.radians(yaw)), math.radians(tip)
        def xf(q, x=x, y=y, c=c, s_=s_, tl=tl, d=d):
            lx, ly, lz = q
            ly, lz = ly * math.cos(tl) - lz * math.sin(tl), ly * math.sin(tl) + lz * math.cos(tl)
            return (x + lx * c - ly * s_, y + lx * s_ + ly * c, lz + abs(math.sin(tl)) * d / 2)
        box(cr, -w / 2, w / 2, -d / 2, d / 2, 0, h, xf=xf)
    lathe(part("root", "fallen_drum", "drum"), (-150, 86, 8.6), norm((0.8, 0.5, 0)), [(0, 9), (26, 9)], n=9)
    for k, (x, y, a, l) in enumerate(((10, 88, 0.5, 60), (-10, 94, 1.1, 44), (30, -92, -0.3, 56))):
        c, s_ = math.cos(a), math.sin(a)
        box(part("root", f"fallen_plank{k}", "board"), 0, l, -4, 4, 0, 1.6, xf=lambda q, x=x, y=y, c=c, s_=s_: (x + q[0] * c - q[1] * s_, y + q[0] * s_ + q[1] * c, q[2]))
    for k, (x, y, z, yaw, w, d, h) in enumerate(((-150, -20, BED_Z, 12, 44, 46, 22), (-70, 16, BED_Z, -20, 46, 40, 16))):
        c, s_ = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
        box(part("hull", f"fallen_burnt{k}", "crate"), -w / 2, w / 2, -d / 2, d / 2, z, z + h, bottom=False, xf=lambda q, x=x, y=y, c=c, s_=s_: (x + q[0] * c - q[1] * s_, y + q[0] * s_ + q[1] * c, q[2]))

# ============================================================================================ the loads: load1, load2 adds, load3 adds
def load_part(level, name, zone, **k):
    p = part("hull", f"load{level}_{name}", zone, **k)
    p["track"] = True      # not in the truck's atlas: rig() below unwraps and paints the loads on a picture of their own
    return p

def crate(level, name, x, y, z, w, d, h, yaw=0.0, zone="crate"):
    c, s_ = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
    box(load_part(level, name, zone), -w / 2, w / 2, -d / 2, d / 2, z, z + h, bottom=False,
        xf=lambda q: (x + q[0] * c - q[1] * s_, y + q[0] * s_ + q[1] * c, q[2]))

def sack(level, name, x, y, z, yaw=0.0, l=30.0, w=18.0, h=10.0, droop=0.0):
    c, s_ = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
    rings = []
    for t, sw, sh in ((-1, 0.62, 0.35), (-0.8, 0.95, 0.85), (0, 1.0, 1.05), (0.8, 0.95, 0.85), (1, 0.62, 0.35)):
        r = []
        for a, b in ((-1, 0.45), (-0.62, 0.05), (0.62, 0.05), (1, 0.45), (0.55, 1.0), (-0.55, 1.0)):
            lx, ly, lz = t * l / 2, a * w / 2 * sw, h * (0.5 + (b - 0.5) * sh) - droop * t * t
            r.append((x + lx * c - ly * s_, y + lx * s_ + ly * c, z + lz))
        rings.append(r)
    loft(load_part(level, name, "sack", crease=70), rings)

def drum(level, name, x, y, z, r=9.4, h=27.0):
    lathe(load_part(level, name, "drum"), (x, y, z), (0, 0, 1), [(0, r), (h - 0.8, r), (h, r - 0.8)], n=10, phase=0.3, cap0=False)

def jerry(level, name, x, y, z, yaw=0.0):
    c, s_ = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
    xf = lambda q: (x + q[0] * c - q[1] * s_, y + q[0] * s_ + q[1] * c, q[2])
    p = load_part(level, name, "jerry")
    prof = [(-6.5, z), (6.5, z), (6.5, z + 13), (3, z + 16.5), (-6.5, z + 16.5)]
    loft(p, [[xf((a, -2.8, b)) for a, b in prof], [xf((a, 2.8, b)) for a, b in prof]])
    box(p, -5, 1.5, -0.8, 0.8, z + 16.5, z + 18.6, xf=xf, bottom=False)

def loads():
    B = BED_Z
    # up to a third: the front of the bed
    crate(1, "crate_a", 18, -29, B, 50, 46, 34, 2)
    crate(1, "crate_b", 20, 24, B, 44, 44, 27, -3, "crate_green")
    sack(1, "sack_a", -26, -34, B, 84); sack(1, "sack_b", -27, -34, B + 9, 97); sack(1, "sack_c", -46, -32, B, 92)
    drum(1, "drum_a", -18, 40, B)
    for k in range(3): jerry(1, f"jerry{k}", -36, 24 + 8 * k, B, 2 - 3 * k)
    # up to two thirds: back to the middle, a second layer begun
    crate(2, "crate_a", -84, -27, B, 48, 50, 32, -2)
    crate(2, "crate_b", 18, -26, B + 34, 38, 36, 20, 7, "crate_steel")
    crate(2, "crate_c", 20, 26, B + 27, 34, 30, 20, -9)
    drum(2, "drum_a", -58, 44, B); drum(2, "drum_b", -78, 45, B); drum(2, "drum_c", -68, 25, B)
    sack(2, "sack_a", -28, -34, B + 18, 88); sack(2, "sack_b", -104, 40, B, 4); sack(2, "sack_c", -104, 21, B, -3); sack(2, "sack_d", -104, 31, B + 9, 1)
    # above: the back of the bed too, and high
    crate(3, "crate_a", -160, -26, B, 46, 52, 36, 1, "crate_green")
    crate(3, "crate_b", -158, 28, B, 48, 46, 30, -2)
    crate(3, "crate_c", -84, -25, B + 32, 44, 42, 26, 5)
    crate(3, "crate_d", -30, 6, B + 28, 40, 54, 24, -4)
    crate(3, "crate_e", -158, -4, B + 36, 40, 50, 22, 8, "crate_steel")
    crate(3, "crate_f", -70, 30, B + 27, 42, 38, 24, -6)
    crate(3, "crate_g", -34, 4, B + 52, 30, 34, 16, 14)
    sack(3, "sack_a", -124, -34, B, 88); sack(3, "sack_b", -124, -34, B + 9, 95); sack(3, "sack_c", -124, -33, B + 18, 84)
    sack(3, "sack_d", -106, 30, B + 19, 86); sack(3, "sack_e", -118, 2, B + 27, 20); sack(3, "sack_f", -84, -24, B + 58, 12); sack(3, "sack_g", -72, 26, B + 51, -24)
    drum(3, "drum_a", -172, 40, B + 30, h=25)
    for k in range(4): jerry(3, f"jerry{k}", -138 + 7 * k, 50 - k % 2, B + 9, 90)

def net(objs):
    """Half a net over the full load's back: a sheet laid on the load from above, held off its edges, tied down over the sides."""
    verts, faces = [], []
    for o in objs:
        base = len(verts)
        verts += [tuple(v.co) for v in o.data.vertices]
        faces += [[base + i for i in p.vertices] for p in o.data.polygons]
    tree = BVHTree.FromPolygons(verts, faces)
    X, Y = np.linspace(-187, -52, 16), np.linspace(-60, 60, 15)
    h = np.zeros((len(X), len(Y)))
    for i, x in enumerate(X):
        for j, y in enumerate(Y):
            best = BED_Z + SIDE_H + 1 if abs(y) > 56 or x < -184 else BED_Z + SIDE_H - 6
            for dx in (-6, -3, 0, 3, 6):
                for dy in (-6, -3, 0, 3, 6):
                    hit = tree.ray_cast(Vector((x + dx, y + dy, 400)), Vector((0, 0, -1)))
                    if hit[0] is not None: best = max(best, hit[0][2])
            h[i, j] = best + 0.9
    # a sheet cannot fall steeply: every point is at least the highest near it less the way down
    sx, sy = X[1] - X[0], Y[1] - Y[0]
    for _ in range(12):
        g = h.copy()
        g[1:] = np.maximum(g[1:], h[:-1] - 1.15 * sx); g[:-1] = np.maximum(g[:-1], h[1:] - 1.15 * sx)
        g[:, 1:] = np.maximum(g[:, 1:], h[:, :-1] - 1.3 * sy); g[:, :-1] = np.maximum(g[:, :-1], h[:, 1:] - 1.3 * sy)
        h = g
    # the hems: down over the plank sides and the tailgate
    P = np.zeros((len(X) + 1, len(Y) + 2, 3))
    for i in range(len(X)):
        for j in range(len(Y)):
            P[i + 1, j + 1] = (X[i], Y[j] * 1.02, h[i, j])
    rng = np.random.default_rng(3)
    P[1:, 0] = P[1:, 1] + np.stack([np.zeros(len(X)), np.full(len(X), -3.0), -13 - 6 * rng.random(len(X))], 1)
    P[1:, -1] = P[1:, -2] + np.stack([np.zeros(len(X)), np.full(len(X), 3.0), -13 - 6 * rng.random(len(X))], 1)
    P[1:, 0, 2] = np.minimum(P[1:, 0, 2], BED_Z + SIDE_H - 8); P[1:, -1, 2] = np.minimum(P[1:, -1, 2], BED_Z + SIDE_H - 8)
    P[0] = P[1] + np.array([-5.0, 0, 0]); P[0, :, 2] = np.minimum(P[0, :, 2] - 10, BED_Z + SIDE_H - 9)
    U = np.zeros(P.shape[:2] + (2,))
    U[1:, :, 0] = np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=2), 0); U[:, 1:, 1] = np.cumsum(np.linalg.norm(np.diff(P, axis=1), axis=2), 1)
    N = np.cross(np.gradient(P, axis=0), np.gradient(P, axis=1)); N /= np.linalg.norm(N, axis=2, keepdims=True) + 1e-9
    N[N[..., 2] < 0] *= 1
    tris = []
    corner = lambda i, j: {"p": [round(float(v), 3) for v in P[i, j]], "uv": [round(float(v) / 44.0, 4) for v in U[i, j]], "n": [round(float(v), 4) for v in N[i, j]]}
    for i in range(P.shape[0] - 1):
        for j in range(P.shape[1] - 1):
            a, b, c, d = corner(i, j), corner(i + 1, j), corner(i + 1, j + 1), corner(i, j + 1)
            tris += [[a, b, c], [a, c, d]]
    return tris

# ============================================================================================ what vehlib.main asks of a vehicle
NUMBERS = {"neutral": "88", "msr": "1-41", "ins": "2-53"}
SOOT = [(EXHAUST_TOP, 26, 0.95), ((90, -51, 120), 14, 0.5)]
TORN = ("skirt", "canvas", "board")
IMPACT_SEED = 5123
IMPACT_ZONES = ("cab", "body", "board", "canvas", "skirt", "bed")
WRECK_PAINTS = True
TRACK = None
WOOD, WOOD_D = C(0.40, 0.31, 0.20), C(0.27, 0.205, 0.135)
V.WORN.update({"scrap"})
V.FONT.update({c: [r[k:k + 5] for r in rows] for rows, letters in ((
    ("01110 01111 11110 11111 11111 01110 10000", "10001 10000 10001 10000 10000 00100 10000", "10001 10000 10001 10000 10000 00100 10000",
     "11111 10000 10001 11110 11110 00100 10000", "10001 10000 10001 10000 10000 00100 10000", "10001 10000 10001 10000 10000 00100 10000",
     "10001 01111 11110 11111 10000 01110 11111"), "ACDEFIL"), (
    ("10001 01110 11110 11110 01111 11111 10001", "11011 10001 10001 10001 10000 00100 10001", "10101 10001 10001 10001 10000 00100 10001",
     "10101 10001 11110 11110 01110 00100 10001", "10001 10001 10000 10100 00001 00100 10001", "10001 10001 10000 10010 00001 00100 10001",
     "10001 01110 10000 10001 11110 00100 01110"), "MOPRSTU")) for k, c in ((6 * i, c) for i, c in enumerate(letters)) if c not in V.FONT})

def build():
    cab(); middle(); bed(); wheels(); fallen(); loads()
    return {}

def planks(pc, mask, along, across, width, seed, light=WOOD, dark=WOOD_D):
    """Boards: each its own tone, the grain along it, a dark gap between."""
    k = np.floor(across / width)
    tone = (np.sin(k * 12.9898 + seed) * 43758.5453) % 1.0
    g = fbm(np.stack([along * 0.05, across * 0.9, np.full(len(across), seed * 1.0)], 1).astype(np.float32), 1.0, 300 + seed, 3)
    col = mix(np.tile(light, (len(across), 1)), np.tile(dark, (len(across), 1)), np.clip(0.15 + 0.5 * tone + 0.7 * (g - 0.4), 0, 1).astype(np.float32))
    f = (across / width) % 1.0
    col[(f < 0.09)] *= 0.32
    pc.col[mask] = col[mask]

def markings(pc):
    p, n, zone, name = pc.p, pc.n, pc.zone, pc.s.name
    side, top, look = pc.side, pc.top, pc.look
    team = look["team"]
    cloth = {"msr": C(0.27, 0.32, 0.36), "ins": C(0.38, 0.27, 0.20)}.get(team, C(0.36, 0.34, 0.25))
    # the ground colours of what is not painted metal
    board = zone == "board"
    up = np.abs(n[:, 0]) > 0.7
    planks(pc, board, np.where(up, p[:, 1], p[:, 0]), p[:, 2] - BED_Z, 8.0, 3)
    floor = (zone == "bed") & top
    planks(pc, floor, p[:, 0], p[:, 1] + 61, 11.0, 5, C(0.33, 0.265, 0.18), C(0.20, 0.155, 0.105))
    crate_ = zone == "crate"
    planks(pc, crate_, p[:, 0] + p[:, 1], p[:, 2], 7.5, 7)
    cv = zone == "canvas"
    w = fbm(p, 1 / 9.0, 311, 3)
    pc.col[cv] = mix(np.tile(cloth, (pc.cnt, 1)), np.tile(cloth * 0.62, (pc.cnt, 1)), w)[cv]
    pc.col[cv & (n[:, 2] < -0.2)] *= 0.5
    for x in HOOPS:
        pc.col[cv & (np.abs(p[:, 0] - x) < 1.6)] *= 0.72
    pc.col[zone == "seat"] = C(0.24, 0.19, 0.13)
    pc.col[(zone == "seat") & (p[:, 2] > ROOF) & ((np.abs(np.abs(p[:, 1]) - 16) < 1.3))] = C(0.08, 0.07, 0.05)
    pc.col[zone == "taillamp"] = C(0.42, 0.05, 0.04)
    pc.col[zone == "mirror"] = C(0.10, 0.10, 0.10)
    pc.col[(zone == "mirror") & (n[:, 0] < -0.7)] = C(0.46, 0.52, 0.56)
    # the side's colour: the cab below its windows but for a dark sill, the roof, the bed's middle boards, the canvas, the fuel drums' ends
    tub = np.char.find(name, "cab_tub") >= 0
    wear = fbm(p, 1 / 15.0, 321, 4)
    pan = tub & (p[:, 2] > 64) & (p[:, 2] < 91) & (n[:, 0] > -0.5)
    pan |= (np.char.find(name, "cab_roof") >= 0) & (n[:, 2] > -0.1) & (p[:, 2] > EAVES + 1)
    pan |= (zone == "body") & (p[:, 0] > 184) & (p[:, 2] > 64)
    pan |= board & side & (np.abs(p[:, 1]) > 60.5) & (wear < 0.64)
    pan |= board & (n[:, 0] < -0.7) & (p[:, 0] < BED_X0 - 1) & (wear < 0.64)
    pc.panel(pan)
    # over painted planks the gaps and the grain still show
    b = board & pan
    pc.col[b] *= (0.72 + 0.5 * fbm(np.stack([p[:, 0] * 0.06, p[:, 1] * 0.06, p[:, 2] * 0.9], 1).astype(np.float32), 1.0, 331, 3)[b])[:, None]
    pc.col[board & (((p[:, 2] - BED_Z) / 8.0) % 1.0 < 0.1)] *= 0.35
    pc.put(cv & (np.abs(p[:, 0] + 5) < 13) & (n[:, 2] > -0.1), look["panel"], 0.85)
    # a stripe of the mark's colour round the cab under the windows, broken by wear
    pc.put(tub & (np.abs(p[:, 2] - 88.5) < 1.5) & (wear < 0.6) & (n[:, 0] > -0.5), look["mark"], 0.75)
    # a door from some other lorry on the right, in primer; its own seams, handles and hinges on both
    door = tub & side & (p[:, 0] > 123) & (p[:, 0] < 170) & (p[:, 2] > 57)
    other = door & (p[:, 1] < 0)
    pc.put(other, C(0.42, 0.38, 0.31), 0.88)
    edge = tub & side & (p[:, 2] > 56) & (np.minimum(np.abs(p[:, 0] - 122.5), np.abs(p[:, 0] - 170.5)) < 0.8)
    edge |= tub & side & (np.abs(p[:, 2] - 56.6) < 0.8) & (p[:, 0] > 122) & (p[:, 0] < 171)
    pc.col[edge] *= 0.3
    pc.col[door & (np.abs(p[:, 0] - 129) < 4) & (np.abs(p[:, 2] - 84) < 1.2)] = C(0.05, 0.05, 0.05)
    # rust patches and a welded plate: the field repairs
    for (cx, cz, sgn, w_, h_, col) in ((114, 75, 1, 8, 10, C(0.36, 0.33, 0.29)), (152, 66, 1, 13, 6, C(0.30, 0.17, 0.09)), (178, 70, -1, 5, 9, C(0.33, 0.31, 0.27))):
        m = tub & (n[:, 1] * sgn > 0.4) & (np.abs(p[:, 0] - cx) < w_) & (np.abs(p[:, 2] - cz) < h_)
        pc.put(m, col, 0.9)
        pc.col[m & ((np.abs(np.abs(p[:, 0] - cx) - w_) < 1.1) | (np.abs(np.abs(p[:, 2] - cz) - h_) < 1.1))] *= 0.4
    for s in (1, -1):
        # the badge on the door (on the right it is on the bare primer), the number behind it and on the boards
        pc.badge(tub & (n[:, 1] * s > 0.55), -s * (p[:, 0] - 147), p[:, 2] - 73, 11.5)
        f = board & (n[:, 1] * s > 0.55) & (np.abs(p[:, 1]) > 60)
        pc.text(f, -s * (p[:, 0] + 150), p[:, 2] - (BED_Z + 12), 14.0)
        pc.badge(f, -s * (p[:, 0] - 9), p[:, 2] - (BED_Z + 12), 10.0)
        pc.badge(cv & (n[:, 1] * s > 0.5), -s * (p[:, 0] + 5), p[:, 2] - 123, 10.0)
    pc.badge((np.char.find(name, "cab_roof") >= 0) & (n[:, 2] > 0.6), -p[:, 1], p[:, 0] - 138, 17.0)
    pc.badge(cv & (n[:, 2] > 0.6), -p[:, 1], p[:, 0] + 5, 19.0)
    pc.text(board & (n[:, 0] < -0.7) & (p[:, 0] < BED_X0 - 1), -(p[:, 1] - 22), p[:, 2] - (BED_Z + 12), 13.0)
    # hazard stripes: the bumper, the tail sills; the grille's slats; louvres on the engine's deck; the tanks' bands; the sheet's waves
    pc.stripes((zone == "hull") & (p[:, 0] > 170) & (n[:, 2] < 0.5), p[:, 1] + p[:, 2], 6.0)
    pc.stripes((zone == "bed") & (n[:, 0] < -0.7) & (p[:, 2] > 60), p[:, 1] - p[:, 2], 5.0)
    gr = zone == "grille"
    pc.col[gr] = C(0.20, 0.20, 0.20)
    pc.col[gr & ((p[:, 1] / 4.0) % 1.0 < 0.55)] = C(0.025, 0.025, 0.025)
    pc.col[gr & ((np.abs(np.abs(p[:, 1]) - 24.4) < 0.9) | (np.abs(p[:, 2] - 70) < 0.8))] = C(0.30, 0.29, 0.27)
    deck = np.char.find(name, "engine_deck") >= 0
    lou = deck & side & (p[:, 0] > 62) & (p[:, 0] < 96) & (p[:, 2] > 60) & (p[:, 2] < 80)
    pc.col[lou & ((p[:, 2] / 4.0) % 1.0 < 0.45)] *= 0.25
    tank = np.char.find(name, "__tank") >= 0
    pc.col[tank & (((p[:, 0] + 46) % 50 % 15) < 1.8)] *= 0.45
    sheet = np.char.find(name, "side_l1") >= 0
    pc.col[sheet] *= (0.82 + 0.3 * np.cos(p[:, 0] * 2 * np.pi / 7.0))[sheet][:, None]
    pc.col[(np.char.find(name, "cab_roof") >= 0) & (n[:, 2] < -0.5)] = C(0.03, 0.03, 0.03)
    chest = np.char.find(name, "toolchest") >= 0
    pc.col[chest & (np.abs(p[:, 2] - 45) < 0.8)] *= 0.3
    # the inside of the cab's posts in the shade
    inner = (np.char.find(name, "post_") >= 0) & ((np.sign(p[:, 1]) * n[:, 1] < -0.3) | (n[:, 0] < -0.6))
    pc.col[inner & (p[:, 0] > 108)] *= 0.35
    spare(pc)
    hub = zone == "hub"
    pc.col[hub] = mix(pc.col[hub], np.tile(look["mark"] * 0.8, (int(hub.sum()), 1)), np.full(int(hub.sum()), 0.18, np.float32))

def spare(pc):
    """The spare wheel: rubber with a tread."""
    p, n, zone = pc.p, pc.n, pc.zone
    sp = zone == "tyre_spare"
    if sp.any():
        ang = np.arctan2(p[:, 2] - 110, p[:, 1] - 8); r = np.hypot(p[:, 2] - 110, p[:, 1] - 8)
        pc.col[sp] = V.RUBBER
        pc.col[sp & (np.abs(n[:, 0]) < 0.5) & (((ang / (2 * np.pi)) * 30 + (np.abs(p[:, 0] - 70) > 4) * 0.5) % 1.0 < 0.3)] = V.RUBBER * 0.45
        pc.col[sp & (np.abs(n[:, 0]) > 0.6) & (np.abs(r - 18.5) < 0.8)] = V.RUBBER * 1.8

# the second damage stage's burst tyre: strips of it gone, the rim showing
_damage = V.damage
def damage(pc, level, hits, torn):
    _damage(pc, level, hits, torn)
    if level < 2: return
    m = pc.s.name == BURST
    if not m.any(): return
    c = (WHEEL_X[2], WHEEL_Z)
    ang = np.arctan2(pc.p[:, 2] - c[1], pc.p[:, 0] - c[0])
    a = (ang / (2 * np.pi) * 11) % 11
    k = np.floor(a + 0.35 * np.sin(np.abs(pc.p[:, 1]) * 0.45))
    gone = np.isin(k % 11, (1, 2, 4, 5, 7, 9)) | (fbm(pc.p, 1 / 7.0, 401, 3) > 0.62)
    pc.hole |= m & gone & (np.hypot(pc.p[:, 2] - c[1], pc.p[:, 0] - c[0]) > 15.4)
    pc.col[m & ~gone] *= 0.8
V.damage = damage

_weather = V.weather
def weather(pc, soot_points, burnt):
    """The library's, but its light worn edges quieter: on so large a body whole texels of them read as snow."""
    worn = set(V.WORN); V.WORN.clear()
    _weather(pc, soot_points, burnt)
    V.WORN.update(worn)
    wear = (pc.ed == 1) * smooth(0.50, 0.66, fbm(pc.p, 1 / 5.0, 71, 3)) * 0.32 * np.isin(pc.zone, list(worn))
    pc.col = mix(pc.col, np.tile(V.WEAR, (pc.cnt, 1)), wear)
V.weather = weather

def paint_load(s, burnt):
    """The loads' own picture: planks, cloth, steel; no side's colour in it."""
    look = dict(V.LOOKS["neutral"], mark=C(0.80, 0.76, 0.64))
    pc = V.Paint(s, look, "")
    p, n, zone = pc.p, pc.n, pc.zone
    mid = (s.lo + s.hi) / 2
    flat = np.abs(n[:, 2]) > 0.7
    al = np.where(np.abs(n[:, 0]) > np.abs(n[:, 1]), p[:, 1] - mid[:, 1], p[:, 0] - mid[:, 0])
    for zn, light, dark, seed in (("crate", C(0.47, 0.36, 0.22), C(0.31, 0.23, 0.14), 11), ("crate_green", C(0.27, 0.31, 0.19), C(0.18, 0.21, 0.13), 13)):
        m = zone == zn
        planks(pc, m, al, np.where(flat, p[:, 1] - s.lo[:, 1], p[:, 2] - s.lo[:, 2]), 8.6, seed, light, dark)
        # battens round each face, nails, a brace
        h = p[:, 2] - s.lo[:, 2]; hh = s.hi[:, 2] - s.lo[:, 2]
        frame = m & (s.ed <= 4) if hasattr(s, "ed") else m & False
        bat = m & ~flat & ((h < 3.4) | (h > hh - 3.4))
        pc.col[bat] = (light * 1.12)
        pc.col[m & ~flat & ((np.abs(h - 3.4) < 0.55) | (np.abs(h - hh + 3.4) < 0.55))] *= 0.4
        pc.col[m & (s.ed == 1)] *= 1.18
        for i in np.unique(pc.oi[m]):
            w = zone[pc.oi == i][0]
            sel = (pc.oi == i) & ~flat & (np.abs(n[:, 1]) > 0.7)
            words = ("FOOD", "AMMO", "MEDIC", "PARTS", "TOOLS", "FUEL")
            sgn = np.sign(n[:, 1])
            word = words[int(i) % len(words)]; wide = float((s.hi - s.lo)[pc.oi == i][0][0])
            pc.text(sel, -sgn * (p[:, 0] - mid[:, 0]), h - hh * 0.54, min(8.0, wide * 0.8 / (len(word) * 6) * 7), word)
            sel = (pc.oi == i) & ~flat & (np.abs(n[:, 0]) > 0.7)
            word = words[(int(i) + 3) % len(words)]; wide = float((s.hi - s.lo)[pc.oi == i][0][1])
            pc.text(sel, np.sign(n[:, 0]) * (p[:, 1] - mid[:, 1]), h - hh * 0.54, min(8.0, wide * 0.8 / (len(word) * 6) * 7), word)
    st = zone == "crate_steel"
    pc.col[st] = C(0.36, 0.35, 0.31) * 1.0
    pc.col[st & ((p[:, 2] - s.lo[:, 2]) % 7.0 < 0.9)] *= 0.5
    pc.stripes(st & ~flat & (s.hi[:, 2] - p[:, 2] < 4.0), p[:, 0] + p[:, 1], 4.0)
    sk = zone == "sack"
    tones = [C(0.55, 0.47, 0.33), C(0.47, 0.41, 0.30), C(0.60, 0.54, 0.42)]
    for i in np.unique(pc.oi[sk]):
        m = pc.oi == i
        pc.col[m] = tones[int(i) % 3]
    weave = 0.86 + 0.2 * ((np.floor(p[:, 0] * 1.1) + np.floor(p[:, 1] * 1.1) + np.floor(p[:, 2] * 1.1)) % 2)
    fold = 0.75 + 0.5 * fbm(p, 1 / 5.0, 411, 3)
    pc.col[sk] *= (weave * fold)[sk][:, None]
    dr = zone == "drum"
    dcols = [C(0.20, 0.27, 0.16), C(0.46, 0.13, 0.08), C(0.24, 0.30, 0.36), C(0.44, 0.36, 0.14)]
    for i in np.unique(pc.oi[dr]):
        pc.col[pc.oi == i] = dcols[int(i) % 4]
    h = p[:, 2] - s.lo[:, 2]
    pc.col[dr & ((np.abs(h - 9) < 0.9) | (np.abs(h - 18) < 0.9))] *= 0.55
    je = zone == "jerry"
    pc.col[je] = C(0.25, 0.28, 0.17)
    pc.col[je & (np.abs(np.abs(p[:, 2] - mid[:, 2]) - np.abs(p[:, 0] - mid[:, 0]) * 1.1) < 0.7)] *= 0.55
    tyre = np.isin(zone, ("tyre", "tyre_spare"))
    pc.col[tyre] = V.RUBBER
    V.details(pc); spare(pc)
    pc.col = mix(pc.col, np.tile(V.DUST, (pc.cnt, 1)), tyre * smooth(34, 2, p[:, 2]) * (0.25 + 0.4 * smooth(0.4, 0.7, fbm(p, 1 / 8.0, 427, 3))))
    # use: rust on the steel, dirt on everything, light on the edges
    steel = dr | je | st
    pc.col = mix(pc.col, np.tile(V.RUST, (pc.cnt, 1)), smooth(0.60, 0.70, fbm(p, 1 / 9.0, 421, 4)) * 0.8 * steel)
    pc.col = mix(pc.col, np.tile(C(0.20, 0.16, 0.11), (pc.cnt, 1)), smooth(0.50, 0.75, fbm(p, 1 / 12.0, 423, 4)) * 0.45 * ~tyre)
    pc.col = mix(pc.col, np.tile(V.WEAR, (pc.cnt, 1)), (pc.ed == 1) * smooth(0.5, 0.65, fbm(p, 1 / 3.0, 425, 2)) * 0.45 * steel)
    # shade between the things: dark toward the bed
    pc.col[~tyre] *= (0.62 + 0.38 * smooth(BED_Z - 2, BED_Z + 26, p[:, 2]))[~tyre][:, None]
    if burnt:
        V.burn(pc)
    pc.col *= (0.82 + 0.18 * np.clip(n[:, 2] * 0.5 + 0.5, 0, 1))[:, None]
    return s.rgba(pc.col, None)

def rig(objs, info):
    loaded = [o for o in objs if o["track"]]
    # the loads' own unwrap (vehlib leaves "track" parts alone) and picture
    for o in objs: o["was"] = o["track"]; o["track"] = o not in loaded
    V.unwrap(loaded)
    s = V.Surface(loaded, ATLAS)
    work = os.path.abspath(V.opt("--work", os.path.join(HERE, "..", "work")))
    for burnt in (False, True):
        V.write_png(os.path.join(work, "load_burnt.png" if burnt else "load.png"), paint_load(s, burnt))
    print(f"load atlas: {s.filled.mean() * 100:.1f}% of the texels used, a texel is {s.texel:.2f} units")
    for o in objs: o["track"] = o["was"]; del o["was"]
    bones = [
        {"name": "root", "parent": None, "at": [0, 0, 0]},
        {"name": "hull", "parent": "root", "at": list(HULL_PIVOT)},
    ] + [{"name": f"wheel_{tag}{k + 1}", "parent": "root", "at": [x, s_ * WHEEL_Y, round(WHEEL_Z, 3)]}
         for s_, tag in ((1, "l"), (-1, "r")) for k, x in enumerate(WHEEL_X)]
    # the client keeps the first four and puffs the exhaust's smoke from number 1 (docs/PITFALLS.txt, 1)
    att = [
        {"name": "fx_engine", "bone": "hull", "at": [80, -20, 90]},          # smoke: the engine, behind the cab
        {"name": "exhaust", "bone": "hull", "at": [EXHAUST_TOP[0], EXHAUST_TOP[1], EXHAUST_TOP[2] + 2]},
        {"name": "light_l", "bone": "hull", "at": [193, 43.5, 71]},
        {"name": "light_r", "bone": "hull", "at": [193, -43.5, 71]},
        {"name": "driver_eye", "bone": "hull", "at": [152, 28, 119]},
        {"name": "driver_seat", "bone": "hull", "at": [146, 28, 88]},
        {"name": "passenger_1", "bone": "hull", "at": [146, -28, 88]},
        {"name": "fx_cab", "bone": "hull", "at": [150, 61, 78]},      # sparks: the cab's left side
        {"name": "fx_wheel", "bone": "root", "at": [-84, -62, 26]},   # sparks: the burst tyre (right, third axle)
        {"name": "fx_fire", "bone": "hull", "at": [84, 0, 92]},              # fire: the last stage
        {"name": "fx_bed", "bone": "hull", "at": [-70, 0, BED_Z + 30]},
    ]
    fx = [
        ("engine", "hull", [80, -20, 90], [0, 0, 1], "smoke"), ("grille", "hull", [195, 0, 70], [1, 0, 0], "smoke"),
        ("cab_side_l", "hull", [150, 61, 78], [0, 1, 0], "sparks"), ("cab_side_r", "hull", [118, -61, 84], [0, -1, 0], "sparks"),
        ("wheel_r3", "root", [-84, -62, 26], [0, -1, 0], "sparks"), ("wheel_l2", "root", [80, 62, 26], [0, 1, 0], "sparks"),
        ("bed_l", "hull", [-70, 62, 76], [0, 1, 0], "sparks"), ("fuel_l", "hull", [-20, 58, 42], [0, 1, 0], "smoke"),
        ("load", "hull", [-70, 0, BED_Z + 30], [0, 0, 1], "smoke"), ("fire", "hull", [84, 0, 92], [0, 0, 1], "fire"),
    ]
    world = {b["name"]: b["at"] for b in bones}
    fx_list = [{"name": nm, "bone": b, "at": [round(v, 3) for v in at], "local": [round(a - w, 3) for a, w in zip(at, world[b])], "out": out, "for": kind}
               for nm, b, at, out, kind in fx]
    drops = ("skirt_visor", "canvas", "side_l1", "side_r2", "mirror_l", "searchlamp", "bars", "bedroll", "lamp_l", "lampguard_l", "skirt_guard_l", "spare", "marker", "steering", "__load")
    return {
        "bones": bones, "attachments": att, "fx": fx_list, "net": net(loaded),
        # the wreck: the hood, some sides, a mudguard, the spare and the lamps of one side gone; its crates on the ground
        "wreck_drops": [o.name for o in objs if any(k in o.name for k in drops)],
        "wreck_only": [o.name for o in objs if "fallen" in o.name],
    }

V.main(sys.modules[__name__], HERE)

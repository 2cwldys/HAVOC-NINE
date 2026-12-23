# HAVOC 9 Strategy mode: the supply truck (st_truck), modelled and painted by script in Blender, with the vehicles' library
# (../../lib/vehlib.py). It also serves as the Command Truck (the HQ on wheels: the commander drives, a gunner on the cab's MG ring).
#
#   node ../../run.mjs truck     (or: blender --background --factory-startup --python-exit-code 1 --python truck_build.py)
#
# Writes ../source/st_truck.obj, .mtl and rig.json, and the paints into ../work (see vehlib.py's header for the list).
#
# The design, our own: an apocalyptic-era 6x6 cargo truck. A long bonnet with a slatted grille and a ram bar on a heavy bumper,
# angular fenders over the front wheels, an armoured cab (its windscreen plated over, vision slits cut in the plate), a ring with a
# pintle MG on the cab roof, an exhaust stack behind the cab, fuel tanks on the chassis, a flatbed with drop sides and a caged
# headboard, a load of crates and drums with a tarp over part of it. The wreck's crates lie fallen on the ground beside it.
import os, sys, math
import numpy as np
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "lib"))
import vehlib as V
from vehlib import part, loft, prism, xz_prism, box, lathe, plate, quad, add, norm, C, smooth

NAME = "st_truck"
ATLAS = 512

# ============================================================================================ the numbers (GoldSrc units)
HULL_PIVOT = (0.0, 0.0, 40.0)
CAB_ROOF = 118.0
TURRET_AT = (70.0, 0.0, CAB_ROOF)    # the MG ring's middle on the cab roof
SIGHT = 7.5                          # the ring sight's middle over the MG's receiver
GUN_AT = (4.0, 0.0, 16.0)            # the pintle (the MG's pivot), in the ring's space
WHEEL_X = [122.0, -72.0, -118.0]     # the front axle, then the rear tandem
WHEEL_R, WHEEL_Z = 20.0, 19.05       # a ten-sided tyre stands on its flat
WHEEL_Y = 51.0                       # the tyres' middles (|y|), 18 wide
TYRE_W = 18.0
BED_Z = 50.0                         # the bed's floor
EXHAUST_TOP = (42.0, -46.0, 128.0)
T = lambda q: add(q, TURRET_AT)
G = lambda q: add(add(q, GUN_AT), TURRET_AT)

# ============================================================================================ the body
def body():
    # chassis rails under it all, the bumper and its ram bar, the bonnet and grille, the cab
    ch = part("hull", "chassis", "chassis")
    for y in (-30, 30):
        box(ch, -178, 158, y - 4, y + 4, 26, 36, top=False)   # their tops are under the bed and the cab
    bp = part("hull", "bumper", "hull", bevel=0.8)
    box(bp, 156, 166, -58, 58, 28, 42)
    rm = part("hull", "ram", "scrap", bevel=0.3)
    for y in (-30, 30):
        box(rm, 166, 172, y - 3, y + 3, 30, 56, xf=lambda q: (q[0] - (q[2] - 30) * 0.18, q[1], q[2]))
    box(rm, 162, 168, -34, 34, 52, 57)
    bn = part("hull", "bonnet", "body", bevel=1.2)
    xz_prism(bn, [(160, 42), (160, 71), (150, 78.5), (98, 85), (98, 42)], -40, 40, lean=0.006, z0=50, skip=(4,))   # the bonnet tapers to its top
    gr = part("hull", "grille", "grille")
    box(gr, 160, 161.5, -28, 28, 46, 70)
    cab = part("hull", "cab", "cab", bevel=1.4)
    xz_prism(cab, [(100, 42), (100, 84), (92, 112), (86, CAB_ROOF), (44, CAB_ROOF), (44, 42)], -52, 52, lean=0.0040, z0=72, skip=(5,))   # the cab's upper sides lean in
    # the windscreen's armour: a plate over it with vision slits (the slits are its paint), and side windows
    ws = part("hull", "windscreen_plate", "scrap", bevel=0.3)
    wn = norm((28.0, 0, 8.0))
    plate(ws, (96.6, 0, 98.5), wn, (0, -1, 0), [(-46, -11), (46, -11), (44, 11), (-44, 11)], 1.6)
    for s, tag in ((1, "l"), (-1, "r")):
        gw = part("hull", f"window_{tag}", "glass")
        plate(gw, (74, s * 52.0 * (1 - 0.0040 * 26) + s * 0.1, 98), norm((0, s, 52 * 0.0040)), (1, 0, 0), [(-18, -8), (18, -8), (18, 8), (-18, 8)], 0.8)
    # fenders over the front wheels: angular, thin (they tear)
    for s, tag in ((1, "l"), (-1, "r")):
        fd = part("hull", f"skirt_fender_{tag}", "skirt", bevel=0.3)
        y0, y1 = sorted((s * 40.5, s * 63.0))
        prof = [(92, 42), (98, 48), (110, 50), (134, 50), (146, 46), (152, 40), (152, 43.5), (146, 49.5), (134, 53.5), (110, 53.5), (98, 51.5), (92, 45.5)]
        loft(fd, [[(x, y0, z) for x, z in prof], [(x, y1, z) for x, z in prof]])
    # headlights in guards, the exhaust stack, fuel tanks
    for s, tag in ((1, "l"), (-1, "r")):
        lg = part("hull", f"lamp_{tag}", "lamp")
        box(lg, 156, 162, s * 46 - 5, s * 46 + 5, 58, 66)
    ex = part("hull", "exhaust_stack", "exhaust")
    lathe(ex, (EXHAUST_TOP[0], EXHAUST_TOP[1], 46), (0, 0, 1), [(0, 3.4), (EXHAUST_TOP[2] - 46, 3.4), (EXHAUST_TOP[2] - 44, 4.2)], n=8)
    for s, tag in ((1, "l"), (-1, "r")):
        ft = part("hull", f"fuel_tank_{tag}", "body")
        lathe(ft, (6, s * 40, 34), (-1, 0, 0), [(0, 8), (36, 8)], n=8, phase=math.pi / 8)
    # the flatbed: its floor, the drop sides and tailgate (thin: they tear), the headboard with its cage
    # the bed: its floor, carried on sills whose undersides slope up to its edges (a section swept from the tailgate to the cab)
    bd = part("hull", "bed", "bed", bevel=0.6)
    sec = [(-58, BED_Z), (58, BED_Z), (58, 46.5), (36, 42), (-36, 42), (-58, 46.5)]
    loft(bd, [[(-180, y, z) for y, z in sec], [(40, y, z) for y, z in sec]])
    for s, tag in ((1, "l"), (-1, "r")):
        for k, (x0, x1) in enumerate(((-178, -70), (-68, 38))):
            sd = part("hull", f"skirt_side_{tag}{k}", "skirt", bevel=0.3)
            y0, y1 = sorted((s * 55.5, s * 58.0))
            box(sd, x0, x1, y0, y1, BED_Z, BED_Z + 18, xf=lambda q, s=s: (q[0], q[1] + s * (q[2] - BED_Z) * 0.16, q[2]))   # flared out
    tg = part("hull", "skirt_tailgate", "skirt", bevel=0.3)
    box(tg, -180.5, -178, -55.5, 55.5, BED_Z, BED_Z + 18)
    hb = part("hull", "headboard", "bed", bevel=0.5)
    box(hb, 38, 42, -56, 56, BED_Z, BED_Z + 26)
    rk = part("hull", "cage", "rack", smooth=False)
    for y in (-54, -27, 0, 27, 54):
        box(rk, 39, 41.5, y - 1.2, y + 1.2, BED_Z + 26, CAB_ROOF - 2)
    box(rk, 39, 41.5, -56, 56, CAB_ROOF - 4.5, CAB_ROOF - 2)
    # the load: crates, a tarp over the front of it, drums at the back
    for k, (x0, x1, y0, y1, h, yaw) in enumerate(((-30, 30, -50, -6, 30, 4), (-30, 30, 2, 50, 26, -5), (-90, -40, -48, 8, 22, 7), (-88, -52, 14, 46, 34, -9))):
        cr = part("hull", f"crate{k}", "crate", bevel=0.6)
        cx, cy, a = (x0 + x1) / 2, (y0 + y1) / 2, math.radians(yaw)   # each turned a little where it was loaded
        box(cr, x0, x1, y0, y1, BED_Z, BED_Z + h, bottom=False,
            xf=lambda q, cx=cx, cy=cy, a=a: (cx + (q[0] - cx) * math.cos(a) - (q[1] - cy) * math.sin(a), cy + (q[0] - cx) * math.sin(a) + (q[1] - cy) * math.cos(a), q[2]))
    tp = part("hull", "tarp", "tarp", bevel=1.5)
    xz_prism(tp, [(36, BED_Z), (36, BED_Z + 34), (30, BED_Z + 38), (-34, BED_Z + 36), (-38, BED_Z)], -54, 54, lean=0.0045, z0=BED_Z, skip=(4,))
    for k, (x, y) in enumerate(((-150, -36), (-150, -16), (-130, -36), (-160, 30))):
        dr = part("hull", f"drum{k}", "drum")
        lathe(dr, (x, y, BED_Z), (0, 0, 1), [(0, 8.2), (22, 8.2)], n=8, phase=math.pi / 8, cap0=False)
    # two whip antennas at the cab's rear corners
    for s, tag in ((1, "l"), (-1, "r")):
        aw = part("hull", f"antenna_whip_{tag}", "antenna", smooth=False)
        lathe(aw, (48, s * 48, CAB_ROOF), (-0.12, s * 0.04, 1), [(0, 0.7), (64, 0.28)], n=3)

def ring():
    rg = part("turret", "ring", "collar")
    lathe(rg, T((0, 0, -0.5)), (0, 0, 1), [(0, 22.5), (6, 22.5), (6, 18.4), (0.9, 18.4)], n=12, cap0=False, cap1=False)
    lathe(part("turret", "ring_floor", "inside"), T((0, 0, 0)), (0, 0, 1), [(0, 18.4), (0.5, 18.4)], n=12, cap0=False)   # the dark of the cab below
    # a gun shield before the ring, a slot in its middle for the barrel when it points down, and the fork the gun lies in
    for nm, out in (("shield", [(-3, -7), (3, -7), (3, -3.2), (-3, -3.2)]), ("shield_l", [(-15, -7), (-3, -7), (-3, 9), (-12, 9)]), ("shield_r", [(3, -7), (15, -7), (12, 9), (3, 9)])):
        plate(part("turret", nm, "turret", bevel=0.4), T((24.2, 0, 8)), (1, 0, 0.12), (0, -1, 0), out, 1.4)
    for s in (1, -1):
        box(part("turret", f"shield_arm_{s}", "mg", smooth=False), T((20.6, 0, 0))[0], T((24.2, 0, 0))[0], s * 9 - 1.1, s * 9 + 1.1, T((0, 0, 2))[2], T((0, 0, 4.4))[2])
    po = part("turret", "post", "mg")
    box(po, *[T((x, 0, 0))[0] for x in (10.6, 13.4)], -4.6, 4.6, T((0, 0, 0.5))[2], T((0, 0, 3.4))[2])
    for s in (1, -1):
        box(po, *[T((x, 0, 0))[0] for x in (10.9, 13.1)], *sorted((s * 3.3, s * 4.6)), T((0, 0, 3))[2], T((0, 0, GUN_AT[2] + 0.6))[2])
    rc = part("gun", "receiver", "mg")
    # the gun lies forward on its pivot, so that its gunner has room behind it in the ring (the muzzle and the pivot stay as they were)
    box(rc, G((5, 0, 0))[0], G((17, 0, 0))[0], -3, 3, G((0, 0, -2.5))[2], G((0, 0, 3))[2])
    br = part("gun", "barrel", "mg")
    lathe(br, G((17, 0, 0.4)), (1, 0, 0), [(0, 1.5), (24, 1.2), (24, 1.8), (29, 1.8)], n=6)
    V.spade_grips("gun", "grips", G((5, 0, 0.2)), (1, 0, 0))
    V.ring_sight("gun", "ring_sight", G((8, 0, 3)), (1, 0, 0), SIGHT)
    am = part("gun", "ammo", "box")
    box(am, G((9.6, 0, 0))[0], G((17, 0, 0))[0], 3, 9, G((0, 0, -5))[2], G((0, 0, 1.5))[2])

def wheels():
    for s, tag in ((1, "l"), (-1, "r")):
        for k, x in enumerate(WHEEL_X):
            bone = f"wheel_{tag}{k + 1}"
            ty = part(bone, "tyre", "tyre")
            y0 = s * (WHEEL_Y - TYRE_W / 2)
            lathe(ty, (x, y0, WHEEL_Z), (0, s, 0), [(0, 17.5), (2.2, WHEEL_R), (TYRE_W - 2.2, WHEEL_R), (TYRE_W, 17.5)], n=10, cap0=True, cap1=True)
            hb = part(bone, "hub", "hub")
            lathe(hb, (x, s * (WHEEL_Y + TYRE_W / 2 - 0.2), WHEEL_Z), (0, s, 0), [(0, 11.5), (2.0, 7.5)], n=8)

def fallen():
    """The wreck's crates (wreck_only): thrown off the bed, lying on the ground beside it, turned and tipped."""
    for k, (x, y, yaw, tip, w, d, h) in enumerate(((-10, -96, 18, 0, 60, 44, 30), (-60, -84, -12, 8, 50, 56, 22), (34, 82, 30, -6, 36, 32, 34))):
        cr = part("root", f"fallen_crate{k}", "crate", bevel=0.6)
        c, s_ = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
        tl = math.radians(tip)
        def xf(q, x=x, y=y, c=c, s_=s_, tl=tl):
            lx, ly, lz = q
            ly, lz = ly * math.cos(tl) - lz * math.sin(tl), ly * math.sin(tl) + lz * math.cos(tl)
            return (x + lx * c - ly * s_, y + lx * s_ + ly * c, lz + abs(math.sin(tl)) * d / 2)
        box(cr, -w / 2, w / 2, -d / 2, d / 2, 0, h, xf=xf)

# ============================================================================================ what vehlib.main asks of a vehicle
NUMBERS = {"neutral": "31", "msr": "1-07", "ins": "2-15"}
SOOT = [(EXHAUST_TOP, 20, 0.9)]
TORN = ("skirt",)
IMPACT_SEED = 7719
IMPACT_ZONES = ("cab", "body", "skirt", "bed", "crate", "tarp")
WRECK_PAINTS = True
TRACK = None

def build():
    body(); ring(); wheels(); fallen()
    return {}

def markings(pc):
    p, n, zone = pc.p, pc.n, pc.zone
    side, top = pc.side, pc.top
    pan = np.zeros(pc.cnt, bool)
    pan |= (zone == "cab") & side & (p[:, 2] > 50) & (p[:, 2] < 84)                     # the doors
    pan |= (zone == "skirt") & side & (np.abs(p[:, 1]) > 50)                             # the bed's drop sides
    pan |= (zone == "cab") & top & (p[:, 0] > 50) & (p[:, 0] < 86) & ~((np.abs(p[:, 0] - 70) < 20) & (np.abs(p[:, 1]) < 20))
    pan |= (zone == "body") & top & (p[:, 0] < 148)                                       # the bonnet's top
    pan |= (zone == "tarp") & top & (np.abs(p[:, 1]) < 40)                                # a panel painted on the tarp
    pc.panel(pan)
    for s in (1, -1):
        pc.badge((zone == "cab") & (n[:, 1] * s > 0.55), -s * (p[:, 0] - 72), p[:, 2] - 67, 11.0)
        f = (zone == "skirt") & (n[:, 1] * s > 0.55)
        pc.text(f, -s * (p[:, 0] + 124), p[:, 2] - 59, 10.0)
        pc.badge(f, -s * (p[:, 0] + 15), p[:, 2] - 59, 7.0)
    pc.badge((zone == "body") & top, -p[:, 1], p[:, 0] - 124, 22.0)
    pc.badge((zone == "tarp") & top, -p[:, 1], p[:, 0] + 2, 24.0)
    pc.text((zone == "skirt") & (n[:, 0] < -0.7), -p[:, 1], p[:, 2] - 59, 9.0)
    # hazard stripes: the bumper, the tailgate's top edge, the fenders' edges, the cage's top rail
    pc.stripes((zone == "hull") & (p[:, 0] > 150), p[:, 1] + p[:, 2])
    pc.stripes((zone == "skirt") & (n[:, 0] < -0.7) & (p[:, 2] > BED_Z + 13), p[:, 1] - p[:, 2], 4.0)
    pc.stripes((zone == "skirt") & (p[:, 0] > 90) & (pc.ed <= 2), p[:, 0] + p[:, 2], 4.0)
    pc.stripes((zone == "rack") & (p[:, 2] > CAB_ROOF - 5), p[:, 1], 6.0)
    # the grille's slats, the windscreen plate's vision slits, the crates' boards and stencils, seams on the cab and bonnet
    pc.col[(zone == "grille") & ((p[:, 2] / 3.0) % 1.0 < 0.5)] = C(0.04, 0.04, 0.04)
    slit = (zone == "scrap") & (p[:, 0] > 90) & (p[:, 2] > 96) & (p[:, 2] < 99.5) & (np.abs(np.abs(p[:, 1]) - 22) < 15)
    pc.col[slit] = C(0.02, 0.02, 0.02)
    crate = zone == "crate"
    boards = crate & (np.abs(((p[:, 2] - BED_Z) / 8.0) % 1.0 - 0.5) > 0.45)
    pc.col[boards] *= 0.6
    pc.col[crate & (np.abs(n[:, 2]) < 0.5) & (np.abs(((p[:, 0] + p[:, 1]) / 14.0) % 1.0 - 0.5) < 0.06)] *= 0.55
    big = np.isin(zone, ["cab", "body"])
    seam = big & (np.abs(((p[:, 0] + 2) / 34.0) % 1.0 - 0.5) > 0.488)
    pc.col[seam] *= 0.7

def rig(objs, info):
    tw = lambda q: [round(v, 3) for v in T(q)]
    gw = lambda q: [round(v, 3) for v in G(q)]
    bones = [
        {"name": "root", "parent": None, "at": [0, 0, 0]},
        {"name": "hull", "parent": "root", "at": list(HULL_PIVOT)},
        {"name": "turret", "parent": "hull", "at": list(TURRET_AT)},
        {"name": "gun", "parent": "turret", "at": gw((0, 0, 0))},
    ] + [{"name": f"wheel_{tag}{k + 1}", "parent": "root", "at": [x, s * WHEEL_Y, WHEEL_Z]}
         for s, tag in ((1, "l"), (-1, "r")) for k, x in enumerate(WHEEL_X)]
    att = [
        {"name": "mg_muzzle", "bone": "gun", "at": gw((46.5, 0, 0.4))},
        {"name": "exhaust", "bone": "hull", "at": [EXHAUST_TOP[0], EXHAUST_TOP[1], EXHAUST_TOP[2] + 2]},
        {"name": "gunner_eye", "bone": "gun", "at": gw((-8, 0, 7))},
        {"name": "driver_eye", "bone": "hull", "at": [84, 26, 100]},
        {"name": "driver_seat", "bone": "hull", "at": [70, 26, 60]},
        {"name": "gunner_seat", "bone": "hull", "at": [64, 0, 80]},
        {"name": "passenger_1", "bone": "hull", "at": [70, -26, 60]},
        {"name": "passenger_2", "bone": "hull", "at": [20, -30, BED_Z + 2]},
        {"name": "fx_engine", "bone": "hull", "at": [128, 0, 84]},
        {"name": "fx_bed", "bone": "hull", "at": [-60, 0, BED_Z + 30]},
    ]
    fx = [
        ("engine", "hull", [128, 0, 84], [0, 0, 1], "smoke"), ("grille", "hull", [162, 0, 58], [1, 0, 0], "smoke"),
        ("cab_roof", "hull", [52, 20, CAB_ROOF], [0, 0, 1], "smoke"), ("cab_side_l", "hull", [60, 52, 70], [0, 1, 0], "sparks"),
        ("cab_side_r", "hull", [60, -52, 70], [0, -1, 0], "sparks"), ("bed_l", "hull", [-100, 58, 60], [0, 1, 0], "sparks"),
        ("bed_r", "hull", [-30, -58, 60], [0, -1, 0], "sparks"), ("load", "hull", [-60, 0, BED_Z + 30], [0, 0, 1], "smoke"),
        ("fuel_l", "hull", [-12, 48, 34], [0, 1, 0], "smoke"), ("fuel_r", "hull", [-12, -48, 34], [0, -1, 0], "smoke"),
        ("wheel_l1", "root", [122, 62, 19], [0, 1, 0], "smoke"), ("ring", "turret", tw((0, 19, 3)), [0, 1, 0.3], "sparks"),
    ]
    world = {b["name"]: b["at"] for b in bones}
    fx_list = [{"name": nm, "bone": b, "at": [round(v, 3) for v in at], "local": [round(a - w, 3) for a, w in zip(at, world[b])], "out": out, "for": kind}
               for nm, b, at, out, kind in fx]
    return {
        "bones": bones, "attachments": att, "fx": fx_list,
        # the wreck: the load thrown off (the crates on the bed go; its own crates lie on the ground), the tarp burnt away, the MG
        # and its shield gone, the antennas, a lamp, the left fender and a drop side gone
        "wreck_drops": [o.name for o in objs if any(k in o.name for k in ("hull__crate", "tarp", "antenna_whip", "gun__", "shield", "lamp_l", "skirt_fender_l", "skirt_side_r1", "drum0", "drum1"))],
        "wreck_only": [o.name for o in objs if "fallen" in o.name],
    }

V.main(sys.modules[__name__], HERE)

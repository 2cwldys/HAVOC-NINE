# HAVOC 9 Strategy mode: the armoured personnel carrier (st_apc), modelled and painted by script in Blender, with the vehicles'
# library (../../lib/vehlib.py).
#
#   node ../../run.mjs apc     (or: blender --background --factory-startup --python-exit-code 1 --python apc_build.py)
#
# Writes ../source/st_apc.obj, .mtl and rig.json, and the paints into ../work (see vehlib.py's header for the list).
#
# The design, our own: an apocalyptic-era 8x8 troop carrier and mobile spawn. A boat bow with a long glacis and a trim vane, the
# upper hull's sides leaning in over the big tyres, bolt-on appliqué plates along both sides (the team's colour; one gone on the
# right, a scrap plate in its place), a small remote MG turret on the roof, a rear ramp hinged at its foot (its own bone: the squad
# walks out over it), troop hatches (one standing open), vision blocks along the sides, the engine at the front right with its
# grille and exhaust on the right side, jerrycans beside the ramp, two whip antennas. Each wheel is its own bone, to spin.
import os, sys, math
import numpy as np
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "lib"))
import vehlib as V
from vehlib import part, loft, prism, xz_prism, box, lathe, plate, quad, add, norm, C, smooth

NAME = "st_apc"
ATLAS = 512

# ============================================================================================ the numbers (GoldSrc units)
ROOF = 82.0                  # the hull roof
LEAN = 0.0052                # the upper sides lean in: |y| shrinks by this share a unit above z 52 (74 at z 52, 62.5 at the roof)
HULL_PIVOT = (0.0, 0.0, 40.0)
TURRET_AT = (12.0, 0.0, ROOF)        # the turret bone: the ring's middle on the roof
SIGHT = 7.0                          # the ring sight's middle over the MG's receiver
GUN_AT = (6.0, 0.0, 25.0)            # the gun bone (the MG's cradle pivot), in the turret's space
RAMP_AT = (-148.0, 0.0, 24.0)        # the ramp's hinge, at its foot
WHEEL_X = [102.0, 52.0, -50.0, -100.0]   # axles 1 (front) to 4
WHEEL_R, WHEEL_Z = 19.0, 18.1           # the axle a little under the radius: a ten-sided tyre stands on its flat
TYRE_IN, TYRE_OUT = 57.0, 74.0
WHEEL_Y = (TYRE_IN + TYRE_OUT) / 2
EXHAUST = (70.0, -79.0, 64.0)
side_y = lambda z, s=1: s * 74 * (1 - LEAN * max(0.0, z - 52))   # the upper side's |y| at height z
SIDE_N = lambda s: norm((0, s * 1.0, 74 * LEAN))                   # the upper side's normal
T = lambda q: add(q, TURRET_AT)
G = lambda q: add(add(q, GUN_AT), TURRET_AT)

# ============================================================================================ the hull
def hull():
    up = part("hull", "upper", "hull", bevel=1.4)
    xz_prism(up, [(150, 46), (76, ROOF), (-140, ROOF), (-147, 76), (-147, 52), (136, 52)], -74, 74, lean=LEAN, z0=52, skip=(4,))
    for s in (1, -1):    # the underside only over the wheels (the middle is inside, over the tub)
        y0, y1 = s * 52.0, s * 74.0
        quad(up, [(136, y0, 52), (136, y1, 52), (-147, y1, 52), (-147, y0, 52)])
    tub = part("hull", "tub", "tub", bevel=1.0)
    xz_prism(tub, [(136, 52), (150, 46), (118, 20), (-126, 20), (-147, 34), (-147, 52)], -52, 52, skip=(0, 5))
    # the trim vane folded on the glacis, the headlights, tow hooks
    gl_n = norm((36.0, 0, 74.0))
    pv = part("hull", "trim_vane", "panel", bevel=0.3)
    plate(pv, (131, 0, 55.2), gl_n, (0, -1, 0), [(-62, -7), (62, -7), (58, 7), (-58, 7)], 1.8)
    for s, tag in ((1, "l"), (-1, "r")):
        lg = part("hull", f"lamp_{tag}", "lamp")
        y0, y1 = sorted((s * 52, s * 64))
        box(lg, 138, 146, y0, y1, 44, 50)
        th = part("hull", f"towhook_{tag}", "exhaust")
        box(th, 136, 146, s * 30 - 3, s * 30 + 3, 28, 34)
    # the driver's hatch and periscopes (front left), the engine grille and exhaust (front right, on the side)
    dh = part("hull", "driver_hatch", "hatch")
    lathe(dh, (64, 30, ROOF - 0.4), (0, 0, 1), [(0, 9.5), (2, 8.6)], n=8, phase=math.pi / 8)
    for k, y in enumerate((22, 30, 38)):
        pe = part("hull", f"periscope{k}", "sight")
        box(pe, 74, 79, y - 2.6, y + 2.6, ROOF - 1.5, ROOF + 2.6, xf=lambda q: (q[0], q[1], q[2] - (q[0] - 74) * 0.3 if q[0] > 76 else q[2]))
    gr = part("hull", "grille_side", "grille")
    box(gr, 52, 90, -side_y(60) - 1.6, -side_y(60) + 0.5, 56, 70)
    ex = part("hull", "exhaust", "exhaust")
    lathe(ex, (EXHAUST[0], -side_y(64) + 1, EXHAUST[2]), (0, -1, 0.15), [(0, 3.6), (6, 3.6), (6, 4.4)], n=8)
    # troop hatches on the roof: one shut, one standing open (hinged at its front)
    hs = part("hull", "troop_hatch_shut", "hatch", bevel=0.4)
    box(hs, -118, -94, -34, -10, ROOF - 0.3, ROOF + 2)
    ho = part("hull", "troop_hatch_open", "hatch", bevel=0.4)
    tilt = math.radians(105)
    ring = [(-94 + u * math.cos(tilt), y, ROOF + 1 + u * math.sin(tilt)) for u, y in ((0, 10), (0, 34), (24, 34), (24, 10))]
    prism(ho, ring, (2.0 * math.sin(tilt), 0, -2.0 * math.cos(tilt)))
    # vision blocks along both sides
    for s, tag in ((1, "l"), (-1, "r")):
        for k, x in enumerate((-30, -70, -110)):
            vb = part("hull", f"vision_{tag}{k}", "glass")
            nrm = SIDE_N(s)
            plate(vb, (x, side_y(77, s), 77), nrm, (1, 0, 0), [(-5, -2.5), (5, -2.5), (5, 2.5), (-5, 2.5)], 1.8)
    # appliqué armour along both sides: four plates a side on the leaning upper side; on the right the third is gone, a scrap plate
    # bolted over the gap askew
    for s, tag in ((1, "l"), (-1, "r")):
        for k, xc in enumerate((-112, -62, -12, 38)):
            if s < 0 and k == 2:
                continue
            ap = part("hull", f"skirt_{tag}{k}", "skirt", bevel=0.4)
            outline = [(-24, -11), (24, -11), (24, 11), (-24, 11)] if k < 3 else [(-24, -11), (18, -11), (24, -5), (24, 11), (-24, 11)]
            plate(ap, (xc, side_y(64.5, s) + s * 0.2, 64.5), SIDE_N(s), (1, 0, 0), outline, 2.2)
    sc = part("hull", "scrap_side_r", "scrap", bevel=0.3)
    plate(sc, (-14, -side_y(63) - 0.3, 63), SIDE_N(-1), (1, 0, 0.08), [(-26, -10), (22, -12), (28, 8), (-2, 12), (-24, 9)], 1.8)
    sc = part("hull", "scrap_glacis", "scrap", bevel=0.3)
    plate(sc, (100, 26, 62.6), gl_n, (0, -1, 0.1), [(-18, -10), (16, -12), (20, 8), (-12, 12)], 1.5)
    # jerrycans beside the ramp, two whip antennas at the rear corners
    for k, y in enumerate((52, 60, -52, -60)):
        jc = part("hull", f"jerrycan{k}", "drum")
        box(jc, -153, -148, y - 3.6, y + 3.6, 50, 66)
    for s, tag in ((1, "l"), (-1, "r")):
        ab = part("hull", f"antenna_base_{tag}", "mg")
        lathe(ab, (-128, s * 54, ROOF), (0, 0, 1), [(0, 2.2), (4, 1.6)], n=6)
        aw = part("hull", f"antenna_whip_{tag}", "antenna", smooth=False)
        lathe(aw, (-128, s * 54, ROOF + 4), (-0.12, s * 0.05, 1), [(0, 0.7), (72, 0.28)], n=3)

def ramp():
    rp = part("ramp", "ramp", "ramp", bevel=0.6)
    box(rp, -151.5, -147.6, -44, 44, 24, 77)
    # its hinge barrel at the foot
    hb = part("ramp", "hinge", "mg")
    lathe(hb, (-149, -40, 24.5), (0, 1, 0), [(0, 2.4), (80, 2.4)], n=6)

def wheels():
    for s, tag in ((1, "l"), (-1, "r")):
        for k, x in enumerate(WHEEL_X):
            bone = f"wheel_{tag}{k + 1}"
            ty = part(bone, "tyre", "tyre")
            lathe(ty, (x, s * TYRE_IN, WHEEL_Z), (0, s, 0), [(0, 16.5), (2.2, WHEEL_R), (TYRE_OUT - TYRE_IN - 2.2, WHEEL_R), (TYRE_OUT - TYRE_IN, 16.5)],
                  n=10, cap0=True, cap1=True)   # closed on the hull's side too: the far wheels are seen from inside
            hb = part(bone, "hub", "hub")
            lathe(hb, (x, s * (TYRE_OUT - 0.2), WHEEL_Z), (0, s, 0), [(0, 11), (1.6, 7.5)], n=8)

def turret():
    ring = part("turret", "ring", "collar")
    lathe(ring, T((0, 0, -0.5)), (0, 0, 1), [(0, 21), (4, 20)], n=10, cap0=False)
    B = [(22, 10), (14, 19), (-18, 19), (-24, 13), (-24, -13), (-18, -19), (14, -19), (22, -10)]
    U = [(15, 8), (9, 15.5), (-16, 15.5), (-21, 11), (-21, -11), (-16, -15.5), (9, -15.5), (15, -8)]
    body = part("turret", "body", "turret", bevel=0.8)
    loft(body, [[T((x, y, 3.5)) for x, y in B], [T((x, y, 16.0)) for x, y in U]])
    # the gunner's hatch: a low ring, open inside, its lid lying back behind it
    hx = -9.0
    lathe(part("turret", "hatch_ring", "cupola"), T((hx, 0, 15.6)), (0, 0, 1), [(0, 13.6), (3.0, 13.6), (3.6, 12.8), (3.6, 11.8), (0.9, 11.8)], n=10, cap0=False, cap1=False)
    lathe(part("turret", "hatch_floor", "inside"), T((hx, 0, 16.0)), (0, 0, 1), [(0, 11.8), (0.5, 11.8)], n=10, cap0=False)
    tilt = math.radians(150)
    prism(part("turret", "hatch_lid", "hatch"), [T((hx - 13.4 + (11.8 * math.cos(a) + 11.8) * math.cos(tilt), 11.8 * math.sin(a), 18.4 + (11.8 * math.cos(a) + 11.8) * math.sin(tilt)))
                                                 for a in (2 * math.pi * k / 10 for k in range(10))], (-1.4 * math.sin(tilt), 0, 1.4 * math.cos(tilt)))
    # the MG's mount: two cheeks the cradle sits between
    for s in (1, -1):
        ch = part("turret", f"cheek_{'l' if s > 0 else 'r'}", "turret")
        box(ch, *[T((x, 0, 0))[0] for x in (3, 14)], *sorted((s * 12.5, s * 15.5)), T((0, 0, 15.5))[2], T((0, 0, 29))[2])
    # smoke dischargers, two a side
    for s, tag in ((1, "l"), (-1, "r")):
        for k in range(2):
            sm = part("turret", f"smoke_{tag}{k}", "smoke")
            lathe(sm, T((12 - k * 5, s * (16.5 + k), 9 + k)), (0.6, s * 0.5, 0.6), [(0, 2.1), (7, 2.1)], n=6, cap0=False)
    # the gun: receiver, barrel and flash hider, ammunition box, the sight beside it (pitching with it)
    rc = part("gun", "receiver", "mg")
    # it lies forward on its pivot, so that the gunner has room behind it (the muzzle and the pivot stay as they were)
    box(rc, G((2, 0, 0))[0], G((16, 0, 0))[0], -3.5, 3.5, G((0, 0, -3))[2], G((0, 0, 3.5))[2])
    br = part("gun", "barrel", "mg")
    lathe(br, G((16, 0, 0.5)), (1, 0, 0), [(0, 1.7), (30, 1.3), (30, 2.0), (36, 2.0)], n=6)
    V.spade_grips("gun", "grips", G((2, 0, 0.2)), (1, 0, 0))
    V.ring_sight("gun", "ring_sight", G((5.5, 0, 3.5)), (1, 0, 0), SIGHT)
    am = part("gun", "ammo", "box")
    box(am, G((4, 0, 0))[0], G((14, 0, 0))[0], 3.5, 10.5, G((0, 0, -5))[2], G((0, 0, 2))[2])
    sg = part("gun", "sight", "sight")
    box(sg, G((4, 0, 0))[0], G((15, 0, 0))[0], -11.5, -4.5, G((0, 0, -3))[2], G((0, 0, 5))[2])
    sc = part("turret", "scrap_front", "scrap", bevel=0.2)
    plate(sc, T((19.6, 0, 9.5)), norm((1, 0, 0.55)), (0, -1, 0), [(-11, -5), (10, -6), (12, 5), (-9, 6)], 1.2)

# ============================================================================================ what vehlib.main asks of a vehicle
NUMBERS = {"neutral": "12", "msr": "1-31", "ins": "2-48"}
SOOT = [(EXHAUST, 24, 0.9)]
TORN = ("skirt",)
IMPACT_SEED = 4411
IMPACT_ZONES = ("hull", "turret", "skirt", "ramp", "tub")
WRECK_PAINTS = True
TRACK = None

def build():
    hull(); ramp(); wheels(); turret()
    return {}

def markings(pc):
    p, n, zone = pc.p, pc.n, pc.zone
    tl = p - np.array(TURRET_AT, np.float32)
    side, top = pc.side, pc.top
    pan = np.zeros(pc.cnt, bool)
    pan |= (zone == "skirt") & (np.abs(n[:, 1]) > 0.5)                                     # the appliqué plates
    pan |= (zone == "turret") & (np.abs(n[:, 1]) > 0.5) & (tl[:, 2] < 16)                  # the turret's sides
    pan |= (zone == "hull") & top & (p[:, 0] > -136) & (p[:, 0] < -20) & (np.abs(p[:, 1]) < 46) & ~((p[:, 0] < -90) & (p[:, 0] > -122) & (p[:, 1] < 36) & (p[:, 1] > -38))
    pan |= (zone == "ramp") & (n[:, 0] < -0.7) & (p[:, 2] > 52) & (p[:, 2] < 72)           # a band across the ramp
    pc.panel(pan)
    for s in (1, -1):
        f = (zone == "skirt") & (n[:, 1] * s > 0.5)
        pc.text(f, -s * (p[:, 0] + 62), p[:, 2] - 64.5, 10.0)
        pc.badge(f, -s * (p[:, 0] - 38), p[:, 2] - 64.5, 8.0)
        pc.badge((zone == "turret") & (n[:, 1] * s > 0.5), -s * (tl[:, 0] + 3), tl[:, 2] - 9.5, 5.0)
    pc.badge((zone == "hull") & top, -p[:, 1], p[:, 0] + 52, 20.0)
    pc.text((zone == "ramp") & (n[:, 0] < -0.7), -p[:, 1], p[:, 2] - 62, 9.0)
    # hazard stripes: the bow's lower plate, the ramp's foot and edges, the trim vane's edge
    pc.stripes((zone == "tub") & (n[:, 0] > 0.5) & (p[:, 2] > 36), p[:, 1] + p[:, 2] * 1.2)
    ramp_face = (zone == "ramp") & (n[:, 0] < -0.7)
    pc.stripes(ramp_face & ((p[:, 2] < 31) | (np.abs(p[:, 1]) > 38)), p[:, 1] + p[:, 2], 4.0)
    pc.stripes((zone == "panel") & (pc.ed <= 2), p[:, 1] - p[:, 2], 4.0)
    # behind the ramp, the doorway: dark when the ramp is down
    door = np.isin(zone, ["hull", "tub"]) & (n[:, 0] < -0.7) & (np.abs(p[:, 1]) < 41) & (p[:, 2] > 26) & (p[:, 2] < 74)
    pc.col[door] = C(0.05, 0.05, 0.05)
    # seams, the engine deck's grille (front right of the roof), bolts on the appliqué plates
    big = np.isin(zone, ["hull", "turret"])
    seam = big & top & ((np.abs(((p[:, 0] + 10) / 58.0) % 1.0 - 0.5) > 0.49) | (np.abs((p[:, 1] / 46.0) % 1.0 - 0.5) > 0.491))
    seam |= big & side & (np.abs(((p[:, 0] + 20) / 60.0) % 1.0 - 0.5) > 0.489)
    pc.col[seam] *= 0.7
    grille = (zone == "hull") & top & (p[:, 0] > 36) & (p[:, 0] < 72) & (p[:, 1] < -18) & (p[:, 1] > -58)
    slat = (p[:, 0] / 3.0) % 1.0 < 0.5
    pc.col[grille & slat] = C(0.05, 0.05, 0.05)
    pc.col[grille & ~slat] *= 0.75
    gs = (zone == "grille") & (np.abs(n[:, 1]) > 0.5) & ((p[:, 2] / 2.6) % 1.0 < 0.5)
    pc.col[gs] = C(0.03, 0.03, 0.03)
    bolts = (zone == "skirt") & (np.abs(n[:, 1]) > 0.5) & (np.abs(np.abs(p[:, 2] - 64.5) - 9.0) < 0.9) & (np.abs((p[:, 0] / 8.0) % 1.0 - 0.5) < 0.12)
    pc.col[bolts] = pc.col[bolts] * 0.55 + 0.06
    pc.col[(zone == "smoke") & (np.abs(n @ np.array([0.6, 0, 0.6], np.float32)) > 0.75)] = C(0.05, 0.05, 0.05)

def rig(objs, info):
    tw = lambda q: [round(v, 3) for v in T(q)]
    gw = lambda q: [round(v, 3) for v in G(q)]
    bones = [
        {"name": "root", "parent": None, "at": [0, 0, 0]},
        {"name": "hull", "parent": "root", "at": list(HULL_PIVOT)},
        {"name": "turret", "parent": "hull", "at": list(TURRET_AT)},
        {"name": "gun", "parent": "turret", "at": gw((0, 0, 0))},
        {"name": "ramp", "parent": "hull", "at": list(RAMP_AT)},
    ] + [{"name": f"wheel_{tag}{k + 1}", "parent": "root", "at": [x, s * WHEEL_Y, WHEEL_Z]}
         for s, tag in ((1, "l"), (-1, "r")) for k, x in enumerate(WHEEL_X)]
    seats = [(-40, 30), (-75, 30), (-110, 30), (-40, -30), (-75, -30), (-110, -30)]
    att = [
        {"name": "mg_muzzle", "bone": "gun", "at": gw((52.5, 0, 0.5))},
        {"name": "exhaust", "bone": "hull", "at": [EXHAUST[0], -side_y(64) - 7, EXHAUST[2] + 1]},
        {"name": "gunner_eye", "bone": "gun", "at": gw((9.5, -8, 1))},
        {"name": "driver_eye", "bone": "hull", "at": [78, 30, 79]},
        {"name": "driver_seat", "bone": "hull", "at": [64, 30, 40]},
        {"name": "gunner_seat", "bone": "hull", "at": [8, -22, 40]},
    ] + [{"name": f"seat_{k + 1}", "bone": "hull", "at": [x, y, 40]} for k, (x, y) in enumerate(seats)] + [
        {"name": "ramp_exit", "bone": "hull", "at": [-205, 0, 2]},
        {"name": "fx_engine", "bone": "hull", "at": [54, -38, ROOF + 0.5]},
        {"name": "fx_hull_side", "bone": "hull", "at": [-60, side_y(70) + 0.5, 70]},
    ]
    fx = [
        ("engine", "hull", [54, -38, ROOF + 0.5], [0, 0, 1], "smoke"), ("engine_side", "hull", [70, -side_y(62) - 1, 62], [0, -1, 0], "smoke"),
        ("hull_side_l", "hull", [-60, side_y(70) + 0.5, 70], [0, 1, 0.4], "smoke"), ("hull_side_r", "hull", [-20, -side_y(70) - 0.5, 70], [0, -1, 0.4], "smoke"),
        ("skirt_r", "hull", [-12, -side_y(58) - 1, 58], [0, -1, 0], "sparks"), ("skirt_l", "hull", [-90, side_y(58) + 1, 58], [0, 1, 0], "sparks"),
        ("turret_ring", "hull", [12, 21, ROOF + 1], [0, 1, 0.3], "sparks"), ("hatch", "hull", [-82, 22, ROOF + 2], [0, 0, 1], "smoke"),
        ("glacis", "hull", [112, 0, 64], [0.44, 0, 0.9], "sparks"), ("ramp", "hull", [-152, 0, 60], [-1, 0, 0], "sparks"),
        ("wheel_l2", "root", [52, 76, 19], [0, 1, 0], "smoke"), ("wheel_r3", "root", [-50, -76, 19], [0, -1, 0], "smoke"),
    ]
    world = {b["name"]: b["at"] for b in bones}
    fx_list = [{"name": nm, "bone": b, "at": [round(v, 3) for v in at], "local": [round(a - w, 3) for a, w in zip(at, world[b])], "out": out, "for": kind}
               for nm, b, at, out, kind in fx]
    # where the squad stands when it leaves by the ramp, or spawns at the APC (the mobile spawn): on the ground behind it
    spawn = [[-205 + dx, dy, 2] for dx in (0, -40) for dy in (-34, 0, 34)]
    return {
        "bones": bones, "attachments": att, "fx": fx_list, "spawn": spawn,
        "wreck_drops": [o.name for o in objs if any(k in o.name for k in ("antenna_whip", "troop_hatch_open", "smoke_l1", "skirt_l1", "skirt_r3", "lamp_l", "jerrycan1", "jerrycan2", "wheel_r2__", "gun__barrel"))],
        "wreck_only": [],
    }

V.main(sys.modules[__name__], HERE)

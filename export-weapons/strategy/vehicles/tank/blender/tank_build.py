# HAVOC 9 Strategy mode: the main battle tank (st_tank), modelled and painted by script in Blender, with the vehicles' library
# (../../lib/vehlib.py: the shape helpers, the UVs, the paint and its damage states, the export).
#
#   blender --background --factory-startup --python-exit-code 1 --python tank_build.py -- [--out <source folder>] [--work <folder>]
#   (or: node ../../run.mjs tank)
#
# What it makes (into ../source unless told): st_tank.obj and .mtl in GoldSrc's own axes and units (+x front, +y left, +z up, the
# ground at z 0), one object per part named "<bone>__<part>"; rig.json (bones, attachments, fx points, the parts the wreck loses and
# has alone). Into the work folder (../work, not kept in git): paint_<colour>_<damage>.png for colour neutral, msr, ins and damage
# 0 whole, 1 damaged, 2 heavily damaged; paint_burnt.png; paint_aged_<colour>.png (the wreck's old paints); track_<std|burnt>_<phase>.png.
#
# The design: an apocalyptic-era main battle tank, our own. A low wedge hull with slab sides and a shallow glacis; big road wheels and
# the track runs open below partial side skirts (one skirt panel gone, a scrap plate welded in its place); a flat, wide turret set
# well back with a long gun, a fume extractor and a muzzle brake; stowage boxes on the turret sides, a bustle rack with a tarp roll,
# an open commander's hatch with a pintle gun, two tall whip antennas; scrap armour plates welded on the glacis and turret cheeks;
# fuel drums on the rear. Big team-colour panels on the turret sides, the stowage boxes, the skirts and the roofs.
import os, sys, math
import numpy as np
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "lib"))
import vehlib as V
from vehlib import part, loft, prism, xz_prism, box, lathe, plate, add, sub, mul, norm, cross, dot, C, smooth, fbm

NAME = "st_tank"
ATLAS = 512                 # the body's texture, square
# ============================================================================================ the numbers (GoldSrc units)
HULL_TOP = 62.0             # the hull roof
TURRET_AT = (-20.0, 0.0, HULL_TOP)   # the turret bone: the turret ring's middle on the roof, well back
GUN_AT = (48.0, 0.0, 19.0)  # the gun bone (the trunnions), in the turret's space
CMD_AT = (-34.0, 25.0, 38.0)          # the commander's gun ring round his hatch (yaw), in the turret's space
CMD_GUN = (-17.5, 25.0, 51.0)         # his gun's trunnion on it (pitch), in the turret's space
HULL_PIVOT = (0.0, 0.0, 30.0)        # the hull bone, a rocking point over the suspension
TRACK_Y = 64.0              # the middle of each track
ROAD_X = [-100.0, -60.0, -20.0, 20.0, 60.0, 100.0]
ROAD_R, ROAD_Z = 12.5, 16.0
SPROCKET = (-128.0, 21.0, 14.5)      # x, z, r: the drive sprocket at the rear
IDLER = (130.0, 23.0, 12.5)          # the idler at the front
TRACK_T = 3.5               # the band's thickness
TRACK_IN, TRACK_OUT = 51.0, 77.0     # the band's sides (|y|)

TURRET_W = lambda p: add(p, TURRET_AT)                       # turret space -> world (at rest)
GUN_W = lambda p: add(add(p, GUN_AT), TURRET_AT)             # gun space -> world (at rest)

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
def running_gear():
    outer, inner = V.track_outline((SPROCKET[0], SPROCKET[1], SPROCKET[2]), (IDLER[0], IDLER[1], IDLER[2]), ROAD_X, ROAD_Z, ROAD_R, TRACK_T)
    perim = 0
    for side, tag in ((1, "l"), (-1, "r")):
        bone = f"track_{tag}"
        perim = V.track_band(bone, "band", outer, inner, side * TRACK_IN, side * TRACK_OUT)
        # road wheels, the sprocket and the idler: a tyre, a coned face, a hub disc; open on the hull's side
        wheels = [(x, ROAD_Z, ROAD_R, "road") for x in ROAD_X] + [(SPROCKET[0], SPROCKET[1], SPROCKET[2], "sprocket"), (IDLER[0], IDLER[1], IDLER[2], "idler")]
        for k, (x, z, r, kind) in enumerate(wheels):
            wh = part(bone, f"wheel{k}_{kind}", "wheel")
            prof = [(0, r), (TRACK_OUT - TRACK_IN - 6.5, r), (TRACK_OUT - TRACK_IN - 4.5, r * 0.62)]
            lathe(wh, (x, side * (TRACK_IN + 3), z), (0, side, 0), prof, n=10, cap0=False, cap1=True)
    # the wreck's thrown track (the wreck model only): the right band, broken and lying flat beside the hull, trailing forward
    path = [(-70 + t * 270.0, -98 - 14 * math.sin(t * math.pi * 1.3) - 6 * t) for t in (k / 12 for k in range(13))]
    V.thrown_track("root", "thrown_track_r", path, TRACK_OUT - TRACK_IN, TRACK_T)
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
    # the commander's cupola (left rear), open inside: a man in armour stands in it with room to turn; its hatch lies back behind it,
    # and round it a ring that carries his gun: he turns with it (bones cmd_ring and cmd_gun; lib/crew.py has his place and his hands')
    cu = part("turret", "cupola", "cupola")
    lathe(cu, T((-34, 25, 32.5)), (0, 0, 1), [(0, 14.4), (6.5, 14.4), (7.5, 13.6), (7.5, 12.4), (0.9, 12.4)], n=10, cap0=False, cap1=False)
    lathe(part("turret", "cupola_floor", "inside"), T((-34, 25, 32.9)), (0, 0, 1), [(0, 12.4), (0.5, 12.4)], n=10, cap0=False)
    lid = part("turret", "hatch_open", "hatch")
    hinge = (-51.5, 25, 34.4)
    tilt = math.radians(177)   # the lid lies flat on the roof behind him, under the gun's way round
    ring_pts = []
    for k in range(10):
        a = 2 * math.pi * k / 10
        x, y = 12.6 * math.cos(a) + 12.6, 12.6 * math.sin(a)
        # the lid turned up about its hinge (the y axis through hinge)
        ring_pts.append(T((hinge[0] + x * math.cos(tilt) * 1, hinge[1] + y, hinge[2] + x * math.sin(tilt))))
    # thickness toward the back
    prism(lid, ring_pts, (-1.6 * math.sin(tilt), 0, 1.6 * math.cos(tilt)))
    # the gun's ring turns round the hatch's outside; an arm in front of him holds the gun by its trunnion, just behind the receiver's back
    cg = lambda q: T(add(CMD_GUN, q))
    rg = part("cmd_ring", "pintle_ring", "mg")
    lathe(rg, T((-34, 25, 36.6)), (0, 0, 1), [(0, 14.5), (0, 16.6), (2.4, 16.6), (2.4, 14.5), (0, 14.5)], n=12, cap0=False, cap1=False)
    arm = part("cmd_ring", "pintle_arm", "mg", smooth=False)
    prism(arm, [T((-20.5, 25 - 2.2, 36.8)), T((-14.5, 25 - 2.2, 36.8)), T((-14.2, 25 - 2.2, 47.6)), T((-19.0, 25 - 2.2, 47.6))], (0, 4.4, 0))
    pin = part("cmd_gun", "pintle_mg", "mg")
    box(pin, cg((0.6, 0, 0))[0], cg((13.5, 0, 0))[0], 25 - 2.4, 25 + 2.4, cg((0, 0, -2.4))[2], cg((0, 0, 2.6))[2])
    box(pin, cg((-1.4, 0, 0))[0], cg((3.0, 0, 0))[0], 25 - 1.6, 25 + 1.6, cg((0, 0, -3.6))[2], cg((0, 0, -2.4))[2])
    V.spade_grips("cmd_gun", "pintle_grips", cg((0.6, 0, 0)), (1, 0, 0), reach=3.4)
    V.ring_sight("cmd_gun", "pintle_sight", cg((4.0, 0, 2.6)), (1, 0, 0), 7.5)
    lathe(pin, cg((13.5, 0, 0.4)), (1, 0, 0), [(0, 1.7), (10, 1.6), (10, 0.9), (20, 0.85), (20, 1.4), (24, 1.4)], n=6)
    ammo = part("cmd_gun", "pintle_ammo", "box")
    box(ammo, cg((2.5, 0, 0))[0], cg((10.5, 0, 0))[0], 27.4, 32.6, cg((0, 0, -3.2))[2], cg((0, 0, 2.2))[2])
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
    # two tall whip antennas on the rack's rear corners, outside the way round of the commander's gun (54 from his hatch)
    for s, tag in ((1, "l"), (-1, "r")):
        ab = part("turret", f"antenna_base_{tag}", "mg")
        lathe(ab, T((-102.7, s * 46, 27.0)), (0, 0, 1), [(0, 2.4), (4.5, 1.8)], n=6)
        aw = part("turret", f"antenna_whip_{tag}", "antenna", smooth=False)
        lathe(aw, T((-102.7, s * 46, 31.5)), (-0.14, s * 0.04, 1), [(0, 0.75), (88, 0.3)], n=3)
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

# ============================================================================================ what vehlib.main asks of a vehicle
NUMBERS = {"neutral": "07", "msr": "1-24", "ins": "2-66"}
EXHAUSTS = [(-166.5, 58.5, 46.8), (-166.5, -58.5, 46.8)]
SOOT = [((-162, s * 58.5, 46.5), 26, 0.9) for s in (1, -1)]
TORN = ("skirt",)
IMPACT_SEED = 9027
IMPACT_ZONES = ("hull", "turret", "skirt", "box", "deck", "mantlet", "tub")
WRECK_PAINTS = True
TRACK = None

def build():
    global TRACK
    hull()
    perim = running_gear()
    turret()
    TRACK = {"perimeter": perim, "width": TRACK_OUT - TRACK_IN}
    return {"perimeter": perim}

def markings(pc):
    """The tank's own paint over the base: the team panels, numbers, badges, hazard stripes, seams, bolts, grilles, the gun's soot."""
    p, n, zone = pc.p, pc.n, pc.zone
    tl = p - np.array(TURRET_AT, np.float32)            # turret space at rest
    gx = tl[:, 0] - GUN_AT[0]                           # along the gun from its trunnions
    side, top = pc.side, pc.top
    # the team's big panels (read at a distance): turret sides, stowage boxes, the skirts' upper band, the roofs, the fume extractor
    pan = np.zeros(pc.cnt, bool)
    pan |= (zone == "turret") & side & (tl[:, 0] > -84) & (tl[:, 0] < 30) & (tl[:, 2] > 9)
    pan |= (zone == "box") & (np.abs(n[:, 1]) > 0.8)
    pan |= (zone == "skirt") & side & (p[:, 2] > 30) & (p[:, 2] < 43.5)
    pan |= (zone == "turret") & top & (tl[:, 0] > -78) & (tl[:, 0] < 16) & (np.abs(tl[:, 1]) < 30)
    pan |= (zone == "hull") & top & (p[:, 0] > 34) & (p[:, 0] < 92) & (np.abs(p[:, 1]) < 66)
    pan |= (zone == "barrel") & (gx > 88) & (gx < 117.5)
    pc.panel(pan)
    for s in (1, -1):
        # turret sides: the badge on the front stowage box, the number whole on the one behind it (a: to the viewer's right). The wall itself
        # is hidden by those boxes and the smoke tubes: a number there loses its last digit
        pc.text((zone == "box") & (n[:, 1] * s > 0.8) & (tl[:, 0] < -49), -s * (tl[:, 0] + 66), tl[:, 2] - 18, 8.8)
        pc.badge((zone == "box") & (n[:, 1] * s > 0.8), -s * (tl[:, 0] + 32), tl[:, 2] - 18, 8.6)
        f = (zone == "skirt") & (n[:, 1] * s > 0.55)
        pc.text(f, -s * (p[:, 0] + 60), p[:, 2] - 36.8, 10.5)
        pc.badge(f, -s * (p[:, 0] - 46), p[:, 2] - 36.8, 6.9)
    # roofs, read from above with the front at the top of the picture (right is -y)
    pc.badge((zone == "turret") & top, -tl[:, 1], tl[:, 0] + 30, 21.0)
    pc.badge((zone == "hull") & top, -p[:, 1], p[:, 0] - 63, 19.0)
    pc.text((zone == "deck") & (n[:, 2] > 0.8), -p[:, 1], p[:, 0] + 100, 14.0)
    pc.text((zone == "hull") & (n[:, 0] < -0.7), -p[:, 1], p[:, 2] - 43.4, 5.6)
    # hazard stripes: the lower glacis' lip, the rear plate's top band, the nose's edge, the front skirts' noses, the rack, the brake
    pc.stripes((zone == "tub") & (n[:, 0] > 0.5) & (p[:, 2] > 25), p[:, 1] + p[:, 2] * 1.2)
    pc.stripes((zone == "hull") & (n[:, 0] < -0.7) & (p[:, 2] > 47.2), p[:, 1] - p[:, 2])
    pc.stripes((zone == "hull") & (n[:, 0] > 0.6) & (n[:, 2] < 0.6), p[:, 1] - p[:, 2] * 1.3, 4.0)
    pc.stripes((zone == "skirt") & (p[:, 0] > 120) & side & (p[:, 2] < 44), p[:, 0] * 0.7 + p[:, 2], 4.0)
    pc.stripes((zone == "rack") & (np.abs(tl[:, 2] - 12) < 1.5), tl[:, 1], 6.0)
    pc.stripes((zone == "barrel") & (gx > 177.5), tl[:, 1] + tl[:, 2], 2.5)
    # panel seams, bolt rows, the engine grille, the smoke tubes' mouths, the gun's bore
    big = np.isin(zone, ["hull", "turret", "deck"])
    seam = big & top & ((np.abs(((p[:, 0] + 6) / 66.0) % 1.0 - 0.5) > 0.49) | (np.abs((p[:, 1] / 52.0) % 1.0 - 0.5) > 0.491))
    seam |= big & side & (np.abs(((p[:, 0] + 20) / 64.0) % 1.0 - 0.5) > 0.489)
    pc.col[seam] *= 0.7
    bolts = (zone == "skirt") & side & (np.abs(p[:, 2] - 43.2) < 0.9) & (np.abs((p[:, 0] / 8.0) % 1.0 - 0.5) < 0.12)
    bolts |= (zone == "box") & (np.abs(n[:, 1]) > 0.8) & (tl[:, 2] > 24.5)
    pc.col[bolts] = pc.col[bolts] * 0.55 + 0.06
    grille = (zone == "deck") & (n[:, 2] > 0.8) & (p[:, 0] < -78) & (p[:, 0] > -122) & (np.abs(p[:, 1]) > 16) & (np.abs(p[:, 1]) < 46)
    slat = (p[:, 0] / 3.2) % 1.0 < 0.5
    pc.col[grille & slat] = C(0.05, 0.05, 0.05)
    pc.col[grille & ~slat] *= 0.75
    pc.col[(zone == "smoke") & (np.abs(n @ np.array([0.72, 0, 0.55], np.float32)) > 0.8)] = C(0.05, 0.05, 0.05)
    pc.col[(zone == "barrel") & (np.abs(gx - 195) < 0.6) & (np.sqrt(tl[:, 1] ** 2 + (tl[:, 2] - GUN_AT[2]) ** 2) < 3.0)] = C(0.02, 0.02, 0.02)
    # the gun's muzzle end sooted (weather() adds this to the exhausts' soot)
    pc.extra_soot = ((zone == "barrel") * smooth(140, 195, gx) * 0.75).astype(np.float32)

def rig(objs, info):
    tw = lambda q: [round(v, 3) for v in add(q, TURRET_AT)]
    gw = lambda q: [round(v, 3) for v in add(add(q, GUN_AT), TURRET_AT)]
    bones = [
        {"name": "root", "parent": None, "at": [0, 0, 0]},
        {"name": "hull", "parent": "root", "at": list(HULL_PIVOT)},
        {"name": "track_l", "parent": "root", "at": [0, TRACK_Y, ROAD_Z]},
        {"name": "track_r", "parent": "root", "at": [0, -TRACK_Y, ROAD_Z]},
        {"name": "turret", "parent": "hull", "at": list(TURRET_AT)},
        {"name": "gun", "parent": "turret", "at": gw((0, 0, 0))},
        {"name": "cmd_ring", "parent": "turret", "at": tw(CMD_AT)},      # the commander and his gun turn on it (controller 2)
        {"name": "cmd_gun", "parent": "cmd_ring", "at": tw(CMD_GUN)},   # his gun's elevation (controller 3)
    ]
    # attachments, in the order the game asks for them by number (the client keeps the first four: cl_entity_t.attachment[4])
    att = [
        {"name": "muzzle", "bone": "gun", "at": gw((197, 0, 0))},
        {"name": "exhaust_l", "bone": "hull", "at": list(EXHAUSTS[0])},
        {"name": "exhaust_r", "bone": "hull", "at": list(EXHAUSTS[1])},
        {"name": "gunner_eye", "bone": "turret", "at": tw((17, -24, 36.5))},
        {"name": "driver_eye", "bone": "hull", "at": [100, 22, 59]},
        {"name": "driver_seat", "bone": "hull", "at": [88, 22, 30]},
        {"name": "gunner_seat", "bone": "turret", "at": tw((-2, -24, -14))},
        {"name": "commander_mg", "bone": "cmd_gun", "at": tw(add(CMD_GUN, (37.5, 0, 0.4)))},
        # where the damaged tank smokes and sparks (the first of each kind of fx point below)
        {"name": "fx_engine", "bone": "hull", "at": [-100, 0, 66.5]},
        {"name": "fx_turret_ring", "bone": "hull", "at": [-20, 47, 63]},
        {"name": "fx_skirt", "bone": "hull", "at": [-6, -84, 30]},
        {"name": "fx_hull_side", "bone": "hull", "at": [52, 78.5, 52]},
    ]
    # every point for smoke and sparks, for the server's code: the bone, its place at rest in the model ("at") and in the bone's own
    # space ("local"), the way out of the surface ("out"), and what it is for. Points on the hull move with the entity's angles
    # alone (the hull's rocking is under a unit); the turret's turn with controller 0 too.
    fx = [
        ("engine", "hull", [-100, 0, 66.5], [0, 0, 1], "smoke"), ("engine_l", "hull", [-100, 30, 66.5], [0, 0, 1], "smoke"),
        ("engine_r", "hull", [-100, -30, 66.5], [0, 0, 1], "smoke"),
        ("turret_ring_l", "hull", [-20, 47, 63], [0, 1, 0.3], "sparks"), ("turret_ring_r", "hull", [-20, -47, 63], [0, -1, 0.3], "sparks"),
        ("turret_ring_back", "hull", [-67, 0, 63], [-1, 0, 0.3], "sparks"),
        ("skirt_r", "hull", [-6, -84, 30], [0, -1, 0], "sparks"), ("skirt_l", "hull", [40, 84, 30], [0, 1, 0], "sparks"),
        ("hull_side_l", "hull", [52, 78.5, 52], [0, 1, 0], "smoke"), ("hull_side_r", "hull", [-60, -78.5, 52], [0, -1, 0], "smoke"),
        ("glacis", "hull", [118, 0, 54], [0.32, 0, 0.95], "sparks"),
        ("hatch", "turret", tw((-34, 25, 40)), [0, 0, 1], "smoke"), ("bustle", "turret", tw((-95, 0, 20)), [-1, 0, 0], "sparks"),
    ]
    world = {b["name"]: b["at"] for b in bones}
    fx_list = [{"name": nm, "bone": b, "at": at, "local": [round(a - w, 3) for a, w in zip(at, world[b])], "out": out, "for": kind}
               for nm, b, at, out, kind in fx]
    return {
        "bones": bones, "attachments": att, "fx": fx_list,
        # what the wreck model leaves off: the antennas, the open hatch's lid and the pintle gun, the tarp, a drum, two skirt panels,
        # a lamp, and the right track's band (thrown: wreck_only)
        "wreck_drops": [o.name for o in objs if any(k in o.name for k in ("antenna_whip", "hatch_open", "pintle", "tarp", "drum_l", "skirt_l3", "skirt_r4", "lamp_r", "track_r__band"))],
        "wreck_only": [o.name for o in objs if "thrown" in o.name],
        "track_perimeter": round(info["perimeter"], 3), "track_texture": [512, 64],
    }

V.main(sys.modules[__name__], HERE)

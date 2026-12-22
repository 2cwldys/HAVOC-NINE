# HAVOC 9 Strategy mode: the transport helicopter (st_heli), modelled and painted by script in Blender, with the vehicles' library
# (../../../lib/vehlib.py: the shape helpers, the UVs, the paint and its damage states, the export).
#
#   blender --background --factory-startup --python-exit-code 1 --python heli_build.py -- [--out <source folder>] [--work <folder>]
#   (or: node ../build/run.mjs ...)
#
# Our own design. Its envelope and anchor points are the ones reTS and the server read (../README.txt, ../../../../docs
# STRATEGY_VEHICLE_MODELS.txt section 6): origin on the ground under the middle of the skids, +x the nose, +y the left, +z up; the
# main rotor's hub at (0, 0, 136) (the disc 230 in radius); the tail rotor's hub at (-250, 9, 118), spinning about y; the cabin
# and nose x -64..152, the tail boom to x -254, the fin's top at z 152, the skids at y +-42.
#
# What it makes (into ../source unless told): st_heli.obj and .mtl in GoldSrc's own axes and units, one object per part named
# "<bone>__<part>"; rig.json (bones root, hull, rotor, tailrotor; attachments; fx points; the parts the wreck loses). Into ../work
# (not kept in git): paint_<colour>_<damage>.png, paint_burnt.png, paint_aged_<colour>.png.
import os, sys, math
import numpy as np
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "..", "lib"))
import bmesh
import vehlib as V
from vehlib import part, loft, box, lathe, prism, xz_prism, add, mul, norm, cross, dot, C, smooth

NAME = "st_heli"
ATLAS = 512
HUB = (0.0, 0.0, 136.0)
TAIL = (-250.0, 9.0, 118.0)

# ------------------------------------------------------------------------------------------------ superellipse sections
def sect(x, hw, zc, hh, e, n=24, grow=0.0, angles=None):
    """A cross-section at x: a superellipse of half-width hw and half-height hh about (y 0, z zc), e the squareness (2 an ellipse)."""
    ts = angles if angles is not None else [2 * math.pi * k / n for k in range(n)]
    out = []
    for t in ts:
        c, s = math.cos(t), math.sin(t)
        y = (hw + grow) * math.copysign(abs(c) ** (2.0 / e), c)
        z = zc + (hh + grow) * math.copysign(abs(s) ** (2.0 / e), s)
        out.append((x, y, z))
    return out

# the cabin: x, half-width, centre z, half-height, squareness (the nose tapers to a short tip)
CABIN = [
    # the tail tapers from the body into the boom: its last ring is the boom's first (no cap, one shape)
    (-110, 13, 84, 13, 2.6), (-96, 15, 74, 18, 2.5), (-80, 19, 64, 25, 2.5),
    (-64, 24, 55, 33, 2.6), (-40, 36, 55, 39, 3.0), (-12, 39, 55, 41, 3.2), (-6, 39, 55, 41, 3.2), (30, 39, 55, 41, 3.2),
    (50, 39, 55, 41, 3.2), (56, 38.5, 55, 40.5, 3.2), (84, 35, 56, 40, 3.0), (96, 30.5, 56.5, 38.5, 2.85),
    (108, 26, 57, 37, 2.7), (120, 21.5, 55, 34, 2.55), (126, 17, 53, 31, 2.4),
    (142, 8, 48, 20, 2.1), (148, 5.5, 46, 13, 2.2), (151, 4.6, 45.5, 11, 2.2), (153, 3.0, 45, 7.5, 2.4),
]
CX = [s[0] for s in CABIN]
CHW = [s[1] for s in CABIN]
def half_width(x):
    return float(np.interp(x, CX, CHW))
# the open side doors: both sides, from x -6 to 50, between z 24 and 80 (their frames are trim, their floor and benches inside)
DOOR_X, DOOR_Z = (-6.0, 50.0), (24.0, 80.0)
def door_skip(c):
    return DOOR_X[0] <= c[0] <= DOOR_X[1] and DOOR_Z[0] <= c[2] <= DOOR_Z[1] and abs(c[1]) > 0.7 * half_width(c[0])

# the boom: x, half-width, centre z, half-height, squareness
BOOM = [(-110, 13, 84, 13, 2.6), (-170, 10, 88, 10, 2.5), (-226, 7, 91, 7.5, 2.4), (-254, 5.5, 92, 6, 2.2)]
# the engine doghouse round the mast: one housing on the roof, from the tail to the intakes at its front
DOGHOUSE = [(-46, 11, 108, 12, 2.4), (-30, 16, 110, 15, 2.6), (-8, 18, 111, 16, 2.8), (14, 17, 110, 15, 2.8), (32, 13, 108, 12, 2.6), (40, 9, 106, 9, 2.4)]
# the fin top (under the blades' sweep: the blades pass at 134.9 and above) and the main blades' outline
FIN_TOP = 124.0
BLADE_PROF = [(12, 8.0), (40, 8.6), (120, 6.2), (200, 4.0), (226, 2.4)]
# the skids: a straight run, then up at the front (x, z)
SKID_PTS = [(-64, 3.0), (84, 3.0), (96, 4.6), (106, 9.0), (114, 14.5)]

# ------------------------------------------------------------------------------------------------ shells with set windings
def shell(p, rings, out=True, skip=lambda c: False, cap0=True, cap1=True, arc=False):
    """A loft of rings (each the same number of points) whose faces are wound by hand: outward (out) or inward (not out) from a
    point inside the shape, at the station's axis. `arc`: the rings are open arcs (no face joins the last point to the first).
    The part is 'manual': finish() does not recalculate the normals (this module's patched finish)."""
    bm = p["bm"]
    p["manual"] = True
    vs = [[bm.verts.new(q) for q in r] for r in rings]
    n = len(rings[0])
    last = n - 1 if arc else n
    for ri in range(len(rings) - 1):
        for i in range(last):
            j = (i + 1) % n
            quad = (rings[ri][i], rings[ri][j], rings[ri + 1][j], rings[ri + 1][i])
            c = [sum(q[k] for q in quad) / 4 for k in range(3)]
            if skip(c):
                continue
            N = cross(sub3(quad[1], quad[0]), sub3(quad[3], quad[0]))
            ref = (0.0, 0.0, 55.0)   # the cabin's axis: a face facing forward at the nose is then judged on its own normal
            d = dot(N, sub3(c, ref))
            flip = (d < 0) if out else (d > 0)
            idx = (vs[ri][i], vs[ri][j], vs[ri + 1][j], vs[ri + 1][i])
            bm.faces.new(tuple(reversed(idx)) if flip else idx)
    # the end caps: the outer end's normal points outward along x (cap0 toward -x, cap1 toward +x)
    for k, on in ((0, cap0), (len(rings) - 1, cap1)):
        if not on:
            continue
        f = list(vs[k])
        N = [0.0, 0.0, 0.0]
        pts = rings[k]
        for a in range(len(pts)):
            b = pts[(a + 1) % len(pts)]
            A = pts[a]
            N = [N[0] + (A[1] - b[1]) * (A[2] + b[2]), N[1] + (A[2] - b[2]) * (A[0] + b[0]), N[2] + (A[0] - b[0]) * (A[1] + b[1])]
        want_pos = k != 0
        if (N[0] > 0) != want_pos:
            f = list(reversed(f))
        bm.faces.new(f)

def cells(p, rings, out, keep, cap_last=False):
    """The quads of a ring loft that keep(ri, i, centroid) accepts, wound as shell() does; the part shares only the rings' own points.
    Each quad is one cell between two ring stations and two points, so a part's border runs along ring and point lines. cap_last
    closes the last ring (the nose's tip) with one face, outward."""
    bm = p["bm"]
    p["manual"] = True
    vs = {}
    def v(ri, i):
        if (ri, i) not in vs:
            vs[(ri, i)] = bm.verts.new(rings[ri][i])
        return vs[(ri, i)]
    n = len(rings[0])
    for ri in range(len(rings) - 1):
        for i in range(n):
            j = (i + 1) % n
            quad = (rings[ri][i], rings[ri][j], rings[ri + 1][j], rings[ri + 1][i])
            c = [sum(q[k] for q in quad) / 4 for k in range(3)]
            if not keep(ri, i, c):
                continue
            N = cross(sub3(quad[1], quad[0]), sub3(quad[3], quad[0]))
            d = dot(N, sub3(c, (0.0, 0.0, 55.0)))
            flip = (d < 0) if out else (d > 0)
            idx = (v(ri, i), v(ri, j), v(ri + 1, j), v(ri + 1, i))
            bm.faces.new(tuple(reversed(idx)) if flip else idx)
    if cap_last:
        last = len(rings) - 1
        pts = rings[last]
        N = [0.0, 0.0, 0.0]
        for a in range(n):
            A, b = pts[a], pts[(a + 1) % n]
            N = [N[0] + (A[1] - b[1]) * (A[2] + b[2]), N[1] + (A[2] - b[2]) * (A[0] + b[0]), N[2] + (A[0] - b[0]) * (A[1] + b[1])]
        f = [v(last, i) for i in range(n)]
        bm.faces.new(f if N[0] > 0 else list(reversed(f)))

def sub3(a, b):
    return (a[0] - b[0], a[1] - b[1], a[2] - b[2])

def cabin_rings(grow=0.0, n=24):
    return [sect(x, hw, zc, hh, e, n=n, grow=grow) for (x, hw, zc, hh, e) in CABIN]

# the glazing as cells of the cabin: points 0..15 run from the side's mid-height (point 0, z 55) up over the roof, so point 5 to 6
# is the roof spine; the nose glass is the upper cells on both sides from station x 96 to the tip (two panes, the spine between), and
# the side windows are point 0 and point 11's cells (the band from the side's mid-height up to z ~72) at the aft and fore stations
def _ri(x):
    return CX.index(x)
NOSE_GLASS_I = set(range(0, 5)) | set(range(7, 12))
def glass_cell(ri, i):
    if ri >= _ri(96) and i in NOSE_GLASS_I:
        return True
    if (ri == _ri(-40) or ri == _ri(84)) and i in (0, 11):
        return True
    return False

# ------------------------------------------------------------------------------------------------ the rotor arms (blades)
def arm(hub, U, Vv, N, theta, prof, tip, thick, zone_name):
    """One blade from the hub along the direction at theta in the plane (U, Vv), a flat plate `thick` thick along N. prof: [(r, half
    chord)] from the root out; tip: the tip's r."""
    R = tuple(math.cos(theta) * U[k] + math.sin(theta) * Vv[k] for k in range(3))
    T = tuple(-math.sin(theta) * U[k] + math.cos(theta) * Vv[k] for k in range(3))
    def at(r, v):
        return add(add(hub, mul(R, r)), mul(T, v))
    top = [at(r, v) for r, v in prof]
    bot = [at(r, -v) for r, v in reversed(prof)]
    poly = top + [at(tip, 0.0)] + bot
    return poly

def blade(p, hub, U, Vv, N, theta, prof, tip, thick):
    poly = arm(hub, U, Vv, N, theta, prof, tip, thick, None)
    base = [add(q, mul(N, -thick / 2)) for q in poly]
    prism(p, base, mul(N, thick))

# ------------------------------------------------------------------------------------------------ the parts
def build():
    # --- the cabin: one body from the tail (tapering into the boom) to a short nose; its doors open on both sides, its liner inside
    # one cabin surface, split by its own quads: the glass takes the nose's upper cells and the side windows, the body the rest
    rings = cabin_rings(0.0)
    body = part("hull", "cabin", "hull")
    cells(body, rings, True, lambda ri, i, c: not door_skip(c) and not glass_cell(ri, i), cap_last=True)   # the rounded tip is body paint
    gl = part("hull", "glass", "glass")
    cells(gl, rings, True, lambda ri, i, c: glass_cell(ri, i))
    liner = part("hull", "liner", "liner")
    shell(liner, cabin_rings(-3.0, n=16), out=False, skip=door_skip, cap0=False, cap1=False)
    fl = part("hull", "floor", "floor")
    box(fl, DOOR_X[0], DOOR_X[1], -34, 34, 22, 25.5)
    for s in (1, -1):
        tag = "l" if s > 0 else "r"
        lo, hi = sorted((s * 20, s * 34))
        sb = part("hull", f"bench_{tag}", "seat")
        box(sb, -4, 40, lo, hi, 26, 34)
        bk = part("hull", f"bench_back_{tag}", "seat")
        box(bk, -4, -1, lo, hi, 26, 46)
        lo, hi = sorted((s * 12, s * 26))
        ps = part("hull", f"pilot_seat_{tag}", "seat")
        box(ps, 76, 92, lo, hi, 30, 48)
    dash = part("hull", "dash", "dash")
    box(dash, 104, 108.5, -22, 22, 40, 58)
    # the door opening's frame (trim) and the sliding door, slid back over the skin behind the opening, on its rail above
    for s in (1, -1):
        tag = "l" if s > 0 else "r"
        for nm, (x0, x1, z0, z1) in (("top", (DOOR_X[0], DOOR_X[1], 78.0, 81.0)), ("sill", (DOOR_X[0], DOOR_X[1], 23.0, 26.0)),
                                      ("fore", (DOOR_X[0], DOOR_X[0] + 2.8, 23.0, 81.0)), ("aft", (DOOR_X[1] - 2.8, DOOR_X[1], 23.0, 81.0))):
            d = part("hull", f"doorframe_{nm}_{tag}", "trim")
            box(d, x0, x1, -2.0, 1.6, z0, z1, xf=(lambda q, s=s: (q[0], s * (half_width(q[0]) + q[1]), q[2])))
        dp = part("hull", f"sliding_door_{tag}", "door")
        box(dp, 51, 78, -1.0, 1.8, 27, 80, xf=(lambda q, s=s: (q[0], s * (half_width(q[0]) + q[1]), q[2])))
        rl = part("hull", f"door_rail_{tag}", "trim")
        box(rl, -8, 80, -1.0, 2.4, 80.0, 82.0, xf=(lambda q, s=s: (q[0], s * (half_width(q[0]) + q[1]), q[2])))
    # the door guns, clearly out of each open door: a pintle post through the floor, a receiver, a barrel to y 46 with a flash hider
    for s in (1, -1):
        tag = "l" if s > 0 else "r"
        pp = part("hull", f"pintle_{tag}", "mg")
        lathe(pp, (20, s * 22, 26), (0, 0, 1), [(0, 1.6), (44, 1.6)], n=8)
        rc = part("hull", f"receiver_{tag}", "mg")
        lo, hi = sorted((s * 22, s * 34))
        box(rc, 12, 28, lo, hi, 65, 79)
        br = part("hull", f"barrel_{tag}", "mg")
        lathe(br, (20, s * 30, 72), (0, s, 0), [(0, 1.8), (13, 1.8), (13.2, 2.6), (16, 2.6)], n=8)
        am = part("hull", f"ammo_{tag}", "crate")
        lo, hi = sorted((s * 26, s * 31))
        box(am, 16, 24, lo, hi, 56, 66)
    # the engine doghouse: one housing round the mast on the roof, its intakes at the front, exhausts out of the sides at the back
    dh = part("hull", "doghouse", "hull")
    loft(dh, [sect(x, hw, zc, hh, e, n=16) for (x, hw, zc, hh, e) in DOGHOUSE])
    for s in (1, -1):
        tag = "l" if s > 0 else "r"
        rim = part("hull", f"intake_rim_{tag}", "trim")
        lathe(rim, (39.6, s * 3.2, 107), (1, 0, 0), [(0, 4.6), (1.4, 4.6)], n=10)
        mo = part("hull", f"intake_{tag}", "intake")
        lathe(mo, (40.4, s * 3.2, 107), (1, 0, 0), [(0, 3.6), (0.6, 3.6)], n=10)
        ex = part("hull", f"exhaust_{tag}", "exhaust")
        lathe(ex, (-44, s * 11.5, 104), (-1, s * 0.25, 0.2), [(0, 3.2), (9, 2.6)], n=8)
    # the mast's fairing, the swash plate under the hub, the antenna
    fair = part("hull", "mast_fairing", "hull")
    lathe(fair, (0, 0, 96), (0, 0, 1), [(0, 15), (6, 14), (14, 9.5), (24, 6.5), (35, 5.2)], n=16)
    sw = part("hull", "swash", "chassis")
    lathe(sw, (0, 0, 124), (0, 0, 1), [(0, 12.5), (5, 13.0)], n=12)
    ant = part("hull", "antenna", "antenna")
    lathe(ant, (40, 0, 96), (0, 0, 1), [(0, 0.9), (22, 0.45)], n=5)
    # the tail boom (from the cabin's taper), the fin (lower than the blades' sweep, thin and tapered) and the tailplane (thin)
    bm_ = part("hull", "boom", "hull")
    loft(bm_, [sect(x, hw, zc, hh, e, n=24) for (x, hw, zc, hh, e) in BOOM], cap0=False)
    fin = part("hull", "fin", "fin")
    xz_prism(fin, [(-256, 92), (-210, 92), (-216, 110), (-224, FIN_TOP), (-256, FIN_TOP)], -2.5, 2.5, lean=0.012, z0=92)
    tp = part("hull", "tailplane", "hull")
    prism(tp, [(-236, -38, 92), (-198, -30, 92), (-194, -6, 92), (-194, 6, 92), (-198, 30, 92), (-236, 38, 92)], (0, 0, 1.8))
    tl = part("hull", "tail_light", "lamp")
    box(tl, -257, -254, -1.5, 1.5, 94, 99)
    gb = part("hull", "tail_gearbox", "chassis")
    lathe(gb, (TAIL[0], 0, TAIL[2]), (0, 1, 0), [(0, 6.5), (8, 6.0)], n=10)
    # the skids: curved up at the front, each side, with two cross tubes; the struts up to the cabin's belly
    for s in (1, -1):
        tag = "l" if s > 0 else "r"
        for i in range(len(SKID_PTS) - 1):
            (x0, z0), (x1, z1) = SKID_PTS[i], SKID_PTS[i + 1]
            sg = part("hull", f"skid_{tag}{i}", "chassis")
            lathe(sg, (x0, s * 42, z0), (x1 - x0, 0, z1 - z0), [(0, 2.5), (math.dist((x0, z0), (x1, z1)), 2.5)], n=6)
        for k, x in enumerate((-20, 50)):
            st = part("hull", f"strut_{tag}{k}", "chassis")
            lathe(st, (x, s * 42, 4.5), (0, -9.0 * s, 14.5), [(0, 1.5), (17.4, 1.5)], n=6)
    for k, x in enumerate((-22, 54)):
        ct = part("hull", f"cross_tube{k}", "chassis")
        lathe(ct, (x, -42, 3.2), (0, 1, 0), [(0, 1.9), (84, 1.9)], n=6)
    # the main rotor: the hub, the grips and four tapered blades (the rotor bone)
    hb = part("rotor", "hub", "hub")
    lathe(hb, (0, 0, 131), (0, 0, 1), [(0, 9.0), (4, 10.2), (9, 10.2), (10, 7.0)], n=12)
    for k in range(4):
        gr = part("rotor", f"grip{k}", "hub", smooth=False)
        blade(gr, HUB, (1, 0, 0), (0, 1, 0), (0, 0, 1), math.radians(90 * k), [(8, 4.0), (22, 4.0)], 22.0, 7.4)
        bl = part("rotor", f"blade{k}", "blade", smooth=False)
        blade(bl, HUB, (1, 0, 0), (0, 1, 0), (0, 0, 1), math.radians(90 * k), BLADE_PROF, 230.0, 2.4)
    # the tail rotor: a hub and four small blades in the disc beside the fin (the tailrotor bone, spinning about y)
    th = part("tailrotor", "hub", "hub")
    lathe(th, (TAIL[0], 8.0, TAIL[2]), (0, 1, 0), [(0, 4.5), (2.5, 4.5)], n=8)
    for k in range(4):
        tb = part("tailrotor", f"blade{k}", "tblade", smooth=False)
        blade(tb, TAIL, (1, 0, 0), (0, 0, 1), (0, 1, 0), math.radians(90 * k), [(4, 2.6), (14, 2.8), (28, 1.8), (32, 1.2)], 34.0, 1.6)
    # the wreck's own: a broken blade stub on the hub, and the right skid bent off to the ground beside the hull
    stub = part("rotor", "blade_stub", "blade", smooth=False)
    blade(stub, HUB, (1, 0, 0), (0, 1, 0), (0, 0, 1), 0.0, [(12, 6.5), (40, 7.5), (62, 5.8)], 66.0, 2.4)
    bent = [(-64, -42, 2.5), (-10, -43, 2.5), (40, -45, 2.5), (66, -52, 2.5), (84, -64, 2.5)]
    for i in range(len(bent) - 1):
        a, b = bent[i], bent[i + 1]
        bs = part("hull", f"skid_r_bent{i}", "chassis")
        lathe(bs, a, sub3(b, a), [(0, 2.5), (math.dist(a, b), 2.5)], n=6)
    return {}

# ------------------------------------------------------------------------------------------------ the finish: manual parts keep their windings
_finish = V.finish
def _finish_manual(p):
    if p.get("manual"):
        bmesh.ops.remove_doubles(p["bm"], verts=p["bm"].verts, dist=0.01)
        return
    _finish(p)
V.finish = _finish_manual

# ------------------------------------------------------------------------------------------------ the paint
NUMBERS = {"neutral": "27", "msr": "1-07", "ins": "2-31"}
SOOT = [((-52, 13.6, 106), 10, 0.8), ((-52, -13.6, 106), 10, 0.8), ((-30, 0, 120), 16, 0.35)]
TORN = ("fin",)
IMPACT_SEED = 7412
IMPACT_ZONES = ("hull", "glass", "chassis")
TRACK = None
WRECK_PAINTS = True
DARK = {"trim": C(0.13, 0.13, 0.12), "intake": C(0.035, 0.035, 0.035), "hub": C(0.22, 0.21, 0.20), "floor": C(0.12, 0.11, 0.10),
        "seat": C(0.16, 0.15, 0.13), "dash": C(0.11, 0.11, 0.11), "liner": C(0.19, 0.19, 0.17), "tblade": C(0.18, 0.18, 0.18),
        "blade": C(0.17, 0.17, 0.16)}

# the glass stays clean: the weathering and the damage's soot pass over the other zones only; the chips of the paint are calmed
_weather, _damage = V.weather, V.damage
def weather_keep(pc, soot_points, burnt):
    g = pc.zone == "glass"
    saved = pc.col[g].copy()
    painted = V.PAINTED
    V.PAINTED = set()          # no white chips at all on this paint (the chips are the vehicle's paint showing through)
    worn = V.WORN
    V.WORN = set()             # no edge wear either: its specks sat on the islands' edges (the boom, the engine, the roof)
    try:
        _weather(pc, soot_points, burnt)
    finally:
        V.PAINTED = painted
        V.WORN = worn
    pc.col[g] = saved
def damage_keep(pc, level, hits, torn):
    g = pc.zone == "glass"
    saved = pc.col[g].copy()
    _damage(pc, level, hits, torn)
    pc.col[g] = saved
V.weather, V.damage = weather_keep, damage_keep

def markings(pc):
    """The helicopter's own paint over the base: team panels on the cabin side, the fin and the roof, the number on the boom, the
    badge on the cabin, hazard stripes on the blades' tips, the windscreen's frame bars, the door frames, panel seams, the exhausts."""
    p, n, zone = pc.p, pc.n, pc.zone
    side = pc.side
    top = pc.top
    for z, c in DARK.items():
        pc.col[zone == z] = c
    # the team's panels: the cabin's upper side band (forward of the sliding door), the fin, the roof behind the mast
    pan = (zone == "hull") & side & (p[:, 2] > 70) & (p[:, 2] < 91) & (p[:, 0] > -54) & (p[:, 0] < 84)
    pan |= (zone == "fin") & side & (p[:, 2] > 100)
    pan |= (zone == "hull") & top & (p[:, 2] > 90) & (p[:, 2] < 100) & (np.abs(p[:, 1]) < 18) & (p[:, 0] > -48) & (p[:, 0] < 60)
    pc.panel(pan)
    for s in (1, -1):
        side_s = (n[:, 1] * s > 0.55)
        # the unit number, whole, on the boom's side (both sides), centred on the boom at x -130
        boom = (zone == "hull") & side_s & (p[:, 0] > -150) & (p[:, 0] < -110) & (p[:, 2] > 74) & (p[:, 2] < 96)
        pc.text(boom, -s * (p[:, 0] + 130), p[:, 2] - 86, 9.0)
        # the team badge on the cabin's side, behind the windscreen
        pc.badge((zone == "hull") & side_s & (p[:, 2] > 80) & (p[:, 2] < 97) & (p[:, 0] > 58) & (p[:, 0] < 75), -s * (p[:, 0] - 66),
                 p[:, 2] - 88, 5.5)
        # the fin's number, the same on both sides
        pc.text((zone == "fin") & (n[:, 1] * s > 0.55), -s * (p[:, 0] + 235), p[:, 2] - 106, 9.0)
    # the roof's badge, read from above with the nose at the top of the picture (right is -y)
    pc.badge((zone == "hull") & top & (p[:, 2] > 90) & (p[:, 2] < 100) & (p[:, 0] > -20) & (p[:, 0] < 40), -p[:, 1], p[:, 0] - 10, 9.0)
    # hazard stripes on the blades' outer ends and the tail rotor's
    rad = np.sqrt(p[:, 0] ** 2 + p[:, 1] ** 2)
    pc.stripes((zone == "blade") & (rad > 196), rad, 6.0)
    trad = np.sqrt((p[:, 0] - TAIL[0]) ** 2 + (p[:, 2] - TAIL[2]) ** 2)
    pc.stripes((zone == "tblade") & (trad > 24), trad, 3.0)
    # the windscreen's frame: two mullions, the centre post and the sill, in dark trim
    # the glass's pillar at the station x 96 (where the cabin's glass begins): a thin line a little lighter than the glass
    gl = zone == "glass"
    # a thin lighter line round the panes: the pillar at x 96, the sill (the glass's lower edge at the side's mid-height) and the
    # roof spine's two edges; the angle is the point's place round its cabin section (0 at the side's mid-height, 90 at the roof)
    zc = np.interp(p[:, 0], CX, [s_[2] for s_ in CABIN]); hh = np.interp(p[:, 0], CX, [s_[3] for s_ in CABIN])
    hw = np.interp(p[:, 0], CX, CHW)
    uu = np.sign(p[:, 1]) * np.abs(p[:, 1] / np.maximum(hw, 1e-3))
    vv = (p[:, 2] - zc) / np.maximum(hh, 1e-3)
    ang = np.degrees(np.arctan2(vv, uu))
    frame_line = gl & ((np.abs(p[:, 0] - 96) < 0.9) | (np.abs(ang) < 2.5) | (np.abs(ang - 180) < 2.5)
                       | (np.abs(ang - 75) < 2.5) | (np.abs(ang - 105) < 2.5))
    pc.col[frame_line] = C(0.24, 0.25, 0.27)
    # panel seams down the cabin: lines every 48 units; a row of rivets along the sill
    seam = ((zone == "hull") & side & (np.abs(((p[:, 0] + 10) / 48.0) % 1.0 - 0.5) > 0.49))
    pc.col[seam] *= 0.7
    rivets = (zone == "hull") & side & (np.abs(p[:, 2] - 24.0) < 0.8) & (np.abs(((p[:, 0] + 60) / 6.0) % 1.0 - 0.5) < 0.12)
    pc.col[rivets] = pc.col[rivets] * 0.5 + 0.08
    pc.col[(zone == "exhaust") & (np.abs(n[:, 0]) > 0.7)] = C(0.04, 0.04, 0.04)

IMPACT_ZONES = ("hull", "glass", "chassis")

def rig(objs, info):
    bones = [
        {"name": "root", "parent": None, "at": [0, 0, 0]},
        {"name": "hull", "parent": "root", "at": [0, 0, 0]},
        {"name": "rotor", "parent": "hull", "at": list(HUB)},
        {"name": "tailrotor", "parent": "hull", "at": list(TAIL)},
    ]
    # the client keeps the first four (the door guns' muzzles, the exhausts): the flash and the smoke come from those
    att = [
        {"name": "door_mg_l", "bone": "hull", "at": [20, 46, 72]},
        {"name": "door_mg_r", "bone": "hull", "at": [20, -46, 72]},
        {"name": "exhaust_l", "bone": "hull", "at": [-52.4, 13.6, 105.7]},
        {"name": "exhaust_r", "bone": "hull", "at": [-52.4, -13.6, 105.7]},
        {"name": "fx_engine_l", "bone": "hull", "at": [-12, 9, 118]},
        {"name": "fx_engine_r", "bone": "hull", "at": [-12, -9, 118]},
        {"name": "fx_boom", "bone": "hull", "at": [-150, 0, 88]},
        {"name": "fx_tail_rotor", "bone": "tailrotor", "at": list(TAIL)},
    ]
    world = {b["name"]: b["at"] for b in bones}
    fx = [
        ("engine_l", "hull", [-12, 9, 118], [0, 0, 1], "smoke"), ("engine_r", "hull", [-12, -9, 118], [0, 0, 1], "smoke"),
        ("exhaust_l", "hull", [-52.4, 13.6, 105.7], [-1, 0.2, 0.2], "smoke"), ("exhaust_r", "hull", [-52.4, -13.6, 105.7], [-1, -0.2, 0.2], "smoke"),
        ("boom", "hull", [-150, 0, 88], [0, 0, 1], "smoke"), ("cabin_l", "hull", [40, 40, 60], [0, 1, 0], "sparks"),
        ("cabin_r", "hull", [40, -40, 60], [0, -1, 0], "sparks"), ("skid_l", "hull", [-20, 42, 4], [0, 1, 0], "sparks"),
        ("tail_rotor", "tailrotor", list(TAIL), [0, 1, 0], "sparks"), ("main_rotor", "rotor", list(HUB), [0, 0, 1], "sparks"),
    ]
    fx_list = [{"name": nm, "bone": b, "at": at, "local": [round(a - w, 3) for a, w in zip(at, world[b])], "out": out, "for": kind}
               for nm, b, at, out, kind in fx]
    # the wreck keeps the hull, its doors and guns, the hub and a broken stub of one blade; the other blades, the tail rotor, the
    # antenna and the right skid's straight pieces are gone (the bent right skid is the wreck's alone)
    drops = [o.name for o in objs if (o["bone"] in ("rotor", "tailrotor") and o.name not in ("rotor__hub", "rotor__blade_stub"))
             or o["zone"] == "antenna" or (o.name.startswith("hull__skid_r") and "bent" not in o.name) or o.name.startswith("hull__strut_r")]
    drops += ["rotor__blade0"]
    only = [o.name for o in objs if o.name.startswith("hull__skid_r_bent") or o.name == "rotor__blade_stub"]
    return {"bones": bones, "attachments": att, "fx": fx_list, "wreck_drops": drops, "wreck_only": only}

V.main(sys.modules[__name__], HERE)

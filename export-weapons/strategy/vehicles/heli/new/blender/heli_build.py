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
# "<bone>__<part>"; rig.json (bones root, hull, rotor, tailrotor, door_l_yaw, door_l_pitch, door_r_yaw, door_r_pitch; attachments; fx points; the parts the wreck loses). Into ../work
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
# is the roof spine; the nose glass is the upper cells on both sides from station x 96 to 142 (two panes, the spine between), and
# the side windows are the lowest two cells beside the pilots, from station x 56 to the windscreen
def _ri(x):
    return CX.index(x)
NOSE_GLASS_I = set(range(0, 5)) | set(range(7, 12))
def glass_cell(ri, i):
    if _ri(96) <= ri < _ri(142) and i in NOSE_GLASS_I:
        return True
    # the crew doors' windows beside the pilots, two rows of cells high (z 55 to 81)
    return _ri(56) <= ri < _ri(96) and i in (0, 1, 10, 11)

def floor_half(x):
    """Half the floor's width at x: the hull's inside at the floor's height."""
    hw, zc, hh, e = (float(np.interp(x, CX, [q[k] for q in CABIN])) for k in (1, 2, 3, 4))
    return hw * max(0.0, 1 - min(1.0, abs(25.5 - zc) / hh) ** e) ** (1 / e) - 1.6

def frame_panes(rings):
    """Trim bars round the glass: along the ring stations and the ring points where glass meets the body, and across the windscreen."""
    p = part("hull", "pane_frames", "trim", smooth=False)
    def rod(a, b, r=0.95):
        lathe(p, a, sub3(b, a), [(0, r), (math.dist(a, b), r)], n=4, phase=math.pi / 4, cap0=False, cap1=False)
    at = lambda x, i: rings[_ri(x)][i % 24]
    for x in (96, 120, 142):
        for run in (range(0, 5), range(7, 12)):
            for i in run: rod(at(x, i), at(x, i + 1))
    nose = [96, 108, 120, 126, 142]
    for i in (0, 5, 7, 12):
        for a, b in zip(nose, nose[1:]): rod(at(a, i), at(b, i))
    for lo, mid, hi in ((0, 1, 2), (12, 11, 10)):
        for a, b in ((56, 84), (84, 96)):
            rod(at(a, lo), at(b, lo)); rod(at(a, hi), at(b, hi))
        for x in (56, 84): rod(at(x, lo), at(x, mid)); rod(at(x, mid), at(x, hi))

# the seats: name, bone, hips' x and y, the way they face, a headrest or not. The cushions' tops at z 39, a man's hips (his pelvis) at 43
GUN_X, GUN_Y, PIN_Z, BORE = 20.0, 26.5, 54.0, 57.4      # the door guns: their column (yaw), the pin on it (pitch), the barrel's height
SEATS = [("pilot", "hull", (68, 14.5), 0, True), ("copilot", "hull", (68, -14.5), 0, True), ("door_l", "door_l_yaw", (GUN_X, 10.0), 90, False), ("door_r", "door_r_yaw", (GUN_X, -10.0), -90, False),
         ("passenger_l", "hull", (-26, 15), 0, False), ("passenger_r", "hull", (-26, -15), 0, False)]
def bucket(name, bone, at, face, head):
    c, s = math.cos(math.radians(face)), math.sin(math.radians(face))
    X = lambda q: (at[0] + q[0] * c - q[1] * s, at[1] + q[0] * s + q[1] * c, q[2])
    swings = bone != "hull"
    w = 7.4 if swings else 9.0
    pan = part(bone, f"seat_pan_{name}", "seat", smooth=False)
    box(pan, -5.5, 12.0, -w, w, 35.5, 39.0, xf=lambda q: X((q[0], q[1], q[2] + max(0.0, q[0]) * 0.13)))
    back = part(bone, f"seat_back_{name}", "seat", smooth=False)
    lean = 0.0 if swings else 0.07
    b1 = -6.2 if swings else -6.8          # a man in his vest is 6 to 7 deep behind the hips
    box(back, b1 - 3.0, b1, -w, w, 36, 64, xf=lambda q: X((q[0] - (q[2] - 36) * lean, q[1], q[2])))
    if head:
        hr = part(bone, f"seat_head_{name}", "seat", smooth=False)
        box(hr, -13.4, -10.8, -4.5, 4.5, 67, 75, xf=X)
    fr = part(bone, f"seat_frame_{name}", "trim", smooth=False)
    if swings:
        # hung on the gun's column: an arm under the pan, a plate for the feet
        box(fr, -4, 16.2, -2.2, 2.2, 32.4, 35.5, xf=X)
        box(fr, 13.5, 24.0, -9.0, 9.0, 25.9, 26.7, xf=X)
    else:
        box(fr, -4, 9, -6.5, 6.5, 25.5, 35.5, xf=X, bottom=False, top=False)

def door_gun(s):
    """One door's gun and its column, for the left door (s 1) or, turned half round, the right one. The column turns (door_*_yaw) with
    the gunner's seat on it; the gun tilts (door_*_pitch) about a pin at the column's top, right under its grips."""
    tag = "l" if s > 0 else "r"
    yb, pb = f"door_{tag}_yaw", f"door_{tag}_pitch"
    f = (0, s, 0)
    Q = lambda fwd, left, z: (GUN_X - s * left, s * (GUN_Y + fwd), z)      # forward along the gun, to its left, height
    def bx(p, f0, f1, l0, l1, z0, z1): prism(p, [Q(f0, l0, z0), Q(f1, l0, z0), Q(f1, l1, z0), Q(f0, l1, z0)], (0, 0, z1 - z0))
    foot = part("hull", f"pintle_foot_{tag}", "mg")
    lathe(foot, Q(0, 0, 25.4), (0, 0, 1), [(0, 4.6), (0.9, 4.2), (0.9, 2.4)], n=8, cap0=False, cap1=False)
    pp = part(yb, f"pintle_{tag}", "mg")
    lathe(pp, Q(0, 0, 25.4), (0, 0, 1), [(0, 1.8), (24.6, 1.7), (24.8, 2.5), (26.4, 2.5)], n=8, cap0=False)
    yo = part(yb, f"pintle_yoke_{tag}", "mg", smooth=False)
    for k in (1, -1): bx(yo, -1.5, 1.5, k * 2.3 - 0.4, k * 2.3 + 0.4, 51.6, 55.4)
    bx(yo, -1.5, 1.5, -2.7, 2.7, 50.9, 51.7)
    cr = part(pb, f"cradle_{tag}", "mg", smooth=False)
    prism(cr, [Q(-1.4, -1.7, 53.0), Q(13.0, -1.7, 53.6), Q(13.0, -1.7, BORE - 2.6), Q(3.4, -1.7, BORE - 2.6), Q(-1.4, -1.7, 55.0)], mul((-s, 0, 0), 3.4))
    rc = part(pb, f"receiver_{tag}", "mg", smooth=False)
    bx(rc, 3.4, 18.5, -2.8, 2.8, BORE - 2.8, BORE + 2.6); bx(rc, 6, 15, -2.3, 2.3, BORE + 2.6, BORE + 3.8)
    V.spade_grips(pb, f"grips_{tag}", Q(3.4, 0, BORE - 0.4), f)
    V.ring_sight(pb, f"ring_sight_{tag}", Q(7.0, 0, BORE + 3.8), f, 7.6, 4.0)
    br = part(pb, f"barrel_{tag}", "mg")
    lathe(br, Q(18.5, 0, BORE), f, [(0, 2.0), (12, 1.9), (12, 1.0), (19.4, 1.0), (19.4, 1.7), (23, 1.7)], n=8)
    am = part(pb, f"ammo_{tag}", "crate", smooth=False)
    bx(am, 5.0, 14.0, 2.9, 8.9, BORE - 5.4, BORE + 1.6)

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
    frame_panes(rings)
    # the inside: walls and roof from the cockpit to the back wall, seen through the doors and the glass; the floor; the back wall
    inner = cabin_rings(-2.4)
    liner = part("hull", "liner", "liner")
    cells(liner, inner, False, lambda ri, i, c: _ri(-40) <= ri < _ri(126) and c[2] > 22 and not door_skip(c) and not glass_cell(ri, i))
    bw = part("hull", "bulkhead", "liner")
    bw["manual"] = True
    bw["bm"].faces.new([bw["bm"].verts.new(q) for q in inner[_ri(-40)]])
    fl = part("hull", "floor", "floor")
    edge = [(x, floor_half(x)) for x in (-40, DOOR_X[0])] + [(x, half_width(x) - 1.8) for x in (DOOR_X[0], 20, DOOR_X[1])] + [(x, floor_half(x)) for x in (DOOR_X[1], 64, 84, 96, 104)]   # in the doorway out to the sill
    prism(fl, [(x, -y, 22.0) for x, y in edge] + [(x, y, 22.0) for x, y in reversed(edge)], (0, 0, 3.5))
    for name, bone, at, face, head in SEATS:
        bucket(name, bone, at, face, head)
    dash = part("hull", "dash", "dash")
    prism(dash, [(108, -20, 34), (99, -20, 38), (97, -20, 50), (102, -20, 55.5), (109, -19, 57)], (0, 40, 0))
    cn = part("hull", "console", "dash")
    prism(cn, [(99, -4, 25.5), (72, -4, 25.5), (74, -4, 36), (97, -4, 42)], (0, 8, 0))
    for s, tag in ((1, "l"), (-1, "r")):
        y = s * 14.5
        st = part("hull", f"stick_{tag}", "mg")
        for q0, q1 in (((88, y, 25.5), (83, y, 38)), ((83, y, 38), (82, y, 46.5))):
            lathe(st, q0, sub3(q1, q0), [(0, 0.7), (math.dist(q0, q1), 0.7)], n=5)
        lathe(st, (82, y, 45.8), (-0.1, 0, 1), [(0, 1.0), (4.4, 1.2), (5.0, 0.8)], n=6)
        co = part("hull", f"collective_{tag}", "mg")
        lathe(co, (60, y + 10.5, 30), (11.8, 0, 18.8), [(0, 0.7), (22.2, 0.7)], n=5)
        lathe(co, (69.6, y + 10.5, 45.3), (0.53, 0, 0.85), [(0, 1.1), (5.4, 1.1)], n=6)
    # the door opening's frame (trim) and the sliding door, slid back over the skin behind the opening, on its rail above
    for s in (1, -1):
        tag = "l" if s > 0 else "r"
        for nm, (x0, x1, z0, z1) in (("top", (DOOR_X[0], DOOR_X[1], 78.0, 81.0)), ("sill", (DOOR_X[0], DOOR_X[1], 23.0, 26.0)),
                                      ("fore", (DOOR_X[0], DOOR_X[0] + 2.8, 23.0, 81.0)), ("aft", (DOOR_X[1] - 2.8, DOOR_X[1], 23.0, 81.0))):
            d = part("hull", f"doorframe_{nm}_{tag}", "trim")
            box(d, x0, x1, -2.0, 1.6, z0, z1, xf=(lambda q, s=s: (q[0], s * (half_width(q[0]) + q[1]), q[2])))
        dp = part("hull", f"sliding_door_{tag}", "door")
        box(dp, -37, -9, -1.0, 1.8, 27, 80, xf=(lambda q, s=s: (q[0], s * (half_width(q[0]) + q[1]), q[2])))
        rl = part("hull", f"door_rail_{tag}", "trim")
        box(rl, -38, 52, -1.0, 2.4, 80.0, 82.0, xf=(lambda q, s=s: (q[0], s * (half_width(q[0]) + q[1]), q[2])))
    for s in (1, -1):
        door_gun(s)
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
        {"name": "door_l_yaw", "parent": "hull", "at": [GUN_X, GUN_Y, PIN_Z]},
        {"name": "door_l_pitch", "parent": "door_l_yaw", "at": [GUN_X, GUN_Y, PIN_Z]},
        {"name": "door_r_yaw", "parent": "hull", "at": [GUN_X, -GUN_Y, PIN_Z]},
        {"name": "door_r_pitch", "parent": "door_r_yaw", "at": [GUN_X, -GUN_Y, PIN_Z]},
    ]
    # the client keeps the first four (the door guns' muzzles, the exhausts): the flash and the smoke come from those
    att = [
        {"name": "door_mg_l", "bone": "door_l_pitch", "at": [GUN_X, GUN_Y + 41.5, BORE]},
        {"name": "door_mg_r", "bone": "door_r_pitch", "at": [GUN_X, -GUN_Y - 41.5, BORE]},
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
    drops += ["rotor__blade0", "hull__glass"]
    only = [o.name for o in objs if o.name.startswith("hull__skid_r_bent") or o.name == "rotor__blade_stub"]
    return {"bones": bones, "attachments": att, "fx": fx_list, "wreck_drops": drops, "wreck_only": only}

def paint_glass(state):
    """64 x 64, added to what is behind it (no light of its own is black): a faint sheen, two bands of sky; 1 cracked, 2 shattered."""
    H = W = 64
    y, x = np.mgrid[0:H, 0:W].astype(np.float32)
    c = np.tile(C(0.045, 0.075, 0.095), (H, W, 1)) * (1.6 - 0.9 * y / H)[..., None]
    u = (x + y * 0.8) % 48
    band = np.maximum(np.clip(1 - np.abs(u - 14) / 5, 0, 1), 0.6 * np.clip(1 - np.abs(u - 25) / 2.5, 0, 1))
    c += band[..., None] * C(0.10, 0.13, 0.15)
    if state:
        rng = np.random.default_rng(5)
        for k in range(3 if state == 1 else 8):
            cx, cy = rng.uniform(6, 58, 2)
            d, a = np.hypot(x - cx, y - cy), np.arctan2(y - cy, x - cx)
            f = np.abs(((a / (2 * np.pi)) * 9 + 0.15 * np.sin(d * 0.9)) % 1.0 - 0.5) * d
            c[((f > 0.5 * d - 0.45) & (d < (9 if state == 1 else 14))) | ((np.abs(d % 4.2 - 2) < 0.4) & (d < 6))] += 0.26
            if state == 2: c[d < 3.2 + 2.0 * np.sin(a * 5)] = 0
    return np.concatenate([np.clip(c, 0, 1), np.ones((H, W, 1), np.float32)], 2)

V.main(sys.modules[__name__], HERE)
for k in (0, 1, 2):
    V.write_png(os.path.join(os.path.abspath(V.opt("--work", os.path.join(HERE, "..", "work"))), f"glass_{k}.png"), paint_glass(k))

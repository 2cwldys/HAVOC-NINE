# HAVOC 9 Strategy mode: the light buggy (st_buggy), modelled and painted by script in Blender, with the vehicles' library
# (../../lib/vehlib.py).
#
#   node ../../run.mjs buggy     (or: blender --background --factory-startup --python-exit-code 1 --python buggy_build.py)
#
# Writes ../source/st_buggy.obj, .mtl and rig.json, and the paints into ../work (see vehlib.py's header for the list).
#
# The design, our own: a fast three-seat apocalyptic raider and scout buggy. An open tube space frame and roll cage, long-travel
# double-wishbone suspension on every corner with coil-over shocks in plain sight, big knobbly tyres, a skid plate under a short
# nose with the radiator behind a bolted-on armour plate, a push bar with a lamp pair, thin armour plates bolted to the cockpit's
# sides, the engine bare at the back with its exhausts out past the spare wheel, jerry cans racked on mesh panels behind the cage,
# a scrap sheet for shade over the driver, a whip antenna with the side's pennant. The gunner stands behind the driver in a ring
# on a stand with a light MG and a small shield; the ring turns all the way round inside the cage.
#
# The crew (two stylised figures, helmet, goggles, scarf, a vest in the side's colour) are parts like any other, in zone "crew"; the
# SMAK build puts each in a bodypart of its own (1 driver, 2 gunner) so the game shows one only when its seat is taken.
import os, sys, math
import numpy as np
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "lib"))
import vehlib as V
from vehlib import part, loft, prism, box, lathe, add, sub, mul, norm, cross, dot, C, smooth

NAME = "st_buggy"
ATLAS = 512

# ============================================================================================ the numbers (GoldSrc units)
HULL_PIVOT = (0.0, 0.0, 30.0)
TURRET_AT = (-35.0, 0.0, 64.0)       # the gunner's ring: its middle, at the top of its stand (yaw)
GUN_AT = (10.0, 0.0, 21.0)           # the MG's trunnion on the ring's cradle, in the ring's space: (-25, 0, 85)
RING_R = 18.4                        # the ring's outer radius
SIGHT = 6.5                          # the ring sight's middle over the feed cover
MUZZLE = (33.0, 0.0, 0.4)            # the MG's muzzle, in the gun's space: 43 ahead of the ring's middle
WHEEL_X = (68.0, -64.0)              # the front and the rear axle
WHEEL_Y = 47.0                       # the tyres' middles (|y|)
WHEEL_R, TYRE_W = 18.0, 14.0
WHEEL_Z = WHEEL_R                    # a knob straight down stands on the ground
TYRE_N = 14                          # the tyre's sides (its knobs alternate)
FLOOR = 17.0                         # the floor pan's top
DECK = 30.0                          # the gunner's deck
MAIN_X = -8.0                        # the main roll hoop
ROOF = 74.5                          # the cage's roof rails (their middle): low enough for the MG to clear them
REAR_X = -90.0                       # the rear hoop
SPARE_AT = (-99.0, 0.0, 50.0)        # the spare wheel's middle, standing behind the rear hoop
EXHAUST_END = (-106.0, 27.5, 35.5)   # the left pipe's mouth (the right's at -y)
DRIVER = (5.0, 16.0, 24.0)           # the driver's seat
T = lambda q: add(q, TURRET_AT)
G = lambda q: add(add(q, GUN_AT), TURRET_AT)
SIDES = ((1, "l"), (-1, "r"))

# ============================================================================================ shape helpers of its own
def sweep(p, pts, r, n=6, cap0=False, cap1=False):
    """A round tube along a polyline, mitred at its bends (each bend's ring lies in the plane halfway between its two pieces)."""
    segs = [norm(sub(pts[i + 1], pts[i])) for i in range(len(pts) - 1)]
    t0 = segs[0]
    h = (0, 0, 1) if abs(t0[2]) < 0.9 else (1, 0, 0)
    u = norm(cross(t0, h)); v = cross(t0, u)
    offs = [add(mul(u, r * math.cos(2 * math.pi * j / n)), mul(v, r * math.sin(2 * math.pi * j / n))) for j in range(n)]
    rings = []
    for i, q in enumerate(pts):
        if i == 0 or i == len(pts) - 1:
            rings.append([add(q, o) for o in offs])
            continue
        t_in, t_out = segs[i - 1], segs[i]
        m = norm(add(t_in, t_out))
        ring = [add(q, add(o, mul(t_in, -dot(o, m) / dot(t_in, m)))) for o in offs]
        rings.append(ring)
        # the next piece's ring: the mitre's points seen across the outgoing piece
        offs = [sub(sub(pt, q), mul(t_out, dot(sub(pt, q), t_out))) for pt in ring]
    loft(p, rings, cap0, cap1)

def tbox(p, x0, x1, y0, y1, z0, z1, **kw):
    """A box given in the ring's space."""
    box(p, x0 + TURRET_AT[0], x1 + TURRET_AT[0], y0, y1, z0 + TURRET_AT[2], z1 + TURRET_AT[2], **kw)

def gbox(p, x0, x1, y0, y1, z0, z1, **kw):
    """A box given in the gun's space."""
    tbox(p, x0 + GUN_AT[0], x1 + GUN_AT[0], y0, y1, z0 + GUN_AT[2], z1 + GUN_AT[2], **kw)

def tube(p, a, b, r, n=6, caps=False):
    sweep(p, [a, b], r, n, caps, caps)

def limb(p, a, b, r0, r1, n=6):
    """A tapered limb from a to b, closed at both ends."""
    d = sub(b, a)
    lathe(p, a, d, [(0, r0), (math.sqrt(dot(d, d)), r1)], n=n)

def ell(c, ry, rx, n=8, phase=0.0):
    """An ellipse ring about the vertical through c: rx along x, ry along y."""
    return [(c[0] + rx * math.cos(phase + 2 * math.pi * k / n), c[1] + ry * math.sin(phase + 2 * math.pi * k / n), c[2]) for k in range(n)]

def slab(p, pts, d):
    """A flat outline (3-D points in one plane) made thick along d."""
    prism(p, pts, d)

def tyre(p, c, axis, knobs=True, n=None):
    """A knobbly off-road tyre about `axis` (its outer side): TYRE_N sides, the knobs alternating high and low around each shoulder,
    the two shoulders staggered (so its outline stays round), the crown between them."""
    N = n or TYRE_N
    a, u, v = V.basis(axis)
    W = TYRE_W
    def ring(t, r_even, r_odd, phase):
        cc = add(c, mul(a, t))
        out = []
        for k in range(N):
            ang = phase + 2 * math.pi * k / N
            r = r_even if k % 2 == 0 else r_odd
            out.append(add(cc, add(mul(u, r * math.cos(ang)), mul(v, r * math.sin(ang)))))
        return out
    ph = math.pi / 2           # vertex 0 straight down (v is -z for a wheel across y)
    R, d = WHEEL_R, (2.3 if knobs else 0.9)
    rings = [ring(-W / 2, 11.3, 11.3, ph), ring(-W / 2 + 2.2, R, R - d, ph), ring(0, R - d * 0.55, R - d * 0.55, ph),
             ring(W / 2 - 2.2, R - d, R, ph), ring(W / 2, 11.3, 11.3, ph)]
    loft(p, rings, cap0=False, cap1=False)

def rim(p, c, axis):
    """A dished steel rim, seen recessed in the tyre's outer side: the beadlock lip sloping in to a flat face (its back plate closes
    the tyre's hole from inside)."""
    lathe(p, add(c, mul(norm(axis), TYRE_W / 2 - 2.4)), axis, [(-2.4, 11.9), (0, 11.9), (-1.7, 8.4), (-1.7, 3.0)], n=8, phase=math.pi / 8)

# ============================================================================================ the frame, the body, the running gear
def frame():
    f = part("hull", "frame_lower", "frame", crease=70)
    for s, _ in SIDES:
        sweep(f, [(96, s * 12, 26), (84, s * 20, 19), (50, s * 27, 16.5), (-48, s * 27, 16.5), (-88, s * 20, 21)], 1.9)
    tube(f, (96, 12, 26), (96, -12, 26), 1.7, n=5)
    tube(f, (-88, 20, 21), (-88, -20, 21), 1.7, n=5)
    for x in (-16, -56):   # the deck's cross members
        tube(f, (x, 27, 16.5), (x, -27, 16.5), 1.5, n=5)
    tube(f, (WHEEL_X[1] - 9, 23, 28), (WHEEL_X[1] - 9, -23, 28), 1.5, n=5)      # the rear wishbones' mounts
    # the cowl hoop (the dash) and the upper nose rails to the push bar's mounts
    c = part("hull", "frame_cowl", "frame", crease=70)
    sweep(c, [(48, 27, 16.5), (47, 28, 40), (45.5, 23.5, 47), (45.5, -23.5, 47), (47, -28, 40), (48, -27, 16.5)], 1.8, n=5)
    for s, _ in SIDES:
        sweep(c, [(45.5, s * 22, 46.5), (90, s * 13, 38.5), (97, s * 12, 31), (96, s * 12, 26)], 1.6, n=5)
    # the main hoop behind the driver, the A-pillars and roof rails, the door bars, the roof's front cross tube
    m = part("hull", "frame_main", "frame", crease=70)
    sweep(m, [(MAIN_X, 30, 16.5), (MAIN_X, 30.5, ROOF - 6), (MAIN_X, 26, ROOF), (MAIN_X, -26, ROOF), (MAIN_X, -30.5, ROOF - 6), (MAIN_X, -30, 16.5)], 1.9)
    tube(m, (MAIN_X, 29.5, 22), (MAIN_X, -29.5, ROOF - 8), 1.4, n=5)                    # its diagonal
    a = part("hull", "frame_cage", "frame", crease=70)
    for s, _ in SIDES:
        sweep(a, [(47, s * 27.5, 41), (24, s * 29, ROOF), (MAIN_X + 1, s * 27.5, ROOF)], 1.7, n=5)
        tube(a, (47, s * 27.8, 33), (MAIN_X, s * 30.2, 33), 1.5, n=5)                    # the door bar
        tube(a, (47, s * 27.5, 20), (MAIN_X, s * 30, 44), 1.3, n=5)                       # its cross brace
    tube(a, (24, 29, ROOF), (24, -29, ROOF), 1.6, n=5)
    # the back stays from the main hoop's shoulders to the rear hoop, low enough for the MG to swing over them
    b = part("hull", "frame_rear", "frame", crease=70)
    for s, _ in SIDES:
        tube(b, (MAIN_X - 1, s * 28, ROOF - 2), (REAR_X + 3, s * 23.5, 42), 1.6, n=5)
    sweep(b, [(REAR_X + 2, 21, 19.5), (REAR_X, 22, 61), (REAR_X, 17.5, 66.5), (REAR_X, -17.5, 66.5), (REAR_X, -22, 61), (REAR_X + 2, -21, 19.5)], 1.8, n=5)
    tube(b, (REAR_X, 21.5, 44), (REAR_X, -21.5, 44), 1.4, n=5)

def body():
    # the floor pan, the skid plate under the nose, the nose (the radiator's housing, its top the bonnet), the radiator grille
    fl = part("hull", "floor", "chassis")
    loft(fl, [[(-86, -24, 13.5), (-86, 24, 13.5), (-86, 24, FLOOR), (-86, -24, FLOOR)], [(48, -26, 13.5), (48, 26, 13.5), (48, 26, FLOOR), (48, -26, FLOOR)]])
    sk = part("hull", "skid_plate", "scrap")
    loft(sk, [[(40, -24, 11.5), (40, 24, 11.5), (40, 24, 14.2), (40, -24, 14.2)], [(78, -20, 13.0), (78, 20, 13.0), (78, 20, 15.6), (78, -20, 15.6)],
              [(98, -13, 22.5), (98, 13, 22.5), (98, 13, 25), (98, -13, 25)]])
    nose = part("hull", "nose", "body")
    sec = lambda x, w, zb, zt: [(x, -w, zb), (x, w, zb), (x, w, zt - 3), (x, w - 3.5, zt), (x, -w + 3.5, zt), (x, -w, zt - 3)]
    loft(nose, [sec(45, 22.5, 18, 47.5), sec(72, 19, 18, 43.5), sec(89, 14, 21, 38.5)])
    gr = part("hull", "radiator", "grille")
    box(gr, 88.6, 90.2, -11, 11, 23.5, 38.0)
    # the armour plate bolted over the nose (thin: it tears), leaning back over the radiator
    np_ = part("hull", "skirt_nose", "skirt")
    slab(np_, [(96.0, -17, 22.5), (96.0, 17, 22.5), (91.5, 15.5, 33), (91.5, -15.5, 33)], mul(norm((10.5, 0, 4.5)), 1.3))
    np2 = part("hull", "skirt_nose_top", "skirt")
    slab(np2, [(88, -13, 39.1), (88, 13, 39.1), (70, 17, 44.4), (70, -17, 44.4)], mul(norm((0.294, 0, 1.0)), 1.2))
    # the dash across the cowl hoop, the steering column and wheel
    da = part("hull", "dash", "body")
    box(da, 43, 45.4, -23, 23, 33, 46)
    st = part("hull", "steering", "mg", crease=70)
    wheel_c = (25.0, DRIVER[1], 47.5)
    wn = norm((-0.74, 0, 0.67))
    tube(st, (44, DRIVER[1], 40.5), add(wheel_c, mul(wn, -1.0)), 1.1, n=5)
    lathe(st, add(wheel_c, mul(wn, -0.6)), wn, [(0, 7.4), (1.2, 7.4), (1.2, 5.9)], n=8, phase=math.pi / 8, cap0=False, cap1=False)
    tube(st, add(wheel_c, (0, -6.2, 0)), add(wheel_c, (0, 6.2, 0)), 0.8, n=4)
    # the two bucket seats (canvas on a steel shell), the driver's and the passenger's; between them an ammo crate and a radio on it
    for side, nm in ((1, "seat"), (-1, "seat_passenger")):
        se = part("hull", nm, "seat")
        y0, y1 = side * DRIVER[1] - 8.5, side * DRIVER[1] + 8.5
        box(se, -7, 13, y0, y1, 18.5, 24.5)
        box(se, -7, -1.5, y0, y1, 24, 57, xf=lambda q: (q[0] - (q[2] - 24) * 0.16, q[1], q[2]))
        for yy in (y0 - 1.2, y1 + 1.2):
            box(se, -6, 9, yy - 1.2, yy + 1.2, 22, 30)
    cr = part("hull", "ammo_crate", "crate")
    box(cr, 12, 31, -4.6, 4.6, FLOOR, 27)
    ra = part("hull", "radio", "radio")
    box(ra, 15, 26, -4, 4, 27, 35.5)
    # the gunner's deck: a locker under a tread plate; the ring's stand on it
    dk = part("hull", "deck", "box")
    box(dk, -56, -14, -22, 22, FLOOR, DECK)
    # sun shade: a scrap sheet hung under the driver's half of the roof, out of the MG's way
    rf = part("hull", "roof_sheet", "scrap")
    slab(rf, [(MAIN_X + 1, 6, ROOF - 4.3), (23, 6, ROOF - 4.3), (23, 28.5, ROOF - 4.3), (MAIN_X + 1, 28.5, ROOF - 4.3)], (0, 0, 0.7))
    # the side armour plates on the door bars (thin: they tear), the mesh panels behind them, the jerry cans racked on those
    for s, tag in SIDES:
        sp = part("hull", f"skirt_side_{tag}", "skirt")
        yo = lambda z: s * (31.6 + (z - 22) * 0.05)
        outline = [(-6, 21), (40, 21), (46.5, 33), (43, 44.5), (-6, 44.5)]
        slab(sp, [(x, yo(z), z) for x, z in outline], (0, s * 1.0, 0))
        me = part("hull", f"mesh_{tag}", "mesh")
        slab(me, [(-13, s * 29.6, 21), (-52, s * 29.6, 21), (-52, s * 29.6, 50), (-13, s * 29.6, 54)], (0, s * 0.6, 0))
        for k, (x0, x1) in enumerate(((-29, -16), (-44, -31))):
            jc = part("hull", f"jerrycan_{tag}{k}", "drum")
            y0, y1 = sorted((s * 31.0, s * 37.2))
            box(jc, x0, x1, y0, y1, 23, 42.5)
    # the push bar and its lamp pair, the rear lamps, a tow hitch
    pb = part("hull", "push_bar", "bar", crease=70)
    sweep(pb, [(95, 17, 21), (101, 17, 25), (103.5, 17, 42.5), (103.5, -17, 42.5), (101, -17, 25), (95, -17, 21)], 1.9)
    tube(pb, (100.6, 17, 28), (100.6, -17, 28), 1.6, n=5)
    for s, _ in SIDES:
        tube(pb, (98.5, s * 6.5, 23.5), (103.3, s * 6.5, 42), 1.4, n=5)
        tube(pb, (103.5, s * 12, 42.5), (103.5, s * 12, 46), 1.0, n=3)
    for s, tag in SIDES:
        lp = part("hull", f"lamp_{tag}", "lamp")
        lathe(lp, (100.5, s * 12, 49.5), (1, 0, 0), [(0, 4.3), (5.0, 4.3), (5.6, 3.7)], n=6, phase=math.pi / 6)
        rl = part("hull", f"lamp_rear_{tag}", "lamp")
        box(rl, REAR_X - 3.2, REAR_X - 1.4, s * 17.5 - 2.2, s * 17.5 + 2.2, 58, 62.5)
    th = part("hull", "hitch", "exhaust")
    box(th, -100, -92, -2.5, 2.5, 19.5, 24)
    # the whip antenna on the rear hoop, the side's pennant near its tip
    aw = part("hull", "antenna_whip", "antenna", smooth=False)
    lathe(aw, (REAR_X, -20, 66.5), (-0.08, -0.03, 1), [(0, 0.7), (54, 0.26)], n=3)
    fg = part("hull", "flag", "flag", smooth=False)
    slab(fg, [(REAR_X - 3.6, -21.1, 116.2), (REAR_X - 3.0, -21.0, 106.5), (REAR_X - 18.5, -21.6, 110.6)], (0, 0.45, 0))

def engine():
    # the bare engine at the back: its block, two finned cylinder banks in a vee, the air filter drum, a pulley, the headers into
    # two silencers and pipes out past the spare wheel
    bl = part("hull", "engine_block", "engine")
    box(bl, -84, -58, -12.5, 12.5, 21, 41)
    for s, tag in SIDES:
        bk = part("hull", f"engine_bank_{tag}", "engine")
        a = math.radians(32) * s
        def xf(q, a=a, s=s):
            y, z = q[1], q[2]
            return (q[0], s * 3.5 + y * math.cos(a) - z * math.sin(a), 38 + y * math.sin(a) + z * math.cos(a))
        box(bk, -82, -60, -5.5, 5.5, 0, 13, xf=xf)
    fi = part("hull", "engine_filter", "engine")
    lathe(fi, (-71, 0, 51.5), (0, 0, 1), [(0, 7.6), (6.5, 7.6), (7.3, 5.0)], n=8)
    pu = part("hull", "engine_pulley", "mg")
    lathe(pu, (-58.2, 0, 30), (1, 0, 0), [(0, 5.2), (2.4, 5.2)], n=8)
    for s, tag in SIDES:
        ex = part("hull", f"exhaust_{tag}", "exhaust", crease=70)
        sweep(ex, [(-66, s * 14, 46), (-69, s * 22, 40), (-80, s * 27.5, 32), (EXHAUST_END[0] + 4, s * 27.5, 32.5), (EXHAUST_END[0], s * EXHAUST_END[1], EXHAUST_END[2])], 1.6, n=5)
        mu = part("hull", f"silencer_{tag}", "exhaust")
        lathe(mu, (-84, s * 27.5, 32.1), (-1, 0, 0), [(0, 3.4), (13, 3.4), (14.2, 1.8)], n=6)

def spare():
    sp = part("hull", "spare_tyre", "spare")
    tyre(sp, SPARE_AT, (-1, 0, 0), knobs=False, n=12)
    sr = part("hull", "spare_rim", "hub")
    rim(sr, SPARE_AT, (-1, 0, 0))
    br = part("hull", "spare_bracket", "exhaust")
    box(br, REAR_X - 4, REAR_X - 1, -2, 2, 44, 52)

def suspension():
    """Double wishbones and a coil-over shock at each corner. Their inner ends hang from the body (hull); their outer ends, and the
    shocks' lower halves, from the root (rig corner_bones), so they swing and the springs work when the body moves on them."""
    for s, tag in SIDES:
        for k, x in enumerate(WHEEL_X):
            name = f"{tag}{k + 1}"
            ua = part("hull", f"susp_arm_upper_{name}", "frame", crease=70)
            tube(ua, (x - 7, s * 21.5, 28), (x, s * 37, 25.5), 1.15, n=4)
            tube(ua, (x + 7, s * 21.5, 28), (x, s * 37, 25.5), 1.15, n=4)
            la = part("hull", f"susp_arm_lower_{name}", "frame", crease=70)
            tube(la, (x - 9, s * 22, 14.5), (x, s * 37, 11.2), 1.3, n=4)
            tube(la, (x + 9, s * 22, 14.5), (x, s * 37, 11.2), 1.3, n=4)
            kn = part("hull", f"susp_knuckle_{name}", "exhaust")
            box(kn, x - 2.2, x + 2.2, s * 36.0 - 1.6, s * 36.0 + 1.6, 9.5, 27.5)
            # the coil-over: from its top mount on the body down to the lower wishbone near the wheel
            top = (x + (2 if k == 0 else 3), s * (19.5 if k == 0 else 25.0), 42.0 if k == 0 else 52.0)
            bot = (x + 2.5, s * 34.0, 13.0)
            ax = sub(top, bot); L = math.sqrt(dot(ax, ax)); ax = norm(ax)
            sh = part("hull", f"susp_shaft_{name}", "shaft", crease=70)
            lathe(sh, bot, ax, [(0, 1.1), (L * 0.6, 1.1)], n=4, cap0=False, cap1=False)
            bd = part("hull", f"susp_body_{name}", "mg", crease=70)
            lathe(bd, add(bot, mul(ax, L * 0.45)), ax, [(0, 2.0), (L * 0.55, 2.0)], n=5, cap0=True, cap1=False)
            co = part("hull", f"susp_coil_{name}", "coil", crease=70)
            lathe(co, add(bot, mul(ax, L * 0.2)), ax, [(0, 3.1), (L * 0.66, 3.1)], n=6, cap0=False, cap1=False)

def wheels():
    for s, tag in SIDES:
        for k, x in enumerate(WHEEL_X):
            bone = f"wheel_{tag}{k + 1}"
            ty = part(bone, "tyre", "tyre")
            tyre(ty, (x, s * WHEEL_Y, WHEEL_Z), (0, s, 0))
            hb = part(bone, "rim", "hub")
            rim(hb, (x, s * WHEEL_Y, WHEEL_Z), (0, s, 0))

def ring():
    # the stand (on the body): a fixed lower ring on four legs from the deck; the ring itself turns on it
    sd = part("hull", "ring_stand", "frame", crease=70)
    lathe(sd, T((0, 0, -3.2)), (0, 0, 1), [(0, RING_R - 0.2), (2.6, RING_R - 0.2), (2.6, RING_R - 1.8)], n=10, cap0=False, cap1=False)
    for k in range(4):
        a = math.radians(45 + 90 * k)
        top = T((RING_R * 0.93 * math.cos(a), RING_R * 0.93 * math.sin(a), -3))
        tube(sd, (top[0] + 2 * math.cos(a), top[1] + 2 * math.sin(a), DECK), top, 1.3, n=4)
    rg = part("turret", "ring", "collar", crease=60)
    lathe(rg, T((0, 0, -0.6)), (0, 0, 1), [(0, RING_R), (2.6, RING_R), (2.6, RING_R - 1.6), (0, RING_R - 1.6)], n=10, cap0=False, cap1=False)
    # the cradle: a post rising from the ring's front to the MG's trunnion, a yoke under the gun
    po = part("turret", "cradle", "mg", crease=70)
    sweep(po, [T((RING_R - 0.8, 0, 1.8)), T((RING_R - 2.5, 0, 9)), T((GUN_AT[0] + 1.5, 0, GUN_AT[2] - 5.5))], 1.6, n=6)
    gbox(po, -3, 3, -3.4, 3.4, -6, -2.6)
    # the shield: a lower plate and two wings, the MG's slot open between them
    sh = part("turret", "shield", "turret")
    xs = RING_R + 1.2
    lean = lambda z: -(z - 2) * 0.1
    lower = [(-11.5, 2.0), (11.5, 2.0), (11.5, 16.0), (-11.5, 16.0)]
    slab(sh, [T((xs + lean(z) - abs(y) * 0.22, y, z)) for y, z in lower], (1.4, 0, 0))
    for s in (1, -1):
        wing = [(s * 3.4, 15.5), (s * 11.5, 15.5), (s * 11.0, 28.5), (s * 5.5, 31.0), (s * 3.4, 29.5)]
        slab(sh, [T((xs + lean(z) - abs(y) * 0.22, y, z)) for y, z in wing], (1.4, 0, 0))

def gun():
    """A belt-fed light MG (a general-purpose gun): receiver with spade grips at the back, a perforated jacket, the barrel with a
    flash hider, the ammo box on its left, a sight. All on the gun bone (the trunnion)."""
    rc = part("gun", "receiver", "mg")
    gbox(rc, -1.9, 13, -2.3, 2.3, -2.6, 2.6)            # (forward on its trunnion: the gunner has room behind it)
    gbox(rc, 2, 10, -1.9, 1.9, 2.6, 4.2)                 # the feed cover
    for s in (1, -1):                                    # the spade grips
        gbox(rc, -4.3, -2.8, s * 3.0 - 0.75, s * 3.0 + 0.75, -3.2, 2.8)
        gbox(rc, -3.6, -1.8, s * 3.0 - 0.5, s * 3.0 + 0.5, -0.7, 0.7)
    gbox(rc, -2.4, -1.8, -3.6, 3.6, -0.8, 0.8)
    br = part("gun", "barrel", "mg", crease=70)
    lathe(br, G((13, 0, 0.4)), (1, 0, 0), [(0, 2.0), (9, 2.0), (9, 1.1), (MUZZLE[0] - 15, 1.1), (MUZZLE[0] - 15, 1.55), (MUZZLE[0] - 13, 1.55)], n=6)
    am = part("gun", "ammo_box", "box")
    gbox(am, -6, 3, 2.3, 8.6, -8.5, -0.8)
    V.ring_sight("gun", "sight", G((3.5, 0, 4.2)), (1, 0, 0), SIGHT)

# ============================================================================================ the crew (zone "crew")
def figure_torso(p, waist, chest, shoulder, top):
    """A torso: four rings (centre, half width across, half depth), each an octagon."""
    loft(p, [ell(c, ry, rx, 8, math.pi / 8) for c, ry, rx in (waist, chest, shoulder, top)])

def head(c, bone, who):
    """A head (zone crew, by name: head) with a helmet and goggles; c: the head's lowest middle point."""
    hd = part(bone, f"crew_{who}_head", "crew")
    lathe(hd, c, (0, 0, 1), [(0, 2.0), (1.6, 4.0), (4.4, 4.6), (8.4, 4.0)], n=8, phase=math.pi / 8)
    hm = part(bone, f"crew_{who}_helmet", "crew", crease=50)
    hc = add(c, (-0.3, 0, 7.3))
    lathe(hm, hc, (0, 0, 1), [(0, 5.9), (0.9, 5.2), (3.6, 5.0), (6.0, 3.0), (7.0, 0.6)], n=8, phase=math.pi / 8)
    gg = part(bone, f"crew_{who}_goggles", "crew")
    lathe(gg, add(c, (0, 0, 5.0)), (0, 0, 1), [(0, 4.75), (2.4, 4.75)], n=8, phase=math.pi / 8, cap0=False, cap1=False)

def driver():
    b, y = "hull", DRIVER[1]
    who = "driver"
    pv = part(b, f"crew_{who}_pelvis", "crew")
    box(pv, -5, 7, y - 6.8, y + 6.8, 23.6, 31.5)
    for s in (1, -1):
        lg = part(b, f"crew_{who}_leg_{'l' if s > 0 else 'r'}", "crew")
        limb(lg, (3, y + s * 4.3, 28.2), (23, y + s * 5.0, 32.2), 3.4, 2.9)
        limb(lg, (23, y + s * 5.0, 32.2), (31, y + s * 5.0, 20.5), 2.7, 2.2)
        bt = part(b, f"crew_{who}_boot_{'l' if s > 0 else 'r'}", "crew")
        box(bt, 28.4, 37.5, y + s * 5.0 - 2.3, y + s * 5.0 + 2.3, FLOOR - 0.2, 21.5)
    to = part(b, f"crew_{who}_torso", "crew")
    figure_torso(to, ((0.5, y, 31), 6.3, 4.6), ((-1, y, 44), 7.9, 5.3), ((-1.4, y, 52.5), 8.9, 4.7), ((-0.8, y, 54.6), 5.0, 3.6))
    ve = part(b, f"crew_{who}_vest", "crew")
    loft(ve, [ell((0.0, y, 35.5), 7.3, 5.4, 8, math.pi / 8), ell((-1.2, y, 50.0), 9.1, 6.0, 8, math.pi / 8)])
    box(ve, 4.6, 6.8, y - 5.4, y + 5.4, 37, 42.5)                   # pouches
    nk = part(b, f"crew_{who}_neck", "crew")
    limb(nk, (-0.6, y, 54), (0.6, y, 57.8), 2.4, 2.2)
    head((1.4, y, 55.4), b, who)
    for s in (1, -1):
        ar = part(b, f"crew_{who}_arm_{'l' if s > 0 else 'r'}", "crew")
        limb(ar, (-1.4, y + s * 8.6, 51), (9.5, y + s * 10.8, 41.5), 2.7, 2.3)
        limb(ar, (9.5, y + s * 10.8, 41.5), (23.2, y + s * 6.4, 47.6), 2.2, 1.8)
        hn = part(b, f"crew_{who}_hand_{'l' if s > 0 else 'r'}", "crew")
        box(hn, 22.6, 26.0, y + s * 6.4 - 1.6, y + s * 6.4 + 1.6, 46.0, 49.6)

def gunner():
    b, who = "turret", "gunner"
    X = -44.5        # where he stands
    pv = part(b, f"crew_{who}_pelvis", "crew")
    box(pv, X - 4.5, X + 3.5, -8.4, 8.4, 60, 67.5)
    for s in (1, -1):
        lg = part(b, f"crew_{who}_leg_{'l' if s > 0 else 'r'}", "crew")
        limb(lg, (X, s * 5.0, 63), (X + 3.2, s * 5.4, 47.5), 3.4, 2.9)
        limb(lg, (X + 3.2, s * 5.4, 47.5), (X + 0.5, s * 5.0, 33.4), 2.7, 2.3)
        bt = part(b, f"crew_{who}_boot_{'l' if s > 0 else 'r'}", "crew")
        box(bt, X - 3.0, X + 6.0, s * 5.0 - 2.3, s * 5.0 + 2.3, DECK, 34.5)
    to = part(b, f"crew_{who}_torso", "crew")
    figure_torso(to, ((X, 0, 66), 6.8, 4.6), ((X + 1.6, 0, 79), 8.4, 5.4), ((X + 2.6, 0, 86.5), 9.3, 4.8), ((X + 3.2, 0, 88.6), 5.0, 3.6))
    ve = part(b, f"crew_{who}_vest", "crew")
    loft(ve, [ell((X + 0.6, 0, 70), 7.8, 5.5, 8, math.pi / 8), ell((X + 2.2, 0, 84.2), 9.6, 6.1, 8, math.pi / 8)])
    box(ve, X + 6.3, X + 8.4, -5.6, 5.6, 72, 77.5)
    nk = part(b, f"crew_{who}_neck", "crew")
    limb(nk, (X + 3.2, 0, 88), (X + 4.6, 0, 91.6), 2.4, 2.2)
    head((X + 5.4, 0, 89.2), b, who)
    for s in (1, -1):
        tag = "l" if s > 0 else "r"
        ar = part(b, f"crew_{who}_arm_{tag}", "crew")
        limb(ar, (X + 2.6, s * 9.0, 85), (X + 4.0, s * 11.6, 76.5), 2.8, 2.4)
        fa = part(b, f"crew_{who}_forearm_{tag}", "crew")
        limb(fa, (X + 4.0, s * 11.6, 76.5), (X + 13.4, s * 4.1, 83.8), 2.3, 1.9)
        hn = part("gun", f"crew_{who}_hand_{tag}", "crew")
        box(hn, X + 13.0, X + 16.6, s * 3.6 - 1.7, s * 3.6 + 1.7, 82.4, 86.6)

def fallen():
    """The wreck's own: the front right wheel, torn off, lying on the ground beside it. It hangs from that wheel's bone (free in the
    wreck, its own wheel gone), so each of the wreck's poses can put it on the ground where it likes (build/buggy.mjs)."""
    c = (104.0, -76.0, TYRE_W / 2)
    ty = part("wheel_r1", "fallen_tyre", "spare")
    tyre(ty, c, (0.08, 0.05, 1))
    rm = part("wheel_r1", "fallen_rim", "hub")
    rim(rm, c, (0.08, 0.05, 1))

# ============================================================================================ what vehlib.main asks of a vehicle
NUMBERS = {"neutral": "44", "msr": "1-31", "ins": "2-58"}
SOOT = [((EXHAUST_END[0], EXHAUST_END[1], EXHAUST_END[2]), 13, 0.9), ((EXHAUST_END[0], -EXHAUST_END[1], EXHAUST_END[2]), 13, 0.9),
        ((-71, 0, 58), 14, 0.35)]
TORN = ("skirt",)
IMPACT_SEED = 4413
IMPACT_ZONES = ("body", "skirt", "frame", "box", "turret", "engine", "bar")
WRECK_PAINTS = True
TRACK = None

def build():
    frame(); body(); engine(); spare(); suspension(); wheels(); ring(); gun(); driver(); gunner(); fallen()
    return {}

def _wheel_coords(pc, sel):
    """For each texel of `sel`: its distance from its object's axis and its angle round it (the axis: the object's thinnest way)."""
    lo, hi = pc.s.lo[sel], pc.s.hi[sel]
    c = (lo + hi) / 2
    ax = np.argmin(hi - lo, 1)
    q = pc.p[sel] - c
    i0 = np.where(ax == 0, 1, 0); i1 = np.where(ax == 2, 1, 2)
    a = q[np.arange(len(q)), i0]; b = q[np.arange(len(q)), i1]
    along = q[np.arange(len(q)), ax]
    nax = np.abs(pc.n[sel][np.arange(len(q)), ax])
    return np.sqrt(a * a + b * b), np.arctan2(b, a), along, nax, (hi - lo).max(1) / 2

def markings(pc):
    p, n, zone, name = pc.p, pc.n, pc.zone, pc.s.name
    side, top = pc.side, pc.top
    look = pc.look
    has = lambda key: np.char.find(name, key) >= 0
    # ---- team colour: the side plates, the nose plates, the bonnet's top, the gun shield's lower plate, the pennant; badges on the
    # bonnet, the nose plate and the shield; the unit number stencilled on the side plates and the lower nose plate
    pan = np.zeros(pc.cnt, bool)
    pan |= (zone == "skirt") & (side | (n[:, 0] > 0.3) | (n[:, 2] > 0.5))
    pan |= (zone == "body") & has("nose") & top
    pan |= (zone == "turret") & (n[:, 0] > 0.5) & (p[:, 2] < T((0, 0, 16))[2]) & (p[:, 2] > T((0, 0, 3.5))[2])
    pan |= zone == "flag"
    pc.panel(pan)
    for s in (1, -1):
        f = (zone == "skirt") & has("side") & (n[:, 1] * s > 0.55)
        pc.text(f, -s * (p[:, 0] - 21.0), p[:, 2] - 30.5, 11.0)
    pc.badge((zone == "body") & has("nose") & top, -p[:, 1], p[:, 0] - 58, 10.5)
    pc.badge((zone == "turret") & (n[:, 0] > 0.5), -p[:, 1], p[:, 2] - T((0, 0, 9.6))[2], 5.8)
    nose = (zone == "skirt") & has("skirt_nose") & ~has("top") & (n[:, 0] > 0.5)
    pc.text(nose, -p[:, 1], p[:, 2] - 30.5, 6.0)
    pc.badge((zone == "skirt") & has("nose_top") & (n[:, 2] > 0.5), -p[:, 1], p[:, 0] - 77.5, 6.0)
    # bolts round the armour plates' edges
    bolt = (zone == "skirt") & ((pc.ed == 2) | (pc.ed == 3)) & (np.abs(((p[:, 0] + p[:, 1] + p[:, 2]) / 7.0) % 1.0 - 0.5) < 0.07)
    pc.col[bolt] = C(0.55, 0.53, 0.48)
    # ---- hazard stripes: the push bar's top, the rear hoop's top bar, the ring stand's ring
    pc.stripes((zone == "bar") & (p[:, 2] > 39), p[:, 1] + p[:, 2], 4.0)
    pc.stripes((zone == "frame") & (p[:, 0] < REAR_X + 3) & (p[:, 2] > 63), p[:, 1], 4.0)
    pc.stripes((zone == "frame") & has("ring_stand") & (p[:, 2] > 58), np.arctan2(p[:, 1], p[:, 0] - TURRET_AT[0]) * 9, 1.0)
    # ---- the radiator's fins, the mesh panels, the deck's tread plate, the seat, the radio, the engine, the coil springs, rear lamps
    g = zone == "grille"
    pc.col[g & ((p[:, 2] / 1.6) % 1.0 < 0.45)] = C(0.20, 0.19, 0.17)
    me = zone == "mesh"
    pc.col[me] = C(0.07, 0.07, 0.065)
    wire = me & (((p[:, 0] / 5.5) % 1.0 < 0.34) | ((p[:, 2] / 5.5) % 1.0 < 0.34))
    pc.col[wire] = C(0.36, 0.35, 0.33)
    pc.col[me & (pc.ed <= 2)] = C(0.25, 0.24, 0.22)
    dk = (zone == "box") & has("deck") & top
    tread = (np.abs(((p[:, 0] + p[:, 1]) / 3.0) % 1.0 - 0.5) < 0.12) & (np.abs(((p[:, 0] - p[:, 1]) / 3.0) % 2.0 - 1.0) < 0.5)
    pc.col[dk] = C(0.30, 0.29, 0.27)
    pc.col[dk & tread] = C(0.45, 0.44, 0.41)
    se = zone == "seat"
    pc.col[se] = C(0.12, 0.10, 0.085)
    strap = se & (np.abs(np.abs(np.abs(p[:, 1]) - DRIVER[1]) - 4.5) < 1.1) & (p[:, 2] > 26)
    pc.col[strap] = mix1(C(0.62, 0.48, 0.16), look["panel"], 0.25)
    rd = zone == "radio"
    pc.col[rd] = C(0.20, 0.22, 0.17)
    knob = rd & (n[:, 1] < -0.5) & (np.abs(((p[:, 0] - 15) / 3.0) % 1.0 - 0.5) < 0.17) & (np.abs(p[:, 2] - 31.5) < 1.0)
    pc.col[knob] = C(0.05, 0.05, 0.05)
    en = zone == "engine"
    pc.col[en] = C(0.17, 0.165, 0.16)
    banks = en & has("bank")
    pc.col[banks] = C(0.43, 0.42, 0.39)
    pc.col[banks & ((p[:, 0] / 1.8) % 1.0 < 0.42)] = C(0.13, 0.12, 0.11)
    pc.col[en & has("filter")] = C(0.46, 0.13, 0.08)
    pc.col[en & has("filter") & (n[:, 2] > 0.7)] = C(0.35, 0.34, 0.31)
    co = zone == "coil"
    pc.col[co] = C(0.74, 0.27, 0.07)
    pc.col[co & ((p[:, 2] / 1.9) % 1.0 < 0.28)] = C(0.12, 0.06, 0.03)
    pc.col[zone == "shaft"] = C(0.62, 0.62, 0.60)
    pc.col[(zone == "lamp") & (n[:, 0] < -0.6)] = C(0.62, 0.08, 0.05)
    can = zone == "drum"
    pc.col[can & (n[:, 2] > 0.8) & (np.abs(p[:, 0] - (pc.s.lo[:, 0] + pc.s.hi[:, 0]) / 2) < 3.5)] *= 0.45      # the handle's recess
    pc.col[can & (np.abs(n[:, 1]) > 0.8) & (np.abs(np.abs(p[:, 0] - (pc.s.lo[:, 0] + pc.s.hi[:, 0]) / 2) - np.abs(p[:, 2] - 32.75) * 0.55) < 0.6)] *= 0.6   # the X
    # ---- the rims' beadlock rings and bolts, the spare (and the fallen wheel's) tyre
    hb = zone == "hub"
    if hb.any():
        r, ang, along, nax, rad = _wheel_coords(pc, hb)
        cc = np.tile(C(0.40, 0.385, 0.35), (int(hb.sum()), 1)) * (0.9 + 0.2 * V.fbm(p[hb], 1 / 3.0, 211, 2)[:, None])
        face = nax > 0.6
        lip = r > 8.9
        cc[lip] = C(0.24, 0.23, 0.21)
        bolt = lip & (np.abs(r - 10.4) < 0.8) & (np.abs(((ang / (2 * np.pi) * 10) % 1.0) - 0.5) < 0.12)
        cc[bolt] = C(0.40, 0.39, 0.36)
        cc[face & (r < 3.2)] = C(0.12, 0.115, 0.11)
        nut = face & (np.abs(r - 4.6) < 0.7) & (np.abs(((ang / (2 * np.pi) * 6) % 1.0) - 0.5) < 0.14)
        cc[nut] = C(0.30, 0.29, 0.27)
        pc.col[hb] = cc
    sp = zone == "spare"
    if sp.any():
        r, ang, along, nax, rad = _wheel_coords(pc, sp)
        cc = np.tile(V.RUBBER, (int(sp.sum()), 1))
        face = nax < 0.5
        groove = face & ((((ang / (2 * np.pi)) * 28 + (np.abs(along) > 3) * 0.5) % 1.0) < 0.3)
        cc[groove] = V.RUBBER * 0.45
        cc[~face & (np.abs(r - 15.0) < 0.7)] = V.RUBBER * 1.8
        pc.col[sp] = cc
    # ---- the crew: fatigues in the side's camouflage colour, a vest in its panel colour, helmet, goggles, scarf, gloves, boots
    crew = zone == "crew"
    if crew.any():
        fat = {"neutral": C(0.31, 0.30, 0.22), "msr": C(0.21, 0.24, 0.28), "ins": C(0.34, 0.26, 0.19)}[look["team"] or "neutral"]
        pc.col[crew] = fat * (0.92 + 0.16 * V.fbm(p, 1 / 3.0, 201, 2)[crew, None])
        vest = crew & has("vest")
        pc.col[vest] = look["panel"] * (0.85 + 0.2 * V.fbm(p, 1 / 2.0, 203, 2)[vest, None])
        pc.col[vest & (pc.ed <= 1)] *= 0.7
        helm = crew & has("helmet")
        pc.col[helm] = look["base"] * 0.85
        pc.col[helm & (np.abs(p[:, 2] - (pc.s.lo[:, 2] + 1.6)) < 0.8)] = look["panel"] * 0.9
        gog = crew & has("goggles")
        pc.col[gog] = C(0.09, 0.08, 0.07)
        lens = gog & (n[:, 0] > 0.55) & (np.abs(np.abs(p[:, 1] - (pc.s.lo[:, 1] + pc.s.hi[:, 1]) / 2) - 2.0) < 1.6)
        pc.col[lens] = C(0.55, 0.40, 0.16)
        pc.col[lens & (p[:, 2] > (pc.s.lo[:, 2] + pc.s.hi[:, 2]) / 2 + 0.4)] = C(0.85, 0.70, 0.35)
        hd = crew & has("head")
        rel = (p[:, 2] - pc.s.lo[:, 2]) / np.maximum(pc.s.hi[:, 2] - pc.s.lo[:, 2], 1e-3)
        pc.col[hd] = C(0.52, 0.38, 0.29)
        scarf = hd & (rel < 0.47)
        pc.col[scarf] = fat * 0.7 + C(0.05, 0.04, 0.03)
        pc.col[crew & has("neck")] = fat * 0.7 + C(0.05, 0.04, 0.03)
        pc.col[crew & has("hand")] = C(0.10, 0.09, 0.08)
        pc.col[crew & has("boot")] = C(0.16, 0.12, 0.09)
        belt = crew & has("pelvis") & (np.abs(p[:, 2] - (pc.s.hi[:, 2] - 1.6)) < 1.0)
        pc.col[belt] = C(0.15, 0.13, 0.10)

def mix1(a, b, t):
    return a * (1 - t) + b * t

def rig(objs, info):
    tw = lambda q: [round(v, 3) for v in T(q)]
    gw = lambda q: [round(v, 3) for v in G(q)]
    bones = [
        {"name": "root", "parent": None, "at": [0, 0, 0]},
        {"name": "hull", "parent": "root", "at": list(HULL_PIVOT)},
        {"name": "turret", "parent": "hull", "at": list(TURRET_AT)},
        {"name": "gun", "parent": "turret", "at": gw((0, 0, 0))},
    ] + [{"name": f"wheel_{tag}{k + 1}", "parent": "root", "at": [x, s * WHEEL_Y, WHEEL_Z]}
         for s, tag in SIDES for k, x in enumerate(WHEEL_X)]
    att = [
        {"name": "mg_muzzle", "bone": "gun", "at": gw(MUZZLE)},
        {"name": "exhaust", "bone": "hull", "at": [EXHAUST_END[0] - 1, EXHAUST_END[1], EXHAUST_END[2] + 0.5]},
        {"name": "gunner_eye", "bone": "gun", "at": [-34.0, 0.0, 96.0]},
        {"name": "driver_eye", "bone": "hull", "at": [8.0, DRIVER[1], 62.0]},
        {"name": "driver_seat", "bone": "hull", "at": list(DRIVER)},
        {"name": "gunner_seat", "bone": "hull", "at": [-44.0, 0.0, DECK]},
        {"name": "fx_engine", "bone": "hull", "at": [-71.0, 0.0, 60.0]},
        {"name": "fx_nose", "bone": "hull", "at": [92.0, 0.0, 38.0]},
    ]
    fx = [
        ("engine", "hull", [-71, 0, 60], [0, 0, 1], "smoke"),
        ("exhaust", "hull", [EXHAUST_END[0] - 1, EXHAUST_END[1], EXHAUST_END[2] + 0.5], [-1, 0, 0.3], "smoke"),
        ("radiator", "hull", [92, 0, 38], [1, 0, 0.4], "smoke"),
        ("nose_plate", "hull", [94, 8, 30], [1, 0, 0.5], "sparks"),
        ("plate_l", "hull", [18, 33.5, 38], [0, 1, 0], "sparks"),
        ("plate_r", "hull", [18, -33.5, 38], [0, -1, 0], "sparks"),
        ("fuel_l", "hull", [-30, 37.5, 34], [0, 1, 0.2], "smoke"),
        ("fuel_r", "hull", [-30, -37.5, 34], [0, -1, 0.2], "smoke"),
        ("wheel_l1", "root", [WHEEL_X[0], WHEEL_Y + 8, WHEEL_Z], [0, 1, 0], "smoke"),
        ("wheel_r2", "root", [WHEEL_X[1], -WHEEL_Y - 8, WHEEL_Z], [0, -1, 0], "smoke"),
        ("cockpit", "hull", [10, 0, 34], [0, 0, 1], "smoke"),
        ("ring", "turret", tw((0, RING_R, 1.5)), [0, 1, 0.3], "sparks"),
    ]
    world = {b["name"]: b["at"] for b in bones}
    fx_list = [{"name": nm, "bone": b, "at": [round(v, 3) for v in at], "local": [round(a - w, 3) for a, w in zip(at, world[b])], "out": out, "for": kind}
               for nm, b, at, out, kind in fx]
    names = [o.name for o in objs]
    # the parts that stretch between two bones: the wishbones' and knuckles' outer ends and the shocks' lower halves on the root
    # (where the wheels are), the gunner's forearms and hands on the gun (on its grips)
    corner_bones = {}
    for nm in names:
        if any(k in nm for k in ("susp_arm", "susp_knuckle")):
            corner_bones[nm] = {"axis": 1, "abs": True, "min": 30.0, "bone": "root"}
        elif any(k in nm for k in ("susp_shaft", "susp_coil")):
            corner_bones[nm] = {"axis": 2, "max": 24.0, "bone": "root"}
        elif "crew_gunner_forearm" in nm:
            corner_bones[nm] = {"axis": 0, "min": -36.0, "bone": "gun"}
    crew = [nm for nm in names if "__crew_" in nm]
    return {
        "bones": bones, "attachments": att, "fx": fx_list, "corner_bones": corner_bones,
        "crew": {"driver": [nm for nm in crew if "crew_driver" in nm], "gunner": [nm for nm in crew if "crew_gunner" in nm]},
        "seats": {"driver": list(DRIVER), "driver_eye": [8.0, DRIVER[1], 62.0], "gunner_stand": [-44.0, 0.0, DECK], "gunner_eye": [-34.0, 0.0, 96.0],
                  "passenger": [DRIVER[0], -DRIVER[1], DRIVER[2]], "passenger_eye": [8.0, -DRIVER[1], 62.0]},
        "wheels": {"radius": WHEEL_R, "width": TYRE_W, "front_x": WHEEL_X[0], "rear_x": WHEEL_X[1], "half_track": WHEEL_Y, "centre_z": WHEEL_Z},
        # the wreck: no crew; the MG, its shield and cradle gone; the front right wheel off (lying beside it, the wreck's own), the
        # nose plates and the right side plate torn away, the jerry cans burnt up, the left lamp, the antenna and its pennant gone
        "wreck_drops": [nm for nm in names if nm in crew or nm in ("wheel_r1__tyre", "wheel_r1__rim") or any(k in nm for k in ("gun__", "turret__shield", "turret__cradle", "skirt_nose",
                                                                                    "skirt_side_r", "jerrycan", "lamp_l", "antenna", "flag", "radio"))],
        "wreck_only": [nm for nm in names if "fallen" in nm],
    }

V.main(sys.modules[__name__], HERE)

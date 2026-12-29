# The KV-3 Jackal's first person gun (the insurgents' submachine gun on Strategy maps), built in Blender over the UMP reference kit
# (../../smartpistol/build/refkit.mjs) in the v_ump model's space at idle frame 0 (game units: x forward, y left, z up). An original design:
# no real gun or other game's gun copied. Run by run_jackal.py after smartpistol/source/blocks.py.
# LOW = True builds the lighter copy for p_/w_ (parts KJL_*).
# Parts and the donor bones they ride on (v_ump): Box25 the magazine, Box08 the cocking handle, Box05 the trigger:
#   KJ_frame -> Box04   KJ_glow -> Box04   KJ_mag -> Box25   KJ_magglow -> Box25   KJ_bolt -> Box08   KJ_trigger -> Box05
# Paint classes here: 0 olive sheet metal  1 gunmetal  2 cloth  3 rust  4 amber lamp  5 the drum's window  6 bore
import math
import bpy

LOW = globals().get("LOW", False)
PFX = "KJL_" if LOW else "KJ_"
C = -6.22   # the gun's centre line across (y)
B = -4.25   # the bore's height (z), the tube receiver's axis too

coll = bpy.data.collections.get(PFX + "gun") or bpy.data.collections.new(PFX + "gun")
if coll.name not in bpy.context.scene.collection.children:
    bpy.context.scene.collection.children.link(coll)
mats = class_materials("KJ")
_block, _prism = block, prism


def block(bm, lo, hi, cls=0, bevel=0.0, **kw):
    return _block(bm, lo, hi, cls, (bevel if bevel >= 0.15 else 0.0) if LOW else bevel, **kw)


def prism(bm, outline, y0, y1, cls=0, bevel=0.0):
    return _prism(bm, outline, y0, y1, cls, (bevel if bevel >= 0.15 else 0.0) if LOW else bevel)


def sides(bm, outline, inner, outer, cls, bevel=0.0):
    """The same plate on both sides of the gun, from inner to outer off the centre line."""
    prism(bm, outline, C + inner, C + outer, cls, bevel)
    prism(bm, outline, C - outer, C - inner, cls, bevel)


def tube(bm, a, b, r, cls, n=8, r2=None):
    """A round bar from point a to point b, n sided, r at a and r2 at b."""
    from mathutils import Vector
    if LOW:
        n = 6 if n >= 8 else 4
    a, b = Vector(a), Vector(b)
    d = (b - a).normalized()
    u = d.cross(Vector((0, 0, 1)) if abs(d.z) < 0.9 else Vector((0, 1, 0))).normalized()
    w = u.cross(d)
    ring = []
    for p, q in ((a, r), (b, r if r2 is None else r2)):
        ring.append([bm.verts.new(p + (u * math.cos(t) + w * math.sin(t)) * q) for t in ((k + 0.5) * 2 * math.pi / n for k in range(n))])
    faces = [bm.faces.new(ring[0]), bm.faces.new(list(reversed(ring[1])))]
    for i in range(n):
        j = (i + 1) % n
        faces.append(bm.faces.new([ring[0][i], ring[0][j], ring[1][j], ring[1][i]]))
    for f in faces:
        f.material_index = cls
    return faces


def rivet(bm, x, z, y, s, size=0.13):
    """A bolt's head standing out of a side plate (s = +1 left, -1 right)."""
    if not LOW:
        a, b = y, y + s * 0.09
        block(bm, (x - size, min(a, b), z - size), (x + size, max(a, b), z + size), 1)


def ring(bm, x0, x1, r, cls, n=8):
    tube(bm, (x0, C, B), (x1, C, B), r, cls, n=n)


def rod(bm, pts, r, cls, y):
    """A bent wire through the points (x, z) at y."""
    for a, b in zip(pts, pts[1:]):
        tube(bm, (a[0], y, a[1]), (b[0], y, b[1]), r, cls, n=5)


def frame(bm):
    # -- receiver: a length of pressed tube, olive, with rolled bands, a rusty sleeve clamped over a split --
    ring(bm, 7.2, 17.6, 1.12, 0)
    ring(bm, 6.5, 7.3, 1.24, 1)
    ring(bm, 6.1, 6.5, 0.80, 1)
    for x in (9.3, 10.2) if not LOW else ():
        ring(bm, x, x + 0.34, 1.19, 0)
    ring(bm, 11.6, 14.0, 1.20, 3)
    if not LOW:
        for x in (11.75, 13.5):
            ring(bm, x, x + 0.3, 1.27, 1)
            block(bm, (x - 0.02, C + 0.72, -3.55), (x + 0.32, C + 1.12, -3.0), 1, bevel=0.05)     # the clamp's ears
    ring(bm, 16.9, 17.9, 1.25, 1)
    # -- the trigger box, folded sheet welded under the tube --
    prism(bm, [(8.7, -7.35), (15.3, -7.35), (15.3, -5.0), (7.4, -5.0), (7.4, -5.9)], C - 0.60, C + 0.60, 1, bevel=0.12)
    prism(bm, [(9.2, -6.95), (12.6, -6.95), (12.9, -5.55), (8.6, -5.55)], C + 0.58, C + 0.72, 0, bevel=0.05)
    prism(bm, [(9.6, -7.05), (14.6, -7.05), (14.6, -5.75), (9.2, -5.75)], C - 0.72, C - 0.58, 3, bevel=0.05)
    for x, z in ((9.35, -5.85), (12.45, -5.85), (9.5, -6.7), (12.3, -6.7)):
        rivet(bm, x, z, C + 0.72, 1, 0.11)
    # the magazine's sleeve, a square funnel raked as the magazine is
    prism(bm, [(15.55, -8.0), (18.45, -8.0), (17.75, -4.9), (14.85, -4.9)], C - 0.80, C + 0.80, 1, bevel=0.14)
    prism(bm, [(15.35, -8.25), (18.7, -8.25), (18.6, -7.75), (15.25, -7.75)], C - 0.90, C + 0.90, 0, bevel=0.06)
    # -- pistol grip, wound with cloth, where the donor's hand closes --
    prism(bm, [(7.9, -10.55), (9.45, -11.3), (11.6, -7.3), (9.65, -7.3)], C - 0.46, C + 0.46, 2, bevel=0.14)
    prism(bm, [(7.65, -10.7), (9.4, -11.6), (9.65, -11.1), (7.9, -10.25)], C - 0.54, C + 0.54, 1, bevel=0.05)
    # trigger guard, a bent strap
    block(bm, (10.9, C - 0.22, -8.98), (14.3, C + 0.22, -8.78), 1)
    prism(bm, [(14.1, -8.95), (14.3, -8.95), (15.0, -7.3), (14.75, -7.3)], C - 0.22, C + 0.22, 1)
    # -- stock: two bent wires to a strap of a butt with a rag wound on it --
    prism(bm, [(4.9, -5.5), (7.4, -5.9), (7.4, -3.5), (4.9, -3.6)], C - 0.62, C + 0.62, 1, bevel=0.12)
    for y in (C,) if LOW else (C - 0.48, C + 0.48):
        rod(bm, [(5.2, -4.0), (-3.4, -4.15), (-3.95, -8.5), (-3.2, -8.9), (5.2, -5.2)], 0.24 if LOW else 0.17, 1, y)
    for a, b in (((-3.95, -5.0), (-4.25, -7.6)),):
        prism(bm, [(b[0] - 0.25, b[1]), (b[0] + 0.65, b[1]), (a[0] + 0.75, a[1]), (a[0] - 0.15, a[1])], C - 0.74, C + 0.74, 2, bevel=0.16)
    if not LOW:
        for x, z in ((1.6, -4.07), (0.2, -7.4)):
            tube(bm, (x, C - 0.48, z), (x, C + 0.48, z), 0.13, 3, n=5)
    # -- the barrel's jacket, full of holes (painted), a crimped mouth, the barrel's end --
    ring(bm, 17.8, 25.3, 0.95, 1)
    ring(bm, 25.2, 25.9, 1.08, 3)
    ring(bm, 25.8, 27.6, 0.50, 1)
    ring(bm, 27.6, 27.64, 0.29, 6)
    # a rusty return pipe under it
    tube(bm, (18.3, C, -5.42), (25.4, C, -5.42), 0.18, 3, n=5)
    # -- the foregrip: a peg on a saddle, wound with cloth, in the donor's left hand --
    prism(bm, [(21.4, -6.7), (23.9, -6.7), (24.3, -5.1), (21.0, -5.1)], C - 0.56, C + 0.56, 1, bevel=0.12)
    tube(bm, (22.62, C, -6.6), (22.62, C, -10.75), 0.58, 2, n=8, r2=0.54)
    tube(bm, (22.62, C, -10.7), (22.62, C, -11.15), 0.70, 1, n=8)
    # -- sights: a folded plate with a notch, a post between two wings --
    for s in (-1, 1):
        a, b = C + s * 0.16, C + s * 0.50
        prism(bm, [(9.0, -3.25), (10.0, -3.25), (9.75, -2.45), (9.35, -2.45)], min(a, b), max(a, b), 1)
    block(bm, (23.8, C - 0.50, -3.45), (25.0, C + 0.50, -3.10), 1)
    prism(bm, [(24.2, -3.15), (24.9, -3.15), (24.65, -2.15), (24.45, -2.15)], C - 0.10, C + 0.10, 1)
    if not LOW:
        for s in (-1, 1):
            a, b = C + s * 0.40, C + s * 0.52
            prism(bm, [(24.0, -3.15), (25.0, -3.15), (24.8, -2.35), (24.3, -2.35)], min(a, b), max(a, b), 1)
    # -- the lamp's socket on the tube's top and its strap, a wire to the trigger box --
    tube(bm, (15.05, C, -2.78), (16.6, C, -2.78), 0.42, 1, n=8)
    block(bm, (15.3, C - 0.30, -3.3), (16.4, C + 0.30, -2.9), 1)
    if not LOW:
        tube(bm, (15.6, C + 0.36, -2.85), (14.9, C + 1.10, -3.7), 0.08, 3, n=5)
        tube(bm, (14.9, C + 1.10, -3.7), (14.7, C + 0.66, -5.6), 0.08, 3, n=5)


def glow(bm):
    # the bulb, towards the player
    tube(bm, (14.82, C, -2.78), (15.06, C, -2.78), 0.18, 4, n=8, r2=0.32)


MAGX, MAGZ = 18.55, -14.55      # the drum's middle


def mag(bm):
    # a flat neck, raked as the donor's magazine is and held by the donor's hand, and a drum under it
    prism(bm, [(17.35, -13.4), (19.35, -13.4), (17.65, -5.6), (15.65, -5.6)], C - 0.50, C + 0.50, 1, bevel=0.10)
    if not LOW:
        sides(bm, [(17.75, -12.6), (18.15, -12.6), (17.2, -8.3), (16.8, -8.3)], 0.48, 0.60, 1, bevel=0.04)
    tube(bm, (MAGX, C - 0.86, MAGZ), (MAGX, C + 0.86, MAGZ), 2.0, 0, n=12)
    for y in (C - 0.78, C + 0.68):
        if not LOW:
            tube(bm, (MAGX, y, MAGZ), (MAGX, y + 0.10, MAGZ), 2.10, 1, n=12)
    tube(bm, (MAGX, C - 1.08, MAGZ), (MAGX, C + 1.08, MAGZ), 0.62, 3, n=8)


def magglow(bm):
    # the rounds' window on both faces of the drum
    sides(bm, [(MAGX - 0.95, MAGZ - 1.35), (MAGX + 0.95, MAGZ - 1.35), (MAGX + 0.75, MAGZ - 1.0), (MAGX - 0.75, MAGZ - 1.0)], 0.86, 0.90, 5)


def bolt(bm):
    # the cocking handle: a rod out of the jacket's slot, a knob the donor's left hand takes
    tube(bm, (23.35, C + 0.30, -3.75), (23.35, C + 1.45, -3.50), 0.15, 1, n=6)
    tube(bm, (23.35, C + 1.05, -3.58), (23.35, C + 1.62, -3.46), 0.28, 3, n=8)


def trigger(bm):
    prism(bm, [(12.0, -8.55), (12.3, -8.55), (12.25, -7.3), (11.7, -7.3)], C - 0.13, C + 0.13, 1)


parts = [
    part(PFX + "frame", "Box04", frame, coll, mats),
    part(PFX + "glow", "Box04", glow, coll, mats),
    part(PFX + "mag", "Box25", mag, coll, mats),
    part(PFX + "magglow", "Box25", magglow, coll, mats),
    part(PFX + "bolt", "Box08", bolt, coll, mats),
    part(PFX + "trigger", "Box05", trigger, coll, mats),
]
mz = bpy.data.objects.get(PFX + "muzzle") or bpy.data.objects.new(PFX + "muzzle", None)
if mz.name not in coll.objects:
    coll.objects.link(mz)
mz.location = (27.64, C, B)
print({p.name: tris_of(p) for p in parts}, "total", sum(tris_of(p) for p in parts))

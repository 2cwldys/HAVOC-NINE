# The HR-11 Meridian's first person gun (the MSR's sniper rifle on Strategy maps), built in Blender over the M82 reference kit
# (../../smartpistol/build/refkit.mjs) in the v_m82 model's space at idle frame 0 (game units: x forward, y left, z up). An original
# design, the Halcyon's long sister: no real gun or other game's gun copied. Run by run_meridian.py after smartpistol/source/blocks.py.
# LOW = True builds the lighter copy for p_/w_ (parts HEL_*).
# Parts and the donor bones they ride on (v_m82: caric the magazine, ottura the bolt with its handle on the right, Bone49 the trigger):
#   HE_frame, HE_front, HE_optic -> m82   HE_glow -> m82   HE_mag -> caric   HE_magglow -> caric   HE_bolt -> ottura
#   HE_trigger -> Bone49
import bpy
import math

LOW = globals().get("LOW", False)
PFX = "HEL_" if LOW else "HE_"
C = -4.90   # the gun's centre line across (y)
B = -5.18   # the bore's height (z)

coll = bpy.data.collections.get(PFX + "gun") or bpy.data.collections.new(PFX + "gun")
if coll.name not in bpy.context.scene.collection.children:
    bpy.context.scene.collection.children.link(coll)
mats = class_materials("HE")
_block, _prism = block, prism


def block(bm, lo, hi, cls=0, bevel=0.0, **kw):
    return _block(bm, lo, hi, cls, (bevel if bevel > 0.15 else 0.0) if LOW else bevel, **kw)


def prism(bm, outline, y0, y1, cls=0, bevel=0.0):
    return _prism(bm, outline, y0, y1, cls, (bevel if bevel > 0.15 else 0.0) if LOW else bevel)


def sides(bm, outline, inner, outer, cls, bevel=0.0):
    """The same plate on both sides of the gun, from inner to outer off the centre line."""
    prism(bm, outline, C + inner, C + outer, cls, bevel)
    prism(bm, outline, C - outer, C - inner, cls, bevel)


def rod(bm, x0, x1, z, r0, cls, r1=None, n=10):
    """A round bar along the gun, on its centre line, from radius r0 to r1."""
    n = 6 if LOW else n
    rings = []
    for x, r in ((x0, r0), (x1, r0 if r1 is None else r1)):
        rings.append([bm.verts.new((x, C + r * math.cos((i + 0.5) * 2 * math.pi / n), z + r * math.sin((i + 0.5) * 2 * math.pi / n)))
                      for i in range(n)])
    faces = [bm.faces.new(list(reversed(rings[0]))), bm.faces.new(rings[1])]
    faces += [bm.faces.new([rings[0][i], rings[0][(i + 1) % n], rings[1][(i + 1) % n], rings[1][i]]) for i in range(n)]
    for f in faces:
        f.material_index = cls


def ring(cx, cz, r, n):
    return [(cx + r * math.cos((i + 0.5) * 2 * math.pi / n), cz + r * math.sin((i + 0.5) * 2 * math.pi / n)) for i in range(n)]


def frame(bm):
    # -- receiver: deep over the grip, thin at the front; a dark core, a pale plate on each side --
    prism(bm, [(4.4, -7.9), (10.4, -7.9), (17.0, -6.75), (17.8, -6.4), (17.8, -4.05), (5.3, -4.05), (4.4, -4.7)], C - 0.66, C + 0.66, 1, bevel=0.12)
    sides(bm, [(4.9, -7.05), (10.0, -7.05), (16.2, -6.1), (16.9, -5.4), (16.9, -4.45), (5.9, -4.45), (4.9, -5.2)], 0.58, 0.88, 0, bevel=0.10)
    # the magazine's collar
    prism(bm, [(11.1, -8.15), (15.3, -7.7), (15.5, -6.7), (10.9, -6.7)], C - 0.62, C + 0.62, 0, bevel=0.10)
    # -- pistol grip, where the donor's hand closes --
    prism(bm, [(4.15, -11.75), (6.35, -12.45), (7.65, -7.75), (5.4, -7.6)], C - 0.54, C + 0.54, 1, bevel=0.12)
    sides(bm, [(4.6, -11.55), (6.1, -12.0), (7.15, -8.4), (5.6, -8.3)], 0.54, 0.62, 2, bevel=0.03)
    # trigger guard
    block(bm, (7.0, C - 0.26, -10.05), (10.3, C + 0.26, -9.78), 1, bevel=0.05)
    prism(bm, [(10.0, -10.05), (10.35, -10.05), (11.0, -7.8), (10.6, -7.8)], C - 0.26, C + 0.26, 1, bevel=0.05)
    # -- the skeletal stock: a thin spine, a pale cheek rest on it, a strut down to the toe, a post, the pad --
    prism(bm, [(-7.7, -5.45), (4.8, -5.95), (4.8, -5.05), (-7.7, -4.85)], C - 0.38, C + 0.38, 1, bevel=0.10)
    prism(bm, [(-6.6, -5.0), (0.9, -5.2), (1.9, -4.75), (0.9, -4.2), (-6.0, -4.1), (-6.6, -4.4)], C - 0.50, C + 0.50, 0, bevel=0.14)
    prism(bm, [(-7.7, -9.0), (-6.5, -9.0), (4.7, -7.7), (4.7, -7.0), (-7.7, -8.3)], C - 0.34, C + 0.34, 0, bevel=0.10)
    prism(bm, [(-5.0, -8.5), (-4.3, -8.4), (-3.1, -5.2), (-3.9, -5.2)], C - 0.22, C + 0.22, 1, bevel=0.06)
    block(bm, (-8.2, C - 0.52, -9.35), (-7.6, C + 0.52, -4.3), 2, bevel=0.12)
    if not LOW:
        for s in (-1, 1):   # the selector
            a, b = C + s * 0.64, C + s * 0.78
            prism(bm, [(7.4, -7.7), (8.1, -7.7), (8.1, -7.35), (7.4, -7.35)], min(a, b), max(a, b), 3, bevel=0.04)
        block(bm, (10.75, C - 0.2, -8.7), (11.15, C + 0.2, -7.8), 1, bevel=0.05)   # the magazine catch
        block(bm, (-6.9, C - 0.14, -9.45), (-6.3, C + 0.14, -8.8), 1, bevel=0.03)   # the sling eye


def front(bm):
    # -- the handguard in the donor's left hand: a dark core, a rubber keel --
    prism(bm, [(17.5, -6.75), (23.8, -6.75), (25.2, -6.0), (25.2, -4.3), (17.5, -4.3)], C - 0.62, C + 0.62, 1, bevel=0.14)
    prism(bm, [(17.7, -7.05), (23.2, -7.05), (24.4, -6.5), (17.7, -6.5)], C - 0.52, C + 0.52, 2, bevel=0.08)
    # -- the split shroud: an upper blade and a lower one, the barrel bare between them --
    prism(bm, [(17.4, -4.75), (33.8, -4.72), (36.6, -4.55), (34.6, -4.02), (18.0, -3.72), (17.4, -4.0)], C - 0.86, C + 0.86, 0, bevel=0.14)
    sides(bm, [(17.4, -6.45), (28.6, -6.35), (31.6, -5.75), (31.2, -5.62), (17.4, -5.62)], 0.42, 0.86, 0, bevel=0.10)
    prism(bm, [(24.6, -6.32), (28.4, -6.24), (30.8, -5.72), (24.6, -5.72)], C - 0.46, C + 0.46, 1)
    # posts that hold the blades together
    for x in (26.0, 29.8):
        prism(bm, [(x, -5.9), (x + 0.5, -5.9), (x + 0.9, -4.6), (x + 0.4, -4.6)], C - 0.50, C + 0.50, 1, bevel=0.05)
    # -- the barrel: long and thin, a step, a slim brake of two sleeves --
    rod(bm, 25.0, 38.5, B, 0.36, 1)
    rod(bm, 38.4, 39.0, B, 0.44, 1)
    rod(bm, 38.9, 46.8, B, 0.27, 1)
    rod(bm, 46.6, 47.2, B, 0.30, 1, r1=0.50)
    rod(bm, 47.2, 48.6, B, 0.50, 1)
    rod(bm, 48.5, 49.0, B, 0.36, 1)
    rod(bm, 48.9, 50.4, B, 0.50, 1)


def optic(bm):
    # -- the squared optic, grown out of the receiver: a pale body on a dark sole, hoods at both ends, no rings --
    prism(bm, [(7.2, -4.1), (17.4, -4.1), (16.6, -3.35), (8.0, -3.35)], C - 0.46, C + 0.46, 3, bevel=0.08)
    prism(bm, [(8.4, -3.45), (16.4, -3.45), (17.3, -3.1), (17.3, -2.05), (9.0, -1.95), (8.4, -2.2)], C - 0.62, C + 0.62, 0, bevel=0.14)
    # the eyepiece: a dark square hood
    prism(bm, [(7.0, -3.38), (8.7, -3.48), (8.7, -1.92), (7.2, -1.98)], C - 0.68, C + 0.68, 3, bevel=0.12)
    # the front hood, slanted forward over the lens
    prism(bm, [(16.9, -3.45), (18.2, -3.45), (19.5, -1.72), (16.9, -1.72)], C - 0.80, C + 0.80, 3, bevel=0.14)
    if not LOW:
        block(bm, (11.6, C - 0.30, -2.05), (13.4, C + 0.30, -1.72), 1, bevel=0.08)       # the turret on top
        block(bm, (11.9, C - 0.96, -3.05), (13.1, C - 0.58, -2.35), 1, bevel=0.08)       # and on the right
        block(bm, (11.9, C + 0.58, -3.05), (13.1, C + 0.74, -2.35), 1, bevel=0.05)


def glow(bm):
    # the eyepiece's lens (faces the player), the front lens, a strip on the receiver, lights in the shroud's split
    prism(bm, [(7.02, -3.14), (7.06, -3.14), (7.18, -2.16), (7.14, -2.16)], C - 0.46, C + 0.46, 4)
    prism(bm, [(18.42, -3.2), (18.46, -3.2), (19.38, -1.95), (19.34, -1.95)], C - 0.60, C + 0.60, 4)
    sides(bm, [(7.0, -5.02), (12.6, -5.02), (12.85, -4.82), (7.0, -4.82)], 0.88, 0.905, 4)
    if not LOW:
        for x in (26.95, 28.0, 29.05):
            sides(bm, [(x, -5.60), (x + 0.6, -5.60), (x + 0.6, -5.46), (x, -5.46)], 0.40, 0.56, 4)


def mag(bm):
    prism(bm, [(11.75, -11.7), (14.95, -11.35), (14.95, -6.8), (11.5, -6.8)], C - 0.42, C + 0.42, 1, bevel=0.10)
    prism(bm, [(11.55, -12.2), (15.25, -11.8), (15.2, -11.2), (11.55, -11.6)], C - 0.54, C + 0.54, 0, bevel=0.10)


def magglow(bm):
    sides(bm, [(12.3, -10.9), (12.75, -10.85), (12.7, -8.6), (12.25, -8.6)], 0.42, 0.44, 5)


def bolt(bm):
    # the bolt's plate in the receiver's right side, its handle and knob
    block(bm, (11.9, C - 0.93, -5.75), (13.8, C - 0.70, -5.15), 1, bevel=0.05)
    block(bm, (12.6, C - 1.55, -5.62), (13.1, C - 0.85, -5.28), 1, bevel=0.05)
    block(bm, (12.42, C - 1.95, -5.80), (13.28, C - 1.45, -5.10), 2, bevel=0.12)


def trigger(bm):
    prism(bm, [(9.0, -9.45), (9.3, -9.45), (9.35, -7.8), (8.85, -7.8)], C - 0.13, C + 0.13, 1, bevel=0.03)


parts = [
    part(PFX + "frame", "m82", frame, coll, mats),
    part(PFX + "front", "m82", front, coll, mats),
    part(PFX + "optic", "m82", optic, coll, mats),
    part(PFX + "glow", "m82", glow, coll, mats),
    part(PFX + "mag", "caric", mag, coll, mats),
    part(PFX + "magglow", "caric", magglow, coll, mats),
    part(PFX + "bolt", "ottura", bolt, coll, mats),
    part(PFX + "trigger", "Bone49", trigger, coll, mats),
]
mz = bpy.data.objects.get(PFX + "muzzle") or bpy.data.objects.new(PFX + "muzzle", None)
if mz.name not in coll.objects:
    coll.objects.link(mz)
mz.location = (50.4, C, B)
print({p.name: tris_of(p) for p in parts}, "total", sum(tris_of(p) for p in parts))

# The HR-7 Halcyon's first person gun (the MSR's assault rifle on Strategy maps), built in Blender over the M4A1 reference kit
# (../../smartpistol/build/refkit.mjs) in the v_m4 model's space at idle frame 0 (game units: x forward, y left, z up). An original design:
# no real gun or other game's gun copied. Run by run_halcyon.py after smartpistol/source/blocks.py.
# LOW = True builds the lighter copy for p_/w_ (parts HCL_*).
# Parts and the donor bones they ride on (v_m4: car the magazine, ott the charging handle, grill the trigger):
#   HC_frame -> m4   HC_glow -> m4   HC_mag -> car   HC_magglow -> car   HC_bolt -> ott   HC_trigger -> grill
import bpy

LOW = globals().get("LOW", False)
PFX = "HCL_" if LOW else "HC_"
C = -5.30   # the gun's centre line across (y)
B = -3.92   # the bore's height (z)

coll = bpy.data.collections.get(PFX + "gun") or bpy.data.collections.new(PFX + "gun")
if coll.name not in bpy.context.scene.collection.children:
    bpy.context.scene.collection.children.link(coll)
mats = class_materials("HC")
_block, _prism = block, prism


def block(bm, lo, hi, cls=0, bevel=0.0, **kw):
    return _block(bm, lo, hi, cls, (bevel if bevel >= 0.12 else 0.0) if LOW else bevel, **kw)


def prism(bm, outline, y0, y1, cls=0, bevel=0.0):
    return _prism(bm, outline, y0, y1, cls, (bevel if bevel >= 0.12 else 0.0) if LOW else bevel)


def sides(bm, outline, inner, outer, cls, bevel=0.0):
    """The same plate on both sides of the gun, from inner to outer off the centre line."""
    prism(bm, outline, C + inner, C + outer, cls, bevel)
    prism(bm, outline, C - outer, C - inner, cls, bevel)


def frame(bm):
    # -- receiver: a dark core, pale armour plates over it (class 0), sloped at both ends --
    prism(bm, [(6.6, -5.55), (15.6, -5.55), (15.6, -2.55), (7.6, -2.55), (6.6, -3.3)], C - 0.62, C + 0.62, 1, bevel=0.12)
    sides(bm, [(7.2, -4.9), (13.9, -4.9), (14.9, -3.9), (14.9, -2.8), (8.0, -2.8), (7.2, -3.4)], 0.56, 0.86, 0, bevel=0.10)
    # magazine well, flared, raked with the magazine
    prism(bm, [(11.75, -7.1), (14.95, -7.1), (15.15, -5.45), (11.45, -5.45)], C - 0.66, C + 0.66, 0, bevel=0.12)
    # -- pistol grip and its rubber plates, where the donor's hand closes --
    prism(bm, [(6.15, -9.65), (8.15, -9.65), (9.35, -5.5), (7.35, -5.5)], C - 0.52, C + 0.52, 1, bevel=0.12)
    sides(bm, [(6.65, -9.1), (7.95, -9.1), (8.9, -6.0), (7.6, -6.0)], 0.52, 0.62, 2, bevel=0.04)
    # trigger guard
    block(bm, (8.8, C - 0.28, -7.30), (11.9, C + 0.28, -7.02), 1, bevel=0.05)
    # -- stock: a tube, a pale cheek plate over it, the butt with a rubber pad --
    block(bm, (0.2, C - 0.42, -4.35), (6.7, C + 0.42, -3.35), 1, bevel=0.14)
    prism(bm, [(-1.4, -6.35), (0.7, -5.95), (4.3, -4.45), (5.4, -4.05), (5.4, -3.0), (-1.4, -2.75)], C - 0.56, C + 0.56, 0, bevel=0.14)
    block(bm, (-1.85, C - 0.60, -6.55), (-1.4, C + 0.60, -2.65), 2, bevel=0.10)
    # -- top rail, all the way to the handguard's end --
    block(bm, (7.9, C - 0.40, -2.55), (21.6, C + 0.40, -2.28), 3, bevel=0.05)
    # -- handguard: an octagonal core in the donor's left hand, pale plates on its shoulders, a keel under it --
    block(bm, (15.6, C - 0.78, -5.05), (21.9, C + 0.78, -2.66), 1, bevel=0.30)
    sides(bm, [(16.2, -4.35), (21.0, -4.35), (21.9, -3.6), (21.9, -2.95), (15.7, -2.95), (15.7, -3.85)], 0.70, 0.96, 0, bevel=0.08)
    prism(bm, [(15.7, -5.45), (20.4, -5.45), (21.6, -4.95), (15.7, -4.95)], C - 0.46, C + 0.46, 2, bevel=0.06)
    # -- the shroud's two prongs over the barrel, the barrel, the brake --
    prism(bm, [(21.9, -3.45), (25.4, -3.1), (24.6, -2.62), (21.9, -2.62)], C - 0.40, C + 0.40, 0, bevel=0.08)
    prism(bm, [(21.9, -4.95), (23.6, -4.75), (24.6, -4.45), (21.9, -4.3)], C - 0.36, C + 0.36, 1, bevel=0.06)
    block(bm, (21.8, C - 0.34, B - 0.34), (28.2, C + 0.34, B + 0.34), 1, bevel=0.14)
    block(bm, (28.0, C - 0.52, B - 0.52), (30.9, C + 0.52, B + 0.52), 1, bevel=0.17)
    block(bm, (30.9, C - 0.20, B - 0.20), (30.95, C + 0.20, B + 0.20), 6)
    # -- the sight: a low hood round a pane, a front post --
    block(bm, (10.3, C - 0.62, -2.28), (13.1, C + 0.62, -1.78), 3, bevel=0.10)
    for s in (-1, 1):
        a, b = C + s * 0.44, C + s * 0.62
        prism(bm, [(11.3, -1.85), (13.0, -1.85), (12.7, -0.72), (11.9, -0.72)], min(a, b), max(a, b), 3)
    block(bm, (11.9, C - 0.62, -0.80), (12.75, C + 0.62, -0.62), 3)
    if not LOW:
        block(bm, (20.6, C - 0.14, -2.28), (21.1, C + 0.14, -1.55), 3, bevel=0.03)
        for s in (-1, 1):   # the fire selector, both sides
            a, b = C + s * 0.62, C + s * 0.74
            prism(bm, [(9.3, -5.32), (10.1, -5.32), (10.1, -5.05), (9.3, -5.05)], min(a, b), max(a, b), 1)
        # sling lug under the stock, the magazine catch
        block(bm, (-0.9, C - 0.14, -6.75), (-0.3, C + 0.14, -6.2), 1, bevel=0.03)
        block(bm, (11.0, C - 0.74, -6.1), (11.5, C + 0.74, -5.7), 1, bevel=0.04)


def glow(bm):
    # the sight's pane (faces the player), a charge strip along each side of the receiver, a pip on each handguard plate
    block(bm, (12.25, C - 0.44, -1.78), (12.30, C + 0.44, -0.80), 4)
    sides(bm, [(9.0, -3.42), (13.6, -3.42), (13.8, -3.22), (9.0, -3.22)], 0.86, 0.885, 4)
    sides(bm, [(16.6, -3.62), (18.0, -3.62), (18.0, -3.45), (16.6, -3.45)], 0.96, 0.98, 4)


def mag(bm):
    # raked forward as the donor's
    prism(bm, [(12.65, -11.55), (15.0, -11.1), (14.45, -5.2), (11.95, -5.2)], C - 0.42, C + 0.42, 1, bevel=0.10)
    prism(bm, [(12.5, -12.0), (15.25, -11.5), (15.15, -10.9), (12.45, -11.4)], C - 0.52, C + 0.52, 2, bevel=0.08)


def magglow(bm):
    # the rounds' window, both sides
    sides(bm, [(13.45, -10.4), (13.85, -10.35), (13.5, -7.5), (13.1, -7.5)], 0.42, 0.44, 5)


def bolt(bm):
    # the charging handle: a T at the receiver's back, where the donor's hand pulls it
    block(bm, (7.35, C - 0.20, -2.52), (9.0, C + 0.20, -2.30), 1)
    block(bm, (6.95, C - 0.72, -2.60), (7.45, C + 0.72, -2.24), 2, bevel=0.07)


def trigger(bm):
    prism(bm, [(9.85, -6.75), (10.12, -6.75), (10.3, -5.55), (9.8, -5.55)], C - 0.13, C + 0.13, 1)


parts = [
    part(PFX + "frame", "m4", frame, coll, mats),
    part(PFX + "glow", "m4", glow, coll, mats),
    part(PFX + "mag", "car", mag, coll, mats),
    part(PFX + "magglow", "car", magglow, coll, mats),
    part(PFX + "bolt", "ott", bolt, coll, mats),
    part(PFX + "trigger", "grill", trigger, coll, mats),
]
mz = bpy.data.objects.get(PFX + "muzzle") or bpy.data.objects.new(PFX + "muzzle", None)
if mz.name not in coll.objects:
    coll.objects.link(mz)
mz.location = (30.95, C, B)
print({p.name: tris_of(p) for p in parts}, "total", sum(tris_of(p) for p in parts))

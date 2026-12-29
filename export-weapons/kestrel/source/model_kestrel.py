# The HR-3 Kestrel's first person gun (the MSR's SMG on Strategy maps), built in Blender over the MP5K reference kit
# (../../smartpistol/build/refkit.mjs) in the v_mp5k model's space at idle frame 0 (game units: x forward, y left, z up). An original
# design, the Halcyon's small sister: no real gun or other game's gun copied. Run by run_kestrel.py after smartpistol/source/blocks.py.
# LOW = True builds the lighter copy for p_/w_ (parts HKL_*).
# Parts and the donor bones they ride on (v_mp5k: car the magazine, ott the cocking handle on the left side, grill the trigger):
#   HK_frame -> mp5   HK_glow -> mp5   HK_mag -> car   HK_magglow -> car   HK_bolt -> ott   HK_trigger -> grill
import bpy
import math

LOW = globals().get("LOW", False)
PFX = "HKL_" if LOW else "HK_"
C = -6.15   # the gun's centre line across (y)
B = -4.00   # the bore's height (z)

coll = bpy.data.collections.get(PFX + "gun") or bpy.data.collections.new(PFX + "gun")
if coll.name not in bpy.context.scene.collection.children:
    bpy.context.scene.collection.children.link(coll)
mats = class_materials("HK")
_block, _prism = block, prism


def block(bm, lo, hi, cls=0, bevel=0.0, **kw):
    return _block(bm, lo, hi, cls, (bevel if bevel >= 0.14 else 0.0) if LOW else bevel, **kw)


def prism(bm, outline, y0, y1, cls=0, bevel=0.0):
    return _prism(bm, outline, y0, y1, cls, (bevel if bevel >= 0.14 else 0.0) if LOW else bevel)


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
    # -- receiver: a dark core, a pale plate on each side, sloped at both ends --
    prism(bm, [(8.3, -5.65), (17.3, -5.65), (17.3, -3.3), (9.3, -3.3), (8.3, -4.1)], C - 0.68, C + 0.68, 1, bevel=0.12)
    sides(bm, [(8.9, -5.4), (15.0, -5.4), (16.2, -4.4), (16.2, -3.5), (9.7, -3.5), (8.9, -4.15)], 0.60, 0.86, 0, bevel=0.10)
    # lower receiver, tapering back to the grip, and its armour
    prism(bm, [(8.7, -6.7), (9.5, -7.62), (14.6, -7.62), (14.5, -5.5), (8.7, -5.5)], C - 0.56, C + 0.56, 1, bevel=0.12)
    sides(bm, [(10.7, -7.3), (13.7, -7.3), (13.9, -5.85), (9.8, -5.85)], 0.50, 0.70, 0, bevel=0.08)
    # the magazine well, raked with the magazine
    prism(bm, [(14.75, -8.0), (16.75, -7.6), (16.35, -5.45), (14.15, -5.45)], C - 0.62, C + 0.62, 0, bevel=0.12)
    # -- pistol grip, where the donor's hand closes, its rubber plates and foot --
    prism(bm, [(7.45, -10.35), (9.3, -11.2), (10.85, -7.5), (9.2, -7.0)], C - 0.50, C + 0.50, 1, bevel=0.12)
    sides(bm, [(7.95, -10.2), (9.1, -10.7), (10.4, -7.75), (9.35, -7.5)], 0.50, 0.58, 2, bevel=0.04)
    # trigger guard
    block(bm, (10.3, C - 0.26, -9.32), (13.3, C + 0.26, -9.06), 1, bevel=0.05)
    prism(bm, [(13.05, -9.30), (13.35, -9.30), (13.95, -7.6), (13.6, -7.6)], C - 0.26, C + 0.26, 1, bevel=0.05)
    # -- the tail: a short brace behind the receiver, open in the middle, a rubber pad --
    prism(bm, [(6.3, -4.95), (8.45, -4.85), (8.45, -4.4), (6.3, -4.5)], C - 0.32, C + 0.32, 1, bevel=0.08)
    prism(bm, [(6.3, -6.55), (6.8, -6.55), (8.8, -6.1), (8.8, -5.7), (6.3, -6.1)], C - 0.28, C + 0.28, 1, bevel=0.06)
    block(bm, (5.95, C - 0.44, -6.75), (6.35, C + 0.44, -4.3), 2, bevel=0.10)
    # -- the shroud: a dark core, an upper and a lower armour shell with the bore's slot between them; its nose is a beak --
    prism(bm, [(16.9, -5.5), (20.8, -5.5), (22.0, -4.6), (22.4, -3.4), (22.0, -2.95), (17.2, -2.95)], C - 0.62, C + 0.62, 1, bevel=0.12)
    prism(bm, [(16.7, -3.30), (22.3, -3.30), (23.4, -3.42), (22.3, -2.66), (17.5, -2.66), (16.7, -3.05)], C - 0.90, C + 0.90, 0, bevel=0.14)
    sides(bm, [(16.6, -5.55), (20.7, -5.55), (22.2, -4.45), (22.2, -4.05), (16.6, -4.05)], 0.56, 0.92, 0, bevel=0.12)
    prism(bm, [(16.8, -5.95), (20.3, -5.95), (21.2, -5.35), (16.8, -5.35)], C - 0.60, C + 0.60, 1, bevel=0.10)
    # -- the foregrip in the left hand: raked a little, a rubber sleeve, a pale foot --
    prism(bm, [(18.05, -9.35), (19.2, -9.35), (19.35, -5.8), (17.8, -5.8)], C - 0.46, C + 0.46, 2, bevel=0.12)
    prism(bm, [(17.85, -9.85), (19.1, -9.85), (19.35, -9.55), (19.35, -9.25), (17.85, -9.25)], C - 0.54, C + 0.54, 0, bevel=0.10)
    # -- the barrel and its collar, short under the beak --
    rod(bm, 21.8, 23.2, B, 0.30, 1)
    rod(bm, 23.1, 24.5, B, 0.44, 1)
    rod(bm, 24.5, 24.54, B, 0.22, 6)
    # -- the spine on the receiver, a rear notch of two ears, a front post between two --
    block(bm, (9.6, C - 0.34, -3.32), (17.4, C + 0.34, -3.05), 3, bevel=0.05)
    block(bm, (9.9, C - 0.56, -3.12), (11.5, C + 0.56, -2.86), 3, bevel=0.06)
    sides(bm, [(10.0, -2.9), (11.3, -2.9), (10.9, -2.28), (10.35, -2.28)], 0.24, 0.52, 3, bevel=0.05)
    sides(bm, [(20.3, -2.7), (21.9, -2.7), (21.35, -1.92), (20.95, -1.92)], 0.30, 0.44, 0)
    prism(bm, [(20.8, -2.7), (21.6, -2.7), (21.4, -2.05), (21.15, -2.05)], C - 0.09, C + 0.09, 3)
    if not LOW:
        for s in (-1, 1):   # the fire selector, both sides
            a, b = C + s * 0.54, C + s * 0.72
            prism(bm, [(9.0, -6.55), (9.55, -6.55), (9.55, -6.2), (9.0, -6.2)], min(a, b), max(a, b), 3, bevel=0.04)
        # the magazine catch, the sling eye on the right, the frame round the magazine's window is on the magazine
        block(bm, (13.95, C - 0.20, -8.45), (14.35, C + 0.20, -7.5), 1, bevel=0.05)
        block(bm, (8.45, C - 0.98, -5.2), (8.95, C - 0.60, -4.75), 1, bevel=0.05)


def glow(bm):
    # a light in the shroud's slot on each side (the handle rides over the left one), the sights' dots, a strip on the receiver
    sides(bm, [(20.45, -3.88), (21.75, -3.88), (21.75, -3.50), (20.45, -3.50)], 0.60, 0.66, 4)
    sides(bm, [(10.3, -4.06), (14.6, -4.06), (14.85, -3.86), (10.3, -3.86)], 0.86, 0.885, 4)
    sides(bm, [(10.3, -2.72), (10.36, -2.72), (10.36, -2.46), (10.3, -2.46)], 0.30, 0.46, 4)
    block(bm, (20.86, C - 0.09, -2.32), (21.0, C + 0.09, -2.12), 4)


def mag(bm):
    # slim and straight, raked forward as the donor's
    prism(bm, [(16.35, -12.45), (17.65, -12.0), (15.95, -5.7), (14.70, -5.7)], C - 0.34, C + 0.34, 1, bevel=0.10)
    prism(bm, [(16.2, -13.0), (17.95, -12.4), (17.85, -11.85), (16.15, -12.45)], C - 0.46, C + 0.46, 0, bevel=0.10)
    sides(bm, ring(16.33, -9.75, 0.60, 8 if LOW else 12), 0.32, 0.44, 0, bevel=0.03)


def magglow(bm):
    # the round window the rounds show through, both sides
    sides(bm, ring(16.33, -9.75, 0.42, 8 if LOW else 12), 0.44, 0.455, 5)


def bolt(bm):
    # the cocking handle on the left, in the shroud's slot, where the donor's hand pulls it
    block(bm, (19.40, C + 0.45, -3.86), (20.0, C + 1.10, -3.46), 1, bevel=0.05)
    block(bm, (19.28, C + 1.02, -3.94), (20.12, C + 1.36, -3.38), 2, bevel=0.10)


def trigger(bm):
    prism(bm, [(11.80, -8.95), (12.12, -8.95), (12.15, -7.55), (11.62, -7.55)], C - 0.13, C + 0.13, 1, bevel=0.03)


parts = [
    part(PFX + "frame", "mp5", frame, coll, mats),
    part(PFX + "glow", "mp5", glow, coll, mats),
    part(PFX + "mag", "car", mag, coll, mats),
    part(PFX + "magglow", "car", magglow, coll, mats),
    part(PFX + "bolt", "ott", bolt, coll, mats),
    part(PFX + "trigger", "grill", trigger, coll, mats),
]
mz = bpy.data.objects.get(PFX + "muzzle") or bpy.data.objects.new(PFX + "muzzle", None)
if mz.name not in coll.objects:
    coll.objects.link(mz)
mz.location = (24.54, C, B)
print({p.name: tris_of(p) for p in parts}, "total", sum(tris_of(p) for p in parts))

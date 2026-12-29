# The S-9 Warden's first person gun (the sidearm both sides carry on Strategy maps), built in Blender over the Mk23 reference kit
# (../../smartpistol/build/refkit.mjs) in the v_mk23 model's space at idle frame 0 (game units: x forward, y left, z up). An original
# design: no real gun or other game's gun copied. Run by run_warden.py after smartpistol/source/blocks.py.
# LOW = True builds the lighter copy for p_/w_ (parts SWL_*).
# Parts and the donor bones they ride on (v_mk23: carrel the slide, caric the magazine, grill the trigger, cane the hammer):
#   SW_frame -> mk23   SW_slide -> carrel   SW_glow -> carrel   SW_mag -> caric   SW_trigger -> grill   SW_hammer -> cane
import bpy

LOW = globals().get("LOW", False)
PFX = "SWL_" if LOW else "SW_"
C = -5.93   # the gun's centre line across (y)
B = -3.12   # the bore's height (z)

coll = bpy.data.collections.get(PFX + "gun") or bpy.data.collections.new(PFX + "gun")
if coll.name not in bpy.context.scene.collection.children:
    bpy.context.scene.collection.children.link(coll)
mats = class_materials("SW")
_block, _prism = block, prism


def block(bm, lo, hi, cls=0, bevel=0.0, **kw):
    return _block(bm, lo, hi, cls, (bevel if bevel >= 0.12 else 0.0) if LOW else bevel, **kw)


def prism(bm, outline, y0, y1, cls=0, bevel=0.0):
    return _prism(bm, outline, y0, y1, cls, (bevel if bevel >= 0.12 else 0.0) if LOW else bevel)


def sides(bm, outline, inner, outer, cls, bevel=0.0):
    """The same plate on both sides of the gun, from inner to outer off the centre line."""
    prism(bm, outline, C + inner, C + outer, cls, bevel)
    prism(bm, outline, C - outer, C - inner, cls, bevel)


def bolt_head(bm, x, z, r, inner, outer, cls=1):
    """A six-sided bolt head, both sides."""
    sides(bm, [(x + r * a, z + r * b) for a, b in ((1, 0), (0.5, 0.87), (-0.5, 0.87), (-1, 0), (-0.5, -0.87), (0.5, -0.87))],
          inner, outer, cls)


def frame(bm):
    # -- receiver: tan polymer, a sloped tail over the hand's web, a deep dust cover --
    prism(bm, [(9.75, -4.62), (13.2, -4.40), (15.4, -4.40), (15.4, -3.90), (9.95, -3.90)], C - 0.62, C + 0.62, 0, bevel=0.12)
    prism(bm, [(15.0, -4.40), (15.6, -4.95), (19.1, -4.95), (19.1, -3.90), (15.0, -3.90)], C - 0.64, C + 0.64, 0, bevel=0.12)
    # -- the trigger guard: a squared bow with a raked post --
    prism(bm, [(15.15, -5.95), (15.75, -5.95), (15.95, -4.85), (15.35, -4.60)], C - 0.33, C + 0.33, 0, bevel=0.07)
    block(bm, (12.6, C - 0.33, -5.95), (15.4, C + 0.33, -5.66), 0, bevel=0.07)
    # -- the grip in the donor's hand, its rubber plates, a flared foot --
    prism(bm, [(10.02, -8.45), (12.40, -8.45), (13.10, -4.95), (13.10, -4.20), (10.85, -4.20), (10.80, -5.60)],
          C - 0.55, C + 0.55, 0, bevel=0.12)
    sides(bm, [(10.65, -8.05), (12.10, -8.05), (12.65, -5.30), (11.35, -5.30)], 0.55, 0.63, 2, bevel=0.03)
    prism(bm, [(9.80, -8.70), (12.62, -8.70), (12.55, -8.25), (9.95, -8.25)], C - 0.62, C + 0.62, 0, bevel=0.08)
    # -- the front guard: a stubby block fixed to the frame round the barrel's end; the slide runs behind it --
    prism(bm, [(18.98, -5.05), (20.15, -5.05), (20.60, -4.45), (20.60, -2.95), (20.25, -2.52), (18.98, -2.52)],
          C - 0.72, C + 0.72, 1, bevel=0.14)
    sides(bm, [(19.15, -4.70), (19.95, -4.70), (20.30, -4.25), (20.30, -3.60), (19.15, -3.60)], 0.70, 0.80, 3, bevel=0.04)
    # -- the barrel, seen when the slide is back, and its dark mouth --
    block(bm, (13.0, C - 0.30, B - 0.30), (20.78, C + 0.30, B + 0.30), 1, bevel=0.12)
    block(bm, (20.78, C - 0.18, B - 0.18), (20.82, C + 0.18, B + 0.18), 6)
    # the slide's rail inside the frame
    block(bm, (10.4, C - 0.42, -3.92), (18.9, C + 0.42, -3.62), 1)
    if not LOW:
        # a rail under the dust cover, two cross slots
        block(bm, (16.0, C - 0.44, -5.12), (18.7, C + 0.44, -4.92), 1, bevel=0.04)
        for x in (16.2, 16.95, 17.7, 18.35):
            block(bm, (x, C - 0.46, -5.24), (x + 0.32, C + 0.46, -5.08), 1, bevel=0.03)
        # slide catch, safety lever, takedown pin, magazine button, frame pins
        sides(bm, [(12.9, -4.22), (14.6, -4.22), (14.75, -4.02), (13.2, -4.02)], 0.60, 0.71, 1, bevel=0.03)
        sides(bm, [(10.7, -4.32), (11.7, -4.26), (11.7, -4.05), (10.9, -4.05)], 0.60, 0.72, 1, bevel=0.03)
        bolt_head(bm, 15.45, -4.18, 0.15, 0.60, 0.70)
        bolt_head(bm, 12.55, -4.72, 0.13, 0.52, 0.64)
        bolt_head(bm, 18.55, -4.42, 0.15, 0.62, 0.70)
        bolt_head(bm, 19.42, -3.05, 0.14, 0.70, 0.79)
        # finger shelves on the grip's front strap
        for z in (-7.75, -6.85, -5.95):
            x = 12.40 + (z + 8.45) * 0.2
            block(bm, (x - 0.12, C - 0.34, z - 0.09), (x + 0.07, C + 0.34, z + 0.09), 2, bevel=0.03)


def slide(bm):
    # -- the core, its back raked, and the squared top in two lengths with a cut between them --
    prism(bm, [(9.98, -3.88), (18.92, -3.88), (18.92, -2.78), (10.28, -2.78)], C - 0.60, C + 0.60, 1, bevel=0.08)
    prism(bm, [(10.22, -2.90), (14.55, -2.90), (13.95, -2.34), (10.42, -2.34)], C - 0.50, C + 0.50, 1, bevel=0.12)
    prism(bm, [(15.45, -2.90), (18.92, -2.90), (18.92, -2.50), (18.62, -2.34), (16.05, -2.34)], C - 0.50, C + 0.50, 1, bevel=0.12)
    # the chamber's block in the cut
    block(bm, (14.2, C - 0.36, -2.82), (15.7, C + 0.36, -2.62), 3, bevel=0.05)
    # -- side plates with angled ends: the cut runs down both sides --
    sides(bm, [(10.12, -3.80), (13.35, -3.80), (14.10, -2.92), (10.40, -2.92)], 0.58, 0.74, 1, bevel=0.06)
    sides(bm, [(15.00, -3.80), (18.86, -3.80), (18.86, -2.92), (15.75, -2.92)], 0.58, 0.74, 1, bevel=0.06)
    if not LOW:
        # slanted grasping ribs, proud of the plates
        for x in (10.45, 10.80, 11.15, 11.50, 11.85, 12.20):
            sides(bm, [(x, -3.68), (x + 0.17, -3.68), (x + 0.60, -3.04), (x + 0.43, -3.04)], 0.73, 0.785, 3, bevel=0.018)
        for x in (17.10, 17.45, 17.80):
            sides(bm, [(x, -3.68), (x + 0.17, -3.68), (x + 0.60, -3.04), (x + 0.43, -3.04)], 0.73, 0.785, 3, bevel=0.018)
        # the back plate
        prism(bm, [(9.92, -3.72), (10.10, -3.72), (10.34, -2.90), (10.16, -2.90)], C - 0.40, C + 0.40, 3, bevel=0.03)
    # -- sights: a low rear block with two ears, a ramped front post --
    prism(bm, [(10.50, -2.38), (11.75, -2.38), (11.35, -2.16), (10.50, -2.16)], C - 0.50, C + 0.50, 3, bevel=0.05)
    for s in (-1, 1):
        a, b = C + s * 0.19, C + s * 0.46
        prism(bm, [(10.55, -2.20), (11.15, -2.20), (11.02, -1.88), (10.55, -1.88)], min(a, b), max(a, b), 3, bevel=0.03)
    prism(bm, [(17.70, -2.38), (18.60, -2.38), (18.50, -1.90), (18.25, -1.90)], C - 0.12, C + 0.12, 3, bevel=0.02)


def glow(bm):
    # pale night dots: two on the rear ears, one on the front post, facing the player
    for s in (-1, 1):
        y = C + s * 0.325
        block(bm, (10.53, y - 0.065, -2.10), (10.555, y + 0.065, -1.97), 4)
    prism(bm, [(17.80, -2.27), (17.83, -2.27), (18.09, -2.02), (18.06, -2.02)], C - 0.06, C + 0.06, 4)


def mag(bm):
    prism(bm, [(10.42, -8.60), (12.15, -8.60), (12.80, -4.35), (11.10, -4.35)], C - 0.42, C + 0.42, 1, bevel=0.06)
    # a thick rubber foot, stepped forward
    prism(bm, [(9.92, -9.12), (12.85, -9.12), (12.95, -8.86), (12.62, -8.70), (9.86, -8.70)], C - 0.64, C + 0.64, 2, bevel=0.09)


def trigger(bm):
    prism(bm, [(13.72, -5.22), (13.98, -5.22), (13.92, -4.75), (14.12, -4.25), (13.70, -4.25), (13.62, -4.75)],
          C - 0.14, C + 0.14, 1, bevel=0.03)


def hammer(bm):
    # a short bobbed spur behind the slide
    prism(bm, [(10.10, -3.85), (10.42, -3.75), (9.92, -3.10), (9.62, -3.22)], C - 0.16, C + 0.16, 1, bevel=0.05)


parts = [
    part(PFX + "frame", "mk23", frame, coll, mats),
    part(PFX + "slide", "carrel", slide, coll, mats),
    part(PFX + "glow", "carrel", glow, coll, mats),
    part(PFX + "mag", "caric", mag, coll, mats),
    part(PFX + "trigger", "grill", trigger, coll, mats),
    part(PFX + "hammer", "cane", hammer, coll, mats),
]
mz = bpy.data.objects.get(PFX + "muzzle") or bpy.data.objects.new(PFX + "muzzle", None)
if mz.name not in coll.objects:
    coll.objects.link(mz)
mz.location = (20.82, C, B)
print({p.name: tris_of(p) for p in parts}, "total", sum(tris_of(p) for p in parts))

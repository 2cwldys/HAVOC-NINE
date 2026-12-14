# The Smart Pistol's first person gun, built in Blender over the Glock-18 reference kit (refkit.mjs), in the
# v_glock18 model's space at idle frame 0 (game units: x forward, y left, z up). Run inside Blender after blocks.py:
#   exec(open(".../blocks.py").read()); exec(open(".../model_smartpistol.py").read())
# Parts and the donor bones they ride on (v_glock18: Bone48 is the slide, Bone46 the magazine, Bone50 the trigger):
#   SP_frame -> pistolaz   SP_slide -> Bone48   SP_mag -> Bone46   SP_trigger -> Bone50   SP_glow -> Bone48
# LOW = True (set before exec) builds the lighter copy for p_/w_ (parts SPL_*, no chamfers, the smallest details left
# out, chamfers only on the large blocks); it is posed in the same v_ space and build/smartgun.mjs moves it into the hand and onto the floor.
import bpy

LOW = globals().get("LOW", False)
PFX = "SPL_" if LOW else "SP_"
C = -5.65  # the gun's centre line across (y)


def Y(half):
    return (C - half, C + half)


coll = bpy.data.collections.get(PFX + "gun") or bpy.data.collections.new(PFX + "gun")
if coll.name not in bpy.context.scene.collection.children:
    bpy.context.scene.collection.children.link(coll)
mats = class_materials("SP")
_block, _prism = block, prism


def block(bm, lo, hi, cls=0, bevel=0.0, **kw):
    return _block(bm, lo, hi, cls, (bevel if bevel >= 0.12 else 0.0) if LOW else bevel, **kw)


def prism(bm, outline, y0, y1, cls=0, bevel=0.0):
    return _prism(bm, outline, y0, y1, cls, (bevel if bevel >= 0.12 else 0.0) if LOW else bevel)


def frame(bm):
    y0, y1 = Y(0.70)
    # dust cover with an accessory rail, squared nose
    block(bm, (11.2, y0, -4.15), (17.55, y1, -3.20), 0, bevel=0.12)
    # rail lugs under the nose
    for x in (() if LOW else (15.0, 16.0)):
        block(bm, (x, C - 0.45, -4.45), (x + 0.55, C + 0.45, -4.15), 1, bevel=0.05)
    # receiver over the grip, with the beavertail
    block(bm, (8.55, y0, -4.15), (11.3, y1, -3.20), 0, bevel=0.12)
    block(bm, (7.95, C - 0.55, -3.75), (8.7, C + 0.55, -3.25), 0, bevel=0.10)
    # trigger guard: front post, bottom bar (squared, a hook for the finger)
    block(bm, (14.05, C - 0.35, -5.55), (14.65, C + 0.35, -4.10), 0, bevel=0.08, shear_top=(0.25, 0))
    block(bm, (11.65, C - 0.35, -5.60), (14.45, C + 0.35, -5.20), 0, bevel=0.08)
    if not LOW:
        block(bm, (14.45, C - 0.30, -5.75), (14.95, C + 0.30, -5.35), 0, bevel=0.06)
    # grip: a tapered, slanted block (back strap leans back), the rubber side plates raised on it
    prism(bm, [(8.40, -7.85), (11.05, -7.85), (12.10, -4.10), (9.10, -4.10)], C - 0.68, C + 0.68, 0, bevel=0.10)
    for side in (-1, 1):
        ya = C + side * 0.68
        yb = C + side * 0.80
        prism(bm, [(8.85, -7.35), (10.75, -7.35), (11.55, -4.55), (9.55, -4.55)], min(ya, yb), max(ya, yb), 2, bevel=0.05)
    # the smart module: a block on the frame's side above the trigger (its LED strip is painted)
    block(bm, (11.6, C + 0.70, -4.00), (14.0, C + 0.88, -3.35), 3, bevel=0.05)
    block(bm, (11.6, C - 0.88, -4.00), (14.0, C - 0.70, -3.35), 3, bevel=0.05)


def slide(bm):
    y0, y1 = Y(0.78)
    # the slide: chunky, chamfered top
    block(bm, (8.45, y0, -3.22), (17.75, y1, -2.30), 1, bevel=0.16)
    block(bm, (8.45, C - 0.62, -2.30), (17.75, C + 0.62, -1.95), 1, bevel=0.12)
    # compensator on the nose, a step lower
    block(bm, (17.75, C - 0.62, -3.10), (18.95, C + 0.62, -2.05), 1, bevel=0.12)
    # the bore (dark), just proud of the comp's face
    block(bm, (18.95, C - 0.25, -2.85), (19.02, C + 0.25, -2.35), 6)
    # rear sight block and the smart sight's housing on the slide's top
    block(bm, (8.55, C - 0.55, -1.95), (9.15, C + 0.55, -1.55), 3, bevel=0.06)
    block(bm, (10.10, C - 0.62, -1.95), (12.90, C + 0.62, -0.95), 3, bevel=0.10)
    # the screen's hood over the rear face
    block(bm, (9.85, C - 0.62, -1.05), (10.25, C + 0.62, -0.92), 3)
    # front sight post
    if not LOW:
        block(bm, (16.95, C - 0.18, -1.95), (17.35, C + 0.18, -1.60), 3, bevel=0.04)


def glow(bm):
    # the teal screen on the sight's back face (seen by the player) and the red lock lamp on its top front
    block(bm, (10.04, C - 0.48, -1.82), (10.12, C + 0.48, -1.08), 4)
    block(bm, (12.25, C - 0.22, -0.95), (12.70, C + 0.22, -0.80), 5)
    # a thin teal strip along each side module
    block(bm, (11.9, C + 0.88, -3.75), (13.6, C + 0.92, -3.62), 4)
    block(bm, (11.9, C - 0.92, -3.75), (13.6, C - 0.88, -3.62), 4)


def mag(bm):
    # the magazine body in the grip (seen in the reload) and its extended base plate below it
    prism(bm, [(8.75, -8.70), (10.45, -8.70), (11.35, -3.80), (9.65, -3.80)], C - 0.50, C + 0.50, 1, bevel=0.06)
    prism(bm, [(8.30, -9.30), (11.10, -9.30), (11.15, -8.70), (8.35, -8.70)], C - 0.72, C + 0.72, 0, bevel=0.10)


def trigger(bm):
    prism(bm, [(12.55, -4.95), (12.85, -4.95), (13.25, -3.95), (12.85, -3.95)], C - 0.16, C + 0.16, 1, bevel=0.03)


parts = [
    part(PFX + "frame", "pistolaz", frame, coll, mats),
    part(PFX + "slide", "Bone48", slide, coll, mats),
    part(PFX + "glow", "Bone48", glow, coll, mats),
    part(PFX + "mag", "Bone46", mag, coll, mats),
    part(PFX + "trigger", "Bone50", trigger, coll, mats),
]
mz = bpy.data.objects.get(PFX + "muzzle") or bpy.data.objects.new(PFX + "muzzle", None)
if mz.name not in coll.objects:
    coll.objects.link(mz)
mz.location = (19.02, C, -2.60)
mz.empty_display_type = "SPHERE"
mz.empty_display_size = 0.3
print({p.name: tris_of(p) for p in parts}, "total", sum(tris_of(p) for p in parts))

# The Smart SMG's first person gun, built in Blender over the MP7-PDW reference kit (refkit.mjs), in the v_pdw
# model's space at idle frame 0 (game units: x forward, y left, z up). Run inside Blender after
# ../../smartpistol/source/blocks.py (the shared helpers):
#   exec(open(".../blocks.py").read()); exec(open(".../model_smartsmg.py").read())
# LOW = True (set before exec) builds the lighter copy for p_/w_ (parts SML_*, chamfers only on the large blocks,
# the smallest details left out).
# Parts and the donor bones they ride on (v_pdw: car the magazine, ott the cocking handle, Bone51 the trigger,
# calc the stock):  SM_frame -> pdw   SM_bolt -> ott   SM_mag -> car   SM_trigger -> Bone51   SM_stock -> calc
#                   SM_glow -> pdw
import bpy

LOW = globals().get("LOW", False)
PFX = "SML_" if LOW else "SM_"
C = -6.12  # the gun's centre line across (y)

coll = bpy.data.collections.get(PFX + "gun") or bpy.data.collections.new(PFX + "gun")
if coll.name not in bpy.context.scene.collection.children:
    bpy.context.scene.collection.children.link(coll)
mats = class_materials("SM")
_block, _prism = block, prism


def block(bm, lo, hi, cls=0, bevel=0.0, **kw):
    return _block(bm, lo, hi, cls, (bevel if bevel >= 0.12 else 0.0) if LOW else bevel, **kw)


def prism(bm, outline, y0, y1, cls=0, bevel=0.0):
    return _prism(bm, outline, y0, y1, cls, (bevel if bevel >= 0.12 else 0.0) if LOW else bevel)


def frame(bm):
    # upper receiver (gunmetal), its top rail
    block(bm, (8.0, C - 0.86, -4.65), (20.6, C + 0.86, -2.70), 1, bevel=0.18)
    block(bm, (9.4, C - 0.50, -2.70), (19.6, C + 0.50, -2.42), 3, bevel=0.06)
    # lower receiver and the handguard (polymer)
    block(bm, (8.6, C - 0.78, -6.55), (16.9, C + 0.78, -4.65), 0, bevel=0.14)
    block(bm, (16.9, C - 0.80, -6.05), (21.7, C + 0.80, -4.50), 0, bevel=0.16)
    # barrel and the muzzle brake
    block(bm, (21.7, C - 0.38, -4.35), (22.7, C + 0.38, -3.55), 1, bevel=0.06)
    block(bm, (22.7, C - 0.55, -4.55), (24.0, C + 0.55, -3.35), 1, bevel=0.12)
    block(bm, (24.0, C - 0.22, -4.17), (24.06, C + 0.22, -3.73), 6)
    # pistol grip with its rubber side plates (the magazine goes up through it)
    prism(bm, [(11.95, -10.35), (14.65, -10.35), (15.05, -6.55), (12.35, -6.55)], C - 0.72, C + 0.72, 0, bevel=0.10)
    for side in (-1, 1):
        ya, yb = C + side * 0.72, C + side * 0.84
        prism(bm, [(12.35, -9.9), (14.35, -9.9), (14.7, -6.95), (12.7, -6.95)], min(ya, yb), max(ya, yb), 2, bevel=0.05)
    # trigger guard
    block(bm, (16.35, C - 0.32, -7.75), (16.85, C + 0.32, -6.55), 0, bevel=0.07)
    block(bm, (14.9, C - 0.32, -7.80), (16.85, C + 0.32, -7.40), 0, bevel=0.07)
    # vertical foregrip, raked forward a little, a rubber band round its middle
    block(bm, (19.75, C - 0.58, -9.70), (21.05, C + 0.58, -6.05), 0, bevel=0.12, shear_top=(-0.25, 0), taper=(1.1, 1.0))
    if not LOW:
        block(bm, (19.65, C - 0.66, -8.70), (21.05, C + 0.66, -7.70), 2, bevel=0.05)
    # the smart sight on the rail: housing, the hood over its screen, a sensor eye at its front
    block(bm, (12.0, C - 0.66, -2.42), (15.3, C + 0.66, -1.20), 3, bevel=0.12)
    block(bm, (11.7, C - 0.66, -1.30), (12.1, C + 0.66, -1.12), 3)
    if not LOW:
        block(bm, (15.3, C - 0.30, -2.20), (15.55, C + 0.30, -1.60), 1, bevel=0.04)
    # the smart module on the receiver's side (both sides), front sight block
    block(bm, (10.0, C + 0.78, -6.20), (13.0, C + 0.98, -5.10), 3, bevel=0.05)
    block(bm, (10.0, C - 0.98, -6.20), (13.0, C - 0.78, -5.10), 3, bevel=0.05)
    if not LOW:
        block(bm, (19.0, C - 0.30, -2.42), (19.55, C + 0.30, -1.95), 3, bevel=0.04)


def glow(bm):
    # the teal screen on the sight's back face, the red lock lamp on its top front, the sensor eye's lens (red),
    # teal strips on the side modules and the foregrip
    block(bm, (11.94, C - 0.52, -2.30), (12.02, C + 0.52, -1.42), 4)
    block(bm, (14.55, C - 0.24, -1.20), (15.05, C + 0.24, -1.04), 5)
    block(bm, (15.55, C - 0.18, -2.02), (15.6, C + 0.18, -1.78), 5)
    block(bm, (10.3, C + 0.98, -5.80), (12.7, C + 1.02, -5.62), 4)
    block(bm, (10.3, C - 1.02, -5.80), (12.7, C - 0.98, -5.62), 4)


def mag(bm):
    prism(bm, [(12.62, -12.70), (14.52, -12.70), (14.72, -6.30), (12.82, -6.30)], C - 0.50, C + 0.50, 1, bevel=0.06)
    block(bm, (12.42, C - 0.68, -13.25), (14.72, C + 0.68, -12.70), 0, bevel=0.10)


def bolt(bm):
    # the cocking handle: a rod along the receiver's top and wings at the back
    block(bm, (8.2, C - 0.22, -3.78), (10.7, C + 0.22, -3.38), 1, bevel=0.04)
    block(bm, (7.85, C - 0.80, -3.80), (8.30, C + 0.80, -3.38), 0, bevel=0.10)


def trigger(bm):
    prism(bm, [(15.15, -7.15), (15.45, -7.15), (15.75, -6.45), (15.35, -6.45)], C - 0.15, C + 0.15, 1, bevel=0.03)


def stock(bm):
    # collapsed stock: a butt plate with a lightening hole painted on, two rods along the sides
    block(bm, (7.15, C - 0.80, -6.40), (7.80, C + 0.80, -4.05), 0, bevel=0.14)
    for side in (-1, 1):
        y = C + side * 0.98
        block(bm, (7.7, y - 0.14, -4.55), (17.0, y + 0.14, -4.25), 1, bevel=0.0 if LOW else 0.04)


parts = [
    part(PFX + "frame", "pdw", frame, coll, mats),
    part(PFX + "glow", "pdw", glow, coll, mats),
    part(PFX + "mag", "car", mag, coll, mats),
    part(PFX + "bolt", "ott", bolt, coll, mats),
    part(PFX + "trigger", "Bone51", trigger, coll, mats),
    part(PFX + "stock", "calc", stock, coll, mats),
]
mz = bpy.data.objects.get(PFX + "muzzle") or bpy.data.objects.new(PFX + "muzzle", None)
if mz.name not in coll.objects:
    coll.objects.link(mz)
mz.location = (24.06, C, -3.95)
mz.empty_display_type = "SPHERE"
mz.empty_display_size = 0.3
print({p.name: tris_of(p) for p in parts}, "total", sum(tris_of(p) for p in parts))

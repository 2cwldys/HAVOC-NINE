# The KV-50 Vulture's first person gun (the insurgents' sniper rifle on Strategy maps), built in Blender over the M82 reference kit
# (../../smartpistol/build/refkit.mjs) in the v_m82 model's space at idle frame 0 (game units: x forward, y left, z up). An original design:
# no real gun or other game's gun copied. Run by run_vulture.py after smartpistol/source/blocks.py.
# LOW = True builds the lighter copy for p_/w_ (parts KUL_*).
# Parts and the donor bones they ride on (v_m82: caric the magazine, ottura the bolt, 7.5 units back in the shot, Bone49 the trigger):
#   KU_frame, KU_glow -> m82   KU_mag -> caric   KU_bolt -> ottura   KU_trigger -> Bone49
import math

import bpy
from mathutils import Vector

LOW = globals().get("LOW", False)
PFX = "KUL_" if LOW else "KU_"
C = -4.86   # the gun's centre line across (y)
B = -5.23   # the bore's height (z)
SZ = -2.95  # the scope's height (z)

coll = bpy.data.collections.get(PFX + "gun") or bpy.data.collections.new(PFX + "gun")
if coll.name not in bpy.context.scene.collection.children:
    bpy.context.scene.collection.children.link(coll)
mats = class_materials("KU")
# three paints more than blocks.py has: 7 brass, 8 rusted iron, 9 bare grey steel (0 is olive sheet, 1 gunmetal, 2 cloth, 3 sooty iron)
for _n, _c in (("brass", (0.5, 0.33, 0.12, 1)), ("rust", (0.3, 0.1, 0.05, 1)), ("bare", (0.3, 0.29, 0.27, 1))):
    _m = bpy.data.materials.get("KU_" + _n) or bpy.data.materials.new("KU_" + _n)
    _m.diffuse_color = _c
    _m.use_nodes = True
    mats.append(_m)
_block, _prism = block, prism


def block(bm, lo, hi, cls=0, bevel=0.0, **kw):
    return _block(bm, lo, hi, cls, (bevel if bevel >= 0.13 else 0.0) if LOW else bevel, **kw)


def prism(bm, outline, y0, y1, cls=0, bevel=0.0):
    return _prism(bm, outline, y0, y1, cls, (bevel if bevel >= 0.13 else 0.0) if LOW else bevel)


def tube(bm, a, b, r0, r1=None, n=8, cls=1):
    """A closed n-sided pipe from a to b, radius r0 at a and r1 at b, a flat side up."""
    r1 = r0 if r1 is None else r1
    n = (4 if n <= 6 else 6) if LOW else n
    a, b = Vector(a), Vector(b)
    d = (b - a).normalized()
    u = Vector((0, 0, 1)) if abs(d.z) < 0.9 else Vector((1, 0, 0))
    s = d.cross(u).normalized()
    u = s.cross(d)
    rings = []
    for p, r in ((a, r0), (b, r1)):
        rings.append([bm.verts.new(p + (s * math.cos(k) + u * math.sin(k)) * (r / math.cos(math.pi / n)))
                      for k in ((i + 0.5) * 2 * math.pi / n for i in range(n))])
    faces = [bm.faces.new(list(reversed(rings[0]))), bm.faces.new(rings[1])]
    for i in range(n):
        j = (i + 1) % n
        faces.append(bm.faces.new([rings[0][i], rings[0][j], rings[1][j], rings[1][i]]))
    for f in faces:
        f.material_index = cls
    return faces


def sides(bm, outline, inner, outer, cls, bevel=0.0):
    """The same plate on both sides of the gun, from inner to outer off the centre line."""
    prism(bm, outline, C + inner, C + outer, cls, bevel)
    prism(bm, outline, C - outer, C - inner, cls, bevel)


def bolts(bm, places, y, out, cls=9):
    if LOW:
        return
    for x, z in places:
        tube(bm, (x, y, z), (x, y + out, z), 0.13, 0.11, 6, cls)


def frame(bm):
    # -- receiver: a slim open trough, its floor and two cheeks; the bolt lies in it bare --
    prism(bm, [(2.6, -6.5), (15.8, -6.7), (15.8, -4.95), (2.6, -4.95)], C - 0.58, C + 0.58, 1, bevel=0.12)
    sides(bm, [(5.6, -6.2), (15.2, -6.2), (15.2, -4.45), (6.4, -4.45), (5.6, -4.9)], 0.40, 0.70, 1)
    prism(bm, [(9.9, -6.35), (14.7, -6.35), (14.2, -4.75), (10.4, -4.75)], C + 0.68, C + 0.84, 0, bevel=0.05)
    prism(bm, [(6.2, -6.1), (9.4, -6.1), (9.4, -4.9), (6.8, -4.9)], C + 0.68, C + 0.80, 8, bevel=0.04)
    if not LOW:
        prism(bm, [(6.2, -6.2), (14.7, -6.2), (14.7, -4.8), (6.8, -4.8)], C - 0.82, C - 0.68, 9, bevel=0.05)
    bolts(bm, [(10.5, -5.95), (14.0, -5.95), (13.7, -5.1), (10.8, -5.1)], C + 0.84, 0.09)
    bolts(bm, [(6.9, -5.7), (14.2, -5.9), (14.2, -5.1)], C - 0.82, -0.09, 1)
    # the trigger housing under it, the magazine's well: folded olive sheet
    prism(bm, [(4.9, -8.15), (10.3, -8.15), (10.9, -7.4), (10.9, -6.4), (4.9, -6.4)], C - 0.50, C + 0.50, 1, bevel=0.10)
    prism(bm, [(10.9, -7.9), (16.2, -7.9), (16.5, -6.4), (10.9, -6.4)], C - 0.74, C + 0.74, 0, bevel=0.12)
    # the guard: a bent rod in four pieces
    for a, b in (((7.6, -10.35), (10.0, -10.35)), ((10.0, -10.35), (10.9, -9.4)), ((10.9, -9.4), (10.75, -7.7))):
        tube(bm, (a[0], C, a[1]), (b[0], C, b[1]), 0.15, None, 6, 3)
    # -- pistol grip: cloth wound round a plank, where the donor's hand closes --
    prism(bm, [(4.35, -12.2), (6.45, -12.2), (7.45, -8.0), (5.7, -8.0)], C - 0.50, C + 0.50, 2, bevel=0.14)
    prism(bm, [(4.15, -12.5), (6.55, -12.5), (6.5, -12.05), (4.25, -12.05)], C - 0.56, C + 0.56, 3, bevel=0.06)
    # -- strut stock: two pipes and a brace to a flat butt, a cloth-wound rest for the cheek --
    tube(bm, (-7.7, C, -5.75), (3.0, C, -5.75), 0.32, None, 8, 9)
    tube(bm, (-7.6, C, -9.75), (5.2, C, -7.35), 0.24, None, 6, 1)
    tube(bm, (-4.6, C, -9.05), (-2.2, C, -5.85), 0.20, None, 6, 8)
    tube(bm, (-6.4, C, -5.55), (-0.6, C, -5.55), 0.72, None, 8, 2)
    prism(bm, [(-8.3, -10.6), (-7.5, -10.2), (-7.5, -4.8), (-8.3, -4.5)], C - 0.62, C + 0.62, 0, bevel=0.12)
    prism(bm, [(-8.75, -10.75), (-8.3, -10.7), (-8.3, -4.4), (-8.75, -4.45)], C - 0.66, C + 0.66, 3, bevel=0.08)
    # -- forend: a plank under the barrel, wound with cloth, in the donor's left hand; a sheet nose --
    prism(bm, [(16.3, -6.95), (26.4, -6.55), (26.9, -6.1), (26.9, -5.1), (16.3, -5.0)], C - 0.72, C + 0.72, 2, bevel=0.14)
    prism(bm, [(26.7, -6.6), (28.3, -6.2), (28.3, -4.75), (26.7, -4.65)], C - 0.80, C + 0.80, 8, bevel=0.12)
    # -- the barrel: three pipes of different width, screwed and welded end to end --
    tube(bm, (15.4, C, B), (28.6, C, B), 0.56, None, 8, 1)
    tube(bm, (28.2, C, B), (38.6, C, B), 0.46, None, 8, 9)
    tube(bm, (38.4, C, B), (52.4, C, B), 0.36, None, 8, 1)
    for x0, x1, r, k in ((30.2, 31.2, 0.66, 3), (37.9, 39.3, 0.66, 8)):
        tube(bm, (x0, C, B), (x1, C, B), r, None, 6, k)
    # a stiffening rod slung under it on two clamps
    tube(bm, (28.0, C, -6.35), (45.6, C, -6.05), 0.15, None, 6, 8)
    for x in () if LOW else (36.0, 45.0):
        block(bm, (x, C - 0.24, -6.42), (x + 0.5, C + 0.24, -4.80), 3)
    # -- the brake: a slab of plate on edge, cut through twice, welded on --
    if not LOW:
        tube(bm, (51.4, C, B), (52.6, C, B), 0.58, None, 8, 9)
    prism(bm, [(52.4, -6.35), (53.0, -6.55), (56.2, -6.55), (56.2, -3.95), (53.0, -3.95), (52.4, -4.15)], C - 0.46, C + 0.46, 1, bevel=0.12)
    for x in (53.3, 54.8):
        block(bm, (x, C - 0.62, -6.35), (x + 0.65, C + 0.62, -4.15), 8 if x < 54 else 3)
    tube(bm, (56.2, C, B), (56.24, C, B), 0.26, None, 6 if LOW else 8, 6)
    # -- the scope: an eyepiece, tube and bell that never belonged together, held on two stilts by strap clamps --
    tube(bm, (8.4, C, SZ), (17.4, C, SZ), 0.50, None, 8, 9)
    tube(bm, (7.0, C, SZ), (8.5, C, SZ), 0.80, 0.84, 10, 3)
    tube(bm, (8.5, C, SZ), (9.2, C, SZ), 0.84, 0.55, 10, 3)
    tube(bm, (16.8, C, SZ), (18.2, C, SZ), 0.55, 1.12, 10, 0)
    tube(bm, (18.2, C, SZ), (21.2, C, SZ), 1.12, 1.16, 10, 0)
    tube(bm, (21.2, C, SZ), (21.24, C, SZ), 0.95, None, 6 if LOW else 10, 6)
    if not LOW:
        tube(bm, (12.6, C, SZ), (12.6, C, SZ + 0.95), 0.36, 0.32, 6, 3)          # the height knob
    for x in (9.9, 14.6):
        sides(bm, [(x - 0.35, -4.7), (x + 0.75, -4.7), (x + 0.55, SZ), (x - 0.15, SZ)], 0.42, 0.60, 3)
        tube(bm, (x - 0.12, C, SZ), (x + 0.52, C, SZ), 0.64, None, 8, 8)
    if not LOW:
        tube(bm, (12.6, C, SZ), (12.6, C + 0.95, SZ), 0.34, 0.30, 6, 1)      # and the side one
        for x in (9.9, 14.6):
            block(bm, (x - 0.05, C + 0.50, SZ - 0.12), (x + 0.45, C + 0.92, SZ + 0.14), 9)
            tube(bm, (x + 0.2, C + 0.70, SZ - 0.32), (x + 0.2, C + 0.70, SZ + 0.34), 0.11, None, 6, 1)
        # a strap of cloth round the bell
        tube(bm, (18.9, C, SZ), (19.7, C, SZ), 1.22, None, 10, 2)
        # the battery box of the scope's lamp, taped to the left cheek, and its wire
        tube(bm, (11.6, C + 0.92, -4.75), (12.3, C + 0.72, -3.35), 0.06, None, 4, 6)
        # weld plates where the strut meets the butt
        sides(bm, [(-7.7, -9.9), (-6.3, -9.6), (-7.7, -8.3)], 0.20, 0.34, 8)
    block(bm, (10.9, C + 0.80, -5.35), (12.9, C + 1.08, -4.62), 3, bevel=0.06)
    # -- a rag knotted round the barrel ahead of the forend, its two tails hanging --
    tube(bm, (32.6, C, B), (34.6, C, B), 0.60, 0.56, 6 if LOW else 8, 2)
    prism(bm, [(32.9, -7.9), (33.3, -8.15), (33.9, -5.6), (33.1, -5.6)], C + 0.30, C + 0.40, 2)
    if not LOW:
        prism(bm, [(33.9, -7.2), (34.5, -7.0), (34.3, -5.6), (33.6, -5.6)], C - 0.42, C - 0.32, 2)


def glow(bm):
    # the eyepiece's glass, a lamp on the battery box
    tube(bm, (6.94, C, SZ), (6.98, C, SZ), 0.66, None, 6 if LOW else 10, 4)
    block(bm, (10.86, C + 0.86, -5.12), (10.90, C + 1.02, -4.86), 5)
    block(bm, (11.15, C + 1.08, -5.12), (11.5, C + 1.10, -4.86), 5)


def mag(bm):
    # a long box bent from sheet, a rusted base, a strap; the donor's hand takes it by its foot
    prism(bm, [(11.7, -12.0), (15.5, -11.7), (15.7, -6.7), (11.6, -6.7)], C - 0.56, C + 0.56, 1, bevel=0.10)
    prism(bm, [(11.45, -12.55), (15.75, -12.2), (15.7, -11.6), (11.45, -11.95)], C - 0.68, C + 0.68, 8, bevel=0.08)
    prism(bm, [(11.55, -9.7), (15.75, -9.5), (15.75, -8.9), (11.55, -9.1)], C - 0.64, C + 0.64, 9, bevel=0.0)


def bolt(bm):
    # a bare steel bolt in the open trough, its handle cranked down on the right, a ball of brass on it
    tube(bm, (6.9, C, -4.55), (13.2, C, -4.55), 0.30, None, 8, 9)
    tube(bm, (6.3, C, -4.55), (7.2, C, -4.55), 0.38, None, 8, 3)
    tube(bm, (7.9, C, -4.42), (7.7, C - 1.15, -4.35), 0.15, None, 6, 9)
    if not LOW:   # the w_ gun lies on this side: a short handle, so that it lies flat
        tube(bm, (7.7, C - 1.08, -4.40), (7.4, C - 1.75, -5.25), 0.15, None, 6, 9)
        tube(bm, (7.5, C - 1.6, -5.05), (7.25, C - 2.0, -5.60), 0.34, 0.26, 6, 7)


def trigger(bm):
    prism(bm, [(8.75, -9.5), (9.05, -9.55), (9.45, -7.95), (8.85, -7.95)], C - 0.14, C + 0.14, 3)


parts = [
    part(PFX + "frame", "m82", frame, coll, mats),
    part(PFX + "glow", "m82", glow, coll, mats),
    part(PFX + "mag", "caric", mag, coll, mats),
    part(PFX + "bolt", "ottura", bolt, coll, mats),
    part(PFX + "trigger", "Bone49", trigger, coll, mats),
]
if LOW:
    # the butt a fifth shorter in another player's hands, so that it does not come out through his shoulder
    for v in parts[0].data.vertices:
        if v.co.x < -3.0:
            v.co.x = -3.0 + (v.co.x - -3.0) * 0.8
mz = bpy.data.objects.get(PFX + "muzzle") or bpy.data.objects.new(PFX + "muzzle", None)
if mz.name not in coll.objects:
    coll.objects.link(mz)
mz.location = (56.24, C, B)
print({p.name: tris_of(p) for p in parts}, "total", sum(tris_of(p) for p in parts))

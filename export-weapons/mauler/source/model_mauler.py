# The KV-12 Mauler's first person gun (the insurgents' light machine gun on Strategy maps), built in Blender over the M60 reference kit
# (../../smartpistol/build/refkit.mjs) in the v_m60 model's space at idle frame 0 (game units: x forward, y left, z up). An original design:
# no real gun or other game's gun copied. Run by run_mauler.py after smartpistol/source/blocks.py.
# LOW = True builds the lighter copy for p_/w_ (parts KML_*).
# Parts and the donor bones they ride on (v_m60: cover the feed cover, hinged at its front; bullet1..7 the belt, from the cover's edge
# down to the box; trigg the trigger):
#   KM_frame, KM_glow -> m60   KM_cover -> cover   KM_round1..7 -> bullet1..7   KM_trigger -> trigg   KM_box, KM_boxglow -> bullet7
# The ammunition box rides on the belt's last bone, so that the reload (build/anims.mjs) can take the box and its belt away and bring new ones.
# The donor's own animations swing the bullet bones about: this gun must keep its own.
import math

import bpy
from mathutils import Vector

LOW = globals().get("LOW", False)
PFX = "KML_" if LOW else "KM_"
C = -2.86   # the gun's centre line across (y)
B = -3.12   # the bore's height (z)
G = -2.74   # the two grips' centre line (the donor's hands close a little to the left)

coll = bpy.data.collections.get(PFX + "gun") or bpy.data.collections.new(PFX + "gun")
if coll.name not in bpy.context.scene.collection.children:
    bpy.context.scene.collection.children.link(coll)
mats = class_materials("KM")
# three paints more than blocks.py has: 7 brass, 8 rusted iron, 9 bare grey steel (0 is olive sheet, 1 gunmetal, 2 cloth, 3 sooty iron)
for _n, _c in (("brass", (0.5, 0.33, 0.12, 1)), ("rust", (0.3, 0.1, 0.05, 1)), ("bare", (0.3, 0.29, 0.27, 1))):
    _m = bpy.data.materials.get("KM_" + _n) or bpy.data.materials.new("KM_" + _n)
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
    # -- receiver: a gunmetal box, mismatched plates bolted over it (olive, bare steel, a rusted patch) --
    # its high part and the cover end at x 4.5 and a low tail goes on to the stock: what is nearer than four units is cut off by the
    # game's near plane, and nothing there may stand high enough to be seen cut open
    prism(bm, [(4.5, -4.75), (14.4, -4.75), (14.4, -2.82), (4.5, -2.82)], C - 0.62, C + 0.62, 1, bevel=0.12)
    prism(bm, [(-0.4, -4.75), (4.7, -4.75), (4.7, -3.55), (0.4, -3.0), (-0.4, -3.0)], C - 0.58, C + 0.58, 1, bevel=0.10)
    prism(bm, [(-0.1, -4.6), (3.9, -4.6), (4.35, -4.2), (4.35, -3.7), (-0.1, -3.15)], C + 0.52, C + 0.76, 0, bevel=0.06)
    prism(bm, [(8.3, -4.55), (12.2, -4.55), (12.2, -2.75), (8.3, -2.75)], C + 0.56, C + 0.78, 9, bevel=0.05)
    prism(bm, [(4.65, -4.6), (6.4, -4.6), (6.9, -4.1), (6.9, -2.95), (4.65, -2.95)], C - 0.80, C - 0.56, 0, bevel=0.06)
    prism(bm, [(-0.1, -4.6), (4.4, -4.6), (4.4, -3.7), (-0.1, -3.15)], C - 0.76, C - 0.52, 8, bevel=0.06)
    prism(bm, [(7.2, -4.5), (12.6, -4.3), (12.6, -2.8), (7.2, -2.95)], C - 0.78, C - 0.56, 8, bevel=0.05)
    bolts(bm, [(0.3, -4.3), (0.3, -3.5), (3.9, -3.95), (3.6, -4.3)], C + 0.76, 0.09)
    bolts(bm, [(8.7, -4.2), (8.7, -3.1), (11.8, -3.1), (11.8, -4.2)], C + 0.78, 0.09, 1)
    bolts(bm, [(0.3, -4.3), (0.3, -3.5)], C - 0.76, -0.09)
    bolts(bm, [(5.0, -3.25), (6.4, -3.25), (7.6, -4.2), (12.2, -3.1), (12.2, -4.05)], C - 0.80, -0.09)
    # the cocking handle on the right: a bent rod with a pipe knob
    if not LOW:
        block(bm, (4.4, C - 0.92, -3.75), (6.6, C - 0.78, -3.45), 3)
    if not LOW:
        tube(bm, (5.0, C - 0.85, -3.6), (4.8, C - 1.55, -3.6), 0.16, None, 6, 9)
    # -- pistol grip: iron core, cloth wound round it, where the donor's hand closes --
    prism(bm, [(2.75, -8.45), (4.7, -8.45), (5.15, -4.75), (3.5, -4.75)], G - 0.46, G + 0.46, 2, bevel=0.12)
    prism(bm, [(2.6, -8.75), (4.85, -8.75), (4.75, -8.35), (2.65, -8.35)], G - 0.54, G + 0.54, 3, bevel=0.06)
    # the guard, a bent strap
    prism(bm, [(4.7, -7.3), (6.9, -7.3), (6.9, -7.08), (4.7, -7.08)], G - 0.26, G + 0.26, 3)
    prism(bm, [(6.75, -7.3), (7.0, -7.1), (7.0, -4.75), (6.75, -4.75)], G - 0.26, G + 0.26, 3)
    # -- stock: a spring over a rod between the receiver and a welded box of a butt --
    tube(bm, (-3.4, C, -3.35), (-0.3, C, -3.35), 0.34, None, 8, 1)
    if LOW:
        tube(bm, (-2.6, C, -3.35), (-0.7, C, -3.35), 0.52, None, 8, 9)
    else:
        for i in range(6):
            tube(bm, (-2.72 + i * 0.36, C, -3.35), (-2.54 + i * 0.36, C, -3.35), 0.56, None, 8, 9)
    tube(bm, (-3.2, C, -4.95), (-0.1, C, -4.35), 0.22, None, 6, 3)
    prism(bm, [(-5.2, -6.6), (-3.1, -5.5), (-2.8, -4.9), (-2.8, -2.75), (-5.2, -2.35)], C - 0.60, C + 0.60, 0, bevel=0.14)
    prism(bm, [(-5.65, -6.9), (-5.2, -6.8), (-5.2, -2.2), (-5.65, -2.25)], C - 0.72, C + 0.72, 3, bevel=0.10)
    # -- forend: a sheet trough under the jacket, over the left hand --
    prism(bm, [(12.4, -4.95), (20.2, -4.95), (20.8, -4.3), (20.8, -3.9), (12.4, -3.9)], C - 0.72, C + 0.72, 0, bevel=0.12)
    # the front grip: a pipe wound with cloth, a cap on its end
    tube(bm, (17.05, G + 0.03, -8.35), (17.55, G, -4.9), 0.62, 0.68, 8, 2)
    if not LOW:
        tube(bm, (17.0, G + 0.03, -8.75), (17.08, G + 0.03, -8.3), 0.60, 0.70, 8, 3)
    # -- the barrel in its jacket: a fat pipe with cooling fins, a clamp, the bare barrel, a flared slab of a flash hider --
    tube(bm, (13.9, C, B), (22.0, C, B), 0.74, None, 10, 1)
    if not LOW:
        tube(bm, (13.7, C, B), (14.5, C, B), 0.98, None, 10, 3)
    for i in range(3 if LOW else 7):
        x = 15.1 + i * (2.1 if LOW else 0.92)
        tube(bm, (x, C, B), (x + (0.8 if LOW else 0.36), C, B), 1.0, None, 10, 8 if i in (2, 5) and not LOW else 1)
    tube(bm, (21.6, C, B), (22.3, C, B), 0.90, None, 10, 9)
    tube(bm, (22.0, C, B), (24.6, C, B), 0.42, None, 8, 3)
    tube(bm, (24.2, C, B), (25.2, C, B), 0.50, 0.86, 8, 1)
    tube(bm, (25.2, C, B), (26.6, C, B), 0.86, 0.80, 8, 1)
    tube(bm, (26.6, C, B), (26.64, C, B), 0.44, None, 6 if LOW else 8, 6)
    # the gas pipe under it
    tube(bm, (20.6, C, -4.28), (23.7, C, -4.28), 0.30, None, 6, 8)
    if not LOW:
        block(bm, (23.2, C - 0.2, -4.3), (23.7, C + 0.2, -3.4), 3)
    # -- the bipod, folded back along both sides of the jacket: a bolted yoke, two pipe legs, flat feet --
    block(bm, (21.65, C - 1.25, -4.35), (22.25, C + 1.25, -3.75), 3, bevel=0.12)
    for s in (-1, 1):
        tube(bm, (21.95, C + s * 1.18, -4.05), (14.6, C + s * 1.12, -4.22), 0.19, None, 6, 9)
        if not LOW:
            tube(bm, (18.6, C + s * 1.16, -4.13), (17.2, C + s * 1.14, -4.16), 0.27, None, 6, 8)
        if not LOW:
            block(bm, (13.9, C + s * 1.12 - 0.12, -4.62), (14.7, C + s * 1.12 + 0.12, -3.85), 3)
    # -- the pipe carry handle, bent over to the left, cloth on its bar (ahead of the cover's hinge, so that the cover clears it) --
    a0, a1 = (10.0, C + 0.25, -2.85), (10.3, C + 0.75, -1.50)
    b1, b0 = (13.3, C + 0.75, -1.50), (13.6, C + 0.25, -2.85)
    tube(bm, a0, a1, 0.15, None, 6, 1)
    tube(bm, (10.15, C + 0.75, -1.50), (13.45, C + 0.75, -1.50), 0.16, None, 6, 1)
    tube(bm, b1, b0, 0.15, None, 6, 1)
    if not LOW:
        tube(bm, (10.75, C + 0.75, -1.50), (12.85, C + 0.75, -1.50), 0.25, None, 8, 2)
    # -- the sights: the gauge's housing is the rear one, a bent plate with a slot the front --
    block(bm, (9.15, C - 0.52, -2.85), (9.75, C + 0.10, -1.55), 3, bevel=0.10)
    prism(bm, [(21.65, -2.35), (22.25, -2.35), (22.1, -1.35), (21.85, -1.35)], C - 0.09, C + 0.09, 3)
    if not LOW:
        # what the ammunition box hangs from; a sling ring, welds' corner plates on the butt
        block(bm, (8.0, C - 0.5, -5.05), (11.6, C + 0.5, -4.7), 3)
        prism(bm, [(-4.9, -5.2), (-3.4, -4.6), (-3.4, -3.3), (-4.9, -3.1)], C + 0.58, C + 0.70, 8)
        prism(bm, [(-4.9, -5.2), (-3.4, -4.6), (-3.4, -3.3), (-4.9, -3.1)], C - 0.70, C - 0.58, 9)
        bolts(bm, [(-4.55, -4.8), (-3.7, -4.45), (-3.7, -3.6), (-4.55, -3.45)], C + 0.70, 0.08)
        block(bm, (12.9, C + 0.70, -4.75), (13.4, C + 0.86, -4.15), 3)



def box(bm):
    # -- the ammunition box: olive sheet, a rusted strap round it, a lid, its chute up to the belt on the left --
    y0, y1 = -4.25, -1.32
    prism(bm, [(7.35, -8.7), (12.1, -8.7), (12.45, -8.35), (12.45, -5.25), (7.2, -5.25), (7.2, -8.5)], y0, y1, 0, bevel=0.14)
    block(bm, (7.05, y0 - 0.10, -5.40), (12.6, y1 + 0.10, -5.0), 9, bevel=0.06)
    block(bm, (10.55, y0 - 0.07, -8.78), (11.15, y1 + 0.07, -5.35), 8)
    # the chute: an open trough of sheet, a floor and two cheeks
    prism(bm, [(4.75, -4.95), (7.6, -5.35), (7.6, -5.05), (4.75, -4.72)], -2.30, -0.98, 0)
    if not LOW:
        prism(bm, [(7.85, -5.3), (8.35, -5.35), (8.35, -3.9), (7.95, -3.9)], -2.30, -1.02, 0)
    prism(bm, [(4.72, -4.95), (7.9, -5.3), (7.9, -4.55), (4.72, -4.35)], -1.10, -0.98, 0)
    if not LOW:
        # the lid's latch, the box's bolts
        block(bm, (8.3, y1 + 0.05, -5.75), (9.0, y1 + 0.17, -5.05), 3)
        bolts(bm, [(7.7, -5.7), (12.0, -5.7), (7.7, -8.25), (11.85, -8.25)], y1, 0.09)
        bolts(bm, [(7.7, -5.7), (12.0, -5.7), (7.7, -8.25), (11.85, -8.25)], y0, -0.09)


def boxglow(bm):
    # a lamp on the ammunition box's lid
    block(bm, (11.55, -1.24, -5.32), (12.15, -1.19, -5.10), 4)


def glow(bm):
    # the gauge that faces the shooter
    tube(bm, (9.12, C - 0.21, -2.02), (9.16, C - 0.21, -2.02), 0.23, None, 8, 4)


def cover(bm):
    # olive sheet over the feed, hinge ears at the front, a latch at the back; widened over the belt
    prism(bm, [(4.55, -2.80), (8.35, -2.80), (8.35, -2.25), (7.7, -2.08), (4.9, -2.08), (4.55, -2.3)], C - 0.70, C + 0.70, 0, bevel=0.07)
    prism(bm, [(4.7, -2.42), (8.1, -2.42), (8.1, -2.14), (4.7, -2.14)], C + 0.6, C + 1.06, 9, bevel=0.05)
    block(bm, (5.0, C - 0.62, -2.12), (7.4, C + 0.42, -2.0), 8, bevel=0.03)
    tube(bm, (8.3, C - 0.78, -2.42), (8.3, C + 0.78, -2.42), 0.24, None, 8, 3)
    if not LOW:
        for x, y in ((5.3, C - 0.42), (5.3, C + 0.22), (7.05, C - 0.42), (7.05, C + 0.22)):
            tube(bm, (x, y, -2.02), (x, y, -1.94), 0.11, None, 6, 9)
        # under it, seen when it stands open: the feed's two pawls and a slide
        block(bm, (4.8, C - 0.34, -2.98), (7.6, C + 0.34, -2.78), 9)
        block(bm, (5.1, C - 0.52, -3.06), (6.2, C + 0.52, -2.90), 3)
        block(bm, (4.38, C - 0.36, -2.70), (4.62, C + 0.36, -2.2), 3, bevel=0.05)


def round_at(y, z):
    def make(bm):
        if LOW:
            prism(bm, [(5.02, z - 0.15), (7.0, z - 0.15), (7.72, z), (7.0, z + 0.15), (5.02, z + 0.15)], y - 0.15, y + 0.15, 7)
            return
        # a fat cartridge lying along the gun: rim, case, bullet, and its link
        tube(bm, (5.02, y, z), (7.0, y, z), 0.150, 0.145, 6, 7)
        tube(bm, (7.0, y, z), (7.72, y, z), 0.10, 0.03, 6, 9)
        block(bm, (5.75, y - 0.17, z - 0.17), (6.25, y + 0.17, z + 0.17), 3)
    return make


def trigger(bm):
    prism(bm, [(5.15, -6.15), (5.4, -6.15), (5.75, -4.7), (5.2, -4.7)], G - 0.13, G + 0.13, 3)


# the belt: the seven rounds' places at idle (measured on v_m60)
ROUNDS = [(-2.22, -2.59), (-1.94, -2.83), (-1.65, -3.01), (-1.45, -3.29), (-1.37, -3.64), (-1.345, -4.00), (-1.34, -4.35)]
parts = [
    part(PFX + "frame", "m60", frame, coll, mats),
    part(PFX + "glow", "m60", glow, coll, mats),
    part(PFX + "box", "bullet7", box, coll, mats),
    part(PFX + "boxglow", "bullet7", boxglow, coll, mats),
    part(PFX + "cover", "cover", cover, coll, mats),
    part(PFX + "trigger", "trigg", trigger, coll, mats),
]
parts += [part(PFX + "round%d" % (i + 1), "bullet%d" % (i + 1), round_at(y, z), coll, mats) for i, (y, z) in enumerate(ROUNDS)]
if LOW:
    # the butt a fifth shorter in another player's hands, so that it does not come out through his shoulder
    for v in parts[0].data.vertices:
        if v.co.x < -2.8:
            v.co.x = -2.8 + (v.co.x - -2.8) * 0.8
mz = bpy.data.objects.get(PFX + "muzzle") or bpy.data.objects.new(PFX + "muzzle", None)
if mz.name not in coll.objects:
    coll.objects.link(mz)
mz.location = (26.64, C, B)
print({p.name: tris_of(p) for p in parts}, "total", sum(tris_of(p) for p in parts))

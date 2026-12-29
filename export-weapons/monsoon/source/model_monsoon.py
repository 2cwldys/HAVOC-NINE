# The HR-9 Monsoon's first person gun (the MSR's light machine gun on Strategy maps), built in Blender over the M60 reference kit
# (../../smartpistol/build/refkit.mjs) in the v_m60 model's space at idle frame 0 (game units: x forward, y left, z up). An original
# design, the Halcyon's big sister: no real gun or other game's gun copied. Run by run_monsoon.py after smartpistol/source/blocks.py.
# LOW = True builds the lighter copy for p_/w_ (parts HML_*).
# Parts and the donor bones they ride on (v_m60: cover the feed cover, hinged at its front; bullet1..bullet7 the belt; trigg the trigger):
#   HM_frame, HM_front -> m60   HM_glow -> m60   HM_cover -> cover   HM_coverglow -> cover   HM_trigger -> trigg
#   HM_round1..7 -> bullet1..7   HM_box, HM_boxglow -> bullet7
# The ammunition box rides on the belt's last bone, so that the reload (build/anims.mjs) can take the box and its belt away and bring new ones.
# The donor's own animations swing the bullet bones about: this gun must keep its own.
import bpy
import math

LOW = globals().get("LOW", False)
PFX = "HML_" if LOW else "HM_"
C = -2.85   # the gun's centre line across (y)
B = -3.10   # the bore's height (z)

coll = bpy.data.collections.get(PFX + "gun") or bpy.data.collections.new(PFX + "gun")
if coll.name not in bpy.context.scene.collection.children:
    bpy.context.scene.collection.children.link(coll)
mats = class_materials("HM")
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
    # -- receiver: a dark core, long pale plates. Its high part ends at x 4.6 and a low tail goes on to
    # the stock: what is nearer than four units is cut off by the game's near plane, and nothing there may stand high enough to be seen cut open --
    prism(bm, [(4.6, -4.7), (9.9, -4.7), (9.9, -2.75), (5.15, -2.75), (4.6, -3.1)], C - 0.66, C + 0.66, 1, bevel=0.12)
    prism(bm, [(-0.6, -4.68), (4.9, -4.68), (4.9, -3.72), (-0.4, -4.0)], C - 0.62, C + 0.62, 1, bevel=0.10)
    sides(bm, [(4.7, -4.5), (5.3, -4.5), (5.85, -3.9), (5.85, -2.95), (5.25, -2.95), (4.7, -3.4)], 0.58, 0.86, 0, bevel=0.10)
    sides(bm, [(0.0, -4.5), (4.5, -4.5), (4.5, -3.85), (0.0, -4.1)], 0.54, 0.80, 0, bevel=0.08)
    prism(bm, [(6.2, -4.45), (9.2, -4.45), (9.2, -2.95), (6.2, -2.95)], C - 0.86, C - 0.58, 0, bevel=0.10)
    # -- pistol grip, where the donor's hand closes --
    prism(bm, [(2.75, -7.85), (4.7, -8.55), (5.1, -4.6), (3.3, -4.6)], C - 0.52, C + 0.52, 1, bevel=0.12)
    sides(bm, [(3.1, -7.75), (4.45, -8.15), (4.85, -5.3), (3.65, -5.3)], 0.52, 0.60, 2, bevel=0.03)
    # trigger guard
    block(bm, (4.7, C - 0.26, -6.95), (6.9, C + 0.26, -6.68), 1, bevel=0.05)
    prism(bm, [(6.6, -6.95), (6.95, -6.95), (6.95, -4.6), (6.6, -4.6)], C - 0.26, C + 0.26, 1, bevel=0.05)
    # -- stock: a pale beam over an open triangle, a dark strut, a rubber pad --
    prism(bm, [(-4.9, -4.35), (-0.3, -4.62), (0.5, -4.3), (0.2, -3.70), (-4.9, -3.15)], C - 0.56, C + 0.56, 0, bevel=0.14)
    prism(bm, [(-4.9, -6.7), (-4.0, -6.7), (0.3, -4.85), (0.3, -4.3), (-4.9, -6.0)], C - 0.44, C + 0.44, 1, bevel=0.10)
    block(bm, (-5.4, C - 0.62, -7.0), (-4.8, C + 0.62, -3.0), 2, bevel=0.14)
    # -- the feed tray's lips on the left, the belt lies between them --
    block(bm, (5.9, C + 0.5, -4.55), (6.15, C + 1.10, -2.80), 1, bevel=0.05)
    block(bm, (8.45, C + 0.5, -4.70), (8.75, C + 1.25, -2.80), 1, bevel=0.05)
    if not LOW:
        for s in (-1, 1):   # the selector
            a, b = C + s * 0.64, C + s * 0.80
            prism(bm, [(4.0, -4.68), (4.7, -4.68), (4.7, -4.44), (4.0, -4.44)], min(a, b), max(a, b), 3, bevel=0.03)
        # the cocking handle on the right, the hinge's pin at the cover's front, the sling eye
        block(bm, (5.3, C - 1.30, -3.9), (5.75, C - 0.7, -3.5), 2, bevel=0.06)
        block(bm, (8.55, C - 0.80, -2.80), (9.05, C + 0.80, -2.38), 1, bevel=0.08)
        block(bm, (-4.7, C - 0.14, -7.1), (-4.1, C + 0.14, -6.5), 1, bevel=0.03)



def box(bm):
    # -- the sealed ceramic ammunition box under the receiver: pale shell, dark lid and foot, a window's frame on each side --
    prism(bm, [(7.55, -8.3), (11.0, -8.3), (12.0, -7.4), (12.0, -5.05), (7.3, -5.05), (7.3, -8.0)], C - 1.08, C + 1.08, 0, bevel=0.20)
    block(bm, (7.15, C - 1.16, -5.25), (12.15, C + 1.16, -4.62), 1, bevel=0.10)
    block(bm, (7.9, C - 0.86, -8.55), (10.8, C + 0.86, -8.2), 2, bevel=0.08)
    sides(bm, [(8.1, -7.2), (11.2, -7.2), (11.2, -5.85), (8.1, -5.85)], 1.02, 1.17, 1, bevel=0.05)
    if not LOW:   # its latch
        block(bm, (12.0, C - 0.34, -5.9), (12.35, C + 0.34, -5.1), 1, bevel=0.06)


def front(bm):
    # -- handguard: a dark core, a long pale shell on each side and a roof over it, a rubber keel over the left hand --
    prism(bm, [(9.8, -4.6), (19.8, -4.6), (20.8, -3.9), (20.8, -2.6), (9.8, -2.6)], C - 0.66, C + 0.66, 1, bevel=0.14)
    sides(bm, [(9.5, -4.4), (19.6, -4.4), (21.4, -3.35), (21.4, -2.85), (9.9, -2.85), (9.5, -3.3)], 0.60, 0.96, 0, bevel=0.12)
    prism(bm, [(9.7, -2.8), (21.9, -2.8), (21.0, -2.32), (10.2, -2.32)], C - 0.62, C + 0.62, 0, bevel=0.14)
    block(bm, (12.6, C - 0.56, -4.95), (19.2, C + 0.56, -4.5), 2, bevel=0.10)
    # -- the foregrip in the donor's left hand --
    prism(bm, [(16.45, -7.95), (17.9, -8.1), (18.35, -4.8), (17.0, -4.8)], C - 0.42, C + 0.46, 2, bevel=0.12)
    prism(bm, [(16.25, -8.45), (17.95, -8.6), (18.0, -8.0), (16.3, -7.85)], C - 0.50, C + 0.54, 0, bevel=0.10)
    # -- barrel, its gas block with the front sight, the long brake --
    rod(bm, 21.0, 25.0, B, 0.34, 1)
    block(bm, (22.1, C - 0.44, -3.75), (23.2, C + 0.44, -2.60), 1, bevel=0.12)
    prism(bm, [(22.25, -2.65), (23.1, -2.65), (22.9, -1.55), (22.6, -1.55)], C - 0.10, C + 0.10, 3)
    rod(bm, 24.9, 25.4, B, 0.36, 1, r1=0.54)
    rod(bm, 25.4, 27.1, B, 0.54, 1)
    # -- the bipod, folded forward under the barrel: a yoke, two legs, their feet --
    block(bm, (20.6, C - 0.62, -4.62), (21.5, C + 0.62, -4.0), 1, bevel=0.10)
    sides(bm, [(21.0, -4.62), (25.6, -4.42), (25.6, -4.08), (21.0, -4.16)], 0.26, 0.56, 3, bevel=0.06)
    sides(bm, [(25.4, -4.72), (26.3, -4.60), (26.1, -4.0), (25.4, -4.0)], 0.20, 0.62, 0, bevel=0.06)
    # -- the carry handle: two slim legs and a grip bar, high over the handguard's back --
    prism(bm, [(10.0, -2.4), (10.8, -2.4), (11.3, -1.3), (10.75, -1.3)], C - 0.22, C + 0.22, 1, bevel=0.05)
    prism(bm, [(14.2, -2.4), (15.0, -2.4), (14.1, -1.3), (13.6, -1.3)], C - 0.22, C + 0.22, 1, bevel=0.05)
    prism(bm, [(10.5, -1.48), (14.2, -1.48), (13.8, -1.06), (10.9, -1.06)], C - 0.32, C + 0.32, 0, bevel=0.12)


def glow(bm):
    # a strip along each side of the handguard, one on the receiver, a pip on the front sight
    sides(bm, [(12.2, -4.22), (18.6, -4.22), (18.85, -4.06), (12.2, -4.06)], 0.96, 0.985, 4)
    sides(bm, [(1.2, -4.30), (4.2, -4.30), (4.2, -4.14), (1.2, -4.14)], 0.80, 0.825, 4)
    block(bm, (22.44, C - 0.10, -1.85), (22.54, C + 0.10, -1.62), 4)


def cover(bm):
    # the feed cover: a pale armoured lid, its dark spine; it swings up on the hinge at its front
    prism(bm, [(4.7, -2.78), (8.4, -2.78), (8.4, -2.36), (7.7, -2.02), (5.9, -2.02), (4.7, -2.62)], C - 0.82, C + 0.82, 0, bevel=0.075)
    block(bm, (5.95, C - 0.30, -2.05), (7.6, C + 0.30, -1.88), 3, bevel=0.05)
    if not LOW:
        block(bm, (4.95, C - 0.30, -2.62), (5.35, C + 0.30, -2.24), 1, bevel=0.06)   # the latch at its back
        block(bm, (5.3, C - 0.5, -2.95), (7.8, C + 0.5, -2.74), 1, bevel=0.05)        # the feed pawls' plate under it


def coverglow(bm):
    block(bm, (5.70, C - 0.30, -2.14), (5.86, C + 0.30, -2.0), 4)


def cartridge(k):
    """The belt's k-th round (0 under the cover, 6 at the box's lid): a brass case, a dark tip, its link. It lies along the gun."""
    y, z = [(0.30, -2.72), (0.62, -2.82), (0.86, -3.05), (0.96, -3.36), (0.98, -3.70), (0.98, -4.04), (0.98, -4.38)][k]
    def build(bm):
        if LOW:
            _block(bm, (6.25, C + y - 0.14, z - 0.14), (8.2, C + y + 0.14, z + 0.14), 6)
            return
        n = 8
        cs = [(6.25, 0.155, 6), (7.55, 0.155, 6), (7.75, 0.095, 6), (8.35, 0.03, 1)]
        rings = [[bm.verts.new((x, C + y + r * math.cos(i * 2 * math.pi / n), z + r * math.sin(i * 2 * math.pi / n))) for i in range(n)]
                 for x, r, _ in cs]
        bm.faces.new(rings[0]).material_index = 6
        bm.faces.new(rings[-1]).material_index = 1
        for (a, b), (_, _, c) in zip(zip(rings, rings[1:]), cs[1:]):
            for i in range(n):
                bm.faces.new([a[i], a[(i + 1) % n], b[(i + 1) % n], b[i]]).material_index = c
        block(bm, (6.75, C + y - 0.18, z - 0.18), (7.15, C + y + 0.18, z + 0.18), 1)
    return build


def boxglow(bm):
    # the rounds seen through the box's window, both sides
    sides(bm, [(8.3, -7.0), (11.0, -7.0), (11.0, -6.05), (8.3, -6.05)], 1.17, 1.185, 5)


def trigger(bm):
    prism(bm, [(5.2, -6.05), (5.5, -6.05), (5.75, -4.6), (5.25, -4.6)], C - 0.13, C + 0.13, 1, bevel=0.03)


parts = [
    part(PFX + "frame", "m60", frame, coll, mats),
    part(PFX + "front", "m60", front, coll, mats),
    part(PFX + "glow", "m60", glow, coll, mats),
    part(PFX + "cover", "cover", cover, coll, mats),
    part(PFX + "coverglow", "cover", coverglow, coll, mats),
    part(PFX + "box", "bullet7", box, coll, mats),
    part(PFX + "boxglow", "bullet7", boxglow, coll, mats),
    part(PFX + "trigger", "trigg", trigger, coll, mats),
] + [part(PFX + "round%d" % (k + 1), "bullet%d" % (k + 1), cartridge(k), coll, mats) for k in range(7)]
mz = bpy.data.objects.get(PFX + "muzzle") or bpy.data.objects.new(PFX + "muzzle", None)
if mz.name not in coll.objects:
    coll.objects.link(mz)
mz.location = (27.1, C, B)
print({p.name: tris_of(p) for p in parts}, "total", sum(tris_of(p) for p in parts))

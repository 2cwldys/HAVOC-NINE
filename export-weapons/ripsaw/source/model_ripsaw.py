# The KV-7 Ripsaw's first person gun (the insurgents' assault rifle on Strategy maps), built in Blender over the AK-47 reference kit
# (../../smartpistol/build/refkit.mjs) in the v_ak47 model's space at idle frame 0 (game units: x forward, y left, z up). An original design:
# no real gun or other game's gun copied. Run by run_ripsaw.py after smartpistol/source/blocks.py.
# LOW = True builds the lighter copy for p_/w_ (parts KRL_*).
# Parts and the donor bones they ride on (v_ak47): carrazio the magazine, otturazio the bolt and its handle, grillazio the trigger:
#   KR_frame -> ak   KR_glow -> ak   KR_mag -> carrazio   KR_bolt -> otturazio   KR_trigger -> grillazio
# Paint classes here: 0 olive sheet metal  1 gunmetal  2 cloth  3 rust  4 amber lamp and gauge  6 bore
import math
import bpy

LOW = globals().get("LOW", False)
PFX = "KRL_" if LOW else "KR_"
C = -5.57   # the gun's centre line across (y)
B = -4.75   # the bore's height (z)

coll = bpy.data.collections.get(PFX + "gun") or bpy.data.collections.new(PFX + "gun")
if coll.name not in bpy.context.scene.collection.children:
    bpy.context.scene.collection.children.link(coll)
mats = class_materials("KR")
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
        n = min(n, 5)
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


def frame(bm):
    # -- receiver: a heavy gunmetal box, its back cut off steeply --
    prism(bm, [(5.7, -5.95), (16.6, -5.95), (16.6, -3.35), (6.5, -3.35), (5.7, -4.2)], C - 0.62, C + 0.62, 1, bevel=0.12)
    # the olive sheet-metal cover folded over it, with a step up at the front and pressed ribs across
    prism(bm, [(6.3, -3.9), (13.1, -3.9), (13.1, -2.72), (7.2, -2.72), (6.3, -3.3)], C - 0.72, C + 0.72, 0, bevel=0.14)
    for x in () if LOW else (8.3, 9.4, 10.5):
        block(bm, (x, C - 0.50, -2.74), (x + 0.42, C + 0.50, -2.56), 0, bevel=0.05)
    block(bm, (13.0, C - 0.80, -4.15), (16.9, C + 0.80, -2.45), 1, bevel=0.14)
    # mismatched plates: a rusty patch on the left, an olive one low on both sides
    prism(bm, [(7.0, -5.6), (11.2, -5.75), (11.4, -4.35), (7.2, -4.2)], C + 0.60, C + 0.76, 3, bevel=0.05)
    prism(bm, [(11.7, -5.8), (16.3, -5.8), (16.3, -4.35), (12.1, -4.35)], C + 0.60, C + 0.80, 0, bevel=0.05)
    prism(bm, [(6.6, -5.8), (12.4, -5.8), (12.4, -4.55), (6.9, -4.55)], C - 0.78, C - 0.60, 0, bevel=0.05)
    for x, z in ((7.45, -4.55), (10.95, -4.7), (7.4, -5.3), (10.8, -5.42)):
        rivet(bm, x, z, C + 0.76, 1)
    for x, z in ((12.55, -4.7), (15.9, -4.7), (12.2, -5.45), (15.9, -5.45)):
        rivet(bm, x, z, C + 0.80, 1)
    for x, z in ((7.2, -4.9), (12.0, -4.9), (7.0, -5.5), (12.0, -5.5)):
        rivet(bm, x, z, C - 0.78, -1)
    # the magazine's collar, a welded square funnel
    prism(bm, [(11.7, -6.75), (16.4, -6.75), (16.1, -5.85), (11.5, -5.85)], C - 0.82, C + 0.82, 1, bevel=0.10)
    # -- pistol grip, wound with cloth, where the donor's hand closes --
    prism(bm, [(4.95, -9.35), (6.55, -9.85), (8.0, -5.8), (6.2, -5.8)], C - 0.50, C + 0.50, 2, bevel=0.14)
    prism(bm, [(4.75, -9.55), (6.6, -10.1), (6.75, -9.6), (4.9, -9.05)], C - 0.58, C + 0.58, 1, bevel=0.06)
    # trigger guard, a bent strap
    block(bm, (7.7, C - 0.26, -7.55), (11.9, C + 0.26, -7.32), 1)
    prism(bm, [(11.45, -7.5), (11.9, -7.5), (11.9, -6.6), (11.6, -6.6)], C - 0.26, C + 0.26, 1)
    # -- stock: a bare buffer tube in its spring, a strut under it, a slab of a butt --
    tube(bm, (0.6, C, -4.45), (6.0, C, -4.45), 0.36, 1)
    for k in range(4 if LOW else 8):
        x = 1.35 + k * (1.1 if LOW else 0.52)
        tube(bm, (x, C, -4.45), (x + 0.24, C, -4.45), 0.54, 1)
    prism(bm, [(0.6, -6.6), (0.9, -7.0), (6.2, -5.75), (6.2, -5.35)], C - 0.20, C + 0.20, 1)
    prism(bm, [(-2.2, -7.4), (0.7, -7.4), (1.2, -6.4), (1.2, -3.6), (0.7, -3.15), (-2.2, -3.15)], C - 0.62, C + 0.62, 0, bevel=0.14)
    block(bm, (-2.75, C - 0.70, -7.6), (-2.2, C + 0.70, -2.95), 1, bevel=0.12)
    prism(bm, [(-1.6, -4.3), (0.75, -4.3), (0.75, -3.0), (-1.6, -3.0)], C - 0.72, C + 0.72, 2, bevel=0.10)
    # -- handguard: a square core in lapped turns of cloth, in the donor's left hand --
    turns = 3 if LOW else 6
    w = 6.3 / turns
    for k in range(turns):
        x = 16.75 + k * w
        d = 0.0 if k % 2 else 0.07
        prism(bm, [(x - 0.12, -6.0 - d / 2), (x + w - 0.12, -6.0 - d / 2), (x + w + 0.18, -3.42 + d), (x + 0.18, -3.42 + d)],
              C - 0.82 - d, C + 0.82 + d, 2, bevel=0.22 if not LOW else 0.2)
    block(bm, (22.9, C - 0.84, -5.95), (23.5, C + 0.84, -3.5), 1, bevel=0.12)
    # -- the gas pipe, out in the open above it, in clamps; the gas block on the barrel --
    tube(bm, (16.7, C, -2.95), (27.4, C, -2.95), 0.33, 3)
    for x in (17.2, 25.0) if LOW else (17.2, 22.95, 25.0):
        block(bm, (x, C - 0.46, -3.45), (x + 0.42, C + 0.46, -2.50), 1)
    prism(bm, [(26.6, -5.35), (28.6, -5.35), (28.6, -3.4), (28.1, -2.42), (26.6, -2.42)], C - 0.56, C + 0.56, 1, bevel=0.12)
    # -- barrel, thick, and a square slab of a brake --
    tube(bm, (23.3, C, B), (30.4, C, B), 0.46, 1)
    block(bm, (29.6, C - 0.60, B - 0.60), (30.3, C + 0.60, B + 0.60), 3, bevel=0.10)
    block(bm, (30.3, C - 0.78, B - 0.72), (33.4, C + 0.78, B + 0.72), 1, bevel=0.17)
    block(bm, (33.4, C - 0.34, B - 0.34), (33.45, C + 0.34, B + 0.34), 6)
    # -- sights: a notch between two ears, a front post --
    for s in (-1, 1):
        a, b = C + s * 0.22, C + s * 0.46
        prism(bm, [(14.7, -2.5), (16.0, -2.5), (15.7, -1.75), (15.1, -1.75)], min(a, b), max(a, b), 1)
    prism(bm, [(27.0, -2.45), (28.1, -2.45), (27.8, -1.35), (27.5, -1.35)], C - 0.12, C + 0.12, 1)
    # -- the gas gauge's can on the cover's left shoulder and its thin pipe --
    tube(bm, (11.95, C + 0.42, -2.10), (12.75, C + 0.42, -2.10), 0.54, 1, n=10)
    block(bm, (12.0, C + 0.14, -2.75), (12.7, C + 0.70, -2.4), 1)
    if not LOW:
        tube(bm, (12.7, C + 0.42, -2.10), (13.7, C + 0.58, -2.16), 0.10, 3, n=5)
        tube(bm, (13.7, C + 0.58, -2.16), (17.3, C + 0.52, -2.72), 0.10, 3, n=5)
        block(bm, (-1.5, C - 0.14, -7.95), (-0.7, C + 0.14, -7.35), 1)      # sling lug
        prism(bm, [(8.2, -4.15), (9.7, -4.05), (9.7, -3.95), (8.2, -3.85)], C - 0.88, C - 0.70, 1)   # selector


def glow(bm):
    # the gauge's face, towards the player, and a lamp on the front block's left
    tube(bm, (11.90, C + 0.42, -2.10), (11.94, C + 0.42, -2.10), 0.43, 4, n=10)
    prism(bm, [(13.5, -3.45), (14.5, -3.45), (14.5, -3.15), (13.5, -3.15)], C + 0.80, C + 0.84, 4)


def mag(bm):
    # a fat straight box raked forward as the donor's is, ribs pressed out of its sides, a clamped foot
    def at(t, u):   # t down the magazine 0..1, u across it 0..1
        return (12.05 + 1.95 * t + u * 3.75, -6.0 - 6.6 * t + u * -0.0 + u * 1.1 * t)
    prism(bm, [at(1, 0), at(1, 1), at(0, 1), at(0, 0)], C - 0.52, C + 0.52, 1, bevel=0.12)
    for u in (0.08, 0.38, 0.68):
        sides(bm, [at(0.95, u), at(0.95, u + 0.20), at(0.16, u + 0.20), at(0.16, u)], 0.50, 0.66, 1, bevel=0.05)
    prism(bm, [at(1.07, -0.06), at(1.07, 1.06), at(0.96, 1.06), at(0.96, -0.06)], C - 0.72, C + 0.72, 0, bevel=0.08)
    prism(bm, [at(0.62, -0.03), at(0.62, 1.03), at(0.54, 1.03), at(0.54, -0.03)], C - 0.69, C + 0.69, 3)


def bolt(bm):
    # the bolt's slab in its slot on the right and a bent rod of a handle, where the donor's hand pulls it
    block(bm, (10.3, C - 0.86, -3.98), (16.0, C - 0.66, -3.42), 1, bevel=0.04)
    tube(bm, (15.45, C - 0.80, -3.7), (15.45, C - (1.0 if LOW else 1.45), -3.7), 0.16, 1, n=6)
    tube(bm, (15.45, C - (0.9 if LOW else 1.35), -3.7), (15.45, C - (1.1 if LOW else 1.85), -3.62), 0.27, 3, n=6)


def trigger(bm):
    prism(bm, [(9.25, -7.05), (9.6, -7.05), (9.55, -5.9), (8.95, -5.9)], C - 0.14, C + 0.14, 1)


parts = [
    part(PFX + "frame", "ak", frame, coll, mats),
    part(PFX + "glow", "ak", glow, coll, mats),
    part(PFX + "mag", "carrazio", mag, coll, mats),
    part(PFX + "bolt", "otturazio", bolt, coll, mats),
    part(PFX + "trigger", "grillazio", trigger, coll, mats),
]
mz = bpy.data.objects.get(PFX + "muzzle") or bpy.data.objects.new(PFX + "muzzle", None)
if mz.name not in coll.objects:
    coll.objects.link(mz)
mz.location = (33.45, C, B)
print({p.name: tris_of(p) for p in parts}, "total", sum(tris_of(p) for p in parts))

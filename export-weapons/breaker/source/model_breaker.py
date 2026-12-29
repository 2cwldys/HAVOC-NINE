# The S-12 Breaker's first person gun (the shotgun both sides carry on Strategy maps), built in Blender over the M3 reference kit
# (../../smartpistol/build/refkit.mjs) in the v_m3 model's space at idle frame 0 (game units: x forward, y left, z up). An original
# design: no real gun or other game's gun copied. Run by run_breaker.py after smartpistol/source/blocks.py.
# LOW = True builds the lighter copy for p_/w_ (parts SBL_*).
# Parts and the donor bones they ride on (v_m3: pompa the forend, winsozz the bolt, bossolo the shell in the hand, grill the trigger):
#   SB_frame -> m3   SB_glow -> m3   SB_pump -> pompa   SB_bolt -> winsozz   SB_shell -> bossolo   SB_trigger -> grill
import math
import bpy

LOW = globals().get("LOW", False)
PFX = "SBL_" if LOW else "SB_"
C = -5.57   # the gun's centre line across (y)
B = -2.90   # the bore's height (z)
T = -4.38   # the magazine tube's

coll = bpy.data.collections.get(PFX + "gun") or bpy.data.collections.new(PFX + "gun")
if coll.name not in bpy.context.scene.collection.children:
    bpy.context.scene.collection.children.link(coll)
# two paint classes more than the shared seven: 7 the shells' hulls, 8 their brass
if "hull" not in CLASSES:
    CLASSES += ["hull", "brass"]
    VIEW_COLOURS += [(0.35, 0.1, 0.08, 1), (0.6, 0.45, 0.2, 1)]
mats = class_materials("SB")
_block, _prism = block, prism


def block(bm, lo, hi, cls=0, bevel=0.0, **kw):
    return _block(bm, lo, hi, cls, (bevel if bevel >= 0.15 else 0.0) if LOW else bevel, **kw)


def prism(bm, outline, y0, y1, cls=0, bevel=0.0):
    return _prism(bm, outline, y0, y1, cls, (bevel if bevel >= 0.15 else 0.0) if LOW else bevel)


def sides(bm, outline, inner, outer, cls, bevel=0.0):
    """The same plate on both sides of the gun, from inner to outer off the centre line."""
    prism(bm, outline, C + inner, C + outer, cls, bevel)
    prism(bm, outline, C - outer, C - inner, cls, bevel)


def rod(bm, axis, a, b, centre, r, cls, n=8):
    """A straight n-sided rod along x or z from a to b; centre is (y, z) for x, (x, y) for z."""
    ring = [(centre[0] + r * math.cos(math.pi * (2 * i + 1) / n), centre[1] + r * math.sin(math.pi * (2 * i + 1) / n)) for i in range(n)]
    at = (lambda t, p: (t, p[0], p[1])) if axis == "x" else (lambda t, p: (p[0], p[1], t))
    va = [bm.verts.new(at(a, p)) for p in ring]
    vb = [bm.verts.new(at(b, p)) for p in ring]
    faces = [bm.faces.new(list(reversed(va))), bm.faces.new(vb)]
    faces += [bm.faces.new([va[i], va[(i + 1) % n], vb[(i + 1) % n], vb[i]]) for i in range(n)]
    for f in faces:
        f.material_index = cls


def bolt_head(bm, x, z, r, inner, outer, cls=1):
    """A six-sided bolt head, both sides."""
    sides(bm, [(x + r * a, z + r * b) for a, b in ((1, 0), (0.5, 0.87), (-0.5, 0.87), (-1, 0), (-0.5, -0.87), (0.5, -0.87))],
          inner, outer, cls)


def frame(bm):
    n = 6 if LOW else 10
    # -- receiver: one stout dark block, its back sloped down to the stock, a thick plate on each side --
    prism(bm, [(6.3, -5.02), (17.1, -5.10), (17.1, -2.40), (16.7, -2.12), (9.6, -2.12), (8.0, -2.72), (6.3, -2.90)],
          C - 0.74, C + 0.74, 1, bevel=0.15)
    sides(bm, [(10.7, -4.72), (16.2, -4.72), (16.7, -4.25), (16.7, -3.75), (10.7, -3.75)], 0.72, 0.84, 3, bevel=0.05)
    prism(bm, [(10.7, -3.45), (16.7, -3.45), (16.7, -2.70), (16.2, -2.42), (11.2, -2.42), (10.7, -2.70)], C + 0.72, C + 0.82, 3, bevel=0.04)
    # trigger guard
    prism(bm, [(8.35, -6.62), (11.0, -6.62), (10.8, -6.34), (8.55, -6.34)], C - 0.30, C + 0.30, 1, bevel=0.06)
    prism(bm, [(10.7, -6.62), (11.05, -6.62), (11.75, -5.0), (11.3, -5.0)], C - 0.30, C + 0.30, 1, bevel=0.06)
    # -- pistol grip: tan, rubber plates, a flared foot --
    prism(bm, [(6.05, -9.55), (7.95, -9.70), (8.80, -6.10), (8.80, -4.95), (6.60, -4.95), (6.80, -6.30)], C - 0.52, C + 0.52, 0, bevel=0.12)
    sides(bm, [(6.60, -9.15), (7.75, -9.22), (8.42, -6.35), (7.20, -6.35)], 0.52, 0.60, 2, bevel=0.03)
    prism(bm, [(5.85, -9.95), (8.20, -10.10), (8.10, -9.62), (5.95, -9.45)], C - 0.60, C + 0.60, 2, bevel=0.07)
    # -- stock: an open frame in tan: a thick upper beam with a cheek pad, a strut under it, the butt with a rubber pad --
    prism(bm, [(-2.0, -4.55), (6.5, -4.90), (6.5, -3.05), (5.4, -2.95), (-2.0, -3.15)], C - 0.62, C + 0.62, 0, bevel=0.14)
    prism(bm, [(-1.0, -7.60), (-0.4, -6.50), (4.6, -4.70), (6.3, -4.70), (6.3, -5.02), (4.4, -5.45)], C - 0.42, C + 0.42, 0, bevel=0.12)
    prism(bm, [(-2.2, -8.10), (-0.6, -7.75), (-0.3, -6.40), (-0.9, -4.30), (-2.2, -3.20)], C - 0.60, C + 0.60, 0, bevel=0.12)
    block(bm, (-2.75, C - 0.64, -8.25), (-2.2, C + 0.64, -3.00), 2, bevel=0.12)
    prism(bm, [(-0.6, -3.20), (4.6, -3.02), (4.3, -2.72), (-0.3, -2.82)], C - 0.46, C + 0.46, 2, bevel=0.08)
    # -- the wide barrel, its muzzle block; the magazine tube under it, shorter, with a fat cap --
    rod(bm, "x", 16.9, 31.6, (C, B), 0.54, 1, n)
    prism(bm, [(31.0, -3.60), (32.9, -3.60), (33.3, -3.30), (33.3, -2.50), (32.9, -2.20), (31.0, -2.20)], C - 0.68, C + 0.68, 1, bevel=0.17)
    rod(bm, "x", 33.3, 33.34, (C, B), 0.40, 6, n)
    rod(bm, "x", 16.9, 29.2, (C, T), 0.46, 1, n)
    rod(bm, "x", 28.7, 30.1, (C, T), 0.60, 3, n)
    # the clamp that ties barrel and tube
    block(bm, (27.5, C - 0.66, -4.95), (28.3, C + 0.66, -2.75), 1, bevel=0.14)
    # -- the heat shield: a rail along each side, slats over the top with gaps that show the barrel --
    sides(bm, [(17.2, -3.02), (30.6, -3.02), (30.4, -2.62), (17.2, -2.62)], 0.54, 0.70, 3, bevel=0.03)
    if LOW:
        prism(bm, [(17.2, -2.66), (30.4, -2.66), (30.1, -2.20), (17.2, -2.20)], C - 0.66, C + 0.66, 3, bevel=0.14)
    else:
        for i in range(12):
            x = 17.2 + i * 1.115
            block(bm, (x, C - 0.68, -2.68), (x + 0.80, C + 0.68, -2.18), 3, bevel=0.13)
    # -- the shell rack on the left, over the grip: a plate, four shells brass up, a strap across them --
    block(bm, (7.35, C + 0.70, -4.80), (10.50, C + 0.82, -3.02), 2, bevel=0.04)
    for i in range(4):
        x, y = 7.76 + i * 0.77, C + 1.10
        if LOW:
            block(bm, (x - 0.29, y - 0.29, -4.72), (x + 0.29, y + 0.29, -3.22), 7)
            block(bm, (x - 0.32, y - 0.32, -3.22), (x + 0.32, y + 0.32, -2.88), 8)
        else:
            rod(bm, "z", -4.72, -3.22, (x, y), 0.32, 7)
            rod(bm, "z", -3.22, -2.88, (x, y), 0.35, 8)
    block(bm, (7.30, C + 0.78, -4.25), (10.55, C + 1.46, -3.76), 2, bevel=0.09)
    # -- sights: a low ghost ring at the back, a stout post on the muzzle block --
    block(bm, (10.2, C - 0.40, -2.16), (12.2, C + 0.40, -1.96), 3, bevel=0.05)
    for s in (-1, 1):
        a, b = C + s * 0.24, C + s * 0.40
        prism(bm, [(10.5, -2.0), (11.5, -2.0), (11.2, -1.42), (10.7, -1.42)], min(a, b), max(a, b), 3)
    if not LOW:
        block(bm, (10.7, C - 0.40, -1.50), (11.2, C + 0.40, -1.36), 3)
    prism(bm, [(31.4, -2.25), (32.6, -2.25), (32.4, -1.45), (32.0, -1.45)], C - 0.15, C + 0.15, 3, bevel=0.03)
    if not LOW:
        # receiver pins, safety, shield screws, sling loops, the gate under the receiver
        for x, z in ((11.2, -4.95), (15.9, -4.95), (16.75, -2.62)):
            bolt_head(bm, x, z, 0.14, 0.72, 0.80)
        for x in (18.0, 24.0, 30.0):
            bolt_head(bm, x, -2.82, 0.11, 0.69, 0.76)
        bolt_head(bm, 5.6, -4.45, 0.16, 0.60, 0.68)
        bolt_head(bm, -1.4, -6.9, 0.16, 0.58, 0.66)
        block(bm, (9.7, C - 0.80, -5.28), (10.2, C + 0.80, -5.02), 1, bevel=0.05)
        block(bm, (12.0, C - 0.44, -5.22), (15.6, C + 0.44, -5.04), 3, bevel=0.05)
        block(bm, (-1.7, C - 0.12, -8.55), (-1.0, C + 0.12, -7.9), 1, bevel=0.03)
        block(bm, (28.9, C - 0.12, -5.35), (29.5, C + 0.12, -4.85), 1, bevel=0.03)


def glow(bm):
    # one pale dot on the front post, facing the player
    prism(bm, [(31.72, -1.88), (31.76, -1.88), (31.93, -1.55), (31.89, -1.55)], C - 0.09, C + 0.09, 4)


def pump(bm):
    # -- the forend in the donor's left hand: tan, a trough round the tube, ribbed sides, dark ends --
    prism(bm, [(18.95, -5.35), (19.4, -5.68), (24.9, -5.68), (25.7, -5.10), (25.7, -3.35), (25.3, -3.10), (18.95, -3.10)],
          C - 0.88, C + 0.88, 0, bevel=0.17)
    if LOW:
        sides(bm, [(19.5, -5.10), (25.1, -5.10), (25.1, -3.45), (19.5, -3.45)], 0.86, 0.95, 2)
    else:
        for i in range(6):
            x = 19.45 + i * 0.93
            for z0, z1, d0, d1 in ((-5.20, -4.30, 0.0, 0.22), (-4.30, -3.40, 0.22, 0.0)):   # a chevron: two slanted bars
                sides(bm, [(x + d0, z0), (x + d0 + 0.48, z0), (x + d1 + 0.48, z1), (x + d1, z1)], 0.86, 0.95, 2)
            block(bm, (x, C - 0.55, -5.75), (x + 0.48, C + 0.55, -5.64), 2)
    block(bm, (25.6, C - 0.70, -5.05), (26.15, C + 0.70, -3.60), 1, bevel=0.12)
    # the two action bars that run back into the receiver
    sides(bm, [(15.9, -4.10), (19.1, -4.10), (19.1, -3.75), (15.9, -3.75)], 0.52, 0.64, 1)


def bolt(bm):
    # the bolt in the port on the right and its handle; it runs back with the forend
    prism(bm, [(12.9, -3.42), (16.0, -3.42), (16.0, -2.62), (12.9, -2.62)], C - 0.80, C - 0.70, 1, bevel=0.03)
    block(bm, (13.1, C - 1.30, -3.20), (13.55, C - 0.76, -2.85), 1, bevel=0.05)
    block(bm, (12.95, C - 1.55, -3.28), (13.70, C - 1.22, -2.77), 2, bevel=0.09)


def shell(bm):
    # the shell the hand brings, brass at its back
    rod(bm, "x", 12.72, 14.70, (C, -4.35), 0.39, 7, 6 if LOW else 10)
    rod(bm, "x", 12.36, 12.72, (C, -4.35), 0.43, 8, 6 if LOW else 10)


def trigger(bm):
    prism(bm, [(9.20, -6.15), (9.46, -6.15), (9.48, -5.60), (9.68, -5.0), (9.20, -5.0), (9.12, -5.60)], C - 0.13, C + 0.13, 1, bevel=0.03)


todo = [("frame", "m3", frame), ("glow", "m3", glow), ("pump", "pompa", pump), ("bolt", "winsozz", bolt), ("trigger", "grill", trigger)]
if not LOW:
    todo.append(("shell", "bossolo", shell))   # inside the receiver until the reload: p_ and w_ do not need it
parts = [part(PFX + n, bone, fn, coll, mats) for n, bone, fn in todo]
mz = bpy.data.objects.get(PFX + "muzzle") or bpy.data.objects.new(PFX + "muzzle", None)
if mz.name not in coll.objects:
    coll.objects.link(mz)
mz.location = (33.34, C, B)
print({p.name: tris_of(p) for p in parts}, "total", sum(tris_of(p) for p in parts))

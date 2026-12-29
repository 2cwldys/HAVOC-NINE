# The S-4 Quarrel's first person model (the rocket launcher both sides carry on Strategy maps, weapon 41 there), built in Blender in the
# v_m60 model's space at idle frame 0 (game units: x forward, y left, z up). An original design: no real launcher or other game's copied.
# Run by run_quarrel.py after smartpistol/source/blocks.py. LOW = True builds the lighter copy for p_/w_ (parts SQL_*), whose tubes stand
# higher over the grips, so that they lie on a soldier's shoulder and not in his chest.
# Parts and the donor bones they ride on:
#   SQ_frame, SQ_front, SQ_glow -> m60   SQ_sight, SQ_sightglow -> cover   SQ_box, SQ_boxglow -> bullet7   SQ_trigger -> trigg
# The four rockets' cassette rides on the belt's last bone and the sight on the feed cover's: build/anims.mjs moves them. The donor's own
# animations swing those bones about: this gun must keep its own.
import math
import bpy

LOW = globals().get("LOW", False)
PFX = "SQL_" if LOW else "SQ_"
C = -2.85                  # the centre line across (y)
U = 2.5 if LOW else 0.0    # how much higher everything but the grips stands
A = -2.95 + U              # the axis of the four tubes and of the exhaust (z)

coll = bpy.data.collections.get(PFX + "gun") or bpy.data.collections.new(PFX + "gun")
if coll.name not in bpy.context.scene.collection.children:
    bpy.context.scene.collection.children.link(coll)
# two paint classes more than the shared seven: 7 the rockets' noses, 8 their brass collars
if "hull" not in CLASSES:
    CLASSES += ["hull", "brass"]
    VIEW_COLOURS += [(0.35, 0.1, 0.08, 1), (0.6, 0.45, 0.2, 1)]
mats = class_materials("SQ")
_block, _prism = block, prism


def block(bm, lo, hi, cls=0, bevel=0.0, **kw):
    return _block(bm, lo, hi, cls, (bevel if bevel >= 0.15 else 0.0) if LOW else bevel, **kw)


def prism(bm, outline, y0, y1, cls=0, bevel=0.0):
    return _prism(bm, outline, y0, y1, cls, (bevel if bevel >= 0.15 else 0.0) if LOW else bevel)


def up(outline):
    return [(x, z + U) for x, z in outline]


def sides(bm, outline, inner, outer, cls, bevel=0.0):
    """The same plate on both sides, from inner to outer off the centre line."""
    prism(bm, outline, C + inner, C + outer, cls, bevel)
    prism(bm, outline, C - outer, C - inner, cls, bevel)


def lathe(bm, y, z, steps, n, turn=0.5):
    """A round thing along x: steps [(x, radius, class of the wall that ends here)], closed at both ends."""
    rings = [[bm.verts.new((x, y + r * math.cos((i + turn) * 2 * math.pi / n), z + r * math.sin((i + turn) * 2 * math.pi / n)))
              for i in range(n)] for x, r, _ in steps]
    bm.faces.new(list(reversed(rings[0]))).material_index = steps[0][2]
    bm.faces.new(rings[-1]).material_index = steps[-1][2]
    for a, b, (_, _, c) in zip(rings, rings[1:], steps[1:]):
        for i in range(n):
            bm.faces.new([a[i], a[(i + 1) % n], b[(i + 1) % n], b[i]]).material_index = c


TUBES = [(sy * 0.74, sz * 0.74) for sz in (1, -1) for sy in (1, -1)]


def frame(bm):
    # -- the receiver: a dark core with tan plates, its top falling away towards the eye --
    prism(bm, up([(2.4, -4.75), (13.2, -4.75), (13.2, -1.45), (8.0, -1.45), (6.6, -1.80), (2.4, -1.80)]), C - 1.12, C + 1.12, 1, bevel=0.16)
    sides(bm, up([(3.0, -4.35), (6.3, -4.35), (7.1, -3.55), (7.1, -2.10), (3.0, -2.10)]), 1.08, 1.30, 0, bevel=0.09)
    sides(bm, up([(8.0, -3.55), (12.7, -3.55), (12.7, -1.75), (8.6, -1.75), (8.0, -2.30)]), 1.08, 1.24, 3, bevel=0.07)
    # -- the well the cassette goes into: a lip on each side and one before and behind --
    sides(bm, up([(7.0, -5.45), (12.9, -5.45), (13.1, -4.45), (6.9, -4.45)]), 1.02, 1.24, 1, bevel=0.07)
    block(bm, (6.86, C - 1.1, -5.45 + U), (7.16, C + 1.1, -4.5 + U), 1, bevel=0.05)
    block(bm, (12.72, C - 1.1, -5.30 + U), (13.1, C + 1.1, -4.5 + U), 1, bevel=0.05)
    # -- the tube that goes back over the shoulder, and the exhaust's cone --
    n = 8 if LOW else 12
    lathe(bm, C, A, [(-9.2, 1.02, 1), (3.0, 1.02, 0)], n)
    lathe(bm, C, A, [(-3.6, 1.20, 1), (-1.2, 1.20, 1)], n)
    lathe(bm, C, A, [(-12.4, 1.62, 6), (-11.9, 1.66, 1), (-9.2, 1.08, 1), (-8.4, 1.22, 1), (-7.6, 1.22, 1)], n)
    # -- the shoulder's saddle --
    prism(bm, up([(-6.6, -4.75), (-0.8, -4.75), (-0.2, -3.85), (-7.0, -3.85)]), C - 0.80, C + 0.80, 2, bevel=0.15)
    # -- pistol grip, where the donor's hand closes; trigger guard --
    top = -4.55 + U
    prism(bm, [(2.75, -7.85), (4.7, -8.55), (5.1, -4.6), (5.1, top), (3.3, top), (3.3, -4.6)], C - 0.52, C + 0.52, 1, bevel=0.12)
    sides(bm, [(3.1, -7.75), (4.45, -8.15), (4.85, -5.3), (3.65, -5.3)], 0.52, 0.60, 2, bevel=0.03)
    block(bm, (4.7, C - 0.26, -6.95), (6.9, C + 0.26, -6.68), 1, bevel=0.05)
    prism(bm, [(6.6, -6.95), (6.95, -6.95), (6.95, top), (6.6, top)], C - 0.26, C + 0.26, 1, bevel=0.05)
    if not LOW:
        for s in (-1, 1):   # the selector: four rockets or one
            a, b = C + s * 1.10, C + s * 1.38
            prism(bm, [(4.3, -4.72), (5.4, -4.72), (5.4, -4.42), (4.3, -4.42)], min(a, b), max(a, b), 3, bevel=0.04)
        # the top's cable guard and its latch
        block(bm, (8.6, C - 0.42, -1.50), (12.4, C + 0.42, -1.22), 3, bevel=0.07)
        block(bm, (3.4, C - 0.36, -1.86), (5.4, C + 0.36, -1.62), 3, bevel=0.06)


def front(bm):
    n = 6 if LOW else 10
    for y, z in TUBES:
        lathe(bm, C + y, A + z, [(12.8, 0.66, 1), (25.6, 0.66, 1), (25.6, 0.74, 1), (26.6, 0.74, 1)], n)
    # -- the shell round the four: a long tan one behind, two dark bands, a blunt ring at the muzzles --
    prism(bm, up([(13.0, -4.55), (19.4, -4.55), (20.2, -3.85), (20.2, -2.05), (19.4, -1.35), (13.0, -1.35)]), C - 1.56, C + 1.56, 0, bevel=0.26)
    block(bm, (12.7, C - 1.62, A - 1.66), (13.5, C + 1.62, A + 1.66), 1, bevel=0.20)
    block(bm, (22.3, C - 1.52, A - 1.52), (23.0, C + 1.52, A + 1.52), 1, bevel=0.22)
    block(bm, (24.7, C - 1.60, A - 1.60), (26.0, C + 1.60, A + 1.60), 1, bevel=0.26)
    # -- a rail along the top and the foregrip in the donor's left hand --
    block(bm, (14.0, C - 0.34, -1.42 + U), (19.2, C + 0.34, -1.10 + U), 3, bevel=0.07)
    top = -4.4 + U
    prism(bm, [(16.45, -7.95), (17.9, -8.1), (18.35, -4.8), (18.35, top), (17.0, top), (17.0, -4.8)], C - 0.42, C + 0.46, 2, bevel=0.12)
    prism(bm, [(16.25, -8.45), (17.95, -8.6), (18.0, -8.0), (16.3, -7.85)], C - 0.50, C + 0.54, 1, bevel=0.10)
    block(bm, (16.2, C - 0.75, top - 0.35), (19.0, C + 0.75, top), 1, bevel=0.08)


SY, SZ = 2.75, A + 3.05    # the sight's window: its middle, off the centre line to the left, and its height


def sight(bm):
    """The window he looks through when he aims, to the left of the tubes and over them: an open frame on an arm, folded down flat beside
    the receiver until it is drawn."""
    y, w, h = C + SY, 1.12, 0.84
    prism(bm, [(11.0, A + 0.55), (12.4, A + 0.55), (12.4, A + 1.3), (11.0, A + 1.3)], C + 1.10, C + 1.75, 1, bevel=0.08)   # the hinge's block
    block(bm, (11.2, C + 1.45, A + 0.9), (12.2, C + 1.80, SZ - h), 1, bevel=0.07)                                             # the arm
    block(bm, (11.1, C + 1.45, SZ - h - 0.28), (12.3, y + w + 0.24, SZ - h), 3, bevel=0.07)                                   # the frame's foot
    block(bm, (11.3, y - w - 0.24, SZ - h - 0.1), (12.1, y - w, SZ + h + 0.1), 3, bevel=0.05)
    block(bm, (11.3, y + w, SZ - h - 0.1), (12.1, y + w + 0.24, SZ + h + 0.1), 3, bevel=0.05)
    block(bm, (11.2, y - w - 0.24, SZ + h), (12.2, y + w + 0.24, SZ + h + 0.24), 0, bevel=0.06)


def sightglow(bm):
    # three ticks that point at the middle and leave it open, for the crosshair
    y = C + SY
    for s in (-1, 1):
        a, b = y + s * 1.12, y + s * 0.62
        block(bm, (11.68, min(a, b), SZ - 0.035), (11.74, max(a, b), SZ + 0.035), 4)
    block(bm, (11.68, y - 0.035, SZ - 0.84), (11.74, y + 0.035, SZ - 0.40), 4)


ROUNDS = [(0.47, -5.75), (-0.47, -5.75), (0.47, -7.35), (-0.47, -7.35)]


def box(bm):
    """The cassette: four rockets in a tan frame open at the front, where their noses stand out."""
    n = 6 if LOW else 8
    prism(bm, up([(7.35, -8.25), (11.6, -8.25), (12.0, -7.9), (12.0, -5.0), (7.35, -5.0)]), C - 0.98, C + 0.98, 0, bevel=0.15)
    block(bm, (7.25, C - 1.02, -5.45 + U), (12.1, C + 1.02, -4.6 + U), 1, bevel=0.09)
    block(bm, (7.7, C - 0.80, -8.52 + U), (11.3, C + 0.80, -8.2 + U), 2, bevel=0.07)
    for y, z in ROUNDS:
        lathe(bm, C + y, z + U, [(11.7, 0.44, 8), (12.15, 0.44, 8), (12.55, 0.38, 7), (13.0, 0.14, 7)], n)


def boxglow(bm):
    # four small lights on the cassette's flank, one a rocket, both sides
    for k in range(4):
        x = 7.75 + 0.42 * k
        sides(bm, up([(x, -5.20), (x + 0.24, -5.20), (x + 0.24, -4.98), (x, -4.98)]), 1.02, 1.04, 5)


def glow(bm):
    # a strip along each flank of the long shell, a pip over the muzzles
    sides(bm, up([(14.2, -3.08), (18.6, -3.08), (18.6, -2.90), (14.2, -2.90)]), 1.56, 1.585, 4)
    block(bm, (25.2, C - 0.10, A + 1.60), (25.32, C + 0.10, A + 1.78), 4)


def trigger(bm):
    prism(bm, [(5.2, -6.05), (5.5, -6.05), (5.75, -4.6), (5.25, -4.6)], C - 0.13, C + 0.13, 1, bevel=0.03)


parts = [
    part(PFX + "frame", "m60", frame, coll, mats),
    part(PFX + "front", "m60", front, coll, mats),
    part(PFX + "glow", "m60", glow, coll, mats),
    part(PFX + "sight", "cover", sight, coll, mats),
    part(PFX + "sightglow", "cover", sightglow, coll, mats),
    part(PFX + "box", "bullet7", box, coll, mats),
    part(PFX + "boxglow", "bullet7", boxglow, coll, mats),
    part(PFX + "trigger", "trigg", trigger, coll, mats),
]
mz = bpy.data.objects.get(PFX + "muzzle") or bpy.data.objects.new(PFX + "muzzle", None)
if mz.name not in coll.objects:
    coll.objects.link(mz)
mz.location = (26.7, C, A)
print({p.name: tris_of(p) for p in parts}, "total", sum(tris_of(p) for p in parts))

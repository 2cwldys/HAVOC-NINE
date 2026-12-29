# The Ripsaw's colours and details for smartpistol/source/paint.py, and the run that unwraps, paints and exports it. Run by run_ripsaw.py.
import bpy
import numpy as np

OUT_DIR = globals()["KR_OUT"]
Cy = -5.57
# the insurgents' look: olive sheet metal and rust over dark worn gunmetal, cloth at the grips, an amber lamp
BASE.update({0: (84, 92, 58), 1: (62, 58, 54), 2: (112, 92, 66), 3: (128, 68, 38), 4: (255, 140, 40), 5: (255, 140, 40), 6: (8, 7, 6)})
WORN.update({0: (116, 120, 84), 1: (136, 129, 118), 2: (158, 138, 106), 3: (150, 92, 58), 4: (255, 220, 160), 5: (255, 220, 160), 6: (24, 22, 20)})
RUST = np.array((128, 68, 38), np.float32)
BARE = np.array((150, 143, 132), np.float32)


def weather(P, n, cls, col, dist):
    """Rust eaten in from the edges and seams, chips to bare metal, long scuffs: blocky, by place on the gun."""
    big, mid, small = _vnoise(P + 7.7, 1.3), _vnoise(P + 1.9, 0.42), _vnoise(P + 5.3, 0.16)
    lum = (col.mean(1) / 78.0)[:, None]
    if cls in (0, 1):
        near = np.clip(1.0 - dist / 7.0, 0, 1)
        r = big * 0.50 + mid * 0.32 + small * 0.16 + near * 0.18
        lim = 0.91 if cls == 0 else 0.95
        m = r > lim
        col[m] = (col * 0.35 + RUST * lum * 0.55)[m]
        col[m & (r < lim + 0.03)] *= 0.80
    if cls == 0:
        # the paint faded in broad patches, and a few chips to bare metal at the edges
        col *= (0.93 + 0.12 * big)[:, None]
        chip = (dist < 1.6) & (small > 0.86) & (mid > 0.5)
        col[chip] = (BARE * np.clip(lum, 0.5, 1.0))[chip]
    if cls == 1:
        # scuffs along the gun: thin, long, bright
        q = P * np.array((0.35, 1.0, 6.5))
        s = (_vnoise(q + 2.2, 0.55) > 0.93) & (mid > 0.45)
        col[s] = (col * 0.55 + BARE * 0.45)[s]
    if cls == 3:
        col *= (0.66 + 0.18 * mid + 0.12 * big)[:, None]
        col[(small > 0.90)] *= 0.72
    if cls == 2:
        col *= (0.90 + 0.18 * small)[:, None]
        col[(big > 0.72) & (mid > 0.4)] *= 0.80      # oil stains
    return col


def weld(col, along, across, width=0.10):
    """A bead of weld: along the seam in lumps."""
    m = np.abs(across) < width
    lump = ((along + 30.0) / 0.17) % 1.0
    col[m & (lump < 0.55)] = (82, 75, 67)
    col[m & (lump >= 0.55)] = (66, 60, 54)


def kr_decals(P, n, cls, col, dist):
    x, y, z = P[:, 0], P[:, 1], P[:, 2]
    side = abs(n.y) > 0.7
    col = weather(P, n, cls, col, dist)
    if cls == 2:
        # the cloth's turns: slanting laps with a dark lip, a weave
        s = 0.34 * z if side else 0.34 * (y - Cy)
        if z.mean() < -6.05 and x.mean() < 8.5:      # the grip's turns lie across it
            u = (z - 0.45 * (x - 6.0) + 30.0) / 0.62
        else:
            u = (x - s + 30.0) / 0.53
        f = u % 1.0
        col[f < 0.13] *= 0.42
        col[(f >= 0.13) & (f < 0.30)] *= 0.80
        col[f > 0.80] *= 1.18
        col[(np.floor(u).astype(int) % 3) == 0] *= 0.86
        w = (np.floor(x / 0.09) + np.floor(z / 0.09) + np.floor(y / 0.09)).astype(int) % 2
        col[w == 0] *= 0.93
    if cls == 1 and side:
        for a in (30.85, 31.7, 32.55):     # the brake's ports
            col[(x > a) & (x < a + 0.48) & (z > -5.17) & (z < -4.33)] = (11, 10, 9)
        if n.y > 0:
            weld(col, x, np.where((x > 6.4) & (x < 16.4), z + 4.22, 9.0), 0.07)
        else:                               # the bolt's slot behind its slab
            col[(x > 7.0) & (x < 16.2) & (z > -4.02) & (z < -3.38) & (np.abs(y - (Cy - 0.80)) < 0.05)] = (14, 13, 12)
        # the magazine's foot of shadow under the collar
        col[(z < -6.75) & (z > -7.05) & (x > 11.9) & (x < 16.3)] *= 0.55
    if cls == 0 and side:
        # a stripe of bare primer across the butt and a hand-cut tally on the cover: nobody's insignia
        for a in (7.0, 7.35, 7.7, 8.05):
            col[(np.abs(x - a - 0.12 * (z + 3.3)) < 0.055) & (z > -3.68) & (z < -3.1)] = (170, 162, 138)
        band = (x < 0.75) & (z < -5.3) & (z > -6.1)
        col[band] = (col * 0.6 + np.array((122, 108, 78), np.float32) * 0.4)[band]
        weld(col, x, np.where(x > 11.5, z + 5.72, 9.0), 0.06)
    if cls == 0 and n.z > 0.7:
        for bx, by in ((7.6, 0.45), (7.6, -0.45), (11.6, -0.45), (12.75, -0.45)):   # screws in the cover's top
            r = np.hypot(x - bx, y - Cy - by)
            col[r < 0.15] = (44, 41, 37)
            col[(r < 0.12) & (np.abs(y - Cy - by) < 0.035)] = (150, 142, 130)
    return col


def kr_glow_decals(P, n, cls, col, dist):
    x, y, z = P[:, 0], P[:, 1], P[:, 2]
    if abs(n.x) > 0.7:
        # the gauge: an amber dial, its ticks, a dark needle, a red-hot end
        u, v = -(y - (Cy + 0.42)) / 0.43, (z + 2.10) / 0.43
        r, a = np.hypot(u, v), np.degrees(np.arctan2(v, u))
        col[:] = (58, 26, 8)
        col[r < 0.50] = (92, 42, 10)
        col[(r > 0.58) & (r < 0.88) & (((a + 360.0) % 36.0) < 13.0)] = (255, 150, 48)
        col[(r > 0.58) & (r < 0.88) & (a > -50) & (a < 10)] = (225, 62, 18)
        d = np.abs(u * np.sin(np.radians(118)) - v * np.cos(np.radians(118)))
        col[(d < 0.09) & (r < 0.74) & (u * np.cos(np.radians(118)) + v * np.sin(np.radians(118)) > -0.12)] = (255, 214, 140)
        col[r < 0.20] = (255, 170, 70)
    elif abs(n.y) > 0.7:
        col[((x + 0.02) / 0.34) % 1.0 < 0.22] = (120, 56, 10)
    return col


LOW = globals().get("LOW", False)
PFX = "KRL_" if LOW else "KR_"
fp = [bpy.data.objects[PFX + n] for n in ("frame", "mag", "bolt", "trigger")]
gl = [bpy.data.objects[PFX + "glow"]]
unwrap(fp, margin=0.012 if LOW else 0.004)
unwrap(gl, margin=0.04)
stem = "ripsaw_p" if LOW else "ripsaw"
im = paint(fp, 256 if LOW else 512, OUT_DIR + "/" + stem + ".png", decals=kr_decals)
img = paint(gl, 32 if LOW else 64, OUT_DIR + "/" + stem + "_glow.png", decals=kr_glow_decals, glow=True)
if not LOW:
    apply_texture("KR", im, ["polymer", "gunmetal", "rubber", "housing", "bore"])
    apply_texture("KR", img, ["glow_teal", "glow_red"])
counts = export(fp + gl, OUT_DIR + ("/p_gun.json" if LOW else "/v_gun.json"),
                lambda ob: "glow" if ob.name.endswith("glow") else "main",
                muzzle=bpy.data.objects[PFX + "muzzle"].location)
print(stem, counts, sum(counts.values()))

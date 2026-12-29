# The Jackal's colours and details for smartpistol/source/paint.py, and the run that unwraps, paints and exports it. Run by run_jackal.py.
import bpy
import numpy as np

OUT_DIR = globals()["KJ_OUT"]
Cy, Cz = -6.22, -4.25     # the tube receiver's axis
MX, MZ = 18.55, -14.55     # the drum's middle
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


def kj_decals(P, n, cls, col, dist):
    x, y, z = P[:, 0], P[:, 1], P[:, 2]
    side = abs(n.y) > 0.7
    col = weather(P, n, cls, col, dist)
    # round the tube: how far across its own face a place is
    across = (y - Cy) * n.z - (z - Cz) * n.y
    off = float(np.mean((y - Cy) * n.y + (z - Cz) * n.z))
    round_face = abs(n.x) < 0.2
    if cls == 2:
        # the cloth's turns: slanting laps with a dark lip, a weave
        xm, zm = x.mean(), z.mean()
        if xm > 20.0:                                   # the foregrip, wound round
            u = (z + 0.30 * (y - Cy) * (1 if n.x > 0 else -1) + 30.0) / 0.55
        elif xm < 0.0:                                  # the rag on the butt
            u = (z + 0.35 * (y - Cy) + 30.0) / 0.50
        else:                                           # the grip
            u = (z - 0.45 * (x - 9.0) + 30.0) / 0.60
        f = u % 1.0
        col[f < 0.13] *= 0.42
        col[(f >= 0.13) & (f < 0.30)] *= 0.80
        col[f > 0.80] *= 1.18
        col[(np.floor(u).astype(int) % 3) == 0] *= 0.86
        w = (np.floor(x / 0.09) + np.floor(z / 0.09) + np.floor(y / 0.09)).astype(int) % 2
        col[w == 0] *= 0.93
    if cls == 1 and round_face and x.min() > 17.6 and x.max() < 25.5 and 0.80 < off < 0.92:
        # the jacket's holes, in staggered rows with a pressed lip
        k = int(round(np.degrees(np.arctan2(n.z, n.y)) / 45.0))
        if k == 1:                                      # the cocking handle's slot, up on the left
            slot = (x > 19.3) & (x < 23.8)
            col[slot & (np.abs(across) < 0.24)] = (120, 112, 100)
            col[slot & (np.abs(across) < 0.16)] = (12, 11, 10)
            hx = np.where(x > 24.1, x, 99.0)
        else:
            hx = x
        c = ((hx - 18.35 - (0.5 if k % 2 else 0.0)) + 0.5) % 1.0 - 0.5
        inside = (hx > 18.0) & (hx < 25.1)
        r = np.hypot(c / 1.25, across)
        col[inside & (r < 0.255)] = (128, 119, 106)
        col[inside & (r < 0.205)] = (10, 9, 8)
    if cls == 0 and round_face and x.max() < 18.3 and x.min() > 6.6:
        k = int(round(np.degrees(np.arctan2(n.z, n.y)) / 45.0))
        if k == 2:                                      # the tube's welded seam, along the top
            weld(col, x, across, 0.07)
        if k == 1:                                      # three hand-painted strokes: nobody's insignia
            for a in (7.75, 8.1, 8.45):
                col[(np.abs(x - a - 0.15 * across) < 0.07) & (np.abs(across) < 0.30)] = (170, 162, 138)
        if k in (0, 4):
            m = (x > 14.35) & (x < 16.6) & (np.abs(across) < 0.30)
            if k == 4:                                  # the ejection port on the right
                col[m] = (14, 13, 12)
                col[m & ((np.abs(across) > 0.24) | (x < 14.45))] = (124, 116, 104)
    if cls == 1 and side:
        weld(col, x, np.where((x > 7.6) & (x < 14.8), z + 5.18, 9.0), 0.06)
        weld(col, z, np.where((z < -5.0) & (z > -7.6), x - 15.2 + 0.226 * (z + 5.0), 9.0), 0.06)
    if side and cls == 0 and z.mean() < -11.0:
        # the drum: pressed spokes, a ring, a shadow at the hub
        r, a = np.hypot(x - MX, z - MZ), np.degrees(np.arctan2(z - MZ, x - MX))
        col[(np.abs(r - 1.55) < 0.05)] *= 0.55
        col[(r > 0.85) & (r < 1.45) & (((a + 371.0) % 45.0) < 9.0)] *= 0.62
        col[(r > 0.85) & (r < 1.45) & (((a + 362.0) % 45.0) < 5.0)] *= 1.22
        col[r < 0.80] *= 0.55
    return col


def kj_glow_decals(P, n, cls, col, dist):
    x, y, z = P[:, 0], P[:, 1], P[:, 2]
    if cls == 4 and abs(n.x) > 0.7:
        r = np.hypot(y - Cy, z + 2.78)
        col[r < 0.11] = (255, 226, 160)
    if cls == 4 and abs(n.x) <= 0.7:
        col *= 0.80
    if cls == 5 and abs(n.y) > 0.7:
        col[:] = (214, 104, 24)
        col[((x + 20.0) / 0.30) % 1.0 < 0.30] = (70, 32, 6)
    return col


LOW = globals().get("LOW", False)
PFX = "KJL_" if LOW else "KJ_"
fp = [bpy.data.objects[PFX + n] for n in ("frame", "mag", "bolt", "trigger")]
gl = [bpy.data.objects[PFX + n] for n in ("glow", "magglow")]
unwrap(fp, margin=0.012 if LOW else 0.004)
unwrap(gl, margin=0.04)
stem = "jackal_p" if LOW else "jackal"
im = paint(fp, 256 if LOW else 512, OUT_DIR + "/" + stem + ".png", decals=kj_decals)
img = paint(gl, 32 if LOW else 64, OUT_DIR + "/" + stem + "_glow.png", decals=kj_glow_decals, glow=True)
if not LOW:
    apply_texture("KJ", im, ["polymer", "gunmetal", "rubber", "housing", "bore"])
    apply_texture("KJ", img, ["glow_teal", "glow_red"])
counts = export(fp + gl, OUT_DIR + ("/p_gun.json" if LOW else "/v_gun.json"),
                lambda ob: "glow" if ob.name.endswith("glow") else "main",
                muzzle=bpy.data.objects[PFX + "muzzle"].location)
print(stem, counts, sum(counts.values()))

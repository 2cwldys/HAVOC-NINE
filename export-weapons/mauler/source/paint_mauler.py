# The Mauler's colours and details for smartpistol/source/paint.py, and the run that unwraps, paints and exports it. Run by run_mauler.py.
import bpy
import numpy as np

OUT_DIR = globals()["KM_OUT"]
# the insurgents' look: worn gunmetal, olive sheet, rust, cloth, one amber light
BASE.update({0: (84, 92, 58), 1: (62, 58, 54), 2: (112, 92, 66), 3: (44, 41, 38), 4: (255, 140, 40), 5: (255, 140, 40), 6: (8, 8, 8),
             7: (168, 124, 52), 8: (128, 68, 38), 9: (98, 94, 88)})
WORN.update({0: (150, 148, 118), 1: (152, 144, 134), 2: (152, 130, 98), 3: (112, 104, 96), 4: (255, 220, 150), 5: (255, 220, 150), 6: (24, 24, 24),
             7: (236, 200, 120), 8: (172, 104, 62), 9: (176, 170, 160)})
RUST = np.array((128, 68, 38), np.float32)


def smooth_noise(P, scale, seed=0):
    """Value noise of a 3D place, eased between its corners, 0 to 1 (rust and grime with soft shapes)."""
    q = P / scale + seed * 17.31
    i = np.floor(q).astype(np.int64)
    f = q - i
    f = f * f * (3 - 2 * f)
    out = np.zeros(len(P))
    for dx in (0, 1):
        for dy in (0, 1):
            for dz in (0, 1):
                h = ((i[:, 0] + dx) * 73856093) ^ ((i[:, 1] + dy) * 19349663) ^ ((i[:, 2] + dz) * 83492791)
                h = (h ^ (h >> 13)) * 1274126177
                v = ((h ^ (h >> 16)) & 0xFFFF) / 65535.0
                w = (f[:, 0] if dx else 1 - f[:, 0]) * (f[:, 1] if dy else 1 - f[:, 1]) * (f[:, 2] if dz else 1 - f[:, 2])
                out += v * w
    return out


def grit(P, seed=0):
    return 0.55 * smooth_noise(P, 1.5, seed) + 0.30 * smooth_noise(P, 0.55, seed + 1) + 0.15 * smooth_noise(P, 0.2, seed + 2)


def rusted(P, col, amount, seed=0):
    """Rust patches where the noise is high, their rim darker; amount 0 to 1."""
    g = grit(P, seed)
    lum = np.clip(col.mean(1) / 86.0, 0.35, 1.08)[:, None]
    m = g > 1 - amount
    rim = m & (g < 1 - amount + 0.03)
    speck = 0.8 + 0.4 * smooth_noise(P, 0.16, seed + 5)
    col[m] = (RUST * lum * speck[:, None])[m]
    col[rim] *= 0.72
    return col


def weld(col, along, across, at, width=0.09):
    """A bead of weld: a row of bright and dark scales along a line."""
    m = np.abs(across - at) < width
    s = (along / 0.17) % 1.0
    col[m] = np.where((s < 0.55)[:, None], (104, 97, 88), (62, 55, 49))[m]
    return col


def wound(P, col, along, slant):
    """Cloth strips wound round a grip: overlapping slanted bands, a dark line at each edge, a weave."""
    u = (along + slant) / 0.62
    s = u % 1.0
    tone = 0.86 + 0.26 * ((np.floor(u) * 0.618) % 1.0)
    weave = 1.0 if globals().get("LOW", False) else 0.93 + 0.12 * (((along / 0.13) % 1.0) < 0.5)   # too fine for the small picture
    col *= (tone * weave * (0.8 + 0.35 * s))[:, None]
    col[s < 0.13] *= 0.45
    return col


def km_decals(P, n, cls, col, dist):
    x, y, z = P[:, 0], P[:, 1], P[:, 2]
    side = abs(n.y) > 0.7
    if cls == 0:
        col *= (0.86 + 0.28 * grit(P, 3))[:, None]
        col = rusted(P, col, 0.36, 7)
        # chips to bare metal, small and bright
        chip = (smooth_noise(P, 0.32, 11) > 0.86) & (smooth_noise(P, 1.7, 12) > 0.5)
        col[chip] = np.array((140, 134, 122), np.float32) * (0.75 + 0.3 * max(n.z, 0))
        if side and 7.0 < x.mean() < 12.6 and z.mean() < -5.3:
            # the box: pressed ribs, a weld down its front corner, three tally marks in old paint
            for a in (-6.3, -7.7):
                col[np.abs(z - a) < 0.05] *= 0.55
                col[np.abs(z - a + 0.1) < 0.05] *= 1.3
            for a in (8.5, 8.85, 9.2):
                m = (np.abs(x - a - 0.12 * (z + 7)) < 0.09) & (z > -7.45) & (z < -6.55) & (smooth_noise(P, 0.25, 21) > 0.25)
                col[m] = (176, 164, 132)
            weld(col, z, x, 12.2)
        if side and x.mean() < -2.5:
            weld(col, z, x, -5.05)
        if side and 12.4 < x.mean() < 20.8:
            for a in (13.4, 14.4, 15.4, 19.4):
                col[(np.abs(x - a) < 0.17) & (z > -4.72) & (z < -4.15)] = (20, 18, 17)
        if n.z > 0.7 and z.mean() > -2.3:
            # the feed cover: a weld along each side of its rib
            weld(col, x, np.abs(y + 2.86), 0.42, 0.05)
    if cls in (1, 3, 9):
        col *= (0.80 + 0.40 * grit(P, 31))[:, None]
        # scuffs: short bright scratches along the gun
        q = np.stack([x * 0.22, y, z], 1)
        sc = smooth_noise(q, 0.12, 33) > (0.88 if cls == 3 else 0.84)
        sc &= smooth_noise(P, 1.1, 34) > 0.5
        col[sc] = col[sc] * 1.35 + 10
        col = rusted(P, col, {1: 0.30, 3: 0.24, 9: 0.33}[cls], 41)
    if cls == 1 and x.mean() > 25.0 and abs(n.x) < 0.5:
        for a in (25.45, 25.95):   # the flash hider's slots
            col[(x > a) & (x < a + 0.26) & (np.abs(n.z) < 0.5 or n.z > 0)] = (12, 11, 10)
    if 22.0 < x.mean() < 26.7 and cls in (1, 3):
        col *= (1.0 - 0.35 * np.clip((x - 24.0) / 2.6, 0, 1))[:, None]   # soot
    if cls == 8:
        col = np.minimum(col, 1.12 * np.array(BASE[8], np.float32)) * (0.62 + 0.66 * grit(P, 51))[:, None]
        m = smooth_noise(P, 0.5, 52) > 0.72
        col[m] = col[m] * 0.55 + np.array((40, 36, 33), np.float32) * 0.45
    if cls == 2:
        col *= (0.80 + 0.36 * grit(P, 61))[:, None]
        if x.mean() > 10.0 and z.mean() > -2.2:
            col = wound(P, col, x, 0.35 * y)
        else:
            col = wound(P, col, z, 0.30 * x)
        stain = smooth_noise(P, 0.9, 63) > 0.68
        col[stain] *= 0.72
    if cls == 7:
        col[(np.abs(x - 5.2) < 0.05)] *= 0.45    # the rim's groove
        col[x > 6.75] *= 0.78
    return col


def km_glow_decals(P, n, cls, col, dist):
    x, y, z = P[:, 0], P[:, 1], P[:, 2]
    if abs(n.x) > 0.7 and x.mean() < 9.3:
        # the gauge: a dim amber face, ticks round it, a needle
        u, v = y + 3.07, z + 2.02
        r, a = np.hypot(u, v), np.arctan2(v, u)
        col[:] = (96, 44, 10)
        col[(r > 0.15) & (((a / 0.52) % 1.0) < 0.45)] = (255, 190, 90)
        t = u * 0.75 + v * 0.66
        col[(np.abs(u * 0.66 - v * 0.75) < 0.028) & (t > -0.04) & (t < 0.17)] = (255, 236, 180)
        col[r > 0.215] = (30, 16, 8)
    return col


LOW = globals().get("LOW", False)
PFX = "KML_" if LOW else "KM_"
fp = [bpy.data.objects[PFX + n] for n in ["frame", "box", "cover", "trigger"] + ["round%d" % i for i in range(1, 8)]]
gl = [bpy.data.objects[PFX + n] for n in ("glow", "boxglow")]
unwrap(fp, margin=0.010 if LOW else 0.004)
unwrap(gl, margin=0.04)
stem = "mauler_p" if LOW else "mauler"
im = paint(fp, 256 if LOW else 512, OUT_DIR + "/" + stem + ".png", decals=km_decals)
img = paint(gl, 32 if LOW else 64, OUT_DIR + "/" + stem + "_glow.png", decals=km_glow_decals, glow=True)
counts = export(fp + gl, OUT_DIR + ("/p_gun.json" if LOW else "/v_gun.json"),
                lambda ob: "glow" if ob.name.endswith("glow") else "main",
                muzzle=bpy.data.objects[PFX + "muzzle"].location)
print(stem, counts, sum(counts.values()))

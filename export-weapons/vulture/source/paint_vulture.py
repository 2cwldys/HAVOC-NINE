# The Vulture's colours and details for smartpistol/source/paint.py, and the run that unwraps, paints and exports it. Run by run_vulture.py.
import bpy
import numpy as np

OUT_DIR = globals()["KU_OUT"]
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


def ku_decals(P, n, cls, col, dist):
    x, y, z = P[:, 0], P[:, 1], P[:, 2]
    side = abs(n.y) > 0.7
    if cls == 0:
        col *= (0.86 + 0.28 * grit(P, 3))[:, None]
        col = rusted(P, col, 0.35, 9)
        chip = (smooth_noise(P, 0.32, 11) > 0.86) & (smooth_noise(P, 1.7, 12) > 0.5)
        col[chip] = np.array((140, 134, 122), np.float32) * (0.75 + 0.3 * max(n.z, 0))
        if side and 10.8 < x.mean() < 16.6 and z.mean() < -6.3:
            weld(col, x, z, -6.62)
            for a in (12.1, 13.6, 15.1):
                col[(np.abs(x - a) < 0.30) & (np.abs(z + 7.3) < 0.13)] = (22, 20, 18)
        if x.mean() > 18.0 and z.mean() > -4.2:
            # the scope's bell: old tan paint showing at its rim
            m = (x > 20.35) & (smooth_noise(P, 0.4, 15) > 0.22)
            col[m] = np.array((134, 120, 96), np.float32) * (col[m].mean(1) / 78.0)[:, None]
    if cls in (1, 3, 9):
        col *= (0.80 + 0.40 * grit(P, 31))[:, None]
        q = np.stack([x * 0.22, y, z], 1)
        sc = smooth_noise(q, 0.12, 33) > (0.88 if cls == 3 else 0.84)
        sc &= smooth_noise(P, 1.1, 34) > 0.5
        col[sc] = col[sc] * 1.35 + 10
        col = rusted(P, col, {1: 0.28, 3: 0.22, 9: 0.33}[cls], 43)
        if 51.0 < x.mean() < 53.0 and abs(n.x) < 0.5:
            weld(col, np.arctan2(z + 5.23, y + 4.86) * 0.5, x, 52.30, 0.10)
        if 28.0 < x.mean() < 40.0 and abs(n.x) < 0.5:
            weld(col, np.arctan2(z + 5.23, y + 4.86) * 0.5, x, 28.75, 0.10)
    if x.mean() > 52.2 and cls in (1, 3, 8):
        col *= (1.0 - 0.40 * np.clip((x - 52.5) / 3.5, 0, 1))[:, None]   # soot
        if side and cls != 1:
            col[np.abs(z + 5.25) < 0.62] = (12, 11, 10)     # the brake's two cuts
    if cls == 8:
        col = np.minimum(col, 1.12 * np.array(BASE[8], np.float32)) * (0.62 + 0.66 * grit(P, 51))[:, None]
        m = smooth_noise(P, 0.5, 52) > 0.72
        col[m] = col[m] * 0.55 + np.array((40, 36, 33), np.float32) * 0.45
    if cls == 2:
        col *= (0.80 + 0.36 * grit(P, 61))[:, None]
        if z.mean() < -7.9 and x.mean() < 8:
            col = wound(P, col, z, 0.30 * x)            # the grip
        elif abs(n.x) < 0.7:
            col = wound(P, col, x, 0.45 * z + 0.3 * y)  # stock, forend, barrel, bell
        stain = smooth_noise(P, 0.9, 63) > 0.68
        col[stain] *= 0.72
    if cls == 1 and side and 11.4 < x.mean() < 15.8 and z.mean() < -8.0:
        for a in (-11.2, -10.4, -8.3, -7.5):   # the magazine's pressed ribs
            col[np.abs(z - a) < 0.06] *= 0.6
            col[np.abs(z - a + 0.12) < 0.06] *= 1.25
    return col


def ku_glow_decals(P, n, cls, col, dist):
    x, y, z = P[:, 0], P[:, 1], P[:, 2]
    if cls == 4:
        # the glass: nearly dark, a thin amber ring and cross
        u, v = y + 4.86, z + 2.95
        r = np.hypot(u, v)
        col[:] = np.array((34, 18, 9), np.float32)
        col[(r > 0.30) & (u + v > 0.55)] = (70, 40, 20)
        if abs(n.x) > 0.7:
            col[(np.minimum(np.abs(u), np.abs(v)) < 0.018) & (r > 0.14) & (r < 0.44)] = (214, 116, 34)
            col[np.abs(r - 0.46) < 0.022] = (150, 78, 24)
            col[r < 0.045] = (255, 220, 150)
        col[r > 0.62] = (16, 12, 10)
    return col


LOW = globals().get("LOW", False)
PFX = "KUL_" if LOW else "KU_"
fp = [bpy.data.objects[PFX + n] for n in ("frame", "mag", "bolt", "trigger")]
gl = [bpy.data.objects[PFX + "glow"]]
unwrap(fp, margin=0.010 if LOW else 0.004)
unwrap(gl, margin=0.04)
stem = "vulture_p" if LOW else "vulture"
im = paint(fp, 256 if LOW else 512, OUT_DIR + "/" + stem + ".png", decals=ku_decals)
img = paint(gl, 32 if LOW else 128, OUT_DIR + "/" + stem + "_glow.png", decals=ku_glow_decals, glow=True)
counts = export(fp + gl, OUT_DIR + ("/p_gun.json" if LOW else "/v_gun.json"),
                lambda ob: "glow" if ob.name.endswith("glow") else "main",
                muzzle=bpy.data.objects[PFX + "muzzle"].location)
print(stem, counts, sum(counts.values()))

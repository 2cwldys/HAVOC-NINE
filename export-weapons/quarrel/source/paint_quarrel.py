# The Quarrel's colours and details for smartpistol/source/paint.py, and the run that unwraps, paints and exports it. Run by run_quarrel.py.
import bpy
import numpy as np

OUT_DIR = globals()["SQ_OUT"]
LOW = globals().get("LOW", False)
Cy = -2.85
Uz = 2.5 if LOW else 0.0
Az = -2.95 + Uz
# the look of the guns both sides carry (the Breaker, the Warden): tan polymer, neutral dark metal, a dim white-green light; the rockets
# dull red with brass collars, amber lights on their cassette
BASE.update({0: (134, 120, 96), 1: (62, 64, 69), 2: (32, 32, 33), 3: (47, 49, 53), 4: (176, 220, 184), 5: (255, 176, 66), 6: (8, 8, 9),
             7: (118, 44, 36), 8: (166, 132, 72)})
WORN.update({0: (184, 172, 146), 1: (112, 116, 122), 2: (66, 66, 66), 3: (104, 108, 114), 4: (225, 245, 228), 5: (255, 232, 180), 6: (24, 24, 26),
             7: (160, 84, 72), 8: (226, 200, 140)})
RED = np.array((112, 46, 38), np.float32)


def sq_decals(P, n, cls, col, dist):
    x, y, z = P[:, 0], P[:, 1], P[:, 2] - Uz
    side = abs(n.y) > 0.7
    a = Az - Uz
    if cls == 0:
        g = np.floor((x + 30) / 0.16).astype(int) * 7 + np.floor((z + 30) / 0.16).astype(int) * 13 + np.floor((y + 30) / 0.16).astype(int) * 5
        col *= (0.975 + 0.05 * ((g % 5) / 4.0))[:, None]     # moulded polymer: a fine grain
    lum = (col.mean(1) / 118.0)[:, None]
    if cls == 0 and side and 13 < x.mean() < 21:
        # the long shell: a raked red band at its back, slots at its front, seams
        u = x - 0.5 * (z - a)
        col[(u > 13.95) & (u < 14.45) & (np.abs(z - a) > 0.25)] = (RED * lum)[(u > 13.95) & (u < 14.45) & (np.abs(z - a) > 0.25)]
        for k in range(5):
            m = (u > 16.0 + 0.62 * k) & (u < 16.32 + 0.62 * k) & (z > a + 0.35) & (z < a + 1.0)
            col[m] = (18, 18, 20)
        col[np.abs(z - a + 0.62) < 0.035] *= 0.55
        for bx, bz in ((13.8, -1.95), (13.8, -3.95), (19.3, -3.6), (19.3, -2.3)):
            col[np.hypot(x - bx, z - bz) < 0.12] *= 0.45
    if cls == 0 and side and x.mean() < 7.2 and z.mean() > -4.6:
        # the receiver's plate: a groove, bolts
        col[(np.abs(z + 3.85) < 0.05) & (x > 3.3) & (x < 6.4)] *= 0.55
        for bx, bz in ((3.4, -2.45), (6.7, -2.45), (3.4, -4.1)):
            col[np.hypot(x - bx, z - bz) < 0.12] *= 0.45
    if cls == 0 and side and z.mean() < -5.5 and x.mean() > 7:
        # the cassette: two long windows with the rockets' flanks in them, a red corner
        for zz in (-5.95, -7.35):
            w = (np.abs(z - zz) < 0.40) & (x > 8.0) & (x < 11.5)
            col[w] = (24, 24, 26)
            r = (np.abs(z - zz) < 0.28) & (x > 8.0) & (x < 11.5)
            shade = np.clip(1.15 - 1.6 * np.abs(z - zz - 0.08), 0.4, 1.2)[:, None]
            col[r] = (np.array((104, 100, 88), np.float32) * shade)[r]
            col[r & (x > 10.6) & (x < 10.95)] = (np.array((166, 132, 72), np.float32) * shade)[r & (x > 10.6) & (x < 10.95)]
            col[r & (x >= 10.95)] = (np.array((118, 44, 36), np.float32) * shade)[r & (x >= 10.95)]
    if cls == 0 and n.z > 0.7 and x.mean() > 13:
        col[np.abs(x - 13.9) < 0.05] *= 0.55
    if cls == 1 and n.x > 0.7 and x.mean() > 26.4:
        for sy in (-0.74, 0.74):
            for sz in (-0.74, 0.74):
                d = np.hypot(y - Cy - sy, z - a - sz)
                col[d < 0.54] = (7, 7, 8)                      # the four bores
    if cls == 1 and side and 8 < x.mean() < 12.2 and z.mean() > -5.6 and z.mean() < -4.4:
        col[(x > 7.55) & (x < 9.45) & (z > -5.32) & (z < -4.86)] = (14, 14, 15)   # behind the lights
    if cls == 1 and side and 12 < x.mean() and z.mean() > -4.6:
        g = (x > 25.0) & (x < 25.25) & (np.abs(z - a) < 1.0)
        col[g] *= 0.45
    if cls == 3 and n.z > 0.7 and x.mean() > 13:
        col[((x - 14.0) / 0.52) % 1.0 < 0.42] *= 0.5           # the rail's teeth
    if cls == 3 and side and 8 < x.mean() < 12.8:
        # the housing's vents and a pale arrow: which way the rockets leave
        for k in range(4):
            u = x - 0.5 * (z + 2.6)
            col[(u > 8.75 + 0.36 * k) & (u < 8.95 + 0.36 * k) & (z > -3.2) & (z < -2.1)] = (16, 17, 19)
        t = (x > 10.9) & (x < 11.9) & (np.abs(z + 2.65) < 0.40 * (11.9 - x))
        col[t] = (150, 146, 130)
    if cls == 2:
        gx, gz = ((x + 20.0) / 0.26) % 1.0, ((z + 20.0) / 0.26) % 1.0
        col[(gx < 0.45) & (gz < 0.45)] *= 0.6
        col[(gx < 0.45) & (gz >= 0.45) & (gz < 0.62)] *= 1.35
    return col


PFX = "SQL_" if LOW else "SQ_"
fp = [bpy.data.objects[PFX + n] for n in ("frame", "front", "sight", "box", "trigger")]
gl = [bpy.data.objects[PFX + n] for n in ("glow", "sightglow", "boxglow")]
unwrap(fp, margin=0.012 if LOW else 0.004)
unwrap(gl, margin=0.04)
stem = "quarrel_p" if LOW else "quarrel"
im = paint(fp, 256 if LOW else 512, OUT_DIR + "/" + stem + ".png", decals=sq_decals)
img = paint(gl, 32 if LOW else 64, OUT_DIR + "/" + stem + "_glow.png", glow=True)
counts = export(fp + gl, OUT_DIR + ("/p_gun.json" if LOW else "/v_gun.json"),
                lambda ob: "glow" if ob.name.endswith("glow") else "main",
                muzzle=bpy.data.objects[PFX + "muzzle"].location)
print(stem, counts, sum(counts.values()))

# The Kestrel's colours and details for smartpistol/source/paint.py, and the run that unwraps, paints and exports it. Run by run_kestrel.py.
import bpy
import numpy as np

OUT_DIR = globals()["HK_OUT"]
Cy = -6.15
# the MSR's look, the Halcyon's palette: pale blue-grey armour over a dark core, blue light
BASE.update({0: (136, 146, 158), 1: (50, 54, 62), 2: (27, 29, 33), 3: (38, 44, 58), 4: (70, 165, 255), 5: (255, 170, 50), 6: (8, 8, 10)})
WORN.update({0: (205, 212, 220), 1: (122, 130, 142), 2: (62, 65, 70), 3: (98, 110, 132), 4: (215, 240, 255), 5: (255, 235, 190), 6: (24, 24, 28)})
NAVY = np.array((38, 66, 118), np.float32)


def hk_decals(P, n, cls, col, dist):
    x, y, z = P[:, 0], P[:, 1], P[:, 2]
    side = abs(n.y) > 0.7
    lum = (col.mean(1) / 146.0)[:, None]
    if cls == 0 and side:
        # navy: a raked band at the receiver plate's back, the shroud's tail
        u = x - 0.45 * (z + 4.5)
        band = (((u > 9.55) & (u < 10.0)) | ((u > 15.0) & (u < 15.45))) & (z > -5.5) & (z < -3.4)
        band |= (u > 17.0) & (u < 17.75) & (z > -5.7) & (z < -4.0)
        col[band] = NAVY * lum[band]
        # panel seams
        rec = (x > 8.8) & (x < 16.3) & (z > -5.45) & (z < -3.45)
        col[rec & (np.abs(x - 12.4) < 0.035)] *= 0.5
        col[rec & (np.abs(z + 4.95) < 0.035) & (x > 10.4) & (x < 14.8)] *= 0.55
        # the shroud's cooling slots, raked, in its lower shell
        v = x - 0.5 * (z + 4.8)
        for a in (18.5, 19.2, 19.9, 20.6):
            col[(v > a) & (v < a + 0.33) & (z > -5.2) & (z < -4.38)] = (20, 22, 26)
        # bolts at the plates' corners
        for bx, bz in ((9.25, -5.12), (14.75, -5.12), (15.85, -3.8), (17.0, -4.35), (21.75, -4.3), (13.4, -6.15), (11.0, -7.0), (17.9, -2.95), (21.7, -2.95)):
            col[np.hypot(x - bx, z - bz) < 0.11] *= 0.45
        # the magazine well's grooves
        for a in (-7.35, -7.05, -6.75):
            col[(np.abs(z - a) < 0.045) & (x > 14.6) & (x < 16.6)] *= 0.6
    if cls == 0 and side and n.y < 0:
        # the ejection port on the right
        m = (x > 12.8) & (x < 14.7) & (z > -4.75) & (z < -4.18)
        col[m] = (18, 20, 24)
        col[m & ((z > -4.28) | (x < 12.92))] = (92, 100, 112)
    if cls == 0 and n.z > 0.7 and x.mean() > 17 and z.mean() > -3:
        # the shell's top: a navy chevron stripe and a seam
        k = x + 0.9 * np.abs(y - Cy)
        col[(k > 18.6) & (k < 19.1)] = NAVY * 1.15
        col[np.abs(k - 19.5) < 0.05] *= 0.5
    if cls == 1 and side:
        for a in (23.42, 23.78, 24.14):   # the collar's rings
            col[(x > a) & (x < a + 0.14) & (z > -4.5) & (z < -3.5)] = (14, 14, 16)
        for a in (-11.6, -11.1, -8.4, -7.9):   # the magazine's ribs
            u = z - 0.30 * (x - 16.3)
            col[(np.abs(u - a) < 0.06) & (x > 14.4) & (x < 18.0) & (z < -7.5) & (x > 14.6)] *= 0.6
    if cls == 3 and n.z > 0.7 and abs(z.mean() + 3.05) < 0.06:
        col[((x - 9.6) / 0.5) % 1.0 < 0.42] *= 0.5    # the spine's slots
    if cls == 2:
        gx, gz = ((x + 20.0) / 0.24) % 1.0, ((z + 20.0) / 0.24) % 1.0
        col[(gx < 0.45) & (gz < 0.45)] *= 0.55
        col[(gx < 0.45) & (gz >= 0.45) & (gz < 0.62)] *= 1.35
    return col


def hk_glow_decals(P, n, cls, col, dist):
    x, y, z = P[:, 0], P[:, 1], P[:, 2]
    if cls == 5:
        # the rounds behind the glass: stacked, tilted with the magazine
        u = z - 0.30 * (x - 16.33)
        col[((u + 20.0) / 0.28) % 1.0 < 0.28] = (90, 48, 10)
        col[np.hypot(x - 16.33, z + 9.75) > 0.36] = (255, 225, 160)
    return col


LOW = globals().get("LOW", False)
PFX = "HKL_" if LOW else "HK_"
fp = [bpy.data.objects[PFX + n] for n in ("frame", "mag", "bolt", "trigger")]
gl = [bpy.data.objects[PFX + n] for n in ("glow", "magglow")]
unwrap(fp, margin=0.016 if LOW else 0.006)
unwrap(gl, margin=0.04)
stem = "kestrel_p" if LOW else "kestrel"
im = paint(fp, 256 if LOW else 512, OUT_DIR + "/" + stem + ".png", decals=hk_decals)
img = paint(gl, 32 if LOW else 128, OUT_DIR + "/" + stem + "_glow.png", decals=hk_glow_decals, glow=True)
if not LOW:
    apply_texture("HK", im, ["polymer", "gunmetal", "rubber", "housing", "bore"])
    apply_texture("HK", img, ["glow_teal", "glow_red"])
counts = export(fp + gl, OUT_DIR + ("/p_gun.json" if LOW else "/v_gun.json"),
                lambda ob: "glow" if ob.name.endswith("glow") else "main",
                muzzle=bpy.data.objects[PFX + "muzzle"].location)
print(stem, counts, sum(counts.values()))

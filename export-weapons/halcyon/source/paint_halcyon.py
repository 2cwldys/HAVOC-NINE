# The Halcyon's colours and details for smartpistol/source/paint.py, and the run that unwraps, paints and exports it. Run by run_halcyon.py.
import bpy
import numpy as np

OUT_DIR = globals()["HC_OUT"]
Cy = -5.30
# the MSR's look: pale blue-grey armour over a dark core, blue light
BASE.update({0: (136, 146, 158), 1: (50, 54, 62), 2: (27, 29, 33), 3: (38, 44, 58), 4: (70, 165, 255), 5: (255, 170, 50), 6: (8, 8, 10)})
WORN.update({0: (205, 212, 220), 1: (122, 130, 142), 2: (62, 65, 70), 3: (98, 110, 132), 4: (215, 240, 255), 5: (255, 235, 190), 6: (24, 24, 28)})
NAVY = np.array((38, 66, 118), np.float32)


def hc_decals(P, n, cls, col, dist):
    x, y, z = P[:, 0], P[:, 1], P[:, 2]
    side = abs(n.y) > 0.7
    lum = (col.mean(1) / 146.0)[:, None]
    if cls == 0 and side:
        # a navy band down the receiver plate and one round the stock: the side's colour
        band = ((x - 0.45 * (z + 4)) > 14.0) & ((x - 0.45 * (z + 4)) < 14.55) & (z > -5.0)
        band |= ((x - 0.45 * (z + 4)) > 0.9) & ((x - 0.45 * (z + 4)) < 1.8) & (x < 5.5)
        col[band] = NAVY * lum[band]
        # panel seams
        for a in (8.7, 11.2):
            col[(np.abs(x - a) < 0.045) & (z > -4.9) & (z < -2.8)] *= 0.5
        col[(np.abs(z + 4.45) < 0.04) & (x > 7.4) & (x < 13.4)] *= 0.55
        # bolts at the plates' corners
        for bx, bz in ((7.75, -4.65), (13.6, -4.62), (14.55, -3.1), (16.3, -3.15), (21.3, -3.2), (-0.8, -3.3), (4.7, -3.35)):
            r = np.hypot(x - bx, z - bz)
            col[r < 0.13] *= 0.45
        # handguard vents
        for a in (18.5, 19.2, 19.9, 20.6):
            u = x - 0.35 * (z + 3.8)
            col[(u > a) & (u < a + 0.32) & (z > -4.15) & (z < -3.3)] = (20, 22, 26)
        # the magazine well's grooves
        for a in (-6.7, -6.4, -6.1):
            col[(np.abs(z - a) < 0.05) & (x > 12.0) & (x < 14.7)] *= 0.6
    if cls == 0 and side and n.y < 0:
        # the ejection port on the right
        m = (x > 11.5) & (x < 13.6) & (z > -4.3) & (z < -3.6)
        col[m] = (18, 20, 24)
        col[m & ((z > -3.72) | (x < 11.62))] = (92, 100, 112)
    if cls == 1 and side:
        for a in (28.45, 29.15, 29.85):   # the brake's ports
            col[(x > a) & (x < a + 0.38) & (z > -4.17) & (z < -3.67)] = (12, 12, 14)
        for a in (-10.4, -9.6, -8.8, -8.0):   # the magazine's ribs
            m = (np.abs(z - a) < 0.07) & (x > 11.8) & (z < -7.2)
            col[m] *= 0.6
    if cls == 3 and n.z > 0.7 and z.mean() < -2.2:
        col[((x - 7.9) / 0.55) % 1.0 < 0.45] *= 0.5    # the rail's slots
    if cls == 2:
        gx, gz = ((x + 20.0) / 0.24) % 1.0, ((z + 20.0) / 0.24) % 1.0
        col[(gx < 0.45) & (gz < 0.45)] *= 0.55
        col[(gx < 0.45) & (gz >= 0.45) & (gz < 0.62)] *= 1.35
    return col


def hc_glow_decals(P, n, cls, col, dist):
    x, y, z = P[:, 0], P[:, 1], P[:, 2]
    if cls == 4 and abs(n.x) > 0.7:
        # the pane: a dim blue field, a bright ring and dot
        u, v = (y - Cy) / 0.44, (z + 1.29) / 0.49
        r = np.hypot(u, v)
        col[:] = (14, 36, 66)
        col[np.abs(r - 0.62) < 0.10] = (110, 200, 255)
        col[r < 0.14] = (255, 90, 60)
    if cls == 5:
        col[((z + 20.0) / 0.42) % 1.0 < 0.25] = (90, 48, 10)
    return col


LOW = globals().get("LOW", False)
PFX = "HCL_" if LOW else "HC_"
fp = [bpy.data.objects[PFX + n] for n in ("frame", "mag", "bolt", "trigger")]
gl = [bpy.data.objects[PFX + n] for n in ("glow", "magglow")]
unwrap(fp, margin=0.016 if LOW else 0.006)
unwrap(gl, margin=0.04)
stem = "halcyon_p" if LOW else "halcyon"
im = paint(fp, 256 if LOW else 512, OUT_DIR + "/" + stem + ".png", decals=hc_decals)
img = paint(gl, 32 if LOW else 128, OUT_DIR + "/" + stem + "_glow.png", decals=hc_glow_decals, glow=True)
if not LOW:
    apply_texture("HC", im, ["polymer", "gunmetal", "rubber", "housing", "bore"])
    apply_texture("HC", img, ["glow_teal", "glow_red"])
counts = export(fp + gl, OUT_DIR + ("/p_gun.json" if LOW else "/v_gun.json"),
                lambda ob: "glow" if ob.name.endswith("glow") else "main",
                muzzle=bpy.data.objects[PFX + "muzzle"].location)
print(stem, counts, sum(counts.values()))

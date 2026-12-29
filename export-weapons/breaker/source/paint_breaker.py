# The Breaker's colours and details for smartpistol/source/paint.py, and the run that unwraps, paints and exports it. Run by run_breaker.py.
import bpy
import numpy as np

OUT_DIR = globals()["SB_OUT"]
LOW = globals().get("LOW", False)
Cy = -5.57
# the shared look: tan polymer, neutral dark grey metal, a dim white-green dot; the shells dull red with brass heads
BASE.update({0: (134, 120, 96), 1: (62, 64, 69), 2: (32, 32, 33), 3: (47, 49, 53), 4: (176, 220, 184), 5: (176, 220, 184), 6: (8, 8, 9),
             7: (118, 44, 36), 8: (166, 132, 72)})
WORN.update({0: (184, 172, 146), 1: (112, 116, 122), 2: (66, 66, 66), 3: (104, 108, 114), 4: (225, 245, 228), 5: (225, 245, 228), 6: (24, 24, 26),
             7: (160, 84, 72), 8: (226, 200, 140)})


def sb_decals(P, n, cls, col, dist):
    x, y, z = P[:, 0], P[:, 1], P[:, 2]
    side = abs(n.y) > 0.7
    if cls == 0:
        # moulded polymer: a fine grain
        g = np.floor((x + 30) / 0.16).astype(int) * 7 + np.floor((z + 30) / 0.16).astype(int) * 13 + np.floor((y + 30) / 0.16).astype(int) * 5
        col *= (0.975 + 0.05 * ((g % 5) / 4.0))[:, None]
    if cls == 0 and side and x.mean() < 7:
        # the stock's upper beam: a long groove and a seam before the receiver
        col[(np.abs(z + 3.95) < 0.07) & (x > 0.0) & (x < 4.9)] *= 0.55
        col[(np.abs(x - 5.2) < 0.05) & (z > -4.8)] *= 0.55
    if cls == 1 and side and n.y < 0:
        # the port behind the bolt on the right
        m = (x > 9.9) & (x < 16.2) & (z > -3.52) & (z < -2.52) & (y > Cy - 0.76)
        col[m] = (16, 17, 19)
    if cls == 1 and side and x.mean() > 30.5:
        for a in (31.35, 31.85, 32.35):   # the muzzle block's ports
            col[(x > a) & (x < a + 0.26) & (z > -3.25) & (z < -2.55)] = (12, 12, 13)
    if cls == 3 and side and 10 < x.mean() < 17 and z.mean() < -3.6:
        # the receiver plate: a groove and slanted cuts at its front
        col[(np.abs(z + 4.24) < 0.04) & (x > 11.0) & (x < 14.4)] *= 0.55
        for a in (14.7, 15.15, 15.6):
            u = x - 0.5 * (z + 4.2)
            col[(u > a) & (u < a + 0.2) & (z > -4.55) & (z < -3.9)] *= 0.45
    if cls == 3 and n.z > 0.6 and LOW and x.mean() > 17:
        col[((x - 17.2) / 1.115) % 1.0 > 0.72] = (16, 17, 19)   # the shield's gaps, painted on the light copy
    if cls == 7:
        col[np.abs(z + 4.58) < 0.03] *= 0.6                     # the crimp of the racked shells
    if cls == 2:
        gx, gz = ((x + 20.0) / 0.26) % 1.0, ((z + 20.0) / 0.26) % 1.0
        col[(gx < 0.45) & (gz < 0.45)] *= 0.6
        col[(gx < 0.45) & (gz >= 0.45) & (gz < 0.62)] *= 1.35
    return col


PFX = "SBL_" if LOW else "SB_"
fp = [bpy.data.objects[PFX + n] for n in ("frame", "pump", "bolt", "trigger") + (() if LOW else ("shell",))]
gl = [bpy.data.objects[PFX + "glow"]]
unwrap(fp, margin=0.012 if LOW else 0.004)
unwrap(gl, margin=0.04)
stem = "breaker_p" if LOW else "breaker"
im = paint(fp, 256 if LOW else 512, OUT_DIR + "/" + stem + ".png", decals=sb_decals)
img = paint(gl, 32, OUT_DIR + "/" + stem + "_glow.png", glow=True)
if not LOW:
    apply_texture("SB", im, ["polymer", "gunmetal", "rubber", "housing", "bore", "hull", "brass"])
    apply_texture("SB", img, ["glow_teal", "glow_red"])
counts = export(fp + gl, OUT_DIR + ("/p_gun.json" if LOW else "/v_gun.json"),
                lambda ob: "glow" if ob.name.endswith("glow") else "main",
                muzzle=bpy.data.objects[PFX + "muzzle"].location)
print(stem, counts, sum(counts.values()))

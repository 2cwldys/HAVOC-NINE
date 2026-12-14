# The Smart SMG's details for paint.py (decals by place on the gun) and the run that unwraps, paints and exports
# the gun (LOW: the p_/w_ copy). Run inside Blender after blocks.py, paint.py, uvexport.py (smartpistol/source)
# and model_smartsmg.py; run_smartsmg.py does all of it.
import bpy
import numpy as np
import os

OUT_DIR = globals().get("SM_OUT", "C:/tmp/BL/smartsmg")
os.makedirs(OUT_DIR, exist_ok=True)
Cy = -6.12


def sm_decals(P, n, cls, col, dist):
    x, y, z = P[:, 0], P[:, 1], P[:, 2]
    side = abs(n.y) > 0.7
    if cls == 1 and side:
        # upper receiver: the ejection port (far side), a seam, grip grooves at the back
        if n.y < 0:
            col[(x > 13.0) & (x < 15.6) & (z > -4.2) & (z < -3.2)] *= 0.35
        col[(np.abs(z + 3.70) < 0.035) & (x > 10.9) & (x < 20.3)] *= 0.6
        band = (x > 8.3) & (x < 9.9) & (z > -4.4) & (z < -3.0)
        ph = ((x - 8.3) / 0.25) % 1.0
        col[band & (ph < 0.4)] *= 0.5
        # the muzzle brake's ports
        for a in (22.95, 23.35):
            col[(x > a) & (x < a + 0.22) & (z > -4.25) & (z < -3.65)] *= 0.3
    if cls == 3 and n.z > 0.7 and z.mean() > -2.6 and z.mean() < -2.3:
        # rail slots
        col[(((x - 9.4) / 0.5) % 1.0 < 0.45)] *= 0.55
    if cls == 0 and side:
        # handguard vents, a panel seam on the lower receiver, the selector mark
        for a in (17.5, 18.3, 19.1, 19.9, 20.7):
            col[(x > a) & (x < a + 0.42) & (z > -5.65) & (z < -4.95)] *= 0.4
        col[(np.abs(x - 11.0) < 0.04) & (z > -6.5) & (z < -4.7)] *= 0.55
        m = (x > 15.3) & (x < 15.7) & (z > -5.6) & (z < -5.2)
        col[m] = col[m] * 0.5 + 45
    if cls == 0 and abs(n.y) > 0.7 and x.mean() > 19.5 and z.mean() < -6.0:
        # the foregrip's finger grooves
        for a in (-9.2, -7.3, -6.6):
            col[np.abs(z - a) < 0.07] *= 0.55
    if cls == 0 and n.x < -0.7 and x.mean() < 7.5:
        # the butt plate's back: a dark slot and a lit rim
        m = (np.abs(y - Cy) < 0.42) & (z > -6.0) & (z < -4.45)
        col[m] *= 0.45
    if cls == 2:
        gx = ((x - 6.0) / 0.22) % 1.0
        gz = ((z + 12.0) / 0.22) % 1.0
        col[(gx < 0.45) & (gz < 0.45)] *= 0.55
        col[(gx < 0.45) & (gz >= 0.45) & (gz < 0.6)] *= 1.3
    if cls == 3 and side and z.mean() > -2.5:
        for a in (13.2, 13.7, 14.2):
            col[(x > a) & (x < a + 0.25) & (z > -2.1) & (z < -1.5)] *= 0.45
    if cls == 1 and side and z.mean() < -6:
        # the magazine's witness holes
        for a in (-11.6, -10.6, -9.6):
            col[(np.abs(z - a) < 0.16) & (np.abs(x - (13.6 + (a + 9.6) * -0.03)) < 0.16)] *= 0.35
    return col


def sm_glow_decals(P, n, cls, col, dist):
    x, y, z = P[:, 0], P[:, 1], P[:, 2]
    if cls == 4 and n.x < -0.7:
        u = (y - Cy) / 0.52
        v = (z + 1.86) / 0.44
        col[:] = (12, 95, 90)
        col[(np.abs(np.abs(u) - 0.62) < 0.09) & (np.abs(v) < 0.62)] = (90, 255, 235)
        col[(np.abs(np.abs(v) - 0.62) < 0.10) & (np.abs(u) < 0.62) & (np.abs(u) > 0.30)] = (90, 255, 235)
        col[(np.abs(u) < 0.10) & (np.abs(v) < 0.12)] = (255, 70, 50)
        # three lock pips along the foot: how many targets are held
        for k, c in enumerate((-0.45, 0.0, 0.45)):
            col[(np.abs(u - c) < 0.10) & (np.abs(v + 0.86) < 0.07)] = (30, 200, 185)
    return col


LOW = globals().get("LOW", False)
PFX = "SML_" if LOW else "SM_"
fp = [bpy.data.objects[PFX + n] for n in ("frame", "mag", "bolt", "trigger", "stock")]
gl = [bpy.data.objects[PFX + "glow"]]
unwrap(fp, margin=0.010 if not LOW else 0.016)
unwrap(gl, margin=0.04)
stem = "smartsmg_p" if LOW else "smartsmg"
im = paint(fp, 256 if LOW else 512, OUT_DIR + "/" + stem + ".png", decals=sm_decals)
img = paint(gl, 32 if LOW else 64, OUT_DIR + "/" + stem + "_glow.png", decals=sm_glow_decals, glow=True)
if not LOW:
    apply_texture("SM", im, ["polymer", "gunmetal", "rubber", "housing", "bore"])
    apply_texture("SM", img, ["glow_teal", "glow_red"])
counts = export(fp + gl, OUT_DIR + ("/p_gun.json" if LOW else "/v_gun.json"),
                lambda ob: "glow" if ob.name.endswith("glow") else "main",
                muzzle=bpy.data.objects[PFX + "muzzle"].location)
print(stem, counts, sum(counts.values()))

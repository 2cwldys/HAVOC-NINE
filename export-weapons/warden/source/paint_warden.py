# The Warden's colours and details for smartpistol/source/paint.py, and the run that unwraps, paints and exports it. Run by run_warden.py.
import bpy
import numpy as np

OUT_DIR = globals()["SW_OUT"]
Cy = -5.93
LOW = globals().get("LOW", False)
# the shared look: tan polymer, neutral dark grey metal, a dim white-green dot
BASE.update({0: (134, 120, 96), 1: (66, 68, 73), 2: (32, 32, 33), 3: (46, 48, 52), 4: (176, 220, 184), 5: (176, 220, 184), 6: (8, 8, 9)})
WORN.update({0: (184, 172, 146), 1: (112, 116, 122), 2: (66, 66, 66), 3: (112, 116, 122), 4: (225, 245, 228), 5: (225, 245, 228), 6: (24, 24, 26)})


def sw_decals(P, n, cls, col, dist):
    x, y, z = P[:, 0], P[:, 1], P[:, 2]
    side = abs(n.y) > 0.7
    if cls == 0:
        # moulded polymer: a fine grain
        g = np.floor((x + 30) / 0.11).astype(int) * 7 + np.floor((z + 30) / 0.11).astype(int) * 13 + np.floor((y + 30) / 0.11).astype(int) * 5
        col *= (0.975 + 0.05 * ((g % 5) / 4.0))[:, None]
    if cls == 0 and side:
        # seams: behind the dust cover, along the receiver's foot
        col[(np.abs(x - 15.05) < 0.035) & (z > -4.4)] *= 0.55
        col[(np.abs(z + 4.62) < 0.03) & (x > 16.0) & (x < 18.2)] *= 0.62
        # two slanted relief grooves on the dust cover
        for a in (16.2, 16.75, 17.3):
            u = x - (0.0 if LOW else 0.6) * (z + 4.3)
            col[(u > a) & (u < a + 0.2) & (z > -4.5) & (z < -4.12)] *= 0.5
    if cls == 1 and side:
        # a panel line under the slide's plates, the guard's drain slot
        col[(np.abs(z + 3.74) < 0.022) & (x < 18.8) & (x > 10.2)] *= 0.62
        if n.y < 0:
            # the ejection port on the right, a bright breech in it
            m = (x > 13.35) & (x < 15.35) & (z > -3.45) & (z < -2.85)
            col[m] = (20, 21, 23)
            col[m & (z > -3.38) & (z < -3.08) & (x > 13.5) & (x < 15.1)] = (112, 114, 116)
    if cls == 1 and n.z > 0.7 and z.mean() > -2.45:
        # matt lines along the slide's top
        col[(np.abs(np.abs(y - Cy) - 0.12) < 0.025) | (np.abs(np.abs(y - Cy) - 0.27) < 0.025)] *= 0.62
    if cls == 3 and side and 18.9 < x.mean() < 20.6:
        # the guard's vents
        for a in (-4.35, -4.05, -3.78):
            col[(np.abs(z - a) < 0.06) & (x > 19.3) & (x < 20.1)] = (12, 12, 13)
    if cls == 2:
        gx, gz = ((x + 20.0) / 0.22) % 1.0, ((z + 20.0) / 0.22) % 1.0
        col[(gx < 0.45) & (gz < 0.45)] *= 0.55
        col[(gx < 0.45) & (gz >= 0.45) & (gz < 0.62)] *= 1.4
    return col


PFX = "SWL_" if LOW else "SW_"
fp = [bpy.data.objects[PFX + n] for n in ("frame", "slide", "mag", "trigger", "hammer")]
gl = [bpy.data.objects[PFX + "glow"]]
unwrap(fp, margin=0.016 if LOW else 0.005)
unwrap(gl, margin=0.04)
stem = "warden_p" if LOW else "warden"
im = paint(fp, 256 if LOW else 512, OUT_DIR + "/" + stem + ".png", decals=sw_decals)
img = paint(gl, 32, OUT_DIR + "/" + stem + "_glow.png", glow=True)
if not LOW:
    apply_texture("SW", im, ["polymer", "gunmetal", "rubber", "housing", "bore"])
    apply_texture("SW", img, ["glow_teal", "glow_red"])
counts = export(fp + gl, OUT_DIR + ("/p_gun.json" if LOW else "/v_gun.json"),
                lambda ob: "glow" if ob.name.endswith("glow") else "main",
                muzzle=bpy.data.objects[PFX + "muzzle"].location)
print(stem, counts, sum(counts.values()))

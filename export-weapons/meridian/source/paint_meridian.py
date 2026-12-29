# The Meridian's colours and details for smartpistol/source/paint.py, and the run that unwraps, paints and exports it. Run by run_meridian.py.
import bpy
import numpy as np

OUT_DIR = globals()["HE_OUT"]
Cy = -4.90
# the MSR's look, the Halcyon's palette: pale blue-grey armour over a dark core, blue light
BASE.update({0: (136, 146, 158), 1: (50, 54, 62), 2: (27, 29, 33), 3: (38, 44, 58), 4: (70, 165, 255), 5: (255, 170, 50), 6: (8, 8, 10)})
WORN.update({0: (205, 212, 220), 1: (122, 130, 142), 2: (62, 65, 70), 3: (98, 110, 132), 4: (215, 240, 255), 5: (255, 235, 190), 6: (24, 24, 28)})
NAVY = np.array((38, 66, 118), np.float32)


def he_decals(P, n, cls, col, dist):
    x, y, z = P[:, 0], P[:, 1], P[:, 2]
    side = abs(n.y) > 0.7
    lum = (col.mean(1) / 146.0)[:, None]
    if cls == 0 and side:
        # navy: raked bands at the receiver plate's front, the shroud's blades, the cheek rest
        u = x - 0.45 * (z + 5.0)
        band = ((u > 15.2) & (u < 15.9) & (z > -6.6)) | ((u > 24.6) & (u < 25.6)) | ((u > -4.6) & (u < -3.6) & (z > -5.3))
        band |= (u > 25.95) & (u < 26.2)
        col[band] = NAVY * lum[band]
        # panel seams
        rec = (x > 4.8) & (x < 17.0) & (z > -7.1) & (z < -4.4)
        col[rec & (np.abs(x - 13.8) < 0.04)] *= 0.5
        col[rec & (np.abs(z + 6.15) < 0.04) & (x > 5.6) & (x < 13.4)] *= 0.55
        col[rec & (np.abs(u - 7.3) < 0.04) & (z < -6.15)] *= 0.55
        # the lower blade's slots, long and thin
        v = x - 0.5 * (z + 6.0)
        for a in (18.4, 19.8, 21.2, 22.6):
            col[(v > a) & (v < a + 0.85) & (z > -6.15) & (z < -5.88)] = (20, 22, 26)
        # the optic's seam
        col[(z > -3.5) & (np.abs(x - 14.6) < 0.04)] *= 0.5
        # bolts at the plates' corners
        for bx, bz in ((5.3, -6.7), (9.7, -6.7), (16.4, -4.8), (6.2, -4.75), (18.0, -4.3), (33.2, -4.4), (17.8, -5.95), (28.4, -5.95),
                       (9.0, -2.4), (16.8, -2.4), (-6.1, -4.6), (0.9, -4.7), (4.0, -7.35), (-7.0, -8.7)):
            col[np.hypot(x - bx, z - bz) < 0.12] *= 0.45
    if cls == 0 and side and n.y < 0:
        # the bolt's slot on the right
        m = (x > 7.9) & (x < 14.6) & (z > -5.82) & (z < -5.08) & (np.abs(y - Cy) > 0.8)
        col[m] = (18, 20, 24)
    if cls == 0 and n.z > 0.7 and x.mean() > 17.5 and z.mean() > -4.3:
        # the upper blade from above: slots down its middle, a navy chevron
        k = x + 0.9 * np.abs(y - Cy)
        col[(k > 21.4) & (k < 22.1)] = NAVY * 1.15
        m = (x > 23.0) & (x < 33.0) & (np.abs(y - Cy) < 0.24) & (((x - 23.0) / 1.25) % 1.0 < 0.55)
        col[m] = (24, 26, 31)
    if cls == 1 and side:
        for a in (47.5, 47.95, 49.2, 49.65, 50.05):   # the brake's ports
            col[(x > a) & (x < a + 0.22) & (np.abs(z + 5.18) < 0.3)] = (12, 12, 14)
        for a in (-10.6, -9.8, -9.0):   # the magazine's ribs
            col[(np.abs(z - a) < 0.07) & (x > 13.1) & (x < 15.1)] *= 0.6
    if cls == 1 and n.x > 0.7 and x.mean() > 50.2:
        col[np.hypot(y - Cy, z + 5.18) < 0.24] = (8, 8, 10)
    if cls == 2:
        gx, gz = ((x + 20.0) / 0.24) % 1.0, ((z + 20.0) / 0.24) % 1.0
        col[(gx < 0.45) & (gz < 0.45)] *= 0.55
        col[(gx < 0.45) & (gz >= 0.45) & (gz < 0.62)] *= 1.35
    return col


def he_glow_decals(P, n, cls, col, dist):
    x, y, z = P[:, 0], P[:, 1], P[:, 2]
    if cls == 4 and abs(n.x) > 0.5:
        # the lenses: deep blue glass, a bright rim, a slanted gleam; a thin cross in the eyepiece
        back = x.mean() < 10
        cz, hz, hy = (-2.65, 0.49, 0.46) if back else (-2.57, 0.62, 0.60)
        u, v = (y - Cy) / hy, (z - cz) / hz
        col[:] = np.array((16, 62, 128), np.float32) + np.clip(v + 0.3, 0, 1)[:, None] * np.array((20, 60, 90), np.float32)
        gleam = (np.abs(u + v - 1.05) < 0.13) | (np.abs(u + v - 0.72) < 0.05)
        col[gleam] = (52, 118, 190)
        if back:   # a dot between four short ticks
            col[(np.abs(u) < 0.05) & (np.abs(v) > 0.36)] = (150, 220, 255)
            col[(np.abs(v) < 0.05) & (np.abs(u) > 0.36)] = (150, 220, 255)
            col[np.hypot(u, v) < 0.11] = (255, 90, 60)
        col[(np.abs(u) > 0.84) | (np.abs(v) > 0.84)] = (70, 165, 255)
    if cls == 5:
        col[((z + 20.0) / 0.56) % 1.0 < 0.25] = (90, 48, 10)
    return col


LOW = globals().get("LOW", False)
PFX = "HEL_" if LOW else "HE_"
fp = [bpy.data.objects[PFX + n] for n in ("frame", "front", "optic", "mag", "bolt", "trigger")]
gl = [bpy.data.objects[PFX + n] for n in ("glow", "magglow")]
unwrap(fp, margin=0.016 if LOW else 0.006)
unwrap(gl, margin=0.04)
stem = "meridian_p" if LOW else "meridian"
im = paint(fp, 256 if LOW else 512, OUT_DIR + "/" + stem + ".png", decals=he_decals)
img = paint(gl, 32 if LOW else 128, OUT_DIR + "/" + stem + "_glow.png", decals=he_glow_decals, glow=True)
if not LOW:
    apply_texture("HE", im, ["polymer", "gunmetal", "rubber", "housing", "bore"])
    apply_texture("HE", img, ["glow_teal", "glow_red"])
counts = export(fp + gl, OUT_DIR + ("/p_gun.json" if LOW else "/v_gun.json"),
                lambda ob: "glow" if ob.name.endswith("glow") else "main",
                muzzle=bpy.data.objects[PFX + "muzzle"].location)
print(stem, counts, sum(counts.values()))

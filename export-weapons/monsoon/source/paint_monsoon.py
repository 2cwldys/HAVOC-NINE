# The Monsoon's colours and details for smartpistol/source/paint.py, and the run that unwraps, paints and exports it. Run by run_monsoon.py.
import bpy
import numpy as np

OUT_DIR = globals()["HM_OUT"]
Cy = -2.85
# the MSR's look, the Halcyon's palette: pale blue-grey armour over a dark core, blue light; class 6 is the rounds' brass here
BASE.update({0: (136, 146, 158), 1: (50, 54, 62), 2: (27, 29, 33), 3: (38, 44, 58), 4: (70, 165, 255), 5: (255, 170, 50), 6: (150, 116, 58)})
WORN.update({0: (205, 212, 220), 1: (122, 130, 142), 2: (62, 65, 70), 3: (98, 110, 132), 4: (215, 240, 255), 5: (255, 235, 190), 6: (226, 196, 126)})
NAVY = np.array((38, 66, 118), np.float32)


def hm_decals(P, n, cls, col, dist):
    x, y, z = P[:, 0], P[:, 1], P[:, 2]
    side = abs(n.y) > 0.7
    lum = (col.mean(1) / 146.0)[:, None]
    if cls == 0 and side:
        # navy: a raked band on the receiver's plate, the stock and the handguard's tail
        u = x - 0.45 * (z + 3.6)
        band = ((u > 5.0) & (u < 5.4) & (z > -4.5) & (x < 5.85)) | ((u > -3.3) & (u < -2.5) & (x < 0)) | ((u > 10.1) & (u < 10.9) & (z > -4.5))
        col[band] = NAVY * lum[band]
        # the handguard's cooling slots, a long raked row
        v = x - 0.35 * (z + 3.45)
        for k in range(9):
            a = 11.8 + 0.92 * k
            m = (v > a) & (v < a + 0.42) & (z > -3.86) & (z < -3.06)
            col[m] = (20, 22, 26)
            col[m & (z < -3.76)] = (84, 92, 104)
        # panel seams
        box = (z < -5.2) & (x > 7.2) & (x < 12.1)
        col[box & (np.abs(z + 7.55) < 0.04)] *= 0.55
        col[box & (np.abs(x - 7.75) < 0.04) & (z > -7.5)] *= 0.55
        # bolts at the plates' corners
        for bx, bz in ((0.4, -4.3), (5.62, -3.2), (6.5, -4.15), (8.9, -3.25), (9.85, -4.1), (20.7, -3.15), (-4.5, -3.5), (-0.4, -4.2),
                       (7.95, -7.95), (10.8, -7.95), (11.65, -5.6), (11.65, -7.25)):
            col[np.hypot(x - bx, z - bz) < 0.11] *= 0.45
    if cls == 0 and side and n.y < 0:
        # the ejection port on the right
        m = (x > 6.7) & (x < 8.6) & (z > -4.05) & (z < -3.45)
        col[m] = (18, 20, 24)
        col[m & ((z > -3.56) | (x < 6.82))] = (92, 100, 112)
    if cls == 0 and n.z > 0.7 and z.mean() > -2.5 and z.mean() < -1.9:
        # from above: the cover's navy tail and seams, the roof's slots
        cov = x < 8.5
        lid = cov & (x > 7.15) & (x < 7.5)
        col[lid] = NAVY * 1.15
        col[cov & (np.abs(x - 6.6) < 0.04)] *= 0.5
        a = (x - 10.6) / 0.92
        roof = (x > 15.2) & (x < 20.6) & (np.abs(y - Cy) < 0.26) & (a % 1.0 < 0.5)
        col[roof] = (24, 26, 31)
    if cls == 1 and side:
        for a in (25.65, 26.15, 26.65):   # the brake's ports
            col[(x > a) & (x < a + 0.26) & (z > -3.45) & (z < -2.75)] = (12, 12, 14)
        w = (x > 8.25) & (x < 11.05) & (z > -7.05) & (z < -6.0)   # the box's window, behind the lit rounds
        col[w] = (14, 16, 20)
    if cls == 1 and n.x > 0.7 and x.mean() > 26.9:
        col[np.hypot(y - Cy, z + 3.10) < 0.26] = (8, 8, 10)
    if cls == 3 and n.z > 0.7 and x.mean() < 8:
        col[((x - 5.95) / 0.36) % 1.0 < 0.42] *= 0.5    # the cover's spine
    if cls == 2:
        gx, gz = ((x + 20.0) / 0.24) % 1.0, ((z + 20.0) / 0.24) % 1.0
        col[(gx < 0.45) & (gz < 0.45)] *= 0.55
        col[(gx < 0.45) & (gz >= 0.45) & (gz < 0.62)] *= 1.35
    return col


def hm_glow_decals(P, n, cls, col, dist):
    x, y, z = P[:, 0], P[:, 1], P[:, 2]
    if cls == 5:
        # rounds standing behind the glass, two rows
        col[((x + 20.0) / 0.30) % 1.0 < 0.26] = (90, 48, 10)
        col[np.abs(z + 6.5) < 0.05] = (90, 48, 10)
        col[z > -6.14] = (255, 225, 160)
    return col


LOW = globals().get("LOW", False)
PFX = "HML_" if LOW else "HM_"
fp = [bpy.data.objects[PFX + n] for n in ["frame", "front", "box", "cover", "trigger"] + ["round%d" % k for k in range(1, 8)]]
gl = [bpy.data.objects[PFX + n] for n in ("glow", "coverglow", "boxglow")]
unwrap(fp, margin=0.016 if LOW else 0.006)
unwrap(gl, margin=0.04)
stem = "monsoon_p" if LOW else "monsoon"
im = paint(fp, 256 if LOW else 512, OUT_DIR + "/" + stem + ".png", decals=hm_decals)
img = paint(gl, 32 if LOW else 128, OUT_DIR + "/" + stem + "_glow.png", decals=hm_glow_decals, glow=True)
if not LOW:
    apply_texture("HM", im, ["polymer", "gunmetal", "rubber", "housing", "bore"])
    apply_texture("HM", img, ["glow_teal", "glow_red"])
counts = export(fp + gl, OUT_DIR + ("/p_gun.json" if LOW else "/v_gun.json"),
                lambda ob: "glow" if ob.name.endswith("glow") else "main",
                muzzle=bpy.data.objects[PFX + "muzzle"].location)
print(stem, counts, sum(counts.values()))

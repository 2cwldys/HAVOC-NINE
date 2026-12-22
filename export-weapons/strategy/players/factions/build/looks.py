# the two new sides' colours (0..1, as painted) and emblems, for the tank, the soldiers and the sheets
import numpy as np
HEL = dict(base=(0.225, 0.225, 0.235), camo=(0.165, 0.165, 0.175), panel=(0.80, 0.71, 0.07), mark=(0.10, 0.10, 0.11), team="hel")
VRD = dict(base=(0.255, 0.235, 0.155), camo=(0.185, 0.155, 0.105), panel=(0.27, 0.43, 0.13), mark=(0.88, 0.89, 0.74), team="vrd")
def glyph(a, b, team, r):
    """as vehlib.emblem: a ring; Helion a six-sided crystal with a core and three rays, Verdant a leaf on its stem, split by its vein"""
    x, y = a / r, b / r; d = np.sqrt(x * x + y * y); ring = (d > 0.82) & (d < 1.0)
    if team == "hel":
        hexa = lambda R: np.maximum(np.abs(x), np.abs(x) * 0.5 + np.abs(y) * 0.8660) < R      # points up and down
        out = (hexa(0.40) & ~hexa(0.25)) | hexa(0.12)
        for k in range(6):
            t = np.radians(30 + 60 * k + 0); u = x * np.cos(t) + y * np.sin(t); v = -x * np.sin(t) + y * np.cos(t)
            out |= (u > 0.53) & (u < 0.73) & (np.abs(v) < 0.085)
        return ring | out
    if team == "vrd":
        half, w, mid = 0.62, 0.38, 0.10                      # a leaf and a spearhead: upright, two arcs, its vein open at the tip
        R = (half * half + w * w) / (2 * w); q = y - mid
        leaf = ((x + R - w) ** 2 + q * q < R * R) & ((x - R + w) ** 2 + q * q < R * R)
        vein = (np.abs(x) < 0.045) & (q < 0.30)
        for k in (-0.34, -0.06): vein |= np.abs(q - k - np.abs(x) * 0.9) < 0.05
        return ring | (leaf & ~vein) | ((np.abs(x) < 0.07) & (y < mid - half + 0.12) & (y > -0.76))

# The Smart Pistol's details for paint.py (decals by place on the gun) and the run that unwraps, paints and
# exports the first person gun. Run inside Blender after blocks.py, paint.py, uvexport.py, model_smartpistol.py:
#   exec(open(".../paint_smartpistol.py").read())
import bpy
import numpy as np

SRC = bpy.path.abspath("//") if bpy.data.filepath.endswith("smartpistol.blend") else None
OUT_DIR = globals().get("SP_OUT", "C:/tmp/BL/smartpistol")
import os
os.makedirs(OUT_DIR, exist_ok=True)
Cy = -5.65


def sp_decals(P, n, cls, col, dist):
    x, y, z = P[:, 0], P[:, 1], P[:, 2]
    side = abs(n.y) > 0.7
    if cls == 1 and side:
        # slide serrations, rear and front: dark grooves with a lit lip
        for a, b in ((8.65, 9.85), (15.9, 16.9)):
            band = (x > a) & (x < b) & (z > -3.05) & (z < -2.35)
            ph = ((x - a) / 0.22) % 1.0
            col[band & (ph < 0.42)] *= 0.45
            col[band & (ph >= 0.42) & (ph < 0.58)] *= 1.25
        # a panel line where the slide's lower step meets its top
        col[(np.abs(z + 2.62) < 0.035) & (x > 10.0) & (x < 15.6)] *= 0.6
        if n.y < 0:
            # the ejection port on the far side
            port = (x > 11.2) & (x < 13.4) & (z > -2.75) & (z < -2.0)
            col[port] *= 0.35
    if cls == 1 and n.z > 0.7:
        # a groove down the slide's top, lighter rim
        col[(np.abs(y - Cy) < 0.05) & (x > 13.0) & (x < 16.8)] *= 0.55
    if cls == 0 and side:
        # frame: a panel seam behind the module and the rail's slots on the nose
        col[(np.abs(x - 11.35) < 0.04) & (z > -4.1) & (z < -3.25)] *= 0.5
        col[(x > 14.6) & (x < 17.3) & (z > -4.05) & (z < -3.85) & (((x - 14.6) / 0.45) % 1.0 < 0.5)] *= 0.55
        # the trigger guard's inner edge kept dark by its shape already; a small stamped index mark
        col[(x > 9.25) & (x < 9.55) & (z > -3.95) & (z < -3.7)] = col[(x > 9.25) & (x < 9.55) & (z > -3.95) & (z < -3.7)] * 0.5 + 40
    if cls == 2:
        # grip stipple: a grid of dark dots with lit tops
        gx = ((x - 8.0) / 0.22) % 1.0
        gz = ((z + 8.0) / 0.22) % 1.0
        dots = (gx < 0.45) & (gz < 0.45)
        col[dots] *= 0.55
        col[(gx < 0.45) & (gz >= 0.45) & (gz < 0.6)] *= 1.3
    if cls == 3 and side:
        # sight housing: two vents
        for a in (11.0, 11.5, 12.0):
            col[(x > a) & (x < a + 0.25) & (z > -1.7) & (z < -1.2)] *= 0.45
    if cls == 3 and abs(n.y) > 0.7 and z.mean() < -3.0:
        # the side module's seam
        col[np.abs(x - 13.0) < 0.04] *= 0.5
    if cls == 0 and n.z < -0.7 and z.mean() < -8.5:
        # the magazine's base plate: a grip notch
        col[(x > 9.4) & (x < 10.0)] *= 0.7
    return col


def sp_glow_decals(P, n, cls, col, dist):
    x, y, z = P[:, 0], P[:, 1], P[:, 2]
    if cls == 4 and n.x < -0.7:
        # the screen: dark teal with a bright lock bracket and a centre dot, a scan line or two
        u = (y - Cy) / 0.48
        v = (z + 1.45) / 0.37
        col[:] = (12, 95, 90)
        col[(np.abs(np.abs(u) - 0.62) < 0.09) & (np.abs(v) < 0.62)] = (90, 255, 235)
        col[(np.abs(np.abs(v) - 0.62) < 0.10) & (np.abs(u) < 0.62) & (np.abs(u) > 0.30)] = (90, 255, 235)
        col[(np.abs(u) < 0.10) & (np.abs(v) < 0.12)] = (255, 70, 50)
        col[np.abs(v + 0.85) < 0.06] = (30, 170, 160)
    return col


LOW = globals().get("LOW", False)
PFX = "SPL_" if LOW else "SP_"
fp = [bpy.data.objects[PFX + n] for n in ("frame", "slide", "mag", "trigger")]
gl = [bpy.data.objects[PFX + "glow"]]
unwrap(fp, margin=0.010 if not LOW else 0.016)
unwrap(gl, margin=0.04)
stem = "smartpistol_p" if LOW else "smartpistol"
im = paint(fp, 256 if LOW else 512, OUT_DIR + "/" + stem + ".png", decals=sp_decals)
img = paint(gl, 32 if LOW else 64, OUT_DIR + "/" + stem + "_glow.png", decals=sp_glow_decals, glow=True)
if not LOW:
    apply_texture("SP", im, ["polymer", "gunmetal", "rubber", "housing", "bore"])
    apply_texture("SP", img, ["glow_teal", "glow_red"])
    for c in ("glow_teal", "glow_red"):
        m = bpy.data.materials["SP_" + c]
        bsdf = next(nd for nd in m.node_tree.nodes if nd.type == "BSDF_PRINCIPLED")
        tex = next(nd for nd in m.node_tree.nodes if nd.type == "TEX_IMAGE")
        m.node_tree.links.new(tex.outputs["Color"], bsdf.inputs["Emission Color"])
        bsdf.inputs["Emission Strength"].default_value = 1.0
counts = export(fp + gl, OUT_DIR + ("/p_gun.json" if LOW else "/v_gun.json"),
                lambda ob: "glow" if ob.name.endswith("glow") else "main",
                muzzle=bpy.data.objects[PFX + "muzzle"].location)
print(stem, counts, sum(counts.values()))

# Builds the Smart Pistol in the open Blender and writes v_gun.json, p_gun.json and the pictures beside this file.
# In Blender (the reference kit loaded first: build/refkit.mjs, then imported as the README says):
#   D = "<repo>/export-weapons/smartpistol/source/"; exec(open(D + "run_smartpistol.py").read(), {"D": D})
import bpy

D = globals()["D"]
for LOW in (False, True):
    g = {"LOW": LOW, "SP_OUT": D.rstrip("/\\")}
    for f in ("blocks.py", "paint.py", "uvexport.py", "model_smartpistol.py", "paint_smartpistol.py"):
        exec(open(D + f).read(), g)

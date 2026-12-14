# Builds the Smart SMG in the open Blender and writes v_gun.json, p_gun.json and the pictures beside this file.
# The shared helpers (blocks.py, paint.py, uvexport.py) are in ../../smartpistol/source.
#   D = "<repo>/export-weapons/smartsmg/source/"; exec(open(D + "run_smartsmg.py").read(), {"D": D})
import bpy
import os

D = globals()["D"]
S = os.path.normpath(os.path.join(D, "..", "..", "smartpistol", "source")) + "/"
for LOW in (False, True):
    g = {"LOW": LOW, "SM_OUT": D.rstrip("/\\")}
    for f in (S + "blocks.py", S + "paint.py", S + "uvexport.py", D + "model_smartsmg.py", D + "paint_smartsmg.py"):
        exec(open(f).read(), g)

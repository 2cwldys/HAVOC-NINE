# Builds the S-4 Quarrel and writes v_gun.json, p_gun.json and the pictures beside this file. No window is needed:
#   blender --background --factory-startup --python export-weapons/quarrel/source/run_quarrel.py
import os

D = os.path.dirname(os.path.abspath(__file__)).replace("\\", "/") + "/"
S = os.path.normpath(os.path.join(D, "..", "..", "smartpistol", "source")).replace("\\", "/") + "/"
for LOW in (False, True):
    g = {"LOW": LOW, "SQ_OUT": D.rstrip("/")}
    for f in (S + "blocks.py", S + "paint.py", S + "uvexport.py", D + "model_quarrel.py", D + "paint_quarrel.py"):
        exec(compile(open(f).read(), f, "exec"), g)

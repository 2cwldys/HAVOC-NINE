# Builds the HR-3 Kestrel and writes v_gun.json, p_gun.json and the pictures beside this file. No window is needed:
#   blender --background --factory-startup --python export-weapons/kestrel/source/run_kestrel.py
import os

D = os.path.dirname(os.path.abspath(__file__)).replace("\\", "/") + "/"
S = os.path.normpath(os.path.join(D, "..", "..", "smartpistol", "source")).replace("\\", "/") + "/"
for LOW in (False, True):
    g = {"LOW": LOW, "HK_OUT": D.rstrip("/")}
    for f in (S + "blocks.py", S + "paint.py", S + "uvexport.py", D + "model_kestrel.py", D + "paint_kestrel.py"):
        exec(compile(open(f).read(), f, "exec"), g)

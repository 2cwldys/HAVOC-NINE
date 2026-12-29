# Builds the KV-7 Ripsaw and writes v_gun.json, p_gun.json and the pictures beside this file. No window is needed:
#   blender --background --factory-startup --python export-weapons/ripsaw/source/run_ripsaw.py
import os

D = os.path.dirname(os.path.abspath(__file__)).replace("\\", "/") + "/"
S = os.path.normpath(os.path.join(D, "..", "..", "smartpistol", "source")).replace("\\", "/") + "/"
for LOW in (False, True):
    g = {"LOW": LOW, "KR_OUT": D.rstrip("/")}
    for f in (S + "blocks.py", S + "paint.py", S + "uvexport.py", D + "model_ripsaw.py", D + "paint_ripsaw.py"):
        exec(compile(open(f).read(), f, "exec"), g)

# Builds the KV-3 Jackal and writes v_gun.json, p_gun.json and the pictures beside this file. No window is needed:
#   blender --background --factory-startup --python export-weapons/jackal/source/run_jackal.py
import os

D = os.path.dirname(os.path.abspath(__file__)).replace("\\", "/") + "/"
S = os.path.normpath(os.path.join(D, "..", "..", "smartpistol", "source")).replace("\\", "/") + "/"
for LOW in (False, True):
    g = {"LOW": LOW, "KJ_OUT": D.rstrip("/")}
    for f in (S + "blocks.py", S + "paint.py", S + "uvexport.py", D + "model_jackal.py", D + "paint_jackal.py"):
        exec(compile(open(f).read(), f, "exec"), g)

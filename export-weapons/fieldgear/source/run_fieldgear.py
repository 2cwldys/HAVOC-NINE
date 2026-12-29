# Builds the frag, the officer's sabre and the trench knife and writes <name>.json, <name>_p.json and their pictures beside this file:
#   blender --background --factory-startup --python export-weapons/fieldgear/source/run_fieldgear.py
import os

D = os.path.dirname(os.path.abspath(__file__)).replace("\\", "/") + "/"
S = os.path.normpath(os.path.join(D, "..", "..", "smartpistol", "source")).replace("\\", "/") + "/"
for WHAT in ("frag", "saber", "trenchknife"):
    for LOW in (False, True):
        g = {"LOW": LOW, "WHAT": WHAT, "OUT_DIR": D.rstrip("/")}
        for f in (S + "blocks.py", S + "paint.py", S + "uvexport.py", D + "model_fieldgear.py"):
            exec(compile(open(f).read(), f, "exec"), g)

"""The self test: what proves a built copy works, as opposed to --check which only says the imports resolved.

It makes a playermodel from a made-up Meshy-style character (core/synth.py) on the bundled donor, reads the written file back and checks it,
builds the same model a second way with the bundled studiomdl and checks the two agree on all 171 sequences, installs into a scratch game
folder, and opens the window once (hidden) to prove tkinter and the viewer came along.
ASCII only.
"""
from __future__ import annotations

import os
import sys
import tempfile
import time
from pathlib import Path

HERE = Path(getattr(sys, "_MEIPASS", Path(__file__).resolve().parent.parent))


def run(say=print, window: bool = True) -> bool:
    from core import build as B
    from core import export as X
    from core import synth
    from core import verify as V
    from core.mdl_read import Mdl

    good = True

    def result(ok, msg):
        nonlocal good
        good &= bool(ok)
        say(("ok    " if ok else "FAIL  ") + msg)

    donor_path = HERE / "model" / "gordon.mdl"
    result(donor_path.is_file(), "bundled donor %s" % donor_path)
    if not donor_path.is_file():
        return False
    donor = Mdl.load(str(donor_path))
    result(donor.nbones == 34 and len(donor.sequences) == 171, "donor: %d bones, %d sequences" % (donor.nbones, len(donor.sequences)))

    tmp = Path(tempfile.mkdtemp(prefix="h9pm-selftest-"))
    try:
        pos, uv, faces, img = synth.make_character(0.8, 512)
        glb = tmp / "character.glb"
        synth.write_glb(str(glb), pos, uv, faces, img)
        t0 = time.time()
        st = B.make(str(glb), donor, B.Options(name="selftest", target_tris=2400), None, lambda m: say("      " + m))
        result(st.mdl_bytes is not None, "made a playermodel in %.1f s" % (time.time() - t0))
        for ok, msg in V.check_file(st.mdl_bytes, donor, len(st.mesh.tris)):
            result(ok, msg)
        rep, rep_d = V.stretch_report(Mdl(st.mdl_bytes), seqs=range(0, 171, 6)), V.stretch_report(donor, seqs=range(0, 171, 6))
        result(rep["worst"] < rep_d["worst"], "stretch worst %.1f units, the donor itself %.1f" % (rep["worst"], rep_d["worst"]))

        from core import export_smd as S
        have_b = S.find_studiomdl() is not None
        result(have_b, "studiomdl is bundled")
        out = X.save_all(st, donor, tmp / "out", "selftest", have_b, True, lambda m: say("      " + m))
        names = {p.name for p in Path(out).iterdir()}
        result({"selftest.mdl", "selftest.bmp", "credits.txt"} <= names, "saved: " + ", ".join(sorted(names)))
        if have_b:
            result("selftest_studiomdl.mdl" in names, "studiomdl built its copy")
            if "selftest_studiomdl.mdl" in names:
                for ok, msg in V.compare_builds(Mdl(st.mdl_bytes), Mdl.load(str(Path(out) / "selftest_studiomdl.mdl")), donor):
                    result(ok, "both builds agree: " + msg)

        game = tmp / "game" / "ts"
        (game / "models").mkdir(parents=True)
        d = X.install(st, game, "selftest")
        result((d / "selftest.mdl").is_file() and (d / "selftest.bmp").is_file(), "installed into %s" % d)

        if window:
            try:
                import tkinter as tk

                from ui.app import App
                root = tk.Tk()
                root.withdraw()
                app = App(root)
                root.update()
                result(app.donor is not None, "the window opens with the donor loaded")
                root.destroy()
            except Exception as e:  # noqa: BLE001
                result(False, "the window failed: %s" % e)
    finally:
        import shutil
        shutil.rmtree(tmp, ignore_errors=True)
    say("result: " + ("OK" if good else "FAILED"))
    return good

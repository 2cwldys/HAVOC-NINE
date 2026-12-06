"""The playermodel maker's heavy jobs, as plain top-level functions so core.procjob can run them in a separate process.

Each takes only plain data and gets a log function last. The window starts them with ui.app.App.run_proc.
"""
from __future__ import annotations

import numpy as np

from core import build as B
from core import decimate as D
from core import verify as V
from core.mdl_read import Mdl


def _preview(st):
    s = st.src
    p, u, f = D.quick_reduce(s.pos, s.uv, s.faces, 14000)
    return st, (p, u, f, np.asarray(s.texture))


def load_source(src, donor, texture_path, log=print):
    st = B.Stage()
    B.stage_load(st, src, donor, texture_path, log)
    return _preview(st)


def make(src, donor, opt, texture_path, log=print):
    st = B.Stage()
    B.make(src, donor, opt, texture_path, log, st)
    return _preview(st)


def refit(st, opt, params, log=print):
    """params: {name: float} of the fit sliders, set on the stage's skin parameters before the skin is redone."""
    B.stage_align(st, opt, log)
    for k, v in params.items():
        setattr(st.params, k, float(v))
    B.stage_skin(st, opt, log)
    B.stage_write(st, opt, log)
    return st


def look(st, log=print):
    """The look check with its pictures (core/repair.check)."""
    from core import repair as RP
    return RP.check(st, images=True)


def repair(st, opt, log=print):
    """The self-repair on a made model (core/repair.run); returns the stage, repaired or as it was."""
    from core import repair as RP
    RP.run(st, opt, log)
    return st


def rewrite(st, opt, steps, log=print):
    """After an edit by hand: the palette from the painted picture ("palette"), the skin ("skin"), then the file."""
    if "palette" in steps:
        from PIL import Image
        from core import texture as T
        st.tex_pixels, st.tex_palette, st.tex_rgb = T.prepare(Image.fromarray(np.asarray(st.baked, dtype=np.uint8)), opt.texture_size,
                                                              opt.dither, log)
    if "skin" in steps:
        B.stage_skin(st, opt, log)
    B.stage_write(st, opt, log)
    return st


def check(data, donor, tris, log=print):
    checks = V.check_file(data, donor, tris)
    m = Mdl(data)
    rep = V.stretch_report(m)
    rep_d = V.stretch_report(donor)
    holes = V.hole_report(m, V.sample_poses(m, stride=32)[:20], ppu=4.0)
    return checks, rep, rep_d, holes

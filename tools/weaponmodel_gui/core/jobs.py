"""The window's heavy jobs, run in a separate process by core/procjob.py so the window never waits on them.

Each takes plain data (the weapon, the donors, the job, all picklable) and a log, and returns plain data.
ASCII only.
"""
from __future__ import annotations

from core import handpose as H
from core import repair as RP
from core import verify as V
from core.build import Options, build_variant
from core.mdl_read import Mdl
from core.weapon import Weapon


def load(path, tex, name, log=print):
    """The weapon and its reduced view for the editor."""
    from ui.preview import WeaponView
    w = Weapon(path, tex, name)
    return w, WeaponView(w)


def build(donors, w, job, hand_orig, hand_delta, log=print):
    """Every variant of the job built (and self-repaired when job.repair) and checked: ({kind: Result}, {kind: checks}, job,
    {kind: look check})."""
    res, chk, looks = {}, {}, {}
    for k in job.variants:
        d = donors[k]
        fit = w.fit(d)
        o = Options(kind=k, name=job.name, target=job.targets.get(k, 0), texsize=job.texsizes.get(k, 0), dither=job.dither,
                    brightness=job.brightness, assign=job.assign.get(k, {}))
        log("building %s_%s ..." % (k, job.name))
        if getattr(job, "repair", False):
            r, o, q, kept = RP.run(w, d, fit, job.placements[k], o, log, getattr(job, "upscale", False))
        else:
            r = build_variant(d, w, fit, job.placements[k], o)
            q = RP.look(w, d, fit, job.placements[k], r)
            log("  look: " + RP.text(q))
        looks[k] = q
        res[k] = r
        if o.target:
            job.targets[k] = o.target
        if o.texsize:
            job.texsizes[k] = o.texsize
        chk[k] = V.check(r.data, d, r)
        if k == "v" and hand_delta is not None and not hand_delta.empty():
            chk[k] += [("ok" if good else "fail", text) for good, text in H.check(hand_orig, hand_delta, Mdl(r.data))]
    return res, chk, job, looks


def look(w, donor, fit, pl, r, log=print):
    """The look check with its pictures, for the six-view window."""
    return RP.look(w, donor, fit, pl, r, images=True)

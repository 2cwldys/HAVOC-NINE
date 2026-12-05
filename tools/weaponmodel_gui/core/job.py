"""One whole job, the same for the window and the command line: weapon file + donors + placements in, finished models and checks out.
ASCII only.
"""
from __future__ import annotations

import os
from dataclasses import dataclass, field

from . import export, verify
from .build import Options, Result, build_variant
from .donor import Donor, bundled_families, find_family
from .weapon import BUDGET, TEXSIZE, Placement, Weapon

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def model_dir() -> str:
    """The folder of the bundled donors: next to the program, or inside the PyInstaller bundle."""
    import sys
    base = getattr(sys, "_MEIPASS", HERE)
    return os.path.join(base, "model")


def library_dirs() -> list:
    """Folders of stock weapons besides the bundled donors: the library inside the PyInstaller bundle, and the game models folder of the
    checkout this program sits in."""
    import sys
    out = []
    base = getattr(sys, "_MEIPASS", None)
    if base:
        out.append(os.path.join(base, "library"))
    out.append(os.path.join(os.path.dirname(os.path.dirname(HERE)), "H9XASH", "ts", "models"))
    return [d for d in out if os.path.isdir(d)]


def all_families(folder: str | None = None, extra: list | None = None) -> dict:
    """{family: {'v': path, 'p': path, 'w': path}} of the bundled donors (or folder) plus every library folder; the first folder wins a clash."""
    fams: dict = {}
    for d in [folder or model_dir()] + (library_dirs() if folder is None else []) + list(extra or []):
        for fam, files in bundled_families(d).items():
            for k, path in files.items():
                fams.setdefault(fam, {}).setdefault(k, path)
    return fams


@dataclass
class Job:
    weapon_path: str
    name: str = "weapon"
    texture_path: str | None = None
    donors: dict = field(default_factory=dict)          # 'v' / 'p' / 'w' -> path of a donor .mdl
    placements: dict = field(default_factory=dict)      # variant -> Placement (missing = automatic fit only)
    variants: str = "vpw"
    targets: dict = field(default_factory=dict)         # variant -> triangles
    texsizes: dict = field(default_factory=dict)        # variant -> picture size
    dither: bool = False
    brightness: float = 1.0
    assign: dict = field(default_factory=dict)          # variant -> {island: bone}
    events: dict = field(default_factory=dict)          # variant -> {(sequence, event): text}
    family: str = ""
    player: str | None = None                           # a player .mdl that carries the p_ weapon while it is placed
    hands: dict | None = None                           # the saved form of a hand pose, see core/handpose.from_named
    player_pose: tuple | None = None                    # (sequence, frame) of that player; None = the aim pose for the donor's kind
    repair: bool = True                                 # the self-repair after each build (core/repair.py)
    upscale: bool = False                               # the repair may make a small source picture bigger


def donors_for(family: str, folder: str | None = None) -> dict:
    fams = all_families(folder)
    if family not in fams:
        raise ValueError("no donor family %r; there are: %s" % (family, ", ".join(sorted(fams)) or "none"))
    return dict(fams[family])


def run(job: Job, log=print, progress=None, weapon: Weapon | None = None):
    """Builds every requested variant. Returns (results, checks, weapon): dicts keyed by variant."""
    log("loading %s" % job.weapon_path)
    w = weapon or Weapon(job.weapon_path, job.texture_path, job.name)
    for n in w.notes:
        log("note: " + n)
    log("weapon: %d triangles, length %.1f, barrel %s, up %s" % (len(w.src.faces), w.length, w.barrel.round(2).tolist(), w.up.round(2).tolist()))
    results, checks = {}, {}
    for k in job.variants:
        path = job.donors.get(k)
        if not path:
            log("no donor for %s_: skipped" % k)
            continue
        d = Donor(path)
        hand_orig, hand_delta = None, None
        if k == "v" and job.hands:
            from . import handpose
            hand_orig = d.mdl
            hand_delta = handpose.from_named(d.mdl, job.hands)
            d.mdl = handpose.apply(d.mdl, hand_delta, log)
        if k == "p" and job.player:
            from .mdl_read import Mdl
            pm = Mdl.load(job.player)
            if job.player_pose is None:
                from .donor import best_player_sequence
                job.player_pose = (best_player_sequence(pm, d), 0.0)
            d.attach_player(pm, int(job.player_pose[0]), float(job.player_pose[1]))
            log("  p_ is placed against the player %s, sequence %d frame %g" % (os.path.basename(job.player), job.player_pose[0], job.player_pose[1]))
        fit = w.fit(d)
        pl = job.placements.get(k) or Placement()
        o = Options(kind=k, name=job.name, target=job.targets.get(k, 0), texsize=job.texsizes.get(k, 0), dither=job.dither,
                    brightness=job.brightness, assign=job.assign.get(k, {}), events=job.events.get(k, {}))
        log("%s_%s on %s: building" % (k, job.name, d.name))
        if job.repair:
            from . import repair
            r, o, q, kept = repair.run(w, d, fit, pl, o, log, job.upscale)
        else:
            r = build_variant(d, w, fit, pl, o)
        for n in r.notes:
            log("  note: " + n)
        results[k] = r
        checks[k] = verify.check(r.data, d, r)
        if hand_delta is not None and not hand_delta.empty():
            from .mdl_read import Mdl as _Mdl
            checks[k] += [("ok" if good else "fail", text) for good, text in handpose.check(hand_orig, hand_delta, _Mdl(r.data))]
        log("  %d triangles, %d vertices, %d normals, picture %dx%d: %s" % (r.stats["tris"], r.stats["verts"], r.stats["norms"],
                                                                         r.stats["texture"][0], r.stats["texture"][1], verify.verdict(checks[k])))
        for lv, t in checks[k]:
            if lv in ("warn", "fail"):
                log("  %s: %s" % (lv.upper(), t))
        if progress:
            progress(k)
    return results, checks, w

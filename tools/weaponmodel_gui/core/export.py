"""Writes the finished weapon: v_<name>.mdl, p_<name>.mdl, w_<name>.mdl (any of them), their pictures, a credits file, a project file
that lets the same placement be rebuilt, and a copy into a game folder. ASCII only.
"""
from __future__ import annotations

import json
import os
import shutil

import numpy as np

from . import texture as TX
from .donor import Donor
from .weapon import Placement

PREFIX = {"v": "v_", "p": "p_", "w": "w_"}


def project_dict(weapon_path, name, family, donors, placements, opts):
    return {
        "program": "H9 Weapon Model Maker",
        "weapon": weapon_path,
        "name": name,
        "family": family,
        "donors": donors,
        "placements": {k: {"flip_barrel": p.flip_barrel, "flip_up": p.flip_up, "roll": p.roll, "rot": list(p.rot), "off": list(p.off),
                           "scale": p.scale, "muzzle": list(p.muzzle) if p.muzzle is not None else None} for k, p in placements.items()},
        "options": opts,
    }


def placement_from(d) -> Placement:
    return Placement(bool(d.get("flip_barrel", False)), bool(d.get("flip_up", False)), int(d.get("roll", 0)), tuple(d.get("rot", (0, 0, 0))),
                     tuple(d.get("off", (0, 0, 0))), float(d.get("scale", 1.0)), tuple(d["muzzle"]) if d.get("muzzle") else None)


def credits_text(name, source_name, donors, sources_note=""):
    lines = ["%s -- weapon models made with the H9 Weapon Model Maker" % name, "",
             "Mesh and picture: %s" % (source_name or "(not recorded)"),
             "Skeleton, animations, sounds and arms come from the donor models:"]
    for k, d in donors.items():
        lines.append("  %s%s: %s" % (PREFIX[k], name, os.path.basename(d)))
    lines += ["", "The donors are The Specialists' own weapon models; their terms are the Specialists team's.", ""]
    if sources_note:
        lines += [sources_note, ""]
    lines += ["Credit the author of the mesh you imported here, and keep the terms it came with."]
    return "\n".join(lines) + "\n"


def save_all(results: dict, out_dir: str, name: str, weapon_path: str = "", family: str = "", donors: dict | None = None,
             placements: dict | None = None, source_name: str = "", options: dict | None = None, log=print) -> list:
    """results = {'v': Result, ...}. Writes <out_dir>/<name>/ and returns the paths of the .mdl files."""
    folder = os.path.join(out_dir, name)
    os.makedirs(folder, exist_ok=True)
    written = []
    for k, r in results.items():
        p = os.path.join(folder, "%s%s.mdl" % (PREFIX[k], name))
        with open(p, "wb") as f:
            f.write(r.data)
        written.append(p)
        tex = r.parts.textures[-1]
        with open(os.path.join(folder, "%s%s.bmp" % (PREFIX[k], name)), "wb") as f:
            f.write(TX.bmp_bytes(tex.pixels, tex.palette))
        log("wrote %s (%d bytes)" % (p, len(r.data)))
    with open(os.path.join(folder, "credits.txt"), "w") as f:
        f.write(credits_text(name, source_name, donors or {}))
    if placements is not None:
        with open(os.path.join(folder, "%s.h9wm.json" % name), "w") as f:
            json.dump(project_dict(weapon_path, name, family, donors or {}, placements, options or {}), f, indent=1)
    return written


def install(paths: list, game_dir: str, subfolder: str = "h9", log=print) -> list:
    """Copies the .mdl files to <game_dir>/models/<subfolder>/ (game_dir is the ts folder, or a folder holding one)."""
    root = game_dir
    if os.path.isdir(os.path.join(game_dir, "ts")):
        root = os.path.join(game_dir, "ts")
    dst = os.path.join(root, "models", subfolder) if subfolder else os.path.join(root, "models")
    os.makedirs(dst, exist_ok=True)
    out = []
    for p in paths:
        q = os.path.join(dst, os.path.basename(p))
        shutil.copyfile(p, q)
        out.append(q)
        log("installed %s" % q)
    return out

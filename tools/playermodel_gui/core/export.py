"""Step 7, the files: what is written next to the model, and the copy into the game.

    save_all(st, donor, out_dir, name, path_b, sources, log) -> folder written
    install(st, game_dir, name)                              -> folder installed into

The folder holds <name>.mdl (written directly from the donor, path A), <name>.bmp (the 8 bit picture), a credits note, and
when asked for the sources (SMD and QC) and the second build made by the bundled studiomdl (path B).
ASCII only.
"""
from __future__ import annotations

import os
import shutil
import sys
from pathlib import Path

from core import texture as T

HERE = Path(getattr(sys, "_MEIPASS", Path(__file__).resolve().parent.parent))


def _credits(donor_label: str, name: str, stance: str = "") -> str:
    return (
        "%s\n%s\n\n"
        "Made with H9 Playermodel Maker.\n"
        "Skeleton, hitboxes and all animations are the donor's: %s.\n"
        "The donor's author, Morfeo, asks that his model is not reproduced or modified without his permission.\n"
        "Get that permission before you share this model.\n"
        "The mesh and the picture come from the model you gave the program; their terms are the terms of its source (for Meshy output, your plan's).\n"
        % (name, "=" * len(name), donor_label)) + (("\n" + stance + "\n") if stance else "")


def _stance_line(donor) -> str:
    from core import stance as ST
    return ST.credit_line(donor)


def _donor_label(donor) -> str:
    p = getattr(donor, "path", "") or ""
    return os.path.basename(p) if p and p != "<donor>" else "gordon.mdl"


def save_all(st, donor, out_dir, name, path_b=False, sources=True, log=print):
    out = Path(out_dir) / name
    out.mkdir(parents=True, exist_ok=True)
    if st.mdl_bytes is None:
        raise ValueError("nothing made yet")
    (out / (name + ".mdl")).write_bytes(st.mdl_bytes)
    log("wrote %s.mdl (%d bytes)" % (name, len(st.mdl_bytes)))
    bmp = T.bmp_bytes(st.tex_pixels, st.tex_palette)
    (out / (name + ".bmp")).write_bytes(bmp)
    (out / "credits.txt").write_text(_credits(_donor_label(donor), name, _stance_line(donor)), encoding="ascii")
    gt = HERE / "model" / "gordon.txt"
    if gt.exists():
        shutil.copyfile(gt, out / "donor_readme.txt")
    if sources or path_b:
        try:
            from core import export_smd as B
        except ImportError:
            B = None
        if B is None:
            log("note: SMD/QC export is not in this build")
        else:
            # the sources carry the skeleton and the animations the file was written with (fitted, as edited by hand)
            used = getattr(st, "out_donor", None) or donor
            B.write_sources(st, used, out, name, log)
            if path_b:
                dst = B.compile_b(out, name, log)
                if dst is not None:
                    from core import verify as V
                    from core.mdl_read import Mdl
                    for ok, msg in V.compare_builds(Mdl(st.mdl_bytes), Mdl.load(str(dst)), used):
                        log(("agree: " if ok else "DIFFERENT: ") + msg)
    return out


def install(st, game_dir, name):
    """Copy into <game>/models/player/<name>/ ; game_dir is the folder that holds 'models' (the mod folder, e.g. .../ts)."""
    game_dir = Path(game_dir)
    if not (game_dir / "models").exists():
        for sub in ("ts", "TS"):
            if (game_dir / sub / "models").exists():
                game_dir = game_dir / sub
                break
        else:
            raise ValueError("%s has no 'models' folder; pick the game's ts folder" % game_dir)
    if st.mdl_bytes is None:
        raise ValueError("nothing made yet")
    d = game_dir / "models" / "player" / name
    d.mkdir(parents=True, exist_ok=True)
    (d / (name + ".mdl")).write_bytes(st.mdl_bytes)
    (d / (name + ".bmp")).write_bytes(T.bmp_bytes(st.tex_pixels, st.tex_palette))
    return d

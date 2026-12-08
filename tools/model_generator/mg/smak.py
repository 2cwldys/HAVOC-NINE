"""Writing the .mdl: SMAK run with Node on mg/smak_build.mjs (SMAK's putBody, clearModel, replaceTexture, setModelName, check).
The mesh, its bones and its texture go over in a job file in the work folder; SMAK answers with one line of JSON.
ASCII only.
"""
from __future__ import annotations

import json
import os
import subprocess
from pathlib import Path

import numpy as np

from mg import paths

SCRIPT = Path(__file__).resolve().parent / "smak_build.mjs"


def available() -> str | None:
    """None when SMAK and Node are both found, else what is missing."""
    if paths.node() is None:
        return "Node.js was not found (install it, or set H9NODE to node.exe)"
    if paths.smak() is None:
        return "SMAK was not found (the SMAK submodule of the repository, or set H9SMAK to its folder)"
    return None


def build(skeleton: str, out_mdl: str, name: str, bound, uv, faces, texture_bmp: str, work: str, preview: str | None = None,
          log=print) -> dict:
    """The made model: the skeleton's model with the mesh (bound: rig.Bound) in place of its body. Returns SMAK's report."""
    miss = available()
    if miss:
        raise RuntimeError(miss)
    os.makedirs(work, exist_ok=True)
    job = {
        "smak": str(paths.smak() / "src" / "index.mjs"),
        "skeleton": os.path.abspath(skeleton),
        "out": os.path.abspath(out_mdl),
        "name": name,
        "pose": {"seq": bound.seq},
        "pos": [round(float(x), 5) for x in bound.pos.reshape(-1)],
        "uv": [round(float(x), 6) for x in uv.reshape(-1)],
        "faces": [int(x) for x in faces.reshape(-1)],
        "bone": [int(x) for x in bound.bone],
        "texture": os.path.abspath(texture_bmp),
        "preview": os.path.abspath(preview) if preview else None,
        "previewSeq": bound.seq if bound.seq is not None else next((int(sp.split(":")[1]) for _, sp, _ in bound.ranking
                                                                      if sp.startswith("seq:")), None),
    }
    jf = os.path.join(work, name + "_smak_job.json")
    with open(jf, "w", encoding="ascii") as f:
        json.dump(job, f)
    flags = getattr(subprocess, "CREATE_NO_WINDOW", 0) if os.name == "nt" else 0
    p = subprocess.run([paths.node(), str(SCRIPT), jf], capture_output=True, text=True, encoding="utf-8", errors="replace",
                       creationflags=flags)
    try:
        os.remove(jf)
    except OSError:
        pass
    lines = [x for x in (p.stdout or "").splitlines() if x.strip().startswith("{")]
    if p.returncode != 0 or not lines:
        err = [x for x in (p.stderr or "").splitlines() if x.strip()]
        raise RuntimeError("SMAK failed to write the model: %s" % (" / ".join(err[-6:]) or "exit code %d" % p.returncode))
    return json.loads(lines[-1])


def retexture(mdl_path: str, picture: str, preview: str | None = None, preview_seq=None, log=print) -> dict:
    """A made model's picture put in again from an edited picture (a .png or .bmp the size of the old one; made 8 bit here):
    nothing else in the .mdl changes. Returns SMAK's report {ok, texture, errors}."""
    from PIL import Image
    from mg import mesh as M
    miss = available()
    if miss:
        raise RuntimeError(miss)
    work = os.path.dirname(os.path.abspath(mdl_path))
    rgb = np.asarray(Image.open(picture).convert("RGB"))
    idx, pal = M.eight_bit(rgb)
    paths.bmpgen()
    from core import output as O
    bmp = os.path.join(work, "_retexture.bmp")
    with open(bmp, "wb") as f:
        f.write(O.bmp_bytes(idx, pal))
    job = {"smak": str(paths.smak() / "src" / "index.mjs"), "mdl": os.path.abspath(mdl_path), "texture": bmp,
           "out": os.path.abspath(mdl_path), "preview": os.path.abspath(preview) if preview else None, "previewSeq": preview_seq}
    jf = os.path.join(work, "_retexture_job.json")
    with open(jf, "w", encoding="ascii") as f:
        json.dump(job, f)
    flags = getattr(subprocess, "CREATE_NO_WINDOW", 0) if os.name == "nt" else 0
    p = subprocess.run([paths.node(), str(Path(__file__).resolve().parent / "smak_retexture.mjs"), jf], capture_output=True,
                       text=True, encoding="utf-8", errors="replace", creationflags=flags)
    for t in (jf, bmp):
        try:
            os.remove(t)
        except OSError:
            pass
    lines = [x for x in (p.stdout or "").splitlines() if x.strip().startswith("{")]
    if p.returncode != 0 or not lines:
        raise RuntimeError("SMAK failed: %s" % " / ".join([x for x in (p.stderr or "").splitlines() if x.strip()][-6:]))
    rep = json.loads(lines[-1])
    log("retexture: %s (%s)" % ("PASS" if rep["ok"] else "FAIL", rep.get("texture")))
    return rep

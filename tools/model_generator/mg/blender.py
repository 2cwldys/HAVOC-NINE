"""Blender, run in the background for the mesh and the rig of --shape blender (the scripts in mg/bl/, run inside it).

    find(given)          Blender's program: --blender, else BLENDER_PATH, else the usual places (Program Files, the user's
                         programs folder, a portable Blender beside this tool in model/blender)
    fetch(log)           the portable Blender of mg/blender_files.json (pinned, its hash checked) into model/blender: setup
                         --with-blender runs it (Windows and Linux; on a Mac, install Blender and give --blender)
    run(script, job)     blender --background --factory-startup --python mg/bl/SCRIPT -- JOB.json, its output logged; an error
                         when it fails, says nothing it was asked or runs past its time

Blender is GPL and runs as a program of its own; nothing of it is linked or copied.
ASCII only.
"""
from __future__ import annotations

import glob
import json
import os
import shutil
import subprocess
from pathlib import Path

from mg import paths

BL = Path(__file__).resolve().parent / "bl"
TIMEOUT = 900.0
NEEDS = (4, 2)       # the oldest Blender these scripts are written for


PORTABLE = paths.MODEL / "blender"
MANIFEST = Path(__file__).resolve().parent / "blender_files.json"


def _portable():
    """The portable Blender setup fetched, newest first."""
    names = ("blender.exe",) if os.name == "nt" else ("blender",)
    out = []
    for root in (PORTABLE, paths.HERE / "model" / "blender"):     # (the second: a build that carried it inside)
        for n in names:
            out += sorted(glob.glob(str(root / "*" / n)), reverse=True)
    return out


def _cands():
    # BLENDER_PATH, then the portable one setup fetched (the version these scripts are tried on), then installed ones
    out = [os.environ.get("BLENDER_PATH")] + _portable()
    for root in (os.environ.get("ProgramFiles", r"C:\Program Files"), os.environ.get("LOCALAPPDATA", "")):
        if root:
            out += sorted(glob.glob(os.path.join(root, "Blender Foundation", "Blender*", "blender.exe")), reverse=True)
            out += sorted(glob.glob(os.path.join(root, "Programs", "Blender*", "Blender Foundation", "Blender*", "blender.exe")), reverse=True)
            out += sorted(glob.glob(os.path.join(root, "Programs", "Blender*", "blender.exe")), reverse=True)
    out += [shutil.which("blender")]
    return [c for c in out if c]


def fetch(log=print) -> bool:
    """Downloads the portable Blender (resumed, size and hash checked, each mirror in turn) and unpacks it in model/blender."""
    import sys
    import tarfile
    import zipfile
    from mg import fetch as FE
    with open(MANIFEST, "r", encoding="ascii") as f:
        man = json.load(f)
    key = "windows" if os.name == "nt" else "linux" if sys.platform.startswith("linux") else None
    if key is None:
        log("no portable Blender for this system here: install Blender %s or newer and give --blender or BLENDER_PATH"
            % ".".join(map(str, NEEDS)))
        return False
    if _portable():
        log("Blender: already in %s" % PORTABLE)
        return True
    it = man[key]
    arc = PORTABLE / it["file"]
    err = None
    for m in man["mirrors"]:
        try:
            FE.download(m + it["file"], arc, it["size"], it["kind"], it["hash"], log)
            err = None
            break
        except Exception as e:  # noqa: BLE001
            err = e
            log("  %s: %s; trying the next mirror" % (m, e))
    if err is not None:
        raise RuntimeError("no mirror gave %s: %s" % (it["file"], err))
    log("unpacking %s" % arc.name)
    if arc.suffix == ".zip":
        with zipfile.ZipFile(arc) as z:
            z.extractall(PORTABLE)
    else:
        with tarfile.open(arc) as t:
            try:
                t.extractall(PORTABLE, filter="data")
            except TypeError:            # a Python without tar filters (before 3.10.12): the archive's hash was checked
                t.extractall(PORTABLE)  # noqa: S202
    arc.unlink()
    got = _portable()
    if not got:
        raise RuntimeError("unpacked, but no Blender program found in %s" % PORTABLE)
    if os.name != "nt":
        os.chmod(got[0], 0o755)
    log("Blender %s ready: %s" % (man["version"], got[0]))
    return True


def find(given: str | None = None) -> str | None:
    if given:
        return given if os.path.isfile(given) else None
    return next((c for c in _cands() if os.path.isfile(c)), None)


def status(given: str | None = None) -> str:
    b = find(given)
    return b if b else ("not found (setup --with-blender fetches a portable one into model\\blender; or install Blender 4.2 "
                         "or newer and give --blender / BLENDER_PATH)")


def run(script: str, job: dict, work: str, given: str | None = None, log=print, tag: str = "H9FINISH") -> list:
    """Runs mg/bl/SCRIPT in Blender with JOB (written as WORK/SCRIPT.json); returns Blender's lines that start with TAG."""
    exe = find(given)
    if exe is None:
        raise RuntimeError("Blender is " + status(given))
    os.makedirs(work, exist_ok=True)
    jp = os.path.join(work, os.path.splitext(script)[0] + ".json")
    with open(jp, "w", encoding="ascii") as f:
        json.dump(job, f)
    cmd = [exe, "--background", "--factory-startup", "--python-exit-code", "1", "--python", str(BL / script), "--", jp]
    try:
        r = subprocess.run(cmd, capture_output=True, text=True, encoding="utf-8", errors="replace", timeout=TIMEOUT)
    except subprocess.TimeoutExpired:
        raise RuntimeError("Blender ran past %d s on %s" % (TIMEOUT, script))
    out = (r.stdout or "") + (r.stderr or "")
    with open(os.path.join(work, os.path.splitext(script)[0] + ".log"), "w", encoding="utf-8") as f:
        f.write(out)
    said = [ln.strip() for ln in out.splitlines() if ln.strip().startswith(tag)]
    if r.returncode != 0 or not said:
        tail = "\n".join(out.strip().splitlines()[-12:])
        raise RuntimeError("Blender failed on %s (exit %s):\n%s" % (script, r.returncode, tail))
    for s in said:
        log("blender: " + s[len(tag):].strip(" :"))
    return said

"""Texture from pictures: the made playermodel's picture painted from pictures of the character (an image generator's, the ones its
mesh was made from) instead of baked from the mesh's own picture. The painting is the H9 BMP Generator's (tools\\bmp_generator),
run as its own program on the made .mdl, so the two tools stay apart, each with its own core:

    start(st, opt, source, work, log)   the bmp generator poses the model like the first picture, fits it to every picture (with
                                        its own self-repair of the fit: other poses, the bend, head landmarks), paints the texture
                                        and keeps the fits in a state file; the texture goes into the stage, the model is written
                                        again, and the self-repair below runs (unless asked not to)
    check(st)                           the look check against the pictures: the made model drawn at each picture's fit and compared
                                        inside the picture's matte (the bmp generator's `look`), in the numbers of core/qa.py
                                        (colour off, bad, shape off, for the head and the body) and per face, so core/qa.score and
                                        the self-repair work on it unchanged
    repair(st, opt, log)                the self-repair with that check, by core/repair.py's rules: each fix on a copy, kept only when
                                        the score falls by MIN_GAIN or more; a picture painted by hand is never painted again and a
                                        mesh edited by hand never laid out again

source: {"sheet": [NAME_sheet.json], "front": [pictures], "back": [...], "left": [...], "right": [...], "angle": ["DEG=PICTURE"]}.

The bmp generator is looked for in this order: the H9BMPGEN environment variable (h9bmpgen.py, h9bmpgen.exe, or a folder holding
either), tools\\bmp_generator beside this tool (run with its own .venv when it has one), a built H9BmpGenerator folder beside this
one. It runs without a console window. Its files go to the work folder given.
ASCII only.
"""
from __future__ import annotations

import itertools
import json
import os
import shutil
import subprocess
import sys
from pathlib import Path

import numpy as np
from PIL import Image

HERE = Path(getattr(sys, "_MEIPASS", Path(__file__).resolve().parent.parent))
SIDES = ("front", "back", "left", "right")
FEW_FACES = 0.005        # the self-repair lays the texture out again only when at least this share of the faces looks wrong
HEAD_BAD = 0.02          # ... and gives the head a bigger share only when at least this share of its pixels is bad
_seq = itertools.count(1)


def _quiet(m):
    return None


# ---- the bmp generator --------------------------------------------------------------------------------------------------------
def _python_for(script: Path) -> list:
    for v in (script.parent / ".venv" / "Scripts" / "python.exe", script.parent / ".venv" / "bin" / "python"):
        if v.is_file():
            return [str(v)]
    if not getattr(sys, "frozen", False):
        return [sys.executable]
    for name, extra in (("py", ["-3"]), ("python3", []), ("python", [])):
        w = shutil.which(name)
        if w:
            return [w] + extra
    return []


def bmpgen_command() -> list | None:
    """The command that runs the bmp generator's command line, or None when it is not found."""
    roots = []
    env = os.environ.get("H9BMPGEN")
    if env:
        roots.append(Path(env))
    base = Path(sys.executable).resolve().parent if getattr(sys, "frozen", False) else HERE
    roots += [HERE.parent / "bmp_generator", base.parent / "H9BmpGenerator", base.parent / "bmp_generator"]
    for r in roots:
        files = [r] if r.is_file() else [r / "h9bmpgen.exe", r / "h9bmpgen.py"]
        for f in files:
            if not f.is_file():
                continue
            if f.suffix.lower() == ".exe":
                return [str(f)]
            if f.suffix.lower() == ".py":
                py = _python_for(f)
                if py:
                    return py + [str(f)]
    return None


def _run(args: list, log=print) -> None:
    cmd = bmpgen_command()
    if cmd is None:
        raise ValueError("the H9 BMP Generator was not found: set H9BMPGEN to its h9bmpgen.py or h9bmpgen.exe (tools\\bmp_generator)")
    flags = getattr(subprocess, "CREATE_NO_WINDOW", 0) if os.name == "nt" else 0
    env = dict(os.environ)
    env.setdefault("PYTHONIOENCODING", "ascii:replace")
    p = subprocess.run(cmd + [str(a) for a in args], capture_output=True, text=True, encoding="ascii", errors="replace",
                       creationflags=flags, env=env)
    for line in (p.stdout or "").splitlines():
        if line.strip() and not line.startswith("wrote "):
            log("  bmpgen: " + line)
    if p.returncode != 0:
        err = [x for x in (p.stderr or "").splitlines() if x.strip()]
        raise ValueError("the bmp generator failed (%s): %s" % (args[0], " / ".join(err[-4:]) or "exit code %d" % p.returncode))


def source_args(source: dict) -> list:
    """The bmp generator's picture options for a source; every file must exist."""
    args = []
    for js in source.get("sheet") or []:
        args += ["--sheet", js]
    for side in SIDES:
        for p in source.get(side) or []:
            args += ["--" + side, p]
    for spec in source.get("angle") or []:
        if "=" not in str(spec):
            raise ValueError("an angle picture is DEG=PICTURE, got %r" % spec)
        args += ["--angle", spec]
    files = [a for i, a in enumerate(args) if i % 2 == 1]
    if not files:
        raise ValueError("give a sheet (NAME_sheet.json) or pictures by side (front, back, left, right, angle DEG=PICTURE)")
    for f in files:
        f = f.split("=", 1)[1] if f in (source.get("angle") or []) else f
        if not os.path.isfile(f):
            raise ValueError("no such file: %s" % f)
    return args


def as_list(v) -> list:
    if v is None:
        return []
    return [v] if isinstance(v, str) else list(v)


def source_from(sheet=None, front=None, back=None, left=None, right=None, angle=None) -> dict:
    return {"sheet": as_list(sheet), "front": as_list(front), "back": as_list(back), "left": as_list(left), "right": as_list(right),
            "angle": as_list(angle)}


# ---- painting -----------------------------------------------------------------------------------------------------------------
def paint(st, opt, log=print, fresh: bool = False):
    """Paints the stage's model from the pictures: writes the model as it is, has the bmp generator paint its texture (from the
    kept fits, or matting and fitting afresh when fresh or when there are none yet), puts the texture into the stage and writes the
    model again. The stage's pictures record gets the new state and report."""
    from core import build as B
    pc = dict(st.pictures)
    work = pc["work"]
    os.makedirs(work, exist_ok=True)
    n = next(_seq)
    base = os.path.join(work, "%s_%d.mdl" % (opt.name, n))
    with open(base, "wb") as f:
        f.write(st.mdl_bytes)
    out = os.path.join(work, "paint_%d" % n)
    rep = os.path.join(work, "paint_%d.json" % n)
    args = ["make", "--model", base, "--out", out, "--name", opt.name, "--no-mdl-copy", "--no-check-pictures", "--report", rep]
    state = pc.get("state")
    if state and not fresh:
        args += ["--reuse", state]
    else:
        state = os.path.join(work, "%s_%d.fits" % (opt.name, n))
        args += list(pc["args"]) + ["--state", state]
        if not opt.auto_repair:
            args.append("--no-repair")
    if opt.dither:
        args.append("--dither")
    _run(args, log)
    with open(rep, encoding="ascii") as f:
        report = json.load(f)
    tex = report["textures"][0]
    im = Image.open(tex["bmp"])
    if im.mode != "P":
        raise ValueError("the bmp generator wrote %s as %s, not 8 bit" % (tex["bmp"], im.mode))
    idx = np.asarray(im, dtype=np.uint8).copy()
    pal = np.zeros((256, 3), dtype=np.uint8)
    p = np.array((im.getpalette() or [])[:768], dtype=np.uint8)
    pal.reshape(-1)[:len(p)] = p
    if idx.shape != st.tex_pixels.shape:
        raise ValueError("the painted texture is %dx%d, the model's %dx%d" % (idx.shape[1], idx.shape[0], st.tex_pixels.shape[1],
                                                                          st.tex_pixels.shape[0]))
    st.tex_pixels, st.tex_palette, st.tex_rgb = idx, pal, pal[idx]
    st.baked = np.asarray(Image.open(tex["png"]).convert("RGB"))
    st.baked_auto = st.baked
    B.stage_skin(st, opt, _quiet)
    B.stage_write(st, opt, _quiet)
    st.pictures = {**pc, "state": state, "report": report}
    return report


def check(st, log=_quiet) -> dict:
    """The look check against the pictures (see the module's notes). Needs a painted stage (start)."""
    from core import bake as BK
    from core import qa as Q
    pc = st.pictures
    work = pc["work"]
    n = next(_seq)
    path = os.path.join(work, "look_%d.mdl" % n)
    rj = os.path.join(work, "look_%d.json" % n)
    maps = os.path.join(work, "look_%d.npz" % n)
    with open(path, "wb") as f:
        f.write(st.mdl_bytes)
    try:
        _run(["look", "--model", path, "--state", pc["state"], "--report", rj, "--maps", maps], log)
        with open(rj, encoding="ascii") as f:
            r = json.load(f)
        with np.load(maps) as z:
            px, bad = z["px_0"].astype(np.float64), z["bad_0"].astype(np.float64)
    finally:
        for p in (path, rj, maps):
            try:
                os.remove(p)
            except OSError:
                pass
    _, u, f = st.dec
    size = px.shape[0]
    owner = BK.texel_faces(u, f, size) if px.shape[0] == px.shape[1] else np.full(px.shape, -1)
    ok = owner >= 0
    nf = len(f)
    face_px = np.bincount(owner[ok], weights=px[ok], minlength=nf)[:nf]
    face_badn = np.bincount(owner[ok], weights=bad[ok], minlength=nf)[:nf]
    out = {"head": r["head"], "body": r["body"], "views": r["views"], "face_px": face_px,
           "face_bad": face_badn / np.maximum(face_px, 1.0), "against": "pictures"}
    worst = None
    for v in r["views"]:
        for part in ("head", "body"):
            if worst is None or v[part]["bad"] > worst[2]:
                worst = ((v["name"], v["side"]), part, v[part]["bad"])
    out["worst"] = worst
    out["score"] = Q.score(out)
    return out


def summary(r) -> str:
    h, b = r["head"], r["body"]
    return ("look against the pictures: head colour off %.1f, %.1f%% bad, %.1f%% shape off; body colour off %.1f, %.1f%% bad, "
            "%.1f%% shape off (score %.4f)" % (h["colour"], 100 * h["bad"], 100 * h["silhouette"], b["colour"], 100 * b["bad"],
                                               100 * b["silhouette"], r["score"]))


def numbers(r) -> dict:
    """The look check's numbers as plain data (no per face arrays)."""
    return {"head": r["head"], "body": r["body"], "score": round(float(r["score"]), 4),
            "views": [{"picture": v["name"], "side": v["side"], "head": v["head"], "body": v["body"]} for v in r["views"]]}


def start(st, opt, source: dict, work: str, log=print, repair: bool = True) -> list:
    """Paints a made model from pictures (see the module's notes). Returns the fixes the self-repair kept."""
    if st.mdl_bytes is None or st.tex_pixels is None:
        raise ValueError("make the model first")
    if "texture" in st.edits:
        raise ValueError("the picture was painted by hand: painting it from the pictures would replace that work")
    st.pictures = {"args": source_args(source), "work": os.path.abspath(work), "state": None}
    log("texture from pictures: %s" % " ".join(os.path.basename(a) if os.path.isfile(a) else a for a in st.pictures["args"]))
    paint(st, opt, log, fresh=True)
    if repair:
        return run_repair(st, opt, log)
    st.qa = check(st)
    log(summary(st.qa))
    return []


def run_repair(st, opt, log=print) -> list:
    """The self-repair of a model painted from pictures, by core/repair.py's rules, with the look against the pictures."""
    import time

    from core import build as B
    from core import inpaint as IP
    from core import repair as RP
    from core import texture as T
    from core import bake as BK
    from core import mdl_write as W
    t0 = time.time()
    st.qa = check(st)
    log(summary(st.qa))
    R = RP._Run(st, opt, log, check)
    can_paint = "texture" not in st.edits
    can_layout = can_paint and "mesh" not in st.edits and st.src is not None and len(st.dec[2]) < st.src.tri_count
    if not can_paint:
        log("self-repair: the picture was changed by hand, so it is left as it is")

    def relaid(t, **kw):
        if "face_weight" in kw:
            t.tuned["face_weight"] = kw["face_weight"]
        B.stage_texture(t, opt, _quiet)
        B.stage_skin(t, opt, _quiet)
        B.stage_write(t, opt, _quiet)
        paint(t, opt, _quiet)

    if can_layout:
        # 1. more picture where it is wrong
        wrong = RP._wrong(R.best)
        if wrong.sum() < max(3, FEW_FACES * len(wrong)):
            log("self-repair: %d faces look wrong, too few to lay the texture out again for" % int(wrong.sum()))
        else:
            fb = R.best["face_bad"]
            fw = 1.0 + 1.5 * np.clip((fb - RP.WRONG) / 0.3, 0.0, 1.0) * (R.best["face_px"] >= RP.MIN_PX)
            prev = R.st.tuned.get("face_weight")
            if prev is not None and len(prev) == len(fw):
                fw = np.maximum(fw, prev)
            R.attempt("more picture for %d faces that look wrong, painted again" % int(wrong.sum()), lambda t, fw=fw: relaid(t, face_weight=fw))
        # 2. a sharper head
        h, b = R.best["head"], R.best["body"]
        if h["bad"] > 1.2 * b["bad"] and h["bad"] >= HEAD_BAD:
            hd = float(R.st.tuned.get("head_detail", opt.head_detail))
            new = min(4.5, hd * 1.4)
            if new > hd + 0.05:
                def sharper(t, new=new):
                    t.tuned["head_detail"] = new
                    relaid(t)
                R.attempt("a bigger share of the picture for the head (%.1f to %.1f), painted again" % (hd, new), sharper)
    # 3. the texture repair model on the faces still wrong
    if can_paint and opt.repair_model:
        wrong = RP._wrong(R.best, 0.25)
        if wrong.any():
            def heal(t, wrong=wrong):
                _, u, f = t.dec
                size = t.baked.shape[0]
                owner = BK.texel_faces(u, f, size)
                hole = (owner >= 0) & wrong[np.maximum(owner, 0)]
                if not hole.any():
                    return False
                near = hole.copy()
                for _ in range(24):
                    g = np.pad(near, 1)
                    near = near | g[:-2, 1:-1] | g[2:, 1:-1] | g[1:-1, :-2] | g[1:-1, 2:]
                src = near & (owner >= 0) & ~hole
                t.baked = IP.fill(t.baked, hole, src)
                t.tex_pixels, t.tex_palette, t.tex_rgb = T.prepare(Image.fromarray(t.baked), opt.texture_size, opt.dither, None)
                B.stage_skin(t, opt, _quiet)
                B.stage_write(t, opt, _quiet)
            R.attempt("the texture repair model on %d faces still wrong" % int(wrong.sum()), heal)
    # 4. the shape: cut down again, then fitted and painted afresh
    if opt.repair_shape and "mesh" not in st.edits and can_paint:
        h, b = R.best["head"], R.best["body"]
        if h["silhouette"] > max(0.025, 1.3 * b["silhouette"]):
            for name, change in (("more of the triangle budget on the head", {"head_shape": max(1.0, opt.head_shape) * 1.6}),
                                 ("sharp edges held", {"crease": 10.0})):
                o2 = B.Options(**{**opt.__dict__, **change, "auto_repair": opt.auto_repair})

                def reshape(t, o2=o2):
                    t.tuned = {k: v for k, v in t.tuned.items() if k in ("picture", "head_detail")}
                    B.stage_decimate(t, o2, _quiet)
                    B.stage_align(t, o2, _quiet)
                    B.stage_texture(t, o2, _quiet)
                    B.stage_skin(t, o2, _quiet)
                    mesh = B.assemble(t.skinned, t.donor, t.tex_pixels.shape[1], t.tex_pixels.shape[0], o2.name)
                    if len(mesh.verts) > W.MAX_VERTS:
                        log("self-repair: cut down again, the model has %d vertices, over the engine's %d; left out" % (len(mesh.verts), W.MAX_VERTS))
                        return False
                    B.stage_write(t, o2, _quiet)
                    paint(t, o2, _quiet, fresh=True)
                R.attempt("the mesh cut down again with %s, fitted and painted afresh" % name, reshape)
    if R.kept:
        st2 = R.st
        B.stage_skin(st2, opt, _quiet)
        B.stage_write(st2, opt, _quiet)
        st.__dict__.update(st2.__dict__)
    st.qa = R.best
    log("self-repair: %s in %.0f s. %s" % ("kept " + ", ".join(R.kept) if R.kept else "nothing made it better", time.time() - t0,
                                          summary(R.best)))
    return R.kept


def cleanup(st) -> None:
    """Removes the work files of tries that were thrown out: everything in the work folder but the fit state in use."""
    pc = getattr(st, "pictures", None)
    if not pc or not os.path.isdir(pc.get("work") or ""):
        return
    keep = os.path.abspath(pc["state"]) if pc.get("state") else None
    for name in os.listdir(pc["work"]):
        p = os.path.join(pc["work"], name)
        if keep and os.path.abspath(p) == keep:
            continue
        if os.path.isdir(p):
            shutil.rmtree(p, ignore_errors=True)
        else:
            try:
                os.remove(p)
            except OSError:
                pass

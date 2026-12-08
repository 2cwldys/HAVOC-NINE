"""The command line: the window's whole job without the window. CLI.txt is the manual.

    h9bmpgen.py sheet PIC [PIC ...] --out DIR [--name NAME] [--size 512] [--views front,left,back] [--masked] [--dither]
                     the main job: pictures of a character (AI made, any pose, a flat background) to its texture sheet
                     (core/sheet.py): NAME_sheet.bmp, .png, .json
    h9bmpgen.py make --model M --front A.png [--back B.png] [--left L.png] [--right R.png] [--angle DEG=PIC] --out DIR
                     [--size 512] [--fill auto|own|surface|mirror] [--no-even-light] [--no-bend] [--pose auto|rest|seq:N:F]
                     [--facing auto|-y|+x|+y|-x] [--no-mdl-copy] [--no-check-pictures] [--dither] [--name NAME]
                     [--no-repair] [--state FILE] [--reuse FILE] [--report FILE.json] [--look-maps FILE.npz]
    h9bmpgen.py look --model M --state FILE [--report FILE.json] [--maps FILE.npz]
                     a model with its own textures compared with the pictures of a fit state (core/look.py)

Exit code 0: it worked; 1: the job failed; 2: the command line was wrong.
ASCII only.
"""
from __future__ import annotations

import argparse
import os
import re
import sys
import time

import numpy as np
from PIL import Image

MAX_PICTURE = 1600       # a picture is worked on at most this size (longest side)


def load_picture(path: str):
    """(rgb uint8, alpha float or None), shrunk so the longest side is at most MAX_PICTURE."""
    from core import matte as MT
    img = Image.open(path)
    img.load()
    k = min(1.0, MAX_PICTURE / float(max(img.size)))
    if k < 1.0:
        img = img.resize((max(1, round(img.width * k)), max(1, round(img.height * k))), Image.LANCZOS)
    return MT.split_alpha(img)


MATCH_WORDS = re.compile(r"idle|stand|aim|ref|look|still|crouch", re.I)
MATCH_MOST = 8


def rank_poses(model: str, matte, angle: float, facing: str, size: int, texture, log=print, keep: int = 3) -> list:
    """The poses of an .mdl ranked by how like the picture's outline they are, best first: [(overlap, pose, label, subject)].
    The rest pose and frame 0 of the first sequence and of up to MATCH_MOST sequences whose names say they stand (idle, stand,
    aim ...) are each fitted (scale, offset and roll, no bend) to the matte. The loaded model is kept for the first `keep` (the
    self-repair tries them), None for the rest."""
    from core import fit as F
    from core import model as MD
    from core.mdl_read import Mdl
    mdl = Mdl.load(model)
    seqs = [0] + [i for i, q in enumerate(mdl.sequences) if i and MATCH_WORDS.search(q["label"]) and not q["seqgroup"]][:MATCH_MOST]
    cands = ["rest"] + ["seq:%d:0" % i for i in seqs]
    rows = []
    for c in cands:
        try:
            sub = MD.load(model, pose=c, facing=facing, size=size, picture=texture, log=lambda x: None)
            f = F.fit_rigid(sub.preview[0], matte, angle, None, lambda x: None)
        except Exception as e:  # noqa: BLE001
            log("  pose %s: not usable (%s)" % (c, e))
            continue
        label = "rest" if c == "rest" else mdl.sequences[int(c.split(":")[1])]["label"]
        log("  pose %-28s overlap %.3f" % (label, f.iou_rigid))
        rows.append([f.iou_rigid, c, label, sub])
    rows.sort(key=lambda r: -r[0])
    for r in rows[keep:]:
        r[3] = None
    return [tuple(r) for r in rows]


def match_pose(model: str, first, facing: str, size: int, texture, log=print) -> str:
    """The pose of an .mdl whose outline is most like the first picture's (rank_poses). A picture made by an image generator
    stands any way it likes; the model is posed to meet it."""
    from core import fit as F
    from core import matte as MT
    path, side = first
    if isinstance(path, tuple):
        _, rgb, alpha = path
    else:
        rgb, alpha = load_picture(path)
    m, _ = MT.make(rgb, alpha, log=lambda x: None)
    rows = rank_poses(model, m, F.side_angle(side), facing, size, texture, log, keep=0)
    if not rows:
        return "auto"
    log("pose: %s, the most like the picture (overlap %.3f)" % (rows[0][2], rows[0][0]))
    return rows[0][1]


STATE_VERSION = 1


def save_state(path: str, model: str, sub, pictures: list, even_light: bool = True, pose: str = "auto") -> None:
    """The pictures, their mattes and fits and the model's pose (as core.model.load takes it), for a later make --reuse or look
    (same model shape)."""
    import gzip
    import pickle
    d = {"version": STATE_VERSION, "model": os.path.abspath(model), "pose": pose, "facing": sub.facing, "even_light": bool(even_light),
         "pictures": [{"name": p.name, "rgb": p.rgb, "matte": p.matte.astype(np.float32), "fit": p.fit} for p in pictures]}
    os.makedirs(os.path.dirname(os.path.abspath(path)), exist_ok=True)
    with gzip.open(path, "wb", compresslevel=1) as f:
        pickle.dump(d, f, protocol=4)


def load_state(path: str) -> dict:
    """What save_state wrote: {"pose", "facing", "pictures": [core.generate.Picture]}. The file is this program's own (it is read
    with pickle): only give it a file this program wrote."""
    import gzip
    import pickle

    from core import generate as G
    with gzip.open(path, "rb") as f:
        d = pickle.load(f)
    if not isinstance(d, dict) or d.get("version") != STATE_VERSION:
        raise ValueError("%s is not a fit state this version wrote" % path)
    d["pictures"] = [G.Picture(p["name"], p["rgb"], p["matte"], p["fit"]) for p in d["pictures"]]
    return d


def make(model: str, pics: list, out: str | None, size: int = 512, fill: str = "auto", even_light: bool = True, bend: bool = True,
         pose: str = "match", facing: str = "auto", mdl_copy: bool = True, check_pictures: bool = True, dither: bool = False,
         name: str | None = None, texture: str | None = None, log=print, sub=None, repair: bool = True, state: str | None = None,
         reuse: str | None = None, look: bool = True, bend_by_hand: bool | None = None, upscale: bool = False):
    """pics: [(path, side)]. Returns a dict with the subject, the pictures, the result, the paths written, the self-repair's report
    ("repair": None when it did not run), the fit's score ("fit_score", core/repair.py: lower is better) and the look against the
    pictures ("look", core/look.py, on the textures as written: 8 bit when saved).

    repair: the self-repair of the fit (core/repair.py) before the textures are made. state: write the pictures, mattes, fits and
    pose there. reuse: take them from a state file instead of matting and fitting (pics is then empty; the model must have the same
    shape, its texture layout may differ). bend_by_hand: the bend was turned off by hand (default: when bend is False).
    upscale: each picture enlarged a little first (core/upscale.py), for sharper textures from small figures."""
    from core import fit as F
    from core import generate as G
    from core import look as LK
    from core import matte as MT
    from core import model as MD
    from core import output as O
    from core import repair as RP

    t0 = time.time()
    rp = None
    if reuse:
        st = load_state(reuse)
        pose = st["pose"]
        if sub is None:
            sub = MD.load(model, pose=st["pose"], facing=st["facing"], size=size, picture=texture, log=log)
        pictures = st["pictures"]
        log("model: %s, %d triangles, %d texture%s, pose %s" % (os.path.basename(model), sub.tri_count, len(sub.slots),
                                                               "" if len(sub.slots) == 1 else "s", sub.pose))
        log("pictures, mattes and fits from %s: %s" % (reuse, ", ".join("%s (%s)" % (p.name, F.side_name(p.fit.angle)) for p in pictures)))
    else:
        loaded = []
        log("matting: " + MT.model_status())
        for path, side in pics:
            if isinstance(path, tuple):          # a view of a sheet: (label, rgb, alpha), already cut out
                label, rgb, alpha = path
                path = label
            else:
                rgb, alpha = load_picture(path)
            if upscale:
                from core import upscale as UP
                rgb, alpha = UP.upscale(rgb, alpha, log)
            m, how = MT.make(rgb, alpha, log=log)
            loaded.append((os.path.basename(path), rgb, m, F.side_angle(side), how))
        ranking = []
        if sub is None and pose == "match":
            if model.lower().endswith(".mdl") and loaded:
                ranking = rank_poses(model, loaded[0][2], loaded[0][3], facing, size, texture, log)
            if ranking:
                log("pose: %s, the most like the picture (overlap %.3f)" % (ranking[0][2], ranking[0][0]))
                sub = ranking[0][3]
            pose = ranking[0][1] if ranking else "auto"
        if sub is None:
            sub = MD.load(model, pose=pose, facing=facing, size=size, picture=texture, log=log)
        log("model: %s, %d triangles, %d texture%s, pose %s" % (os.path.basename(model), sub.tri_count, len(sub.slots),
                                                               "" if len(sub.slots) == 1 else "s", sub.pose))
        for n in sub.notes:
            log("  " + n)
        fits = []
        for nm, rgb, m, angle, how in loaded:
            f = F.auto_fit(sub.preview[0], m, angle, bend=bend, log=log)
            log("%s (%s): matte %s, %.0f%% of the picture; fit %.3f px/unit, roll %.1f, overlap %.3f -> %.3f with the bend%s"
                % (nm, F.side_name(angle), how, 100.0 * float((m > 0.5).mean()), f.s, f.theta, f.iou_rigid, f.iou,
                   ", largest bend %.1f px" % f.max_bend(sub.preview[0].reshape(-1, 3)) if f.tps is not None else ""))
            for n in f.notes:
                log("  " + n)
            fits.append(f)
        if repair and loaded:
            def loader(c):
                return lambda: MD.load(model, pose=c, facing=facing, size=size, picture=texture, log=lambda x: None)
            alts = [(c, label, s if s is not None else loader(c)) for _, c, label, s in ranking[1:RP.POSES]]
            rp = RP.run(sub, [x[2] for x in loaded], [x[3] for x in loaded], fits, bend, alts, log,
                        bend_by_hand=(not bend) if bend_by_hand is None else bend_by_hand, pose=pose,
                        pictures=[x[1] for x in loaded])
            sub, fits, pose = rp["sub"], rp["fits"], rp["pose"]
        pictures = [G.Picture(nm, rgb, m, f) for (nm, rgb, m, angle, how), f in zip(loaded, fits)]
        if state:
            save_state(state, model, sub, pictures, even_light, pose)
            log("fit state written to %s" % state)
    fit_score = RP.score(sub.preview[0], [RP.Picture(p.matte, p.fit.angle) for p in pictures], [p.fit for p in pictures])
    res = G.run(sub, pictures, G.Options(fill=fill, even_light=even_light), log)
    written = []
    eight = {}
    if out:
        check = list(zip(pictures, res.evened)) if check_pictures else None
        written = O.save(sub, res, out, name, inputs=[p for p, _ in pics if isinstance(p, str)] + ([texture] if texture else []), mdl_copy=mdl_copy,
                         dither=dither, check=check, log=log, eight_out=eight)
    lk = None
    if look:
        texs = sub.textures_rgb()
        for t in res.textures:
            texs[t.slot] = eight[t.slot][1][eight[t.slot][0]] if t.slot in eight else t.rgb
        lk = LK.compare(sub, pictures, texs, res.evened)
        log(LK.summary(lk))
    log("done in %.1f s" % (time.time() - t0))
    return {"subject": sub, "pictures": pictures, "result": res, "written": written, "repair": rp, "fit_score": fit_score, "look": lk,
            "pose": pose}


def report(r: dict, out: str | None, name: str | None, mdl_copy: bool) -> dict:
    """What a make did, as plain data for a JSON report: the model, its pose, each picture's fit, the self-repair, the look
    against the pictures and the files per texture."""
    from core import fit as F
    from core import look as LK
    from core import output as O
    sub, res = r["subject"], r["result"]
    rp = r["repair"]
    paths = O.plan(sub, res, out, O.safe_name(name or sub.name), mdl_copy) if out else {}
    return {
        "model": sub.path, "pose": sub.pose, "pose_spec": r.get("pose"), "facing": sub.facing,
        "pictures": [{"name": p.name, "side": F.side_name(p.fit.angle), "scale": round(p.fit.s, 4), "roll": round(p.fit.theta, 2),
                      "overlap_rigid": round(p.fit.iou_rigid, 4), "overlap": round(p.fit.iou, 4), "bend": p.fit.tps is not None,
                      "landmarks": len(p.fit.landmarks)} for p in r["pictures"]],
        "fit_score": r["fit_score"],
        "repair": None if rp is None else {"score_before": round(rp["score_before"], 4), "score": round(rp["score"], 4),
                                           "kept": rp["kept"], "tried": [list(t) for t in rp["tried"]]},
        "look": LK.public(r["look"]) if r["look"] else None,
        "textures": [{"slot": t.slot, "name": sub.slots[t.slot].name, "width": sub.slots[t.slot].width, "height": sub.slots[t.slot].height,
                      "bmp": paths.get(("bmp", t.slot)), "png": paths.get(("png", t.slot)),
                      "seen": round(t.stats["seen"], 4), "mirrored": round(t.stats["mirrored"], 4), "filled": round(t.stats["filled"], 4)}
                     for t in res.textures],
        "mdl": paths.get("mdl"),
        "written": r["written"],
    }


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(prog="h9bmpgen make", description="Make a model's texture from pictures of the character.")
    ap.add_argument("--model", default=None, help=".mdl, .glb, .gltf, .obj or .fbx (default: the stock TS playermodel, model\\gordon.mdl)")
    ap.add_argument("--front", action="append", default=[])
    ap.add_argument("--back", action="append", default=[])
    ap.add_argument("--left", action="append", default=[], help="a picture of his left side")
    ap.add_argument("--right", action="append", default=[], help="a picture of his right side")
    ap.add_argument("--angle", action="append", default=[], metavar="DEG=PIC",
                    help="a picture from another side: degrees around him, 0 front, 90 his left, 180 back, 270 his right")
    ap.add_argument("--sheet", action="append", default=[], metavar="NAME_sheet.json",
                    help="the views of a sheet made by `sheet` (each at its side: front, left, back, right)")
    ap.add_argument("--out", required=True)
    ap.add_argument("--name", default=None, help="the start of the output file names (default: the model's name)")
    ap.add_argument("--size", type=int, default=512, help="picture size for a mesh (16 to 1024; an .mdl keeps its own sizes)")
    ap.add_argument("--texture", default=None, help="a mesh's own picture when it is not found inside or beside the file")
    ap.add_argument("--fill", default="auto", choices=["auto", "own", "surface", "mirror", "character"],
                    help="texels no picture sees: auto (the stock TS model: character; else own), own (the model's own picture "
                         "shifted to the character's colours), surface, mirror, character (mirrored from the other side, else "
                         "spread from the character's colours; never the model's own picture)")
    ap.add_argument("--no-even-light", action="store_true")
    ap.add_argument("--no-bend", action="store_true", help="fit with scale, offset and roll only")
    ap.add_argument("--pose", default="match", help="an .mdl's pose: match (the most like the first picture), auto, rest or seq:N:FRAME")
    ap.add_argument("--facing", default="auto", choices=["auto", "-y", "+x", "+y", "-x"],
                    help="the direction the character faces in the file")
    ap.add_argument("--no-mdl-copy", action="store_true")
    ap.add_argument("--no-check-pictures", action="store_true")
    ap.add_argument("--dither", action="store_true")
    ap.add_argument("--no-repair", action="store_true", help="no self-repair of the fit (other poses, the bend, head landmarks)")
    ap.add_argument("--upscale", action="store_true",
                    help="enlarge each picture a little first (up to 2x, at most 1600 px; the H9 Upscaler's model when it is beside "
                         "this tool, else Lanczos) for sharper textures from small figures")
    ap.add_argument("--state", default=None, metavar="FILE", help="write the pictures, mattes, fits and pose here (for --reuse and look)")
    ap.add_argument("--reuse", default=None, metavar="FILE",
                    help="take the pictures, mattes, fits and pose from a --state file instead of matting and fitting (the model "
                         "must have the same shape; its texture layout may differ); give no pictures with it")
    ap.add_argument("--report", default=None, metavar="FILE.json", help="write what was done as JSON (fits, self-repair, look, files)")
    ap.add_argument("--look-maps", default=None, metavar="FILE.npz", help="write the look check's per texel counts (px_N, bad_N)")
    ap.add_argument("--quiet", action="store_true")
    try:
        a = ap.parse_args(argv)
    except SystemExit as e:
        return 2 if e.code else 0
    pics = [(p, "front") for p in a.front] + [(p, "back") for p in a.back] + [(p, "left") for p in a.left] + \
           [(p, "right") for p in a.right]
    for spec in a.angle:
        if "=" not in spec:
            print("--angle wants DEG=PICTURE, got %r" % spec, file=sys.stderr)
            return 2
        d, p = spec.split("=", 1)
        try:
            float(d)
        except ValueError:
            print("--angle: %r is not a number of degrees" % d, file=sys.stderr)
            return 2
        pics.append((p, float(d)))
    for js in a.sheet:
        if not os.path.isfile(js):
            print("no such file: %s" % js, file=sys.stderr)
            return 2
        from core import sheet as SH
        for angle, rgb, alpha, label in SH.pictures_from_sheet(js):
            pics.append(((os.path.basename(js) + ":" + label, rgb, alpha), angle))
    if a.reuse and pics:
        print("--reuse takes the pictures from its file: give no pictures with it", file=sys.stderr)
        return 2
    if a.reuse and not os.path.isfile(a.reuse):
        print("no such file: %s" % a.reuse, file=sys.stderr)
        return 2
    if not pics and not a.reuse:
        print("give at least one picture (--front, --back, --left, --right, --angle or --sheet)", file=sys.stderr)
        return 2
    if not a.model:
        from core import stock as ST
        try:
            a.model = ST.path()
        except FileNotFoundError as e:
            print(str(e), file=sys.stderr)
            return 2
        if a.fill == "auto":
            a.fill = "character"
    for p in [a.model] + [p for p, _ in pics if isinstance(p, str)]:
        if not os.path.isfile(p):
            print("no such file: %s" % p, file=sys.stderr)
            return 2
    if not 16 <= a.size <= 1024:
        print("--size must be 16 to 1024", file=sys.stderr)
        return 2
    say = (lambda m: None) if a.quiet else (lambda m: print(m, flush=True))
    try:
        r = make(a.model, pics, a.out, a.size, a.fill, not a.no_even_light, not a.no_bend, a.pose, a.facing, not a.no_mdl_copy,
                 not a.no_check_pictures, a.dither, a.name, a.texture, say, repair=not a.no_repair, state=a.state, reuse=a.reuse,
                 upscale=a.upscale)
        if a.report:
            _write_json(a.report, report(r, a.out, a.name, not a.no_mdl_copy))
        if a.look_maps and r["look"]:
            from core import look as LK
            LK.save_maps(r["look"], a.look_maps)
    except Exception as e:  # noqa: BLE001
        if os.environ.get("H9BMPGEN_TRACE"):
            raise
        print("failed: %s" % e, file=sys.stderr)
        return 1
    print("saved %d files to %s" % (len(r["written"]), a.out))
    return 0


def _write_json(path: str, data) -> None:
    import json
    os.makedirs(os.path.dirname(os.path.abspath(path)), exist_ok=True)
    with open(path, "w", encoding="ascii") as f:
        json.dump(data, f, indent=1)


def look(model: str, state: str, log=print) -> dict:
    """The look check of a model, with its own textures, against the pictures and fits of a --state file (core/look.py)."""
    from core import generate as G
    from core import light as L
    from core import look as LK
    from core import model as MD
    st = load_state(state)
    sub = MD.load(model, pose=st["pose"], facing=st["facing"], log=lambda m: None)
    evened = [L.even(p.rgb, p.matte)[0] for p in st["pictures"]] if st.get("even_light", True) else None
    r = LK.compare(sub, st["pictures"], sub.textures_rgb(), evened)
    log(LK.summary(r))
    return r


def look_main(argv=None) -> int:
    """`look`: a model's look against the pictures of a fit state (written by make --state)."""
    ap = argparse.ArgumentParser(prog="h9bmpgen look", description="A model, with its own textures, compared with the pictures a "
                                                                   "make --state file holds (each at its fit).")
    ap.add_argument("--model", required=True, help="the .mdl (the same shape as the one the state was made for)")
    ap.add_argument("--state", required=True, metavar="FILE", help="written by make --state")
    ap.add_argument("--report", default=None, metavar="FILE.json", help="write the numbers as JSON")
    ap.add_argument("--maps", default=None, metavar="FILE.npz", help="write the per texel counts (px_N, bad_N)")
    try:
        a = ap.parse_args(argv)
    except SystemExit as e:
        return 2 if e.code else 0
    for p in (a.model, a.state):
        if not os.path.isfile(p):
            print("no such file: %s" % p, file=sys.stderr)
            return 2
    try:
        from core import look as LK
        r = look(a.model, a.state, lambda m: print(m, flush=True))
        if a.report:
            _write_json(a.report, LK.public(r))
        if a.maps:
            LK.save_maps(r, a.maps)
    except Exception as e:  # noqa: BLE001
        if os.environ.get("H9BMPGEN_TRACE"):
            raise
        print("failed: %s" % e, file=sys.stderr)
        return 1
    return 0


def sheet_main(argv=None) -> int:
    """`sheet`: pictures of a character to its texture sheet (core/sheet.py)."""
    ap = argparse.ArgumentParser(prog="h9bmpgen sheet",
                                 description="Pictures of a character (AI made, any pose, a flat background) to its texture sheet.")
    ap.add_argument("pictures", nargs="+", help="one picture with one or more views of the character, or several pictures")
    ap.add_argument("--out", required=True)
    ap.add_argument("--name", default=None, help="the start of the file names (default: the first picture's name)")
    ap.add_argument("--size", type=int, default=512, help="the sheet's side: 64 to 1024 (a GoldSrc model takes 512 at most)")
    ap.add_argument("--views", default=None, help="the views left to right over all the pictures, e.g. front,left,back "
                                                 "(default: guessed from each figure's shape)")
    ap.add_argument("--masked", action="store_true", help="keep the empty part transparent (palette index 255, a { texture)")
    ap.add_argument("--dither", action="store_true")
    ap.add_argument("--no-check-pictures", action="store_true")
    ap.add_argument("--quiet", action="store_true")
    try:
        a = ap.parse_args(argv)
    except SystemExit as e:
        return 2 if e.code else 0
    for p in a.pictures:
        if not os.path.isfile(p):
            print("no such file: %s" % p, file=sys.stderr)
            return 2
    if a.size not in (64, 128, 256, 512, 1024):
        print("--size must be 64, 128, 256, 512 or 1024", file=sys.stderr)
        return 2
    views = [v.strip() for v in a.views.split(",")] if a.views else None
    say = (lambda m: None) if a.quiet else (lambda m: print(m, flush=True))
    from core import sheet as SH
    try:
        r = SH.run(a.pictures, a.out, a.name or os.path.splitext(os.path.basename(a.pictures[0]))[0], a.size, views, a.masked, a.dither,
                   not a.no_check_pictures, say)
    except Exception as e:  # noqa: BLE001
        if os.environ.get("H9BMPGEN_TRACE"):
            raise
        print("failed: %s" % e, file=sys.stderr)
        return 1
    print("saved %s (views: %s)" % (r["files"]["bmp"], ", ".join(r["labels"])))
    return 0

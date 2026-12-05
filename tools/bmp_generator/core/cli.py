"""The command line: the window's whole job without the window. CLI.txt is the manual.

    h9bmpgen.py sheet PIC [PIC ...] --out DIR [--name NAME] [--size 512] [--views front,left,back] [--masked] [--dither]
                     the main job: pictures of a character (AI made, any pose, a flat background) to its texture sheet
                     (core/sheet.py): NAME_sheet.bmp, .png, .json
    h9bmpgen.py make --model M --front A.png [--back B.png] [--left L.png] [--right R.png] [--angle DEG=PIC] --out DIR
                     [--size 512] [--fill auto|own|surface|mirror] [--no-even-light] [--no-bend] [--pose auto|rest|seq:N:F]
                     [--facing auto|-y|+x|+y|-x] [--no-mdl-copy] [--no-check-pictures] [--dither] [--name NAME]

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


def match_pose(model: str, first, facing: str, size: int, texture, log=print) -> str:
    """The pose of an .mdl whose outline is most like the first picture's: the rest pose and frame 0 of the first sequence and of
    up to MATCH_MOST sequences whose names say they stand (idle, stand, aim ...), each fitted (scale, offset and roll, no bend)
    to the picture's matte. A picture made by an image generator stands any way it likes; the model is posed to meet it."""
    from core import fit as F
    from core import matte as MT
    from core import model as MD
    from core.mdl_read import Mdl
    path, side = first
    if isinstance(path, tuple):
        _, rgb, alpha = path
    else:
        rgb, alpha = load_picture(path)
    m, _ = MT.make(rgb, alpha, log=lambda x: None)
    angle = F.side_angle(side)
    mdl = Mdl.load(model)
    seqs = [0] + [i for i, q in enumerate(mdl.sequences) if i and MATCH_WORDS.search(q["label"]) and not q["seqgroup"]][:MATCH_MOST]
    cands = ["rest"] + ["seq:%d:0" % i for i in seqs]
    best = None
    for c in cands:
        try:
            sub = MD.load(model, pose=c, facing=facing, size=size, picture=texture, log=lambda x: None)
            f = F.fit_rigid(sub.preview[0], m, angle, None, lambda x: None)
        except Exception as e:  # noqa: BLE001
            log("  pose %s: not usable (%s)" % (c, e))
            continue
        label = "rest" if c == "rest" else mdl.sequences[int(c.split(":")[1])]["label"]
        log("  pose %-28s overlap %.3f" % (label, f.iou_rigid))
        if best is None or f.iou_rigid > best[0]:
            best = (f.iou_rigid, c, label)
    if best is None:
        return "auto"
    log("pose: %s, the most like the picture (overlap %.3f)" % (best[2], best[0]))
    return best[1]


def make(model: str, pics: list, out: str | None, size: int = 512, fill: str = "auto", even_light: bool = True, bend: bool = True,
         pose: str = "match", facing: str = "auto", mdl_copy: bool = True, check_pictures: bool = True, dither: bool = False,
         name: str | None = None, texture: str | None = None, log=print, sub=None):
    """pics: [(path, side)]. Returns a dict with the subject, the pictures, the result and the paths written."""
    from core import fit as F
    from core import generate as G
    from core import matte as MT
    from core import model as MD
    from core import output as O

    t0 = time.time()
    if sub is None and pose == "match":
        pose = match_pose(model, pics[0], facing, size, texture, log) if model.lower().endswith(".mdl") and pics else "auto"
    if sub is None:
        sub = MD.load(model, pose=pose, facing=facing, size=size, picture=texture, log=log)
    log("model: %s, %d triangles, %d texture%s, pose %s" % (os.path.basename(model), sub.tri_count, len(sub.slots),
                                                           "" if len(sub.slots) == 1 else "s", sub.pose))
    for n in sub.notes:
        log("  " + n)
    log("matting: " + MT.model_status())
    pictures = []
    for path, side in pics:
        if isinstance(path, tuple):          # a view of a sheet: (label, rgb, alpha), already cut out
            label, rgb, alpha = path
            path = label
        else:
            rgb, alpha = load_picture(path)
        m, how = MT.make(rgb, alpha, log=log)
        angle = F.side_angle(side)
        f = F.auto_fit(sub.preview[0], m, angle, bend=bend, log=log)
        log("%s (%s): matte %s, %.0f%% of the picture; fit %.3f px/unit, roll %.1f, overlap %.3f -> %.3f with the bend%s"
            % (os.path.basename(path), F.side_name(angle), how, 100.0 * float((m > 0.5).mean()), f.s, f.theta, f.iou_rigid, f.iou,
               ", largest bend %.1f px" % f.max_bend(sub.preview[0].reshape(-1, 3)) if f.tps is not None else ""))
        for n in f.notes:
            log("  " + n)
        pictures.append(G.Picture(os.path.basename(path), rgb, m, f))
    res = G.run(sub, pictures, G.Options(fill=fill, even_light=even_light), log)
    written = []
    if out:
        check = list(zip(pictures, res.evened)) if check_pictures else None
        written = O.save(sub, res, out, name, inputs=[p for p, _ in pics if isinstance(p, str)] + ([texture] if texture else []), mdl_copy=mdl_copy,
                         dither=dither, check=check, log=log)
    log("done in %.1f s" % (time.time() - t0))
    return {"subject": sub, "pictures": pictures, "result": res, "written": written}


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(prog="h9bmpgen make", description="Make a model's texture from pictures of the character.")
    ap.add_argument("--model", required=True, help=".mdl, .glb, .gltf, .obj or .fbx")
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
    ap.add_argument("--fill", default="auto", choices=["auto", "own", "surface", "mirror"])
    ap.add_argument("--no-even-light", action="store_true")
    ap.add_argument("--no-bend", action="store_true", help="fit with scale, offset and roll only")
    ap.add_argument("--pose", default="match", help="an .mdl's pose: match (the most like the first picture), auto, rest or seq:N:FRAME")
    ap.add_argument("--facing", default="auto", choices=["auto", "-y", "+x", "+y", "-x"],
                    help="the direction the character faces in the file")
    ap.add_argument("--no-mdl-copy", action="store_true")
    ap.add_argument("--no-check-pictures", action="store_true")
    ap.add_argument("--dither", action="store_true")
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
    if not pics:
        print("give at least one picture (--front, --back, --left, --right, --angle or --sheet)", file=sys.stderr)
        return 2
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
                 not a.no_check_pictures, a.dither, a.name, a.texture, say)
    except Exception as e:  # noqa: BLE001
        if os.environ.get("H9BMPGEN_TRACE"):
            raise
        print("failed: %s" % e, file=sys.stderr)
        return 1
    print("saved %d files to %s" % (len(r["written"]), a.out))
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

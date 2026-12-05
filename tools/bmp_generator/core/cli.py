"""The command line: the window's whole job without the window. CLI.txt is the manual.

    h9bmpgen.py make --model M --front A.png [--back B.png] [--left L.png] [--right R.png] [--angle DEG=PIC] --out DIR
                     [--size 512] [--fill auto|own|surface|mirror] [--no-even-light] [--no-bend] [--pose auto|rest|seq:N:F]
                     [--facing auto|-y|+x|+y|-x] [--no-mdl-copy] [--no-check-pictures] [--dither] [--name NAME]

Exit code 0: it worked; 1: the job failed; 2: the command line was wrong.
ASCII only.
"""
from __future__ import annotations

import argparse
import os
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


def make(model: str, pics: list, out: str | None, size: int = 512, fill: str = "auto", even_light: bool = True, bend: bool = True,
         pose: str = "auto", facing: str = "auto", mdl_copy: bool = True, check_pictures: bool = True, dither: bool = False,
         name: str | None = None, texture: str | None = None, log=print, sub=None):
    """pics: [(path, side)]. Returns a dict with the subject, the pictures, the result and the paths written."""
    from core import fit as F
    from core import generate as G
    from core import matte as MT
    from core import model as MD
    from core import output as O

    t0 = time.time()
    if sub is None:
        sub = MD.load(model, pose=pose, facing=facing, size=size, picture=texture, log=log)
    log("model: %s, %d triangles, %d texture%s, pose %s" % (os.path.basename(model), sub.tri_count, len(sub.slots),
                                                           "" if len(sub.slots) == 1 else "s", sub.pose))
    for n in sub.notes:
        log("  " + n)
    log("matting: " + MT.model_status())
    pictures = []
    for path, side in pics:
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
        written = O.save(sub, res, out, name, inputs=[p for p, _ in pics] + ([texture] if texture else []), mdl_copy=mdl_copy,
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
    ap.add_argument("--out", required=True)
    ap.add_argument("--name", default=None, help="the start of the output file names (default: the model's name)")
    ap.add_argument("--size", type=int, default=512, help="picture size for a mesh (16 to 1024; an .mdl keeps its own sizes)")
    ap.add_argument("--texture", default=None, help="a mesh's own picture when it is not found inside or beside the file")
    ap.add_argument("--fill", default="auto", choices=["auto", "own", "surface", "mirror"])
    ap.add_argument("--no-even-light", action="store_true")
    ap.add_argument("--no-bend", action="store_true", help="fit with scale, offset and roll only")
    ap.add_argument("--pose", default="auto", help="an .mdl's pose: auto, rest or seq:N:FRAME")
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
    if not pics:
        print("give at least one picture (--front, --back, --left, --right or --angle)", file=sys.stderr)
        return 2
    for p in [a.model] + [p for p, _ in pics]:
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

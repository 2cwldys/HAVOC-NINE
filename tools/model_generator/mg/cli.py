"""The command line. CLI.txt is the manual.

    h9modelgen.py make PICTURE [PICTURE ...] --out DIR [--name NAME] [--views front,front-right,right,back,back-right]
                  [--shape carve|triposr|blender|auto] [--weights makehuman|auto] [--from-blend NAME.blend] [--blender EXE]
                  [--triangles 2000] [--size 512] [--voxels 160] [--donor X.mdl] [--game TS_DIR] [--pose match]
                  [--no-mdl] [--no-mend] [--loop-steps N] [--loop-minutes M] [--no-repair] [--no-even-light] [--fill mirror|surface] [--dither] [--no-check-pictures] [--no-preview] [--quiet]

Exit code 0: it worked (and SMAK's check passed); 1: the job failed or the check failed; 2: the command line was wrong.
ASCII only.
"""
from __future__ import annotations

import argparse
import os
import sys


def parser() -> argparse.ArgumentParser:
    ap = argparse.ArgumentParser(prog="h9modelgen make",
                                 description="AI pictures of a character (several sides, a flat backdrop) to a playermodel .mdl.")
    ap.add_argument("pictures", nargs="+", help="pictures (png, jpg, webp, bmp), one with several views or several; or a NAME_sheet.json")
    ap.add_argument("--out", required=True, help="where the files go (made when missing)")
    ap.add_argument("--name", default=None, help="the model's name: letters, digits, - and _ (default: the first picture's name)")
    ap.add_argument("--views", default=None, help="each figure's side in reading order: front, front-left, left, back-left, back, "
                                                 "back-right, right, front-right, degrees, or skip (default: guessed)")
    ap.add_argument("--triangles", type=int, default=2000, help="the triangle budget (default 2000; at most 4000)")
    ap.add_argument("--size", type=int, default=512, choices=(128, 256, 512), help="the texture's side (default 512)")
    ap.add_argument("--voxels", type=int, default=160, help="the carving's height in voxels (40 to 400, default 160)")
    ap.add_argument("--height", type=float, default=72.0, help="the .obj's height in units (default 72); the .mdl takes the skeleton's")
    ap.add_argument("--donor", default=None, metavar="X.mdl",
                    help="take the skeleton and every animation from this playermodel instead of The Specialists' own player.mdl")
    ap.add_argument("--game", default=None, metavar="TS_DIR", help="the game's ts folder: its models\\player.mdl is the default skeleton")
    ap.add_argument("--pose", default="match", help="the skeleton's pose the mesh is bound in: match (default), rest, seq:N or an "
                                                   "animation's name")
    ap.add_argument("--no-mdl", action="store_true", help="make only the mesh and its texture (.obj, .png, .bmp), no .mdl")
    ap.add_argument("--no-even-light", action="store_true", help="keep the pictures' own light and shade")
    ap.add_argument("--fill", default="mirror", choices=("surface", "mirror"),
                    help="what no picture sees: mirror (from the other side where it was seen, the rest spread; default) or surface")
    ap.add_argument("--shape", default="carve", choices=("carve", "triposr", "blender", "auto"),
                    help="the body: carve (default: from the outlines), triposr (TripoSR's guess from the front picture, cut to "
                         "every view's outline; optional, setup installs it), blender (MakeHuman's base body fitted to the "
                         "pictures, bound with Blender's automatic weights and cut down in Blender; needs Blender and setup "
                         "--with-blender), auto (triposr when it is installed)")
    ap.add_argument("--polish", type=float, default=0.0, metavar="MINUTES",
                    help="after the self-repair and the sweep, keep mending the bones for this many minutes (default 0: off): a "
                         "local search over every animation, numpy only, no network, nothing downloaded (README.txt POLISH)")
    ap.add_argument("--focus", default="", metavar="WORDS",
                    help="with the sweep and --polish: sequences whose name has one of these words (comma separated: walk,run,"
                         "crouch) are sampled six times as densely and always judged")
    ap.add_argument("--blend", dest="blend", action="store_true", default=None,
                    help="write NAME.blend (the made mesh with the skeleton as an armature and one vertex group a bone, for hand "
                         "fixes in Blender: h9modelgen finish NAME.blend takes it back). The default: written when Blender is "
                         "found (the model folder, BLENDER_PATH, an install), skipped with a note when not")
    ap.add_argument("--no-blend", dest="blend", action="store_false", help="no NAME.blend")
    ap.add_argument("--weights", default="makehuman", choices=("makehuman", "auto"),
                    help="with --shape blender, how the body is bound: makehuman (default: MakeHuman's own weights gathered "
                         "onto the skeleton's bones) or auto (Blender's automatic weights)")
    ap.add_argument("--from-blend", default=None, metavar="NAME.blend",
                    help="take the mesh and its weights from this .blend (one a --shape blender make wrote, fixed by hand); "
                         "give the same pictures, --out and --name as that make (h9modelgen finish does this)")
    ap.add_argument("--blender", default=None, metavar="BLENDER_EXE",
                    help="Blender's program for --shape blender (default: BLENDER_PATH, else the usual install folders)")
    ap.add_argument("--device", default="auto", choices=("auto", "gpu", "cpu"),
                    help="where TripoSR runs: auto (default: the graphics card, at most half of its memory, when the CUDA build "
                         "of torch finds one; else, or when that fails, the processor), gpu, cpu")
    ap.add_argument("--parts", default=None, metavar="DIR",
                    help="corrected part maps (NAME_parts_<view>.png, as a make writes them, painted over by hand) to use in "
                         "place of the automatic ones; views without a file keep the automatic map")
    ap.add_argument("--no-parts", action="store_true", help="no part outlines (the arms are not parted along them)")
    ap.add_argument("--no-compare", action="store_true", help="with TripoSR, do not make the carving-only model beside it")
    ap.add_argument("--no-shaping", action="store_true", help="no shaping of the carved body (mirror trim, rounded cross-sections)")
    ap.add_argument("--no-mend", action="store_true", help="no mend in Blender after the self-repair (rings of points cut where the "
                                                            "joints bend; done by itself when Blender is found, kept only when better)")
    ap.add_argument("--loop-steps", type=int, default=None, metavar="N", help="the repair loop: at most this many steps (default 40; 0: no loop). "
                    "What is broken is mended place by place, each step kept only when better, until nothing is over the limits")
    ap.add_argument("--loop-minutes", type=float, default=None, metavar="M", help="... and at most this many minutes (default 3)")
    ap.add_argument("--no-repair", action="store_true", help="no self-repair of the mesh, the rig and the texture (on by default)")
    ap.add_argument("--dither", action="store_true", help="dither the 256 colour texture")
    ap.add_argument("--no-check-pictures", action="store_true", help="do not write NAME_check")
    ap.add_argument("--no-preview", action="store_true", help="do not write NAME_preview.png")
    ap.add_argument("--quiet", action="store_true", help="print only the last lines")
    return ap


def main(argv=None) -> int:
    ap = parser()
    try:
        a = ap.parse_args(argv)
    except SystemExit as e:
        return 2 if e.code else 0
    for p in a.pictures + ([a.donor] if a.donor else []) + ([a.from_blend] if a.from_blend else []):
        if not os.path.isfile(p):
            print("no such file: %s" % p, file=sys.stderr)
            return 2
    if not 200 <= a.triangles <= 4000:
        print("--triangles must be 200 to 4000", file=sys.stderr)
        return 2
    if not 40 <= a.voxels <= 400:
        print("--voxels must be 40 to 400", file=sys.stderr)
        return 2
    views = [v.strip() for v in a.views.split(",")] if a.views else None
    say = (lambda m: None) if a.quiet else (lambda m: print(m, flush=True))
    from mg import pipeline as PL
    try:
        r = PL.make(a.pictures, a.out, a.name, views, a.triangles, a.size, a.voxels, a.height, a.donor, a.game, a.pose,
                    not a.no_mdl, not a.no_even_light, a.fill, not a.no_check_pictures, a.dither, not a.no_preview, say,
                    repair=not a.no_repair, shaping=not a.no_shaping, shape=a.shape, compare=not a.no_compare, device=a.device,
                    part_outlines=not a.no_parts, parts_dir=a.parts, blender=a.blender,
                    weights=a.weights, from_blend=a.from_blend,
                    export_blend=a.blend, polish=a.polish, focus=a.focus, mend=not a.no_mend, loop_steps=a.loop_steps,
                    loop_minutes=a.loop_minutes)
    except Exception as e:  # noqa: BLE001
        if os.environ.get("H9MODELGEN_TRACE"):
            raise
        print("failed: %s" % e, file=sys.stderr)
        return 1
    print("views: %s" % ", ".join(v.label for v in r["views"]))
    print("outlines against the pictures: %s" % ", ".join("%.3f" % o for o in r["overlap"]))
    if r.get("shape") == "blender":
        from mg import blbody as BB
        print("body: the base body fitted to the pictures, bound and cut down in Blender (%s)" % r["files"].get("blend"))
        print("blender body: %s" % BB.summary(r["blender"].scores))
    else:
        print("body: %s" % ("TripoSR's guess cut to the outlines (TripoSR ran on the %s, %.0f s)"
                            % ("graphics card" if r["triposr"]["device"] == "gpu" else "processor", r["triposr"]["seconds"])
                            if r.get("shape") == "triposr" else "the carving"))
    if r.get("compare"):
        from mg import shape as SH
        print("compare: carving only      %s" % SH.summary(r["compare"]["carving_only"]))
        print("compare: TripoSR + carving %s" % SH.summary(r["compare"]["triposr"]))
    if r.get("repair"):
        from mg import repair as RP
        print("self-repair: before %s" % RP.line(r["repair"]["before"]))
        print("self-repair: after  %s" % RP.line(r["repair"]["after"]))
        print("self-repair kept: %s" % (", ".join(n for n, k, _ in r["repair"]["tried"] if k) or "nothing"))
    md = r.get("mend")
    if md:
        g = md.get("rings") or {}
        print("mend in Blender: %s" % ("%s: deformation over every animation %.3f -> %.3f" % (g["plan"], g["before"], g["after"]) if md["kept"]
                                       else "nothing kept (%s)" % (md.get("why") or "no plan was better")))
    if r.get("loop"):
        from mg import heal as HL
        lp = r["loop"]
        print("\n".join(HL.words(lp)) if not lp.get("failed") else "STILL UNKNOWN whether anything is broken: the repair loop failed (%s)" % lp["failed"])
    from mg import checks as CK
    for l in CK.matte_lines(r["views"]):
        print(l)
    print(CK.backdrop_line(r))
    if r.get("guessed"):
        print(r["guessed"])
    print(CK.summary(r.get("checks") or []))
    for k, v in r["files"].items():
        if k not in ("mtl", "check"):
            print("%-20s %s" % (k, v))
    if r["smak"] is not None and not r["smak"]["ok"]:
        print("SMAK's check FAILED: %s" % "; ".join(r["smak"]["errors"]), file=sys.stderr)
        return 1
    return 0

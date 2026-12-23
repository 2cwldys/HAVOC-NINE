"""H9 Model Generator -- AI pictures of a character in, a GoldSrc / The Specialists playermodel (.mdl) out.

    py -3 h9modelgen.py make PICTURE ... --out DIR [options]     the whole job (CLI.txt)
    py -3 h9modelgen.py repair NAME.mdl [--steps N --minutes M]   the repair loop on a made model again (--undo: the files before it; --agent; --json)
    py -3 h9modelgen.py test NAME.mdl                             SMAK's test of a finished model, nothing changed (--json)
    py -3 h9modelgen.py finish NAME.blend                         a made model's .blend, fixed by hand, made into the model again
    py -3 h9modelgen.py finish NAME.blend PICTURE ... --out DIR   the same for a --shape blender make
    py -3 h9modelgen.py mcp [--work DIR] [--game TS_DIR]          the MCP server (stdio) for an AI client
    py -3 h9modelgen.py parts PICTURE ... --out DIR [--views ...]  only the part outlines, to correct before a make
    py -3 h9modelgen.py window                                    the window (also: no arguments at all)
    py -3 h9modelgen.py --check                                   say what was found and exit
    py -3 h9modelgen.py --fetch-triposr                           download TripoSR's files (optional; setup does it)
    py -3 h9modelgen.py --fetch-base                              download MakeHuman's base body (for --shape blender)
    py -3 h9modelgen.py --fetch-blender                           download a portable Blender into model\\blender
    py -3 h9modelgen.py --fetch-agent                             download the optional AI helper into model\\agent (asks first; --remove-agent)
    py -3 h9modelgen.py --selftest [--work DIR] [--keep] [--shape blender] [--only synthetic]   render known models from five sides, make them again, compare

numpy and Pillow do the work; the H9 BMP Generator (tools\\bmp_generator) is imported for the cut-out and the painting, and SMAK
(run with Node) writes the .mdl. Written for Python 3.10 or newer. ASCII only.
"""
from __future__ import annotations

import os
import sys
from pathlib import Path

for _v in ("OPENBLAS_NUM_THREADS", "OMP_NUM_THREADS", "MKL_NUM_THREADS"):
    os.environ.setdefault(_v, "4")

HERE = Path(getattr(sys, "_MEIPASS", Path(__file__).resolve().parent))
if str(HERE) not in sys.path:
    sys.path.insert(0, str(HERE))


def check(say=print) -> int:
    bad = 0
    try:
        import numpy
        import PIL
        say("numpy        : " + numpy.__version__)
        say("Pillow       : " + PIL.__version__)
    except ImportError as e:
        say("imaging      : MISSING (%s)" % e)
        return 1
    from mg import paths
    try:
        say("bmp generator: %s" % paths.bmpgen())
    except RuntimeError as e:
        say("bmp generator: MISSING (%s)" % e)
        bad += 1
    say("node         : %s" % (paths.node() or "MISSING (only --no-mdl works without it)"))
    say("SMAK         : %s" % (paths.smak() or "MISSING (only --no-mdl works without it)"))
    sk = paths.default_skeleton(None)
    say("skeleton     : %s" % (sk or "not found here (give --game TS_DIR or --donor X.mdl)"))
    from mg import triposr
    say("TripoSR      : %s" % triposr.status())
    from mg import pose
    say("pose model   : %s" % pose.status())
    from mg import blender, basemesh
    say("Blender      : %s" % blender.status())
    say("base body    : %s" % basemesh.status())
    from mg import toolkit
    say("toolkit      : %s" % toolkit.status())
    from mg import agent
    say("helper       : %s" % (agent.status() or "the small AI model is there (used only with --agent)"))
    return 1 if bad else 0


def main() -> int:
    from mg import paths
    paths.gentle()
    argv = sys.argv[1:]
    if not argv:
        from mgui import window
        return window.run()
    if argv and argv[0] == "make":
        from mg import cli
        return cli.main(argv[1:])
    if argv and argv[0] == "finish":
        # h9modelgen finish NAME.blend PICTURE [PICTURE ...] --out DIR [make's options]: the .blend fixed by hand, made again
        if len(argv) == 2 and argv[1].lower().endswith(".blend"):
            from mg import touch
            try:
                r = touch.take(argv[1])
            except Exception as e:  # noqa: BLE001
                print("failed: %s" % e, file=sys.stderr)
                return 1
            print(r["said"])
            for k, v in r["before"].items():
                print("%-26s %s -> %s" % (k, v, r["after"].get(k)))
            print("before and after: %s" % r["picture"])
            return 0
        if len(argv) < 2 or not argv[1].lower().endswith(".blend"):
            print("usage: h9modelgen finish NAME.blend   (a carved model's, where the make wrote it)\n"
                  "       h9modelgen finish NAME.blend PICTURE [PICTURE ...] --out DIR [--name NAME] [make's options]",
                  file=sys.stderr)
            return 2
        from mg import cli
        return cli.main(argv[2:] + ["--from-blend", argv[1], "--shape", "blender"])
    if argv and argv[0] in ("repair", "test"):
        from mg import cli
        return cli.on_model(argv[0], argv[1:])
    if argv and argv[0] == "parts":
        import argparse as _ap
        p = _ap.ArgumentParser(prog="h9modelgen parts", description="only the part outlines, to correct by hand before a make")
        p.add_argument("pictures", nargs="+")
        p.add_argument("--out", required=True)
        p.add_argument("--name", default=None)
        p.add_argument("--views", default=None)
        p.add_argument("--game", default=None)
        p.add_argument("--donor", default=None)
        a = p.parse_args(argv[1:])
        from mg import pipeline as PL
        try:
            PL.outlines_only(a.pictures, a.out, a.name, [v.strip() for v in a.views.split(",")] if a.views else None, a.game,
                             a.donor, log=print)
        except Exception as e:  # noqa: BLE001
            print("failed: %s" % e, file=sys.stderr)
            return 1
        return 0
    if argv and argv[0] == "window":
        from mgui import window
        return window.run()
    if argv and argv[0] == "mcp":
        from mg import mcp
        return mcp.main(argv[1:])
    import argparse
    ap = argparse.ArgumentParser(description="H9 Model Generator", epilog="h9modelgen.py make --help: the whole job")
    ap.add_argument("--check", action="store_true", help="report what is present and exit")
    ap.add_argument("--selftest", action="store_true", help="make known models again from rendered pictures, compare, exit")
    ap.add_argument("--work", default=None, help="with --selftest, the folder for its files (kept)")
    ap.add_argument("--keep", action="store_true", help="with --selftest, keep its files")
    ap.add_argument("--shape", default="carve", choices=("carve", "blender"), help="with --selftest, the body its makes use")
    ap.add_argument("--game", default=None, help="with --selftest, the game's ts folder (for its models\\player.mdl)")
    ap.add_argument("--only", default=None, choices=("synthetic", "skeletonmodel"), help="with --selftest, one of its two makes (half the time)")
    ap.add_argument("--fetch-triposr", action="store_true",
                    help="download TripoSR's code, weights and configs into model\\triposr (setup does this), check them, exit")
    ap.add_argument("--fetch-pose", action="store_true",
                    help="download the pose model (BlazePose) into model\\pose (setup does this), check it, exit")
    ap.add_argument("--fetch-base", action="store_true",
                    help="download MakeHuman's base body (CC0) into model\\base for --shape blender (setup --with-blender does "
                         "this), check it, exit")
    ap.add_argument("--fetch-blender", action="store_true",
                    help="download the portable Blender (pinned, hash checked) into model\\blender (setup --with-blender "
                         "does this), exit")
    ap.add_argument("--fetch-agent", action="store_true",
                    help="download the optional helper (a small AI model and its runner, about 6.2 GB, pinned, hash checked) into model\\agent: says the "
                         "size and asks first (setup --with-agent does this), exit")
    ap.add_argument("--yes", action="store_true", help="with --fetch-agent: do not ask")
    ap.add_argument("--remove-agent", action="store_true", help="delete what --fetch-agent brought, exit")
    args = ap.parse_args(argv)
    if args.fetch_agent or args.remove_agent:
        from mg import agent
        try:
            return 0 if (agent.remove() if args.remove_agent else agent.fetch(yes=args.yes)) else 1
        except Exception as e:  # noqa: BLE001
            print("fetch failed: %s" % e)
            return 1
    if args.fetch_blender:
        from mg import blender
        try:
            return 0 if blender.fetch() else 1
        except Exception as e:  # noqa: BLE001
            print("fetch failed: %s" % e)
            return 1
    if args.fetch_base:
        from mg import basemesh
        try:
            return 0 if basemesh.fetch() else 1
        except Exception as e:  # noqa: BLE001
            print("fetch failed: %s" % e)
            return 1
    if args.fetch_pose:
        from mg import pose
        try:
            return 0 if pose.fetch_files() else 1
        except Exception as e:  # noqa: BLE001
            print("fetch failed: %s" % e)
            return 1
    if args.check:
        return check()
    if args.fetch_triposr:
        from mg import triposr
        try:
            return 0 if triposr.fetch_files() else 1
        except Exception as e:  # noqa: BLE001
            print("fetch failed: %s" % e)
            return 1
    if args.selftest:
        from mg import selftest
        try:
            return 0 if selftest.run(print, work=args.work, keep=args.keep, game=args.game, shape=args.shape, only=args.only) else 1
        except Exception:  # noqa: BLE001
            import traceback
            traceback.print_exc()
            return 1
    ap.print_help()
    return 0


if __name__ == "__main__":
    sys.exit(main())

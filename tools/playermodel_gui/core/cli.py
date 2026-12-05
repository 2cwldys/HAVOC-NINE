"""The command line: the same pipeline as the window, for scripts and for machines with no display.

    h9pm make <model.glb|.obj|.fbx> --name NAME --out DIR [options]
    h9pm check <file.mdl> [--donor DONOR.mdl]
    h9pm sweep <file.mdl> [--preset quick|thorough|everything]
    h9pm info  <file.mdl>
    h9pm selftest | licenses | version

Exit code 0 means it worked and every check passed, 1 means a check failed or the job failed, 2 means the command line was wrong.
CLI.txt is the manual.
ASCII only.
"""
from __future__ import annotations

import argparse
import os
import sys
import time
from pathlib import Path

HERE = Path(getattr(sys, "_MEIPASS", Path(__file__).resolve().parent.parent))
VERSION = "0.1"


def _donor(path, a=None, say=print):
    from core import build as B
    if path:
        d = B.load_donor(path)
    else:
        p = HERE / "model" / "gordon.mdl"
        if not p.is_file():
            raise SystemExit("no bundled donor at %s; give one with --donor" % p)
        d = B.load_donor(str(p))
    if a is not None and getattr(a, "stance", None):
        from core import stance as ST
        d = ST.borrow(d, a.stance, ST.parse_which(a.stance_seqs), a.stance_scope, say)
    return d


def _say(quiet):
    return (lambda m: None) if quiet else (lambda m: print(m, flush=True))


def cmd_make(a) -> int:
    from core import build as B
    from core import export as X
    from core import skin as S
    from core import verify as V
    from core.mdl_read import Mdl

    say = _say(a.quiet)
    src = Path(a.model)
    if not src.is_file():
        print("no such file: %s" % src, file=sys.stderr)
        return 2
    name = a.name or src.stem
    if not name.replace("_", "").replace("-", "").isalnum():
        print("the name %r should be letters, digits, - and _ only" % name, file=sys.stderr)
        return 2
    donor = _donor(a.donor, a, say)
    params = {}
    for kv in a.set or []:
        if "=" not in kv:
            print("--set wants name=value, got %r" % kv, file=sys.stderr)
            return 2
        k, v = kv.split("=", 1)
        if k not in S.SkinParams.__dataclass_fields__:
            print("unknown fit value %r; known: %s" % (k, ", ".join(S.SkinParams.__dataclass_fields__)), file=sys.stderr)
            return 2
        params[k] = type(getattr(S.SkinParams(), k))(float(v))
    source = None
    if a.sheet or a.front or a.back or a.left or a.right or a.angle:
        from core import pictures as PI
        source = PI.source_from(a.sheet, a.front, a.back, a.left, a.right, a.angle)
        try:
            PI.source_args(source)
        except ValueError as e:
            print(str(e), file=sys.stderr)
            return 2
        if PI.bmpgen_command() is None:
            print("texture from pictures needs the H9 BMP Generator: set H9BMPGEN to its h9bmpgen.py or h9bmpgen.exe", file=sys.stderr)
            return 2
    opt = B.Options(name=name, target_tris=a.triangles, texture_size=a.picture, dither=a.dither, turn=a.turn,
                    scale_mul=a.scale, warp=not a.no_warp, params=params, auto_repair=not a.no_repair)
    t0 = time.time()
    # with pictures the mesh's own bake is only the start (and what no picture sees): its self-repair would be undone by the painting
    st = B.make(str(src), donor, B.Options(**{**opt.__dict__, "auto_repair": opt.auto_repair and source is None}), a.texture, say)
    say("made in %.1f s" % (time.time() - t0))
    if source is not None:
        import shutil
        import tempfile

        from core import pictures as PI
        work = tempfile.mkdtemp(prefix="h9pm-pictures-")
        try:
            t1 = time.time()
            PI.start(st, opt, source, work, say, repair=opt.auto_repair)
            say("painted from the pictures in %.1f s" % (time.time() - t1))
            if a.quiet:
                print(PI.summary(st.qa))
        finally:
            shutil.rmtree(work, ignore_errors=True)

    good = True
    for ok, msg in V.check_file(st.mdl_bytes, st.out_donor or st.donor or donor, len(st.mesh.tris)):
        good &= bool(ok)
        say(("ok    " if ok else "FAIL  ") + msg)
    rep = V.stretch_report(Mdl(st.mdl_bytes))
    say("stretch over %d poses: worst %.1f units, 99%% under %.1f" % (rep["poses"], rep["worst"], rep["p99"]))

    if a.no_save:
        return 0 if good else 1
    out = X.save_all(st, donor, Path(a.out), name, a.path_b, a.sources or a.path_b, say)
    print("saved: %s" % out)
    if a.path_b and (Path(out) / (name + "_studiomdl.mdl")).is_file():
        from core import verify as V2
        for ok, msg in V2.compare_builds(Mdl(st.mdl_bytes), Mdl.load(str(Path(out) / (name + "_studiomdl.mdl"))), donor):
            good &= bool(ok)
            say(("agree " if ok else "DIFFER ") + msg)
    if a.install:
        d = X.install(st, Path(a.install), name)
        print("installed: %s" % d)
    return 0 if good else 1


def cmd_check(a) -> int:
    from core import verify as V
    from core.mdl_read import Mdl
    donor = _donor(a.donor, a)
    data = Path(a.file).read_bytes()
    good = True
    for ok, msg in V.check_file(data, donor):
        good &= bool(ok)
        print(("ok    " if ok else "FAIL  ") + msg)
    m = Mdl(data)
    rep, rep_d = V.stretch_report(m), V.stretch_report(donor)
    print("stretch over %d poses: worst %.1f units, 99%% under %.1f  (the donor itself: worst %.1f, 99%% under %.1f)"
          % (rep["poses"], rep["worst"], rep["p99"], rep_d["worst"], rep_d["p99"]))
    for label, w, fr, bones in rep["top"][:5]:
        print("  worst: %-24s %.1f units at frame %d" % (label, w, fr))
    good &= rep["worst"] < rep_d["worst"]
    return 0 if good else 1


def cmd_sweep(a) -> int:
    from core import verify as V
    from core.mdl_read import Mdl
    m = Mdl.load(a.file)
    if a.preset == "quick":
        poses, angles, ppu = V.sample_poses(m, stride=16), (0, 60, 120, 180, 240, 300), 4.0
    elif a.preset == "thorough":
        poses, angles, ppu = V.sample_poses(m, stride=4), tuple(range(0, 360, 30)), 6.0
    else:
        poses = [(si, f) for si, s in enumerate(m.sequences) if s["seqgroup"] == 0 for f in range(max(1, s["numframes"]))]
        angles, ppu = tuple(range(0, 360, 20)), 10.0
    print("%d poses, %d sides, %g pixels a unit" % (len(poses), len(angles), ppu), flush=True)
    t0 = time.time()

    def prog(i, n):
        if i % 50 == 0 or i == n:
            print("  %d of %d poses, %d s" % (i, n, time.time() - t0), flush=True)

    r = V.hole_report(m, poses, angles, ppu, prog)
    seq, fr, ang = r["worst_pose"] if r["worst_pose"] else (0, 0, 0)
    print("%d see-through pixels in all; worst %d at %s frame %d from %d degrees" % (r["total"], r["worst"], m.sequences[seq]["label"], fr, ang))
    return 0


def cmd_info(a) -> int:
    from core.mdl_read import Mdl
    m = Mdl.load(a.file)
    g = m.geometry()
    print("file        :", a.file)
    print("bones       : %d   hitboxes %d   attachments %d   controllers %d" % (m.nbones, len(m.hitboxes), len(m.attachments), len(m.controllers)))
    print("sequences   : %d" % len(m.sequences))
    print("geometry    : %d triangles, %d vertices, %d normals" % (g.triangle_count(), len(g.verts), len(g.norms)))
    for t in m.textures:
        print("texture     : %s %dx%d" % (t.name, t.width, t.height))
    if a.sequences:
        for i, s in enumerate(m.sequences):
            print("  %3d %-28s %3d frames %5.1f fps%s" % (i, s["label"], s["numframes"], s["fps"], " loop" if s["flags"] & 1 else ""))
    return 0


def build_parser() -> argparse.ArgumentParser:
    ap = argparse.ArgumentParser(prog="h9pm", description="H9 Playermodel Maker, command line. See CLI.txt.")
    sub = ap.add_subparsers(dest="cmd", required=True)

    m = sub.add_parser("make", help="a Meshy model in, a playermodel out")
    m.add_argument("model", help=".glb, .gltf, .obj or .fbx")
    m.add_argument("--texture", help="the base colour picture, when it is not inside the model or beside the .obj")
    m.add_argument("--name", help="model name (default: the file name)")
    m.add_argument("--out", default=".", help="folder to write <name>/ into (default: here)")
    m.add_argument("--donor", help="a donor .mdl (default: the built in Action Gordon)")
    m.add_argument("--triangles", type=int, default=3600, help="triangle budget (default 3600)")
    m.add_argument("--picture", type=int, default=512, help="picture size, 16 to 512 (default 512)")
    m.add_argument("--dither", action="store_true", help="dither the 256 colour picture")
    m.add_argument("--turn", type=int, choices=(0, 1, 2, 3), default=None, help="quarter turns about the vertical axis (default: detect)")
    m.add_argument("--scale", type=float, default=1.0, help="multiply the fitted size (default 1)")
    m.add_argument("--no-warp", action="store_true", help="do not stretch the model to the donor's joint heights")
    m.add_argument("--set", action="append", metavar="NAME=VALUE", help="a fit value, e.g. --set z_apex=58.6 (repeatable)")
    m.add_argument("--stance", metavar="PLAYER.mdl", help="use the standing animation (or other sequences) of this playermodel, e.g. RepuHeavy.mdl")
    m.add_argument("--stance-scope", choices=("body", "arms"), default="body",
                    help="body: every shared bone, the sequence takes the source's timing (default); arms: only shoulders, arms and hands")
    m.add_argument("--stance-seqs", default="idle", help="which sequences: idle (default), all, or names or numbers separated by commas")
    m.add_argument("--path-b", action="store_true", help="also build it with studiomdl and compare the two")
    m.add_argument("--sources", action="store_true", help="keep the SMD and QC sources")
    m.add_argument("--install", metavar="GAME_TS_DIR", help="also copy into <dir>/models/player/<name>/")
    m.add_argument("--sheet", action="append", metavar="NAME_sheet.json",
                   help="texture from pictures: paint the picture from the views of a sheet made by h9bmpgen sheet (repeatable)")
    m.add_argument("--front", action="append", metavar="PIC", help="texture from pictures: a picture of the front (repeatable)")
    m.add_argument("--back", action="append", metavar="PIC", help="texture from pictures: a picture of the back")
    m.add_argument("--left", action="append", metavar="PIC", help="texture from pictures: his left side (his nose to the picture's left)")
    m.add_argument("--right", action="append", metavar="PIC", help="texture from pictures: his right side")
    m.add_argument("--angle", action="append", metavar="DEG=PIC",
                   help="texture from pictures: any other side, degrees around him (0 front, 90 his left, 180 back, 270 his right)")
    m.add_argument("--no-repair", action="store_true", help="no look check and self-repair after making (nor of the fit to the pictures)")
    m.add_argument("--no-save", action="store_true", help="make and check, write nothing")
    m.add_argument("--quiet", action="store_true")
    m.set_defaults(fn=cmd_make)

    c = sub.add_parser("check", help="check a finished playermodel against its donor")
    c.add_argument("file")
    c.add_argument("--donor")
    c.add_argument("--stance", metavar="PLAYER.mdl", help="use the standing animation (or other sequences) of this playermodel, e.g. RepuHeavy.mdl")
    c.add_argument("--stance-scope", choices=("body", "arms"), default="body",
                    help="body: every shared bone, the sequence takes the source's timing (default); arms: only shoulders, arms and hands")
    c.add_argument("--stance-seqs", default="idle", help="which sequences: idle (default), all, or names or numbers separated by commas")
    c.set_defaults(fn=cmd_check)

    s = sub.add_parser("sweep", help="count see-through pixels over many poses and sides")
    s.add_argument("file")
    s.add_argument("--preset", choices=("quick", "thorough", "everything"), default="quick")
    s.set_defaults(fn=cmd_sweep)

    i = sub.add_parser("info", help="what is in a .mdl")
    i.add_argument("file")
    i.add_argument("--sequences", action="store_true", help="list the sequences")
    i.set_defaults(fn=cmd_info)

    for name, fn in (("selftest", None), ("licenses", None), ("version", None)):
        sub.add_parser(name)
    return ap


def main(argv=None) -> int:
    argv = sys.argv[1:] if argv is None else argv
    if argv and argv[0] == "mcp":
        from core.mcp import main as mcp_main
        return mcp_main(argv[1:])
    ap = build_parser()
    a = ap.parse_args(argv)
    if a.cmd == "version":
        print("H9 Playermodel Maker %s" % VERSION)
        return 0
    if a.cmd == "licenses":
        p = HERE / "THIRD_PARTY_LICENSES.txt"
        print(p.read_text(encoding="utf-8", errors="replace") if p.is_file() else "THIRD_PARTY_LICENSES.txt is missing")
        return 0 if p.is_file() else 1
    if a.cmd == "selftest":
        from core import selftest
        return 0 if selftest.run(print, window=False) else 1
    try:
        return a.fn(a)
    except SystemExit:
        raise
    except Exception as e:  # noqa: BLE001
        print("failed: %s" % e, file=sys.stderr)
        if os.environ.get("H9PM_TRACE"):
            raise
        return 1

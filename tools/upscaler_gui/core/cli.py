"""h9upscale on the command line: the window's work without the window. See CLI.txt.

    h9upscale.py info     PATH...                          what pictures, maps, WADs, lists and sky folders hold (no model needed)
    h9upscale.py upscale  PATH... --out DIR | --into-game TS   upscale and write
    h9upscale.py compare  PATH --out FILE.png              upscale one texture and write source | Lanczos | model side by side
    h9upscale.py mcp      [--model F] [--work DIR] [--game TS]   the MCP server for an AI client

The old flags still work: no arguments opens the window, --check and --selftest as before.
Exit status: 0 done, 1 something failed, 2 wrong use. ASCII only.
"""
from __future__ import annotations

import argparse
import sys
from pathlib import Path

COMMANDS = ("info", "upscale", "compare", "mcp")


def _say(quiet):
    return (lambda m: None) if quiet else (lambda m: print(m, file=sys.stderr, flush=True))


def _session(a, default_model):
    from core.session import Session
    return Session(a.model or default_model(), tile=a.tile, game=a.game, log=_say(getattr(a, "quiet", False)))


def _collect(S, a) -> bool:
    for d in a.sky or []:
        r = S.add_sky(d)
        print("sky: %d set(s) %s%s%s" % (len(r["sets"]), ", ".join(r["sets"]),
                                         "; incomplete: " + ", ".join(r["incomplete"]) if r["incomplete"] else "",
                                         "; unreadable or not square: " + ", ".join(r["unreadable_or_not_square"]) if r["unreadable_or_not_square"] else ""))
    r = S.add(a.paths, per_map=not a.common, recursive=a.recursive)
    print("%d texture(s) in the list (%d new, %d already there, %d skipped)" % (r["total"], r["added"], r["already_in_the_list"], r["skipped"]))
    for n in r["notes"]:
        print("  note: " + n)
    return bool(S.items)


def cmd_info(a, default_model) -> int:
    from core.session import Session
    S = Session(a.model or default_model(), game=a.game)
    for d in a.sky or []:
        r = S.add_sky(d)
        print("sky sets in %s: %s%s" % (d, ", ".join(r["sets"]) or "none", "   incomplete: " + ", ".join(r["incomplete"]) if r["incomplete"] else ""))
    r = S.add(a.paths, per_map=not a.common, recursive=a.recursive)
    for n in r["notes"]:
        print("note: " + n)
    rows = S.rows(a.match, limit=a.max or 100000)
    for x in rows:
        print("%4d  %-34s %-10s %s" % (x["id"], x["name"][:34], x["size"], (", ".join(x["goes_to"][:2]) if x["goes_to"] else x["source"])))
    print("%d texture(s)%s" % (len(S.items), "" if not S.skies else ", %d sky set(s)" % len(S.skies)))
    return 0


def cmd_upscale(a, default_model) -> int:
    if bool(a.out) == bool(a.into_game):
        print("give one of --out DIR or --into-game TS", file=sys.stderr)
        return 2
    S = _session(a, default_model)
    if not _collect(S, a):
        print("nothing to upscale", file=sys.stderr)
        return 1
    say = _say(a.quiet)

    def prog(i, n, name):
        say("  %d of %d  %s" % (i, n, name))

    r = S.upscale(a.match, a.fidelity, a.scale, a.max_drift, a.max, prog)
    for n in r["sky"]:
        print("sky " + n)
    print("upscaled %d of %d in %.1f s on %s" % (r["done"], r["of"], r["seconds"], r["provider"]))
    if r["most_changed"]:
        print("most changed: %(name)s, drift %(drift)s (Lanczos is about 2; above ~8 the model is inventing)" % r["most_changed"])
    if a.compare:
        Path(a.compare).mkdir(parents=True, exist_ok=True)
        for it in S.select(a.match, a.max):
            if it.out is not None and not it.sky:
                (Path(a.compare) / (it.base() + "_compare.png")).write_bytes(S.compare(it.id))
        print("before and after pictures in %s" % a.compare)
    w = S.save(a.match, a.out, a.into_game, a.format)
    print("wrote %d file(s) to %s" % (w["written"], w["to"]))
    if w["note"]:
        print(w["note"])
    return 0


def cmd_compare(a, default_model) -> int:
    S = _session(a, default_model)
    if not _collect(S, a):
        return 1
    S.upscale(a.match or [S.items[0].id], a.fidelity, a.scale, a.max_drift, 1 if not a.match else a.max)
    it = S.select(a.match or [S.items[0].id])[0]
    Path(a.out).parent.mkdir(parents=True, exist_ok=True)
    Path(a.out).write_bytes(S.compare(it.id, a.crop, a.x, a.y, a.zoom))
    print("wrote %s (%s, drift %.2f)" % (a.out, it.name, it.drift))
    return 0


def _common(p, up=True):
    p.add_argument("paths", nargs="*", help="pictures, folders of pictures, .bsp .res .wad .txt .lst")
    p.add_argument("--sky", action="append", metavar="DIR", help="a folder with skybox sets (rt bk lf ft up dn); may be repeated")
    p.add_argument("--game", metavar="TS", help="the mod folder (ts) the WADs are found in; found from a map when not given")
    p.add_argument("--common", action="store_true", help="a map's textures go to materials/common for every map, not materials/maps/<map>")
    p.add_argument("--recursive", "-r", action="store_true", help="folders: the pictures below them too")
    p.add_argument("--match", action="append", metavar="NAME", help="only these (id, name, glob like wall*, or a sky set); may be repeated")
    p.add_argument("--max", type=int, metavar="N", help="at most N textures")
    p.add_argument("--model", help="a different .onnx model")
    p.add_argument("--tile", type=int, default=256, help="how much goes to the card at once (128..512, default 256)")
    p.add_argument("--quiet", "-q", action="store_true")
    if up:
        p.add_argument("--fidelity", type=float, default=1.0, help="0..1: 1 = the model alone, lower keeps more of the original (default 1)")
        p.add_argument("--scale", type=int, default=4, choices=(2, 3, 4), help="size (default 4; 2 and 3 come down from the 4x result)")
        p.add_argument("--max-drift", type=float, default=6.5, help="sky faces: mix back toward Lanczos beyond this drift; 0 = off (default 6.5)")


def main(argv, default_model) -> int:
    ap = argparse.ArgumentParser(prog="h9upscale", description="H9 Upscaler, command line. See CLI.txt.")
    sub = ap.add_subparsers(dest="cmd", required=True)
    p = sub.add_parser("info", help="list what the files hold")
    _common(p, up=False)
    p = sub.add_parser("upscale", help="upscale and write")
    _common(p)
    p.add_argument("--out", metavar="DIR", help="write the pictures here (sky faces as TGA)")
    p.add_argument("--into-game", metavar="TS", help="write under <TS>/materials where the engine reads them")
    p.add_argument("--format", choices=("png", "tga"), default="png")
    p.add_argument("--compare", metavar="DIR", help="also write a source | Lanczos | model picture per texture here")
    p = sub.add_parser("compare", help="upscale one texture and write a before and after picture")
    _common(p)
    p.add_argument("--out", required=True, metavar="FILE.png")
    p.add_argument("--crop", type=int, default=96, help="size of the patch in source pixels (default 96)")
    p.add_argument("--x", type=int)
    p.add_argument("--y", type=int)
    p.add_argument("--zoom", type=int, help="enlarge each panel this many times (default: about 384 pixels a panel)")
    a = ap.parse_args(argv)
    try:
        return {"info": cmd_info, "upscale": cmd_upscale, "compare": cmd_compare}[a.cmd](a, default_model)
    except SystemExit:
        raise
    except Exception as e:  # noqa: BLE001
        print("failed: %s" % e, file=sys.stderr)
        return 1

"""The radar maker on the command line (CLI.txt): one or more maps in, their overviews out, no window.

    h9radar make <map.bsp | map.map> [more maps] [options]
"""
from __future__ import annotations

import argparse
import sys
from pathlib import Path

from core import overview


def parser():
    ap = argparse.ArgumentParser(prog="h9radar make", description="A map's overview for the Strategy radar, minimap and MAP tab: "
                                 "<map>.spr and <map>.txt (what the game loads from gfx\\overviews) and <map>_overview.png.")
    ap.add_argument("maps", nargs="+", help=".bsp or .map files")
    ap.add_argument("--out", help="write there instead of beside the map")
    ap.add_argument("--install", action="store_true", help="also copy the .spr and .txt (and a level's pictures and .lvl) into <game>\\gfx\\overviews")
    ap.add_argument("--game", help="the mod folder for --install (default: the map's own when it is in <mod>\\maps, else the H9XASH\\ts "
                                   "this program sits in); its WADs are searched too")
    ap.add_argument("--size", type=int, default=1024, choices=overview.SIZES, help="pixels a side (default 1024)")
    ap.add_argument("--style", default="terrain", choices=("terrain", "tactical"),
                    help="terrain: textures, baked light, relief, shadows; tactical: flat colours, strong outlines, height bands")
    v = ap.add_mutually_exclusive_group()
    v.add_argument("--interiors", dest="view", action="store_const", const="cutaway",
                   help="the cutaway (the default for a .bsp): the highest floor players reach, walls as dark lines, roofs as a veil")
    v.add_argument("--roofs", dest="view", action="store_const", const="roofs", help="the map as from the sky: roofs, not what is under them")
    ap.add_argument("--floors", action="store_true", help="one picture per level too, for a map whose places lie over one another: "
                                                               "<map>_l0.spr, _l1.spr ... (and _level0.png ...), and <map>.lvl, which tells the game what is where")
    ap.add_argument("--level", type=int, help="the sprite shows storey n (0 the lowest) instead of the cutaway")
    ap.add_argument("--edge", type=float, help="half the square's side, in units (default: the map's extent and a margin)")
    ap.add_argument("--centre", "--center", dest="centre", help='the square\'s middle, "x,y" (default: the map\'s middle); "origin" '
                                                               "is 0,0, which a client older than the centre line needs")
    ap.add_argument("--margin", type=float, help="room round the map, in units (default: enough for the faded border)")
    ap.add_argument("--zmax", type=float, help="leave out surfaces above this height (see under roofs, a floor at a time)")
    ap.add_argument("--zmin", type=float, help="leave out surfaces below this height")
    ap.add_argument("--all-parts", action="store_true", help="keep everything: scenery round the map, far-off rooms")
    ap.add_argument("--no-light", action="store_true", help="ignore the map's baked light")
    ap.add_argument("--no-shadows", action="store_true", help="no sun shadows")
    ap.add_argument("--wad", action="append", default=[], help="more WADs to take textures from, a file or a folder (may be repeated)")
    ap.add_argument("--name", help="the files' name (default: the map's file name)")
    ap.set_defaults(view="auto")
    return ap


def options(a) -> overview.Options:
    centre = None
    if a.centre:
        if a.centre.lower() == "origin":
            centre = (0, 0)
        else:
            try:
                x, y = (float(t) for t in a.centre.replace(";", ",").replace(" ", ",").split(",") if t)
            except ValueError:
                raise SystemExit("--centre is x,y or origin")
            centre = (x, y)
    if a.edge is not None and not 256 <= a.edge <= 131072:
        raise SystemExit("--edge must be 256 to 131072")
    if a.level is not None and a.level < 0:
        raise SystemExit("--level is a storey's number, 0 the lowest")
    return overview.Options(size=a.size, style=a.style, view=a.view, level=a.level, floors=a.floors, edge=a.edge, centre=centre,
                            margin=a.margin, zmax=a.zmax, zmin=a.zmin, all_parts=a.all_parts, light=not a.no_light,
                            shadows=not a.no_shadows, wads=a.wad, game=a.game, name=a.name)


def main(argv) -> int:
    a = parser().parse_args(argv)
    if a.name and len(a.maps) > 1:
        print("error: --name is for one map at a time")
        return 2
    opt = options(a)
    bad = 0
    for m in a.maps:
        try:
            r = overview.build(m, opt)
            files = overview.save(r, a.out)
            if a.install:
                game = overview.game_for(m, a.game)
                if game is None:
                    raise FileNotFoundError("--install: no game folder found (--game names it)")
                overview.install(files, game)
        except Exception as e:          # one bad map does not stop the others
            bad += 1
            print("%s: %s" % (Path(m).name, e))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))

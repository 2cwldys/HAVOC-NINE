"""A map made into its overview, and the files the game loads.

    result = build(map_path, Options(...), log)     read, work out the square and the storeys, draw: nothing is written
    files = save(result, out_dir)                  <map>.spr, <map>.txt, <map>_overview.png
                                                   with floors also <map>_l<k>.spr and _level<k>.png a level, and <map>.lvl
    install(files, game)                           the .spr, .txt and .lvl into <game>\\gfx\\overviews

The .txt (client.dll h9_strategy_calc.h OverviewEdge, OverviewCentre): "edge <units>" and, when the square is not round the world's
origin, "centre <x> <y>".
"""
from __future__ import annotations

import math
import shutil
import struct
import sys
import time
from dataclasses import dataclass, field
from pathlib import Path

import numpy as np
from PIL import Image

from core import bspfile, levels, raster

HERE = Path(getattr(sys, "_MEIPASS", Path(__file__).resolve().parent.parent))
PROGRAM = Path(sys.executable).resolve().parent if getattr(sys, "frozen", False) else Path(__file__).resolve().parent.parent
SIZES = (256, 512, 1024, 2048)


@dataclass
class Options:
    size: int = 1024
    style: str = "terrain"           # terrain | tactical
    view: str = "auto"               # auto (the cutaway when it can) | cutaway | roofs
    level: int | None = None         # a storey for the sprite instead of the cutaway (0 the lowest)
    floors: bool = False             # one picture per level too (core/levels.py), and the file that tells the game which level is where
    edge: float | None = None
    centre: tuple | None = None
    margin: float | None = None
    zmax: float | None = None
    zmin: float | None = None
    all_parts: bool = False
    light: bool = True
    shadows: bool = True
    wads: list = field(default_factory=list)
    game: str | None = None
    name: str | None = None
    ss: int = 2


def fade_edges(rgb):
    """The sprite's picture: the outer band faded into the radar's dark, as tools/strategy/overview_sprite.py does."""
    W = rgb.shape[0]
    band = max(1.0, W * raster.FADE)
    i = np.arange(W)
    d = np.minimum.outer(np.minimum(i, W - 1 - i), np.minimum(i, W - 1 - i)) + 0.5
    a = raster._smooth(d, 0, band * 1.4)[..., None]
    return np.round(rgb * a + raster.DARK * (1 - a)).astype(np.uint8)


DEEP = 640           # what lies this far under a level is not seen from it


def level_picture(pic, cut, view, dim=0.4):
    """A level's picture: its own rooms and ways as bright as a radar needs them (a sewer has hardly any light of its own), what lies close
    under it dim, what is deeper the radar's dark."""
    rgb = pic["rgb"].astype(np.float32)
    W = rgb.shape[0]
    p = 2 * view["edge"] / W
    i = np.floor((view["cx"] - view["edge"] + (np.arange(W) + 0.5) * p - cut["x0"]) / cut["cell"]).astype(np.int64)
    j = np.floor((view["cy"] + view["edge"] - (np.arange(W) + 0.5) * p - cut["y0"]) / cut["cell"]).astype(np.int64)
    oi, oj = (i >= 0) & (i < cut["gw"]), (j >= 0) & (j < cut["gh"])
    own, base = np.zeros((W, W), np.float32), np.full((W, W), -np.inf, np.float32)
    own[np.ix_(oj, oi)] = cut["own"][np.ix_(j[oj], i[oi])]
    base[np.ix_(oj, oi)] = cut["base"][np.ix_(j[oj], i[oi])]
    lum = rgb @ np.array([0.3, 0.59, 0.11], np.float32)
    mine = (own > 0) & ~np.isnan(pic["z"])
    lit = lum[mine]
    gain = min(2.5, max(0.8, 200 / max(1.0, float(np.quantile(lit, 0.9))))) if len(lit) else 1.0
    up = np.clip(lum * gain, 1, 255)
    want = 34 + (255 - 34) * (up / 255) ** 0.8                 # the darkest floor still shows against the radar's back
    bright = np.where(mine[..., None], np.clip(rgb * gain * (want / up)[..., None] + (want - up)[..., None] * 0.25, 0, 255), rgb)
    back = (rgb.mean(axis=2, keepdims=True) * 0.6 + rgb * 0.4) * dim + raster.DARK * (1 - dim)
    void = raster.blur3((np.nan_to_num(pic["z"], nan=-1e9) < base - DEEP).astype(np.float32))[..., None]
    back = back * (1 - void) + raster.DARK * void
    a = raster.blur3(raster.blur3(own))[..., None]
    return np.round(bright * a + back * (1 - a)).clip(0, 255).astype(np.uint8)


def encode_sprite(img: Image.Image) -> bytes:
    """An IDSP v2 sprite of one 8-bit frame: type 2 (parallel), texture format 0 (normal), 256 colours (median cut, Floyd-Steinberg),
    byte for byte the layout tools/strategy/overview_sprite.py writes and the game already loads."""
    W, H = img.size
    q = img.convert("RGB").quantize(colors=256, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.FLOYDSTEINBERG)
    pal = bytes(q.getpalette()[:768])
    pal += bytes(768 - len(pal))
    head = struct.pack("<4siiifiiifi", b"IDSP", 2, 2, 0, math.hypot(W, H) / 2, W, H, 1, 0.0, 0)
    return head + struct.pack("<h", 256) + pal + struct.pack("<iiiii", 0, -(W // 2), H // 2, W, H) + q.tobytes()


def decode_sprite(buf: bytes) -> np.ndarray:
    """A sprite's first frame back as (h, w, 3) RGB."""
    if buf[:4] != b"IDSP" or struct.unpack_from("<i", buf, 4)[0] != 2:
        raise ValueError("not an IDSP v2 sprite")
    n = struct.unpack_from("<h", buf, 40)[0]
    pal = np.frombuffer(buf, np.uint8, n * 3, 42).reshape(n, 3)
    f = 42 + n * 3
    w, h = struct.unpack_from("<ii", buf, f + 12)
    return pal[np.frombuffer(buf, np.uint8, w * h, f + 20).reshape(h, w)]


def overview_text(name, source, view) -> str:
    t = "// %s's overview for the Strategy radar and map (tools/radar_maker, from %s)\nedge %d\n" % (name, source, round(view["edge"]))
    if round(view["cx"]) or round(view["cy"]):
        t += "centre %d %d\n" % (round(view["cx"]), round(view["cy"]))
    return t


def read_overview_text(text: str) -> dict:
    out = {"edge": 0.0, "cx": 0.0, "cy": 0.0}
    for raw in text.splitlines():
        t = raw.split()
        if not t:
            continue
        try:
            if t[0] == "edge":
                out["edge"] = float(t[1])
            elif t[0] in ("centre", "center"):
                out["cx"], out["cy"] = float(t[1]), float(t[2])
        except (IndexError, ValueError):
            pass
    return out


def overview_uv(x, y, view):
    """The client's transform: a world point's place on the picture, 0..1 from the top-left."""
    e = view["edge"]
    return (x - view.get("cx", 0) + e) / (2 * e), (view.get("cy", 0) + e - y) / (2 * e)


def build(path, opt: Options, log=print) -> dict:
    """Everything up to the picture; nothing is written. {name, source, view, image (PIL, faded as in the sprite), levels: [PIL],
    stats, notes}."""
    t0 = time.time()
    path = Path(path)
    if not path.is_file():
        raise FileNotFoundError("no such file: %s" % path)
    name = opt.name or path.stem
    if not all(c.isalnum() or c in "_.-" for c in name):
        raise ValueError('the name "%s" has characters the game\'s paths do not take' % name)
    if opt.size not in SIZES:
        raise ValueError("the size must be 256, 512, 1024 or 2048")
    log("%s: reading %s" % (name, path.name))
    src = bspfile.read_map_file(path, log)
    up = [s for s in src["surfaces"] if s["n"][2] > 0.02
          and (opt.zmax is None or s["pts"][:, 2].min() <= opt.zmax) and (opt.zmin is None or s["pts"][:, 2].max() >= opt.zmin)]
    names = sorted({s["tex"] for s in src["surfaces"]})
    wanted = [n for n in names if n not in src["embedded"]]
    from_wads = bspfile.find_textures(wanted, src["wads"], path, list(opt.wads) + ([opt.game] if opt.game else []), PROGRAM, log) if wanted else {}
    textures, by_name = {}, 0
    for n in names:
        t = src["embedded"].get(n) or from_wads.get(n)
        by_name += t is None
        textures[n] = bspfile.prep_texture(n, t)
    log("  textures: %d of %d found%s" % (len(names) - by_name, len(names), ", %d coloured by name" % by_name if by_name else ""))
    auto = raster.play_bounds(up, opt.all_parts, opt.margin)
    whole = auto["box"]
    R = raster.reach_floors(up, src["hull"], src["entities"], whole)
    L = levels.find(src, whole, log) if opt.floors else None
    if R and L is not None:                          # with the ladders and lifts players reach more
        a, b = R["box"], L.R["box"]
        R["box"] = [min(a[0], b[0]), min(a[1], b[1]), max(a[2], b[2]), max(a[3], b[3])]
    if R and not opt.all_parts:
        a0, b0, a1, b1 = auto["box"]
        rb = R["box"]
        box = [max(a0, rb[0]), max(b0, rb[1]), min(a1, rb[2]), min(b1, rb[3])]
        if box[2] > box[0] and box[3] > box[1] and max(box[2] - box[0], box[3] - box[1]) < 0.97 * max(a1 - a0, b1 - b0):
            log("  players reach x %d..%d, y %d..%d: the scenery beyond is left out of the square (all parts keeps it)" % (box[0], box[2], box[1], box[3]))
            auto = {**raster.square_of(box, opt.margin), "dropped": auto["dropped"]}
    view = {"cx": auto["cx"], "cy": auto["cy"], "edge": auto["edge"]}
    if opt.centre is not None:
        view["cx"], view["cy"] = opt.centre
        if opt.edge is None:
            x0, y0, x1, y1 = auto["box"]
            half = max(abs(x0 - view["cx"]), abs(x1 - view["cx"]), abs(y0 - view["cy"]), abs(y1 - view["cy"]))
            view["edge"] = math.ceil(half + opt.margin if opt.margin is not None else half / (1 - 1.6 * raster.FADE) + 32)
    if opt.edge is not None:
        view["edge"] = opt.edge
    view["edge"] = min(131072, max(256, view["edge"]))
    for d in auto["dropped"]:
        log("  left out a far-off part about %d units across at (%d, %d) (all parts keeps it)" % (d["size"], d["x"], d["y"]))
    log("  map extent x %d..%d, y %d..%d; square centre (%d, %d), edge %d" % (
        auto["box"][0], auto["box"][2], auto["box"][1], auto["box"][3], view["cx"], view["cy"], view["edge"]))
    S = raster.Storeys(R) if R else None
    level = -1 if opt.level is None else opt.level
    notes = []
    if opt.view == "roofs":
        log("  roofs: everything seen from above, as from the sky")
    elif S is None:
        log("  interiors: %s; the roofs are drawn" % ("a .map has no player hull" if path.suffix.lower() == ".map" else "no player hull or spawn point to go by"))
    else:
        if level >= S.levels:
            log("  level %d: the map has %d storey(s); the highest is drawn" % (level, S.levels))
            level = S.levels - 1
        log("  interiors: %d floor cells reached, up to %d storey(s)%s; %s" % (
            R["count"], S.levels, " (%d cells with more than one)" % S.stacked if S.stacked else "",
            "the cutaway is drawn: the highest floor players reach, roofs as a veil" if level < 0 else "storey %d from the lowest is drawn" % level))
    kw = dict(size=opt.size, ss=opt.ss, style=opt.style, use_light=opt.light, shadows=opt.shadows, zmax=opt.zmax, zmin=opt.zmin)
    cut = S.cut(level) if S is not None and opt.view != "roofs" else None
    pic = raster.render(src["surfaces"], textures, src["light"], view, cut=cut, **kw)
    image = Image.fromarray(fade_edges(pic["rgb"]))
    pics = []
    if opt.floors:
        if L is None:
            log("  floors: no levels to tell (no player hull or spawn point to go by)")
        else:
            if L.count < 2:
                log("  floors: nothing here lies over anything: one level")
            for k in range(L.count):
                cut = L.cut(k)
                one = raster.render(src["surfaces"], textures, src["light"], view, cut=cut, **kw)
                pics.append(Image.fromarray(fade_edges(level_picture(one, cut, view))))
            log("  floors: %d levels, level 0 the lowest" % len(pics))
    st = pic["stats"]
    log("  %d px, %s units a pixel; heights %d..%d, contours every %d%s; %.1f s" % (
        opt.size, st["units_per_pixel"], st["heights"][0], st["heights"][1], st["contour"],
        ", brightened x%s" % st["gain"] if st["gain"] > 1.01 else "", time.time() - t0))
    if view["cx"] or view["cy"]:
        notes.append('the square is not round the world\'s origin: the .txt\'s "centre" line needs a client.dll from December 2026 or '
                     "later (centre origin for older ones)")
    return {"name": name, "source": path, "view": view, "image": image, "levels": pics, "stats": st, "notes": notes,
            "lvl": levels.encode(L, view) if pics else None, "L": L, "src": src}


def save(result, out_dir=None, log=print) -> dict:
    """The files beside the map (or in out_dir): {spr, txt, png, levels}."""
    out = Path(out_dir) if out_dir else result["source"].resolve().parent
    out.mkdir(parents=True, exist_ok=True)
    name = result["name"]
    files = {"spr": out / (name + ".spr"), "txt": out / (name + ".txt"), "png": out / (name + "_overview.png"), "levels": [], "game": []}
    files["spr"].write_bytes(encode_sprite(result["image"]))
    files["txt"].write_text(overview_text(name, result["source"].name, result["view"]), "latin1", newline="\n")
    result["image"].save(files["png"])
    for k, im in enumerate(result["levels"]):
        p = out / ("%s_level%d.png" % (name, k))
        im.save(p)
        files["levels"].append(p)
        q = out / ("%s_l%d.spr" % (name, k))
        q.write_bytes(encode_sprite(im))
        files["game"].append(q)
    if result.get("lvl"):
        q = out / (name + ".lvl")
        q.write_bytes(result["lvl"])
        files["game"].append(q)
    files["game"] = [files["spr"], files["txt"]] + files["game"]
    log("  wrote %s\n        %s\n        %s%s" % (files["spr"], files["txt"], files["png"],
                                                 "".join("\n        %s" % p for p in files["levels"] + files["game"][2:])))
    for n in result["notes"]:
        log("  note: " + n)
    return files


def game_for(map_path, game=None):
    """The mod folder to install into: the one given, the map's own (a map in <mod>\\maps), or the game this program sits in."""
    if game:
        return Path(game)
    d = Path(map_path).resolve().parent
    if d.name.lower() == "maps" and (d.parent / "gfx").is_dir():
        return d.parent
    return bspfile.find_game(PROGRAM)


def install(files, game, log=print) -> Path:
    game = Path(game)
    if not game.is_dir():
        raise FileNotFoundError("no game folder %s" % game)
    dest = game / "gfx" / "overviews"
    dest.mkdir(parents=True, exist_ok=True)
    stem = files["txt"].stem
    new = {f.name for f in files["game"]}
    for old in [dest / (stem + ".lvl")] + [dest / ("%s_l%d.spr" % (stem, k)) for k in range(levels.MOST)]:
        if old.is_file() and old.name not in new and old.resolve() not in [f.resolve() for f in files["game"]]:
            old.unlink()                             # a level of the picture before this one: it would no longer fit
    for f in files["game"]:
        to = dest / f.name
        if to.resolve() != f.resolve():
            shutil.copyfile(f, to)
    log("  installed into %s" % dest)
    return dest

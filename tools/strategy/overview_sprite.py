#!/usr/bin/env python3
"""The Strategy map's overview as the game loads it (docs\\STRATEGY.txt 15.6, 15.9).

    python tools/strategy/overview_sprite.py <map folder> [<game folder> [pixels]]

Reads <map folder>/overview.png and overview.json (export-map/st_overview.mjs writes them: north up, a square of 2 * edge units, the
playable map inside +/- clip), and writes into <game folder> (default H9XASH/ts):

    gfx/overviews/<map>.spr   a GoldSrc sprite (IDSP v2, one 8-bit frame, 256 colours), cropped to the clip square, its outer band
                              faded into the radar's dark back so the clip edge's dark vignette never shows as a hard border
    gfx/overviews/<map>.txt   "edge <units>": half the square the sprite covers, centred on the map's origin (the client's transform:
                              u = (x + edge) / (2 edge), v = (edge - y) / (2 edge))

client.dll (h9_strategy_hud.cpp) draws it behind the radar, the commander's minimap and the Strategy window's map tab; a map without
the two files keeps the plain dark radar. pixels (default 1024) is the sprite's side: a power of two, 256 to 2048.
"""
import json
import os
import struct
import sys

from PIL import Image, ImageFilter

DARK = (14, 10, 24)  # the radar's back (h9_strategy_draw.h Look::dark)
FADE = 0.06          # the share of the side over which the edge fades into it


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        return 2
    folder = sys.argv[1]
    game = sys.argv[2] if len(sys.argv) > 2 else os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "H9XASH", "ts")
    side = int(sys.argv[3]) if len(sys.argv) > 3 else 1024
    if side not in (256, 512, 1024, 2048):
        print("pixels must be 256, 512, 1024 or 2048")
        return 2
    info = json.load(open(os.path.join(folder, "overview.json")))
    src = Image.open(os.path.join(folder, info.get("image", "overview.png"))).convert("RGB")
    name = info["map"]
    edge, clip, px = float(info["edge"]), float(info.get("clip", info["edge"])), int(info["pixels"])
    # the clip square, in the image's pixels (row 0 is north)
    lo = (edge - clip) / (2 * edge) * px
    hi = (edge + clip) / (2 * edge) * px
    img = src.crop((round(lo), round(lo), round(hi), round(hi))).resize((side, side), Image.LANCZOS)
    # the outer band fades into the dark back: a soft square mask
    band = max(1, int(side * FADE))
    mask = Image.new("L", (side, side), 0)
    inner = Image.new("L", (side - 2 * band, side - 2 * band), 255)
    mask.paste(inner, (band, band))
    mask = mask.filter(ImageFilter.GaussianBlur(band / 2))
    back = Image.new("RGB", (side, side), DARK)
    img = Image.composite(img, back, mask)
    pal_img = img.quantize(colors=256, method=Image.MEDIANCUT, dither=Image.FLOYDSTEINBERG)
    pal = pal_img.getpalette()[:768]
    pal += [0] * (768 - len(pal))
    out_dir = os.path.join(game, "gfx", "overviews")
    os.makedirs(out_dir, exist_ok=True)
    spr = os.path.join(out_dir, name + ".spr")
    # IDSP v2: type 2 (parallel), texture format 0 (normal), bounding radius, width, height, 1 frame, beam length 0, sync 0
    hdr = struct.pack("<4siiifiiifi", b"IDSP", 2, 2, 0, side * 0.7071, side, side, 1, 0.0, 0)
    data = hdr + struct.pack("<h", 256) + bytes(pal) + struct.pack("<i", 0) + struct.pack("<iiii", -side // 2, side // 2, side, side) + pal_img.tobytes()
    with open(spr, "wb") as f:
        f.write(data)
    with open(os.path.join(out_dir, name + ".txt"), "w", newline="\n") as f:
        f.write("// %s's overview for the Strategy radar and map (tools/strategy/overview_sprite.py, from export-map/%s/overview.png)\n" % (name, name))
        f.write("edge %d\n" % round(clip))
    print("wrote %s (%d x %d, %d bytes) and %s.txt, edge %d" % (spr, side, side, len(data), name, round(clip)))
    return 0


if __name__ == "__main__":
    sys.exit(main())

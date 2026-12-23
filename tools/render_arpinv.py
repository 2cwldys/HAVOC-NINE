#!/usr/bin/env python3
"""Turns the drawing operations written by reTS/cl_dll/tests/render_arpinv.cpp into pictures (a PNG for each JSON file) and a contact sheet.

    python tools/render_arpinv.py <folder with the .json files> [<output folder>]

The text is drawn in a monospace font, eight pixels a character, as the preview's canvas measures it: the game's own HUD font is a little
different, so this shows the layout, the colours and what fits, not the glyphs.
"""
import json
import os
import sys

from PIL import Image, ImageDraw, ImageFont


def font():
    for p in (r"C:\Windows\Fonts\consolab.ttf", r"C:\Windows\Fonts\consola.ttf", "/usr/share/fonts/truetype/dejavu/DejaVuSansMono-Bold.ttf"):
        if os.path.exists(p):
            return ImageFont.truetype(p, 13)
    return ImageFont.load_default()


_sprites = {}


def _sprite(rel):
    """A one-frame GoldSrc sprite of the game folder (H9XASH/ts) as an RGB picture, read once."""
    if rel not in _sprites:
        import struct
        path = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "H9XASH", "ts", rel)
        d = open(path, "rb").read()
        w, h = struct.unpack_from("<ii", d, 20)
        o = 40
        pal = d[o + 2:o + 2 + 768]
        o += 2 + 768 + 4 + 16
        im = Image.frombytes("P", (w, h), d[o:o + w * h])
        im.putpalette(pal)
        _sprites[rel] = im.convert("RGB")
    return _sprites[rel]


def overview(img, op):
    """["o", cx, cy, r, ox, oy, range, yaw, rotate, edge, sprite]: the map's overview laid in a radar's disc, with the client's transform
    (reTS cl_dll/h9_strategy_calc.h FromRadar and OverviewUV), at the alpha the game draws it (0.92)."""
    import math
    _, cx, cy, r, ox, oy, rng, yaw, rot, edge, rel = op
    src = _sprite(rel)
    sw, sh = src.size
    spx = src.load()
    k = rng / max(r, 1)
    a = math.radians(yaw)
    c, s = math.cos(a), math.sin(a)
    x0, y0 = max(0, cx - r), max(0, cy - r)
    x1, y1 = min(img.width, cx + r + 1), min(img.height, cy + r + 1)
    if x1 <= x0 or y1 <= y0:
        return
    layer = img.crop((x0, y0, x1, y1)).convert("RGBA")
    lp = layer.load()
    for y in range(y0, y1):
        for x in range(x0, x1):
            dx, dy = x + 0.5 - cx, y + 0.5 - cy
            if dx * dx + dy * dy > r * r:
                continue
            right, ahead = dx * k, -dy * k
            if rot:
                wx, wy = ox + ahead * c + right * s, oy + ahead * s - right * c
            else:
                wx, wy = ox + right, oy + ahead
            u = min(max((wx + edge) / (2 * edge), 0.0), 1.0)
            v = min(max((edge - wy) / (2 * edge), 0.0), 1.0)
            pr, pg, pb = spx[min(int(u * sw), sw - 1), min(int(v * sh), sh - 1)]
            br, bg, bb, _ = lp[x - x0, y - y0]
            lp[x - x0, y - y0] = (int(br + (pr - br) * 0.92), int(bg + (pg - bg) * 0.92), int(bb + (pb - bb) * 0.92), 255)
    img.paste(layer, (x0, y0))


def render(path, out):
    d = json.load(open(path))
    w, h = d["w"], d["h"]
    img = Image.new("RGBA", (w, h), (20, 22, 30, 255))
    # a faint game picture behind the windows, so the transparency shows
    bg = ImageDraw.Draw(img)
    for y in range(0, h, 4):
        bg.line([(0, y), (w, y)], fill=(26 + (y * 7) % 14, 28 + (y * 5) % 12, 38 + (y * 3) % 10, 255))
    f = font()
    atlas = None
    for op in d["ops"]:
        if op[0] == "i":
            if atlas is None:
                atlas = Image.open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "modelling", "arpicons", "h9_arpicons_atlas.png")).convert("RGBA")
            _, frame, x, y = op
            fr = atlas.crop(((frame % 16) * 32, (frame // 16) * 32, (frame % 16) * 32 + 32, (frame // 16) * 32 + 32))
            img.alpha_composite(fr, (x, y)) if x >= 0 and y >= 0 else None
        elif op[0] == "o":
            overview(img, op)
        elif op[0] == "f":
            _, x, y, fw, fh, r, g, b, a = op
            if fw <= 0 or fh <= 0 or a == 0:
                continue
            x0, y0, x1, y1 = max(0, x), max(0, y), min(w, x + fw), min(h, y + fh)
            if x1 <= x0 or y1 <= y0:
                continue
            region = img.crop((x0, y0, x1, y1))
            layer = Image.new("RGBA", (x1 - x0, y1 - y0), (r, g, b, a))
            img.paste(Image.alpha_composite(region, layer), (x0, y0))
        else:
            _, x, y, text, r, g, b = op
            dr = ImageDraw.Draw(img)
            for i, ch in enumerate(text):
                dr.text((x + i * 8, y - 1), ch, font=f, fill=(r, g, b, 255))
    img.convert("RGB").save(out)
    return img.convert("RGB")


def main():
    src = sys.argv[1]
    dst = sys.argv[2] if len(sys.argv) > 2 else src
    os.makedirs(dst, exist_ok=True)
    names = sorted(n for n in os.listdir(src) if n.endswith(".json"))
    for n in names:
        render(os.path.join(src, n), os.path.join(dst, n[:-5] + ".png"))
        print("wrote", n[:-5] + ".png")


if __name__ == "__main__":
    main()

r"""The server browser's ranked medal (an H9 original, drawn here, no game art): 64 x 64 32-bit TGA with alpha.

  h9_medal.tga      a gold medal on a purple ribbon: ranked play counts on that server (havoc9.org
                    authenticates it and it is not on a roleplay map)
  h9_medal_off.tga  the same medal desaturated and dimmed: not ranked, or not known

The browser (mainui-h9-medal.patch, menus/ServerBrowser.cpp) draws one in the column after the chain,
scaled to the row. They live in ts\gfx\vgui\ of H9XASH (xash3d-h9-patches\overlay).

usage: python tools\make_rank_medal.py [out_dir ...]   (default: the overlay)
"""
import math
import os
import sys

from PIL import Image, ImageDraw

SIDE = 64
BIG = 512  # drawn at 8x, then scaled down
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DEFAULT_OUT = [
    os.path.join(ROOT, "xash3d-h9-patches", "overlay", "ts", "gfx", "vgui"),
]

EDGE = (40, 22, 6, 255)
GOLD = (236, 184, 52, 255)
GOLD_DARK = (176, 122, 22, 255)
GOLD_LIGHT = (255, 226, 128, 255)
RIBBON_EDGE = (34, 8, 58, 255)
RIBBON = (128, 56, 196, 255)
RIBBON_STRIPE = (184, 128, 240, 255)


def s(v):
    """A length on the 64 px grid, in BIG pixels."""
    return v * BIG / SIDE


def star(cx, cy, outer, inner, points=5, turn=-90.0):
    pts = []
    for i in range(points * 2):
        r = outer if i % 2 == 0 else inner
        a = math.radians(turn + i * 180.0 / points)
        pts.append((cx + r * math.cos(a), cy + r * math.sin(a)))
    return pts


def medal():
    img = Image.new("RGBA", (BIG, BIG), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    cx, cy, r = s(32), s(40), s(19)

    # the ribbon: two straps from the top edge that meet behind the medal, each with a light stripe
    e = s(1.4)
    for side in (-1, 1):
        top_out, top_in = cx + side * s(17), cx + side * s(3)
        low_out, low_in = cx + side * s(9), cx - side * s(3)
        strap = [(top_in, s(3)), (top_out, s(3)), (low_out, cy - s(8)), (low_in, cy - s(8))]
        d.polygon(strap, fill=RIBBON_EDGE)
        inset = [(top_in + side * e, s(3) + e), (top_out - side * e, s(3) + e), (low_out - side * e, cy - s(8) - e), (low_in + side * e, cy - s(8) - e)]
        d.polygon(inset, fill=RIBBON)
        mid_top, mid_low = (top_in + top_out) / 2, (low_in + low_out) / 2
        w = s(1.6)
        d.polygon([(mid_top - w, s(3) + e), (mid_top + w, s(3) + e), (mid_low + w, cy - s(8) - e), (mid_low - w, cy - s(8) - e)], fill=RIBBON_STRIPE)

    # the medal: a dark edge, the rim, the face, a star, a highlight
    d.ellipse((cx - r - e, cy - r - e, cx + r + e, cy + r + e), fill=EDGE)
    d.ellipse((cx - r, cy - r, cx + r, cy + r), fill=GOLD_DARK)
    f = r - s(3.2)
    d.ellipse((cx - f, cy - f, cx + f, cy + f), fill=GOLD)
    d.polygon(star(cx, cy + s(0.6), s(11), s(4.6)), fill=GOLD_DARK)
    d.polygon(star(cx, cy, s(10), s(4.2)), fill=GOLD_LIGHT)
    d.arc((cx - f + s(2), cy - f + s(2), cx + f - s(2), cy + f - s(2)), 200, 250, fill=GOLD_LIGHT, width=int(s(1.6)))
    return img


def dimmed(img):
    """The same picture desaturated and dimmed, for a server where nothing is ranked."""
    out = Image.new("RGBA", img.size)
    px, po = img.load(), out.load()
    for y in range(img.size[1]):
        for x in range(img.size[0]):
            r, g, b, a = px[x, y]
            v = int((0.299 * r + 0.587 * g + 0.114 * b) * 0.55)
            po[x, y] = (v, v, v, int(a * 0.85))
    return out


def main(argv):
    dirs = argv[1:] or DEFAULT_OUT
    lit = medal()
    box = lit.getbbox()
    if box is None or box[0] <= 0 or box[1] < 0 or box[2] >= BIG or box[3] >= BIG:
        raise SystemExit("the medal touches the edge: %r" % (box,))
    lit = lit.resize((SIDE, SIDE), Image.LANCZOS)
    off = dimmed(lit)
    for d in dirs:
        os.makedirs(d, exist_ok=True)
        for name, pic in (("h9_medal.tga", lit), ("h9_medal_off.tga", off)):
            path = os.path.join(d, name)
            pic.save(path)
            print(path)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))

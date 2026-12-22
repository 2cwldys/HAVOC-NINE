r"""The pictures of the main menu's helmet and name (mainui-h9-menuhelm.patch, controls/H9MenuLogo.cpp), from the website's own:
havoc9.org\assets\home\helm.webp and helm-lens.webp and assets\fonts\Orbitron-900.woff2, with the colours of assets\home.css.

    h9_logo_helm.tga    the helmet and the shoulders, with holes for the lenses
    h9_logo_lens.tga    what lies behind the holes: the two lenses' colour, in the helmet's box
    h9_logo_glow.tga    a soft white dot: the eyes' bright spots and their light on the helmet
    h9_logo_name.tga    HAVOC 9 with its outline and glow, 0.45 of a letter's height free round it

The smoke has no picture: H9MenuLogo.cpp works it out as assets\smoke.js does.

They live in ts\gfx\vgui\ of H9XASH and of xash3d-h9-patches\overlay. The same input gives the same pictures.

usage: python tools\make_menu_logo.py [out_dir ...]   (default: both)
"""
import os
import sys

import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SITE = os.path.join(ROOT, "havoc9.org", "assets")
DEFAULT_OUT = [os.path.join(ROOT, "H9XASH", "ts", "gfx", "vgui"), os.path.join(ROOT, "xash3d-h9-patches", "overlay", "ts", "gfx", "vgui")]
BOX = (319, 0, 319 + 381, 489)  # the helmet in helm.webp: home.css shows this part of it
SCALE = 0.6                     # sharp at 1080 lines, still good at 2160
EM = 172                        # the name's letter height, for the same


def helmet():
    art = Image.open(os.path.join(SITE, "home", "helm.webp")).convert("RGBA")
    mask = Image.open(os.path.join(SITE, "home", "helm-lens.webp")).convert("RGBA").getchannel("A")
    w, h = BOX[2] - BOX[0], BOX[3] - BOX[1]
    hole = Image.new("L", art.size, 0)
    hole.paste(mask, BOX[:2])
    alpha = ImageChops.subtract(art.getchannel("A"), hole)
    art.putalpha(alpha)
    # the lenses' colour runs from b86bff at the top of the box to 8a22ff at its foot; a little larger than the holes
    top, foot = np.array([0xB8, 0x6B, 0xFF]), np.array([0x8A, 0x22, 0xFF])
    y = np.linspace(0, 1, h)[:, None, None]
    lens = Image.fromarray(np.broadcast_to(top + (foot - top) * y, (h, w, 3)).round().astype("uint8").copy(), "RGB")
    lens.putalpha(mask.filter(ImageFilter.MaxFilter(9)))
    return shrink(art), shrink(lens)


def shrink(pic):
    """Smaller, with the colour of clear parts kept out of the edges."""
    a = np.asarray(pic).astype(float)
    a[..., :3] *= a[..., 3:] / 255
    size = (round(pic.size[0] * SCALE), round(pic.size[1] * SCALE))
    b = np.stack([np.asarray(Image.fromarray(a[..., i].astype("float32"), "F").resize(size, Image.LANCZOS)) for i in range(4)], -1)
    b[..., :3] = b[..., :3] * 255 / np.maximum(b[..., 3:], 1)
    return bleed(b)


def bleed(a):
    """The clear parts take the mean colour, so that no dark rim shows where the picture is scaled."""
    a = np.clip(a, 0, 255)
    seen = a[..., 3] > 0
    if seen.any():
        a[~seen, :3] = np.average(a[seen][:, :3], axis=0, weights=a[seen][:, 3])
    return Image.fromarray(a.round().astype("uint8"), "RGBA")


def glow(side=64):
    c = (np.arange(side) - (side - 1) / 2) / (side / 2)
    r = np.hypot(*np.meshgrid(c, c))
    a = np.clip((1 - r) / 0.65, 0, 1)
    out = np.full((side, side, 4), 255, "uint8")
    out[..., 3] = (a * a * (3 - 2 * a) * 255).round()
    return Image.fromarray(out, "RGBA")


def name():
    font = ImageFont.truetype(os.path.join(SITE, "fonts", "Orbitron-900.woff2"), EM)
    font.set_variation_by_axes([900])  # a variable font: it opens at its lightest
    pad, line, gap = 0.45 * EM, 1.08 * EM, 0.012 * EM
    up, down = font.getmetrics()
    base = pad + (line - (up + down)) / 2 + up  # css: the font's own height, centred in the line
    word, x, spots = "HAVOC9", pad, []
    for i, ch in enumerate(word):
        spots.append(x)
        pair = word[i:i + 2]
        kern = font.getlength(pair) - font.getlength(pair[0]) - font.getlength(pair[1]) if len(pair) == 2 and pair != "C9" else 0
        x += font.getlength(ch) + kern + gap
    size = (int(np.ceil(x + pad)), int(round(line + 2 * pad)))

    def draw(part, stroke):
        m = Image.new("L", size, 0)
        d = ImageDraw.Draw(m)
        for i in part:
            d.text((spots[i], base), word[i], font=font, anchor="ls", fill=255, stroke_width=stroke)
        return m

    out = Image.new("RGBA", size, (0, 0, 0, 0))

    def lay(mask, colour, strength=1.0):
        flat = Image.new("RGBA", size, colour + (0,))
        flat.putalpha(mask.point(lambda v: round(v * strength)))
        out.alpha_composite(flat)

    ink, edge = (5, 2, 8), round(0.04 * EM)
    sides = ((range(5), (0xB4, 0x72, 0xFF), (0xB0, 0x61, 0xFF), (0x8A, 0x2B, 0xFF)), (range(5, 6), (0xFF, 0x5A, 0x0A), (0xFF, 0x8A, 0x3C), (0xFF, 0x4D, 0x00)))
    for part, fill, near, far in sides:
        shape = draw(part, edge)
        shape = ImageChops.lighter(shape, ImageChops.offset(shape, 0, round(0.04 * EM)))
        lay(shape.filter(ImageFilter.GaussianBlur(0.16 * EM)), far)
        lay(shape.filter(ImageFilter.GaussianBlur(0.05 * EM)), near)
        lay(shape, ink)
    for part, fill, near, far in sides:
        lay(draw(part, edge), ink)
        lay(draw(part, 0), fill)
    return bleed(np.asarray(out).astype(float))


def main(argv):
    helm, lens = helmet()
    pics = {"helm": helm, "lens": lens, "glow": glow(), "name": name()}
    for d in argv[1:] or DEFAULT_OUT:
        os.makedirs(d, exist_ok=True)
        for n, pic in pics.items():
            path = os.path.join(d, "h9_logo_%s.tga" % n)
            pic.save(path, compression="tga_rle")
            print(path, pic.size, os.path.getsize(path))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))

r"""The H9 helmet beside the main menu's build (mainui-h9-update.patch, CMenuMain::Draw): h9_helmet.tga, 64 x 64 32-bit TGA with
alpha, made from the site's logo (havoc9.org\h9helmet.png) in its own colours, cropped to the helmet and centred.

It lives in ts\gfx\vgui\ of H9XASH (xash3d-h9-patches\overlay).

usage: python tools\make_menu_helmet.py [out_dir ...]   (default: the overlay)
"""
import os
import sys

from PIL import Image

SIDE = 64
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SOURCE = os.path.join(ROOT, "havoc9.org", "h9helmet.png")
DEFAULT_OUT = [
    os.path.join(ROOT, "xash3d-h9-patches", "overlay", "ts", "gfx", "vgui"),
]


def helmet(source):
    img = Image.open(source).convert("RGBA")
    # the logo has a faint haze of alpha around it: the helmet is what is more than faintly there
    box = img.getchannel("A").point(lambda v: 255 if v > 8 else 0).getbbox()
    img = img.crop(box)
    side = max(img.size)
    square = Image.new("RGBA", (side, side), (0, 0, 0, 0))
    square.alpha_composite(img, ((side - img.size[0]) // 2, (side - img.size[1]) // 2))
    return square.resize((SIDE, SIDE), Image.LANCZOS)


def main(argv):
    source = SOURCE
    dirs = argv[1:] or DEFAULT_OUT
    pic = helmet(source)
    for d in dirs:
        os.makedirs(d, exist_ok=True)
        path = os.path.join(d, "h9_helmet.tga")
        pic.save(path)
        print(path)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))

"""Makes sprites/h9_tag.spr: the small purple arrow over the head of a player tagged to a group (ARP_H9Tags, ARP_FactionMarks).

    python make_tag_sprite.py [--install]

One frame: a purple arrow that points down at the head, with a dark rim so that it reads on a bright sky. A world sprite that faces the viewer
(SPR_VP_PARALLEL), palette index 255 transparent (SPR_ALPHTEST), its middle at the entity's origin: ARP_FactionMarks sets the height for each
viewer, over what else is over that head.
With --install the file is copied into ..\\..\\H9XASH\\ts\\sprites\\ and ..\\..\\ts\\sprites\\, which the build ships with the game."""
import math
import os
import shutil
import struct
import sys

from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", ".."))
OUT = os.path.join(HERE, "out", "h9_tag.spr")
INSTALL = [os.path.join(ROOT, "H9XASH", "ts", "sprites"), os.path.join(ROOT, "ts", "sprites")]

W, H, BIG = 32, 32, 8
SPR_VP_PARALLEL = 2
SPR_ALPHTEST = 3
# 1 the rim, 2 the deep purple, 3 the menu purple, 4 the light edge
PAL = [(0, 0, 0), (18, 6, 30), (92, 34, 160), (170, 90, 255), (226, 196, 255)]


def arrow(cx, top, w, h, stem_w, stem_h):
    """A down-pointing arrow: a stem on top, the head under it, its tip at top + stem_h + h."""
    sx = stem_w / 2
    return [(cx - sx, top), (cx + sx, top), (cx + sx, top + stem_h), (cx + w / 2, top + stem_h), (cx, top + stem_h + h),
            (cx - w / 2, top + stem_h), (cx - sx, top + stem_h)]


def frame():
    im = Image.new("P", (W * BIG, H * BIG), 255)
    d = ImageDraw.Draw(im)
    cx = W / 2 * BIG
    d.polygon(arrow(cx, 2 * BIG, 28 * BIG, 15 * BIG, 13 * BIG, 13 * BIG), fill=1)
    d.polygon(arrow(cx, 4 * BIG, 22 * BIG, 12 * BIG, 8 * BIG, 11.5 * BIG), fill=2)
    d.polygon(arrow(cx - 1 * BIG, 5 * BIG, 17 * BIG, 9 * BIG, 5 * BIG, 10.5 * BIG), fill=3)
    d.polygon(arrow(cx - 2 * BIG, 5.5 * BIG, 6 * BIG, 3 * BIG, 2 * BIG, 9.5 * BIG), fill=4)
    return im.resize((W, H), Image.NEAREST).tobytes()


def main():
    pal = bytearray(768)
    for i, c in enumerate(PAL):
        pal[i * 3:i * 3 + 3] = bytes(c)
    pal[765:768] = bytes((0, 0, 255))
    out = bytearray(b"IDSP") + struct.pack("<iii", 2, SPR_VP_PARALLEL, SPR_ALPHTEST) + struct.pack("<f", math.hypot(W / 2, H / 2))
    out += struct.pack("<iii", W, H, 1) + struct.pack("<f", 0.0) + struct.pack("<i", 0) + struct.pack("<h", 256) + pal
    pix = frame()
    out += struct.pack("<i", 0) + struct.pack("<iiii", -W // 2, H // 2, W, H) + pix
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    open(OUT, "wb").write(bytes(out))
    im = Image.frombytes("P", (W, H), pix)
    im.putpalette(bytes(pal))
    mask = Image.frombytes("L", (W, H), bytes(0 if p == 255 else 255 for p in pix))
    sheet = Image.new("RGB", (W * 6, H * 6), (70, 78, 84))
    sheet.paste(im.convert("RGB").resize((W * 6, H * 6), Image.NEAREST), (0, 0), mask.resize((W * 6, H * 6), Image.NEAREST))
    sheet.save(os.path.join(HERE, "out", "h9_tag.png"))
    print("%s: %d bytes, 1 frame of %d x %d" % (OUT, len(out), W, H))
    if "--install" in sys.argv:
        for d in INSTALL:
            shutil.copyfile(OUT, os.path.join(d, "h9_tag.spr"))
            print("installed into", d)


if __name__ == "__main__":
    main()

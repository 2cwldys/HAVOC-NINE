"""Makes sprites/h9_wanted.spr: the stars over the head of a wanted player (ARP_FactionMarks, arp_h9_marks_stars).

    python make_wanted_sprite.py [--install]

Five frames, 1 to 5 gold stars in a row of five, the others dark. A world sprite that faces the viewer (SPR_VP_PARALLEL), palette index 255
transparent (SPR_ALPHTEST), its middle at the entity's origin: the plugin sets the height for each viewer.
With --install the file is copied into ..\\..\\sprites\\, which the build ships with the game."""
import math
import os
import shutil
import struct
import sys

from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "out", "h9_wanted.spr")
SPRITES = os.path.normpath(os.path.join(HERE, "..", "..", "sprites"))

W, H, STEP, BIG = 128, 28, 25, 8
SPR_VP_PARALLEL = 2
SPR_ALPHTEST = 3
PAL = [(0, 0, 0), (20, 18, 12), (58, 54, 46), (255, 196, 32), (255, 232, 130), (196, 130, 10)]


def star(cx, cy, r):
    return [(cx + (r if k % 2 == 0 else r * 0.42) * math.sin(k * math.pi / 5), cy - (r if k % 2 == 0 else r * 0.42) * math.cos(k * math.pi / 5)) for k in range(10)]


def frame(lit):
    im = Image.new("P", (W * BIG, H * BIG), 255)
    d = ImageDraw.Draw(im)
    for i in range(5):
        cx, cy = (W / 2 + (i - 2) * STEP) * BIG, (H / 2 + 1) * BIG
        d.polygon(star(cx, cy, 13.2 * BIG), fill=1)
        d.polygon(star(cx, cy, 10.4 * BIG), fill=5 if i < lit else 2)
        if i < lit:
            d.polygon(star(cx, cy - 0.5 * BIG, 9.0 * BIG), fill=3)
            d.polygon(star(cx, cy - 1.2 * BIG, 4.6 * BIG), fill=4)
    return im.resize((W, H), Image.NEAREST).tobytes()


def main():
    pal = bytearray(768)
    for i, c in enumerate(PAL):
        pal[i * 3:i * 3 + 3] = bytes(c)
    pal[765:768] = bytes((0, 0, 255))
    out = bytearray(b"IDSP") + struct.pack("<iii", 2, SPR_VP_PARALLEL, SPR_ALPHTEST) + struct.pack("<f", math.hypot(W / 2, H / 2))
    out += struct.pack("<iii", W, H, 5) + struct.pack("<f", 0.0) + struct.pack("<i", 0) + struct.pack("<h", 256) + pal
    sheet = Image.new("RGB", (W * 3, H * 3 * 5), (70, 78, 84))
    for n in range(1, 6):
        pix = frame(n)
        out += struct.pack("<i", 0) + struct.pack("<iiii", -W // 2, H // 2, W, H) + pix
        im = Image.frombytes("P", (W, H), pix)
        im.putpalette(bytes(pal))
        mask = Image.frombytes("L", (W, H), bytes(0 if p == 255 else 255 for p in pix))
        sheet.paste(im.convert("RGB").resize((W * 3, H * 3), Image.NEAREST), (0, (n - 1) * H * 3), mask.resize((W * 3, H * 3), Image.NEAREST))
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    open(OUT, "wb").write(bytes(out))
    sheet.save(os.path.join(HERE, "out", "h9_wanted.png"))
    print("%s: %d bytes, 5 frames of %d x %d" % (OUT, len(out), W, H))
    if "--install" in sys.argv:
        shutil.copyfile(OUT, os.path.join(SPRITES, "h9_wanted.spr"))
        print("installed into", SPRITES)


if __name__ == "__main__":
    main()

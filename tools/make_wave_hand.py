r"""The main menu's waving hand (an H9 original, drawn here, no game art): eight 64 x 64 32-bit TGA
frames with alpha, h9_wave0.tga to h9_wave7.tga.

A purple armoured gauntlet, flat-shaded: a flared cuff, a back plate, three plates on each finger
and two on the thumb, each plate with a lighter top band and a dark edge. Frame 0 leans one way,
frame 7 the other; the menu (mainui-h9-update.patch, CMenuH9UpdateButton) plays 0 to 7 and back
in a second, then holds frame 0 for 0.6 s, beside Update Game when a newer build is out.

They live in ts\gfx\vgui\ of H9XASH (xash3d-h9-patches\overlay).

usage: python tools\make_wave_hand.py [out_dir ...]   (default: the overlay)
"""
import os
import sys

from PIL import Image, ImageDraw

SIDE = 64
BIG = 512  # drawn at 8x, then scaled down
FRAMES = 8
LEAN = 20.0  # degrees either side of upright
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DEFAULT_OUT = [
    os.path.join(ROOT, "xash3d-h9-patches", "overlay", "ts", "gfx", "vgui"),
]

EDGE = (34, 8, 58, 255)
BASE = (128, 56, 196, 255)
LIGHT = (176, 116, 236, 255)
DARK = (92, 36, 150, 255)


def s(v):
    """A length on the 64 px grid, in BIG pixels."""
    return v * BIG / SIDE


def plate(d, box, radius, tip=False):
    """One armour plate: a dark edge, the purple body, a lighter band across its top."""
    x0, y0, x1, y1 = box
    e = s(0.9)
    d.rounded_rectangle((x0 - e, y0 - e, x1 + e, y1 + e), radius=radius + e, fill=EDGE)
    d.rounded_rectangle(box, radius=radius, fill=BASE)
    band = (y1 - y0) * (0.45 if tip else 0.35)
    d.rounded_rectangle((x0 + s(0.6), y0 + s(0.5), x1 - s(0.6), y0 + band), radius=max(1, radius - s(0.6)), fill=LIGHT)
    d.rectangle((x0 + s(0.6), y1 - s(0.9), x1 - s(0.6), y1 - s(0.4)), fill=DARK)


def finger(d, x, top, bottom, w):
    """A finger of three plates from its tip (top) down to the knuckle (bottom)."""
    n = 3
    step = (bottom - top) / n
    for i in range(n):
        y0 = top + i * step
        plate(d, (x, y0, x + w, y0 + step - s(0.5)), s(2.2) if i == 0 else s(1.0), tip=(i == 0))


def hand(pivot):
    """The upright gauntlet on a BIG canvas, the wrist's middle at pivot."""
    img = Image.new("RGBA", (BIG, BIG), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    px, py = pivot

    # the thumb: two plates leaning out from the palm's lower left
    thumb = Image.new("RGBA", (BIG, BIG), (0, 0, 0, 0))
    dt = ImageDraw.Draw(thumb)
    tx, ty = px - s(9.5), py - s(25)
    plate(dt, (tx - s(3.2), ty - s(9), tx + s(3.2), ty - s(3.4)), s(2.2), tip=True)
    plate(dt, (tx - s(3.2), ty - s(3), tx + s(3.2), ty + s(4)), s(1.0))
    thumb = thumb.rotate(32, resample=Image.BICUBIC, center=(tx, ty + s(4)))
    img.alpha_composite(thumb)
    d = ImageDraw.Draw(img)

    # four fingers, the middle one longest, over the back plate's top edge
    w, gap = s(4.6), s(0.9)
    knuckle = py - s(23)
    tops = [py - s(42), py - s(45), py - s(43.5), py - s(38.5)]
    left = px - (4 * w + 3 * gap) / 2
    for i, top in enumerate(tops):
        x = left + i * (w + gap)
        finger(d, x, top, knuckle + s(1.5), w)

    # the back plate, with a raised ridge across the knuckles
    plate(d, (px - s(10.6), knuckle, px + s(10.6), py - s(7)), s(2.6))
    plate(d, (px - s(9.6), knuckle + s(0.6), px + s(9.6), knuckle + s(4.2)), s(1.4), tip=True)

    # the cuff: a flared trapezoid with a rim band
    top_w, bot_w = s(10.0), s(13.0)
    y0, y1 = py - s(7.5), py + s(4.5)
    e = s(0.9)
    d.polygon([(px - top_w - e, y0 - e), (px + top_w + e, y0 - e), (px + bot_w + e, y1 + e), (px - bot_w - e, y1 + e)], fill=EDGE)
    d.polygon([(px - top_w, y0), (px + top_w, y0), (px + bot_w, y1), (px - bot_w, y1)], fill=BASE)
    d.polygon([(px - top_w + s(0.6), y0 + s(0.5)), (px + top_w - s(0.6), y0 + s(0.5)), (px + top_w + s(0.4), y0 + s(3.2)), (px - top_w - s(0.4), y0 + s(3.2))], fill=LIGHT)
    d.rectangle((px - bot_w + s(0.4), y1 - s(2.6), px + bot_w - s(0.4), y1 - s(0.2)), fill=DARK)
    # rivets on the cuff
    for rx in (-s(6.5), 0, s(6.5)):
        r = s(0.9)
        cy = (y0 + y1) / 2 + s(0.6)
        d.ellipse((px + rx - r, cy - r, px + rx + r, cy + r), fill=EDGE)
    return img


def frames():
    pivot = (BIG / 2, BIG - s(14))
    upright = hand(pivot)
    out = []
    for i in range(FRAMES):
        # frame 0 leans right (clockwise), frame 7 left
        angle = -LEAN + 2 * LEAN * i / (FRAMES - 1)
        f = upright.rotate(angle, resample=Image.BICUBIC, center=pivot)
        box = f.getbbox()
        if box is None or box[0] <= 0 or box[1] <= 0 or box[2] >= BIG or box[3] >= BIG:
            raise SystemExit("frame %d touches the edge: %r" % (i, box))
        out.append(f.resize((SIDE, SIDE), Image.LANCZOS))
    return out


def main(argv):
    dirs = argv[1:] or DEFAULT_OUT
    pics = frames()
    for d in dirs:
        os.makedirs(d, exist_ok=True)
        for i, p in enumerate(pics):
            path = os.path.join(d, "h9_wave%d.tga" % i)
            p.save(path)
            print(path)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))

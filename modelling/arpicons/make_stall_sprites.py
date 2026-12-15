"""Makes the two sprites that show a market where a stall may stand (ARP_H9Stalls), to a player who carries a Market Stall:

    sprites/h9_stall_mark.spr   over the middle of a market: a stall's striped awning over its counter, bobbing, in a pulsing glow with
                                three sparks circling it. 16 frames, 64 x 64, played by the plugin at 10 a second (1.6 seconds a turn).
    sprites/h9_stall_edge.spr   the texture of the market's edge on the floor: a beam of glowing dashes that the game scrolls along it.
                                One frame, 32 across the beam by 64 along it (a beam lays 100 units of its length over the texture: a dash
                                of about 60 units, a gap of 40).

    python make_stall_sprites.py [--install]

Both are additive (SPR_ADDITIVE: black is nothing, light adds to the scene) with one palette, a ramp from H9's menu purple in the faint
glow to gold in the bright parts and warm white at the brightest, so a shape is drawn by how bright it is. The mark faces the viewer
(SPR_VP_PARALLEL), its middle at the entity's origin. out\\h9_stall_mark.png and out\\h9_stall_edge.png show them.
With --install the files are copied into ..\\..\\H9XASH\\ts\\sprites\\ and ..\\..\\ts\\sprites\\, which the build ships with the game."""
import math
import os
import shutil
import struct
import sys

from PIL import Image, ImageChops, ImageDraw, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", ".."))
OUTDIR = os.path.join(HERE, "out")
INSTALL = [os.path.join(ROOT, "H9XASH", "ts", "sprites"), os.path.join(ROOT, "ts", "sprites")]

SPR_VP_PARALLEL = 2
SPR_ADDITIVE = 1
SS = 4  # drawn this many times larger, then made small: smooth edges

MARK, FRAMES = 64, 16
EDGE_W, EDGE_L = 32, 64


def ramp():
    """256 colours by brightness: black, the menu purple, gold, warm white."""
    stops = [(0, (0, 0, 0)), (70, (70, 26, 130)), (140, (150, 70, 210)), (200, (255, 180, 70)), (255, (255, 244, 214))]
    pal = []
    for i in range(256):
        for (a, ca), (b, cb) in zip(stops, stops[1:]):
            if a <= i <= b:
                t = (i - a) / (b - a)
                pal.append(tuple(round(ca[k] + (cb[k] - ca[k]) * t) for k in range(3)))
                break
    return pal


def mark_frame(f):
    """One frame of the market's mark, as brightness 0..255."""
    n = MARK * SS
    phase = f / FRAMES
    pulse = math.sin(phase * 2 * math.pi)

    # the glow: a soft round light that breathes
    glow = Image.new("L", (n, n), 0)
    g = ImageDraw.Draw(glow)
    r = n * (0.30 + 0.03 * pulse)
    c = n / 2
    g.ellipse((c - r, c - r, c + r, c + r), fill=round(120 + 30 * pulse))
    glow = glow.filter(ImageFilter.GaussianBlur(n * 0.10))

    # the stall: an awning in four stripes with a scalloped hem, two posts, a counter; bobbing a little
    icon = Image.new("L", (n, n), 0)
    d = ImageDraw.Draw(icon)
    u = n / 64
    bob = 1.6 * u * pulse
    top, hem = 17 * u + bob, 29 * u + bob
    left, right = 15 * u, 49 * u
    stripes = 4
    for k in range(stripes):
        x0 = left + (right - left) * k / stripes
        x1 = left + (right - left) * (k + 1) / stripes
        # the roof slopes out to the hem
        t0, t1 = x0 - 2 * u * (1 - 2 * k / stripes), x1 - 2 * u * (1 - 2 * (k + 1) / stripes)
        d.polygon([(x0 + 2 * u, top), (x1 + 2 * u, top), (t1 + 2 * u, hem), (t0 + 2 * u, hem)], fill=245 if k % 2 == 0 else 125)
        # its scallop
        w = x1 - x0
        d.pieslice((t0 + 2 * u, hem - w / 2, t1 + 2 * u, hem + w / 2), 0, 180, fill=245 if k % 2 == 0 else 125)
    d.rectangle((left + 3 * u, hem + 2 * u, left + 5 * u, 46 * u + bob), fill=200)
    d.rectangle((right - 1 * u, hem + 2 * u, right + 1 * u, 46 * u + bob), fill=200)
    d.rectangle((left, 40 * u + bob, right + 4 * u, 44 * u + bob), fill=235)
    # goods on the counter
    for k, x in enumerate((21, 28, 35, 42)):
        h = (3, 4.5, 3.5, 4)[k] * u
        d.rectangle((x * u, 40 * u + bob - h, (x + 4) * u, 40 * u + bob), fill=215)
    # an arrow under it, pointing down at the floor
    ay = 50 * u + 1.2 * bob
    d.polygon([(26 * u, ay), (38 * u, ay), (32 * u, ay + 6 * u)], fill=230)

    # three sparks circling the stall
    sparks = Image.new("L", (n, n), 0)
    s = ImageDraw.Draw(sparks)
    for k in range(3):
        a = 2 * math.pi * (phase + k / 3)
        x, y = c + math.cos(a) * 24 * u, c + math.sin(a) * 9 * u - 1 * u
        rr = (2.2 + 0.8 * math.sin(a * 2)) * u
        s.ellipse((x - rr, y - rr, x + rr, y + rr), fill=255)
    sparks = sparks.filter(ImageFilter.GaussianBlur(0.8 * u))

    out = ImageChops.add(ImageChops.add(glow, icon), sparks)
    return out.resize((MARK, MARK), Image.LANCZOS)


def edge_frame():
    """The edge's texture: across the beam (x) a bright core with a soft falloff, along it (y) dashes that fade in and out."""
    im = Image.new("L", (EDGE_W, EDGE_L), 0)
    px = []
    for y in range(EDGE_L):
        along = y / EDGE_L
        # a dash from 0 to 0.6 of the texture, its ends faded over 0.08, then a faint gap
        fade = min(along / 0.08, (0.6 - along) / 0.08) if along < 0.6 else 0.0
        dash = 0.12 + 0.88 * max(0.0, min(1.0, fade))
        for x in range(EDGE_W):
            across = (x + 0.5) / EDGE_W * 2 - 1
            core = math.exp(-(across * 3.2) ** 2)
            px.append(round(255 * min(1.0, core * dash)))
    im.putdata(px)
    return im


def spr(frames, w, h, kind, radius):
    pal = ramp()
    out = bytearray(b"IDSP") + struct.pack("<iii", 2, kind, SPR_ADDITIVE) + struct.pack("<f", radius)
    out += struct.pack("<iii", w, h, len(frames)) + struct.pack("<f", 0.0) + struct.pack("<i", 0) + struct.pack("<h", 256)
    for c in pal:
        out += bytes(c)
    for im in frames:
        out += struct.pack("<i", 0) + struct.pack("<iiii", -w // 2, h // 2, w, h) + im.tobytes()
    return bytes(out), pal


def preview(frames, pal, path, scale):
    w, h = frames[0].size
    sheet = Image.new("RGB", (w * scale * len(frames), h * scale), (0, 0, 0))
    lut = [c for rgb in pal for c in rgb]
    for i, im in enumerate(frames):
        p = im.copy()
        p = p.convert("P")
        p.putpalette(lut)
        sheet.paste(p.convert("RGB").resize((w * scale, h * scale), Image.NEAREST), (i * w * scale, 0))
    sheet.save(path)


def main():
    os.makedirs(OUTDIR, exist_ok=True)
    marks = [mark_frame(f) for f in range(FRAMES)]
    data, pal = spr(marks, MARK, MARK, SPR_VP_PARALLEL, math.hypot(MARK / 2, MARK / 2))
    open(os.path.join(OUTDIR, "h9_stall_mark.spr"), "wb").write(data)
    preview(marks, pal, os.path.join(OUTDIR, "h9_stall_mark.png"), 3)
    edge = [edge_frame()]
    data2, _ = spr(edge, EDGE_W, EDGE_L, SPR_VP_PARALLEL, math.hypot(EDGE_W / 2, EDGE_L / 2))
    open(os.path.join(OUTDIR, "h9_stall_edge.spr"), "wb").write(data2)
    preview(edge, pal, os.path.join(OUTDIR, "h9_stall_edge.png"), 4)
    print("h9_stall_mark.spr: %d bytes, %d frames of %d x %d; h9_stall_edge.spr: %d bytes" % (len(data), FRAMES, MARK, MARK, len(data2)))
    if "--install" in sys.argv:
        for d in INSTALL:
            for name in ("h9_stall_mark.spr", "h9_stall_edge.spr"):
                shutil.copyfile(os.path.join(OUTDIR, name), os.path.join(d, name))
            print("installed into", d)


if __name__ == "__main__":
    main()

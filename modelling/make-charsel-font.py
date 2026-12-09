"""The character screen's letters: Rajdhani (the website's font, OFL) baked into one sprite, and a table of where each letter is.
Sprite format 2 (index alpha): each byte is how much of the pixel the letter covers, the colour is the last palette entry."""
import os, struct
from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
FONTS = os.path.join(HERE, "..", "havoc9.org", "assets", "fonts")
SPR = os.path.join(HERE, "..", "H9XASH", "ts", "sprites", "h9", "charsel.spr")
HDR = os.path.join(HERE, "..", "reTS", "cl_dll", "ms", "ms_charsel_font.h")
SIZE = 512
img = Image.new("L", (SIZE, SIZE), 0)
d = ImageDraw.Draw(img)
d.rectangle([0, 0, 15, 15], fill=255)  # a solid block: what is drawn without letters takes its texture here
x, y, row = 20, 2, 0
out = []
for name, px in (("Rajdhani-700.woff2", 40), ("Rajdhani-600.woff2", 28)):
    f = ImageFont.truetype(os.path.join(FONTS, name), px)
    asc, desc = f.getmetrics()
    cap = f.getbbox("H")
    glyphs = []
    for c in range(32, 127):
        ch = chr(c)
        b = f.getbbox(ch)
        w, h = max(0, b[2] - b[0]), max(0, b[3] - b[1])
        if x + w + 3 > SIZE:
            x, y, row = 2, y + row + 3, 0
        if w and h:
            d.text((x - b[0], y - b[1]), ch, font=f, fill=255)
        glyphs.append((x, y, w, h, b[0], b[1], f.getlength(ch)))
        x += w + 3
        row = max(row, h)
    out.append((px, cap[1], cap[3], glyphs))
    x, y, row = 2, y + row + 3, 0
assert y < 258, y
# soft shapes, each a picture of how bright it is: the beam, a round glow, a ring, a fade from top to foot
import math, random
random.seed(9)
px_ = img.load()


def shape(x0, y0, w, h, f):
    for j in range(h):
        for i in range(w):
            v = f((i + 0.5) / w, (j + 0.5) / h) * 255
            px_[x0 + i, y0 + j] = max(0, min(255, int(v + random.random()))) if v > 0 else 0  # dithered: no bands


def beam(u, v):
    half = (0.34 + 0.62 * v) * 0.5
    t = (u - 0.5) / half
    if abs(t) >= 1:
        return 0
    rise = min(1, v / 0.35)
    return (1 - t * t) ** 2 * (rise * rise * (3 - 2 * rise)) * (1 - 0.35 * v)


def glow(u, v):
    r = math.hypot(u - 0.5, v - 0.5) * 2
    return (1 - r * r) ** 2 if r < 1 else 0


def ring(u, v):
    r = math.hypot(u - 0.5, v - 0.5) * 2
    return min(1, math.exp(-((r - 0.84) / 0.018) ** 2) + 0.45 * math.exp(-((r - 0.84) / 0.06) ** 2)) if r < 1 else 0


shape(2, 260, 120, 250, beam)
shape(126, 260, 160, 160, glow)
shape(290, 260, 220, 220, ring)
shape(126, 424, 16, 84, lambda u, v: 1 - v)
os.makedirs(os.path.dirname(SPR), exist_ok=True)
with open(SPR, "wb") as s:
    s.write(b"IDSP" + struct.pack("<iiifiiifi", 2, 2, 2, SIZE * 0.71, SIZE, SIZE, 1, 0.0, 0))
    s.write(struct.pack("<h", 256) + bytes([255, 255, 255]) * 256)
    s.write(struct.pack("<iiiii", 0, -SIZE // 2, SIZE // 2, SIZE, SIZE) + img.tobytes())
with open(HDR, "w", newline="\n") as h:
    h.write("// The letters of sprites/h9/charsel.spr (Rajdhani, SIL Open Font License), made by make_font.py. ASCII only.\n#pragma once\n\n")
    h.write("struct CharselGlyph\n{\n\tshort x, y, w, h, ox, oy;\n\tfloat advance;\n};\n")
    h.write("struct CharselFont\n{\n\tint px, capTop, capBottom; // the size baked; the top and the foot of a capital\n\tCharselGlyph g[95];\n};\n")
    h.write("const int CHARSEL_ATLAS = %d;\nconst CharselFont g_charselFonts[2] = {\n" % SIZE)
    for px, top, bot, gl in out:
        h.write("\t{%d, %d, %d, {\n" % (px, top, bot))
        for g in gl:
            h.write("\t\t{%d, %d, %d, %d, %d, %d, %.2ff},\n" % g)
        h.write("\t}},\n")
    h.write("};\n")
print("atlas rows used", y)

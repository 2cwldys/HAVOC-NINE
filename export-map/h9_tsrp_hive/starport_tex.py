"""The starport's own textures, made here (nothing to license): lamps, signs, the landing pad and its paint. Raw RGB for starport_wad.mjs, PNG to look at."""
import math, os, random
from PIL import Image, ImageDraw, ImageFilter, ImageFont, ImageChops
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "out", "starport_tex", "")
os.makedirs(OUT, exist_ok=True)
names = []


def noise(w, h, step, seed):
    r = random.Random(seed)
    a, b = max(2, w // step), max(2, h // step)
    cells = [[r.randrange(256) for _ in range(a)] for _ in range(b)]
    big = Image.new("L", (a + 2, b + 2))   # wraps round, so the picture tiles
    big.putdata([cells[(y - 1) % b][(x - 1) % a] for y in range(b + 2) for x in range(a + 2)])
    return big.resize((w * (a + 2) // a, h * (b + 2) // b), Image.BICUBIC).crop((w // a, h // b, w // a + w, h // b + h))


def mix(w, h, seed, parts):
    out = [0.0] * (w * h)
    for step, k in parts:
        for i, v in enumerate(noise(w, h, step, seed + step).getdata()):
            out[i] += (v - 128) * k
    return out


def grain(img, seed, parts):
    n = mix(*img.size, seed, parts)
    img.putdata([tuple(max(0, min(255, int(c + d))) for c in p) for p, d in zip(img.getdata(), n)])
    return img


def save(img, name):
    img = img.convert("RGB")
    open(OUT + name + ".rgb", "wb").write(img.tobytes())
    img.save(OUT + name.replace("~", "_") + ".png")
    names.append("%s %d %d" % (name, *img.size))


# the pad: dark plates of heat-proof concrete, scorched
pad = Image.new("RGB", (256, 256), (74, 76, 80))
grain(pad, 1, [(64, 0.10), (16, 0.09), (4, 0.07), (1, 0.06)])
d = ImageDraw.Draw(pad)
for at in (0, 128):
    d.line([(at, 0), (at, 255)], fill=(38, 39, 42), width=2); d.line([(at + 2, 0), (at + 2, 255)], fill=(98, 100, 104))
    d.line([(0, at), (255, at)], fill=(38, 39, 42), width=2); d.line([(0, at + 2), (255, at + 2)], fill=(98, 100, 104))
for cx in (14, 114, 142, 242):
    for cy in (14, 114, 142, 242):
        d.ellipse([cx - 3, cy - 3, cx + 3, cy + 3], fill=(46, 47, 50), outline=(104, 106, 110))
save(pad, "h9p_pad")


def worn(img, seed, under):
    """paint that the years have scraped: where the noise is high the plate shows"""
    n = mix(*img.size, seed, [(16, 0.6), (4, 0.6), (1, 0.4)])
    q = under.resize(img.size) if under.size != img.size else under
    img.putdata([b if v > 74 else tuple(int(x * 0.86 + y * 0.14) for x, y in zip(a, b)) for a, b, v in zip(img.getdata(), q.getdata(), n)])
    return grain(img, seed + 9, [(16, 0.08), (2, 0.06)])


line = Image.new("RGB", (64, 64), (206, 160, 44))
save(worn(line, 3, pad.crop((20, 20, 84, 84))), "h9p_line")
hz = Image.new("RGB", (64, 64), (34, 34, 36))
d = ImageDraw.Draw(hz)
for k in range(-2, 4):
    d.polygon([(k * 64, 64), (k * 64 + 32, 64), (k * 64 + 96, 0), (k * 64 + 64, 0)], fill=(210, 164, 40))
save(worn(hz, 4, pad.crop((20, 20, 84, 84))), "h9p_hazard")
bold = lambda s: ImageFont.truetype("C:/Windows/Fonts/bahnschrift.ttf", s)


def text(img, at, words, size, fill, wide=1.0):
    f = bold(size)
    f.set_variation_by_axes([700, 100]) if hasattr(f, "set_variation_by_axes") else None
    box = f.getbbox(words)
    w, h = box[2] - box[0], box[3] - box[1]
    m = Image.new("L", (w + 4, h + 4))
    ImageDraw.Draw(m).text((2 - box[0], 2 - box[1]), words, font=f, fill=255)
    m = m.resize((int(m.width * wide), m.height), Image.LANCZOS)
    x, y = int(at[0] - m.width / 2), int(at[1] - m.height / 2)
    layer = Image.new("RGB", img.size, fill)
    full = Image.new("L", img.size)
    full.paste(m, (x, y))
    img.paste(layer, (0, 0), full)
    return full


for n in "12":
    num = pad.copy()
    text(num, (128, 128), n, 250, (206, 160, 44), 1.15)
    save(worn(num, 20 + int(n), pad), "h9p_num" + n)


def sign(name, w, h, words, colour, size, under=None):
    """a lit panel: dark glass in a steel frame, glowing letters"""
    img = grain(Image.new("RGB", (w, h), (16, 18, 24)), 30, [(8, 0.03)])
    glow = Image.new("RGB", (w, h))
    text(glow, (w / 2, h / 2 - (h * 0.07 if under else 0)), words, size, colour)
    if under:
        text(glow, (w / 2, h * 0.83), under, int(size * 0.24), tuple(int(c * 0.8) for c in colour))
    img = ImageChops.add(ImageChops.add(img, glow.filter(ImageFilter.GaussianBlur(7))), glow)
    core = glow.convert("L").point(lambda v: 90 if v > 150 else 0).filter(ImageFilter.GaussianBlur(1.2))
    img = ImageChops.add(img, Image.merge("RGB", [core] * 3))
    d = ImageDraw.Draw(img)
    for i, c in enumerate(((70, 74, 80), (112, 118, 126), (84, 88, 96), (30, 32, 36))):
        d.rectangle([i, i, w - 1 - i, h - 1 - i], outline=c)
    save(img, name)


sign("~h9p_bay1", 256, 128, "BAY 1", (255, 150, 40), 86, "KEEP CLEAR OF THE PAD")
sign("~h9p_bay2", 256, 128, "BAY 2", (60, 190, 255), 86, "KEEP CLEAR OF THE PAD")
sign("~h9p_port", 256, 64, "STARPORT", (90, 220, 255), 46)
sign("~h9p_desk", 128, 32, "SPACEDOCK", (255, 190, 90), 20)
sign("~h9p_city", 256, 64, "PARADISE CITY", (200, 120, 255), 32)


def lamp(name, w, h, edge, core, bars):
    img = Image.new("RGB", (w, h))
    px = []
    for y in range(h):
        for x in range(w):
            u, v = min(x, w - 1 - x) / (w / 2), min(y, h - 1 - y) / (h / 2)
            k = max(0.0, min(1.0, min(u * w / h if w > h else u, v * h / w if h > w else v) * 2.6))
            px.append(tuple(int(a + (b - a) * k) for a, b in zip(edge, core)))
    img.putdata(px)
    d = ImageDraw.Draw(img)
    for b in range(1, bars):
        d.line([(w * b // bars, 0), (w * b // bars, h)], fill=tuple(int(c * 0.45) for c in core), width=2)
    d.rectangle([0, 0, w - 1, h - 1], outline=(40, 42, 46))
    d.rectangle([1, 1, w - 2, h - 2], outline=(90, 94, 100))
    save(img, name)


lamp("~h9p_flood", 64, 64, (150, 176, 200), (250, 253, 255), 4)
lamp("~h9p_warm", 64, 32, (196, 120, 40), (255, 232, 186), 2)
lamp("~h9p_strip", 64, 16, (20, 90, 150), (170, 236, 255), 1)

def glass(name, n):
    """a clear pane: a dark even tint, two soft reflections across it that go on from tile to tile"""
    def band(u, at, width):
        d = abs(u - at)
        d = min(d, 1 - d) / width
        return 0 if d >= 1 else (0.5 + 0.5 * math.cos(d * math.pi)) ** 1.5
    img = Image.new("RGB", (n, n))
    px = []
    for y in range(n):
        for x in range(n):
            u = (x + y) / n % 1
            k = (band(u, 0.3, 0.16) * 0.5 + band(u, 0.47, 0.04) * 0.4 + band(u, 0.86, 0.1) * 0.24) * (0.72 + 0.28 * math.sin((x - y) * 2 * math.pi / n + 1.1))
            px.append(tuple(int(a + (b - a) * k) for a, b in zip((52, 74, 80), (214, 230, 236))))
    img.putdata(px)
    save(img, name)


glass("h9p_glass", 256)
open(OUT + "list.txt", "w").write("\n".join(names))
sheet = Image.new("RGB", (1040, 560), (60, 60, 60))
x = y = 8; row = 0
for n in names:
    p = Image.open(OUT + n.split()[0].replace("~", "_") + ".png")
    if x + p.width > 1032:
        x, y, row = 8, y + row + 8, 0
    sheet.paste(p, (x, y)); x += p.width + 8; row = max(row, p.height)
sheet.save(OUT + "_all.png")

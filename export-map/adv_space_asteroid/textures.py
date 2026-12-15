"""The asteroid's own textures, made here (nothing to license): its rock and dust, the six crystals, the bays' numbers and the signs.
Raw RGB for wad.mjs, PNG to look at.
    node sources.mjs && python textures.py && node wad.mjs"""
import math, os, random
from PIL import Image, ImageDraw, ImageFilter, ImageFont, ImageChops

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "out", "textures", "")
os.makedirs(OUT, exist_ok=True)
names = []
FONT = "C:/Windows/Fonts/bahnschrift.ttf"


def lattice(step, size, seed):
    """smooth noise 0..1 that tiles, `step` cells across"""
    r = random.Random(seed * 7919 + step)
    g = [[r.random() for _ in range(step)] for _ in range(step)]
    out = []
    for y in range(size):
        v = y / size * step
        j = int(v); fv = v - j; fv = fv * fv * (3 - 2 * fv)
        a, b = g[j % step], g[(j + 1) % step]
        row = []
        for x in range(size):
            u = x / size * step
            i = int(u); fu = u - i; fu = fu * fu * (3 - 2 * fu)
            p = a[i % step] + (a[(i + 1) % step] - a[i % step]) * fu
            q = b[i % step] + (b[(i + 1) % step] - b[i % step]) * fu
            row.append(p + (q - p) * fv)
        out.append(row)
    return out


def layers(size, seed, parts, ridged=False):
    out = [[0.0] * size for _ in range(size)]
    total = sum(k for _, k in parts)
    for step, k in parts:
        n = lattice(step, size, seed)
        for y in range(size):
            for x in range(size):
                v = n[y][x]
                if ridged:
                    v = 1 - abs(2 * v - 1)
                out[y][x] += v * k / total
    return out


def stretch(f):
    """a field's values spread over 0..1"""
    flat = sorted(v for row in f for v in row)
    lo, hi = flat[len(flat) // 50], flat[-len(flat) // 50]
    return [[max(0.0, min(1.0, (v - lo) / (hi - lo))) for v in row] for row in f]


def save(img, name):
    img = img.convert("RGB")
    open(OUT + name + ".rgb", "wb").write(img.tobytes())
    img.save(OUT + name.replace("~", "_") + ".png")
    names.append("%s %d %d" % (name, *img.size))


SRC = os.path.join(os.path.dirname(os.path.abspath(__file__)), "out", "sources", "")
SIZES = {l.split()[0]: tuple(int(v) for v in l.split()[1:]) for l in open(SRC + "list.txt")}


def stone(name, source, dark, light, gamma=1.0, pits=0, seed=1):
    """a rock picture of The Specialists' own .wad (sources.mjs) in two colours of ours; `pits`: small craters pressed into it"""
    w, h = SIZES[source]
    grey = Image.frombytes("RGB", (w, h), open(SRC + source + ".rgb", "rb").read()).convert("L")
    flat = sorted(grey.getdata())
    lo, hi = flat[len(flat) // 100], flat[-len(flat) // 100]
    f = [max(0.0, min(1.0, (v - lo) / (hi - lo))) ** gamma for v in grey.getdata()]
    if pits:
        r, bump = random.Random(seed), [0.0] * (w * h)
        for _ in range(pits):
            cx, cy, rad = r.randrange(w), r.randrange(h), r.choice((2, 2, 3, 3, 4, 6, 10, 16))
            for dy in range(-rad * 2, rad * 2 + 1):
                for dx in range(-rad * 2, rad * 2 + 1):
                    d = math.hypot(dx, dy) / rad
                    if d < 1.5:
                        k = (d * d - 1) if d < 1 else (1.5 - d) * (d - 1) * 4
                        bump[(cy + dy) % h * w + (cx + dx) % w] += k * rad * 0.35
        f = [max(0.0, min(1.0, f[y * w + x] * 0.8 + 0.1 + (bump[y * w + x] - bump[(y + 1) % h * w + (x + 1) % w]) * -0.55)) for y in range(h) for x in range(w)]
    img = Image.new("RGB", (w, h))
    img.putdata([tuple(int(a + (b - a) * v) for a, b in zip(dark, light)) for v in f])
    # sides of a power of two: the engine scales others itself (softer), and a WebGL viewer cannot repeat them
    up = lambda n: 1 << (n - 1).bit_length()
    if (up(w), up(h)) != (w, h):
        img = img.resize((up(w), up(h)), Image.LANCZOS)
    save(img, name)


# the surface: near-black regolith with small craters, and its cliffs
stone("as_dust", "dusty1", (20, 20, 24), (70, 68, 71), 1.2, pits=46, seed=3)
stone("as_cliff", "snowrocks", (10, 10, 14), (82, 79, 83), 1.15)
# the mine, a colour for each level
stone("as_rock1", "rocks4", (16, 14, 13), (138, 124, 108), 1.0)
stone("as_floor1", "dusty1", (38, 34, 30), (104, 92, 78), 1.1, pits=20, seed=5)
stone("as_rock2", "rocks3", (20, 11, 10), (140, 82, 66), 1.1)
stone("as_floor2", "redground", (28, 17, 15), (112, 70, 56), 1.1)
stone("as_rock3", "snowrocks", (12, 11, 24), (108, 98, 158), 1.2)
stone("as_floor3", "dusty1", (28, 26, 42), (82, 76, 116), 1.1, pits=24, seed=9)


def crystal(name, dark, mid, hot, seed):
    """tall cut facets, each its own tone with a gleam down it, their edges bright; it tiles"""
    n, r = 128, random.Random(seed)
    pts = [(r.random() * n, r.random() * n, r.random(), r.uniform(-1, 1)) for _ in range(15)]
    px = []
    for y in range(n):
        for x in range(n):
            best = []
            for px0, py0, tone, lean in pts:
                dx, dy = (x - px0 + n / 2) % n - n / 2, (y - py0 + n / 2) % n - n / 2
                best.append((math.hypot(dx * 1.0 + dy * 0.22, dy * 0.36), tone, dx * lean))
            best.sort()
            edge = max(0.0, 1 - (best[1][0] - best[0][0]) / 2.2)
            v = 0.10 + 0.62 * best[0][1] + best[0][2] * 0.018
            c = [a + (b - a) * max(0, min(1, v * 1.25)) for a, b in zip(dark, mid)]
            c = [a + (b - a) * min(1, 0.62 * edge + max(0, v - 0.62) * 1.1) for a, b in zip(c, hot)]
            px.append(tuple(int(max(0, min(255, q))) for q in c))
    img = Image.new("RGB", (n, n)); img.putdata(px)
    save(img, name)


crystal("~as_quartz", (70, 80, 98), (176, 192, 212), (255, 255, 255), 1)
crystal("~as_azurite", (2, 22, 96), (30, 106, 240), (190, 230, 255), 2)
crystal("~as_verdite", (2, 60, 30), (30, 196, 98), (200, 255, 215), 3)
crystal("~as_aurite", (96, 52, 2), (240, 168, 30), (255, 244, 190), 4)
crystal("~as_pyrope", (84, 2, 8), (230, 32, 30), (255, 190, 170), 5)
crystal("~as_voidstone", (34, 4, 78), (146, 50, 236), (236, 205, 255), 6)


def text(img, at, words, size, colour):
    f = ImageFont.truetype(FONT, size)
    f.set_variation_by_name("Bold")
    ImageDraw.Draw(img).text(at, words, font=f, fill=colour, anchor="mm")


def sign(name, w, h, words, colour, size, under=None):
    img = Image.new("RGB", (w, h), tuple(int(c * 0.07) + 8 for c in colour))
    glow = Image.new("RGB", (w, h))
    text(glow, (w / 2, h / 2 - (h * 0.12 if under else 0)), words, size, colour)
    if under:
        text(glow, (w / 2, h * 0.80), under, 18 if size > 80 else 14, tuple(int(c * 0.85) for c in colour))
    img = ImageChops.add(ImageChops.add(img, glow.filter(ImageFilter.GaussianBlur(6))), glow)
    core = glow.convert("L").point(lambda v: 80 if v > 150 else 0).filter(ImageFilter.GaussianBlur(1.1))
    img = ImageChops.add(img, Image.merge("RGB", [core] * 3))
    d = ImageDraw.Draw(img)
    for i, c in enumerate(((70, 74, 80), (112, 118, 126), (84, 88, 96), (30, 32, 36))):
        d.rectangle([i, i, w - 1 - i, h - 1 - i], outline=c)
    save(img, name)


AMBER, CYAN, RED, GREEN, VIOLET = (255, 160, 50), (80, 205, 255), (255, 70, 50), (90, 255, 130), (190, 110, 255)
sign("~as_bay3", 256, 128, "BAY 3", (255, 150, 40), 86, "KEEP CLEAR OF THE PAD")
sign("~as_bay4", 256, 128, "BAY 4", (60, 190, 255), 86, "KEEP CLEAR OF THE PAD")
sign("~as_station", 256, 64, "CINDER STATION", CYAN, 29)
sign("~as_gate", 256, 64, "ADVENTURE GATE", VIOLET, 28)
sign("~as_desk", 256, 64, "DOCK MASTER", AMBER, 36)
sign("~as_mine", 256, 64, "DEEP MINE", AMBER, 44)
sign("~as_bays", 256, 64, "LANDING BAYS", CYAN, 34)
sign("~as_vacuum", 256, 64, "VACUUM", RED, 34, "SEAL YOUR SUIT")
sign("~as_air", 256, 64, "PRESSURISED", GREEN, 34, "AIR IN HERE")
sign("~as_level1", 256, 64, "LEVEL 1", AMBER, 32, "THE GALLERIES")
sign("~as_level2", 256, 64, "LEVEL 2", RED, 32, "THE RIFT")
sign("~as_level3", 256, 64, "LEVEL 3", VIOLET, 32, "THE HEART")
sign("~as_lift", 256, 64, "LIFT", GREEN, 34, "TO THE SURFACE")


def number(name, words):
    """the pad's plates with a worn painted number, as the hive's h9p_num1 and 2"""
    base = layers(256, 77, [(4, 1), (16, 0.6), (64, 0.8)])
    img = Image.new("RGB", (256, 256))
    img.putdata([tuple(int(c * (0.72 + 0.5 * base[y][x])) for c in (74, 76, 80)) for y in range(256) for x in range(256)])
    d = ImageDraw.Draw(img)
    for k in (0, 128):
        d.line([(k, 0), (k, 255)], fill=(34, 35, 38), width=2); d.line([(0, k), (255, k)], fill=(34, 35, 38), width=2)
    mask = Image.new("L", (256, 256)); text(mask, (128, 132), words, 230, 255)
    worn = stretch(layers(256, 78, [(16, 1), (64, 1)], False))
    m = mask.load()
    for y in range(256):
        for x in range(256):
            if m[x, y] > 128 and worn[y][x] > 0.24:
                k = 0.7 + 0.4 * worn[y][x]
                img.putpixel((x, y), (int(200 * k), int(152 * k), int(36 * k)))
    save(img, name)


number("as_num3", "3")
number("as_num4", "4")

open(OUT + "list.txt", "w").write("\n".join(names))
sheet = Image.new("RGB", (1330, 1200), (60, 60, 60))
x = y = 8; row = 0
for n in names:
    p = Image.open(OUT + n.split()[0].replace("~", "_") + ".png")
    if x + p.width > 1322:
        x, y, row = 8, y + row + 8, 0
    sheet.paste(p, (x, y)); x += p.width + 8; row = max(row, p.height)
sheet.crop((0, 0, 1330, y + row + 8)).save(OUT + "_all.png")
print(len(names), "textures")

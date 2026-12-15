"""The safe asteroid's own textures, made here (nothing to license): its signs and the hangar's forcefield. The rock, the crystals and the
bays' numbers are the dangerous asteroid's (../adv_space_asteroid/h9asteroid.wad), the pads and the glass the hive's (h9port.wad).
Raw RGB for wad.mjs, PNG to look at.
    python textures.py && node wad.mjs"""
import math, os
from PIL import Image, ImageDraw, ImageFilter, ImageFont, ImageChops

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "out", "textures", "")
os.makedirs(OUT, exist_ok=True)
names = []
FONT = "C:/Windows/Fonts/bahnschrift.ttf"


def save(img, name):
    img = img.convert("RGB")
    open(OUT + name + ".rgb", "wb").write(img.tobytes())
    img.save(OUT + name.replace("~", "_").replace("+", "_") + ".png")
    names.append("%s %d %d" % (name, *img.size))


def text(img, at, words, size, colour):
    f = ImageFont.truetype(FONT, size)
    f.set_variation_by_name("Bold")
    ImageDraw.Draw(img).text(at, words, font=f, fill=colour, anchor="mm")


def sign(name, w, h, words, colour, size, under=None):
    """a lit sign as the dangerous asteroid's: the words glow on a dark plate in a steel frame"""
    if not size:  # 0: the largest that fits on one line, 14 clear of each side (the mines' signs)
        size = 40
        while size > 10:
            f = ImageFont.truetype(FONT, size); f.set_variation_by_name("Bold")
            if f.getlength(words) <= w - 28: break
            size -= 1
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


AMBER, CYAN, RED, GREEN, WHITE, BLUE = (255, 160, 50), (80, 205, 255), (255, 70, 50), (90, 255, 130), (225, 235, 255), (60, 140, 255)
sign("~sa_station", 256, 64, "STONEHAVEN STATION", CYAN, 22, "MSR MINING BASE")
sign("~sa_hangar", 256, 64, "HANGAR", CYAN, 38, "LANDING BAYS 1 - 4")
sign("~sa_security", 256, 64, "MSR SECURITY", RED, 33)
sign("~sa_medbay", 256, 64, "MED BAY", GREEN, 40)
sign("~sa_canteen", 256, 64, "CANTEEN", AMBER, 40)
sign("~sa_storage", 256, 64, "STORAGE", AMBER, 40, "LOADING AREA")
sign("~sa_gallery1", 256, 64, "MINE 1 · The Quartz Caves", WHITE, 0)
sign("~sa_gallery2", 256, 64, "MINE 2 · The Azurite Seam", BLUE, 0)
sign("~sa_gallery3", 256, 64, "MINE 3 · The Deep Seam", AMBER, 0)


def field(frame, frames=4):
    """the hangar's forcefield: a faint blue lattice of hexagons with a bright band that runs over it, one picture of four (+0 to +3: the engine
    plays them in turn). Black is nothing: it is drawn added to what is behind it (rendermode 5)"""
    n, img = 128, Image.new("RGB", (128, 128))
    px = []
    for y in range(n):
        for x in range(n):
            # the distance to the nearest edge of a hexagon of a lattice 32 across that tiles in 128
            q, r = x / 32.0, y / 32.0
            best = 9.0
            for j in range(-1, 6):
                for i in range(-1, 6):
                    cx, cy = i + (0.5 if j % 2 else 0.0), j
                    d = math.hypot(q - cx, (r - cy) * 1.12)
                    best = min(best, d)
            edge = max(0.0, 1 - abs(best - 0.5) / 0.08)
            band = 0.5 + 0.5 * math.cos(2 * math.pi * ((x + y) / n - frame / frames))
            v = 0.10 + 0.20 * band + edge * (0.35 + 0.45 * band)
            px.append(tuple(int(min(255, c * v)) for c in (70, 170, 255)))
    img.putdata(px)
    save(img, "+%dsa_field" % frame)


for k in range(4):
    field(k)

open(OUT + "list.txt", "w").write("\n".join(names))
print(len(names), "textures")

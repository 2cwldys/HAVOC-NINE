"""The derelict's own textures, made here (nothing to license): rusted hull plating, deck plate, bulkheads, hazard trim, crates,
the dim emergency lamps' faces and the stencilled signs. Raw RGB for wad.mjs, PNG to look at.
    python textures.py && node wad.mjs"""
import os, random
from PIL import Image, ImageDraw, ImageFilter, ImageFont, ImageChops

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "out", "textures", "")
os.makedirs(OUT, exist_ok=True)
names = []
FONT = "C:/Windows/Fonts/bahnschrift.ttf"


def save(img, name):
    img = img.convert("RGB")
    open(OUT + name + ".rgb", "wb").write(img.tobytes())
    img.save(OUT + name.replace("~", "_") + ".png")
    names.append("%s %d %d" % (name, *img.size))


def noise(size, seed, blur):
    """grey noise that tiles: drawn three times as large, blurred, and its middle taken"""
    r = random.Random(seed)
    w, h = size
    big = Image.new("L", (w * 3, h * 3))
    tile = Image.new("L", (w, h))
    tile.putdata([r.randrange(256) for _ in range(w * h)])
    for i in range(3):
        for j in range(3):
            big.paste(tile, (i * w, j * h))
    big = big.filter(ImageFilter.GaussianBlur(blur))
    out = big.crop((w, h, 2 * w, 2 * h))
    lo, hi = out.getextrema()
    return out.point(lambda v: int((v - lo) * 255 / max(1, hi - lo)))


def rusted(base, size, seed, rust=0.55, grime=0.5):
    """a metal colour with rust blooms and grime over it"""
    w, h = size
    img = Image.new("RGB", size, base)
    fine = noise(size, seed, 1.2)
    blooms = noise(size, seed + 1, 6).point(lambda v: 255 if v > 255 * (1 - rust * 0.6) else int(v * 0.35))
    blooms = blooms.filter(ImageFilter.GaussianBlur(1.5))
    rustc = Image.new("RGB", size, (112, 52, 26))
    img = Image.composite(rustc, img, blooms)
    shade = noise(size, seed + 2, 3).point(lambda v: int(150 + v * 0.42))
    img = ImageChops.multiply(img, Image.merge("RGB", [shade] * 3))
    speck = fine.point(lambda v: int(200 + v * 0.22))
    img = ImageChops.multiply(img, Image.merge("RGB", [speck] * 3))
    dirt = noise(size, seed + 3, 10).point(lambda v: int(255 - v * grime * 0.5))
    return ImageChops.multiply(img, Image.merge("RGB", [dirt] * 3))


def streaks(img, seed, many=14):
    """rust that ran down from the seams"""
    r = random.Random(seed)
    d = ImageDraw.Draw(img, "RGBA")
    w, h = img.size
    for _ in range(many):
        x, y0 = r.randrange(w), r.randrange(h // 3)
        d.line([(x, y0), (x + r.randrange(-2, 3), y0 + r.randrange(h // 3, h))], fill=(96, 42, 18, r.randrange(40, 110)), width=r.choice([1, 1, 2]))
    return img


def seams(img, step, rivets=True):
    d = ImageDraw.Draw(img, "RGBA")
    w, h = img.size
    for p in range(0, w, step):
        d.line([(p, 0), (p, h)], fill=(10, 8, 6, 200)); d.line([(p + 1, 0), (p + 1, h)], fill=(120, 110, 98, 70))
    for p in range(0, h, step):
        d.line([(0, p), (w, p)], fill=(10, 8, 6, 200)); d.line([(0, p + 1), (w, p + 1)], fill=(120, 110, 98, 70))
    if rivets:
        for x in range(0, w, step):
            for y in range(0, h, step):
                for dx, dy in ((5, 5), (step - 6, 5), (5, step - 6), (step - 6, step - 6)):
                    d.ellipse([x + dx - 1, y + dy - 1, x + dx + 1, y + dy + 1], fill=(150, 140, 128, 150))
    return img


# ---- walls, floors, ceilings
save(seams(streaks(rusted((74, 76, 78), (128, 128), 11), 11), 64), "dr_plate")                     # the hull's plating
save(seams(streaks(rusted((52, 48, 46), (128, 128), 12, rust=0.75, grime=0.9), 12, 20), 64), "dr_scorch")  # burnt plating, the hangar's
img = rusted((66, 66, 64), (128, 128), 13, rust=0.4)
d = ImageDraw.Draw(img, "RGBA")
for y in range(0, 128, 16):
    for x in range(0, 128, 16):
        o = 8 if (y // 16) % 2 else 0
        d.line([(x + o + 2, y + 4), (x + o + 9, y + 11)], fill=(150, 146, 140, 120), width=2)
save(seams(img, 128, rivets=False), "dr_deck")                                                     # diamond deck plate
img = rusted((58, 60, 62), (128, 128), 14, rust=0.3)
d = ImageDraw.Draw(img, "RGBA")
for x in (8, 72):
    d.rectangle([x, 8, x + 47, 119], outline=(16, 14, 12, 220))
    for y in range(14, 118, 6):
        d.line([(x + 4, y), (x + 43, y)], fill=(12, 10, 9, 200))
save(img, "dr_ceil")                                                                                # ceiling with its grilles
img = rusted((70, 72, 74), (128, 128), 15, rust=0.45)
d = ImageDraw.Draw(img, "RGBA")
for x in (0, 64):
    d.rectangle([x + 4, 0, x + 20, 127], fill=(40, 40, 42, 255)); d.line([(x + 20, 0), (x + 20, 127)], fill=(130, 124, 116, 120))
save(seams(streaks(img, 15, 10), 64), "dr_bulk")                                                    # a bulkhead's ribs
img = rusted((150, 112, 20), (128, 32), 16, rust=0.6)
d = ImageDraw.Draw(img, "RGBA")
for x in range(-32, 160, 32):
    d.polygon([(x, 32), (x + 16, 32), (x + 32, 0), (x + 16, 0)], fill=(20, 18, 16, 235))
save(img.filter(ImageFilter.GaussianBlur(0.4)), "dr_hazard")                                         # worn hazard trim
img = rusted((86, 70, 48), (64, 64), 17, rust=0.5)
d = ImageDraw.Draw(img, "RGBA")
d.rectangle([0, 0, 63, 63], outline=(20, 16, 10, 255), width=3)
d.line([(3, 3), (60, 60)], fill=(30, 24, 14, 230), width=4); d.line([(60, 3), (3, 60)], fill=(30, 24, 14, 230), width=4)
save(img, "dr_crate")                                                                               # a cargo crate's side

# ---- the emergency lamps' faces (texture lights, very dim: build.mjs's textureLights)
for name, colour in (("~dr_red", (255, 40, 24)), ("~dr_amber", (255, 150, 40))):
    img = Image.new("RGB", (32, 16), (20, 8, 6))
    d = ImageDraw.Draw(img)
    d.rectangle([2, 2, 29, 13], fill=tuple(int(c * 0.55) for c in colour))
    d.rectangle([5, 4, 26, 11], fill=colour)
    for x in range(6, 27, 4):
        d.line([(x, 3), (x, 12)], fill=(40, 14, 8))
    save(img, name)

# ---- the hangar's failing forcefield (the owner, 2026-12-15): four frames of an animated texture, +0dr_field ... +3dr_field. Drawn on
# an additive func_illusionary (build.mjs), so black is nothing and the blue glows: a hex grid that crackles and goes dead in patches.
import math
for f in range(4):
    S = 128
    img = Image.new("RGB", (S, S), (0, 0, 0))
    d = ImageDraw.Draw(img)
    r = 16
    w, h = math.sqrt(3) * r, 1.5 * r
    dead = noise((S, S), 60 + f, 6)
    for j in range(-1, int(S / h) + 2):
        for i in range(-1, int(S / w) + 2):
            cx, cy = i * w + (w / 2 if j % 2 else 0), j * h
            pts = [(cx + r * math.cos(math.radians(60 * k + 30)), cy + r * math.sin(math.radians(60 * k + 30))) for k in range(7)]
            on = dead.getpixel((int(cx) % S, int(cy) % S)) > 70 + 30 * f % 90
            d.line(pts, fill=(40, 120, 255) if on else (8, 26, 70), width=2)
    crackle = noise((S, S), 70 + f, 1.2).point(lambda v: 255 if v > 200 else 0)
    img = Image.composite(Image.new("RGB", (S, S), (120, 200, 255)), img, crackle.filter(ImageFilter.GaussianBlur(0.6)).point(lambda v: v // 2))
    save(img.filter(ImageFilter.GaussianBlur(0.5)), "+%ddr_field" % f)

# ---- stencilled signs, 4:1, flaked and stained
font = ImageFont.truetype(FONT, 40)


def sign(name, text, ground, ink, seed):
    img = rusted(ground, (256, 64), seed, rust=0.5, grime=0.7)
    d = ImageDraw.Draw(img)
    d.rectangle([3, 3, 252, 60], outline=ink, width=3)
    w = d.textlength(text, font=font)
    d.text(((256 - w) / 2, 8), text, font=font, fill=ink)
    flake = noise((256, 64), seed + 9, 0.8).point(lambda v: 255 if v > 175 else 0)
    img = Image.composite(rusted(ground, (256, 64), seed + 5), img, flake)
    save(img, name)


sign("~dr_vacuum", "VACUUM", (96, 26, 20), (226, 206, 180), 31)
sign("~dr_air", "AIR", (30, 70, 40), (226, 226, 200), 32)
sign("~dr_cargo", "CARGO", (48, 50, 54), (200, 170, 60), 33)
sign("~dr_quarters", "CREW", (48, 50, 54), (200, 170, 60), 34)
sign("~dr_medbay", "MED BAY", (48, 50, 54), (200, 200, 200), 35)
sign("~dr_engine", "ENGINES", (48, 50, 54), (200, 170, 60), 36)
sign("~dr_bridge", "BRIDGE", (48, 50, 54), (200, 170, 60), 37)
sign("~dr_hangar", "HANGAR", (48, 50, 54), (200, 170, 60), 38)

open(OUT + "list.txt", "w").write("\n".join(names) + "\n")
print("%d textures in %s" % (len(names), OUT))

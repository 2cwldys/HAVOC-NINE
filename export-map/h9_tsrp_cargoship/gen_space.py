"""HAVOC 9 ship assets, made here (no outside pictures, nothing to license):
  {h9_window      128x128  a window frame in the cyber theme, its middle see-through (a "{" texture: holes)
  {h9_clear       16x16    see-through all over
  h9_starstreak   256x256  star streaks on black, for the moving-starfield layer (drawn additive: black is nothing)
  gfx/env/h9space{rt,bk,lf,ft,up,dn}.tga  512x512  a starfield skybox: deep blue-black, a faint nebula, stars
The three textures are written as raw RGBA (.rgba) for mkwad.mjs; the sky faces as TGA."""
import os, random, math
from PIL import Image, ImageDraw, ImageFilter

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "out", "space")
os.makedirs(OUT, exist_ok=True)
random.seed(9)


def raw(img, name):
    img = img.convert("RGBA")
    open(os.path.join(OUT, name + ".rgba"), "wb").write(img.tobytes())
    img.save(os.path.join(OUT, name + ".png"))


# --- the window frame: a bevelled dark metal frame, a thin highlight inside, the middle open ---
W = 128
win = Image.new("RGBA", (W, W), (0, 0, 0, 0))
d = ImageDraw.Draw(win)
B = 12
for i in range(B):
    shade = 40 + int(30 * (1 - abs(i - B / 2) / (B / 2)))  # a bevel: lighter in the middle of the frame
    d.rectangle([i, i, W - 1 - i, W - 1 - i], outline=(shade, shade + 4, shade + 10, 255))
d.rectangle([B, B, W - 1 - B, W - 1 - B], outline=(110, 150, 190, 255))  # the glass edge's blue line
for x in (B + 2, W - B - 3):  # rivets
    for y in (B + 2, W - B - 3):
        d.ellipse([x - 1, y - 1, x + 1, y + 1], fill=(90, 95, 105, 255))
raw(win, "{h9_window")
# --- see-through all over: the bubble that seals the outside of a ship ---
raw(Image.new("RGBA", (16, 16), (0, 0, 0, 0)), "{h9_clear")

# --- star streaks: lines along u (the texture scrolls along u), brighter at the head ---
S = 256
st = Image.new("RGB", (S, S), (0, 0, 0))
p = st.load()
for _ in range(90):
    y = random.randrange(S)
    length = random.randint(12, 70)
    x0 = random.randrange(S)
    peak = random.randint(120, 255)
    tint = random.choice([(1.0, 1.0, 1.0), (0.8, 0.9, 1.0), (0.7, 0.85, 1.0), (1.0, 0.95, 0.85)])
    for k in range(length):
        a = (k / length) ** 2  # tail dim, head bright
        x = (x0 + k) % S
        r, g, b = p[x, y]
        v = peak * a
        p[x, y] = (min(255, int(r + v * tint[0])), min(255, int(g + v * tint[1])), min(255, int(b + v * tint[2])))
raw(st.convert("RGBA"), "h9_starstreak")

# --- the skybox: six faces ---
F = 512
ENV = os.path.join(OUT, "gfx", "env")
os.makedirs(ENV, exist_ok=True)


def face(seed, nebula):
    rnd = random.Random(seed)
    img = Image.new("RGB", (F, F), (2, 3, 8))
    if nebula:
        # a faint nebula: a few big soft blobs, blurred hard
        neb = Image.new("RGB", (F, F), (0, 0, 0))
        nd = ImageDraw.Draw(neb)
        for _ in range(7):
            cx, cy, r = rnd.randrange(F), rnd.randrange(F), rnd.randint(90, 220)
            col = rnd.choice([(40, 18, 60), (16, 26, 62), (50, 22, 46), (12, 34, 52)])
            nd.ellipse([cx - r, cy - r, cx + r, cy + r], fill=col)
        neb = neb.filter(ImageFilter.GaussianBlur(70))
        img = Image.blend(img, neb, 0.55)
    px = img.load()
    for _ in range(1400):  # the many faint stars
        x, y = rnd.randrange(F), rnd.randrange(F)
        v = rnd.randint(60, 200)
        t = rnd.choice([(1, 1, 1), (0.85, 0.9, 1), (1, 0.92, 0.8)])
        px[x, y] = tuple(min(255, int(v * c)) for c in t)
    dr = ImageDraw.Draw(img)
    for _ in range(18):  # a few bright ones, with a small glow
        x, y = rnd.randrange(4, F - 4), rnd.randrange(4, F - 4)
        dr.ellipse([x - 2, y - 2, x + 2, y + 2], fill=(120, 130, 160))
        dr.point([(x, y), (x + 1, y), (x, y + 1)], fill=(255, 255, 255))
    return img


for i, side in enumerate(["rt", "bk", "lf", "ft", "up", "dn"]):
    face(100 + i, nebula=side in ("rt", "ft", "up")).save(os.path.join(ENV, "h9space" + side + ".tga"))
print("written to", OUT)

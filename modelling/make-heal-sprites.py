"""The healing effect's pictures (reTS/cl_dll/h9_healfx.cpp), made from this project's own:

  sprites/h9_heal.spr        12 frames, 128 x 256, upright: the Adventure gate's column of sparks (h9_beam.spr) in a light cyan
  sprites/h9_healcross.spr   1 frame, 64 x 64: a red cross with a soft edge of light

    python modelling/make-heal-sprites.py <folder of h9_beam.spr> <output folder>...    (needs numpy and Pillow)

The column is for additive drawing, the cross blends over what is behind it, so that it stays red before a white wall (IDSP version 2).
"""
import math, os, struct, sys
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

src, outs = sys.argv[1], sys.argv[2:]

# the gate's sparks: the same picture, its palette from violet to cyan by how bright each colour is
d = bytearray(open(os.path.join(src, "h9_beam.spr"), "rb").read())
count = struct.unpack_from("<h", d, 40)[0]
for i in range(count):
    r, g, b = d[42 + i * 3:45 + i * 3]
    v = max(r, g, b) / 255.0
    white = min(r, g, b) / 255.0
    d[42 + i * 3:45 + i * 3] = bytes(int(255 * min(1.0, c)) for c in (0.30 * v + 0.70 * white, 0.86 * v + 0.14 * white, v))

# the cross
S, K = 64, 8
big = Image.new("L", (S * K, S * K), 0)
dr = ImageDraw.Draw(big)
c, arm, half = S * K / 2, 20 * K, 7 * K
dr.rounded_rectangle((c - half, c - arm, c + half, c + arm), 2 * K, fill=255)
dr.rounded_rectangle((c - arm, c - half, c + arm, c + half), 2 * K, fill=255)
cross = np.asarray(big.resize((S, S), Image.LANCZOS), dtype=float) / 255
glow = np.asarray(big.filter(ImageFilter.GaussianBlur(4 * K)).resize((S, S), Image.LANCZOS), dtype=float) / 255
light = np.clip(np.maximum(cross, glow * 0.40), 0, 1)
pal = bytes((i for _ in range(255) for i in (0, 0, 0))) + bytes((228, 24, 32))  # an index is how solid it is, the last colour is the colour
spr = b"IDSP" + struct.pack("<iiif", 2, 2, 2, math.hypot(S / 2, S / 2)) + struct.pack("<iiifi", S, S, 1, 0.0, 1)
spr += struct.pack("<h", 256) + pal + struct.pack("<iiiii", 0, -(S // 2), S // 2, S, S) + (light * 255 + 0.5).astype(np.uint8).tobytes()

for out in outs:
    os.makedirs(out, exist_ok=True)
    for name, data in (("h9_heal.spr", bytes(d)), ("h9_healcross.spr", spr)):
        with open(os.path.join(out, name), "wb") as f:
            f.write(data)
        print(os.path.join(out, name), len(data))

"""the commander's star: white with a dark rim and quiet facets, so that a multiply by the side's colour keeps the rim dark. python star.py"""
import math, numpy as np
from PIL import Image, ImageDraw, ImageFilter
def star(n, rim, facet=.20, r=.98, inner=.43):
    S = 32; N = n * S; c = N / 2; cy = N * .525; R = N / 2 * r
    def pts(R, k): return [(c + (R if i % 2 == 0 else R * k) * math.sin(math.pi * i / 5), cy - (R if i % 2 == 0 else R * k) * math.cos(math.pi * i / 5)) for i in range(10)]
    rimpx = rim * S; o = pts(R - S * .15, inner); g = Image.new('L', (N, N)); ImageDraw.Draw(g).polygon(o, fill=255)
    # the white star: the outline drawn in by the rim's width, its points still sharp
    ap = math.sin(math.atan2(inner * math.sin(math.pi / 5), 1 - inner * math.cos(math.pi / 5))); q = pts(R - S * .15 - rimpx / ap * .8, inner * 1.0)
    im = Image.new('RGB', (N, N), (14, 14, 18)); d = ImageDraw.Draw(im)
    for i in range(10):
        a, b = q[i], q[(i + 1) % 10]; v = 255 if i % 2 == 1 else int(255 * (1 - facet)); d.polygon([(c, cy), a, b], fill=(v, v, v))
    im = im.resize((n, n), Image.BOX); al = g.resize((n, n), Image.BOX); im.putalpha(al); return im
a24, a48 = star(24, 1.35, .13), star(48, 2.3, .20)
if __name__ == '__main__':
    for n, a in ((24, a24), (48, a48)): a.save(f'commander_star_{n}.png'); a.save(f'commander_star_{n}.tga')

r"""The main menu's link buttons at the top right (H9 originals, drawn here, no game art): 32 x 32 32-bit TGA with alpha, each
in three states like the close and minimize buttons beside them (tools\make_shell_art.mjs: the same rounded square and the
same purples): _n normal, _f under the mouse, _d pressed.

  h9_github_n/_f/_d.tga    a cat's head in a ring: the game's repository on GitHub
  h9_discord_n/_f/_d.tga   a game pad's face: the Discord server
  h9_website_n/_f/_d.tga   a globe: havoc9.org

The menu (mainui-h9-links.patch, menus/Main.cpp) shows one for each link ts\h9_links.ini names. They live in
ts\gfx\shell\ of H9XASH (xash3d-h9-patches\overlay).

usage: python tools\make_link_buttons.py [out_dir ...]   (default: the overlay)
"""
import math
import os
import sys

from PIL import Image, ImageDraw

B = 32
SS = 8  # the glyphs are drawn this many times larger, then scaled down
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DEFAULT_OUT = [
    os.path.join(ROOT, "xash3d-h9-patches", "overlay", "ts", "gfx", "shell"),
]

# the purple of each state: fill, rim, glyph (make_shell_art.mjs's STATES)
STATES = {
    "n": {"fill": (74, 40, 116), "rim": (138, 66, 196), "glyph": (214, 190, 255)},
    "f": {"fill": (118, 58, 178), "rim": (186, 116, 255), "glyph": (246, 236, 255)},
    "d": {"fill": (48, 26, 78), "rim": (110, 52, 160), "glyph": (176, 140, 230)},
}


def clamp(v, a=0.0, b=1.0):
    return max(a, min(b, v))


def smooth(a, b, v):
    t = clamp((v - a) / (b - a))
    return t * t * (3 - 2 * t)


def mix(a, b, t):
    return tuple(x + (y - x) * t for x, y in zip(a, b))


def big():
    return Image.new("L", (B * SS, B * SS), 0)


def s(v):
    """A length on the 32 px grid, in the big picture's pixels."""
    return v * SS


def github():
    """A cat's head in a ring (the shape of GitHub's mark): a disc, the cat cut out of it, a thin rim of the disc around it."""
    m = big()
    d = ImageDraw.Draw(m)
    cx, cy, r = s(16), s(16), s(8.2)
    d.ellipse((cx - r, cy - r, cx + r, cy + r), fill=255)
    # the cat, cut out: a round head with two ears, its neck down to the rim, and a tail curling to the left
    head_w, head_h = s(4.6), s(3.9)
    hy = cy - s(0.8)
    d.ellipse((cx - head_w, hy - head_h, cx + head_w, hy + head_h), fill=0)
    d.polygon([(cx - head_w + s(0.2), hy - s(1.2)), (cx - s(3.9), hy - s(5.6)), (cx - s(1.6), hy - s(3.6))], fill=0)
    d.polygon([(cx + head_w - s(0.2), hy - s(1.2)), (cx + s(3.9), hy - s(5.6)), (cx + s(1.6), hy - s(3.6))], fill=0)
    d.rectangle((cx - s(1.7), hy + s(2.5), cx + s(1.7), cy + r), fill=0)
    d.arc((cx - s(6.4), cy + s(1.6), cx - s(1.2), cy + s(6.4)), 300, 90, fill=0, width=int(s(1.2)))
    # the ring that holds it all
    rim = s(1.3)
    d.ellipse((cx - r, cy - r, cx + r, cy + r), outline=255, width=int(rim))
    return m


def discord():
    """A game pad's face (the shape of Discord's mark): a wide rounded body with a horn at each upper corner, two eyes cut out.
    Drawn with the horns down, then turned over."""
    m = big()
    d = ImageDraw.Draw(m)
    cx, cy = s(16), s(16.4)
    w, h = s(8.6), s(5.6)
    d.rounded_rectangle((cx - w, cy - h, cx + w, cy + h), radius=s(3.6), fill=255)
    # the lower corners reach down a little, the top middle dips in
    d.polygon([(cx - w, cy + s(1.0)), (cx - w + s(3.2), cy + h + s(1.8)), (cx - w + s(4.0), cy + h - s(0.6))], fill=255)
    d.polygon([(cx + w, cy + s(1.0)), (cx + w - s(3.2), cy + h + s(1.8)), (cx + w - s(4.0), cy + h - s(0.6))], fill=255)
    d.ellipse((cx - s(3.0), cy - h - s(1.4), cx + s(3.0), cy - h + s(1.4)), fill=0)
    # the eyes
    for ex in (-s(3.2), s(3.2)):
        d.ellipse((cx + ex - s(1.6), cy - s(1.9), cx + ex + s(1.6), cy + s(1.9)), fill=0)
    return m.transpose(Image.FLIP_TOP_BOTTOM)


def website():
    """A globe: a ring, a meridian, the equator and two parallels."""
    m = big()
    d = ImageDraw.Draw(m)
    cx, cy, r = s(16), s(16), s(8.0)
    w = int(s(1.3))
    d.ellipse((cx - r, cy - r, cx + r, cy + r), outline=255, width=w)
    d.ellipse((cx - s(3.4), cy - r, cx + s(3.4), cy + r), outline=255, width=w)
    d.line((cx - r, cy, cx + r, cy), fill=255, width=w)
    for py in (-s(4.4), s(4.4)):
        half = math.sqrt(max(0.0, r * r - py * py)) - s(0.6)
        d.line((cx - half, cy + py, cx + half, cy + py), fill=255, width=w)
    return m


GLYPHS = {"github": github, "discord": discord, "website": website}


def button(mask, state):
    """The rounded square of the close button, with the glyph (a big mask, scaled down) in the state's glyph colour."""
    st = STATES[state]
    g = mask.resize((B, B), Image.LANCZOS).load()
    out = Image.new("RGBA", (B, B))
    px = out.load()
    for y in range(B):
        for x in range(B):
            cx, cy = x + 0.5, y + 0.5
            # a rounded square, 1 px in from the edge, a 2 px rim (make_shell_art.mjs's button())
            qx, qy = abs(cx - B / 2) - (B / 2 - 6), abs(cy - B / 2) - (B / 2 - 6)
            dist = math.hypot(max(qx, 0.0), max(qy, 0.0)) + min(max(qx, qy), 0.0) - 5
            inside = smooth(0.7, -0.7, dist)
            rim = smooth(-3.2, -1.6, dist)
            c = mix(st["fill"], st["rim"], rim)
            c = mix(c, (0, 0, 0), 0.25 * (cy / B))
            c = mix(c, st["glyph"], g[x, y] / 255.0)
            px[x, y] = tuple(int(round(v)) for v in c) + (int(round(inside * 235)),)
    return out


def main(argv):
    dirs = argv[1:] or DEFAULT_OUT
    for d in dirs:
        os.makedirs(d, exist_ok=True)
        for name, glyph in GLYPHS.items():
            mask = glyph()
            for state in STATES:
                path = os.path.join(d, "h9_%s_%s.tga" % (name, state))
                button(mask, state).save(path)
                print(path)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))

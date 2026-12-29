"""The pictures of Apollo RP's inventory that have no world model to be rendered from: drawn here, flat colours with a dark edge, on a
32 x 32 grid and eight times over (a 512 pixel canvas), then reduced. make_arpicons.py puts them, and the weapons rendered from their world
models (bake_final.mjs), into the sprite sheet.

A picture is a function of a Pen. Coordinates are the grid's: 0 to 32 across and down. A shape is drawn on a colour canvas and on a mask, so
the picture's edge is clean and its colour never runs into black.
"""
from PIL import Image, ImageDraw, ImageFont
import math

SIZE = 32
S = 16                      # the canvas is SIZE * S square
BG = (24, 18, 36)           # the colour of the window's tiles: edges are blended into it

OL = (22, 14, 36)           # the edge of a shape
WHITE = (240, 236, 246)
CREAM = (246, 232, 196)
SILV = (206, 210, 224)
GRAY = (160, 160, 178)
DGRAY = (96, 96, 116)
BLACK = (52, 48, 66)
PURP = (176, 96, 232)
RED = (214, 62, 62)
DRED = (150, 36, 46)
ORANGE = (238, 146, 52)
YEL = (246, 210, 74)
GOLD = (216, 172, 54)
GRN = (76, 178, 98)
DGRN = (44, 114, 68)
BLU = (80, 130, 218)
DBLU = (46, 78, 152)
LBLU = (160, 204, 242)
PUR = (152, 106, 214)
BRN = (158, 100, 58)
DBRN = (106, 64, 40)
TAN = (226, 182, 122)
PINK = (242, 154, 174)
AMBER = (204, 128, 42)
OLIVE = (112, 128, 84)

_FONT = None


def font(px):
    global _FONT
    try:
        return ImageFont.truetype(r"C:\Windows\Fonts\consolab.ttf", px)
    except Exception:
        try:
            return ImageFont.truetype("DejaVuSansMono-Bold.ttf", px)
        except Exception:
            return ImageFont.load_default()


class Pen:
    def __init__(self):
        n = SIZE * S
        self.rgb = Image.new("RGB", (n, n), BG)
        self.mask = Image.new("L", (n, n), 0)
        self.d = ImageDraw.Draw(self.rgb)
        self.m = ImageDraw.Draw(self.mask)

    def _w(self, w):
        return max(1, int(round(w * S)))

    def _pts(self, pts):
        return [(x * S, y * S) for x, y in pts]

    def poly(self, pts, fill, ol=OL, w=0.7):
        p = self._pts(pts)
        self.d.polygon(p, fill=fill)
        self.m.polygon(p, fill=255)
        if ol:
            self.d.line(p + [p[0]], fill=ol, width=self._w(w), joint="curve")
            self.m.line(p + [p[0]], fill=255, width=self._w(w), joint="curve")

    def rect(self, x0, y0, x1, y1, fill, r=0.0, ol=OL, w=0.7):
        box = [x0 * S, y0 * S, x1 * S, y1 * S]
        kw = dict(fill=fill)
        if ol:
            kw.update(outline=ol, width=self._w(w))
        if r > 0:
            self.d.rounded_rectangle(box, radius=r * S, **kw)
            self.m.rounded_rectangle(box, radius=r * S, fill=255, outline=255 if ol else None, width=self._w(w))
        else:
            self.d.rectangle(box, **kw)
            self.m.rectangle(box, fill=255, outline=255 if ol else None, width=self._w(w))

    def ell(self, x0, y0, x1, y1, fill, ol=OL, w=0.7):
        box = [x0 * S, y0 * S, x1 * S, y1 * S]
        kw = dict(fill=fill)
        if ol:
            kw.update(outline=ol, width=self._w(w))
        self.d.ellipse(box, **kw)
        self.m.ellipse(box, fill=255, outline=255 if ol else None, width=self._w(w))

    def ring(self, x0, y0, x1, y1, col, w):
        """An ellipse's line only."""
        box = [x0 * S, y0 * S, x1 * S, y1 * S]
        self.d.ellipse(box, outline=col, width=self._w(w))
        self.m.ellipse(box, outline=255, width=self._w(w))

    def hole(self, x0, y0, x1, y1):
        """An ellipse cut out of the picture (the tile shows through)."""
        box = [x0 * S, y0 * S, x1 * S, y1 * S]
        self.d.ellipse(box, fill=BG)
        self.m.ellipse(box, fill=0)

    def pie(self, x0, y0, x1, y1, a0, a1, fill, ol=OL, w=0.7):
        box = [x0 * S, y0 * S, x1 * S, y1 * S]
        self.d.pieslice(box, a0, a1, fill=fill, outline=ol, width=self._w(w))
        self.m.pieslice(box, a0, a1, fill=255, outline=255, width=self._w(w))

    def line(self, x0, y0, x1, y1, w, col):
        p = [(x0 * S, y0 * S), (x1 * S, y1 * S)]
        self.d.line(p, fill=col, width=self._w(w))
        self.m.line(p, fill=255, width=self._w(w))
        r = self._w(w) / 2.0
        for (x, y) in p:
            self.d.ellipse([x - r, y - r, x + r, y + r], fill=col)
            self.m.ellipse([x - r, y - r, x + r, y + r], fill=255)

    def path(self, pts, w, col):
        for a, b in zip(pts, pts[1:]):
            self.line(a[0], a[1], b[0], b[1], w, col)

    def text(self, x, y, s, col, px):
        """Text with its left top at x, y; px the height of a capital in grid units."""
        f = font(int(px * S * 1.4))
        self.d.text((x * S, y * S), s, font=f, fill=col)
        self.m.text((x * S, y * S), s, font=f, fill=255)

    def text_w(self, s, px):
        f = font(int(px * S * 1.4))
        return f.getlength(s) / S

    def done(self):
        """The 32 x 32 picture: (RGB image, alpha as a list of 0 or 255)."""
        rgb = self.rgb.resize((SIZE, SIZE), Image.LANCZOS)
        mk = self.mask.resize((SIZE, SIZE), Image.LANCZOS)
        a = mk.point(lambda v: 255 if v >= 128 else 0)
        return rgb, a


class Axis:
    """A line from a to b: points by their distance along it (t) and across it (s), for a long thing on the diagonal."""

    def __init__(self, a, b):
        self.a = a
        dx, dy = b[0] - a[0], b[1] - a[1]
        self.len = math.hypot(dx, dy)
        self.u = (dx / self.len, dy / self.len)
        self.n = (-self.u[1], self.u[0])

    def at(self, t, s=0.0):
        return (self.a[0] + self.u[0] * t + self.n[0] * s, self.a[1] + self.u[1] * t + self.n[1] * s)

    def band(self, p, t0, t1, s0, s1, fill, ol=OL, w=0.7):
        p.poly([self.at(t0, s0), self.at(t1, s0), self.at(t1, s1), self.at(t0, s1)], fill, ol, w)


def shade(c, k):
    return tuple(max(0, min(255, int(v * k))) for v in c)


# ---- drinks -----------------------------------------------------------------------------------------------------------

def can(p, body, stripe=WHITE, mark=None):
    p.rect(9, 6, 23, 28, body, r=1.6)
    p.ell(9, 4.2, 23, 8.2, SILV)
    p.ell(9, 25.5, 23, 29.5, body)
    p.rect(9, 8, 23, 27, body, r=0, ol=None)
    p.line(9, 8, 9, 27, 0.8, OL)
    p.line(23, 8, 23, 27, 0.8, OL)
    p.poly([(9, 14), (14, 12), (18, 15.5), (23, 13), (23, 19.5), (18, 22), (14, 18.5), (9, 21)], stripe, ol=None)
    p.line(11.5, 9.5, 11.5, 26, 0.9, shade(body, 1.35))
    p.ell(13.5, 4.8, 18.5, 6.6, GRAY, w=0.5)
    if mark:
        p.text(11.5, 14.2, mark, body, 4.0)


def bottle(p, body, label, cap, squat=False, mark=None, mark_col=None):
    if squat:
        p.rect(8, 12, 24, 29.5, body, r=3)
        p.rect(12, 6, 20, 13.5, body, r=1.2)
        p.rect(11.5, 3.5, 20.5, 7, cap, r=1)
        ly0, ly1 = 17, 26
    else:
        p.rect(10, 13, 22, 29.5, body, r=3.4)
        p.rect(13, 5.5, 19, 14, body, r=1.2)
        p.rect(12.4, 2.5, 19.6, 6.2, cap, r=1)
        ly0, ly1 = 18, 26.5
    p.rect(9.8 if not squat else 8, ly0, 22.2 if not squat else 24, ly1, label, ol=OL, w=0.6)
    p.line(12 if not squat else 10.5, 14.5, 12 if not squat else 10.5, 28, 0.9, shade(body, 1.4))
    if mark:
        p.text(11.3 if not squat else 10.6, ly0 + 0.8, mark, mark_col or body, 4.6)


def milk(p):
    p.poly([(9, 12.5), (23, 12.5), (23, 29), (9, 29)], WHITE)
    p.poly([(9, 12.5), (16, 4.5), (23, 12.5)], (210, 214, 232))
    p.line(16, 4.5, 16, 12.5, 0.7, OL)
    p.rect(9, 18, 23, 24, BLU, ol=OL)
    p.ell(13, 19, 19, 23.4, WHITE, ol=None)
    p.ell(14.5, 20, 17.5, 22.6, BLU, ol=None)


# ---- food ---------------------------------------------------------------------------------------------------------------

def pizza(p):
    p.poly([(3.5, 7), (28.5, 7), (16, 29.5)], YEL)
    p.poly([(2.5, 4.6), (29.5, 4.6), (29, 9), (3, 9)], TAN)
    for (x, y, r) in ((10, 12.2, 2.2), (19.6, 11.8, 2.2), (14.6, 18, 2.4), (13.2, 23.2, 1.6), (18.4, 22, 1.5)):
        p.ell(x - r, y - r, x + r, y + r, RED, w=0.5)
    p.ell(15.4, 12.8, 16.4, 13.8, ORANGE, ol=None)


def hamburger(p):
    p.ell(4.5, 4.5, 27.5, 17.5, TAN)
    for (x, y) in ((11, 8), (16, 6.8), (21, 8.4), (14, 11.4), (19.6, 11.6)):
        p.ell(x - 0.9, y - 0.5, x + 0.9, y + 0.5, CREAM, ol=None)
    p.poly([(3.5, 15), (6, 17), (9, 15.5), (12, 17.5), (16, 15.8), (20, 17.6), (23, 15.6), (26, 17.2), (28.5, 15), (28.5, 19), (3.5, 19)], GRN)
    p.poly([(5, 19), (27, 19), (24, 22), (8, 22)], YEL, ol=OL)
    p.rect(4, 19.5, 28, 23.5, DBRN, r=1.6)
    p.rect(5, 23.5, 27, 28.5, TAN, r=2.2)


def hotdog(p):
    p.rect(3, 12, 29, 26, TAN, r=5.5)
    p.rect(1.5, 10.5, 30.5, 18.5, (196, 78, 58), r=4)
    p.path([(4, 14.6), (7, 12.6), (10, 14.8), (13, 12.6), (16, 14.8), (19, 12.6), (22, 14.8), (25, 12.6), (28, 14.6)], 1.3, YEL)
    p.rect(3, 17, 29, 26, TAN, r=5)
    p.line(7, 21.5, 25, 21.5, 0.7, shade(TAN, 0.8))


def fries(p):
    for (x, top) in ((8.5, 6), (11.6, 4), (14.7, 5.5), (17.8, 3.5), (20.9, 5), (24, 7)):
        p.rect(x, top, x + 2.8, 18, (250, 216, 96), r=0.8, w=0.6)
    p.poly([(7, 15.5), (25, 15.5), (23.5, 29.5), (8.5, 29.5)], RED)
    p.poly([(10, 19.5), (22, 19.5), (21.2, 25.8), (10.8, 25.8)], YEL, ol=None)
    p.text(12.8, 20, "M", RED, 4.4)


def pasta(p):
    p.ell(2, 13, 30, 30, WHITE)
    p.ell(5, 15.2, 27, 27.6, (226, 222, 238), ol=None)
    p.ell(8, 12, 24, 25, (240, 198, 84))
    for k in range(4):
        p.ring(9.5 + k * 0.6, 13.6 + k * 0.5, 22.5 - k * 0.6, 23.4 - k * 0.4, ORANGE, 0.7)
    p.ell(12.5, 11, 19.5, 17.5, RED)
    p.ell(14, 12.2, 16.2, 14, (250, 130, 110), ol=None)


def steak(p):
    p.poly([(3.5, 13), (10, 6), (21, 5.5), (29, 12), (28, 21), (20, 28), (9.5, 27), (3.5, 20)], (246, 226, 206))
    p.poly([(6, 13.4), (11, 8.4), (20.4, 8), (26.4, 13), (25.6, 20), (19.6, 25.4), (10.4, 24.6), (6, 19.4)], (196, 66, 66), ol=None)
    p.ell(8.5, 15.5, 13.5, 21, WHITE)
    for k in range(3):
        p.line(14 + k * 3, 10.4, 18 + k * 3, 23.6, 0.9, (120, 40, 40))


# ---- medical, documents, communications -----------------------------------------------------------------------------------------

def first_aid(p):
    p.rect(11.5, 4.4, 20.5, 9.8, GRAY, r=1.6)
    p.rect(13.4, 6, 18.6, 8.4, BG, r=0.8, ol=None)
    p.rect(3.5, 8.5, 28.5, 28, WHITE, r=2.6)
    p.rect(14, 12.2, 18, 24.4, RED, ol=None)
    p.rect(9.6, 16.4, 22.4, 20.2, RED, ol=None)


def card(p, fill, band=None, chip=False, mark=None, mark_col=WHITE, stripe=None):
    p.rect(2.5, 7.5, 29.5, 25.5, fill, r=2.4)
    if stripe:
        p.rect(2.5, 11, 29.5, 14.6, stripe, ol=None)
    if band:
        p.rect(2.5, 7.5, 29.5, 11.4, band, r=2.4, ol=None)
        p.rect(2.5, 9.2, 29.5, 11.4, band, ol=None)
        p.line(2.5, 11.4, 29.5, 11.4, 0.7, OL)
    if chip:
        p.rect(5.5, 12, 11.6, 18.6, GOLD, r=1.2)
        p.line(5.5, 15.3, 11.6, 15.3, 0.5, OL)
    if mark:
        w = p.text_w(mark, 4.6)
        p.text(29 - w - 0.5, 19.6, mark, mark_col, 4.6)


def license_card(p, band, ok):
    card(p, WHITE, band=band)
    p.rect(5, 13, 12, 22.5, (156, 188, 226), ol=OL)
    p.ell(6.6, 14.2, 10.4, 18, (236, 204, 170), w=0.5)
    p.poly([(5.6, 22), (7, 19.4), (10, 19.4), (11.4, 22)], (90, 110, 160), ol=None)
    p.line(14, 15, 22, 15, 0.9, GRAY)
    p.line(14, 18, 20, 18, 0.9, GRAY)
    cx, cy = 24.6, 20.2
    p.ell(cx - 3, cy - 3, cx + 3, cy + 3, GRN if ok else RED)
    if ok:
        p.path([(cx - 1.6, cy), (cx - 0.4, cy + 1.4), (cx + 1.8, cy - 1.5)], 1.0, WHITE)
    else:
        p.line(cx - 1.4, cy - 1.4, cx + 1.4, cy + 1.4, 1.0, WHITE)
        p.line(cx - 1.4, cy + 1.4, cx + 1.4, cy - 1.4, 1.0, WHITE)


def phone(p, body, screen, accent=None, keys=SILV, flip=False):
    p.rect(9.5, 2.5, 22.5, 29.5, body, r=3)
    p.rect(11, 5, 21, 12.6, screen, r=1.0)
    p.line(12, 6.2, 16.5, 6.2, 0.6, shade(screen, 1.5))
    if accent:
        p.rect(9.5, 15.2, 22.5, 16.8, accent, ol=None)
    if flip:
        p.line(9.5, 13.8, 22.5, 13.8, 0.7, OL)
    for r_ in range(3):
        for c_ in range(3):
            p.rect(11.4 + c_ * 3.6, 18 + r_ * 3.4, 13.6 + c_ * 3.6, 20 + r_ * 3.4, keys, r=0.5, w=0.4)


def candybar(p):
    p.rect(8.5, 2.5, 23.5, 29.5, (74, 96, 140), r=4)
    p.rect(10.4, 5.2, 21.6, 13.4, (158, 206, 156), r=1.0)
    p.line(11.6, 7, 16, 7, 0.6, (90, 150, 96))
    p.ell(12.6, 14.8, 19.4, 20.4, GRAY)
    p.ell(14.4, 16.4, 17.6, 18.8, SILV, w=0.5)
    for c_ in range(3):
        p.rect(10.8 + c_ * 3.6, 22, 13.4 + c_ * 3.6, 24.2, SILV, r=0.6, w=0.4)
        p.rect(10.8 + c_ * 3.6, 25.4, 13.4 + c_ * 3.6, 27.4, SILV, r=0.6, w=0.4)


def bug(p):
    p.line(11, 14, 9, 4.6, 1.2, SILV)
    p.ell(7.4, 2.4, 11.6, 6.4, RED)
    p.rect(6, 13.4, 26, 27, DGRAY, r=2.4)
    for k in range(4):
        p.line(9 + k * 2.4, 17, 9 + k * 2.4, 23.6, 0.8, BLACK)
    p.ell(20.6, 16.4, 23.8, 19.6, RED, w=0.5)
    p.ell(21.2, 17, 22.2, 18, (255, 170, 160), ol=None)


def scanner(p):
    p.line(22, 10.6, 26.6, 2.6, 1.3, SILV)
    p.rect(6.5, 10, 25.5, 29.5, DGRAY, r=2.6)
    p.rect(8.6, 12.4, 23.4, 21, (22, 66, 46), r=1.0)
    p.path([(9.6, 17), (12, 17), (13, 14), (15, 19.6), (17, 15), (18.6, 17), (22.4, 17)], 0.8, (110, 255, 150))
    p.ell(9, 23.4, 12.6, 27, YEL, w=0.5)
    p.ell(14, 23.4, 17.6, 27, RED, w=0.5)
    p.ell(19, 23.4, 22.6, 27, GRN, w=0.5)


def sim_card(p):
    p.poly([(7.5, 3), (20, 3), (25.5, 8.5), (25.5, 29), (7.5, 29)], (96, 118, 170))
    p.rect(10.5, 11.6, 22.5, 24, GOLD, r=1.6)
    p.line(10.5, 15.6, 22.5, 15.6, 0.5, OL)
    p.line(10.5, 20, 22.5, 20, 0.5, OL)
    p.line(16.5, 11.6, 16.5, 24, 0.5, OL)


def prepaid(p):
    card(p, (62, 162, 112), band=(40, 120, 80))
    p.rect(17, 13.4, 24.6, 22.6, WHITE, r=1.2)
    p.rect(18.6, 14.8, 23, 18, (90, 130, 190), ol=None)
    p.ell(19.8, 19.4, 21.8, 21.2, GRAY, ol=None)
    p.text(5, 14.4, "10", WHITE, 6.0)


# ---- restraints, security -----------------------------------------------------------------------------------------------------------

def chlorofoam(p):
    p.rect(8.5, 13, 21, 29.5, (118, 206, 120), r=2.8)
    p.rect(12, 8.6, 17.6, 13.6, (118, 206, 120), r=1)
    p.rect(10.5, 3.6, 24, 8.8, DGRAY, r=1.4)
    p.rect(22.4, 4.8, 28.6, 7, GRAY, r=0.6, w=0.5)
    p.rect(9.2, 17.4, 20.4, 26.4, YEL, ol=OL, w=0.6)
    p.text(13.2, 18, "!", BLACK, 6.4)


def rope(p):
    col = (214, 168, 98)
    for k, (x0, y0, x1, y1) in enumerate(((3.5, 8, 28.5, 27.5), (6.5, 10.6, 25.5, 24.9), (9.5, 13.2, 22.5, 22.3))):
        p.ring(x0, y0, x1, y1, shade(col, 0.55), 3.4)
        p.ring(x0, y0, x1, y1, col, 2.5)
    p.path([(22, 25), (26, 27.5), (28.5, 30.2)], 2.4, shade(col, 0.55))
    p.path([(22, 25), (26, 27.5), (28.5, 30.2)], 1.6, col)
    for (x, y) in ((8.8, 11.4), (24.5, 12.6), (17, 8.4)):
        p.line(x - 0.6, y - 0.6, x + 0.6, y + 0.6, 0.6, shade(col, 0.5))


def tape(p):
    p.ell(3.5, 5.5, 28.5, 28.5, GRAY)
    p.ell(5.8, 7.8, 26.2, 26.2, SILV, ol=None)
    p.hole(11, 12.6, 21, 21.4)
    p.ring(11, 12.6, 21, 21.4, OL, 0.7)
    p.poly([(21, 25.6), (30, 27.4), (24, 21.6)], GRAY)
    p.line(7, 16, 9, 11, 0.8, WHITE)


def cuffs(p):
    """Handcuffs: two cuffs on a diagonal and a chain of three links between them (the rings come over its ends)."""
    a, b = (10.2, 10.2), (21.8, 21.8)
    ax = Axis(a, b)
    dark = shade(GRAY, 0.5)
    for (cx, cy, w, h) in ((14.1, 14.1, 5.4, 3.6), (16.0, 16.0, 3.6, 5.4), (17.9, 17.9, 5.4, 3.6)):
        p.ring(cx - w / 2, cy - h / 2, cx + w / 2, cy + h / 2, dark, 3.6)
        p.ring(cx - w / 2, cy - h / 2, cx + w / 2, cy + h / 2, SILV, 2.4)
    for (cx, cy), out in ((a, -1.0), (b, 1.0)):
        # the lock block on the outer side of the ring, with a keyhole
        t0, t1 = (5.6, 9.0) if out > 0 else (-9.0, -5.6)
        if out > 0:
            t0, t1 = t0 + ax.len, t1 + ax.len
        ax.band(p, t0, t1, -2.8, 2.8, (124, 124, 146))
        tc = (t0 + t1) / 2.0
        kx, ky = ax.at(tc, 0.0)
        p.ell(kx - 0.9, ky - 0.9, kx + 0.9, ky + 0.9, OL, ol=None)
        # the ring: a dark shadow under a bright band, the hole cut out
        p.ell(cx - 6.2, cy - 6.2, cx + 6.2, cy + 6.2, GRAY)
        p.ell(cx - 5.6, cy - 5.7, cx + 5.5, cy + 5.4, SILV, ol=None)
        p.hole(cx - 3.0, cy - 3.0, cx + 3.0, cy + 3.0)
        p.ring(cx - 3.0, cy - 3.0, cx + 3.0, cy + 3.0, OL, 0.8)
        p.path([(cx - 4.4, cy - 0.8), (cx - 3.9, cy - 2.8), (cx - 2.3, cy - 4.1)], 0.9, WHITE)


def knife(p):
    ax = Axis((4.5, 28), (28, 4))
    ax.band(p, 0, 8.5, -1.7, 1.7, BLACK)
    ax.band(p, 8.5, 10, -3.6, 3.6, DGRAY)
    p.poly([ax.at(10, -2.4), ax.at(10, 2.4), ax.at(30, 1.4), ax.at(34, 0)], SILV)
    p.line(*ax.at(11, 0.6), *ax.at(30, 0.4), 0.7, WHITE)


def flashbang(p):
    p.rect(9.5, 8.6, 22.5, 29.5, (112, 116, 132), r=2.2)
    p.rect(9.5, 14.4, 22.5, 20, YEL, ol=OL)
    p.rect(11, 4.6, 21, 9.4, DGRAY, r=1.2)
    p.poly([(19.6, 5.4), (24.6, 9), (25.8, 15.6), (23.6, 15.4), (22.6, 10.6), (19, 8.4)], GRAY)
    p.ring(21.6, 1.6, 27.4, 7.4, GOLD, 1.2)


def tazer(p):
    p.rect(3.5, 11.5, 22.5, 21.5, YEL, r=2.4)
    p.rect(8, 20, 15.4, 30, BLACK, r=1.6)
    p.line(22.5, 14.4, 27.4, 13.6, 1.1, SILV)
    p.line(22.5, 19, 27.4, 19.8, 1.1, SILV)
    p.path([(27.6, 13.6), (30.2, 15.6), (27.2, 17.2), (30, 19), (27.6, 19.8)], 0.9, (140, 216, 255))
    p.ell(6, 14.6, 9.4, 18, RED, w=0.5)


# ---- tobacco and drugs --------------------------------------------------------------------------------------------------------------

def acid(p):
    p.rect(4, 6, 28, 27, WHITE, r=1.2)
    for k in range(1, 4):
        p.line(4 + k * 6, 6, 4 + k * 6, 27, 0.5, GRAY)
    for k in range(1, 3):
        p.line(4, 6 + k * 7, 28, 6 + k * 7, 0.5, GRAY)
    for (x, y, c) in ((7, 9.5, PUR), (19, 9.5, PUR), (13, 16.5, PINK), (25, 16.5, PUR), (7, 23.5, PINK), (19, 23.5, PUR)):
        p.ell(x - 1.5, y - 1.5, x + 1.5, y + 1.5, c, w=0.4)
    p.poly([(28, 22), (28, 27), (23, 27)], GRAY)


def cigarette(p):
    ax = Axis((3.5, 28.5), (26, 6))
    ax.band(p, 0, 9, -1.8, 1.8, ORANGE)
    ax.band(p, 9, 29, -1.8, 1.8, WHITE)
    ax.band(p, 29, 31.8, -1.8, 1.8, (240, 90, 50))
    p.path([(26.6, 5), (24.4, 2.4), (27.2, 1)], 0.8, GRAY)


def cocaine(p):
    p.poly([(8, 7), (24, 7), (26.4, 28), (5.6, 28)], (214, 228, 246), w=0.7)
    p.poly([(5.6, 28), (11, 18), (14.5, 21), (18.5, 14.8), (22, 20), (26.4, 28)], WHITE)
    p.rect(8, 7, 24, 10.4, LBLU, ol=OL)
    p.line(9, 8.7, 23, 8.7, 0.6, WHITE)


def crack(p):
    p.rect(10.5, 10, 21.5, 29.5, (176, 208, 230), r=2.6)
    p.rect(9.4, 4.4, 22.6, 10.6, RED, r=1.2)
    for pts in (((12.6, 26.6), (14, 22.8), (17, 23.6), (17.4, 27.4)), ((16.6, 21.4), (19.4, 19.6), (21, 23), (18.4, 24))):
        p.poly([q for q in pts], (236, 226, 196), w=0.5)
    p.line(12, 12.4, 12, 22, 0.8, WHITE)


def cigar(p):
    ax = Axis((3.2, 28), (27, 5.4))
    ax.band(p, 0, 32, -2.5, 2.5, (150, 92, 42))
    ax.band(p, 20, 23, -2.5, 2.5, RED)
    ax.band(p, 23, 24.4, -2.5, 2.5, GOLD)
    ax.band(p, 32, 33.6, -2.5, 2.5, (150, 150, 160))
    p.line(*ax.at(2, 1.2), *ax.at(18, 1.2), 0.6, (196, 134, 72))


def syringe(p):
    ax = Axis((3.6, 28.4), (27.6, 4.4))
    ax.band(p, 3, 6.6, -3.6, 3.6, SILV)
    ax.band(p, 0.2, 3, -0.8, 0.8, GRAY)
    ax.band(p, 6.6, 24.6, -2.5, 2.5, (226, 238, 248))
    ax.band(p, 9, 19, -1.6, 1.6, (194, 124, 56), ol=None)
    ax.band(p, 24.6, 26.2, -3.8, 3.8, SILV)
    ax.band(p, 26.2, 33, -0.7, 0.7, GRAY, w=0.5)
    p.line(*ax.at(0, 0), *ax.at(-3, 0), 0.5, SILV)


def lighter(p):
    p.poly([(16, 1.6), (19.6, 6), (18.8, 9), (13.2, 9), (12.4, 6)], ORANGE)
    p.poly([(16, 4.4), (18, 7), (17.4, 9), (14.6, 9), (14, 7)], YEL, ol=None)
    p.rect(10.4, 9, 21.6, 13.4, SILV, r=1)
    p.rect(9.6, 13, 22.4, 29.5, (58, 164, 196), r=2.4)
    p.line(12, 15, 12, 28, 0.9, (150, 224, 244))


def mushroom(p):
    p.rect(12, 14, 20, 29.5, CREAM, r=2.4)
    p.pie(4, 3.4, 28, 29, 180, 360, RED)
    p.line(4.4, 16.2, 27.6, 16.2, 0.8, OL)
    for (x, y, r) in ((10, 11, 1.8), (17, 8, 2.1), (22, 12, 1.6), (14, 13, 1.1)):
        p.ell(x - r, y - r, x + r, y + r, WHITE, ol=None)


def pcp(p):
    p.rect(8.8, 9.6, 23.2, 29.5, ORANGE, r=2.4)
    p.rect(8, 4.6, 24, 10.4, WHITE, r=1.2)
    p.rect(9, 15, 23, 25, WHITE, ol=OL, w=0.6)
    p.text(10, 16, "PCP", RED, 4.2)
    p.line(10.6, 12, 10.6, 28, 0.8, (255, 190, 120))


def pipe(p):
    ax = Axis((13, 16), (28, 25))
    ax.band(p, 0, 17, -1.4, 1.4, BLACK)
    p.poly([(4, 8), (13.4, 7.4), (14, 17.6), (7, 20), (3.6, 15)], BRN)
    p.ell(4.4, 5.6, 13.2, 9.4, DBRN)
    p.ell(5.8, 6.4, 11.8, 8.6, (36, 22, 18), ol=None)
    p.path([(8.6, 4), (10.2, 2), (8.4, 0.8)], 0.7, GRAY)


def zippo(p):
    p.poly([(16.4, 0.8), (19.8, 4.6), (19, 7.6), (13.6, 7.6), (12.8, 4.6)], ORANGE)
    p.poly([(16.4, 3.4), (18.2, 5.6), (17.6, 7.6), (15, 7.6), (14.6, 5.6)], YEL, ol=None)
    p.poly([(9.4, 9.6), (22.6, 9.6), (23.4, 15.6), (8.6, 15.6)], GRAY)
    p.rect(8.6, 15.6, 23.4, 29.5, SILV, r=1.4)
    p.line(10.6, 17.5, 10.6, 28, 0.9, WHITE)
    p.line(8.6, 15.6, 23.4, 15.6, 0.7, OL)


# ---- tools ----------------------------------------------------------------------------------------------------------------------------

def door_c2(p):
    p.rect(3.5, 12.5, 21.5, 27.5, OLIVE, r=1.6)
    p.line(3.5, 20, 21.5, 20, 0.6, shade(OLIVE, 0.7))
    p.rect(21, 8, 29.4, 15.4, BLACK, r=1.2)
    p.ell(23.2, 9.6, 25.4, 11.8, RED, w=0.5)
    p.path([(10, 12.5), (10, 8), (14, 6), (21, 9.6)], 0.9, RED)
    p.path([(14.6, 12.5), (14.6, 9.4), (17.6, 9.4), (21, 12)], 0.9, BLU)


def e_lockpick(p):
    p.rect(3.5, 10.5, 21, 20.5, (236, 172, 52), r=2.4)
    p.rect(7.4, 19.2, 14.6, 29.5, DGRAY, r=1.6)
    p.line(21, 15.4, 28, 15.4, 0.9, SILV)
    p.path([(28, 15.4), (29.6, 13.8)], 0.9, SILV)
    p.path([(23.4, 7.6), (25.4, 10), (23.6, 11.4), (26, 13.6)], 0.9, (140, 216, 255))
    p.ell(6, 13, 9.4, 16.6, RED, w=0.5)


def flashlight(p):
    ax = Axis((3.6, 28.6), (20, 12))
    ax.band(p, 0, 10, -2.5, 2.5, DGRAY)
    for k in (2.4, 4.4, 6.4):
        ax.band(p, k, k + 0.6, -2.5, 2.5, BLACK, ol=None)
    p.poly([ax.at(10, -2.5), ax.at(10, 2.5), ax.at(14.4, 4.4), ax.at(14.4, -4.4)], GRAY)
    p.poly([ax.at(14.4, -4.4), ax.at(14.4, 4.4), ax.at(16, 4), ax.at(16, -4)], YEL)
    for s in (-3.6, 0, 3.6):
        p.line(*ax.at(17.4, s * 0.6), *ax.at(27.6, s * 2.2), 0.8, (252, 236, 150))


def lockpick(p):
    p.path([(4, 28), (20, 12), (24.4, 12.4), (25, 9)], 1.4, SILV)
    p.path([(8, 29), (22, 17)], 1.2, GRAY)
    p.line(4, 28, 7.4, 24.6, 3.0, DGRAY)
    p.path([(8, 29), (7, 25.6), (11, 25)], 1.0, GRAY)


def spray_can(p):
    p.rect(9.4, 11, 22.6, 29.5, BLACK, r=2)
    p.rect(9.4, 18, 22.6, 24, GRN, ol=None)
    p.rect(11, 7.6, 21, 11.6, GRAY, r=1.2)
    p.rect(14, 3.6, 18.2, 8, RED, r=0.8)
    for (x, y) in ((11, 5.4), (8.4, 3.4), (7.6, 6.6), (4.6, 4.6), (5, 8.4)):
        p.ell(x - 0.8, y - 0.8, x + 0.8, y + 0.8, LBLU, ol=None)
    p.line(11.4, 13, 11.4, 28, 0.8, (110, 104, 130))


def axe(p):
    ax = Axis((4.4, 28.6), (24, 8))
    ax.band(p, 0, 23, -1.5, 1.5, BRN)
    p.poly([(15, 7.6), (24.6, 3), (29.4, 7.6), (28.4, 15.2), (23, 15.6), (19.6, 12.8)], SILV)
    p.poly([(24.6, 3), (29.4, 7.6), (28.4, 15.2), (26.6, 9)], (240, 242, 250), ol=None)
    p.line(19.6, 12.8, 23, 15.6, 0.8, OL)


# ---- ammunition ---------------------------------------------------------------------------------------------------------------------------

def ammo(p, label, case=GOLD, tip=(206, 116, 64), shell=False):
    p.rect(4, 16.4, 28, 29.5, (98, 114, 72), r=1.6)
    p.rect(4, 16.4, 28, 19.6, (74, 88, 52), ol=OL, w=0.6)
    for k in range(3):
        x = 8 + k * 6.2
        if shell:
            p.rect(x, 6, x + 4.4, 17, RED, r=0.8, w=0.6)
            p.rect(x, 13.4, x + 4.4, 17, GOLD, ol=OL, w=0.5)
        else:
            p.rect(x, 9.4, x + 4.4, 17, case, r=0.8, w=0.6)
            p.poly([(x, 9.6), (x + 4.4, 9.6), (x + 2.2, 4.4)], tip, w=0.6)
    p.rect(7, 21, 25, 28, (232, 228, 202), ol=OL, w=0.5)
    w = p.text_w(label, 4.0)
    p.text(16 - w / 2.0, 21.8, label, BLACK, 4.0)


def cell_ammo(p, label, glow, hot):
    """Energy cells (the laser rifle's plasma cells, the red laser MG42's cells): a crate of three capsules, lit in the kind's colour."""
    p.rect(4, 16.4, 28, 29.5, (98, 114, 72), r=1.6)
    p.rect(4, 16.4, 28, 19.6, (74, 88, 52), ol=OL, w=0.6)
    for k in range(3):
        x = 8 + k * 6.2
        p.rect(x, 5.6, x + 4.4, 17, (52, 58, 72), r=1.2, ol=OL, w=0.6)
        p.rect(x + 0.9, 7.2, x + 3.5, 15.4, glow, r=0.8, w=0.5)
        p.rect(x + 1.5, 8.0, x + 2.9, 11.2, hot, r=0.5, w=0.4)
    p.rect(7, 21, 25, 28, (232, 228, 202), ol=OL, w=0.5)
    w = p.text_w(label, 4.0)
    p.text(16 - w / 2.0, 21.8, label, BLACK, 4.0)


ICONS = {
    # Ammunition
    ".22 Hornet Ammo": lambda p: ammo(p, ".22"),
    ".32 ACP Ammo": lambda p: ammo(p, ".32"),
    ".45 ACP Ammo": lambda p: ammo(p, ".45"),
    ".454 Casull Ammo": lambda p: ammo(p, ".454", tip=(190, 190, 200)),
    ".50 AE Ammo": lambda p: ammo(p, ".50AE"),
    ".50 BMG Ammo": lambda p: ammo(p, ".50", tip=(120, 124, 140)),
    "10mm Auto Ammo": lambda p: ammo(p, "10mm"),
    "12 Gauge Shells Ammo": lambda p: ammo(p, "12GA", shell=True),
    "5.56mm NATO Ammo": lambda p: ammo(p, "5.56", tip=(190, 190, 200)),
    "5.7mm FN Ammo": lambda p: ammo(p, "5.7"),
    "7.62mm NATO Ammo": lambda p: ammo(p, "7.62", tip=(190, 190, 200)),
    "7.62mm Soviet Ammo": lambda p: ammo(p, "7.62S", tip=(206, 116, 64)),
    "9mm Parabellum Ammo": lambda p: ammo(p, "9mm"),
    # Communications
    "Bug": bug,
    "Bug Scanner": scanner,
    "Motorola RAZR": lambda p: phone(p, SILV, (74, 116, 170), keys=DGRAY, flip=True),
    "Nokia 6820": candybar,
    "Phone Prepaid Card": prepaid,
    "Phone Subscription": sim_card,
    "Sony Ericsson": lambda p: phone(p, BLACK, (96, 156, 214), accent=ORANGE, keys=GRAY),
    # Documents
    "ATM Card": lambda p: card(p, (74, 116, 196), stripe=BLACK, mark="ATM", mark_col=YEL),
    "Debit Card": lambda p: card(p, (60, 162, 112), chip=True, mark="DB", mark_col=WHITE),
    "Permitted License": lambda p: license_card(p, GRN, True),
    "Restricted License": lambda p: license_card(p, RED, False),
    # Food and drink
    "Beer": lambda p: bottle(p, AMBER, CREAM, GOLD),
    "Fries": fries,
    "Gin": lambda p: bottle(p, (128, 206, 196), WHITE, SILV, mark="G", mark_col=(40, 120, 110)),
    "Hamburger": hamburger,
    "Hawk Miller Light": lambda p: can(p, (96, 148, 226), WHITE, mark="L"),
    "Hotdog": hotdog,
    "Milk": milk,
    "Pasta": pasta,
    "Pizza": pizza,
    "Soda": lambda p: can(p, (204, 46, 46), WHITE),
    "Steak": steak,
    "Vodka": lambda p: bottle(p, (176, 206, 238), WHITE, BLU, mark="V", mark_col=DBLU),
    "Whiskey": lambda p: bottle(p, (196, 122, 40), CREAM, DBRN, squat=True, mark="W", mark_col=DBRN),
    # Medical
    "First Aid Kit": first_aid,
    # Restraints
    "Chlorofoam": chlorofoam,
    "Rope": rope,
    "Tape": tape,
    # Security
    "Assassin Knife": knife,
    "Flashbang": flashbang,
    "Tazer": tazer,
    # Tobacco and drugs
    "Acid": acid,
    "Cigarette": cigarette,
    "Cocaine": cocaine,
    "Crack": crack,
    "Cuban Cigar": cigar,
    "Heroin": syringe,
    "Lighter": lighter,
    "Mushroom": mushroom,
    "PCP": pcp,
    "Tobacco Pipe": pipe,
    "Zippo Lighter": zippo,
    # Tools
    "Door C2": door_c2,
    "Electric Lockpick": e_lockpick,
    "Flashlight": flashlight,
    "Lockpick": lockpick,
    "Spray Can": spray_can,
    "Steel Axe": axe,
}


# ---- uniforms (ARP_Uniforms, configs\arp\uniforms.ini) -----------------------------------------------------------------

def star(p, cx, cy, r, fill, ol=OL, w=0.5):
    pts = []
    for k in range(10):
        a = math.radians(-90 + k * 36)
        rr = r if k % 2 == 0 else r * 0.45
        pts.append((cx + rr * math.cos(a), cy + rr * math.sin(a)))
    p.poly(pts, fill, ol=ol, w=w)


def uniform(p, cloth, trim, badge, smuggler=False):
    """A folded uniform shirt: the body, the collar, the buttons and a chest pocket; badge(p) adds the faction's mark. A smuggler's copy is
    darker, its mark dulled, and carries a contraband tag on a string at its corner."""
    if smuggler:
        cloth = shade(cloth, 0.55)
        trim = shade(trim, 0.7)
    dark = shade(cloth, 0.6)
    p.rect(5, 8, 27, 28.5, cloth, r=2.2)
    p.line(6.2, 10.5, 6.2, 27, 0.9, shade(cloth, 1.3))
    p.poly([(12.2, 8), (19.8, 8), (16, 13)], dark, ol=None)
    p.poly([(10.4, 7.0), (15.6, 8.0), (16, 14.4), (12.2, 12.8)], trim, w=0.5)
    p.poly([(21.6, 7.0), (16.4, 8.0), (16, 14.4), (19.8, 12.8)], trim, w=0.5)
    p.line(16, 14.8, 16, 27.6, 0.6, dark)
    for y in (17.2, 20.8, 24.4):
        p.ell(15.1, y - 0.9, 16.9, y + 0.9, trim, w=0.4)
    p.rect(19, 16, 24.6, 21.8, shade(cloth, 1.12), w=0.5)
    p.rect(19, 16, 24.6, 17.8, dark, w=0.5)
    badge(p, smuggler)
    if smuggler:
        p.path([(22.5, 26.5), (24.5, 24.2), (25.6, 22.6)], 0.5, (214, 206, 186))
        p.poly([(24.4, 22.4), (29.6, 20.2), (31.2, 24.0), (26.0, 26.2), (23.4, 24.6)], (232, 196, 70), w=0.6)
        p.ell(24.9, 23.1, 26.1, 24.3, OL, ol=None)
        p.line(26.8, 22.9, 29.6, 21.7, 0.5, shade((232, 196, 70), 0.55))


def msr_badge(p, smuggler):
    star(p, 10.8, 18.2, 3.6, shade(GOLD, 0.75) if smuggler else GOLD)


def ins_badge(p, smuggler):
    p.rect(5, 15.4, 9.4, 20.2, shade(RED, 0.7) if smuggler else RED, w=0.5)
    p.line(5.4, 17.8, 9.0, 17.8, 0.5, shade(RED, 0.45))


def msr_uniform(p):
    uniform(p, (66, 96, 158), SILV, msr_badge)


def ins_uniform(p):
    uniform(p, OLIVE, (182, 170, 124), ins_badge)


def commander_uniform(p):
    """The Lord Commander's: black armour cloth, the purple of the RepuTenguP's eyes, the Republic's star in gold."""
    uniform(p, (46, 46, 54), (142, 84, 226), msr_badge)
    p.line(5.6, 9.6, 10.4, 9.6, 1.0, GOLD)
    p.line(21.6, 9.6, 26.4, 9.6, 1.0, GOLD)


def radio(p):
    """The handheld radio (ARP_H9Radio): a short aerial, a green display with its channel, the keys and the grille of the speaker."""
    p.line(11.2, 2.2, 11.2, 10, 1.6, DGRAY)
    p.ell(10, 1.4, 12.4, 3.8, GRAY, w=0.5)
    p.rect(17.6, 6.2, 21.2, 10, GRAY, w=0.6)
    p.rect(8, 9, 24, 30, (62, 66, 74), r=1.8)
    p.line(9.2, 11, 9.2, 28, 0.7, (108, 114, 124))
    p.rect(10.4, 11.4, 21.8, 16.8, (18, 46, 26), w=0.6)
    for x in (12.2, 14.6, 17.0):
        p.line(x, 12.8, x, 15.4, 1.0, (88, 236, 118))
    p.ell(18.4, 14.4, 19.4, 15.4, (88, 236, 118), ol=None)
    p.line(20.4, 12.8, 20.4, 15.4, 0.8, (88, 236, 118))
    for x in (12.0, 16.0, 20.0):
        p.rect(x - 1.3, 18.4, x + 1.3, 20.4, GRAY, w=0.4)
    for y in (22.8, 24.6, 26.4, 28.2):
        p.line(11.4, y, 20.8, y, 0.7, (26, 28, 34))


def smuggler_msr_uniform(p):
    uniform(p, (66, 96, 158), SILV, msr_badge, smuggler=True)


def smuggler_ins_uniform(p):
    uniform(p, OLIVE, (182, 170, 124), ins_badge, smuggler=True)


# ---- ships (ARP_H9Ships)

def ship_deed(p):
    """A title: a sheet with a ship on it, lines of text and a gold seal."""
    p.poly([(5, 3), (22, 3), (27, 8), (27, 29.5), (5, 29.5)], CREAM)
    p.poly([(22, 3), (27, 8), (22, 8)], shade(CREAM, 0.75), w=0.5)
    p.poly([(8, 13.2), (10.5, 10.2), (19, 9.4), (24, 12.2), (19, 14.6), (10, 14.8)], DBLU, w=0.5)
    p.rect(8.2, 14.2, 13, 16, BLU, w=0.4)
    p.poly([(17.5, 10.6), (21, 11.8), (17.5, 12.8)], LBLU, ol=None)
    for y, x1 in ((19, 24), (22, 17), (25, 15.5)):
        p.line(8.4, y, x1, y, 0.8, shade(CREAM, 0.55))
    p.poly([(19.4, 26), (18.6, 31), (21, 29.6), (23.4, 31), (22.6, 26)], RED, w=0.5)
    p.ell(17.6, 20.8, 24.4, 27.6, GOLD, w=0.6)
    star(p, 21, 24.2, 2.2, YEL, ol=None)


def ship_fuel(p):
    """A fuel barrel: greyish red steel with two ribs, a lid with its cap, and a drop."""
    body = (150, 84, 82)
    p.line(6, 6, 6, 28, 0.7, OL)
    p.line(26, 6, 26, 28, 0.7, OL)
    p.ell(6, 25, 26, 31, shade(body, 0.7))
    p.rect(6.4, 6, 25.6, 28, body, ol=None)
    p.rect(8, 7, 10.4, 28.4, shade(body, 1.35), ol=None)
    p.rect(21.8, 7, 25.6, 28, shade(body, 0.74), ol=None)
    for y in (12, 22.4):
        p.rect(5.4, y, 26.6, y + 2, shade(body, 0.82), r=0.8, w=0.5)
        p.line(7.4, y + 0.5, 20, y + 0.5, 0.6, shade(body, 1.4))
    p.ell(5.6, 2.4, 26.4, 9.4, shade(body, 1.18))
    p.ell(8, 3.6, 24, 8.4, shade(body, 0.8), ol=None)
    p.ell(17, 4.4, 21.6, 7, SILV, w=0.5)
    p.ell(13.2, 17, 18.8, 22, YEL, ol=None)
    p.poly([(16, 14.2), (18.5, 18.6), (13.5, 18.6)], YEL, ol=None)


def ship_scrap(p):
    """Scrap: a bent hull plate with rivets, a gear and a cut pipe."""
    p.poly([(3, 20), (14, 14), (29, 19), (25.5, 29), (8, 30)], GRAY)
    p.poly([(3, 20), (14, 14), (16, 17.5), (6.5, 23.6)], SILV, w=0.5)
    for x, y in ((11, 26.6), (17, 26.8), (23, 25.6), (25, 21)):
        p.ell(x - 0.8, y - 0.8, x + 0.8, y + 0.8, DGRAY, ol=None)
    for k in range(8):
        a = math.radians(k * 45 + 12)
        p.line(12 + 4 * math.cos(a), 10 + 4 * math.sin(a), 12 + 7.2 * math.cos(a), 10 + 7.2 * math.sin(a), 2.8, shade(BRN, 0.8))
    p.ell(6.4, 4.4, 17.6, 15.6, BRN)
    p.ell(9.7, 7.7, 14.3, 12.3, BLACK, w=0.5)
    ax = Axis((18.4, 19.2), (27.4, 4.6))
    ax.band(p, 0, ax.len, -2.4, 2.4, DGRAY)
    ax.band(p, 1, ax.len - 1, -1.5, -0.5, SILV, ol=None)
    ax.band(p, ax.len - 3, ax.len, -2.8, 2.8, ORANGE, w=0.5)


def transponder(p):
    """A smuggler's transponder: a black box with an aerial that sends, a lit display, loose wires and a red lamp."""
    ax = Axis((10, 14), (10, 3.4))
    ax.band(p, 0, ax.len, -0.8, 0.8, SILV)
    p.ell(8.2, 1.6, 11.8, 5.2, RED, w=0.5)
    for r in (4.2, 7):
        p.line(10 + r, 3.4 - r * 0.45, 10 + r * 1.15, 3.4, 1, PURP)
        p.line(10 + r * 1.15, 3.4, 10 + r, 3.4 + r * 0.45, 1, PURP)
    p.line(25.4, 24, 29.6, 20, 1.2, RED)
    p.line(25.4, 26.4, 30, 25, 1.2, YEL)
    p.rect(4, 12.6, 26.4, 29, DGRAY, r=1.8)
    p.rect(5.4, 13.8, 25, 15, GRAY, ol=None)
    p.rect(6.6, 16.6, 18, 23.4, BLACK, r=0.6, w=0.5)
    for x, y in ((8.2, 21.4), (10.2, 19.2), (12.2, 20.8), (14.2, 18.2), (16, 20.4)):
        p.rect(x - 0.6, y, x + 0.6, 22.6, PURP, ol=None)
    p.ell(20, 17, 23.6, 20.6, RED, w=0.5)
    p.rect(20, 22.4, 23.6, 26.4, SILV, w=0.5)
    for x in (7.4, 10.8, 14.2):
        p.rect(x, 25, x + 2.4, 27, GRAY, w=0.4)


def cloaking_device(p):
    """The cloaking device: a wrist unit with its strap, and in its window a figure of which one half is only an outline."""
    blue, pale = (70, 140, 250), (170, 212, 255)
    p.rect(10, 1.6, 22, 30.4, BLACK, r=1.2)
    for y in (3.2, 27.4):
        p.rect(12, y, 20, y + 1.4, GRAY, ol=None)
    p.rect(4, 6, 28, 26, DGRAY, r=2.6)
    p.rect(5.6, 7.2, 26.4, 8.2, GRAY, ol=None)
    p.rect(6.6, 9.2, 22, 23.4, (10, 18, 40), r=0.8, w=0.5)
    p.ell(12.2, 10, 16.4, 14.2, blue, ol=None)
    p.rect(10.8, 14.8, 17.8, 22.6, blue, r=1.2, ol=None)
    p.rect(14.3, 9.8, 21.4, 23, (10, 18, 40), ol=None)
    p.path([(14.3, 10.2), (16, 11), (16.2, 13), (14.3, 14.2)], 0.7, pale)
    p.path([(14.3, 14.9), (17.4, 15.2), (17.6, 22.4), (14.3, 22.4)], 0.7, pale)
    for x, y in ((19, 12), (20, 16.4), (19.2, 20.6)):
        p.rect(x, y, x + 0.9, y + 0.9, pale, ol=None)
    p.ell(23.2, 10, 26.4, 13.2, blue, w=0.5)
    for y in (15.4, 18.6):
        p.rect(23.4, y, 26.2, y + 1.8, SILV, w=0.4)


def shielding(p, col, cells):
    """Combat shielding: a belt emitter, its lens lit in the kind's colour under the dome it throws, and one lit cell for each step of strength."""
    dark = shade(col, 0.42)
    p.pie(3, 2, 29, 28, 180, 360, dark, ol=col, w=1.1)
    p.pie(6.4, 5.4, 25.6, 24.6, 180, 360, shade(col, 0.62), ol=None)
    for x0, y0, x1, y1 in ((16, 3, 16, 9), (16, 9, 10, 12.4), (16, 9, 22, 12.4), (10, 12.4, 5, 10.4), (22, 12.4, 27, 10.4)):
        p.line(x0, y0, x1, y1, 0.7, col)
    p.path([(6.6, 9.4), (9.4, 6.2), (12.6, 4.6)], 1.0, WHITE)
    p.rect(2.6, 18.4, 29.4, 25.6, BLACK, r=1.2)
    p.rect(6, 15.4, 26, 29, DGRAY, r=2)
    p.rect(7.4, 16.6, 24.6, 17.8, GRAY, ol=None)
    p.ell(11, 13.4, 21, 23.4, BLACK, w=0.6)
    p.ell(12.6, 15, 19.4, 21.8, col, w=0.5)
    p.ell(14, 16.2, 16.8, 19, WHITE, ol=None)
    for k in range(3):
        x = 9.4 + k * 4.6
        p.rect(x, 24.8, x + 3.6, 27.4, col if k < cells else BLACK, w=0.5)


def shielding_yellow(p):
    shielding(p, YEL, 1)


def shielding_green(p):
    shielding(p, (84, 214, 112), 2)


def shielding_blue(p):
    shielding(p, (84, 156, 250), 3)


def shielding_violet(p):
    shielding(p, (176, 96, 255), 3)


def scrap_metal(p):
    """Scrap metal: a crushed can, a bent bar and a big nut."""
    ax = Axis((3.5, 25.5), (27.5, 12))
    ax.band(p, 0, ax.len, -2.2, 2.2, DGRAY)
    ax.band(p, 1, ax.len - 1, -1.3, -0.4, SILV, ol=None)
    p.poly([(5, 5), (14, 3), (16.5, 8), (14.6, 12.4), (17, 17), (7.4, 19.4), (5, 14.6), (7, 10)], GRAY)
    p.poly([(5, 5), (14, 3), (14.8, 5.2), (5.8, 7.2)], SILV, w=0.5)
    p.poly([(8.6, 9), (14.4, 8), (13.4, 12), (8, 13)], BRN, ol=None)
    p.poly([(22, 17.5), (27.6, 18.6), (29.4, 23.8), (25.8, 28.6), (20, 27.6), (18.2, 22.4)], SILV)
    p.ell(21.2, 20.4, 26.4, 25.6, BLACK, w=0.5)


def waste_oil(p):
    """Waste oil: a dirty black can with a drop, oil running down its side."""
    p.rect(8.5, 4.6, 18, 9.6, DGRAY, r=1.4)
    p.rect(10.6, 6.4, 15.8, 10, BG, ol=None)
    p.rect(20, 4, 24.4, 9.6, BRN, r=0.8)
    p.rect(6, 8.8, 26, 29.4, GRAY, r=2.2)
    p.line(8, 11.6, 8, 27, 0.9, SILV)
    p.poly([(19.6, 9), (25.6, 9), (25.6, 20), (24, 23), (22.8, 18.4), (21.4, 21), (20, 15)], BLACK, ol=None)
    p.ell(10.4, 18.6, 18, 26, BLACK, ol=None)
    p.poly([(14.2, 12.6), (17.8, 21), (10.6, 21)], BLACK, ol=None)
    p.ell(11.8, 21.6, 13.6, 24, BRN, ol=None)


def repair_kit(p):
    """Repair kit: a red tool box, a wrench across it."""
    p.rect(10.5, 4.4, 21.5, 11, DGRAY, r=1.6)
    p.rect(12.6, 6.6, 19.4, 11, BG, ol=None)
    p.rect(3, 9.6, 29, 28.6, DRED, r=1.8)
    p.rect(4, 10.6, 28, 15.4, RED, r=1, ol=None)
    p.rect(3.4, 15.4, 28.6, 16.8, BLACK, ol=None)
    ax = Axis((8.2, 25.6), (21.8, 15))
    ax.band(p, 1, ax.len - 1, -1.7, 1.7, SILV)
    p.ell(18.4, 11.2, 26, 18.8, SILV)
    p.poly([(21.4, 14.6), (23.6, 11), (27.2, 13.6), (23.8, 17)], DRED, ol=None)
    p.ell(5, 22.4, 11.8, 29.2, SILV)
    p.ell(7, 24.4, 9.8, 27.2, DRED, w=0.5)


# Drawn pictures added after the first sheet were made. make_arpicons.py puts them after every other picture (the weapons of H9's reTS too), so that
# adding one moves no frame number.
def empty_can(p):
    """A crushed drink can on its side."""
    p.poly([(4, 13), (11, 9), (15, 11.4), (20, 8.4), (27, 11), (28.4, 19), (25, 24.6), (18, 22.4), (12.6, 25), (5, 22)], RED)
    p.poly([(8, 12.6), (13, 13.4), (12, 22), (7.4, 20.6)], SILV, ol=None)
    p.line(16, 11.6, 17.4, 22, 1.0, DGRAY)
    p.line(21.4, 10, 20.4, 22.4, 0.8, DGRAY)
    p.ell(24, 11.4, 29.4, 23.4, SILV)
    p.ell(25.8, 14.4, 27.8, 18, BLACK, ol=None)


def broken_bottle(p):
    """The neck of a bottle with sharp edges, and a splinter."""
    p.rect(12.6, 3, 18.4, 6.4, DGRN, r=0.8)
    p.poly([(13.4, 6.4), (17.6, 6.4), (18.2, 11), (23, 15.6), (23.4, 22), (20.4, 18.6), (18.6, 25.6), (15.4, 19.4), (12.4, 27), (11, 20.4), (7.8, 23.4), (8, 15.6), (12.8, 11)], DGRN)
    p.line(14.6, 8, 14.2, 12, 0.8, SILV)
    p.line(11, 15.4, 10.4, 18.6, 0.9, SILV)
    p.poly([(23, 27.4), (28.6, 24.6), (27, 29)], DGRN)


def old_newspaper(p):
    """A folded newspaper with a headline, a picture and lines."""
    p.poly([(5, 8), (25, 4.6), (28, 24), (8, 28)], TAN)
    p.poly([(8, 10.4), (22.8, 8), (23.2, 10.6), (8.4, 13)], BLACK, ol=None)
    p.poly([(8.8, 15), (14.8, 14), (15.8, 20.6), (9.8, 21.6)], DGRAY, ol=None)
    for i in range(4):
        p.line(17, 14 + i * 2.5, 24 + i * 0.3, 12.9 + i * 2.5, 0.8, GRAY)
    p.line(10.6, 24.2, 25.2, 21.8, 0.8, GRAY)


def dirty_rag(p):
    """A crumpled cloth with stains."""
    p.poly([(5, 12), (11, 6), (17, 8.4), (24, 5.4), (28, 13), (25.4, 18.6), (28, 25), (20, 27.4), (14, 24.4), (7, 27), (4, 20.4)], SILV)
    p.path([(11, 6.6), (12.6, 13), (9, 20)], 0.9, GRAY)
    p.path([(23.6, 6.4), (20, 13.6), (22, 25)], 0.9, GRAY)
    p.ell(13.4, 13.6, 19.4, 19, BRN, ol=None)
    p.ell(7, 14, 9.6, 17, BRN, ol=None)
    p.ell(22.6, 19.4, 25, 22, BRN, ol=None)


def rotten_food(p):
    """An eaten apple, brown, with a fly."""
    p.poly([(10, 9), (22, 9), (19.4, 14.6), (19.4, 20), (23, 26), (16, 28), (9, 26), (12.6, 20), (12.6, 14.6)], TAN)
    p.poly([(9, 8), (13, 6.6), (16, 8), (19, 6.6), (23, 8), (21.4, 11), (10.6, 11)], BRN)
    p.poly([(9.4, 24.4), (22.6, 24.4), (22, 27.6), (16, 29), (10, 27.6)], BRN)
    p.line(16, 7.6, 18, 3, 1.1, DGRAY)
    p.ell(14.8, 16, 17.2, 19.4, BLACK, ol=None)
    p.ell(25, 11, 28, 13.6, BLACK, ol=None)
    p.line(25.4, 10.8, 23.6, 9, 0.6, SILV)
    p.line(27.4, 10.8, 29, 9, 0.6, SILV)


def dead_battery(p):
    """A battery cell that leaks."""
    p.rect(13, 3.4, 19, 6.6, SILV, r=0.6)
    p.rect(9, 6, 23, 27, DGRAY, r=1.8)
    p.rect(9, 6, 23, 12, BRN, r=1.6)
    p.line(11.2, 8, 11.2, 25, 0.9, GRAY)
    p.line(14, 19, 18.6, 19, 1.3, SILV)
    p.poly([(17, 24), (24, 22.4), (26.4, 28), (19, 29.6)], DGRN)


def writ(p):
    """A declaration of war: a parchment rolled at both ends, a sword over lines of writing, a red wax seal with its ribbons."""
    edge = shade(TAN, 0.82)
    p.poly([(7, 5), (25, 5), (24.2, 12), (25, 19), (24.4, 27), (7.6, 27), (7, 20), (7.8, 12)], CREAM)
    p.rect(4, 2.6, 28, 7, TAN, r=2.1)
    p.line(6, 5.6, 26, 5.6, 0.7, edge)
    p.rect(4, 25, 28, 29.4, TAN, r=2.1)
    p.line(6, 28, 26, 28, 0.7, edge)
    p.poly([(9.2, 10.2), (10.6, 9.2), (20.4, 9.2), (22.8, 10.2), (20.4, 11.2), (10.6, 11.2)], SILV, w=0.5)
    p.rect(11.4, 7.8, 12.8, 12.6, GOLD, w=0.4)
    for y, x1 in ((15, 22.6), (17.8, 22.6), (20.6, 15), (23.2, 14)):
        p.line(9.8, y, x1, y, 0.9, shade(CREAM, 0.5))
    p.poly([(17.4, 23), (15.6, 30.6), (18.4, 29.4), (20, 31.4), (21.4, 24)], DRED, w=0.5)
    p.poly([(20.4, 24), (21.6, 31.4), (23.4, 29.4), (26, 30.4), (24, 23)], DRED, w=0.5)
    p.ell(16, 17.4, 25.6, 27, RED)
    p.ell(18, 19.4, 23.6, 25, shade(RED, 0.78), w=0.4)
    star(p, 20.8, 22.3, 2.2, shade(RED, 1.35), ol=None)


def water_bottle(p):
    """A clear bottle of water with a blue cap and a drop on its label."""
    water, clear = (96, 178, 236), (190, 222, 244)
    p.rect(12.8, 2.6, 19.2, 6.6, BLU, r=0.8)
    p.poly([(13.4, 6.6), (18.6, 6.6), (19, 9), (22.4, 12.4), (22.4, 28), (21, 29.4), (11, 29.4), (9.6, 28), (9.6, 12.4), (13, 9)], clear)
    p.poly([(10.4, 13.4), (21.6, 13.4), (21.6, 27.6), (20.6, 28.6), (11.4, 28.6), (10.4, 27.6)], water, ol=None)
    p.rect(9.6, 15.6, 22.4, 24, WHITE, ol=OL)
    p.poly([(16, 16.4), (18.2, 20), (16, 22.8), (13.8, 20)], BLU, ol=None)
    p.ell(13.8, 18.6, 18.2, 23, BLU, ol=None)
    p.line(12, 25.6, 12, 27.6, 0.9, WHITE)


def electronic_lockpick(p):
    """The Electronic Lockpick: a handheld drill with a pistol grip, a small green screen and a red LED, a drill bit throwing sparks, and a probe on a cable."""
    lit = (110, 246, 140)
    p.path([(11.6, 28), (13, 30.6), (18, 30.6), (20.4, 27.4), (23.6, 27)], 0.9, (90, 200, 255))
    p.rect(23.2, 25.4, 28.6, 29.2, ORANGE, r=0.6, w=0.5)
    p.line(28.6, 27.3, 30.6, 27.3, 0.6, SILV)
    p.poly([(9, 18), (15.4, 18), (13.6, 28.6), (7.6, 28.6)], BLACK)
    p.line(9.4, 21, 13.6, 21, 0.5, DGRAY)
    p.rect(3.4, 7.6, 21.2, 18.8, DGRAY, r=2)
    p.rect(5, 8.8, 19.6, 9.8, GRAY, ol=None)
    p.rect(5.8, 11, 14.4, 16.6, (8, 30, 16), r=0.6, w=0.5)
    for x0, x1, y in ((7, 9.4, 12.8), (10.2, 13, 12.8), (7, 12, 14.8)):
        p.line(x0, y, x1, y, 0.6, lit)
    p.ell(15.8, 11, 18.6, 13.8, RED, w=0.5)
    p.ell(16.6, 11.6, 17.4, 12.4, (255, 190, 180), ol=None)
    p.rect(15.8, 15, 19, 16.8, SILV, w=0.4)
    p.rect(21.2, 10, 24.8, 16.4, SILV, r=0.6)
    p.line(22.4, 10.6, 22.4, 15.8, 0.5, GRAY)
    p.poly([(24.8, 11.4), (30, 13.2), (24.8, 15)], GRAY)
    p.line(25.6, 12, 28.2, 14.2, 0.4, SILV)
    for x0, y0, x1, y1 in ((28.6, 10.4, 30.4, 8), (29.8, 12, 31.4, 11.2), (29, 15.8, 30.8, 18)):
        p.line(x0, y0, x1, y1, 0.9, YEL)


def cloning_insurance(p):
    """Cloning Insurance: a medical policy card, a red cross on its left and a DNA helix on its right, under a blue band."""
    p.rect(2.6, 6, 29.4, 26.4, CREAM, r=2)
    p.rect(3.3, 6.7, 28.7, 10.2, BLU, ol=None)
    for x in (5, 7.4, 9.8):
        p.rect(x, 7.8, x + 1.6, 9.2, WHITE, ol=None)
    p.rect(7.2, 12.4, 10.6, 23.6, RED, w=0.5)
    p.rect(3.3, 16.3, 14.5, 19.7, RED, w=0.5)
    p.rect(7.6, 16.7, 10.2, 19.3, RED, ol=None)
    a = [(16.6 + i * 0.5, 18 + 3.6 * math.sin(i * 0.5 * math.pi / 3.0)) for i in range(23)]
    b = [(x, 36 - y) for x, y in a]
    for i in range(1, 22, 3):
        p.line(a[i][0], a[i][1], b[i][0], b[i][1], 0.5, GRAY)
    p.path(a, 0.9, DBLU)
    p.path(b, 0.9, PURP)
    p.line(16.6, 24.4, 27.4, 24.4, 0.5, DGRAY)


def space_suit(p):
    """Space Suit: a white suit with a round helmet and its gold visor, an air pack at the back and blue cuffs."""
    p.rect(4.6, 12.6, 9.6, 26, GRAY, r=1.4)
    p.line(6, 14.6, 8.2, 14.6, 0.6, DGRAY)
    p.line(6, 17.4, 8.2, 17.4, 0.6, DGRAY)
    p.poly([(10, 13), (22, 13), (24.4, 20), (22.6, 30), (9.4, 30), (7.6, 20)], WHITE)
    p.rect(22, 14, 26.6, 22.6, WHITE, r=1.2)
    p.rect(22.2, 21.6, 26.6, 24, BLU, r=0.6, w=0.5)
    p.rect(11.6, 18, 20.4, 22.4, SILV, r=0.8, w=0.5)
    p.ell(12.6, 19, 14.6, 21, RED, ol=None)
    p.ell(15, 19, 17, 21, GRN, ol=None)
    p.line(10.4, 26.4, 21.6, 26.4, 0.6, GRAY)
    p.rect(14.6, 25.4, 17.4, 30, BLU, r=0.4, w=0.5)
    p.ell(8.8, 1.6, 23.2, 15.4, WHITE)
    p.ell(10.8, 4.2, 21.2, 12.8, GOLD, w=0.6)
    p.ell(12.4, 5.2, 16, 8, shade(YEL, 1.1), ol=None)
    p.rect(11, 13.6, 21, 15.6, SILV, r=0.6, w=0.5)


def oxygen_tank(p):
    """Oxygen Tank: a green cylinder with a white shoulder, a valve with its gauge, and O2 on it."""
    body = DGRN
    p.rect(8.4, 9, 23.6, 30.4, body, r=3)
    p.rect(10, 10.6, 12.6, 29, shade(body, 1.45), ol=None)
    p.rect(20.6, 10.6, 23, 29, shade(body, 0.75), ol=None)
    p.ell(8.4, 5.6, 23.6, 13.4, WHITE)
    p.rect(14, 2, 18, 6.4, SILV, w=0.5)
    p.rect(11.6, 1.6, 20.4, 3.4, GRAY, r=0.6, w=0.5)
    p.ell(19.6, 3.4, 25.6, 9.4, SILV, w=0.5)
    p.line(22.6, 6.4, 24, 5, 0.5, RED)
    w = p.text_w("O2", 7)
    p.text(16 - w / 2, 15.4, "O2", WHITE, 7)
    p.line(9.4, 26.4, 22.6, 26.4, 0.6, shade(body, 0.6))


def crafting_bench(p):
    """A crafting bench: a heavy wooden top on steel legs, a vice at its corner, a drawer and a hammer on it."""
    p.rect(4.6, 17, 8, 30, GRAY)
    p.rect(24, 17, 27.4, 30, GRAY)
    p.rect(7, 25, 25, 27.4, DGRAY, w=0.5)
    p.rect(11.4, 18, 23, 23.6, DGRAY, r=0.6)
    p.rect(15.4, 20, 19, 21.4, SILV, ol=None)
    p.rect(2, 13.6, 30, 18.4, TAN, r=0.8)
    p.rect(3, 14.4, 29, 15.6, shade(TAN, 1.25), ol=None)
    p.line(6, 17, 20, 17, 0.6, BRN)
    # the vice
    p.rect(4, 10.6, 12, 14, DGRAY, w=0.5)
    p.rect(3.4, 5.4, 7, 11.4, BLU)
    p.rect(9, 5.4, 12.4, 11.4, BLU)
    p.rect(12, 7.6, 16, 9.2, SILV, w=0.5)
    p.line(15.6, 5.4, 15.6, 11.4, 1.1, SILV)
    # the hammer
    ax = Axis((17.6, 12.6), (27.4, 5.4))
    ax.band(p, 0, ax.len, -0.9, 0.9, BRN, w=0.5)
    p.poly([(23.4, 3.6), (26, 2), (30.4, 8), (27.8, 9.8)], SILV)


def _bench(p, top, frame, drawer):
    p.rect(4.6, 17, 8, 30, frame)
    p.rect(24, 17, 27.4, 30, frame)
    p.rect(7, 25, 25, 27.4, shade(frame, 0.7), w=0.5)
    p.rect(11.4, 18, 23, 23.6, drawer, r=0.6)
    p.rect(15.4, 20, 19, 21.4, SILV, ol=None)
    p.rect(2, 13.6, 30, 18.4, top, r=0.8)
    p.rect(3, 14.4, 29, 15.6, shade(top, 1.25), ol=None)


def gun_bench(p):
    """A gun bench: olive steel, a barrel in the vice, cartridges standing on it."""
    _bench(p, BRN, OLIVE, DGRN)
    p.rect(6, 8.4, 11, 14, OLIVE, w=0.5)
    p.poly([(2, 7.4), (17, 5), (17.4, 7.8), (2.4, 10.2)], DGRAY)
    p.line(4, 8, 16, 6.2, 0.7, SILV)
    for x in (19.4, 23, 26.6):
        p.poly([(x, 13.6), (x, 8), (x + 1.2, 5), (x + 2.4, 8), (x + 2.4, 13.6)], GOLD, w=0.5)


def medical_bench(p):
    """A medical bench: white enamel, a bottle, and a box with a red cross."""
    _bench(p, SILV, WHITE, (120, 176, 172))
    p.rect(16, 4, 28.4, 14, WHITE, r=0.8)
    p.rect(21, 5.6, 23.4, 12.4, RED, ol=None)
    p.rect(18.8, 7.8, 25.6, 10.2, RED, ol=None)
    p.rect(5, 7, 11, 14, AMBER, r=1)
    p.rect(6.6, 3.4, 9.4, 7, BLACK, w=0.5)
    p.rect(5.6, 9, 10.4, 11.8, CREAM, ol=None)


def steel_plate(p):
    """Steel plates: two of them, clean and bright, with a rivet in each corner."""
    p.poly([(7, 4), (30, 8), (26, 25), (3.4, 20.4)], GRAY)
    p.poly([(5, 8.4), (28.4, 12.4), (24.4, 29.4), (2, 25)], SILV)
    p.poly([(6.4, 10.2), (26.6, 13.6), (25.9, 16.6), (5.6, 13.2)], WHITE, ol=None)
    p.line(6, 21.4, 20, 23.9, 0.8, GRAY)
    for x, y in ((6.9, 11.6), (25.2, 15), (22.8, 26.2), (5, 22.8)):
        p.ell(x - 1, y - 1, x + 1, y + 1, DGRAY, ol=None)


def clean_cloth(p):
    """Clean cloth, folded, with a blue hem."""
    p.poly([(3, 19), (19, 25.4), (29.6, 18.6), (29.6, 22.8), (19, 30), (3, 23.2)], SILV)
    p.poly([(3, 13.4), (19, 19.8), (29.6, 13), (29.6, 17.2), (19, 24.2), (3, 17.6)], WHITE)
    p.poly([(13.4, 4.4), (29.6, 10.4), (19, 17.6), (3, 11.2)], WHITE)
    p.poly([(3, 11.2), (19, 17.6), (19, 19.6), (3, 13.2)], SILV, w=0.5)
    p.line(6, 10.4, 19.2, 15.8, 1.2, BLU)
    p.line(19.2, 15.8, 26.8, 10.8, 1.2, BLU)


def antiseptic(p):
    """A brown bottle of spirit with a white label and a red cross."""
    p.rect(8, 12, 24, 30, AMBER, r=2)
    p.rect(12.4, 6, 19.6, 13, AMBER, w=0.6)
    p.rect(11.4, 2, 20.6, 7, WHITE, r=0.6)
    p.rect(9, 15.4, 23, 26.6, CREAM, ol=None)
    p.rect(14.8, 16.6, 17.2, 25.4, RED, ol=None)
    p.rect(11.6, 19.8, 20.4, 22.2, RED, ol=None)


def weapon_grip(p):
    """A pistol grip wrapped in cloth and tape."""
    p.poly([(9, 3), (25, 3), (25, 9), (21, 10), (17, 29.4), (7, 27), (11.4, 10), (9, 9)], BRN)
    for y in (12, 16.4, 20.8, 25):
        x = 11 - (y - 12) * 0.24
        p.line(x, y + 1.6, x + 9, y - 0.8, 1.7, CREAM)
    p.rect(8, 3, 26, 8, DGRAY, r=0.8)
    p.rect(9.4, 4, 24.6, 5, GRAY, ol=None)


def spring_set(p):
    """Two springs, a long one and a short one."""
    for x0, x1, y0, n in ((4, 15, 4, 8), (18.6, 28, 11.6, 6)):
        for i in range(n):
            y = y0 + i * 2.9
            p.line(x0, y + 1.8, x1, y + 0.2, 2.2, OL)
            p.line(x0 + 0.4, y + 1.7, x1 - 0.4, y + 0.3, 1.2, SILV)


def gun_barrel(p):
    """A plain barrel, lying from corner to corner, its mouth towards us."""
    p.poly([(3, 23.4), (22.4, 4), (27.6, 9.2), (8.2, 28.6)], DGRAY)
    p.poly([(5.2, 23), (22.6, 5.6), (24, 7), (6.6, 24.4)], GRAY, ol=None)
    p.ell(20.4, 2.6, 29.4, 11.6, GRAY)
    p.ell(22.8, 5, 27, 9.2, BLACK, ol=None)
    p.poly([(2.6, 21), (5.6, 18), (13.4, 25.8), (10.4, 28.8)], DGRAY)


def rifled_barrel(p):
    """A better one: bright steel, ribs on it, and rifling in its mouth."""
    p.poly([(3, 23.4), (22.4, 4), (27.6, 9.2), (8.2, 28.6)], GRAY)
    p.poly([(5.2, 23), (22.6, 5.6), (24.2, 7.2), (6.8, 24.6)], WHITE, ol=None)
    for k in (0, 4, 8):
        p.line(9.4 + k, 17.4 - k, 14.4 + k, 22.4 - k, 0.9, DGRAY)
    p.ell(19.6, 1.8, 30.2, 12.4, SILV)
    p.ell(22, 4.2, 27.8, 10, BLACK, ol=None)
    for a in range(0, 360, 60):
        c, s = math.cos(math.radians(a)), math.sin(math.radians(a))
        p.line(24.9 + 2.9 * c, 7.1 + 2.9 * s, 24.9 + 1.5 * c, 7.1 + 1.5 * s, 0.8, GOLD)
    p.poly([(2.6, 21), (5.6, 18), (13.4, 25.8), (10.4, 28.8)], GOLD)


def _action(p, body, light, trigger):
    p.poly([(2.6, 9), (27, 9), (29.4, 12), (29.4, 18), (19, 18), (17, 21), (9, 21), (7, 18), (2.6, 18)], body)
    p.rect(4, 10.4, 26.6, 12, light, ol=None)
    p.rect(12, 13.2, 22, 16, BLACK, w=0.4)
    p.line(23, 9, 28, 3.6, 2.4, OL)
    p.line(23.2, 8.8, 27.6, 4, 1.3, light)
    p.line(10, 21, 10, 27.4, 0.9, OL)
    p.line(10, 27.4, 18, 27.4, 0.9, OL)
    p.line(18, 27.4, 18.6, 19.6, 0.9, OL)
    p.line(14, 20.4, 13, 25.4, 1.7, trigger)


def gun_action(p):
    """The action of a gun: its housing, the hammer up, a trigger in its guard."""
    _action(p, DGRAY, GRAY, SILV)


def fitted_action(p):
    """The same, filed and polished."""
    _action(p, SILV, WHITE, GOLD)
    for x in (5.4, 26.4):
        p.ell(x - 1, 14, x + 1, 16, GOLD, w=0.4)


def crystal(p, dark, mid, light, pale):
    """A cluster of mining crystals on a lump of rock: three six-sided crystals with pointed ends, each with a dark, a light and a middle facet,
    and a glint (the mining plugin's crystals, as crystal.mdl draws them: Quartz, Azurite, Verdite, Aurite, Pyrope, Voidstone)."""
    def prism(a, b, w, tip):
        ax = Axis(a, b)
        top = ax.len - tip
        h = w / 2.0
        p.poly([ax.at(0, -h), ax.at(top, -h), ax.at(ax.len, 0), ax.at(top, h), ax.at(0, h)], mid, w=0.8)
        i = 0.45   # the facets inside the edge
        p.poly([ax.at(0.2, -h + i), ax.at(top, -h + i), ax.at(ax.len - 1.2, -0.25), ax.at(top, -h / 3)], dark, ol=None)
        p.poly([ax.at(0.2, -h / 3), ax.at(top, -h / 3), ax.at(ax.len - 1.2, -0.25), ax.at(ax.len - 1.2, 0.25), ax.at(top, h / 3), ax.at(0.2, h / 3)], light, ol=None)
        p.poly([ax.at(top, -h / 3), ax.at(ax.len - 0.9, 0), ax.at(top, h / 3)], pale, ol=None)
        p.line(*ax.at(top, -h + i), *ax.at(top, h - i), 0.35, pale)
        p.line(*ax.at(1.2, -0.1), *ax.at(top - 1.5, -0.1), 0.6, pale)
    p.poly([(2.6, 30.4), (4.4, 26), (9, 24.2), (16, 23.6), (23.4, 24.2), (27.8, 26), (29.4, 30.4)], (92, 80, 70), w=0.8)
    p.poly([(5.4, 29.4), (7, 26.6), (11, 25.4), (15, 25.4), (12.6, 28.2), (8.4, 29.4)], (128, 114, 98), ol=None)
    prism((10.6, 27.6), (4.2, 9.6), 7, 4.6)
    prism((21.8, 27.6), (28.2, 11.6), 6.6, 4.4)
    prism((16, 28), (16.2, 1.6), 9, 6)
    prism((20.6, 29.6), (23.2, 19.4), 4.6, 3)
    # the glint
    p.poly([(21.2, 4.6), (21.9, 7), (24.4, 7.7), (21.9, 8.4), (21.2, 10.8), (20.5, 8.4), (18, 7.7), (20.5, 7)], (255, 255, 255), ol=None)


def spice(p):
    """A lump of spice (the mining plugin's, as w_spice.mdl draws it): plates of dark rust crust with hot amber glowing in the cracks between them,
    a few amber grains, and gold dust."""
    p.line(2.6, 28.4, 29.4, 28.4, 1.4, (62, 50, 44))
    p.poly([(3, 27.5), (3.6, 22), (6.4, 17.6), (8.6, 12.6), (12.8, 9.4), (16.4, 7.6), (20.8, 8.6), (24.4, 11.8), (26.6, 16.4), (28.6, 21), (29, 27.5)],
           (255, 180, 56), w=0.8)
    n1, n2, n3, n4, n5, a, b = (12.4, 15.8), (19.6, 14.4), (9.4, 22.4), (17.2, 21.2), (23.6, 21.8), (9.8, 18.6), (23.2, 17.2)
    plates = [[(3, 27.5), (3.6, 22), (6.4, 17.6), a, n3, (7.4, 27.5)], [(6.4, 17.6), (8.6, 12.6), (12.8, 9.4), n1, a],
              [(12.8, 9.4), (16.4, 7.6), (20.8, 8.6), n2, n1], [(20.8, 8.6), (24.4, 11.8), (26.6, 16.4), b, n2], [a, n1, n2, b, n4, n3],
              [b, (26.6, 16.4), (28.6, 21), n5, n4], [(7.4, 27.5), n3, n4, (17.8, 27.5)], [(17.8, 27.5), n4, n5, (28.6, 21), (29, 27.5)]]
    for k, pl in enumerate(plates):
        cx, cy = sum(x for x, _ in pl) / len(pl), sum(y for _, y in pl) / len(pl)
        inset = []
        for x, y in pl:   # each plate drawn in from its edges: the glow shows between them
            d = math.hypot(x - cx, y - cy)
            f = max(0.0, 1 - 0.7 / d)
            inset.append((cx + (x - cx) * f, min(26.8, cy + (y - cy) * f)))
        p.poly(inset, (104, 42, 16) if k % 2 else (128, 54, 20), ol=None)
        # the lit upper edge of the crust
        top = min(range(len(inset)), key=lambda i: inset[i][1] + inset[(i + 1) % len(inset)][1])
        q = inset[(top + 1) % len(inset)]
        p.line(inset[top][0], inset[top][1], q[0], q[1], 0.6, (186, 94, 34))
        # a pore glowing in it
        if k % 3 == 1:
            p.rect(cx - 0.5, cy - 0.5, cx + 0.5, cy + 0.5, (255, 196, 84), ol=None)
    for x, y in ((6.2, 24.6), (21.4, 24.8), (15.2, 12.4), (24.6, 15.4)):
        p.rect(x - 0.4, y - 0.4, x + 0.4, y + 0.4, (255, 228, 140), ol=None)
    # grains on it and beside it
    for x, y, r in ((16.2, 7.4, 1.6), (11, 9.6, 1.2), (29.4, 25.6, 1.3)):
        p.poly([(x, y - r * 1.4), (x + r, y), (x, y + r), (x - r, y)], (220, 128, 36), w=0.5)
        p.poly([(x, y - r * 1.4), (x + r, y), (x, y)], (255, 206, 110), ol=None)


def clarity_serum(p):
    """Clarity Serum (the mining plugin's cure of a Spice addiction): a glass vial of pale, clear blue serum with a white cap, a white label with a
    blue cross, and a glint."""
    p.rect(10, 9, 22, 30, (196, 222, 240), r=2.6)
    p.rect(11.2, 14, 20.8, 28.8, (104, 206, 246), r=1.8, ol=None)
    p.rect(11.2, 14, 20.8, 15.4, (186, 240, 255), ol=None)
    p.rect(12.4, 5.6, 19.6, 9.6, (180, 188, 204), w=0.6)
    p.rect(11.4, 1.6, 20.6, 6.2, WHITE, r=0.8)
    p.rect(11.6, 18.4, 20.4, 25.6, WHITE, ol=None)
    p.rect(15, 19.2, 17, 24.8, (46, 120, 214), ol=None)
    p.rect(13, 21, 19, 23, (46, 120, 214), ol=None)
    p.line(12.6, 11, 12.6, 27, 0.8, (240, 252, 255))


def abyss_ichor(p):
    """Abyss Ichor (the asteroid's great beasts carry it): a round stoppered flask of black ichor with a violet sheen, a drop running down its neck."""
    p.ell(5, 11, 27, 31, (150, 132, 170))
    p.ell(6.6, 15.6, 25.4, 29.6, (34, 16, 48), ol=None)
    p.ell(9, 17, 17, 22.4, (110, 52, 170), ol=None)
    p.ell(10.4, 17.8, 13.4, 20.2, (196, 140, 255), ol=None)
    p.rect(12.6, 5, 19.4, 13, (150, 132, 170), w=0.6)
    p.rect(13.4, 8, 18.6, 13.2, (34, 16, 48), ol=None)
    p.rect(11.8, 1.4, 20.2, 5.6, (128, 86, 54), r=0.8)
    p.poly([(19.6, 7), (21, 10.4), (20.2, 11.6), (19, 10.6)], (60, 24, 84), w=0.4)
    p.line(23.4, 21, 21.6, 26.6, 0.7, (200, 176, 226))


def market_stall(p):
    """A Market Stall (ARP_H9Stalls): a wooden counter with goods on it under a striped awning with a scalloped edge, on two posts."""
    p.rect(4.6, 9, 6.6, 29, BRN, w=0.5)
    p.rect(25.4, 9, 27.4, 29, BRN, w=0.5)
    # the counter, and what is for sale on it: fruit, a crate, a bottle
    p.rect(3, 20.4, 29, 29.6, TAN, r=0.6)
    for x in (9.4, 16, 22.6):
        p.line(x, 21.6, x, 28.6, 0.5, BRN)
    p.rect(3.8, 21, 28.2, 22, shade(TAN, 1.22), ol=None)
    for x, c in ((8, ORANGE), (10.6, RED), (9.2, YEL)):
        p.ell(x - 1.5, 16.8 if x != 9.2 else 15.2, x + 1.5, 19.8 if x != 9.2 else 18.2, c, w=0.5)
    p.rect(13.4, 15, 19.4, 20.4, BRN, w=0.5)
    p.line(13.8, 17.6, 19, 17.6, 0.5, DBRN)
    p.rect(21.6, 13.4, 24.4, 20.4, GRN, r=0.6, w=0.5)
    p.rect(22.2, 11.4, 23.8, 13.6, DGRN, w=0.4)
    # the awning: stripes, its scalloped edge
    p.poly([(2, 9.6), (5.6, 3), (26.4, 3), (30, 9.6)], RED, w=0.7)
    for k in range(1, 5, 2):
        t0, t1, b0, b1 = 5.6 + k * 4.16, 5.6 + (k + 1) * 4.16, 2 + k * 5.6, 2 + (k + 1) * 5.6
        p.poly([(t0, 3.4), (t1, 3.4), (b1, 9.2), (b0, 9.2)], CREAM, ol=None)
    for k in range(5):
        x = 2 + k * 5.6
        p.pie(x, 7, x + 5.6, 12, 0, 180, RED if k % 2 == 0 else CREAM, w=0.5)


def scanning_device(p):
    """The Scanning Device (ARP_H9Cloak): a handheld scanner with an aerial, its round screen sweeping and showing a hidden figure as an outline."""
    blue, pale = (70, 140, 250), (170, 212, 255)
    p.line(22.6, 6.4, 26.4, 1.8, 1.2, GRAY)
    p.ell(25.4, 0.8, 28, 3.4, RED, w=0.4)
    p.rect(6, 5, 26, 30, DGRAY, r=2.8)
    p.rect(7.6, 6.4, 24.4, 7.4, GRAY, ol=None)
    p.ell(8, 7.8, 24, 23.8, (10, 18, 40), w=0.6)
    p.ring(10.6, 10.4, 21.4, 21.2, (40, 80, 150), 0.4)
    p.ring(13.2, 13, 18.8, 18.6, (40, 80, 150), 0.4)
    p.pie(9, 8.8, 23, 22.8, 300, 350, (60, 120, 220), ol=None)
    p.line(16, 15.8, 21.6, 10.2, 0.5, pale)
    # the figure found: a dashed outline
    p.ring(16.2, 11, 19.2, 14, pale, 0.6)
    p.path([(15.6, 20.4), (16, 15.2), (19.4, 15.2), (19.8, 20.4)], 0.6, pale)
    for x in (9.6, 14.6, 19.6):
        p.rect(x, 25.4, x + 2.8, 27.6, blue if x != 14.6 else SILV, r=0.4, w=0.4)


def faction_turret(p):
    """The Faction Turret (ARP_H9Turrets): ts_matchmode's sentry gun, two barrels on a head with a red eye, standing on three legs."""
    dark, mid, light, blue = (46, 50, 58), (88, 94, 106), (150, 158, 172), (70, 130, 235)
    p.line(15, 18, 5.4, 29.4, 2.4, mid)                       # the legs
    p.line(17, 18, 26.6, 29.4, 2.4, mid)
    p.line(16, 18, 16, 29.8, 2.4, light)
    for x in (3.4, 14.2, 24.8):
        p.rect(x, 28.6, x + 3.8, 30.6, dark, r=0.6, w=0.5)
    p.rect(12.6, 15.4, 19.4, 20.6, dark, r=1)                 # the turning ring
    p.rect(13.6, 17.2, 18.4, 18.6, blue, ol=None)
    p.rect(17.6, 5.6, 30.6, 8, light, r=0.5, w=0.6)           # the barrels
    p.rect(17.6, 10, 30.6, 12.4, light, r=0.5, w=0.6)
    for y in (5.6, 10):
        p.rect(27.6, y - 0.5, 30.8, y + 2.9, dark, r=0.4, w=0.5)
    p.rect(3.6, 3, 21, 15.4, mid, r=2.4)                      # the head
    p.rect(5, 4.4, 19.6, 6.6, light, r=1, ol=None)
    p.rect(3.6, 11.6, 21, 13.4, blue, ol=None)
    p.ell(11.4, 6.6, 17.8, 12.2, dark, w=0.6)
    p.ell(12.8, 7.8, 16.4, 11, (240, 60, 40), ol=None)
    p.ell(13.4, 8.2, 14.8, 9.4, WHITE, ol=None)


def faction_transporter(p):
    """The Faction Transporter (ARP_H9Turrets): ts_matchmode's pad seen from above its edge, its ring lit and the light rising from it."""
    dark, mid, light, blue, pale = (46, 50, 58), (88, 94, 106), (150, 158, 172), (60, 130, 240), (170, 214, 255)
    for x, top, col in ((7.6, 9.4, (30, 66, 130)), (11.6, 4.4, (42, 92, 180)), (15.2, 1.8, blue), (18.8, 5.2, (42, 92, 180)), (22.8, 10, (30, 66, 130))):
        p.line(x, 21, x, top, 1.5, col)                       # the light
    p.line(16, 21, 16, 5, 0.7, pale)
    p.poly([(7, 17.4), (25, 17.4), (31, 25.4), (1, 25.4)], mid)                    # the plate and its front edge
    p.poly([(1, 25.4), (31, 25.4), (30, 29.6), (2, 29.6)], dark)
    p.rect(4, 26.6, 9, 28.2, blue, ol=None)
    p.rect(23, 26.6, 28, 28.2, blue, ol=None)
    p.rect(13.4, 26.6, 18.6, 28.2, light, ol=None)
    p.ell(6.4, 18, 25.6, 25, dark, w=0.5)
    p.ell(7.8, 18.6, 24.2, 24.4, blue, ol=None)
    p.ell(10.4, 19.6, 21.6, 23.4, (18, 34, 72), ol=None)
    p.ell(13.2, 20.4, 18.8, 22.6, pale, ol=None)
    p.poly([(12.6, 13.4), (16, 8.6), (19.4, 13.4), (17.2, 13.4), (17.2, 17), (14.8, 17), (14.8, 13.4)], WHITE, w=0.7)


def lens(p, glass, deep, light, rim, rim_light, glint):
    """A lens ground from crystal, standing turned a little away in its ring: the ring's far edge seen beyond the glass, the glass deeper towards its rim,
    the curve of its face caught by a light crescent, and a glint."""
    def arc(cx, cy, rx, ry, a0, a1, w, col):
        n = 10
        p.path([(cx + rx * math.cos(math.radians(a0 + (a1 - a0) * i / n)), cy + ry * math.sin(math.radians(a0 + (a1 - a0) * i / n))) for i in range(n + 1)], w, col)
    p.ell(5.4, 2.6, 27.6, 29.4, rim, w=0.8)
    p.ell(9.2, 4.4, 26.2, 27.6, shade(rim, 0.6), ol=None)     # the ring's inside, beyond the glass
    p.ell(6.8, 4.2, 24.2, 27.8, deep, ol=None)                # the glass, deep at its rim
    p.ell(8.4, 6.6, 22.6, 25.4, glass, ol=None)
    p.ell(10.6, 9.6, 19.6, 21.4, shade(glass, 1.12), ol=None)
    arc(15.5, 16, 6.4, 9.6, 195, 265, 0.9, light)             # the face's curve, lit
    arc(15.5, 16, 7.2, 10.4, 20, 70, 0.6, shade(light, 0.85))
    arc(16.5, 16, 10.6, 13.2, 200, 300, 0.5, rim_light)       # the ring's lit edge
    if glint:
        p.poly([(11.6, 5.4), (12.3, 8.6), (15.4, 9.4), (12.3, 10.2), (11.6, 13.4), (10.9, 10.2), (7.8, 9.4), (10.9, 8.6)], WHITE, ol=None)
    else:
        p.ell(10.4, 9, 12.8, 11.6, WHITE, ol=None)


def focusing_lens(p):
    """A Focusing Lens (crafting_gun.ini): pale crystal glass in a steel ring."""
    lens(p, (150, 204, 240), (70, 120, 176), (232, 248, 255), (150, 156, 174), (214, 218, 232), False)


def flawless_lens(p):
    """A Flawless Lens (crafting_gun.ini): red and violet crystal without a flaw, red at its heart and violet at its rim, in a gold ring, sparkling."""
    lens(p, (214, 44, 92), (104, 40, 176), (255, 186, 214), (200, 152, 50), (250, 220, 120), True)


def backpack(p, cloth, trim, large):
    """A backpack (ARP_H9Carry): a canvas pack with its top flap and buckles, a pocket on its front and the straps over its shoulders. The large one is
    taller, on a metal frame that stands out above and below, with a rolled bedroll strapped on top."""
    top, bot = (6.4, 29.6) if large else (9.6, 29)
    if large:
        p.line(8.4, 3.4, 8.4, 30.6, 0.9, SILV)
        p.line(23.6, 3.4, 23.6, 30.6, 0.9, SILV)
        p.line(8.4, 3.6, 23.6, 3.6, 0.9, SILV)
    # the straps, seen beside the pack
    p.path([(10.6, top + 1.2), (7.4, top + 6), (7.6, bot - 4)], 1.3, shade(trim, 0.8))
    p.path([(21.4, top + 1.2), (24.6, top + 6), (24.4, bot - 4)], 1.3, shade(trim, 0.8))
    # the body
    p.rect(8.6, top, 23.4, bot, cloth, r=3.2)
    p.rect(10, top + 1.4, 12.2, bot - 1.6, shade(cloth, 1.18), ol=None)
    p.rect(20.6, top + 1.4, 22.2, bot - 1.6, shade(cloth, 0.82), ol=None)
    # the flap, its two straps and buckles
    fl = top + (8.2 if large else 7.2)
    p.poly([(8.8, top + 2.4), (23.2, top + 2.4), (22.4, fl), (9.6, fl)], shade(cloth, 0.86), w=0.6)
    for x in (12.4, 19.6):
        p.rect(x - 0.9, fl - 3, x + 0.9, fl + 3, trim, w=0.4)
        p.rect(x - 1.5, fl + 1.2, x + 1.5, fl + 3.4, GOLD, r=0.3, w=0.4)
    # the pocket on the front
    py = bot - (8.4 if large else 7.6)
    p.rect(11, py, 21, bot - 2, shade(cloth, 0.92), r=1.2, w=0.6)
    p.line(11.6, py + 2, 20.4, py + 2, 0.5, shade(cloth, 0.7))
    p.rect(15, py + 1.2, 17, py + 3, trim, w=0.4)
    if large:
        # the bedroll on top, under the frame's bar
        p.rect(7, 1.2, 25, 6.6, (120, 88, 160), r=2.6, w=0.6)
        p.line(11, 1.6, 11, 6.2, 0.6, BRN)
        p.line(21, 1.6, 21, 6.2, 0.6, BRN)
        p.ell(23.2, 1.4, 25.4, 6.4, shade((120, 88, 160), 0.7), w=0.4)


def small_backpack(p):
    """The Small Backpack: an olive canvas pack with brown straps."""
    backpack(p, OLIVE, BRN, False)


def large_backpack(p):
    """The Large Backpack: a tan expedition pack on a metal frame, a bedroll on top."""
    backpack(p, (176, 140, 92), DBRN, True)


def ore(p, rock, hi, vein, shine, halo=None, lumps=False):
    """A lump of ore (the mining plugin's ore nodes; models/h9/ore.mdl and w_ore.mdl, skins 0 to 5): a faceted lump of rock lit from the top left,
    veins of its metal across it (a halo about them where the metal has weathered, as copper's patina), nuggets of it standing out, a glint."""
    dark = shade(rock, 0.7)
    p.poly([(3.4, 25.4), (4.4, 17.6), (8.6, 10.8), (15.4, 7.4), (22.4, 8.4), (27.8, 13.2), (29.2, 21), (27, 27.4), (17, 29.6), (7.6, 29)], rock, w=0.8)
    p.poly([(5, 16.6), (8.9, 11.4), (15.5, 8.2), (22.2, 9.2), (24.2, 12.8), (16.6, 15.6), (8.6, 15)], hi, ol=None)
    p.poly([(24.4, 13.4), (27.2, 13.8), (28.4, 21), (26.4, 26.8), (22.6, 24.4), (21.4, 18.6)], dark, ol=None)
    p.poly([(4.6, 25), (6.6, 21.4), (11, 24.4), (16.6, 28.8), (8, 28.4)], shade(rock, 0.85), ol=None)
    for a, b in (((16.6, 15.6), (15.4, 28.6)), ((16.6, 15.6), (24.2, 12.8)), ((21.4, 18.6), (22.6, 24.4))):
        p.line(a[0], a[1], b[0], b[1], 0.4, shade(rock, 0.55))
    veins = [[(4.6, 22.4), (9.2, 19.8), (13, 21.6), (17.4, 18.8), (22, 20.4), (27.4, 17)], [(9.6, 13.6), (14.4, 12.8), (18.4, 11.6), (22.8, 12.8)]]
    if halo:
        for v in veins:
            p.path(v, 3.4, halo)
    if not lumps:
        for v in veins:
            p.path(v, 1.7, vein)
            p.path([(x, y - 0.45) for x, y in v], 0.6, shine)
    nuggets = ((9.2, 20, 2.9), (17.6, 19, 3.3), (23.6, 24.2, 2.3), (14.8, 12.6, 2.3)) + (((11.6, 25.6, 2.2), (24.2, 14.6, 2), (5.8, 23.6, 1.7)) if lumps else ())
    for x, y, r in nuggets:
        p.poly([(x - r, y + 0.1 * r), (x - 0.45 * r, y - r), (x + 0.7 * r, y - 0.85 * r), (x + r, y + 0.2 * r), (x + 0.35 * r, y + r), (x - 0.7 * r, y + 0.8 * r)], vein, w=0.5)
        p.poly([(x - 0.65 * r, y), (x - 0.3 * r, y - 0.7 * r), (x + 0.5 * r, y - 0.6 * r), (x + 0.1 * r, y + 0.05 * r)], shine, ol=None)
    # the glint
    x, y = 21.8, 5.6
    p.poly([(x, y - 2.6), (x + 0.6, y - 0.6), (x + 2.6, y), (x + 0.6, y + 0.6), (x, y + 2.6), (x - 0.6, y + 0.6), (x - 2.6, y), (x - 0.6, y - 0.6)], (255, 255, 255), ol=None)


COPPER = (204, 112, 52)
COPPER_HI = (248, 180, 116)
COPPER_DK = (138, 66, 28)


def copper_wire(p):
    """Copper Wire (crafting): a spool of it seen from the side, its flanges of dark steel, the turns of bright copper, the loose end trailing."""
    p.path([(22, 24.6), (26, 27.4), (29.6, 26.4), (30, 22)], 1.6, OL)
    p.path([(22, 24.6), (26, 27.4), (29.6, 26.4), (30, 22)], 0.8, COPPER)
    p.rect(7, 9.4, 25, 24.6, COPPER, w=0.7)
    for k in range(8):
        y = 10.6 + k * 1.75
        p.line(7.6, y, 24.4, y + 0.9, 0.55, COPPER_DK)
        p.line(7.6, y + 0.55, 24.4, y + 1.45, 0.4, COPPER_HI)
    for x in (3.4, 23.4):
        p.ell(x, 4.4, x + 5.2, 29.6, DGRAY)
        p.ell(x + 1.3, 6.4, x + 3.9, 27.6, GRAY, ol=None)
    p.ell(4.8, 15.4, 6.8, 18.6, BLACK, w=0.4)


def solder(p):
    """Solder (crafting): a reel of grey solder wire seen face on, its hub red, the end of the wire running out of it."""
    p.path([(24.4, 22.8), (27.4, 26.6), (29.4, 30)], 1.5, OL)
    p.path([(24.4, 22.8), (27.4, 26.6), (29.4, 30)], 0.8, SILV)
    p.ell(2.6, 2.6, 29.4, 29.4, (150, 152, 160), w=0.8)
    for r in (11.2, 9.4, 7.6):
        p.ring(16 - r, 16 - r, 16 + r, 16 + r, (118, 120, 130), 0.45)
    p.pie(4.6, 4.6, 27.4, 27.4, 200, 250, (206, 210, 222), ol=None)
    p.ell(10.4, 10.4, 21.6, 21.6, RED, w=0.7)
    p.ell(11.6, 11.6, 16, 16, shade(RED, 1.3), ol=None)
    p.hole(13.6, 13.6, 18.4, 18.4)
    p.ring(13.4, 13.4, 18.6, 18.6, OL, 0.6)


def silver_contacts(p):
    """Silver Contacts (crafting): three bright silver contacts riveted on a strip of board, two loose ones before it."""
    ax = Axis((3, 14.6), (29, 7.4))
    ax.band(p, 0, ax.len, -3.4, 3.4, DGRN)
    ax.band(p, 0.6, ax.len - 0.6, 1.6, 2.6, shade(DGRN, 1.35), ol=None)
    for t in (5.4, 13.4, 21.4):
        x, y = ax.at(t, 0)
        p.ell(x - 2.9, y - 2.6, x + 2.9, y + 2.6, (200, 204, 214))
        p.ell(x - 1.9, y - 1.9, x + 0.6, y + 0.4, WHITE, ol=None)
    for x, y in ((9.6, 24.6), (19.6, 26.2)):
        p.ell(x - 3.4, y - 1.6, x + 3.4, y + 2.6, (150, 154, 166))
        p.ell(x - 3.2, y - 3, x + 3.2, y + 1.6, (212, 216, 226))
        p.ell(x - 2, y - 2.4, x + 0.4, y - 0.4, WHITE, ol=None)


def titanium_plate(p):
    """Titanium Plate (crafting): one thick plate of blue-grey titanium, its edge showing its thickness, stamped Ti."""
    p.poly([(4.6, 11), (26.2, 5.6), (29.6, 20.4), (7.8, 26.6)], (150, 168, 196))
    p.poly([(7.8, 26.6), (29.6, 20.4), (29.6, 23.6), (7.8, 30)], (84, 98, 126))
    p.poly([(6.4, 12.6), (25.4, 7.8), (26.2, 10.8), (7.2, 15.6)], (204, 220, 240), ol=None)
    p.line(9.6, 23.4, 26.8, 18.6, 0.6, (118, 136, 166))
    for x, y in ((7.4, 12.6), (24.8, 8.2), (27.6, 19), (9.8, 24.4)):
        p.ell(x - 0.9, y - 0.9, x + 0.9, y + 0.9, (96, 110, 140), ol=None)
    p.text(13.2, 12.4, "Ti", (84, 98, 126), 5.2)


def iridium_ingot(p):
    """Iridium Ingot (crafting): a cast ingot, its top lit violet-silver, its sides darker, stamped Ir, a glint on its edge."""
    p.poly([(2.6, 27.4), (29.4, 27.4), (25.6, 17.4), (6.4, 17.4)], (160, 140, 204))
    p.poly([(6.4, 17.4), (25.6, 17.4), (23, 9.4), (9, 9.4)], (224, 214, 248))
    p.poly([(25.6, 17.4), (29.4, 27.4), (28.6, 22.4), (23, 9.4)], (112, 94, 152), ol=None)
    p.line(7.4, 16.4, 22.4, 10.6, 0.5, (250, 246, 255))
    p.text(12.4, 18.8, "Ir", (96, 76, 136), 5.4)
    x, y = 23, 9.6
    p.poly([(x, y - 3.4), (x + 0.7, y - 0.7), (x + 3.4, y), (x + 0.7, y + 0.7), (x, y + 3.4), (x - 0.7, y + 0.7), (x - 3.4, y), (x - 0.7, y - 0.7)], (255, 255, 255), ol=None)


def smelter(p):
    """A Smelter (ARP_H9Craft's bench; models/arp/smelter.mdl): a furnace of firebrick in a steel frame, its mouth glowing orange, a chimney on it,
    a crucible of molten metal beside it."""
    p.rect(5.8, 1.6, 10.6, 12, DGRAY, w=0.6)
    p.rect(5.2, 1.4, 11.2, 3, BLACK, w=0.5)
    p.rect(2.4, 10, 22, 29.4, (150, 74, 46))
    for k, y in enumerate((13.6, 17.2, 20.8, 24.4, 28)):
        p.line(3, y, 21.4, y, 0.4, (96, 48, 32))
        for x in ((7, 12.6, 18.2) if k % 2 else (4.4, 9.8, 15.4, 20.8)):
            p.line(x, y - 3.6, x, y, 0.4, (96, 48, 32))
    p.rect(2, 9.4, 22.4, 11.4, GRAY, w=0.5)
    p.rect(6.4, 16.2, 17.6, 25, BLACK, w=0.6)
    p.rect(7.6, 17.4, 16.4, 25, ORANGE, ol=None)
    p.ell(9, 19.4, 15, 25.6, YEL, ol=None)
    p.ell(10.6, 21.6, 13.4, 25.2, (255, 246, 196), ol=None)
    p.rect(5.6, 15, 18.4, 16.6, DGRAY, w=0.5)
    # the crucible on its stand
    p.line(24, 22, 24, 30, 0.9, DGRAY)
    p.line(29.6, 22, 29.6, 30, 0.9, DGRAY)
    p.poly([(22.6, 15.6), (31, 15.6), (29.8, 23.4), (23.8, 23.4)], (96, 90, 92))
    p.ell(22.6, 14.2, 31, 17.2, ORANGE, w=0.6)
    p.ell(24.2, 14.8, 29.4, 16.4, YEL, ol=None)


def coal(p):
    """Coal (the mining plugin's coal nodes; ore.mdl and w_ore.mdl skin 6): three black lumps, each with a lighter top facet, a glossy edge and a
    dull sheen, dark seams across the big one. Nothing glows."""
    lumps = [((3.4, 27.4), [(3.4, 27.4), (4.2, 21), (8.6, 17.2), (13.6, 18.4), (15.8, 23.6), (14, 28.6), (7, 29.4)]),
             ((15, 28.6), [(14.6, 28.6), (16.2, 20.2), (21.4, 15.4), (27.4, 16.8), (29.4, 23), (27.2, 29), (19, 29.6)]),
             ((7.6, 18), [(7.4, 18.6), (9, 10.6), (14.6, 6.4), (21, 8.4), (22.4, 14.6), (19.4, 20.4), (12.6, 21.4)])]
    for (_, pts), (top, gloss) in zip(lumps, (((70, 70, 78), (170, 172, 186)), ((64, 64, 72), (156, 158, 172)), ((78, 78, 86), (190, 192, 206)))):
        p.poly(pts, (38, 38, 44), w=0.8)
        n = len(pts)
        cx, cy = sum(x for x, _ in pts) / n, sum(y for _, y in pts) / n
        upper = [pts[i] for i in range(n) if pts[i][1] <= cy] + [(cx, cy)]
        p.poly(upper, top, ol=None)
        a, b = upper[0], upper[1]
        p.line(a[0], a[1], b[0], b[1], 0.55, gloss)
        p.line(cx - 1.4, cy - 1.2, cx + 1.6, cy - 2.2, 0.5, shade(gloss, 0.7))
    p.path([(10.6, 11.6), (14.2, 14.6), (17.4, 13.2), (20.6, 16.4)], 0.5, (10, 10, 12))
    p.path([(19.6, 21.6), (23.4, 24.2), (27.2, 22.6)], 0.5, (10, 10, 12))

LATER = {
    # Restraints (ARP_JailMod's item)
    "Cuffs": cuffs,
    # Uniforms (ARP_Uniforms, configs\arp\uniforms.ini): a new uniform with a picture of its own is a line here, uniform(p, cloth, trim, badge)
    "MSR Uniform": msr_uniform,
    "Lord Commander's Uniform": commander_uniform,
    # The radio (ARP_H9Radio)
    "Radio": radio,
    "Insurgent Uniform": ins_uniform,
    "Smuggler's MSR Uniform": smuggler_msr_uniform,
    "Smuggler's Insurgent Uniform": smuggler_ins_uniform,
    # Ships (ARP_H9Ships)
    "Ship Deed": ship_deed,
    "Ship Fuel": ship_fuel,
    "Ship Scrap": ship_scrap,
    # Trash cans (ARP_H9Trash)
    "Scrap Metal": scrap_metal,
    "Waste Oil": waste_oil,
    # Gear (ARP_Inventory)
    "Repair Kit": repair_kit,
    # Smugglers (ARP_H9Ships)
    "Smuggler's Transponder": transponder,
    # Junk in the trash (ARP_H9Trash)
    "Empty Can": empty_can,
    "Broken Bottle": broken_bottle,
    "Old Newspaper": old_newspaper,
    "Dirty Rag": dirty_rag,
    "Rotten Food": rotten_food,
    "Dead Battery": dead_battery,
    # Sieges (ARP_Siege)
    "Writ of Cassus Belli": writ,
    # Combat shielding (ARP_H9Shielding)
    "Combat Shielding (Yellow)": shielding_yellow,
    "Combat Shielding (Green)": shielding_green,
    "Combat Shielding (Blue)": shielding_blue,
    # The cloaking device (ARP_H9Cloak)
    "Cloaking Device": cloaking_device,
    # Water (ARP_HungerMod, arp_h9_water)
    "Water Bottle": water_bottle,
    # Ammunition of H9's guns (ARP_TS: calibers 14 to 16)
    "7.62x25mm Ammo": lambda p: ammo(p, "7.62x25", tip=(206, 116, 64)),
    "Plasma Cells Ammo": lambda p: cell_ammo(p, "PLASMA", (86, 190, 255), (220, 246, 255)),
    "Red Energy Cells Ammo": lambda p: cell_ammo(p, "RED", (230, 52, 48), (255, 190, 170)),
    # The Electronic Lockpick (ARP_H9Lockpick)
    "Electronic Lockpick": electronic_lockpick,
    # Cloning Insurance (ARP_Items, arp_h9_cloning)
    "Cloning Insurance": cloning_insurance,
    # Space suits and their air (ARP_Uniforms: the Space Suit of uniforms.ini, the Oxygen Tank)
    "Space Suit": space_suit,
    "Oxygen Tank": oxygen_tank,
    # Crafting (ARP_H9Craft, configs\arp\crafting.ini)
    "Crafting Bench": crafting_bench,
    "Steel Plate": steel_plate,
    "Clean Cloth": clean_cloth,
    "Weapon Grip": weapon_grip,
    "Spring Set": spring_set,
    "Gun Barrel": gun_barrel,
    "Rifled Barrel": rifled_barrel,
    "Gun Action": gun_action,
    "Fitted Action": fitted_action,
    "Gun Bench": gun_bench,
    "Medical Bench": medical_bench,
    "Antiseptic": antiseptic,
    # The Mining Laser's cells (ARP_TS: caliber 17)
    "Mining Cells Ammo": lambda p: cell_ammo(p, "MINING", (255, 132, 36), (255, 226, 170)),
    # The mining crystals (the mining plugin; models/h9/crystal.mdl and w_crystal.mdl, skins 0 to 5)
    "Quartz Crystal": lambda p: crystal(p, (124, 136, 164), (190, 200, 222), (236, 242, 252), (255, 255, 255)),
    "Azurite Crystal": lambda p: crystal(p, (24, 56, 156), (52, 116, 232), (124, 182, 255), (222, 240, 255)),
    "Verdite Crystal": lambda p: crystal(p, (18, 106, 50), (46, 176, 90), (132, 238, 152), (224, 255, 230)),
    "Aurite Crystal": lambda p: crystal(p, (148, 90, 10), (226, 166, 36), (255, 222, 100), (255, 248, 204)),
    "Pyrope Crystal": lambda p: crystal(p, (118, 10, 24), (204, 34, 46), (255, 112, 106), (255, 216, 208)),
    "Voidstone Crystal": lambda p: crystal(p, (40, 12, 64), (88, 34, 140), (176, 96, 246), (238, 210, 255)),
    # Spice, mined in the deepest level (the mining plugin; models/h9/spice.mdl and w_spice.mdl)
    "Spice": spice,
    # The Voidstone shield (ARP_H9Shielding): all three cells lit, in violet
    "Combat Shielding (Violet)": shielding_violet,
    # The cure of a Spice addiction and its rare part (the mining plugin; the Medical Bench makes the serum)
    "Clarity Serum": clarity_serum,
    "Abyss Ichor": abyss_ichor,
    # A market stall (ARP_H9Stalls) and the cloaking device's scanner (ARP_H9Cloak)
    "Market Stall": market_stall,
    "Scanning Device": scanning_device,
    # Lenses ground from the asteroid's crystals (configs\\arp\\crafting_gun.ini)
    "Focusing Lens": focusing_lens,
    "Flawless Lens": flawless_lens,
    # The backpacks that let a player carry more (ARP_H9Carry, docs\\ARP_CARRY.txt)
    "Small Backpack": small_backpack,
    "Large Backpack": large_backpack,
    # The ore nodes (the mining plugin; models/h9/ore.mdl and w_ore.mdl, skins 0 to 5), as the rock and metal of each skin
    "Iron Ore": lambda p: ore(p, (78, 74, 72), (112, 106, 102), (150, 62, 36), (204, 116, 80), halo=(104, 66, 42)),
    "Copper Ore": lambda p: ore(p, (96, 86, 76), (132, 120, 106), COPPER, COPPER_HI, halo=(66, 160, 124)),
    "Tin Ore": lambda p: ore(p, (92, 90, 86), (130, 128, 122), (172, 172, 166), (224, 224, 218), lumps=True),
    "Silver Ore": lambda p: ore(p, (70, 72, 80), (104, 106, 116), (210, 214, 226), (255, 255, 255)),
    "Titanium Ore": lambda p: ore(p, (72, 74, 82), (106, 110, 120), (128, 150, 184), (196, 214, 240)),
    "Iridium Ore": lambda p: ore(p, (48, 44, 56), (78, 72, 90), (170, 146, 214), (236, 226, 255)),
    "Coal": coal,
    # What is made of the metals (ARP_H9Craft's smelter and its recipes) and the Smelter itself
    "Copper Wire": copper_wire,
    "Solder": solder,
    "Silver Contacts": silver_contacts,
    "Titanium Plate": titanium_plate,
    "Iridium Ingot": iridium_ingot,
    "Smelter": smelter,
    # What the recruiters sell to set up (ARP_H9Turrets)
    "Faction Turret": faction_turret,
    "Faction Transporter": faction_transporter,
}

# Items that are named with something more behind it, each with a name of its own ("Ship Deed AB-0001"): the picture of the name they start with.
STARTS = ["Ship Deed", "Combat Shielding (Yellow)", "Combat Shielding (Green)", "Combat Shielding (Blue)", "Combat Shielding (Violet)"]
# other spellings of a picture's name: the adventure's weapons (msscript/scripts/items), whose names hold no quotation marks
ALSO = {
    "vz. 61 Skorpion": 'vz. 61 "Skorpion"',
    "AK47": "Kalashnikova AK-47",
    "Barrett M82": "Barrett M82A1",
    "M60E3": "U.S. Ordnance M60E3",
    "MP5SD": "H&K MP5SDA5",
    "UMP45": "H&K UMP",
}


def draw(name):
    p = Pen()
    (ICONS[name] if name in ICONS else LATER[name])(p)
    return p.done()

"""Painting kit for the missing textures of valve\\halflife.wad. A texture is a colour field and a height field, lit once from the upper left.
Its material comes from HAVOC 9's own textures (own(), toned to the colour the part needs) or from noise; its features are drawn as shapes.
Everything wraps round, so what should tile does. Nothing else is read but the PC's fonts, for lettering."""
import os, struct, zlib
import numpy as np
from PIL import Image, ImageDraw, ImageFont

S = 4  # drawn four times as large, then averaged down
ROOT = os.environ.get("H9_ROOT") or os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
OURS = {  # HAVOC 9's own wads only: each is drawn by a maker of ours or is one of our replacements
    "valve": r"H9XASH\valve\halflife.wad", "mer": r"H9XASH\ts\h9_meridian.wad", "rust": r"H9XASH\ts\h9rustwater.wad",
    "ast": r"export-map\adv_space_asteroid\h9asteroid.wad", "der": r"export-map\adv_space_derelict_1\h9derelict.wad",
    "ship": r"export-map\h9_tsrp_cargoship\h9ship.wad", "port": r"export-map\h9_tsrp_hive\wads\h9port.wad"}
FONTS = {"sign": "bahnschrift.ttf", "mono": "consolab.ttf", "slab": "impact.ttf", "text": "arialbd.ttf", "serif": "georgiab.ttf"}
_fonts, _own = {}, {}
VALVE36 = None  # the wad's first 36 names (make_halflife_wad.py): the only ones "valve:" may take from it


def read_wad(path):
    b = open(path, "rb").read()
    _, n, o = struct.unpack_from("<4sii", b)
    out = {}
    for i in range(n):
        off, ds, sz, ty, c, _, nm = struct.unpack_from("<iiibbh16s", b, o + 32 * i)
        if ty == 67:
            _, w, h, *mo = struct.unpack_from("<16sIIIIII", b, off)
            pal = np.frombuffer(b, np.uint8, 768, off + mo[3] + (w // 8) * (h // 8) + 2).reshape(-1, 3)
            out[nm.split(b"\0")[0].decode("latin1").lower()] = pal[np.frombuffer(b, np.uint8, w * h, off + mo[0]).reshape(h, w)]
    return out


def own(ref):
    """'rust:st_rock' -> the picture"""
    k, name = ref.split(":")
    if k not in _own:
        _own[k] = read_wad(os.path.join(ROOT, OURS[k]))
        if k == "valve" and VALVE36:
            _own[k] = {a: v for a, v in _own[k].items() if a in VALVE36}
    return _own[k][name.lower()]


def font(kind, size):
    k = (kind, max(4, int(size)))
    if k not in _fonts:
        _fonts[k] = ImageFont.truetype("C:/Windows/Fonts/" + FONTS[kind], k[1])
    return _fonts[k]


def blur(z, r):
    """gaussian of r texture pixels, round the edges"""
    if z.ndim == 3:
        return np.dstack([blur(z[..., i], r) for i in range(z.shape[2])])
    h, w = z.shape
    fy, fx = np.fft.fftfreq(h)[:, None], np.fft.rfftfreq(w)[None]
    return np.fft.irfft2(np.fft.rfft2(z) * np.exp(-2 * (np.pi * r * S) ** 2 * (fx * fx + fy * fy)), (h, w)).astype(np.float32)


def smooth(a, b, x):
    x = np.clip((x - a) / (b - a), 0, 1)
    return x * x * (3 - 2 * x)


class T:
    def __init__(s, name, w, h, key=None):
        s.name, s.w, s.h, s.H, s.W = name, w, h, h * S, w * S
        y, x = np.mgrid[:s.H, :s.W].astype(np.float32)
        s.X, s.Y = (x + .5) / S, (y + .5) / S
        s.c = np.full((s.H, s.W, 3), 128, np.float32)
        s.z = np.zeros((s.H, s.W), np.float32)
        s.em = np.zeros((s.H, s.W, 3), np.float32)
        s.a = np.ones((s.H, s.W), np.float32)
        s.gloss, s.n, s.key, s.src = 0.0, 0, key or name.lower(), []
        s.r = np.random.default_rng(zlib.crc32(s.key.encode()))

    # ---- material
    def own(s, ref, col=None, scale=1.0, at=(0, 0), contrast=1.0, sat=.35, relief=.25, turn=0, fit=False, crop=None):
        """one of our textures as the material, tiled at that scale; col: the mean colour it is brought to; fit: stretched over the whole"""
        if ref not in s.src:
            s.src.append(ref)
        a = own(ref)
        if crop:  # a part of it, mirrored so that it tiles
            a = a[:, crop[0]:crop[1]]
            a = np.concatenate([a, a[:, ::-1]], 1)
        a = np.rot90(a, turn)
        if fit:
            im = Image.fromarray(np.ascontiguousarray(a)).resize((s.W, s.H), Image.LANCZOS)
        else:
            im = Image.fromarray(np.ascontiguousarray(a)).resize((max(1, round(a.shape[1] * scale * S)), max(1, round(a.shape[0] * scale * S))), Image.LANCZOS)
        a = np.asarray(im, np.float32)
        if not fit:
            ox, oy = int(at[0] * S), int(at[1] * S)
            a = a[(np.arange(s.H) + oy) % a.shape[0]][:, (np.arange(s.W) + ox) % a.shape[1]]
        lum = a.mean(2)
        m = lum.mean() + 1e-3
        k = np.clip(1 + (lum / m - 1) * contrast, .05, 3)
        if col is None:
            s.c = a * (k * m / (lum + 1e-3))[..., None]
        else:
            tint = a / (lum[..., None] + 1e-3)
            tint /= tint.mean((0, 1))
            s.c = np.array(col, np.float32) * k[..., None] * (1 + (tint - 1) * sat)
        s.z += (k - 1) * relief * 2
        return s

    def noise(s, size, rough=1.0, sx=1.0, sy=1.0, seed=None):
        """noise that tiles: 0..1, a half on average"""
        s.n += 1
        r = np.random.default_rng(zlib.crc32(("%s %d" % (s.key, s.n)).encode()) if seed is None else seed)
        fy, fx = np.fft.fftfreq(s.H)[:, None] * S * sy, np.fft.rfftfreq(s.W)[None] * S * sx
        f2 = (fx * fx + fy * fy)
        amp = (1 / (1 + f2 * size * size)) ** (.5 + .75 * rough) * np.exp(-f2 / .49)
        n = np.fft.irfft2(np.fft.rfft2(r.standard_normal((s.H, s.W))) * amp, (s.H, s.W))
        return np.clip(.5 + (n - n.mean()) / (n.std() + 1e-9) * .22, 0, 1).astype(np.float32)

    def fill(s, col):
        s.c[:] = col
        return s

    def mul(s, f):
        s.c = s.c * (f[..., None] if getattr(f, "ndim", 0) == 2 else f)

    def blend(s, m, col, a=1.0):
        m = np.clip(m * a, 0, 1)[..., None]
        s.c = s.c * (1 - m) + np.asarray(col, np.float32) * m

    def tone(s, blotch=.06, grain=.04, size=30, gsize=1.0):
        s.mul(1 + (s.noise(size, 1.0) - .5) * 2 * blotch + (s.noise(gsize, .4) - .5) * 2 * grain)
        return s

    # ---- shapes, by their distance to the edge (negative inside)
    def d_box(s, x0, y0, x1, y1, r=0):
        qx, qy = np.abs(s.X - (x0 + x1) / 2) - (x1 - x0) / 2 + r, np.abs(s.Y - (y0 + y1) / 2) - (y1 - y0) / 2 + r
        return np.hypot(np.maximum(qx, 0), np.maximum(qy, 0)) + np.minimum(np.maximum(qx, qy), 0) - r

    def d_circ(s, cx, cy, r):
        return np.hypot(s.X - cx, s.Y - cy) - r

    def d_line(s, x0, y0, x1, y1, w):
        px, py, bx, by = s.X - x0, s.Y - y0, x1 - x0, y1 - y0
        k = np.clip((px * bx + py * by) / max(1e-6, bx * bx + by * by), 0, 1)
        return np.hypot(px - bx * k, py - by * k) - w / 2

    def put(s, d, col=None, h=0.0, bev=1.0, a=1.0, glow=None):
        """what lies inside: coloured, raised (h > 0) or sunk by h pixels over an edge bev wide, or shining"""
        m = np.clip(.5 - d * 2, 0, 1)
        if col is not None:
            s.blend(m, col, a)
        if h:
            s.z = s.z + h * (smooth(0, -bev, d) if bev > 0 else m)
        if glow is not None:
            s.em = s.em * (1 - m[..., None]) + np.asarray(glow, np.float32) * m[..., None]
        return m

    def box(s, x0, y0, x1, y1, col=None, h=0.0, bev=1.0, r=0, a=1.0, glow=None):
        return s.put(s.d_box(x0, y0, x1, y1, r), col, h, bev, a, glow)

    def circ(s, cx, cy, r, col=None, h=0.0, bev=1.0, a=1.0, glow=None):
        return s.put(s.d_circ(cx, cy, r), col, h, bev, a, glow)

    def line(s, x0, y0, x1, y1, w, col=None, h=0.0, bev=None, a=1.0, glow=None):
        return s.put(s.d_line(x0, y0, x1, y1, w), col, h, w / 2 if bev is None else bev, a, glow)

    def mask(s, polys, holes=()):
        im = Image.new("L", (s.W, s.H), 0)
        d = ImageDraw.Draw(im)
        for q in polys:
            d.polygon([(x * S, y * S) for x, y in q], fill=255)
        for q in holes:
            d.polygon([(x * S, y * S) for x, y in q], fill=0)
        return np.asarray(im, np.float32) / 255

    def poly(s, pts, col=None, h=0.0, a=1.0, glow=None, holes=(), bev=.8):
        m = s.mask([pts], holes)
        if col is not None:
            s.blend(m, col, a)
        if h:
            s.z = s.z + h * blur(m, bev * .5)
        if glow is not None:
            s.em = s.em * (1 - m[..., None]) + np.asarray(glow, np.float32) * m[..., None]
        return m

    def seam(s, axis, p, w=1.0, depth=.8, dark=.5):
        q, n = (s.X, s.w) if axis == "x" else (s.Y, s.h)
        d = np.abs((q - p + n / 2) % n - n / 2)
        s.z = s.z - depth * smooth(w * .5 + .8, 0, d)
        s.mul(1 - smooth(w * .5 + .4, w * .5 - .2, d) * dark)

    def seams(s, sx=0, sy=0, w=1.0, depth=.8, dark=.5, ox=0, oy=0):
        if sx:
            for i in range(round(s.w / sx)):
                s.seam("x", ox + i * sx, w, depth, dark)
        if sy:
            for i in range(round(s.h / sy)):
                s.seam("y", oy + i * sy, w, depth, dark)

    def rivets(s, pts, r=1.2, col=None, h=.8):
        for x, y in pts:
            s.circ(x, y, r + .6, (0, 0, 0), a=.22)
            s.circ(x, y, r, col, h, r)

    def screw(s, x, y, r=1.4):
        g = s.r.uniform(0, 3.14)
        s.circ(x, y, r + .5, (0, 0, 0), a=.3)
        s.circ(x, y, r, (150, 150, 146), .6, .8)
        s.line(x - np.cos(g) * r * .7, y - np.sin(g) * r * .7, x + np.cos(g) * r * .7, y + np.sin(g) * r * .7, .6, (40, 40, 40), -.3)

    def text(s, x, y, txt, size, col=(20, 20, 20), kind="sign", a=1.0, rot=0, h=0.0, glow=None, squeeze=1.0):
        f = font(kind, size * S)
        b = f.getbbox(txt, anchor="mm")
        t = Image.new("L", (b[2] - b[0] + 8, b[3] - b[1] + 8), 0)
        ImageDraw.Draw(t).text((4 - b[0], 4 - b[1]), txt, 255, f, anchor="mm")
        if squeeze != 1.0:
            t = t.resize((max(1, int(t.width * squeeze)), t.height), Image.LANCZOS)
        if rot:
            t = t.rotate(rot, Image.BICUBIC, True)
        im = Image.new("L", (s.W, s.H), 0)
        im.paste(t, (int(x * S - t.width / 2), int(y * S - t.height / 2)))
        m = np.asarray(im, np.float32) / 255
        s.blend(m, col, a)
        if h:
            s.z = s.z + h * blur(m, .3)
        if glow is not None:
            s.em = s.em * (1 - m[..., None]) + np.asarray(glow, np.float32) * m[..., None]
        return m

    # ---- age
    def wear(s, amount=.5, col=(168, 166, 158), size=5):
        """bare edges: where a shape stands out, broken up by noise"""
        e = s.z - blur(s.z, 1.2)
        s.blend(smooth(.08, .3, e) * smooth(.62 - amount * .5, .75 - amount * .4, s.noise(size, .7)), col, .7)

    def grime(s, amount=.35, col=(38, 32, 24), size=14):
        """dirt in the hollows and in clouds"""
        e = blur(s.z, 1.8) - s.z
        s.blend(smooth(.03, .5, e) * .8 + smooth(.58, .98, s.noise(size, 1)) * .5, col, amount)

    def rust(s, amount=.4, size=9, col=(112, 58, 28)):
        m = smooth(.99 - amount * .6, 1.05 - amount * .5, s.noise(size, .9))
        s.blend(m, np.asarray(col, np.float32) * (.65 + .7 * s.noise(2, .5))[..., None], .85)
        s.z = s.z - m * .25

    def runs(s, y0, length, n=8, col=(60, 42, 28), a=.35, w=1.2):
        """streaks that ran down from a seam"""
        for _ in range(n):
            x, l = s.r.uniform(0, s.w), length * s.r.uniform(.35, 1)
            dx, dy = np.abs((s.X - x + s.w / 2) % s.w - s.w / 2), (s.Y - y0) % s.h
            s.blend(smooth(w * s.r.uniform(.5, 1.6), 0, dx) * np.clip(1 - dy / l, 0, 1), col, a * s.r.uniform(.4, 1))

    def scratches(s, n=12, length=14, a=.2, light=True):
        for _ in range(n):
            x, y, g, l = s.r.uniform(0, s.w), s.r.uniform(0, s.h), s.r.uniform(0, 6.28), length * s.r.uniform(.3, 1)
            s.line(x, y, x + np.cos(g) * l, y + np.sin(g) * l, .45, (225, 225, 220) if light else (25, 25, 25), 0, a=a * s.r.uniform(.4, 1))

    def shade_y(s, top=1.1, bottom=.85):
        s.mul(top + (bottom - top) * s.Y / s.h)

    def edge_dark(s, w=6, a=.25):
        d = np.minimum(np.minimum(s.X, s.w - s.X), np.minimum(s.Y, s.h - s.Y))
        s.mul(1 - a * (1 - smooth(0, w, d)))

    # ---- light, and down to size
    def done(s):
        gx = (np.roll(s.z, -1, 1) - np.roll(s.z, 1, 1)) * S / 2
        gy = (np.roll(s.z, -1, 0) - np.roll(s.z, 1, 0)) * S / 2
        L = np.array([-.42, -.62, .78])
        sh = (-gx * L[0] - gy * L[1] + L[2]) / np.sqrt(gx * gx + gy * gy + 1) / L[2]
        sh = np.clip(sh, .35, 1.75) * (1 - np.clip(blur(s.z, 1.6) - s.z, 0, 1.5) * .32)
        c = s.c * sh[..., None] + (s.gloss * 90 * np.clip(sh - 1.12, 0, .6))[..., None]
        if s.em.any():
            m = np.clip(s.em.max(2) / 60, 0, 1)[..., None]
            c = c * (1 - m) + s.em * m + blur(s.em, 1.6) * .3
        c = np.clip(c, 0, 255)
        g = lambda q: q.reshape(s.h, S, s.w, S, -1).mean((1, 3))
        if (s.a < 1).any():
            a = g(s.a[..., None])
            return np.clip(g(c * s.a[..., None]) / np.maximum(a, 1e-4), 0, 255), a[..., 0]
        return g(c), None


# ---- pieces
def panel(t, x0, y0, x1, y1, col=None, h=1.0, bev=1.2, r=1.5, screws=0, a=1.0):
    t.put(np.abs(t.d_box(x0, y0, x1, y1, r)) - .45, (15, 15, 15), 0, a=.45)
    t.box(x0, y0, x1, y1, col, h, bev, r, a)
    if screws:
        for x in (x0 + screws, x1 - screws):
            for y in (y0 + screws, y1 - screws):
                t.screw(x, y, 1.1)


def vent(t, x0, y0, x1, y1, step=4, col=(70, 73, 75), upright=False):
    t.box(x0, y0, x1, y1, (22, 23, 24), -.8, 1)
    a, b = (x0, x1) if upright else (y0, y1)
    n = max(1, round((b - a) / step))
    for i in range(n):
        p = a + (i + .3) * (b - a) / n
        if upright:
            t.box(p, y0 + 1, p + step * .5, y1 - 1, col, .9, .8)
        else:
            t.box(x0 + 1, p, x1 - 1, p + step * .5, col, .9, .8)


def mark(t, kind, x, y, r, col, a=.85):
    """a stencilled mark that looks right mirrored and upside down, for what maps mirror and turn; r: half its size.
    d diamond with a core, o ring with a dot, v pair of arrows, s star of four, b bars, c cartridges"""
    X, Y, w = np.abs(t.X - x), np.abs(t.Y - y), r * .26
    if kind == "d":
        q = (X + Y) * .7071
        d = np.minimum(np.maximum(np.abs(q - r * .62) - w / 2, w * .3 - np.minimum(X, Y)), q - r * .24)
    elif kind == "o":
        q = np.hypot(X, Y)
        d = np.minimum(np.maximum(np.abs(q - r * .82) - w / 2, w * .3 - np.abs(X - Y) * .7071), q - r * .3)
    elif kind == "v":
        head = np.maximum((X * 1.1 + Y - r) * .67, r * .42 - Y)
        d = np.minimum(np.minimum(head, np.maximum(np.maximum(X - r * .2, Y - r * .34), r * .12 - Y)), np.maximum(X - r * .62, Y - r * .05))
    elif kind == "s":
        d = np.maximum(np.sqrt(X + .01) + np.sqrt(Y + .01) - np.sqrt(r), w * .22 - np.minimum(X, Y) - np.maximum(0, np.maximum(X, Y) - r * .4))
    elif kind == "b":
        d = np.minimum(np.maximum(X - r, np.abs(Y - r * .32) - r * .13), np.maximum(X - r * .62, Y - r * .1))
    else:
        i = np.clip(np.round((t.X - x) / (r * .5)), -2, 2)
        px = np.abs(t.X - x - i * r * .5)
        d = np.maximum(np.maximum(px - r * .16, Y - r * .5), (px + (Y - r * .5) * .5) - r * .06)
    t.blend(np.clip(.5 - d * 2, 0, 1), col, a)


def hazard(t, x0, y0, x1, y1, step=8, yellow=(206, 164, 34), black=(28, 27, 25), a=1.0, slope=1):
    m = np.clip(.5 - t.d_box(x0, y0, x1, y1) * 2, 0, 1)
    k = (t.X + slope * t.Y) % (2 * step)
    t.blend(m, yellow, a)
    t.blend(m * smooth(-.3, .3, k) * smooth(step + .3, step - .3, k), black, a)


GREEN, AMBER, CYAN, WHITE = (90, 235, 130), (250, 180, 70), (120, 200, 255), (225, 232, 240)


def crt(t, x0, y0, x1, y1, kind, frame=0, col=GREEN, bez=2.5, seed=0, frame_col=(58, 58, 56)):
    """a tube in its surround; kind: text wave pulse bars radar globe plot map off"""
    if bez:
        t.box(x0 - bez, y0 - bez, x1 + bez, y1 + bez, frame_col, 1, 1.2, 2)
    base = np.array([c * .1 + 6 for c in col], np.float32)
    d = t.d_box(x0, y0, x1, y1, 1.6)
    m = t.put(d, base, -1.0, 1.2)
    glow = base * 1.1 * (1 + .5 * smooth(0, -8, d))[..., None]
    ink, w, h = np.zeros((t.H, t.W), np.float32), x1 - x0, y1 - y0
    r = np.random.default_rng(zlib.crc32(("%s%s" % (kind, seed)).encode()))
    q = lambda e: np.clip(.5 - e * 2, 0, 1)
    if kind == "text":
        for i in range(int((h - 3) // 3.6)):
            rr = np.random.default_rng((i + frame) * 97 + seed * 13 + 5)
            x = x0 + 2.5 + rr.integers(0, 3) * 2
            while x < x1 - 4:
                l = rr.uniform(2, 9)
                ink = np.maximum(ink, q(t.d_box(x, y0 + 2.6 + i * 3.6, min(x + l, x1 - 2.5), y0 + 4.2 + i * 3.6)) * rr.uniform(.55, 1))
                x += l + 1.8
                if rr.random() < .2:
                    break
    elif kind in ("wave", "pulse"):
        for k in range(1, 4):
            ink = np.maximum(ink, q(np.abs(t.Y - y0 - h * k / 4) - .12) * .3)
        for k in range(1, 6):
            ink = np.maximum(ink, q(np.abs(t.X - x0 - w * k / 6) - .12) * .3)
        if kind == "wave":
            p = (t.X - x0) / w * 6.2832
            yy = y0 + h * (.5 + .22 * np.sin(p * 2 + frame * 1.57) * np.cos(p * .7 + seed) + .1 * np.sin(p * 5 - frame * 1.57))
        else:
            u = ((t.X - x0) / w * 2 + frame * .25) % 1
            yy = y0 + h * (.6 - .42 * np.exp(-((u - .5) / .035) ** 2) + .2 * np.exp(-((u - .58) / .03) ** 2) - .07 * np.exp(-((u - .3) / .05) ** 2))
        ink = np.maximum(ink, np.exp(-((t.Y - yy) / .85) ** 2))
    elif kind == "bars":
        n = max(4, int(w // 5))
        for i in range(n):
            v, bx = .25 + .65 * abs(np.sin(i * 1.7 + seed + frame * (1.1 + i * .3))), x0 + 2 + (w - 4) * i / n
            ink = np.maximum(ink, q(t.d_box(bx, y1 - 2 - (h - 5) * v, bx + (w - 4) / n - 1.2, y1 - 2)) * .9)
        ink = ink * (.6 + .4 * ((t.Y % 3) > .8))
    elif kind in ("radar", "globe"):
        cx, cy, R = (x0 + x1) / 2, (y0 + y1) / 2, min(w, h) / 2 - 2
        rho = np.hypot(t.X - cx, t.Y - cy)
        if kind == "radar":
            for k in (1, .66, .33):
                ink = np.maximum(ink, q(np.abs(rho - R * k) - .2) * .55)
            ink = np.maximum(ink, np.maximum(q(np.abs(t.X - cx) - .12), q(np.abs(t.Y - cy) - .12)) * (rho < R) * .4)
            an = (np.arctan2(t.Y - cy, t.X - cx) - frame * 1.2) % 6.2832
            ink = np.maximum(ink, np.clip(an / 6.2832 * 1.6 - .6, 0, 1) ** 2 * (rho < R) * .7)
            for _ in range(4):
                a, b = r.uniform(0, 6.28), r.uniform(.2, .9) * R
                ink = np.maximum(ink, q(t.d_circ(cx + np.cos(a) * b, cy + np.sin(a) * b, .9)))
        else:
            ink = np.maximum(ink, q(np.abs(rho - R) - .3))
            for k in range(-3, 4):
                ink = np.maximum(ink, q(np.abs(t.Y - cy - R * k / 4) - .15) * (rho < R) * .5)
                ex = R * np.sin(k / 4 * 1.57 + frame * .13) * np.sqrt(np.clip(1 - ((t.Y - cy) / R) ** 2, 0, 1))
                ink = np.maximum(ink, q(np.abs(t.X - cx - ex) - .15) * (rho < R) * .6)
    elif kind == "plot":
        for k in range(1, 5):
            ink = np.maximum(ink, q(np.abs(t.Y - y0 - h * k / 5) - .1) * .25)
        ys = [np.clip(y1 - 4 - (h - 9) * (.1 + .8 * k / 12 + .12 * r.standard_normal()), y0 + 3, y1 - 3) for k in range(13)]
        for k in range(12):
            ink = np.maximum(ink, q(t.d_line(x0 + 3 + (w - 6) * k / 12, ys[k], x0 + 3 + (w - 6) * (k + 1) / 12, ys[k + 1], .9)))
    elif kind == "map":
        n = t.noise(min(w, h) * .3, 1.1, seed=seed + 5)
        ink = np.exp(-(np.abs(n - .52) / .012) ** 2) * .9 + (n > .52) * .22
        for k in range(1, 6):
            ink = np.maximum(ink, q(np.abs(t.X - x0 - w * k / 6) - .1) * .25)
        for k in range(1, 4):
            ink = np.maximum(ink, q(np.abs(t.Y - y0 - h * k / 4) - .1) * .25)
    elif kind == "off":
        t.blend(m, base * .8 + (smooth(1.5, 0, np.abs((t.X - x0) / w + (t.Y - y0) / h - .75) * 12) * 26)[..., None])
        return m
    img = glow + (np.clip(ink, 0, 1) * (.86 + .14 * np.sin(t.Y * 6.2832 / 1.6)))[..., None] * np.array(col, np.float32)
    t.em = t.em * (1 - m[..., None]) + np.clip(img, 1, 255) * m[..., None]
    return m


LEDS = [(255, 64, 44), (90, 240, 110), (255, 190, 50), (90, 170, 255)]


def led(t, x, y, on, col=LEDS[0], r=1.0):
    t.circ(x, y, r + .5, (20, 20, 20), -.3, .5)
    t.circ(x, y, r, [c * .9 if on else c * .28 + 12 for c in col], .5, r, glow=col if on else None)


def module(t, kind, x0, y0, x1, y1, r, frame=0):
    """one group of instruments inside a rectangle; r draws the same group for every frame, only the lamps, reels and tubes change"""
    w, h = x1 - x0, y1 - y0
    if kind == "leds":
        nx, ny, c = max(1, int(w // 4)), max(1, int(h // 4)), LEDS[r.integers(0, 4)]
        for j in range(ny):
            for i in range(nx):
                k, o = r.integers(0, 997), LEDS[r.integers(0, 4)] if r.random() < .2 else c
                led(t, x0 + (i + .5) * w / nx, y0 + (j + .5) * h / ny, (k + frame * (1 + k % 3)) % 5 < 3, o, .9)
    elif kind == "keys":
        nx, ny = max(2, int(w // 4)), max(1, int(h // 4))
        t.box(x0, y0, x1, y1, (34, 35, 36), -.6, .8, 1)
        for j in range(ny):
            for i in range(nx):
                c = (196, 192, 180) if r.random() < .86 else [(180, 70, 50), (200, 160, 60), (90, 130, 90)][r.integers(0, 3)]
                t.box(x0 + i * w / nx + .7, y0 + j * h / ny + .7, x0 + (i + 1) * w / nx - .5, y0 + (j + 1) * h / ny - .5, c, .9, .7, .5)
    elif kind == "switches":
        n = max(1, int(w // 5))
        for i in range(n):
            x, up = x0 + (i + .5) * w / n, r.random() < .5
            t.box(x - 1.5, y0 + h * .15, x + 1.5, y1 - h * .15, (24, 24, 24), -.6, .6, 1)
            t.line(x, (y0 + y1) / 2, x, y0 + h * .25 if up else y1 - h * .25, 1.7, (205, 205, 198), 1.2)
    elif kind == "knobs":
        n = max(1, int(w // max(6, h * .9)))
        R = min(h * .36, w / n * .36)
        for i in range(n):
            x, y, a = x0 + (i + .5) * w / n, (y0 + y1) / 2, r.uniform(-2.4, 2.4)
            t.circ(x, y, R + 1, (22, 22, 22), a=.5)
            t.circ(x, y, R, (54, 54, 56), 1.6, R * .5)
            t.line(x, y, x + np.sin(a) * R * .85, y - np.cos(a) * R * .85, .7, (235, 235, 225))
    elif kind == "gauge":
        n = max(1, int(w // max(8, h)))
        R = min(h, w / n) * .46
        for i in range(n):
            x, y = x0 + (i + .5) * w / n, (y0 + y1) / 2
            t.circ(x, y, R, (70, 70, 70), .8, .8)
            t.circ(x, y, R - 1, (228, 224, 206), -.8, .6)
            for k in range(9):
                a = -2.2 + 4.4 * k / 8
                t.line(x + np.sin(a) * (R - 1.6), y - np.cos(a) * (R - 1.6), x + np.sin(a) * (R - 2.6), y - np.cos(a) * (R - 2.6), .4, (30, 30, 30))
            a = -2.2 + 4.4 * ((r.random() + frame * .07) % 1)
            t.line(x, y, x + np.sin(a) * (R - 2), y - np.cos(a) * (R - 2), .6, (200, 30, 20))
    elif kind == "vent":
        vent(t, x0, y0, x1, y1, 3)
    elif kind == "label":
        t.box(x0, y0, x1, y1, (206, 202, 186), .3, .5)
        for i in range(max(1, int(h // 2.4))):
            t.box(x0 + 1, y0 + 1 + i * 2.2, x0 + 1 + (w - 2) * r.uniform(.4, 1), y0 + 1.9 + i * 2.2, (70, 70, 70))
    elif kind == "slot":
        t.box(x0, y0 + h * .3, x1, y1 - h * .3, (14, 14, 15), -1, .8, .6)
        led(t, x1 - 2, y0 + 1.5, (r.integers(0, 9) + frame) % 2 == 0, LEDS[1], .7)
    elif kind == "reel":
        n = max(1, int(w // (h * .95)))
        R = min(w / n, h) * .46
        for i in range(n):
            x, y = x0 + (i + .5) * w / n, (y0 + y1) / 2
            t.circ(x, y, R, (40, 40, 42), -.6, .8)
            t.circ(x, y, R * .92, (120, 74, 44), .5, .6)
            t.circ(x, y, R * .45, (204, 204, 200), .5, .6)
            for k in range(3):
                a = k * 2.094 + frame * .5 + i
                t.circ(x + np.cos(a) * R * .27, y + np.sin(a) * R * .27, R * .1, (30, 30, 30), -.4, .4)
    elif kind.startswith("crt"):
        crt(t, x0 + 2, y0 + 2, x1 - 2, y1 - 2, kind[4:], frame, bez=2, seed=int(r.integers(0, 99)), col=[GREEN, AMBER, CYAN][r.integers(0, 3)])


def rack(t, rows, x0=3, x1=None, y0=3, frame=0, gap=2.0, plate=(112, 118, 122)):
    """rows of plates, each (height, [groups side by side])"""
    x1 = t.w - 3 if x1 is None else x1
    y, r = y0, np.random.default_rng(zlib.crc32(t.key.encode()))
    for h, kinds in rows:
        panel(t, x0, y, x1, y + h, plate, .8, 1, 1)
        w = (x1 - x0 - 4) / len(kinds)
        for i, k in enumerate(kinds):
            if k:
                module(t, k, x0 + 2 + i * w + 1, y + 2, x0 + 2 + (i + 1) * w - 1, y + h - 2, r, frame)
        y += h + gap
    return y


# ---- the wad
def mipset(rgb, a, masked):
    """the four levels' indices and the palette (256 colours; in a masked one index 255 is the clear blue)"""
    n, (h, w) = 255 if masked else 256, rgb.shape[:2]
    q = Image.fromarray(np.clip(rgb + .5, 0, 255).astype(np.uint8)).quantize(colors=n, method=Image.Quantize.MEDIANCUT, kmeans=2, dither=Image.Dither.NONE)
    p = np.array(q.getpalette()[: n * 3], np.uint8).reshape(-1, 3)
    pal = np.zeros((256, 3), np.uint8)
    pal[: len(p)] = p
    ix = np.asarray(q, np.uint8).copy()
    if masked:
        ix[a < .5] = 255
        pal[255] = (0, 0, 255)
    levels, c, al, pf = [ix], rgb.astype(np.float32), (np.ones((h, w), np.float32) if a is None else a), p.astype(np.int32)
    for _ in range(3):
        hh, ww = c.shape[0] // 2, c.shape[1] // 2
        sa = al.reshape(hh, 2, ww, 2).mean((1, 3))
        c = (c * al[..., None]).reshape(hh, 2, ww, 2, 3).mean((1, 3)) / np.maximum(sa, 1e-4)[..., None]
        al = sa
        d = ((c.reshape(-1, 1, 3) - pf[None]) ** 2).sum(2).argmin(1).astype(np.uint8).reshape(hh, ww)
        if masked:
            d[al < .4] = 255
        levels.append(d)
    return levels, pal


def miptex(name, levels, pal):
    h, w = levels[0].shape
    off, o = [], 40
    for l in levels:
        off.append(o)
        o += l.size
    return struct.pack("<16sIIIIII", name.encode("latin1"), w, h, *off) + b"".join(l.tobytes() for l in levels) + struct.pack("<H", 256) + pal.tobytes() + b"\0\0"

#!/usr/bin/env python3
"""Draws H9 menu panels (the CH9MenuPanel of reTS/cl_dll/vgui_H9Panel.cpp) from a JSON list of menus, a PNG each and a contact sheet.

    python tools/render_h9menu.py <menus.json> <output folder>

The JSON is what modelling/make-treasury-menus.mjs writes: { "screen": [w, h], "menus": [ { "file", "note", "def": { "title", "keys", "rows":
[ { "key", "flags", "label", "detail" } ] } } ] }, the rows as h9_vgui.inc sends them. The layout is CH9MenuPanel::Layout and ::paint at that screen:
the art tsm_panel.spr cut in nine (its insets 36 16 34 16, corner 68) at screen height / 480 x 0.51, the "H9 Text" and "H9 Detail" fonts of the
1600 textscheme (Arial there, drawn as Square721 BT bold by resource/fonts/fonts.txt), the first step of the four whose rows fit, wider in steps of
8 px when a row needs it, the "_" and "^" of cl_h9_minimize 1 by the title. The font's pixels are PIL's, not the engine's: the widths are within a
pixel or two of the game's.
"""
import json
import os
import re
import struct
import sys

from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
GAME = os.path.join(ROOT, "H9XASH", "ts")

TEXT = (223, 213, 245)
LIT = (182, 145, 234)
DIM = (140, 128, 164)
DET = (166, 154, 192)
RED = (236, 96, 96)
RAIL = (133, 98, 178)
HOT = (138, 66, 196)
INSETS = (36, 16, 34, 16)
CORNER = 68
MENU_SCALE = 0.51
ROW_DIM, ROW_RED, ROW_GAP, ROW_HOT, ROW_OFF = 1, 2, 4, 8, 16


def load_sprite(path):
    d = open(path, "rb").read()
    assert d[:4] == b"IDSP" and struct.unpack_from("<i", d, 4)[0] == 2, path
    fmt = struct.unpack_from("<i", d, 12)[0]
    pal = d[42:42 + 768]
    w, h = struct.unpack_from("<ii", d, 822)
    px = d[830:830 + w * h]
    img = Image.new("RGBA", (w, h))
    img.putdata([(pal[v * 3], pal[v * 3 + 1], pal[v * 3 + 2], 0 if (fmt == 3 and v == 255) else 255) for v in px])
    return img


def scheme_sizes():
    t = open(os.path.join(GAME, "1600_textscheme.txt"), encoding="latin-1").read()
    get = lambda name: int(re.search(r'SchemeName = "%s"\s*\n\s*FontName = "[^"]*"\s*\n\s*FontSize = (\d+)' % re.escape(name), t).group(1))
    return [get("H9 Text %d" % i) for i in range(1, 5)], [get("H9 Detail %d" % i) for i in range(1, 5)]


class Font:
    """A font of `tall` pixels, its cell (ascent and descent) that tall, as a VGUI font's getTall() is."""
    cache = {}

    def __init__(self, tall):
        path = os.path.join(GAME, "resource", "fonts", "SQR721B.TTF")
        size = tall
        while size > 4:
            f = ImageFont.truetype(path, size)
            a, d = f.getmetrics()
            if a + d <= tall:
                break
            size -= 1
        self.font, self.tall = f, tall
        a, d = f.getmetrics()
        self.pad = (tall - a - d) // 2
        self.o = f.getlength("o")

    @classmethod
    def get(cls, tall):
        if tall not in cls.cache:
            cls.cache[tall] = Font(tall)
        return cls.cache[tall]

    def wide(self, text):
        # H9TextWide: a byte above 127 (the credit sign) counts as the width of an "o"
        w = 0.0
        run = ""
        for ch in text:
            if ord(ch) >= 128:
                w += self.font.getlength(run) + self.o
                run = ""
            else:
                run += ch
        return int(round(w + self.font.getlength(run)))

    def draw(self, dr, x, y, text, colour):
        cx = x
        run = ""
        for ch in text + "\0":
            if ch == "\0" or ord(ch) >= 128:
                if run:
                    dr.text((cx, y + self.pad), run, font=self.font, fill=colour + (255,))
                    cx += self.font.getlength(run)
                    run = ""
                if ch != "\0":
                    dr.text((cx, y + self.pad), ch, font=self.font, fill=colour + (255,))
                    cx += self.o
            else:
                run += ch


def nine_slice(art, wide, tall, scale):
    c = max(1, min(CORNER, (min(art.width, art.height) - 1) // 2))
    dcx = max(1, min(int(c * scale + 0.5), max(1, wide // 2)))
    dcy = max(1, min(int(c * scale + 0.5), max(1, tall // 2)))
    sx = [0, c, art.width - c, art.width]
    sy = [0, c, art.height - c, art.height]
    dx = [0, dcx, wide - dcx, wide]
    dy = [0, dcy, tall - dcy, tall]
    out = Image.new("RGBA", (wide, tall), (0, 0, 0, 0))
    for n in range(9):
        i, j = n % 3, n // 3
        w, h = dx[i + 1] - dx[i], dy[j + 1] - dy[j]
        if w <= 0 or h <= 0:
            continue
        piece = art.crop((sx[i], sy[j], sx[i + 1], sy[j + 1]))
        piece = piece.resize((piece.width * 2, piece.height * 2), Image.NEAREST).resize((w, h), Image.BILINEAR)
        out.alpha_composite(piece, (dx[i], dy[j]))
    return out


def box(img, x0, y0, x1, y1, colour, alpha):
    if x1 <= x0 or y1 <= y0:
        return
    layer = Image.new("RGBA", (x1 - x0, y1 - y0), colour + (alpha,))
    region = img.crop((x0, y0, x1, y1))
    img.paste(Image.alpha_composite(region, layer), (x0, y0))


def render(menu, screen, art):
    sw, sh = screen
    d = menu["def"]
    s = sh / 480.0 * MENU_SCALE
    texts, details = scheme_sizes()
    wide, tall = int(art.width * s + 0.5), int(art.height * s + 0.5)
    inL, inT, inR, inB = (int(v * s + 0.5) for v in INSETS)
    max_wide = max(64, sw * 38 // 100 - 24)
    rows = d["rows"]
    title = d.get("title", "")
    minimize = not d.get("plain")

    def height(tf):
        row = tf + tf // 5
        h = row + row // 3 if title else 0
        for r in rows:
            h += row + (row // 2 if r["flags"] & ROW_GAP else 0)
        return h

    step = 0
    while step < 3 and height(texts[step]) > tall - inT - inB:
        step += 1
    if step == 3:
        step = 2
    font, det = Font.get(texts[step]), Font.get(details[step])
    row = font.tall + font.tall // 5
    numw = font.wide("0. ") + 2
    need = height(font.tall)
    if need > tall - inT - inB:
        tall = max(tall, min(sh, need + inT + inB))
    widest = font.wide(title) + (2 * row + row // 2 if minimize else 0)
    for r in rows:
        w = (numw if r["key"] else 0) + font.wide(r["label"])
        if r["detail"]:
            w += numw // 2 + det.wide(r["detail"])
        widest = max(widest, w)
    if widest > wide - inL - inR:
        wide = min(max_wide, (widest + inL + inR + 7) // 8 * 8)

    img = nine_slice(art, wide, tall, s)
    dr = ImageDraw.Draw(img)
    x0, y0, x1, y1 = inL, inT, wide - inR, tall - inB
    line = max(1, row // 14)

    if minimize:
        side = max(8, row - 2)
        mx1, mx0 = x1, x1 - side
        my0 = y0 + (row - side) // 2
        my1 = my0 + side
        gap = max(2, side // 4)
        for bx0, bx1, kind in ((mx0, mx1, "min"), (mx0 - side - gap, mx1 - side - gap, "roll")):
            box(img, bx0, my0, bx1, my1, RAIL, 40)
            for a in ((bx0, my0, bx1, my0 + line), (bx0, my1 - line, bx1, my1), (bx0, my0, bx0 + line, my1), (bx1 - line, my0, bx1, my1)):
                box(img, *a, LIT, 220)
            if kind == "min":
                bar, pad = max(2, side // 7), side // 4
                box(img, bx0 + pad, my1 - pad - bar, bx1 - pad, my1 - pad, TEXT, 255)
            else:
                tw = max(3, side // 2)
                th = tw // 2 + 1
                cx, top = (bx0 + bx1) // 2, (my0 + my1 - th) // 2
                for k in range(th):
                    half = (tw // 2) * (k + 1) // th
                    box(img, cx - half, top + k, cx + half + 1, top + k + 1, TEXT, 255)
        dr = ImageDraw.Draw(img)

    y = y0
    if title:
        font.draw(dr, x0, y + (row - font.tall) // 2, title, LIT)
        y += row
        box(img, x0, y + row // 8, x1, y + row // 8 + line, RAIL, 255)
        dr = ImageDraw.Draw(img)
        y += row // 3
    for r in rows:
        if r["flags"] & ROW_GAP:
            y += row // 2
        keyed = 1 <= r["key"] <= 10
        pressable = keyed and (d["keys"] & (1 << (r["key"] - 1))) != 0 and not (r["flags"] & ROW_OFF)
        dim = not pressable or (r["flags"] & ROW_DIM) != 0
        if d.get("plain"):
            dim = False
        ty = y + (row - font.tall) // 2
        lx = x0
        if keyed:
            font.draw(dr, x0, ty, "%d." % (r["key"] % 10), DIM if dim else LIT)
            lx = x0 + numw
        font.draw(dr, lx, ty, r["label"], RED if r["flags"] & ROW_RED else DIM if dim else TEXT)
        if r["detail"]:
            dx = lx + font.wide(r["label"]) + numw // 2
            det.draw(dr, dx, y + (row - det.tall) // 2, r["detail"], DIM if dim else DET)
        y += row
    return img, (wide, tall, step, x1 - x0)


def backdrop(w, h):
    bg = Image.new("RGBA", (w, h), (20, 22, 30, 255))
    dr = ImageDraw.Draw(bg)
    for y in range(0, h, 4):
        dr.line([(0, y), (w, y)], fill=(26 + (y * 7) % 14, 28 + (y * 5) % 12, 38 + (y * 3) % 10, 255))
    return bg


def main():
    data = json.load(open(sys.argv[1], encoding="utf-8"))
    dst = sys.argv[2]
    os.makedirs(dst, exist_ok=True)
    art = load_sprite(os.path.join(GAME, "sprites", "tsm_panel.spr"))
    shots = []
    for m in data["menus"]:
        panel, (w, h, step, content) = render(m, data["screen"], art)
        pic = backdrop(w + 32, h + 32)
        pic.alpha_composite(panel, (16, 16))
        pic = pic.convert("RGB")
        pic.save(os.path.join(dst, m["file"] + ".png"))
        shots.append((m, pic))
        print("wrote %s.png  %dx%d px, font step %d, content %d px wide" % (m["file"], w, h, step + 1, content))
    # the contact sheet, a caption under each
    cap = ImageFont.truetype(os.path.join(GAME, "resource", "fonts", "SQR721B.TTF"), 13)
    cols = 4
    cw = max(p.width for _, p in shots) + 20
    ch = max(p.height for _, p in shots) + 70
    rows = (len(shots) + cols - 1) // cols
    sheet = Image.new("RGB", (cols * cw, rows * ch), (12, 12, 16))
    dr = ImageDraw.Draw(sheet)
    for i, (m, p) in enumerate(shots):
        x, y = (i % cols) * cw + 10, (i // cols) * ch + 10
        sheet.paste(p, (x, y))
        words, linebuf, yy = m["file"] + ": " + m["note"], "", y + p.height + 4
        for word in words.split():
            if cap.getlength(linebuf + " " + word) > cw - 20 and linebuf:
                dr.text((x, yy), linebuf, font=cap, fill=(200, 190, 220))
                yy += 15
                linebuf = word
            else:
                linebuf = (linebuf + " " + word).strip()
        dr.text((x, yy), linebuf, font=cap, fill=(200, 190, 220))
    sheet.save(os.path.join(dst, "menus_sheet.png"))
    print("wrote menus_sheet.png")


if __name__ == "__main__":
    main()

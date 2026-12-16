#!/usr/bin/env python3
"""Draws Legacy Roleplay's text menus, a chat line and the in-game server browser, from what modelling/make-legacy-previews.mjs writes.

    python modelling/draw-legacy-previews.py <previews.json> <output folder>

A text menu is drawn the way reTS/cl_dll/menu.cpp's CHudMenu::Draw draws a ShowMenu text: at the left edge (x 20), line by line, white
unless \\w \\d \\y \\r \\g say otherwise, \\R right-aligning the rest of its line. A chat line is drawn as the HUD's say text. The browser is
a mockup of the H9 server browser (xash3d-h9-patches/patches/mainui-h9-browser.patch): its columns in their order and widths (the chain,
the name, the lock, the account, the favourite, Mode, Map, Players, Ping), the chain icons of gfx/vgui (h9_link.tga, whole, for a server
havoc9.org vouches for; h9_unlink.tga, broken, for one it does not), and the Mode cell the engine's CL_H9_ServerMode gives the row. The
fonts are Windows' Arial (the HUD's and the menu's own fonts are the engine's), so the letters are close to the game's, not its pixels.
"""
import json
import os
import sys

from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
GAME = os.path.join(ROOT, "H9XASH", "ts")
FONTS = os.path.join(os.environ.get("WINDIR", "C:\\Windows"), "Fonts")

COLOURS = {"w": (255, 255, 255), "d": (100, 100, 100), "y": (255, 210, 64), "r": (210, 24, 0), "g": (0, 255, 0)}


def font(name, size):
    return ImageFont.truetype(os.path.join(FONTS, name), size)


def backdrop(w, h):
    """A dark, faintly lined backdrop, as behind the panels of tools/render_h9menu.py."""
    bg = Image.new("RGB", (w, h), (20, 22, 30))
    dr = ImageDraw.Draw(bg)
    for y in range(0, h, 4):
        dr.line([(0, y), (w, y)], fill=(26 + (y * 7) % 14, 28 + (y * 5) % 12, 38 + (y * 3) % 10))
    return bg


def text_menu(text, size=20):
    """CHudMenu::Draw: the lines at x 20, one font height apart; the escapes change the colour or right-align the rest of a line."""
    f = font("arialbd.ttf", size)
    lines = text.split("\n")
    while lines and lines[-1] == "":
        lines.pop()
    step = size + 4
    w = 20 + max(int(f.getlength(l.replace("\\", ""))) for l in lines) + 60
    h = step * len(lines) + 40
    img = backdrop(max(w, 360), h)
    dr = ImageDraw.Draw(img)
    y = 20
    for line in lines:
        colour, x, i, right = COLOURS["w"], 20, 0, False
        run = ""

        def flush():
            nonlocal x, run
            if run:
                if right:
                    dr.text((img.width - 20 - f.getlength(run), y), run, font=f, fill=colour)
                else:
                    dr.text((x, y), run, font=f, fill=colour)
                    x += f.getlength(run)
                run = ""

        while i < len(line):
            if line[i] == "\\" and i + 1 < len(line):
                flush()
                c = line[i + 1]
                if c == "R":
                    right = True
                elif c in COLOURS:
                    colour = COLOURS[c]
                i += 2
                continue
            run += line[i]
            i += 1
        flush()
        y += step
    return img


def chat_line(text, size=20):
    f = font("arialbd.ttf", size)
    img = backdrop(int(f.getlength(text)) + 40, size + 40)
    ImageDraw.Draw(img).text((20, 20), text, font=f, fill=(255, 180, 30))
    return img


def browser(servers, out):
    """The H9 server browser's list (mainui-h9-browser.patch), three rows. A mockup: the columns and labels are the code's, the look is not."""
    W, H = 1280, 360
    img = Image.new("RGB", (W, H), (16, 14, 22))
    dr = ImageDraw.Draw(img)
    head = font("arialbd.ttf", 18)
    cell = font("arial.ttf", 17)
    small = font("arial.ttf", 13)
    dr.text((24, 18), "Internet games", font=font("arialbd.ttf", 26), fill=(223, 213, 245))
    # the columns: fixed widths in units, the rest by fraction of what is left (SetupColumn's fixed flag), as the patch sets them up
    x0, x1 = 24, W - 24
    fixed = {"chain": 28, "lock": 20, "account": 20, "fav": 20, "players": 160, "ping": 90}
    frac = {"name": 0.48, "mode": 0.22, "map": 0.22}
    order = ["chain", "name", "lock", "account", "fav", "mode", "map", "players", "ping"]
    rest = (x1 - x0) - sum(fixed.values())
    xs, x = {}, x0
    for c in order:
        w = fixed.get(c) or int(rest * frac[c])
        xs[c] = (x, x + w)
        x += w
    titles = {"name": "Name", "mode": "Mode", "map": "Map", "players": "Players", "ping": "Ping"}
    ty = 70
    dr.rectangle([x0, ty, x1, ty + 30], fill=(44, 30, 66))
    for c, t in titles.items():
        dr.text((xs[c][0] + 6, ty + 5), t, font=head, fill=(182, 145, 234))
    link = Image.open(os.path.join(GAME, "gfx", "vgui", "h9_link.tga")).convert("RGBA").resize((20, 20))
    unlink = Image.open(os.path.join(GAME, "gfx", "vgui", "h9_unlink.tga")).convert("RGBA").resize((20, 20))
    y = ty + 36
    for k, s in enumerate(servers):
        if k % 2:
            dr.rectangle([x0, y - 3, x1, y + 29], fill=(24, 20, 34))
        img.paste(link if s["auth"] in ("ok", "rp") else unlink, (xs["chain"][0] + 4, y + 2), link if s["auth"] in ("ok", "rp") else unlink)
        values = {"name": s["name"], "mode": s["mode"], "map": s["map"], "players": "%d\\%d" % (s["players"], s["max"]), "ping": "%d ms" % s["ping_ms"]}
        for c, v in values.items():
            dr.text((xs[c][0] + 6, y + 3), v, font=cell, fill=(223, 213, 245))
        y += 34
    notes = [
        "Mockup of the H9 server browser (mainui-h9-browser.patch): its columns, the engine's Mode (CL_H9_ServerMode) and the chain icons of gfx/vgui.",
        "Legacy Roleplay: the server's game description, which h9_rp_legacy 1 sets on any map (h9p_keys \"legacy\"), read before the map's name.",
        "Its chain is broken: havoc9.org never authenticates stock Apollo RP, so it is not in _h9srv. HAVOC 9's Roleplay server is (\"r\").",
        "The servers and their addresses are made up.",
    ]
    ny = H - 18 * len(notes) - 14
    for n in notes:
        dr.text((x0, ny), n, font=small, fill=(150, 140, 170))
        ny += 18
    img.save(os.path.join(out, "browser-ingame.png"))
    print("wrote browser-ingame.png")


def main():
    data = json.load(open(sys.argv[1], encoding="utf-8"))
    out = sys.argv[2]
    os.makedirs(os.path.join(out, "text"), exist_ok=True)
    shots = []
    for t in data["texts"]:
        pic = chat_line(t["chat"]) if "chat" in t else text_menu(t["text"])
        pic.save(os.path.join(out, "text", t["file"] + ".png"))
        shots.append((t, pic))
        print("wrote text/%s.png" % t["file"])
    # the contact sheet, a caption under each
    cap = font("arial.ttf", 13)
    cols = 4
    cw = max(p.width for _, p in shots) + 20
    ch = max(p.height for _, p in shots) + 80
    rows = (len(shots) + cols - 1) // cols
    sheet = Image.new("RGB", (cols * cw, rows * ch), (12, 12, 16))
    dr = ImageDraw.Draw(sheet)
    for i, (t, p) in enumerate(shots):
        x, y = (i % cols) * cw + 10, (i // cols) * ch + 10
        sheet.paste(p, (x, y))
        line, yy = "", y + p.height + 4
        for word in (t["file"] + ": " + t["note"]).split():
            if cap.getlength(line + " " + word) > cw - 20 and line:
                dr.text((x, yy), line, font=cap, fill=(200, 190, 220))
                yy += 15
                line = word
            else:
                line = (line + " " + word).strip()
        dr.text((x, yy), line, font=cap, fill=(200, 190, 220))
    sheet.save(os.path.join(out, "text", "menus_sheet.png"))
    print("wrote text/menus_sheet.png")
    browser(data["servers"], out)


if __name__ == "__main__":
    main()

# the printing on the satchel charge and the light rocket launcher: white on black cells, labels.png + labels.json   (python labels.py)
import json
from PIL import Image, ImageDraw, ImageFont
F = lambda px, f="bahnschrift.ttf": ImageFont.truetype("C:/Windows/Fonts/" + f, px)
def cell(w, h, rows, f="bahnschrift.ttf", bold="Bold Condensed", frame=0):
    im = Image.new("L", (w, h)); d = ImageDraw.Draw(im); y = sum(r[1] for r in rows); y = (h - y) / 2
    for text, px in rows:
        k = F(int(px * 1.0), f); k.set_variation_by_name(bold); d.text((w / 2, y + px / 2), text, 255, k, anchor="mm"); y += px
    if frame: d.rectangle((0, 0, w - 1, h - 1), outline=255, width=frame)
    return im
CELLS = dict(
    brick=cell(300, 74, [("RX-4 DEMO CHARGE", 40), ("1.2 KG   KEEP DRY", 24)]),
    danger=cell(300, 64, [("DANGER  EXPLOSIVE", 42)]),
    pull=cell(150, 60, [("THIS SIDE", 27), ("TO TARGET", 27)]),
    arm=cell(120, 40, [("ARM", 34)]),
    lr=cell(420, 90, [("LR-1  LIGHT ROCKET", 52), ("ONE SHOT  -  DISCARD TUBE", 32)]),
    front=cell(300, 60, [("FRONT", 56)]),
    blast=cell(300, 90, [("BACK BLAST", 48), ("STAND CLEAR", 36)]),
    steps=cell(200, 240, [("1  PULL PIN", 36), ("2  OPEN SIGHT", 34), ("3  AIM", 36), ("4  PRESS", 36), ("5  DISCARD", 36)], frame=5),
)
W = 440; H = sum(c.height + 6 for c in CELLS.values()); sheet = Image.new("L", (W, H)); at = {}; y = 0
for n, c in CELLS.items(): sheet.paste(c, (0, y)); at[n] = [0, y, c.width, c.height]; y += c.height + 6
sheet.convert("RGB").save("labels.png"); json.dump(at, open("labels.json", "w"))

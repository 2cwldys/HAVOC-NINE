#!/usr/bin/env python3
"""Generate a minimal, original HUD sprite set for the hlsdk-portable client DLL.

Why: cl_dll/hud.cpp (CHud::VidInit) loads sprites/hud.txt and requires an entry
named "number_0". If it's missing, the DLL pops a modal "There is something wrong
with your game data! Please, reinstall" box and then runs "quit". Headless, that
box is never clicked, so the engine freezes right after "Serverdata packet
received." This writes our own sheet + list so VidInit succeeds.

Writes (into <gamedir>):
  sprites/hud.txt      - sprite list: name res sheet x y w h
  sprites/yardhud.spr  - GoldSrc sprite v2 (IDSP), 8-bit, 256-colour palette
The HUD tints sprites at draw time, so the sheet is greyscale. No Valve content.

usage: gen_hud_sprites.py [gamedir]      (default: valve)
"""
import os, struct, sys
from PIL import Image, ImageDraw, ImageFont

GAMEDIR = sys.argv[1] if len(sys.argv) > 1 else "valve"
SHEET = "yardhud"
W, H = 256, 128

# Names looked up by cl_dll via GetSpriteIndex(). Some are indexed sequentially
# from a base name (number_0+digit, bucket1+slot, dmg_bio+1+type), so order matters.
NUMBERS = [f"number_{i}" for i in range(10)]
BUCKETS = [f"bucket{i}" for i in range(1, 6)]
DMG = ["dmg_bio", "dmg_poison", "dmg_chem", "dmg_cold", "dmg_drown", "dmg_heat",
       "dmg_gas", "dmg_rad", "dmg_shock", "dmg_caltrop", "dmg_tranq", "dmg_concuss",
       "dmg_halluc"]
ICONS = BUCKETS + ["selection", "cross", "suit_empty", "suit_full", "flash_empty",
                   "flash_full", "flash_beam", "d_skull"] + DMG + ["title_half", "title_life"]

img = Image.new("L", (W, H), 0)
d = ImageDraw.Draw(img)
try:
    font = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf", 22)
    small = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf", 9)
except OSError:
    font = small = ImageFont.load_default()

entries = []  # (name, x, y, w, h)

# row 0: digits 20x24
for i, name in enumerate(NUMBERS):
    x = i * 20
    d.text((x + 10, 12), str(i), fill=255, font=font, anchor="mm")
    entries.append((name, x, 0, 20, 24))

# rows 1..: 24x24 icons, 10 per row
def icon(name, x, y):
    s = 24
    if name == "cross":
        d.rectangle([x + 9, y + 3, x + 14, y + 20], fill=255)
        d.rectangle([x + 3, y + 9, x + 20, y + 14], fill=255)
    elif name.startswith("suit"):
        d.polygon([(x + 4, y + 3), (x + 19, y + 3), (x + 19, y + 12), (x + 11, y + 21), (x + 4, y + 12)],
                  outline=255, fill=255 if name == "suit_full" else 0)
    elif name.startswith("flash"):
        fill = 0 if name == "flash_empty" else 255
        if name == "flash_beam":
            d.polygon([(x + 2, y + 10), (x + 22, y + 4), (x + 22, y + 19), (x + 2, y + 13)], fill=160)
        else:
            d.rectangle([x + 3, y + 8, x + 17, y + 15], outline=255, fill=fill)
            d.rectangle([x + 17, y + 6, x + 21, y + 17], outline=255, fill=fill)
    elif name.startswith("bucket") or name == "selection":
        d.rounded_rectangle([x + 1, y + 1, x + s - 2, y + s - 2], radius=4, outline=255,
                            width=2 if name == "selection" else 1)
        if name.startswith("bucket"):
            d.text((x + 12, y + 12), name[-1], fill=255, font=small, anchor="mm")
    elif name == "d_skull":
        d.ellipse([x + 4, y + 3, x + 19, y + 16], outline=255, width=2)
        d.rectangle([x + 8, y + 15, x + 15, y + 20], outline=255)
    elif name.startswith("dmg_"):
        d.ellipse([x + 3, y + 3, x + 20, y + 20], outline=255, width=2)
        d.text((x + 12, y + 12), name[4:6].upper(), fill=255, font=small, anchor="mm")
    elif name.startswith("title_"):
        d.text((x + 12, y + 12), "YARD" if name == "title_half" else "HSE", fill=255, font=small, anchor="mm")
    entries.append((name, x, y, s, s))

for k, name in enumerate(ICONS):
    icon(name, (k % 10) * 24, 24 + (k // 10) * 24)

assert 24 + ((len(ICONS) - 1) // 10 + 1) * 24 <= H, "sheet too small"

# ---- hud.txt: same rects at 320 and 640 (640 = max res -> used at >=640 wide)
os.makedirs(os.path.join(GAMEDIR, "sprites"), exist_ok=True)
lines = []
for res in (320, 640):
    for name, x, y, w, h in entries:
        lines.append(f"{name}\t{res}\t{SHEET}\t{x}\t{y}\t{w}\t{h}")
with open(os.path.join(GAMEDIR, "sprites", "hud.txt"), "w") as f:
    f.write(f"{len(lines)}\n" + "\n".join(lines) + "\n")

# ---- yardhud.spr: GoldSrc sprite v2
SPR_VP_PARALLEL, SPR_ADDITIVE, ST_SYNC = 2, 1, 0
radius = ((W / 2) ** 2 + (H / 2) ** 2) ** 0.5
hdr = struct.pack("<4siiifiiifi", b"IDSP", 2, SPR_VP_PARALLEL, SPR_ADDITIVE,
                  radius, W, H, 1, 0.0, ST_SYNC)                      # 40 bytes
pal = struct.pack("<h", 256) + bytes(v for i in range(256) for v in (i, i, i))
frame = struct.pack("<i", 0) + struct.pack("<iiii", -W // 2, H // 2, W, H) + img.tobytes()
with open(os.path.join(GAMEDIR, "sprites", SHEET + ".spr"), "wb") as f:
    f.write(hdr + pal + frame)

print(f"wrote {GAMEDIR}/sprites/hud.txt ({len(lines)} entries) and {SHEET}.spr ({W}x{H})")
img.save(os.path.join(GAMEDIR, "sprites", SHEET + "_preview.png"))

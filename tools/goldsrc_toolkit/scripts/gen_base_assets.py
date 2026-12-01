#!/usr/bin/env python3
# Generate the two base assets Xash3D-FWGS needs to boot WITHOUT Valve's gfx.wad:
#   gfx/palette.lmp  - 768-byte 256-colour palette
#   gfx/conchars     - 16384-byte (128x128) 8-bit console font sheet (16x16 cells)
# host.c does: if(!FS_FileExists("gfx/conchars")) Sys_Error("couldn't load gfx.wad")
# so a valid 16384-byte conchars is the one hard requirement. Neither file contains
# any Valve content. Output goes into <gamedir>/gfx/.
import os, sys
from PIL import Image, ImageDraw, ImageFont

G = sys.argv[1] if len(sys.argv) > 1 else "valve/gfx"
os.makedirs(G, exist_ok=True)

# palette: idx0 black, 16-step grey ramp, 6x6x6 colour cube, idx255 white
pal = []
for i in range(256):
    if i < 16:                       pal += [min(i*16, 255)]*3
    elif i < 232:
        j = i-16; r=(j//36)%6; g=(j//6)%6; b=j%6; pal += [r*51, g*51, b*51]
    else:
        v = int((i-232)/23*255);     pal += [v, v, v]
pal = pal[:768] + [0]*(768-len(pal))
pal[0:3] = [0, 0, 0]; pal[765:768] = [255, 255, 255]
open(os.path.join(G, "palette.lmp"), "wb").write(bytes(pal))

# conchars: 16x16 grid of 8x8 glyphs, index 0 = transparent, glyph = index 255
img = Image.new("L", (128, 128), 0); d = ImageDraw.Draw(img)
try:    fnt = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf", 8)
except: fnt = ImageFont.load_default()
for c in range(32, 127):
    d.text(((c % 16)*8 + 1, (c // 16)*8 - 1), chr(c), fill=255, font=fnt)
open(os.path.join(G, "conchars"), "wb").write(img.tobytes())
print("wrote", os.path.join(G, "palette.lmp"), "(768)  and  ",
      os.path.join(G, "conchars"), "(16384)")

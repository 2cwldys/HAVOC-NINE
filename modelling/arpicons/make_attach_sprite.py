"""
make_attach_sprite.py - sprites/h9_attach.spr, the tiny pictures of what is mounted on a gun, and the check mark of an equipped item.

    python make_attach_sprite.py [--install]

Five frames of 12 x 12: the first four in the order of TS's attachment bits, silencer (1), laser sight (2), flashlight (4), scope (8), and then the
check mark of an item that is wielded or worn. The inventory window draws them down the left edge of a tile (reTS\\cl_dll h9_arpinv_draw.h,
DrawAttach): the check mark first when the item is equipped (MSInv MARKS), then one for each attachment the CATALOG entry's flags byte names
(docs\\ARP_INVENTORY.txt, section 5). A Half-Life sprite, version 2, type SPR_FWD_PARALLEL, SPR_ALPHTEST (palette index 255 is
transparent), as sprites\\h9_arpicons.spr is (make_arpicons.py). A new frame goes at the end: the client finds them by their place.

The pictures are drawn here pixel by pixel (ART: one letter a pixel, "." transparent), each with a dark rim so that it reads on the dark tile
and on the purple of the window. The file goes to out\\h9_attach.spr, with out\\h9_attach_1x.png and out\\h9_attach_4x.png to look at (the
frames side by side, on the tile's own colour and on the window's purple); --install copies the sprite into ..\\..\\sprites\\, which the build ships with the game.
"""
import os
import shutil
import struct
import sys

from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "out")
SPRITES = os.path.normpath(os.path.join(HERE, "..", "..", "sprites"))
SIZE = 12

# the colours, by letter
COLOURS = {
    "k": (16, 12, 24),      # the rim
    "L": (214, 218, 228),   # steel, lit
    "M": (150, 154, 168),   # steel
    "D": (92, 96, 110),     # steel, in shade
    "B": (196, 200, 212),   # the barrel
    "R": (255, 70, 70),     # the laser
    "r": (176, 34, 48),     # its glow
    "W": (255, 252, 222),   # the lamp's glass
    "Y": (255, 228, 110),   # its light
    "y": (196, 150, 54),    # the light's edge
    "C": (150, 236, 255),   # the reticle
    "c": (64, 156, 190),    # the scope's ring
    "g": (22, 40, 54),      # its glass
    "E": (244, 236, 255),   # the check mark: H9's purple-white
    "e": (182, 145, 234),   # its shade: the panels' lit purple
}

ART = [
    ("silencer", [
        "............",
        "............",
        "............",
        "..kkkkkkkkkk",
        "..kMkLLLLLLk",
        "kkkMkMMMMMMk",
        "BBkMkMMMMMkk",
        "kkkMkDDDDDDk",
        "..kDkDDDDDDk",
        "..kkkkkkkkkk",
        "............",
        "............",
    ]),
    ("laser sight", [
        "............",
        "............",
        "............",
        "kkkkkk......",
        "kLLLLk...rr.",
        "kMMMMkk.rRRr",
        "kMMMMRRRRRRr",
        "kDDDDkk.rRRr",
        "kkkkkk...rr.",
        "............",
        "............",
        "............",
    ]),
    ("flashlight", [
        "............",
        "..........yy",
        "........yyYy",
        ".....kkkyYYy",
        "kkkkkkMkWYYY",
        "kMMMMkMkWYYY",
        "kDDDDkMkWYYY",
        "kkkkkkDkWYYY",
        ".....kkkyYYy",
        "........yyYy",
        "..........yy",
        "............",
    ]),
    ("scope", None),  # drawn by scope_art()
    ("equipped", [
        "............",
        "..........kk",
        ".........kEk",
        "........kEek",
        ".......kEek.",
        "kk....kEek..",
        "kEk..kEek...",
        "kEEkkEek....",
        ".kEEEek.....",
        "..kEek......",
        "...kk.......",
        "............",
    ]),
]


def scope_art():
    """A reticle: a ring, the glass inside it, and a cross with a gap at its centre."""
    rows = []
    c = 5.0  # an odd circle, 11 across, so that the cross has a middle pixel; the last row and column stay empty
    for y in range(SIZE):
        row = ""
        for x in range(SIZE):
            d = ((x - c) ** 2 + (y - c) ** 2) ** 0.5
            if d > 5.6:
                row += "."
            elif d > 4.6:
                row += "k"
            elif d > 3.6:
                row += "c"
            elif x == 5 or y == 5:
                row += "C"
            else:
                row += "g"
        rows.append(row)
    return rows


def frames():
    out = []
    for name, rows in ART:
        rows = rows or scope_art()
        assert len(rows) == SIZE and all(len(r) == SIZE for r in rows), name
        out.append((name, rows))
    return out


def main():
    fr = frames()
    letters = sorted(set("".join("".join(r) for _, rows in fr for r in rows)) - {"."})
    index = {ch: i for i, ch in enumerate(letters)}
    pal = bytearray()
    for ch in letters:
        pal += bytes(COLOURS[ch])
    pal += bytes(255 * 3 - len(pal))
    pal += bytes((0, 0, 255))  # index 255: transparent

    out = bytearray()
    out += b"IDSP"
    out += struct.pack("<i", 2)                   # version
    out += struct.pack("<i", 2)                   # type: VP_PARALLEL
    out += struct.pack("<i", 3)                   # texFormat: SPR_ALPHTEST
    out += struct.pack("<f", (SIZE * SIZE * 2) ** 0.5 / 2.0)
    out += struct.pack("<i", SIZE)
    out += struct.pack("<i", SIZE)
    out += struct.pack("<i", len(fr))
    out += struct.pack("<f", 0.0)                 # beam length
    out += struct.pack("<i", 0)                   # synch type
    out += struct.pack("<h", 256) + bytes(pal)
    for name, rows in fr:
        out += struct.pack("<i", 0)               # a single frame
        out += struct.pack("<ii", -SIZE // 2, SIZE // 2)
        out += struct.pack("<ii", SIZE, SIZE)
        out += bytes(255 if ch == "." else index[ch] for r in rows for ch in r)
    os.makedirs(OUT, exist_ok=True)
    spr = os.path.join(OUT, "h9_attach.spr")
    open(spr, "wb").write(bytes(out))

    # to look at: the frames on the tile's colour (14 10 24) and on the window's purple (133 98 178), at 1x and 4x
    sheet = Image.new("RGB", ((SIZE + 4) * len(fr), (SIZE + 4) * 2))
    for row, bg in enumerate(((14, 10, 24), (133, 98, 178))):
        for i, (name, rows) in enumerate(fr):
            tile = Image.new("RGB", (SIZE + 4, SIZE + 4), bg)
            for y, r in enumerate(rows):
                for x, ch in enumerate(r):
                    if ch != ".":
                        tile.putpixel((x + 2, y + 2), COLOURS[ch])
            sheet.paste(tile, (i * (SIZE + 4), row * (SIZE + 4)))
    sheet.save(os.path.join(OUT, "h9_attach_1x.png"))
    sheet.resize((sheet.width * 4, sheet.height * 4), Image.NEAREST).save(os.path.join(OUT, "h9_attach_4x.png"))
    print("wrote", spr, "(%d bytes, %d frames)" % (len(out), len(fr)))

    if "--install" in sys.argv:
        os.makedirs(SPRITES, exist_ok=True)
        shutil.copyfile(spr, os.path.join(SPRITES, "h9_attach.spr"))
        print("installed into", SPRITES)


if __name__ == "__main__":
    main()

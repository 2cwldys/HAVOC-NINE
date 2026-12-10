"""models/h9/cargo_crate.mdl: hammertime's cg_box01.mdl (the ships' lootable crate) with both of its skins redrawn from the cargo
ship's own olive crate texture (xcrate10a in maps/ships/cargoship.bsp), so the crates match the ship's other boxes. Same mesh,
same sizes; only the two 128 x 128 skins and their palettes change."""
import struct
from PIL import Image

G = 'D:/GIT Storage/ts_h9_team_elimination/H9XASH/ts/'
SRC = G + 'models/hammertime/cg_box01.mdl'
OUT = G + 'models/h9/cargo_crate.mdl'
BSP = G + 'maps/ships/cargoship.bsp'

# the crate texture out of the ship's BSP
d = open(BSP, 'rb').read()
ofs, ln = struct.unpack_from('<ii', d, 4 + 2 * 8)
n = struct.unpack_from('<i', d, ofs)[0]
crate = None
for o in struct.unpack_from('<%di' % n, d, ofs + 4):
    if o < 0:
        continue
    b = ofs + o
    if d[b:b + 16].split(b'\0')[0].decode() != 'xcrate10a':
        continue
    w, h = struct.unpack_from('<II', d, b + 16)
    m0 = struct.unpack_from('<I', d, b + 24)[0]
    pal = b + m0 + w * h + (w * h) // 4 + (w * h) // 16 + (w * h) // 64 + 2
    crate = Image.frombytes('P', (w, h), d[b + m0:b + m0 + w * h])
    crate.putpalette(d[pal:pal + 768])
    crate = crate.convert('RGB')
assert crate is not None, 'xcrate10a not in the ship'

m = bytearray(open(SRC, 'rb').read())
nt, ti, tdi = struct.unpack_from('<3i', m, 180)
for i in range(nt):
    fl, w, h, idx = struct.unpack_from('<4i', m, ti + i * 80 + 64)
    img = crate.resize((w, h), Image.BICUBIC).quantize(colors=256, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
    px = img.tobytes()
    pal = bytes(img.getpalette()[:768]).ljust(768, b'\0')
    assert len(px) == w * h
    m[idx:idx + w * h] = px
    m[idx + w * h:idx + w * h + 768] = pal
    name = m[ti + i * 80:ti + i * 80 + 64].split(b'\0')[0].decode()
    print('skin', i, name, w, h)

# its own name inside the file
m[8:72] = b'h9/cargo_crate.mdl'.ljust(64, b'\0')
import os
os.makedirs(os.path.dirname(OUT), exist_ok=True)
open(OUT, 'wb').write(m)
print('wrote', OUT, len(m))

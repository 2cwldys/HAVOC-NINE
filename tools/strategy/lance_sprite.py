"""HAVOC 9 Strategy: the Orbital Lance's textures (docs/STRATEGY.txt 9), made by arithmetic, for client.dll's h9_stfx.cpp. Writes two
GoldSrc sprites (IDSP v2) into H9XASH/ts/sprites/h9/ unless another folder is given:

  st_lance.spr        texture format 0 (normal), drawn added (kRenderTransAdd) in a colour; four 64 x 64 frames of greys (the
                      palette is grey: the Lance's one red is the draw colour, h9_stfx_calc.h RING_RED and its kin):
                        0 band   bright along the middle, soft to both edges across v (a ring's piece, a shock ring)
                        1 glow   a round soft light (a flash, the embers, a ping's light, the targeting beam's foot)
                        2 beam   a bright core and a wide soft halo across u (a beam seen side on)
                        3 fill   inside a disc, faint in the middle and stronger toward the rim, nothing outside (the ring's floor)
  st_lance_shade.spr  texture format 2 (index alpha), drawn blended (kRenderTransAlpha) in black: one 64 x 64 frame, the band's shape as
                      its alpha (the dark under the ring, so it reads on bright sand)

usage: python tools/strategy/lance_sprite.py [out_dir]
Deterministic, no input files; the frames are plain functions of the pixel. No third-party material.
"""
import math
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
DEFAULT_OUT = os.path.join(HERE, "..", "..", "H9XASH", "ts", "sprites", "h9")
N = 64


def band(u, v):
    d = (v - 0.5) / 0.5
    return max(0.0, 1.0 - d * d) ** 2.2


def glow(u, v):
    d = math.hypot(u - 0.5, v - 0.5) / 0.5
    return max(0.0, 1.0 - d) ** 2


def beam(u, v):
    d = abs(u - 0.5) / 0.5
    return min(1.0, 0.75 * math.exp(-(d / 0.16) ** 2) + 0.35 * max(0.0, 1.0 - d) ** 1.5)


def fill(u, v):
    d = math.hypot(u - 0.5, v - 0.5) / 0.5
    if d >= 1.0:
        return 0.0
    edge = min(1.0, (1.0 - d) / 0.03)   # a soft last pixel or two
    return (0.3 + 0.7 * d ** 3) * edge


def frame(fn):
    out = bytearray()
    for y in range(N):
        for x in range(N):
            out.append(max(0, min(255, round(255 * fn((x + 0.5) / N, (y + 0.5) / N)))))
    return bytes(out)


def sprite(path, tex_format, frames, palette):
    hdr = struct.pack("<4siiifiiifi", b"IDSP", 2, 2, tex_format, N * 0.7071, N, N, len(frames), 0.0, 0)
    data = hdr + struct.pack("<h", 256) + bytes(palette)
    for pixels in frames:
        data += struct.pack("<i", 0) + struct.pack("<iiii", -N // 2, N // 2, N, N) + pixels
    with open(path, "wb") as f:
        f.write(data)
    print("wrote %s (%d frame(s), %d bytes)" % (path, len(frames), len(data)))


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else DEFAULT_OUT
    os.makedirs(out, exist_ok=True)
    greys = []
    for i in range(256):
        greys += [i, i, i]
    sprite(os.path.join(out, "st_lance.spr"), 0, [frame(band), frame(glow), frame(beam), frame(fill)], greys)
    # index alpha: the index is the alpha, the colour is the palette's last entry (black)
    sprite(os.path.join(out, "st_lance_shade.spr"), 2, [frame(band)], [0] * 768)
    return 0


if __name__ == "__main__":
    sys.exit(main())

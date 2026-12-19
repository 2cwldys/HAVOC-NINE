"""HAVOC 9 Strategy: the vehicles' smoke puff, made by arithmetic, for mp.dll's h9_vehicle.cpp (TE_SMOKE: a burning or hit vehicle, a
cannon's muzzle, the helicopter's crash, the artillery's blast) and client.dll's h9_vehicle_view.cpp (the exhausts). Writes one GoldSrc
sprite (IDSP v2) into H9XASH/ts/sprites/h9/ unless another folder is given:

  st_smoke.spr  texture format 2 (index alpha), parallel to the view: eight 64 x 64 frames of one puff billowing out and thinning. The
                index is the alpha, the colour the palette's last entry (white), so the entity's render colour is the smoke's colour:
                the engine's TE_SMOKE draws it blended (kRenderTransAlpha) in a dark grey (20 to 35), the exhausts in their own grey.

Why not TS's sprites/black_smoke1.spr: it is texture format 1 (additive), whose black background is opaque when drawn blended. TE_SMOKE
always draws blended, so every puff of it was a black square on the screen (the first in-game Strategy pictures, 2026-12-19).

usage: python tools/strategy/smoke_sprite.py [out_dir]
Deterministic, no input files; the frames are plain functions of the pixel and the frame. No third-party material.
"""
import math
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
DEFAULT_OUT = os.path.join(HERE, "..", "..", "H9XASH", "ts", "sprites", "h9")
N = 64
FRAMES = 8


def lattice(ix, iy, seed):
    """A fixed pseudo-random value in [0, 1) for a lattice point (integer hash, no library random)."""
    h = (ix * 374761393 + iy * 668265263 + seed * 2246822519) & 0xFFFFFFFF
    h = ((h ^ (h >> 13)) * 1274126177) & 0xFFFFFFFF
    return ((h ^ (h >> 16)) & 0xFFFF) / 65536.0


def value_noise(x, y, seed):
    ix, iy = math.floor(x), math.floor(y)
    fx, fy = x - ix, y - iy
    sx, sy = fx * fx * (3 - 2 * fx), fy * fy * (3 - 2 * fy)
    a = lattice(ix, iy, seed)
    b = lattice(ix + 1, iy, seed)
    c = lattice(ix, iy + 1, seed)
    d = lattice(ix + 1, iy + 1, seed)
    return (a + (b - a) * sx) + ((c + (d - c) * sx) - (a + (b - a) * sx)) * sy


def fbm(x, y, seed):
    total, amp, freq, norm = 0.0, 0.5, 1.0, 0.0
    for octave in range(4):
        total += amp * value_noise(x * freq, y * freq, seed + octave * 17)
        norm += amp
        amp *= 0.5
        freq *= 2.0
    return total / norm


def puff(u, v, k):
    """The alpha (0..1) of frame k (0 young and dense .. FRAMES-1 wide and faint) at (u, v) in [0, 1]."""
    t = k / (FRAMES - 1)
    radius = 0.36 + 0.12 * t                 # it spreads (in half the frame's width)
    density = 1.0 - 0.6 * t                  # and thins
    dx, dy = u - 0.5, v - 0.5
    # the edge wobbles with the noise, so it reads as a billow and not a disc
    ang = math.atan2(dy, dx)
    wobble = 0.08 * (fbm(2.0 + math.cos(ang) * 1.5, 2.0 + math.sin(ang) * 1.5 + t * 0.8, 7) - 0.5)
    d = math.hypot(dx, dy) / max(0.05, radius + wobble)
    if d >= 1.0:
        return 0.0
    body = (1.0 - d * d) ** 1.1               # soft to the rim
    # the inside: lumps that drift outward and up as it ages
    lumps = fbm(u * 2.6 + t * 0.5, v * 2.6 - t * 0.9, 3)
    lumps = 0.75 + 1.1 * (lumps - 0.5)
    return max(0.0, min(1.0, body * density * lumps))


def frame(k):
    out = bytearray()
    for y in range(N):
        for x in range(N):
            out.append(max(0, min(255, round(255 * puff((x + 0.5) / N, (y + 0.5) / N, k)))))
    return bytes(out)


def sprite(path, tex_format, frames, palette):
    # type 2: parallel to the view (SPR_VP_PARALLEL), as the engine's own smoke sprites are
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
    # index alpha: the index is the alpha, the colour is the palette's last entry (white: the render colour tints it)
    sprite(os.path.join(out, "st_smoke.spr"), 2, [frame(k) for k in range(FRAMES)], [255] * 768)
    return 0


if __name__ == "__main__":
    sys.exit(main())

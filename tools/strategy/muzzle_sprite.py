"""HAVOC 9 Strategy: the flash at a vehicle gun's muzzle, made by arithmetic, for client.dll's h9_vehflash.cpp. Writes one GoldSrc sprite
(IDSP v2, texture format 1: additive) into H9XASH/ts/sprites/h9/ unless another folder is given:

  st_muzzle.spr  eight 128 x 128 frames:
    0 to 2  the ball of fire at the muzzle, seen from any side
    3 to 6  a tongue of flame, its root at the left edge, its tip to the right (client.dll lays it along the barrel and out of both sides
            of the muzzle brake)
    7       the glow round it

Why not TS's sprites/muzzle1.spr, which mp.dll showed there before: its frames are a dark brown (a mean of 25 to 48 of 255), and an
additive sprite adds that to what is behind it, which cannot be seen on sand, snow or a bright sky.

usage: python tools/strategy/muzzle_sprite.py [out_dir]
Deterministic, no input files. No third-party material.
"""
import math
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from smoke_sprite import DEFAULT_OUT, fbm  # noqa: E402  the same noise

N = 128


def clamp(x):
    return max(0.0, min(1.0, x))


def smooth(a, b, x):
    t = clamp((x - a) / (b - a))
    return t * t * (3 - 2 * t)


def ball(u, v, k):
    """Heat (0..1) of the fire ball's frame k."""
    dx, dy = (u - 0.5) * 2, (v - 0.5) * 2
    r, a = math.hypot(dx, dy), math.atan2(dy, dx)
    lobes = fbm(3 + math.cos(a) * 1.7, 3 + math.sin(a) * 1.7, 31 + k * 5)
    spikes = max(0.0, math.cos(a * (5 + k) + k * 1.3)) ** 6 * 0.16
    edge = 0.40 + 0.42 * (lobes - 0.35) + spikes
    lumps = fbm(u * 5, v * 5, 71 + k * 3)
    heat = 1.25 * (1 - smooth(0.12, max(0.2, edge), r)) + 0.35 * (lumps - 0.5) * (1 - smooth(0.1, 0.7, r))
    return clamp(heat) * (1 - smooth(0.82, 0.98, r))


def tongue(u, v, k):
    """Heat of a tongue of flame: root at u 0, tip near u 1."""
    y = (v - 0.5) * 2
    y -= 0.16 * (fbm(u * 3.2, 1.5, 11 + k * 7) - 0.5) * u * 2      # it waves toward its tip
    wide = (0.09 + 0.40 * math.sin(math.pi * min(1.0, u * 1.15)) ** 0.9) * (1 - 0.8 * smooth(0.6, 1.0, u)) + 0.02
    wide *= 0.45 + 1.1 * fbm(u * 5, 9.0 if y > 0 else 4.0, 23 + k * 11)   # ragged sides
    d = abs(y) / max(0.02, wide)
    body = (1 - smooth(0.05, 1.0, d)) * (1.25 - 0.8 * u)
    torn = fbm(u * 5 - k, v * 9, 41 + k * 13)
    body *= 1 - 0.95 * smooth(0.15, 0.85, u) * smooth(0.42, 0.60, torn)   # holes toward the tip
    return clamp(body) * smooth(0.0, 0.05, u) * (1 - smooth(0.9, 0.99, u)) * (1 - smooth(0.85, 0.98, abs((v - 0.5) * 2)))


def glow(u, v):
    r = math.hypot((u - 0.5) * 2, (v - 0.5) * 2)
    return 0.62 * max(0.0, 1 - r) ** 2.2


def palette():
    """Black, deep red, orange, yellow, white."""
    stops = [(0.0, (0, 0, 0)), (0.18, (92, 26, 4)), (0.42, (226, 98, 18)), (0.68, (255, 190, 78)), (0.88, (255, 240, 190)), (1.0, (255, 255, 246))]
    out = []
    for i in range(256):
        x = i / 255.0
        for (a, ca), (b, cb) in zip(stops, stops[1:]):
            if x <= b:
                t = (x - a) / (b - a)
                out += [round(p + (q - p) * t) for p, q in zip(ca, cb)]
                break
    return out


def frame(heat):
    return bytes(round(255 * heat((x + 0.5) / N, (y + 0.5) / N)) for y in range(N) for x in range(N))


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else DEFAULT_OUT
    os.makedirs(out, exist_ok=True)
    frames = [frame(lambda u, v, k=k: ball(u, v, k)) for k in range(3)]
    frames += [frame(lambda u, v, k=k: tongue(u, v, k)) for k in range(4)]
    frames.append(frame(glow))
    path = os.path.join(out, "st_muzzle.spr")
    with open(path, "wb") as f:
        f.write(struct.pack("<4siiifiiifi", b"IDSP", 2, 2, 1, N * 0.7071, N, N, len(frames), 0.0, 0) + struct.pack("<h", 256) + bytes(palette()))
        for pixels in frames:
            f.write(struct.pack("<iiiii", 0, -N // 2, N // 2, N, N) + pixels)
    print("wrote %s (%d frames, %d bytes)" % (path, len(frames), os.path.getsize(path)))
    return 0


if __name__ == "__main__":
    sys.exit(main())

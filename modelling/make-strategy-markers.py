"""sprites/h9_st_markers.spr, the Strategy mode's world markers and radar icons: grey pictures, added and coloured by the client
(reTS/cl_dll/h9_strategy_hud.cpp, the frames h9st::ICON_* of h9_strategy_calc.h; docs/STRATEGY.txt 15.2).

  frame 0  a zone's beacon: a chamfered hexagon ring with a bracket each side; the client draws the zone's letter in it
  frame 1  a free resource node: a cut crystal, its facets in two greys
  frame 2  a refinery on a node: a braced tower standing on the crystal
  frame 3  a refinery being built: a scaffold square with its cross braces, dashed
  frame 4  neutral defenders hold the zone: a skull

HAVOC 9's look: hard edges, chamfers and braces, no rounded cartoon shapes. Each picture is drawn by rule at 4 x 4 samples a pixel,
64 pixels square, additive (black adds nothing, so the client's colour is the picture's), the same format as h9_ctxglow.spr
(make-ctxglow-sprite.py). With --png <file> it also writes the five frames side by side as a grey PNG to look at.

    python modelling/make-strategy-markers.py H9XASH/ts/sprites/h9_st_markers.spr [--png <file>]
"""
import math
import struct
import sys
import zlib

N = 64
SS = 4


def clamp01(v):
    return 0.0 if v < 0 else (1.0 if v > 1 else v)


def seg_dist(px, py, ax, ay, bx, by):
    dx, dy = bx - ax, by - ay
    t = clamp01(((px - ax) * dx + (py - ay) * dy) / (dx * dx + dy * dy))
    qx, qy = ax + dx * t - px, ay + dy * t - py
    return math.hypot(qx, qy)


def poly_inside(px, py, pts):
    inside = False
    j = len(pts) - 1
    for i in range(len(pts)):
        xi, yi = pts[i]
        xj, yj = pts[j]
        if (yi > py) != (yj > py) and px < (xj - xi) * (py - yi) / (yj - yi) + xi:
            inside = not inside
        j = i
    return inside


def poly_edge(px, py, pts):
    return min(seg_dist(px, py, *pts[i], *pts[(i + 1) % len(pts)]) for i in range(len(pts)))


def hexagon(r):
    # flat top and bottom, chamfered: the points at the left and right
    return [(r * math.cos(math.radians(a)), r * math.sin(math.radians(a))) for a in (0, 60, 120, 180, 240, 300)]


# Each painter takes u, v in -1..1 (v up) and gives a brightness 0..1.

def zone(u, v):
    hx = hexagon(0.86)
    hi = hexagon(0.66)
    ring = 1.0 if poly_inside(u, v, hx) and not poly_inside(u, v, hi) else 0.0
    # a rail just inside the ring, dimmer
    rail = 0.35 if abs(poly_edge(u, v, hexagon(0.6))) < 0.025 and poly_inside(u, v, hexagon(0.62)) else 0.0
    # brackets outside the left and right points
    br = 0.0
    for s in (-1, 1):
        if seg_dist(u, v, s * 0.93, -0.32, s * 0.93, 0.32) < 0.045 or seg_dist(u, v, s * 0.93, 0.32, s * 0.8, 0.45) < 0.045 \
                or seg_dist(u, v, s * 0.93, -0.32, s * 0.8, -0.45) < 0.045:
            br = 0.9
    # a notch cut in the top and bottom of the ring
    if abs(u) < 0.08 and abs(v) > 0.55:
        ring *= 0.25
    return max(ring, rail, br)


def crystal(u, v, scale=1.0, dy=0.0):
    u, v = u / scale, (v - dy) / scale
    outline = [(0.0, 0.9), (0.62, 0.18), (0.0, -0.9), (-0.62, 0.18)]
    if not poly_inside(u, v, outline):
        return 0.0
    edge = poly_edge(u, v, outline)
    if edge < 0.09:
        return 1.0
    # the facets: the girdle line and the middle line, the upper left face brighter
    if abs(v - 0.18) < 0.035 or (abs(u) < 0.03 and v < 0.18):
        return 0.95
    return 0.62 if (u < 0) == (v > 0.18) else 0.38


def node(u, v):
    return crystal(u, v, 0.95)


def refinery(u, v):
    base = crystal(u, v, 0.42, -0.55)
    # the tower: two legs leaning in, cross braces between them, a platform and a stack on top
    legs = [(-0.5, -0.2, -0.22, 0.62), (0.5, -0.2, 0.22, 0.62)]
    t = 0.0
    for ax, ay, bx, by in legs:
        if seg_dist(u, v, ax, ay, bx, by) < 0.07:
            t = 1.0
    for y0, y1 in ((-0.2, 0.14), (0.14, 0.44)):
        xl0 = -0.5 + (y0 + 0.2) / 0.82 * 0.28
        xl1 = -0.5 + (y1 + 0.2) / 0.82 * 0.28
        if seg_dist(u, v, xl0, y0, -xl1, y1) < 0.04 or seg_dist(u, v, -xl0, y0, xl1, y1) < 0.04:
            t = max(t, 0.75)
    if abs(v - 0.62) < 0.06 and abs(u) < 0.42:
        t = 1.0
    if abs(u - 0.16) < 0.07 and 0.62 < v < 0.9:
        t = 1.0
    if abs(v + 0.2) < 0.05 and abs(u) < 0.62:
        t = 1.0
    return max(t, base)


def frame(u, v):
    sq = [(-0.72, -0.72), (0.72, -0.72), (0.72, 0.72), (-0.72, 0.72)]
    e = poly_edge(u, v, sq)
    t = 1.0 if e < 0.07 and max(abs(u), abs(v)) < 0.8 else 0.0
    # dashed cross braces: a dash every 0.24 along each
    for s in (-1, 1):
        d = seg_dist(u, v, -0.68, -0.68 * s, 0.68, 0.68 * s)
        along = (u + 0.68) / 1.36
        if d < 0.045 and (int(along * 6) % 2 == 0):
            t = max(t, 0.7)
    # a level beam across the middle
    if abs(v) < 0.04 and abs(u) < 0.7:
        t = max(t, 0.55)
    return t


def skull(u, v):
    head = math.hypot(u / 0.72, (v - 0.18) / 0.66) <= 1.0
    jaw = abs(u) < 0.4 and -0.7 < v < -0.2
    if not (head or jaw):
        return 0.0
    # the eyes, the nose and the teeth are holes
    for s in (-1, 1):
        if math.hypot((u - s * 0.28) / 0.2, (v - 0.1) / 0.22) < 1.0:
            return 0.0
    if poly_inside(u, v, [(-0.08, -0.22), (0.08, -0.22), (0.0, -0.05)]):
        return 0.0
    if jaw and v < -0.42 and int((u + 0.4) / 0.16) % 2 == 1:
        return 0.0
    edge_in = head and math.hypot(u / 0.72, (v - 0.18) / 0.66) > 0.86
    return 1.0 if edge_in or (jaw and abs(u) > 0.32) else 0.78


PAINTERS = [zone, node, refinery, frame, skull]


def paint(fn):
    px = bytearray()
    for y in range(N):
        for x in range(N):
            acc = 0.0
            for sy in range(SS):
                for sx in range(SS):
                    u = ((x + (sx + 0.5) / SS) / N) * 2 - 1
                    v = 1 - ((y + (sy + 0.5) / SS) / N) * 2
                    acc += fn(u, v)
            px.append(int(round(255 * clamp01(acc / (SS * SS)))))
    return px


def write_spr(path, frames):
    # version 2, VP_PARALLEL (2), additive (1), bounding radius, size, frames, beam length, sync
    head = b'IDSP' + struct.pack('<iiifiiifi', 2, 2, 1, N * .7071, N, N, len(frames), 0., 1)
    pal = struct.pack('<h', 256) + bytes(v for i in range(256) for v in (i, i, i))
    body = b''.join(struct.pack('<iiiii', 0, -N // 2, N // 2, N, N) + bytes(f) for f in frames)
    with open(path, 'wb') as f:
        f.write(head + pal + body)


def write_png(path, frames):
    w, h = N * len(frames), N
    rows = b''
    for y in range(h):
        rows += b'\x00' + bytes(frames[x // N][y * N + x % N] for x in range(w))
    chunk = lambda t, d: struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d) & 0xffffffff)
    png = b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 0, 0, 0, 0)) + chunk(b'IDAT', zlib.compress(rows, 9)) + chunk(b'IEND', b'')
    with open(path, 'wb') as f:
        f.write(png)


if __name__ == '__main__':
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    frames = [paint(fn) for fn in PAINTERS]
    for i, f in enumerate(frames):
        lit = sum(1 for p in f if p > 0)
        corners = max(f[0], f[N - 1], f[(N - 1) * N], f[N * N - 1])
        print('frame %d: %d of %d pixels lit, corners %d' % (i, lit, N * N, corners))
        if lit < N * N // 20 or corners != 0:
            sys.exit('frame %d is empty or touches its corners' % i)
    write_spr(sys.argv[1], frames)
    if '--png' in sys.argv:
        write_png(sys.argv[sys.argv.index('--png') + 1], frames)
    print('wrote', sys.argv[1])

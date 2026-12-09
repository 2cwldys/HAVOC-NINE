"""The combat shielding's pictures (docs/ARP_SHIELDING.txt), drawn by arithmetic alone:

  sprites/h9_shield_hex.spr      2 frames, 256 x 256, repeats both ways: the edges of the cells, the cells' insides
  sprites/h9_shield_plasma.spr   1 frame, 256 x 256, repeats: the energy that flows over the shell
  sprites/h9_shield_crack.spr    4 frames, 256 x 256, repeats: the fracture lines, each stage longer than the one before
  sprites/h9_shield_shard.spr    4 frames, 128 x 128: a piece of the broken shell (two with three corners, two with four)
  sprites/h9_shield_impact.spr   8 frames, 128 x 128: the burst where a hit lands
  sprites/h9_shield_glow.spr     1 frame, 64 x 64: a soft round light

    python modelling/make-shielding-sprites.py [output folder, default sprites] [--png <folder>]    (needs numpy and Pillow)

They are light from black to white on an additive sprite (IDSP version 2): the client (reTS/cl_dll/h9_shielding.cpp) gives them the shell's
colour. Sizes are powers of two, as a repeating texture needs on the web client.
"""
import math, os, struct, sys
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

args = [a for a in sys.argv[1:]]
PNG = None
if "--png" in args:
    i = args.index("--png")
    PNG = args[i + 1]
    del args[i:i + 2]
OUT = args[0] if args else os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "sprites")
os.makedirs(OUT, exist_ok=True)
if PNG:
    os.makedirs(PNG, exist_ok=True)


def write_spr(name, frames):
    """frames: arrays of 0 to 1, all of one size"""
    tall, wide = frames[0].shape
    pal = b"".join(bytes((i, i, i)) for i in range(256))
    head = b"IDSP" + struct.pack("<iiif", 2, 2, 1, math.hypot(wide / 2, tall / 2)) + struct.pack("<iiifi", wide, tall, len(frames), 0.0, 1)
    body = struct.pack("<h", 256) + pal
    for k, f in enumerate(frames):
        px = (np.clip(f, 0, 1) * 255 + 0.5).astype(np.uint8)
        body += struct.pack("<iiiii", 0, -(wide // 2), tall // 2, wide, tall) + px.tobytes()
        if PNG:
            Image.fromarray(px).save(os.path.join(PNG, "%s_%d.png" % (name, k)))
    with open(os.path.join(OUT, name + ".spr"), "wb") as fh:
        fh.write(head + body)
    print("%-26s %d frames of %d x %d, %d bytes" % (name + ".spr", len(frames), wide, tall, len(head + body)))


def shrink(a, k):
    h, w = a.shape
    return a.reshape(h // k, k, w // k, k).mean(axis=(1, 3))


def blur_wrap(a, sigma):
    """a Gaussian blur that runs over the edges, so that the picture still repeats"""
    h, w = a.shape
    fy = np.fft.fftfreq(h)[:, None]
    fx = np.fft.fftfreq(w)[None, :]
    return np.real(np.fft.ifft2(np.fft.fft2(a) * np.exp(-2 * (math.pi * sigma) ** 2 * (fx * fx + fy * fy))))


def noise(size, cells, rng):
    """smooth noise of 0 to 1 that repeats, `cells` waves across"""
    g = rng.random((cells, cells))
    t = np.arange(size) * cells / size
    i = t.astype(int)
    f = t - i
    f = f * f * f * (f * (f * 6 - 15) + 10)
    j = (i + 1) % cells
    top = g[np.ix_(i, i)] * (1 - f)[None, :] + g[np.ix_(i, j)] * f[None, :]
    low = g[np.ix_(j, i)] * (1 - f)[None, :] + g[np.ix_(j, j)] * f[None, :]
    return top * (1 - f)[:, None] + low * f[:, None]


def fbm(size, first, octaves, rng):
    out = np.zeros((size, size))
    amp, total = 1.0, 0.0
    for o in range(octaves):
        out += amp * noise(size, first << o, rng)
        total += amp
        amp *= 0.5
    return out / total


# ---- the cells: 6 across and 6 rows to a tile (the client's uv gives back the true proportions of a hexagon)
def hexes():
    SS, N = 4, 256
    S = N * SS
    NX, ROWS = 6, 6
    y, x = np.mgrid[0:S, 0:S].astype(float)
    x = (x + 0.5) / S * NX               # cells of width 1
    y = (y + 0.5) / S * ROWS             # rows of height 1
    k = math.sqrt(3) / 2                 # the true distance between two rows
    best = np.full((S, S), 9.0)
    second = np.full((S, S), 9.0)
    ident = np.zeros((S, S), int)
    dx1 = np.zeros((S, S))
    dy1 = np.zeros((S, S))
    row0 = np.floor(y).astype(int)
    for dr in (-1, 0, 1, 2):
        row = row0 + dr
        cy = row + 0.0
        off = np.where(row % 2 == 0, 0.0, 0.5)
        col0 = np.floor(x - off).astype(int)
        for dc in (0, 1):
            col = col0 + dc
            ddx = x - (col + off)
            ddy = (y - cy) * k
            d = np.hypot(ddx, ddy)
            num = (row % ROWS) * NX + (col % NX)
            nearer = d < best
            second = np.where(nearer, best, np.minimum(second, d))
            ident = np.where(nearer, num, ident)
            dx1 = np.where(nearer, ddx, dx1)
            dy1 = np.where(nearer, ddy, dy1)
            best = np.where(nearer, d, best)
    # the distance to the nearest edge, in cell widths (0 on the edge, 0.5 in the middle)
    ang = np.arctan2(dy1, dx1)
    sector = np.round(ang / (math.pi / 3)) * (math.pi / 3)
    edge = 0.5 - best * np.cos(ang - sector)
    corner = np.abs(np.abs(ang - sector) - math.pi / 6)  # 0 toward a corner
    rng = np.random.default_rng(9)
    per = rng.random(NX * ROWS)[ident]
    node = np.exp(-((edge / 0.05) ** 2)) * np.exp(-((corner / 0.10) ** 2))
    line = np.exp(-((edge / 0.016) ** 2))
    soft = np.exp(-edge / 0.055)
    inner = np.exp(-(((edge - 0.10) / 0.010) ** 2)) * (per > 0.45)      # a second, thinner line inside half of them
    edges = 0.78 * line + 0.30 * soft + 0.75 * node + 0.16 * inner
    # the insides: a lit rim that falls off to the middle, fine lines, every cell its own strength
    fine = 0.5 + 0.5 * np.sin((dx1 * 0.5 + dy1 * k) * 2 * math.pi * 11)
    fill = (0.22 + 0.78 * per ** 1.6) * (0.28 + 0.72 * np.exp(-edge / 0.16)) * (0.80 + 0.20 * fine)
    fill *= 1 - np.exp(-((edge / 0.030) ** 2))
    return [np.clip(shrink(edges, SS), 0, 1), np.clip(shrink(fill, SS), 0, 1)]


# ---- the energy: threads of light in folded noise
def plasma():
    N = 256
    rng = np.random.default_rng(41)
    wx = fbm(N, 3, 2, rng) - 0.5
    wy = fbm(N, 3, 2, rng) - 0.5
    base = fbm(N, 4, 5, rng)
    y, x = np.mgrid[0:N, 0:N]

    def fold(a, k):
        xi = (x + wx * k) % N
        yi = (y + wy * k) % N
        x0, y0 = np.floor(xi).astype(int) % N, np.floor(yi).astype(int) % N
        fx, fy = xi - np.floor(xi), yi - np.floor(yi)
        x1, y1 = (x0 + 1) % N, (y0 + 1) % N
        return (a[y0, x0] * (1 - fx) + a[y0, x1] * fx) * (1 - fy) + (a[y1, x0] * (1 - fx) + a[y1, x1] * fx) * fy

    a = fold(base, 110)
    b = fold(fbm(N, 5, 4, rng), 80)
    a = (a - a.min()) / (a.max() - a.min())
    b = (b - b.min()) / (b.max() - b.min())
    c = fold(fbm(N, 6, 3, rng), 60)
    c = (c - c.min()) / (c.max() - c.min())
    threads = np.exp(-np.abs(a - 0.5) / 0.050) * 0.80 + np.exp(-np.abs(b - 0.48) / 0.042) * 0.60 + np.exp(-np.abs(c - 0.55) / 0.036) * 0.45
    cloud = np.clip((a * 0.6 + b * 0.4 - 0.25) * 1.1, 0, 1) ** 1.5
    out = blur_wrap(0.36 * cloud + 0.66 * threads * (0.45 + 0.55 * cloud) + 0.16, 0.8)
    return [np.clip(out, 0, 1)]


# ---- the fracture lines: blows with lines that run out, fork, and are joined by short lines across
def cracks():
    N, SS = 256, 4
    S = N * SS
    rng = np.random.default_rng(1208)
    blows = [(0.30, 0.36, 1.00, 0.0), (0.80, 0.66, 0.86, 0.22), (0.62, 0.14, 0.62, 0.45), (0.12, 0.84, 0.66, 0.52)]
    lines = []  # (points, width at the start, width at the end, when it starts (0 to 1), when it is done)

    def run(px, py, ang, length, width, t0, t1, depth):
        pts = [(px, py)]
        steps = max(3, int(length / 0.018))
        a = ang
        for s in range(steps):
            if rng.random() < 0.30:  # glass: straight, then a sharp turn
                a = ang + rng.choice([-1, 1]) * rng.uniform(0.10, 0.42)
            px += math.cos(a) * length / steps
            py += math.sin(a) * length / steps
            pts.append((px, py))
            if depth < 2 and rng.random() < (0.13 if depth == 0 else 0.07):
                at = (s + 1) / steps
                run(px, py, a + rng.choice([-1, 1]) * rng.uniform(0.40, 0.80), length * (1 - at) * rng.uniform(0.55, 1.0), width * (1 - at * 0.6) * 0.62,
                    t0 + (t1 - t0) * at, min(1.0, t1 + 0.12), depth + 1)
        lines.append((pts, width, width * 0.12, t0, t1))
        return pts

    for bx, by, strength, begin in blows:
        n = int(7 + 3 * strength)
        turn = rng.uniform(0, 6.28)
        arms = []
        for k in range(n):
            ang = turn + (k + rng.uniform(-0.28, 0.28)) * 2 * math.pi / n
            arms.append(run(bx, by, ang, strength * rng.uniform(0.30, 0.54), 1.9 * strength + 0.5, begin, min(1.0, begin + rng.uniform(0.45, 0.75)), 0))
        for ring, share in ((0.035, 0.95), (0.075, 0.85), (0.125, 0.72), (0.19, 0.60), (0.27, 0.45)):
            for k in range(n):
                if rng.random() > share:
                    continue
                a, b = arms[k], arms[(k + 1) % n]
                r = ring * strength * rng.uniform(0.80, 1.25)

                def at(p, r):
                    for q in p:
                        if math.hypot(q[0] - bx, q[1] - by) >= r:
                            return q
                    return p[-1]
                p, q = at(a, r), at(b, r * rng.uniform(0.75, 1.3))
                m = ((p[0] + q[0]) / 2 + rng.normal(0, 0.006), (p[1] + q[1]) / 2 + rng.normal(0, 0.006))
                t = begin + 0.12 + ring * 1.6
                lines.append(([p, m, q], 1.35 * strength, 1.0 * strength, t, t + 0.1))

    out = []
    for stage in (0.30, 0.55, 0.80, 1.06):
        im = Image.new("L", (S, S), 0)
        d = ImageDraw.Draw(im)
        for pts, w0, w1, t0, t1 in lines:
            done = (stage - t0) / max(0.02, t1 - t0)
            if done <= 0:
                continue
            upto = min(1.0, done) * (len(pts) - 1)
            for i in range(len(pts) - 1):
                if i >= upto:
                    break
                f = min(1.0, upto - i)
                a, b = pts[i], (pts[i][0] + (pts[i + 1][0] - pts[i][0]) * f, pts[i][1] + (pts[i + 1][1] - pts[i][1]) * f)
                share = (i + f) / max(upto, 1e-6)
                w = (w0 + (w1 - w0) * share) * SS * 0.55 * (0.75 + 0.35 * stage)
                for ox in (-1, 0, 1):
                    for oy in (-1, 0, 1):
                        p = ((a[0] + ox) * S, (a[1] + oy) * S)
                        q = ((b[0] + ox) * S, (b[1] + oy) * S)
                        if max(p[0], q[0]) < -20 or min(p[0], q[0]) > S + 20 or max(p[1], q[1]) < -20 or min(p[1], q[1]) > S + 20:
                            continue
                        d.line([p, q], fill=255, width=max(1, int(round(w))))
                        r = w / 2
                        if r > 1.5:
                            d.ellipse([q[0] - r, q[1] - r, q[0] + r, q[1] + r], fill=255)
        core = shrink(np.asarray(im, float) / 255, SS)
        halo = blur_wrap(core, 2.0) * 1.1 + blur_wrap(core, 6.0) * 1.2
        out.append(np.clip(core * 1.0 + halo * 0.34, 0, 1))
    return out


# ---- a piece of the shell: the corners at the picture's corners, light along the broken edges, cells within
def shards(hexedge):
    N, SS = 128, 4
    S = N * SS
    y, x = (np.mgrid[0:S, 0:S] + 0.5) / S
    tile = np.tile(hexedge, (2, 2))
    ys = (np.arange(S) * 220 // S) % 512
    out = []
    for k in range(4):
        grid = tile[np.ix_((ys + 37 * k) % 512, (ys + 61 * k) % 512)]
        if k < 2:  # corners (0,0) (1,0) (0,1)
            e = np.minimum(np.minimum(x, y), (1 - x - y) / math.sqrt(2))
        else:
            e = np.minimum(np.minimum(x, y), np.minimum(1 - x, 1 - y))
        inside = e > 0
        sheen = np.clip(1 - np.abs((x * 0.8 + y * 0.6) - (0.35 + 0.17 * k)) / 0.16, 0, 1) ** 2
        line = np.exp(-(((e - 0.012) / 0.011) ** 2)) * 0.95 + np.exp(-np.clip(e, 0, 9) / 0.075) * 0.34
        a = np.where(inside, line + 0.10 + 0.30 * grid + 0.26 * sheen, 0)
        out.append(np.clip(shrink(a, SS), 0, 1))
    return out


# ---- where a hit lands: a hot middle, rays, a broken ring that runs out over the cells
def impacts():
    N, SS, F = 128, 3, 8
    S = N * SS
    y, x = (np.mgrid[0:S, 0:S] + 0.5) / S * 2 - 1
    r = np.hypot(x, y)
    a = np.arctan2(y, x)
    rng = np.random.default_rng(77)
    count = 15
    rays = [(rng.uniform(-math.pi, math.pi), rng.uniform(0.35, 0.95), rng.uniform(0.018, 0.05), rng.uniform(0.6, 1)) for _ in range(count)]
    wob = sum(rng.uniform(0.2, 1) * np.sin(a * n + rng.uniform(0, 6.28)) for n in (3, 5, 8, 13)) / 4
    gaps = sum(np.sin(a * n + rng.uniform(0, 6.28)) for n in (4, 7, 11, 17)) / 4
    out = []
    for f in range(F):
        t = f / (F - 1)
        fade = (1 - t) ** 1.3
        core = np.exp(-((r / (0.10 + 0.10 * t)) ** 2)) * max(0.0, 1 - t * 1.7)
        bloom = np.exp(-((r / (0.34 + 0.16 * t)) ** 2)) * 0.45 * max(0.0, 1 - t * 1.25)
        R = 0.14 + 0.74 * (1 - (1 - t) ** 2)
        rr = r + wob * 0.035
        ring = np.exp(-(((rr - R) / (0.030 + 0.025 * t)) ** 2)) * (0.55 + 0.45 * np.clip(gaps * 2.4 + 0.5, 0, 1)) * fade
        ring2 = np.exp(-(((rr - R * 0.66) / 0.022) ** 2)) * 0.45 * np.clip(0.4 - gaps * 2.0, 0, 1) * fade
        ray = np.zeros_like(r)
        for ang, length, wide, strong in rays:
            off = np.abs((a - ang + math.pi) % (2 * math.pi) - math.pi)
            head = length * (0.35 + 0.65 * min(1, t * 2.2))
            tail = length * max(0.0, t * 1.5 - 0.25)
            body = np.clip((head - r) / 0.10, 0, 1) * np.clip((r - tail) / 0.08, 0, 1)
            ray = np.maximum(ray, np.exp(-((off * np.maximum(r, 0.05) / (wide * (1.05 - 0.8 * np.clip(r / length, 0, 1)) * 0.55 + 0.004)) ** 2)) * body * strong)
        pic = core * 1.2 + bloom + ring * 0.9 + ring2 + ray * fade * 0.95
        pic *= np.clip((1 - r) / 0.12, 0, 1)
        out.append(np.clip(shrink(pic, SS), 0, 1))
    return out


def glow():
    y, x = (np.mgrid[0:64, 0:64] + 0.5) / 32 - 1
    r = np.hypot(x, y)
    return [np.clip(np.exp(-((r / 0.16) ** 2)) * 0.75 + 0.42 * np.exp(-((r / 0.42) ** 2)), 0, 1) * np.clip((1 - r) / 0.25, 0, 1)]


if __name__ == "__main__":
    H = hexes()
    write_spr("h9_shield_hex", H)
    write_spr("h9_shield_plasma", plasma())
    write_spr("h9_shield_crack", cracks())
    write_spr("h9_shield_shard", shards(H[0]))
    write_spr("h9_shield_impact", impacts())
    write_spr("h9_shield_glow", glow())

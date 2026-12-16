#!/usr/bin/env python3
"""The gore's pictures and sounds (cl_dll/h9_gore_draw.cpp), made from numbers: no file of any game or person is read.

  python h9_gore_art.py <the game's folder, e.g. H9XASH/ts>

writes gfx/h9gore/*.tga and sound/h9gore/*.wav there. The same output every time (fixed seeds). Needs numpy.

Pictures of blood are light and shade only (grey) with their shape in the alpha: the game gives them the victim's colour. The wounds,
the meat, the bone and the metal have their own colours and no alpha.
"""
import os
import struct
import sys

import numpy as np

# ---- helpers -------------------------------------------------------------------------------------------------------------------------


def grid(w, h):
    y, x = np.mgrid[0:h, 0:w]
    return (x + 0.5) / w, (y + 0.5) / h


def smooth(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def noise(rng, w, h, cells_x, cells_y=None):
    """Smooth value noise, 0..1, that tiles."""
    cells_y = cells_y or cells_x
    g = rng.random((cells_y, cells_x))
    x, y = grid(w, h)
    x, y = x * cells_x, y * cells_y
    xi, yi = np.floor(x).astype(int), np.floor(y).astype(int)
    fx, fy = x - xi, y - yi
    fx, fy = fx * fx * (3 - 2 * fx), fy * fy * (3 - 2 * fy)
    a = g[yi % cells_y, xi % cells_x]
    b = g[yi % cells_y, (xi + 1) % cells_x]
    c = g[(yi + 1) % cells_y, xi % cells_x]
    d = g[(yi + 1) % cells_y, (xi + 1) % cells_x]
    return (a * (1 - fx) + b * fx) * (1 - fy) + (c * (1 - fx) + d * fx) * fy


def fbm(rng, w, h, cells, octaves=4, cells_y=None):
    out, amp, total = np.zeros((h, w)), 1.0, 0.0
    cy = cells_y or cells
    for _ in range(octaves):
        out += noise(rng, w, h, cells, cy) * amp
        total += amp
        amp *= 0.5
        cells, cy = cells * 2, cy * 2
    return out / total


def shade(height, strength, shine=0.5, power=24):
    """A wet surface's light from the upper left: 0..1, with highlights."""
    gy, gx = np.gradient(height * strength)
    n = np.dstack([-gx, -gy, np.ones_like(gx)])
    n /= np.linalg.norm(n, axis=2, keepdims=True)
    light = np.array([-0.5, -0.6, 0.62])
    light /= np.linalg.norm(light)
    half = light + np.array([0, 0, 1.0])
    half /= np.linalg.norm(half)
    diffuse = np.clip(n @ light, 0, 1)
    spec = np.clip(n @ half, 0, 1) ** power
    return diffuse, spec * shine


def save(folder, name, rgb, alpha=None):
    h, w = rgb.shape[:2]
    if rgb.ndim == 2:
        rgb = np.dstack([rgb] * 3)
    a = np.ones((h, w)) if alpha is None else alpha
    out = np.dstack([rgb[:, :, 2], rgb[:, :, 1], rgb[:, :, 0], a])
    out = (np.clip(out, 0, 1) * 255 + 0.5).astype(np.uint8)
    with open(os.path.join(folder, name + ".tga"), "wb") as f:
        f.write(struct.pack("<BBBHHBHHHHBB", 0, 0, 2, 0, 0, 0, 0, 0, w, h, 32, 0x28))  # 32 bits, from the top
        f.write(out.tobytes())


def colour(t, *stops):
    """t 0..1 through the colours given."""
    t = np.clip(t, 0, 1) * (len(stops) - 1)
    i = np.minimum(t.astype(int), len(stops) - 2)
    f = (t - i)[..., None]
    c = np.array(stops, dtype=float)
    return c[i] * (1 - f) + c[i + 1] * f


# ---- blood ---------------------------------------------------------------------------------------------------------------------------


def wet(field, edge=0.06, strength=14.0, shine=0.55, body=0.62):
    """A pool of liquid from a field that is 1 at its edge's threshold: its light, its alpha and its shine."""
    alpha = smooth(1.0 - edge, 1.0 + edge, field)
    height = np.sqrt(np.clip(smooth(0.9, 2.6, field), 0, 1))
    diffuse, spec = shade(height, strength, shine)
    rim = smooth(0.95, 1.25, field)
    light = body * (0.45 + 0.55 * rim) * (0.55 + 0.6 * diffuse)
    return light, alpha, np.clip(spec, 0, 1)


def balls(w, h, items):
    """The field of round drops (x, y, radius, stretch along the angle, angle), x y r in pixels."""
    y, x = np.mgrid[0:h, 0:w].astype(float)
    f = np.zeros((h, w))
    for bx, by, r, s, a in items:
        dx, dy = x - bx, y - by
        u, v = dx * np.cos(a) + dy * np.sin(a), -dx * np.sin(a) + dy * np.cos(a)
        f += r * r / ((u / s) ** 2 + (v * s ** 0.5) ** 2 + 1e-3)
    return f


def splat(seed, size=256):
    rng = np.random.default_rng(seed)
    c, items = size / 2, []
    for _ in range(8):
        a, d = rng.uniform(0, 2 * np.pi), rng.uniform(size * 0.02, size * 0.13)
        items.append((c + np.cos(a) * d, c + np.sin(a) * d, rng.uniform(size * 0.018, size * 0.044), 1, 0))
    for _ in range(13):  # fingers, and the drops they threw
        a, reach = rng.uniform(0, 2 * np.pi), rng.uniform(0.18, 0.43) * size
        for k in range(5):
            d = size * 0.1 + (reach - size * 0.1) * k / 4
            items.append((c + np.cos(a) * d, c + np.sin(a) * d, size * (0.015 - 0.0026 * k), 1.7, a))
        items.append((c + np.cos(a) * reach * 1.07, c + np.sin(a) * reach * 1.07, size * rng.uniform(0.012, 0.024), 1.2, a))
    for _ in range(70):
        a, d = rng.uniform(0, 2 * np.pi), size * rng.uniform(0.14, 0.48)
        items.append((c + np.cos(a) * d, c + np.sin(a) * d, size * rng.uniform(0.0025, 0.009), rng.uniform(1, 1.7), a))
    f = balls(size, size, items) * (0.86 + 0.28 * fbm(rng, size, size, 9, 3))
    light, alpha, shine = wet(f)
    x, y = grid(size, size)
    return light, alpha * smooth(0.5, 0.46, np.hypot(x - 0.5, y - 0.5)), shine


def spray(seed, w=128, h=256):
    """Thrown one way: thick drops at the bottom, long thin ones towards the top."""
    rng = np.random.default_rng(seed)
    items = []
    for _ in range(150):
        t = rng.random() ** 1.4
        half = w * (0.10 + 0.34 * t)
        px = w / 2 + rng.normal(0, 0.42) * half
        if abs(px - w / 2) > w * 0.46:
            continue
        a = -np.pi / 2 + (px - w / 2) / w * 0.9
        items.append((px, h * (0.93 - 0.87 * t), w * rng.uniform(0.004, 0.017) * (1.2 - 0.6 * t), rng.uniform(1.5, 3.6), a))
    f = balls(w, h, items) * (0.88 + 0.24 * fbm(rng, w, h, 8, 3, 16))
    return wet(f, strength=10.0)


def stream(seed, w=64, h=256):
    """Run down a wall: the thin track above, the heavy drop at the bottom."""
    rng = np.random.default_rng(seed)
    x, y = grid(w, h)
    path = 0.5 + 0.16 * (fbm(rng, 8, h, 1, 3, 5)[:, :1] - 0.5) * smooth(0.0, 0.2, y[:, :1]) * 2
    width = 0.055 + 0.03 * fbm(rng, 8, h, 1, 3, 9)[:, :1] + 0.03 * smooth(0.6, 0.95, y[:, :1])
    d = np.abs(x - path) / width
    f = 1.45 / (d ** 2 + 0.42)
    end = float(path[int(h * 0.945), 0]) * w
    f += balls(w, h, [(end, h * 0.945, w * 0.115, 1.25, np.pi / 2), (end, h * 0.91, w * 0.085, 1.4, np.pi / 2)])
    f *= np.where(y > 0.945, smooth(1.0, 0.955, y) * 1.15 + 0.1, 1.0)
    f *= 0.9 + 0.2 * fbm(rng, w, h, 6, 3, 24)
    light, alpha, shine = wet(f, edge=0.12, strength=7.0)
    return light, alpha * smooth(0.995, 0.975, y), shine


def pool(seed, size=256):
    rng = np.random.default_rng(seed)
    x, y = grid(size, size)
    dx, dy = x - 0.5, y - 0.5
    a = np.arctan2(dy, dx)
    r = np.hypot(dx, dy)
    edge = 0.37 + sum(rng.uniform(0.004, 0.026) * np.sin(k * a + rng.uniform(0, 6.28)) for k in range(2, 10))
    edge = edge + 0.05 * (fbm(rng, size, size, 8, 4) - 0.5)
    inside = (edge - r) * size
    alpha = smooth(-1.2, 1.6, inside)
    # the liquid stands up at its edge and is level inside, with slow waves; it is darker where it is deep
    height = 1 - np.exp(-np.clip(inside, 0, None) / 5.0)
    height = height + 0.16 * fbm(rng, size, size, 4, 3)
    diffuse, spec = shade(height, 9.0, 0.6, 40)
    deep = smooth(0, 46, inside)
    light = (0.74 - 0.30 * deep) * (0.5 + 0.62 * diffuse)
    # the room in it: pale streaks where it is level
    sky = smooth(0.56, 0.66, fbm(rng, size, size, 2, 4, 7)) * smooth(6, 20, inside) * 0.34
    drops = [(size * (0.5 + np.cos(t) * q), size * (0.5 + np.sin(t) * q), size * rng.uniform(0.004, 0.012), 1, 0)
             for t, q in zip(rng.uniform(0, 6.28, 22), rng.uniform(0.40, 0.48, 22))]
    dl, da, ds = wet(balls(size, size, drops))
    main = alpha > da
    return np.where(main, light, dl), np.maximum(alpha, da) * smooth(0.5, 0.485, r), np.where(main, np.clip(spec * 0.9 + sky, 0, 1), ds)


def foot(seed, w=64, h=128):
    """A boot's sole, toes up, the right foot (the left is drawn mirrored): a print of a bloody boot, its tread in the blood."""
    rng = np.random.default_rng(seed)
    x, y = grid(w, h)
    # the ball of the foot and the toes, a narrow waist, the heel
    fore = ((x - 0.52) / 0.40) ** 2 + ((y - 0.30) / 0.27) ** 2
    heel = ((x - 0.47) / 0.33) ** 2 + ((y - 0.80) / 0.16) ** 2
    waist = np.where((y > 0.45) & (y < 0.72), ((x - 0.47) / (0.25 + 0.06 * np.cos((y - 0.58) * 9))) ** 2, 9.0)
    shape = np.minimum(np.minimum(fore, heel), waist)
    edge = 1.0 + 0.12 * (fbm(rng, w, h, 6, 3) - 0.5)
    sole = smooth(edge + 0.06, edge - 0.10, shape)
    # the tread: lugs across the sole, a gap round the heel; the blood fills them less where it is thin
    lugs = smooth(0.22, 0.70, np.abs(np.sin(y * np.pi * 8.0 + np.sin(x * 9.0) * 0.6)))
    lugs = np.where((y > 0.66) & (y < 0.70), 0.15, lugs)
    blot = fbm(rng, w, h, 5, 4)
    alpha = sole * np.clip((0.45 + 0.75 * blot) * (0.62 + 0.38 * lugs), 0, 1)
    height = sole * (0.6 + 0.4 * lugs)
    diffuse, spec = shade(height, 4.0, 0.4, 24)
    light = (0.44 + 0.16 * blot) * (0.62 + 0.45 * diffuse)
    return light, np.clip(alpha, 0, 1)


def drop(size=32):
    x, y = grid(size, size)
    r = np.hypot(x - 0.5, y - 0.5) / 0.42
    light = 0.5 + 0.35 * np.clip(1 - np.hypot(x - 0.38, y - 0.36) / 0.4, 0, 1) + 0.9 * np.clip(1 - np.hypot(x - 0.37, y - 0.35) / 0.10, 0, 1)
    return light, smooth(1.0, 0.75, r)


def mist(seed, size=64):
    rng = np.random.default_rng(seed)
    x, y = grid(size, size)
    r = np.hypot(x - 0.5, y - 0.5) * 2
    n = fbm(rng, size, size, 5, 4)
    return 0.62 + 0.3 * n, np.clip(smooth(1.0, 0.1, r + (n - 0.5) * 0.9), 0, 1) * 0.55


# ---- wounds --------------------------------------------------------------------------------------------------------------------------


def cells(rng, size, count, bend=0.0):
    """Cells round points, their edges bent: the distance to the nearest edge (0 at it), and a number for each cell."""
    pts = rng.random((count, 2))
    tone = rng.random(count)
    x, y = grid(size, size)
    x = x + bend * (fbm(rng, size, size, 9, 3) - 0.5)
    y = y + bend * (fbm(rng, size, size, 9, 3) - 0.5)
    best = np.full((size, size), 9.0)
    second = best.copy()
    who = np.zeros((size, size), int)
    for i, (px, py) in enumerate(pts):
        d = np.hypot(x - px, y - py)
        closer = d < best
        second = np.where(closer, best, np.minimum(second, d))
        who = np.where(closer, i, who)
        best = np.where(closer, d, best)
    return second - best, tone[who]


RED = dict(skin=(0.30, 0.05, 0.04), fat=(0.80, 0.55, 0.33), dark=(0.16, 0.004, 0.008), mid=(0.50, 0.03, 0.03), light=(0.78, 0.17, 0.13), marrow=(0.50, 0.10, 0.07))
GREEN = dict(skin=(0.06, 0.16, 0.04), fat=(0.50, 0.66, 0.34), dark=(0.02, 0.10, 0.015), mid=(0.10, 0.36, 0.05), light=(0.32, 0.64, 0.18), marrow=(0.20, 0.42, 0.11))
YELLOW = dict(skin=(0.27, 0.19, 0.04), fat=(0.84, 0.76, 0.45), dark=(0.20, 0.12, 0.01), mid=(0.55, 0.40, 0.04), light=(0.86, 0.70, 0.18), marrow=(0.58, 0.42, 0.11))
DRY = dict(skin=(0.24, 0.20, 0.15), fat=(0.55, 0.48, 0.36), dark=(0.10, 0.08, 0.06), mid=(0.33, 0.27, 0.20), light=(0.56, 0.48, 0.37), marrow=(0.30, 0.22, 0.15))


def wound(seed, p, burst, size=128):
    rng = np.random.default_rng(seed)
    x, y = grid(size, size)
    dx, dy = x - 0.5, y - 0.5
    r = np.hypot(dx, dy) * 2
    a = np.arctan2(dy, dx)
    warp = fbm(rng, size, size, 7, 4) - 0.5
    rr = r + warp * 0.16
    edge, tone = cells(rng, size, 70, 0.24)
    fibre = fbm(rng, size, size, 30, 3)
    bundle = 0.45 + 0.55 * smooth(0.0, 0.03, edge)
    clot = smooth(0.50, 0.72, fbm(rng, size, size, 5, 4))
    t = 0.16 + 0.40 * tone * bundle + 0.55 * (fibre - 0.5) + 0.14 * bundle - 0.22 * clot
    if burst:  # torn outwards: streaks from the middle, and a hole
        ray = np.array([noise(rng, 256, 1, 40)[0]]).ravel()
        streak = ray[((a / (2 * np.pi) + 0.5) * 255).astype(int) % 256]
        t = t * 0.55 + 0.5 * streak * smooth(0.2, 0.8, rr)
    rgb = colour(t, p["dark"], p["mid"], p["light"])
    fat = smooth(0.80, 0.86, rr) * smooth(0.97, 0.92, rr) * (0.45 + 0.55 * (fbm(rng, size, size, 16, 2) > 0.46))
    rgb = rgb * (1 - fat[..., None] * (0.45 if burst else 0.85)) + np.array(p["fat"]) * fat[..., None] * (0.45 if burst else 0.85)
    skin = smooth(0.93, 0.99, rr)[..., None]
    rgb = rgb * (1 - skin) + np.array(p["skin"]) * skin
    if burst:
        rgb *= (0.25 + 0.75 * smooth(0.10, 0.55, rr))[..., None]
    else:  # vessels, and the marrow's ring round the bone
        for _ in range(6):
            ang, d, q = rng.uniform(0, 6.28), rng.uniform(0.42, 0.72), rng.uniform(0.035, 0.06)
            v = np.hypot(dx * 2 - np.cos(ang) * d, dy * 2 - np.sin(ang) * d) / q
            rgb = np.where((v < 1.5)[..., None], np.array(p["light"]) * 0.8, rgb)
            rgb = np.where((v < 0.9)[..., None], np.array(p["dark"]) * 0.6, rgb)
        ring = smooth(0.34, 0.28, rr)[..., None]
        rgb = rgb * (1 - ring) + np.array(p["marrow"]) * 0.6 * ring
    diffuse, spec = shade(bundle * 0.35 + fibre * 0.7 + clot * 0.8 - 0.5 * fat, 4.0, 0.0 if p is DRY else 0.42, 22)
    return rgb * (0.5 + 0.75 * diffuse)[..., None] + spec[..., None] * 0.8


def metal_wound(seed, burst, size=128):
    """A machine's: the hull's edge, a dark inside, cut cables and rods."""
    rng = np.random.default_rng(seed)
    x, y = grid(size, size)
    dx, dy = (x - 0.5) * 2, (y - 0.5) * 2
    r = np.hypot(dx, dy)
    n = fbm(rng, size, size, 18, 3)
    rgb = colour(0.25 + 0.5 * n, (0.03, 0.03, 0.035), (0.09, 0.09, 0.10), (0.16, 0.16, 0.17))
    coats = [(0.55, 0.08, 0.06), (0.10, 0.22, 0.48), (0.62, 0.52, 0.10), (0.07, 0.07, 0.07), (0.12, 0.38, 0.16), (0.45, 0.45, 0.47)]
    for k in range(34):
        ang, d, q = rng.uniform(0, 6.28), 0.30 + 0.48 * rng.random() ** 0.8, rng.uniform(0.04, 0.095)
        cx, cy = np.cos(ang) * d, np.sin(ang) * d
        v = np.hypot(dx - cx, dy - cy) / q
        lit = np.clip(1.0 - 0.5 * ((dx - cx) + (dy - cy)) / q, 0.35, 1.6)[..., None]
        rgb = np.where((v < 1.18)[..., None], np.array((0.015, 0.015, 0.018)), rgb)
        rgb = np.where((v < 1.0)[..., None], np.array(coats[k % len(coats)]) * lit, rgb)
        strands = 0.55 + 0.45 * np.sin(dx * 190) * np.sin(dy * 190)
        rgb = np.where((v < 0.62)[..., None], np.array((0.80, 0.46, 0.20)) * strands[..., None], rgb)
    if burst:
        rgb *= (0.2 + 0.8 * smooth(0.1, 0.7, r + 0.4 * (n - 0.5)))[..., None]
    jag = r + 0.10 * (fbm(rng, size, size, 12, 2) - 0.5)
    hull = smooth(0.84, 0.87, jag)[..., None]
    steel = 0.34 + 0.30 * noise(rng, size, size, 3, 64) + 0.12 * n
    soot = smooth(1.02, 0.86, jag) * 0.55
    rgb = rgb * (1 - hull) + (np.dstack([steel, steel, steel * 1.05]) * (1 - soot)[..., None]) * hull
    oil = smooth(0.55, 0.7, fbm(rng, size, size, 5, 3))[..., None] * 0.75
    return rgb * (1 - oil) + np.array((0.02, 0.018, 0.015)) * oil


def meat(seed, p, size=64):
    rng = np.random.default_rng(seed)
    fibre = fbm(rng, size, size, 4, 4, 18)
    lump = fbm(rng, size, size, 4, 3)
    rgb = colour(0.15 + 0.75 * fibre * (0.6 + 0.6 * lump), p["dark"], p["mid"], p["light"])
    fat = smooth(0.62, 0.72, fbm(rng, size, size, 5, 3))[..., None] * 0.7
    rgb = rgb * (1 - fat) + np.array(p["fat"]) * 0.8 * fat
    diffuse, spec = shade(fibre + lump, 5.0, 0.0 if p is DRY else 0.4, 16)
    return rgb * (0.55 + 0.6 * diffuse)[..., None] + spec[..., None] * 0.7


def metal(seed, size=64):
    rng = np.random.default_rng(seed)
    brush = 0.30 + 0.22 * noise(rng, size, size, 2, 48) + 0.16 * fbm(rng, size, size, 8, 3)
    burn = smooth(0.45, 0.7, fbm(rng, size, size, 4, 3)) * 0.75
    scratch = (noise(rng, size, size, 3, 60) > 0.86) * 0.2
    v = brush * (1 - burn) + scratch
    return np.dstack([v, v * 0.99, v * 1.02])


def bone(seed, size=64):
    """Along v: the shaft stained by blood at its foot, then broken, then the marrow."""
    rng = np.random.default_rng(seed)
    x, y = grid(size, size)
    n = fbm(rng, size, size, 8, 4)
    rgb = colour(0.4 + 0.6 * n, (0.55, 0.45, 0.31), (0.80, 0.73, 0.58), (0.93, 0.89, 0.78))
    stain = (smooth(0.42, 0.0, y + 0.3 * (n - 0.5)) * 0.85)[..., None]
    rgb = rgb * (1 - stain) + np.array((0.36, 0.03, 0.02)) * stain
    marrow = smooth(0.66, 0.78, y + 0.16 * (n - 0.5))[..., None]
    core = colour(n, (0.22, 0.03, 0.02), (0.48, 0.12, 0.08))
    return rgb * (1 - marrow) + core * marrow


def hole(seed, size=64):
    """A bullet's hole in a skin or a suit: grey with alpha, as the blood's pictures."""
    rng = np.random.default_rng(seed)
    x, y = grid(size, size)
    r = np.hypot(x - 0.5, y - 0.5) * 2 + (fbm(rng, size, size, 7, 4) - 0.5) * 0.5
    soak = smooth(0.95, 0.25, r)
    pit = smooth(0.26, 0.14, r)
    lip = smooth(0.40, 0.30, r) * (1 - pit)
    light = 0.42 * (1 - pit) + 0.03 * pit + 0.5 * lip * fbm(rng, size, size, 12, 2)
    return light, np.clip(soak * (0.55 + 0.75 * fbm(rng, size, size, 8, 3)) + pit + lip * 0.6, 0, 1) * smooth(1.0, 0.85, np.hypot(x - 0.5, y - 0.5) * 2)


def slash(seed, w=128, h=64):
    rng = np.random.default_rng(seed)
    x, y = grid(w, h)
    bend = 0.5 + 0.05 * np.sin(x * 3.1) + 0.06 * (fbm(rng, w, h, 8, 3) - 0.5)
    open_ = 0.11 * np.sin(np.clip(x, 0, 1) * np.pi) ** 0.7
    d = np.abs(y - bend)
    pit = smooth(1.0, 0.5, d / (open_ + 1e-3))
    lip = smooth(1.9, 1.0, d / (open_ + 1e-3)) * (1 - pit)
    soak = smooth(4.2, 1.0, d / (open_ + 1e-3) + 1.6 * (fbm(rng, w, h, 10, 3, 5) - 0.5))
    light = 0.16 * pit + 0.75 * lip + 0.46 * (1 - pit) * (1 - lip)
    return light, np.clip(pit + lip + 0.75 * soak, 0, 1) * smooth(0.0, 0.08, x) * smooth(1.0, 0.92, x) * smooth(0.0, 0.1, y) * smooth(1.0, 0.9, y)


def liquid(folder, name, light, alpha, shine):
    """What is tinted with the blood, and the light of the place on its wet surface, a picture of its own."""
    save(folder, name, light, alpha)
    save(folder, name + "_shine", np.ones_like(shine), shine * alpha)


def pictures(folder):
    for i in range(4):
        liquid(folder, "splat%d" % (i + 1), *splat(100 + i))
    for i in range(2):
        liquid(folder, "spray%d" % (i + 1), *spray(200 + i))
    for i in range(3):
        liquid(folder, "stream%d" % (i + 1), *stream(300 + i))
    for i in range(2):
        liquid(folder, "pool%d" % (i + 1), *pool(400 + i))
    save(folder, "drop", *drop())
    save(folder, "foot", *foot(800))
    save(folder, "mist", *mist(500))
    save(folder, "hole", *hole(600))
    save(folder, "slash", *slash(601))
    for name, p in (("red", RED), ("green", GREEN), ("dry", DRY), ("yellow", YELLOW)):
        save(folder, "wound_" + name, wound(700, p, False))
        save(folder, "burst_" + name, wound(701, p, True))
        save(folder, "meat_" + name, meat(702, p))
    save(folder, "wound_metal", metal_wound(710, False))
    save(folder, "burst_metal", metal_wound(711, True))
    save(folder, "meat_metal", metal(712))
    save(folder, "bone", bone(720))


# ---- sounds --------------------------------------------------------------------------------------------------------------------------

RATE = 22050


def band(rng, n, lo, hi):
    """Noise between two frequencies."""
    f = np.fft.rfft(rng.normal(0, 1, n))
    q = np.fft.rfftfreq(n, 1 / RATE)
    f *= smooth(lo * 0.7, lo, q) * smooth(hi * 1.5, hi, q)
    s = np.fft.irfft(f, n)
    return s / (np.abs(s).max() + 1e-9)


def decay(n, attack, fall):
    t = np.arange(n) / RATE
    return np.clip(t / max(attack, 1e-4), 0, 1) * np.exp(-np.clip(t - attack, 0, None) / fall)


def squelch(rng, n, lo, hi, rate):
    """Wet: many little bubbles that close, their pitch rising."""
    out = np.zeros(n)
    t0 = 0.0
    while t0 < n / RATE - 0.02:
        i = int(t0 * RATE)
        m = min(int(rng.uniform(0.008, 0.035) * RATE), n - i)
        t = np.arange(m) / RATE
        f0 = rng.uniform(lo, hi)
        out[i:i + m] += np.sin(2 * np.pi * (f0 * t + f0 * rng.uniform(4, 14) * t * t)) * np.sin(np.pi * np.arange(m) / m) ** 2 * rng.uniform(0.3, 1.0)
        t0 += rng.exponential(1.0 / rate)
    return out / (np.abs(out).max() + 1e-9)


def thud(n, f0, f1, fall):
    t = np.arange(n) / RATE
    f = f1 + (f0 - f1) * np.exp(-t / 0.03)
    return np.sin(2 * np.pi * np.cumsum(f) / RATE) * np.exp(-t / fall)


def ring(rng, n, base, count, fall):
    t = np.arange(n) / RATE
    out = np.zeros(n)
    for k in range(count):
        f = base * (1 + k * rng.uniform(0.35, 0.75)) * rng.uniform(0.95, 1.05)
        if f < RATE * 0.45:
            out += np.sin(2 * np.pi * f * t + rng.uniform(0, 6)) * np.exp(-t / (fall * rng.uniform(0.4, 1.0))) / (1 + 0.5 * k)
    return out / (np.abs(out).max() + 1e-9)


def wav(folder, name, s, level=0.85):
    s = s / (np.abs(s).max() + 1e-9) * level
    fade = min(len(s), int(0.012 * RATE))
    s[-fade:] *= np.linspace(1, 0, fade)
    d = (s * 32767).astype("<i2").tobytes()
    with open(os.path.join(folder, name + ".wav"), "wb") as f:
        f.write(b"RIFF" + struct.pack("<I", 36 + len(d)) + b"WAVEfmt " + struct.pack("<IHHIIHH", 16, 1, 1, RATE, RATE * 2, 2, 16) + b"data" + struct.pack("<I", len(d)) + d)


def sounds(folder):
    for i in range(3):
        rng = np.random.default_rng(1000 + i)
        n = int(0.42 * RATE)
        # a blade through: the hiss of the cut, the bone's crack, the wet after it
        s = band(rng, n, 1800, 7000) * decay(n, 0.012, 0.05) * 0.8 + band(rng, n, 250, 1400) * decay(n, 0.02, 0.09)
        at = int(0.045 * RATE)
        crack = np.zeros(n)
        for _ in range(4):
            j = at + int(rng.uniform(0, 0.025) * RATE)
            crack[j:] += band(rng, n, 900, 5200)[: n - j] * decay(n - j, 0.0005, 0.007) * rng.uniform(0.6, 1.2)
        wav(folder, "cut%d" % (i + 1), s * 0.8 + crack + squelch(rng, n, 180, 700, 60) * decay(n, 0.07, 0.13) * 0.8)
    for i in range(2):
        rng = np.random.default_rng(1100 + i)
        n = int(0.8 * RATE)
        # a head: the crack, the burst, then it rains
        s = band(rng, n, 700, 6500) * decay(n, 0.0006, 0.018) * 1.3 + thud(n, 210, 62, 0.10) * 1.1 + band(rng, n, 150, 1700) * decay(n, 0.004, 0.10)
        wav(folder, "burst%d" % (i + 1), s + squelch(rng, n, 170, 950, 120) * decay(n, 0.05, 0.22) * 1.0 + band(rng, n, 2200, 6500) * decay(n, 0.10, 0.17) * 0.18, 0.95)
    for i in range(3):
        rng = np.random.default_rng(1200 + i)
        n = int(0.34 * RATE)
        s = thud(n, 150 + 20 * i, 58, 0.055) + band(rng, n, 120, 900) * decay(n, 0.002, 0.04) * 0.8
        wav(folder, "fall%d" % (i + 1), s + squelch(rng, n, 160, 620, 70) * decay(n, 0.02, 0.07) * 0.55, 0.8)
    for i in range(3):
        rng = np.random.default_rng(1300 + i)
        n = int(0.30 * RATE)
        s = band(rng, n, 500, 4200) * decay(n, 0.002, 0.028) + squelch(rng, n, 320, 1500, 95) * decay(n, 0.01, 0.075) * 0.9
        wav(folder, "splat%d" % (i + 1), s, 0.65)
    for i in range(3):
        rng = np.random.default_rng(1400 + i)
        n = int(0.11 * RATE)
        t = np.arange(n) / RATE
        f0 = 820 + 260 * i
        s = np.sin(2 * np.pi * (f0 * t + f0 * 5 * t * t)) * decay(n, 0.002, 0.018) + band(rng, n, 1500, 6000) * decay(n, 0.0005, 0.004) * 0.4
        wav(folder, "drip%d" % (i + 1), s, 0.4)
    for i in range(2):
        rng = np.random.default_rng(1500 + i)
        n = int(0.6 * RATE)
        t = np.arange(n) / RATE
        pulse = 0.35 + 0.65 * np.clip(np.sin(2 * np.pi * 5.2 * t), 0, 1) ** 0.6
        wav(folder, "squirt%d" % (i + 1), (band(rng, n, 900, 5200) * 0.7 + squelch(rng, n, 400, 1600, 120) * 0.6) * pulse * decay(n, 0.02, 0.24), 0.5)
    for i in range(2):
        rng = np.random.default_rng(1600 + i)
        n = int(0.7 * RATE)
        # metal torn off: a screech that slides, a clang, the spark's crackle
        t = np.arange(n) / RATE
        f = 900 + 500 * np.sin(2 * np.pi * 2.3 * t + i) + 260 * band(rng, n, 3, 22)
        screech = np.sign(np.sin(2 * np.pi * np.cumsum(f) / RATE)) * 0.25 + band(rng, n, 1400, 6000) * 0.6
        crackle = (rng.random(n) > 0.9975) * rng.normal(0, 1, n)
        crackle = np.convolve(crackle, np.exp(-np.arange(60) / 9.0), "same")
        wav(folder, "tear%d" % (i + 1), screech * decay(n, 0.015, 0.10) + ring(rng, n, 310 + 70 * i, 8, 0.22) * 0.9 + crackle * decay(n, 0.05, 0.28) * 0.5)
    for i in range(2):
        rng = np.random.default_rng(1700 + i)
        n = int(0.5 * RATE)
        s = ring(rng, n, 420 + 130 * i, 9, 0.16) + band(rng, n, 600, 5000) * decay(n, 0.0006, 0.012) + thud(n, 170, 80, 0.05) * 0.6
        wav(folder, "clang%d" % (i + 1), s, 0.7)


def main():
    if len(sys.argv) != 2:
        print(__doc__)
        return 2
    gfx, snd = (os.path.join(sys.argv[1], a, "h9gore") for a in ("gfx", "sound"))
    os.makedirs(gfx, exist_ok=True)
    os.makedirs(snd, exist_ok=True)
    pictures(gfx)
    sounds(snd)
    print("%d pictures, %d sounds" % (len([f for f in os.listdir(gfx) if f.endswith(".tga")]), len([f for f in os.listdir(snd) if f.endswith(".wav")])))
    return 0


if __name__ == "__main__":
    sys.exit(main())

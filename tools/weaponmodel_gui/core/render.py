"""A software renderer in numpy: z-buffered, textured, perspective-correct, no OpenGL and nothing to install.

It draws the previews in the window and does the picture work of the verification (silhouettes, holes). Triangles are expanded to
three corners each, counter-clockwise outward. Fragments are made in size classes (a triangle covering at most 4x4 pixels, 8x8, ...)
so that every triangle is handled by array operations rather than a Python loop.
ASCII only.
"""
from __future__ import annotations

import math
import os
from concurrent.futures import ThreadPoolExecutor
from dataclasses import dataclass

import numpy as np
from PIL import Image, ImageDraw

BONE_PALETTE = np.array([
    (230, 25, 75), (60, 180, 75), (255, 225, 25), (0, 130, 200), (245, 130, 48), (145, 30, 180), (70, 240, 240),
    (240, 50, 230), (210, 245, 60), (250, 190, 212), (0, 128, 128), (220, 190, 255), (170, 110, 40), (255, 250, 200),
    (128, 0, 0), (170, 255, 195), (128, 128, 0), (255, 215, 180), (0, 0, 128), (128, 128, 128), (200, 120, 120),
    (120, 200, 120), (120, 120, 200), (90, 60, 30), (30, 90, 60), (60, 30, 90), (200, 200, 90), (90, 200, 200),
    (200, 90, 200), (150, 150, 60), (60, 150, 150), (150, 60, 150), (250, 120, 60), (60, 120, 250)], dtype=np.uint8)


@dataclass
class Camera:
    yaw: float = 0.0              # degrees about Z; 0 looks from -Y (the front of the character) toward +Y
    pitch: float = 8.0            # degrees above the horizon
    dist: float = 150.0
    target: tuple = (0.0, 0.0, 36.0)
    fov: float = 30.0             # vertical, degrees; 0 = orthographic
    ortho_scale: float = 4.0      # pixels per unit for an orthographic camera

    def basis(self):
        y, p = math.radians(self.yaw), math.radians(self.pitch)
        # camera position direction from the target: yaw 0 is at -Y
        d = np.array([math.sin(y) * math.cos(p), -math.cos(y) * math.cos(p), math.sin(p)])
        f = -d
        up = np.array([0.0, 0.0, 1.0])
        r = np.cross(f, up)
        r /= np.linalg.norm(r)
        u = np.cross(r, f)
        eye = np.array(self.target, dtype=np.float64) + d * self.dist
        return eye, f, r, u

    def project(self, p: np.ndarray, width: int, height: int):
        """(x, y, depth) in pixels for points (..., 3). x right, y down."""
        eye, f, r, u = self.basis()
        q = p - eye
        z = q @ f
        x = q @ r
        y = q @ u
        if self.fov > 0:
            focal = 0.5 * height / math.tan(math.radians(self.fov) * 0.5)
            zz = np.maximum(z, 1e-3)
            return width * 0.5 + focal * x / zz, height * 0.5 - focal * y / zz, z
        s = self.ortho_scale
        return width * 0.5 + s * x, height * 0.5 - s * y, z

    def ray_scale(self, height: int) -> float:
        return 0.5 * height / math.tan(math.radians(self.fov) * 0.5) if self.fov > 0 else self.ortho_scale


_CLASSES = (4, 8, 16, 32, 64, 128, 256, 512)
_POOL = ThreadPoolExecutor(max_workers=max(2, min(4, (os.cpu_count() or 2))))


def _setup(sx, sy, depth, width, height):
    x0, x1, x2 = sx[:, 0], sx[:, 1], sx[:, 2]
    y0, y1, y2 = sy[:, 0], sy[:, 1], sy[:, 2]
    area = (x1 - x0) * (y2 - y0) - (x2 - x0) * (y1 - y0)
    ok = (depth.min(axis=1) > 1e-3) & (np.abs(area) > 1e-9)
    minx = np.floor(np.minimum(np.minimum(x0, x1), x2) - 0.5).astype(np.int64)
    maxx = np.ceil(np.maximum(np.maximum(x0, x1), x2) - 0.5).astype(np.int64)
    miny = np.floor(np.minimum(np.minimum(y0, y1), y2) - 0.5).astype(np.int64)
    maxy = np.ceil(np.maximum(np.maximum(y0, y1), y2) - 0.5).astype(np.int64)
    ok &= (maxx >= 0) & (minx < width) & (maxy >= 0) & (miny < height)
    minx = np.maximum(minx, 0)
    miny = np.maximum(miny, 0)
    maxx = np.minimum(maxx, width - 1)
    maxy = np.minimum(maxy, height - 1)
    size = (maxx - minx + 1, maxy - miny + 1)
    ok &= (size[0] > 0) & (size[1] > 0)
    return x0, x1, x2, y0, y1, y2, area, ok, minx, miny, maxx, maxy, size


def _frags(sx, sy, depth, width, height, select):
    """Yields (triangle ids, pixel indices, w0, w1, w2) of the fragments of the selected triangles, in size classes."""
    x0, x1, x2, y0, y1, y2, area, ok, minx, miny, maxx, maxy, size = _setup(sx, sy, depth, width, height)
    ok = ok & select(area)
    sw, sh = size
    classes = []
    lo_w = 0
    for cw in _CLASSES:
        lo_h = 0
        for ch in _CLASSES:
            sel = np.nonzero(ok & (sw > lo_w) & (sw <= cw) & (sh > lo_h) & (sh <= ch))[0]
            lo_h = ch
            if len(sel):
                classes.append((cw, ch, sel))
        lo_w = cw
    for cw, ch, sel in classes:
        per = max(1, 3_000_000 // (cw * ch))
        gx, gy = np.meshgrid(np.arange(cw), np.arange(ch), indexing="xy")
        gx, gy = gx.ravel(), gy.ravel()
        for c0 in range(0, len(sel), per):
            ids = sel[c0:c0 + per]
            px = minx[ids][:, None] + gx[None, :]
            py = miny[ids][:, None] + gy[None, :]
            inb = (px <= maxx[ids][:, None]) & (py <= maxy[ids][:, None])
            fx = px + 0.5
            fy = py + 0.5
            ax, ay = x0[ids][:, None], y0[ids][:, None]
            bx, by = x1[ids][:, None], y1[ids][:, None]
            cx, cy = x2[ids][:, None], y2[ids][:, None]
            ar = area[ids][:, None]
            w1 = ((fx - ax) * (cy - ay) - (cx - ax) * (fy - ay)) / ar
            w2 = ((bx - ax) * (fy - ay) - (fx - ax) * (by - ay)) / ar
            w0 = 1.0 - w1 - w2
            eps = -1e-6
            inside = inb & (w0 >= eps) & (w1 >= eps) & (w2 >= eps)
            ti, si = np.nonzero(inside)
            if len(ti) == 0:
                continue
            yield ids[ti], py[ti, si] * width + px[ti, si], w0[ti, si], w1[ti, si], w2[ti, si]


def rasterize(sx, sy, depth, width, height, cull: bool = True):
    """sx, sy, depth: (T, 3). Returns tri (H, W) int32 (-1 = none), bary (H, W, 3) float32 (perspective-correct) and zbuf (H, W)."""
    T = len(sx)
    tri_buf = np.full(width * height, -1, dtype=np.int32)
    z_buf = np.full(width * height, np.inf, dtype=np.float64)
    bary_buf = np.zeros((width * height, 3), dtype=np.float32)
    if T == 0:
        return tri_buf.reshape(height, width), bary_buf.reshape(height, width, 3), z_buf.reshape(height, width)
    inv = 1.0 / np.where(depth > 1e-3, depth, 1.0)
    # screen y is down, so a counter-clockwise (outward) triangle has a negative area here
    for tid, pidx, b0, b1, b2 in _frags(sx, sy, depth, width, height, (lambda a: a < 0) if cull else (lambda a: np.ones(len(a), dtype=bool))):
        iw = inv[tid]
        pw = b0 * iw[:, 0] + b1 * iw[:, 1] + b2 * iw[:, 2]
        z = 1.0 / pw
        pb0, pb1, pb2 = b0 * iw[:, 0] * z, b1 * iw[:, 1] * z, b2 * iw[:, 2] * z
        order = np.lexsort((z, pidx))
        pidx, z, tid, pb0, pb1, pb2 = pidx[order], z[order], tid[order], pb0[order], pb1[order], pb2[order]
        first = np.ones(len(pidx), dtype=bool)
        first[1:] = pidx[1:] != pidx[:-1]
        pidx, z, tid, pb0, pb1, pb2 = pidx[first], z[first], tid[first], pb0[first], pb1[first], pb2[first]
        win = z < z_buf[pidx]
        pidx, z, tid, pb0, pb1, pb2 = pidx[win], z[win], tid[win], pb0[win], pb1[win], pb2[win]
        z_buf[pidx] = z
        tri_buf[pidx] = tid
        bary_buf[pidx, 0] = pb0
        bary_buf[pidx, 1] = pb1
        bary_buf[pidx, 2] = pb2
    return tri_buf.reshape(height, width), bary_buf.reshape(height, width, 3), z_buf.reshape(height, width)


def coverage2(pos_tris: np.ndarray, cam: Camera, width: int, height: int):
    """(front, back) boolean images: pixels covered by a front-facing triangle and by a back-facing one. No depth is needed: a pixel
    with a back face but no front face is a hole in the surface."""
    sx, sy, z = cam.project(pos_tris, width, height)
    front = np.zeros(width * height, dtype=bool)
    back = np.zeros(width * height, dtype=bool)
    for tid, pidx, b0, b1, b2 in _frags(sx, sy, z, width, height, lambda a: a < 0):
        front[pidx] = True
    for tid, pidx, b0, b1, b2 in _frags(sx, sy, z, width, height, lambda a: a > 0):
        back[pidx] = True
    return front.reshape(height, width), back.reshape(height, width)


def silhouette(pos_tris: np.ndarray, cam: Camera, width: int, height: int, cull: bool = True) -> np.ndarray:
    """Boolean coverage (H, W) of triangles (T, 3, 3); with cull, back faces are skipped (so a hole shows as a hole)."""
    sx, sy, z = cam.project(pos_tris, width, height)
    tri, _, _ = rasterize(sx, sy, z, width, height, cull=cull)
    return tri >= 0


@dataclass
class Layer:
    """Triangles to draw: positions (T, 3, 3), normals (T, 3, 3), uv fractions (T, 3, 2), texture id per triangle (T,), and optionally a
    colour per corner (T, 3, 3) that replaces the texture."""
    pos: np.ndarray
    nor: np.ndarray
    uv: np.ndarray | None = None
    tex: np.ndarray | None = None
    vcol: np.ndarray | None = None
    alpha: float = 1.0
    cull: bool = True


def _sample(tex_rgb: np.ndarray, uv: np.ndarray) -> np.ndarray:
    h, w = tex_rgb.shape[:2]
    u = np.mod(uv[:, 0], 1.0) * w
    v = np.mod(uv[:, 1], 1.0) * h
    return tex_rgb[np.clip(v.astype(np.int64), 0, h - 1), np.clip(u.astype(np.int64), 0, w - 1)]


def render(layers, cam: Camera, width: int, height: int, textures=None, mode: str = "tex", wire: bool = False,
           bg=(21, 7, 27), light=(0.35, -0.55, 0.75)) -> np.ndarray:
    """Draws layers over a background; returns (H, W, 3) uint8. mode: tex, flat, normal."""
    img = np.empty((height, width, 3), dtype=np.float32)
    img[:] = np.array(bg, dtype=np.float32)
    ldir = np.array(light, dtype=np.float64)
    ldir /= np.linalg.norm(ldir)
    work = []
    for ly in layers:
        if len(ly.pos) == 0:
            continue
        sx, sy, z = cam.project(ly.pos, width, height)
        work.append((ly, _POOL.submit(rasterize, sx, sy, z, width, height, ly.cull)))
    for ly, fut in work:
        tri, bary, _ = fut.result()
        m = tri >= 0
        if not m.any():
            continue
        t = tri[m]
        b = bary[m]
        n = np.einsum("pk,pkc->pc", b, ly.nor[t])
        nl = np.linalg.norm(n, axis=1, keepdims=True)
        n = n / np.maximum(nl, 1e-9)
        if not ly.cull:
            eye = cam.basis()[0]
            facing = np.einsum("pc,pc->p", n, eye - np.einsum("pk,pkc->pc", b, ly.pos[t]))
            n = np.where((facing < 0)[:, None], -n, n)
        lam = np.clip(n @ ldir, 0.0, 1.0)
        shade = (0.38 + 0.62 * lam)[:, None]
        if mode == "normal":
            col = (n * 0.5 + 0.5) * 255.0
        elif ly.vcol is not None:
            col = np.einsum("pk,pkc->pc", b, ly.vcol[t].astype(np.float64)) * shade
        elif mode == "tex" and ly.uv is not None and textures is not None and ly.tex is not None:
            uvp = np.einsum("pk,pkc->pc", b, ly.uv[t])
            col = np.zeros((len(t), 3))
            tid = ly.tex[t]
            for k in np.unique(tid):
                s = tid == k
                col[s] = _sample(textures[int(k)], uvp[s])
            col = col * shade
        else:
            col = np.array([200.0, 190.0, 205.0])[None, :] * shade
        if wire:
            edge = b.min(axis=1) < 0.04
            col[edge] = col[edge] * 0.35 + np.array([255.0, 83.0, 20.0]) * 0.65
        if ly.alpha < 1.0:
            col = img[m] * (1 - ly.alpha) + col * ly.alpha
        img[m] = np.clip(col, 0, 255)
    return img.astype(np.uint8)


def draw_lines(arr: np.ndarray, cam: Camera, segs, color=(255, 83, 20), width: int = 1) -> np.ndarray:
    """Overlay 3D line segments (n, 2, 3) on an (H, W, 3) image, without depth testing. Returns a new image."""
    im = Image.fromarray(arr)
    d = ImageDraw.Draw(im)
    h, w = arr.shape[:2]
    for a, b in segs:
        pa = cam.project(np.asarray(a, dtype=np.float64)[None], w, h)
        pb = cam.project(np.asarray(b, dtype=np.float64)[None], w, h)
        if pa[2][0] <= 0.1 or pb[2][0] <= 0.1:
            continue
        d.line([(float(pa[0][0]), float(pa[1][0])), (float(pb[0][0]), float(pb[1][0]))], fill=color, width=width)
    return np.asarray(im)


def draw_lines_seen(arr: np.ndarray, cam: Camera, segs, layers, color=(255, 230, 40), width: int = 2) -> np.ndarray:
    """draw_lines for segments that lie on the drawn surface (sharp edges, seams): only those not hidden behind it, by the depth of
    `layers` at the segment's middle."""
    segs = np.asarray(segs, dtype=np.float64).reshape(-1, 2, 3)
    if not len(segs) or not layers:
        return arr
    h, w = arr.shape[:2]
    z_all = np.full((h, w), np.inf)
    for ly in layers:
        sx, sy, z = cam.project(ly.pos.reshape(-1, 3), w, h)
        _, _, zb = rasterize(sx.reshape(-1, 3), sy.reshape(-1, 3), z.reshape(-1, 3), w, h, ly.cull)
        z_all = np.minimum(z_all, zb)
    mid = segs.mean(axis=1)
    mx, my, mz = cam.project(mid, w, h)
    xi, yi = np.clip(mx.astype(np.int64), 0, w - 1), np.clip(my.astype(np.int64), 0, h - 1)
    near = np.full(len(mid), np.inf)
    for dy in (-1, 0, 1):
        for dx in (-1, 0, 1):
            near = np.minimum(near, z_all[np.clip(yi + dy, 0, h - 1), np.clip(xi + dx, 0, w - 1)])
    seen = (mz > 0.1) & (mz <= near + np.maximum(0.6, 0.01 * mz))
    return draw_lines(arr, cam, segs[seen], color, width)


def draw_points(arr: np.ndarray, cam: Camera, pts, color=(92, 255, 168), r: int = 3, labels=None) -> np.ndarray:
    im = Image.fromarray(arr)
    d = ImageDraw.Draw(im)
    h, w = arr.shape[:2]
    for i, p in enumerate(pts):
        q = cam.project(np.asarray(p, dtype=np.float64)[None], w, h)
        if q[2][0] <= 0.1:
            continue
        x, y = float(q[0][0]), float(q[1][0])
        d.ellipse([x - r, y - r, x + r, y + r], outline=color, fill=color)
        if labels:
            d.text((x + r + 2, y - r), str(labels[i]), fill=color)
    return np.asarray(im)


def fit_camera(points: np.ndarray, yaw: float = 0.0, pitch: float = 8.0, fov: float = 30.0, margin: float = 1.15) -> Camera:
    lo, hi = points.min(axis=0), points.max(axis=0)
    c = (lo + hi) * 0.5
    radius = float(np.linalg.norm(hi - lo)) * 0.5
    dist = radius * margin / math.sin(math.radians(fov) * 0.5) if fov > 0 else radius * 3
    return Camera(yaw, pitch, dist, tuple(c), fov)


def to_layer(mdl, geometry, bones_world: np.ndarray, bone_colors: bool = False) -> Layer:
    """A donor-format geometry posed by bone matrices, as a Layer."""
    pos, nor, uv, tex, vid = mdl.flat_mesh(geometry, bones_world)
    ly = Layer(pos.reshape(-1, 3, 3), nor.reshape(-1, 3, 3), uv.reshape(-1, 3, 2), tex)
    if bone_colors:
        bone = geometry.vbone[vid]
        ly.vcol = BONE_PALETTE[bone % len(BONE_PALETTE)].reshape(-1, 3, 3)
    return ly

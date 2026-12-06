"""Step 2, the fit: where the model stands in a picture.

The model is seen orthographically from the picture's side (an angle about the vertical: 0 the front, 90 his left side, 180 the back,
270 his right side). A point of the model goes to the picture in two moves:

  1. a similarity: scale s (picture pixels per model unit), a small roll and an offset. It is found by laying the model's silhouette
     over the picture's matte and making the overlap (intersection over union) as large as it gets: first from the two outlines'
     boxes (matching heights, and matching widths for a picture cut off at the bottom), then a pattern search over scale, offset and
     roll on smaller and smaller steps at a coarse, a middle and a fine copy of the picture.
  2. a smooth bend (a thin plate spline) that pulls the model's outline onto the matte's where the proportions differ a little: points
     along the model's outline are matched to the nearest points of the matte's outline that face the same way (both ways round, a
     few rounds, stiff at first and less so after), and the spline is solved through them. Landmark pairs (a point clicked on the
     picture and the same point clicked on the model) join it with a much higher weight.

Everything works on plain arrays; Fit is plain data, so it travels to a worker process and back.
ASCII only.
"""
from __future__ import annotations

import math
from dataclasses import dataclass, field

import numpy as np

from core import imgops as I
from core import render as R

SIDES = {"front": 0.0, "left": 90.0, "back": 180.0, "right": 270.0}
ROLL_MAX = 12.0
LANDMARK_WEIGHT = 30.0
BEND_STIFF = 10.0        # how stiff the bend is: less follows the outlines closer but wobbles inside them


def side_angle(side) -> float:
    """'front', 'back', 'left', 'right' or a number of degrees (0 front, 90 his left, 180 back, 270 his right)."""
    if isinstance(side, (int, float)):
        return float(side) % 360.0
    s = str(side).strip().lower()
    if s in SIDES:
        return SIDES[s]
    return float(s.rstrip("deg").strip()) % 360.0


def side_name(angle: float) -> str:
    for k, v in SIDES.items():
        if abs((angle - v + 180.0) % 360.0 - 180.0) < 0.01:
            return k
    return "%g deg" % angle


def view_axes(angle: float):
    """(right, up, toward the camera) unit vectors of the view from that side."""
    a = math.radians(angle)
    r = np.array([math.cos(a), math.sin(a), 0.0])
    u = np.array([0.0, 0.0, 1.0])
    d = np.array([math.sin(a), -math.cos(a), 0.0])
    return r, u, d


def to_view(P: np.ndarray, angle: float):
    """View coordinates of points (..., 3): x to the right, y up, depth away from the camera."""
    r, u, d = view_axes(angle)
    P = np.asarray(P, dtype=np.float64)
    return P @ r, P @ u, -(P @ d)


# ---- the thin plate spline ----------------------------------------------------------------------------------------------------
def _U(d2):
    with np.errstate(divide="ignore", invalid="ignore"):
        v = 0.5 * d2 * np.log(d2)
    return np.where(d2 > 1e-20, v, 0.0)


@dataclass
class TPS:
    ctrl: np.ndarray        # (n, 2) normalised source points
    a: np.ndarray           # (n, 2)
    b: np.ndarray           # (3, 2)
    c: np.ndarray           # (2,) picture point of the normalisation centre
    k: float                # picture pixels per normalised unit

    @staticmethod
    def solve(src: np.ndarray, dst: np.ndarray, w: np.ndarray, lam: float, c, k) -> "TPS":
        x = (np.asarray(src, dtype=np.float64) - c) / k
        y = (np.asarray(dst, dtype=np.float64) - c) / k
        n = len(x)
        d2 = ((x[:, None, :] - x[None, :, :]) ** 2).sum(axis=2)
        K = _U(d2)
        Pm = np.concatenate([np.ones((n, 1)), x], axis=1)
        A = np.zeros((n + 3, n + 3))
        A[:n, :n] = K + np.diag(lam / np.maximum(w, 1e-6))
        A[:n, n:] = Pm
        A[n:, :n] = Pm.T
        rhs = np.zeros((n + 3, 2))
        rhs[:n] = y - x
        try:
            sol = np.linalg.solve(A, rhs)
        except np.linalg.LinAlgError:
            sol = np.linalg.lstsq(A, rhs, rcond=None)[0]
        return TPS(x, sol[:n], sol[n:], np.asarray(c, dtype=np.float64), float(k))

    def displacement(self, pts: np.ndarray) -> np.ndarray:
        """Picture pixel displacement at picture points (m, 2)."""
        p = (np.asarray(pts, dtype=np.float64) - self.c) / self.k
        out = np.empty_like(p)
        for a in range(0, len(p), 8192):
            q = p[a:a + 8192]
            d2 = ((q[:, None, :] - self.ctrl[None, :, :]) ** 2).sum(axis=2)
            out[a:a + 8192] = _U(d2) @ self.a + self.b[0] + q @ self.b[1:]
        return out * self.k


@dataclass
class Fit:
    angle: float
    s: float = 1.0          # picture pixels per model unit
    theta: float = 0.0      # roll in degrees
    tx: float = 0.0
    ty: float = 0.0
    tps: TPS | None = None
    iou_rigid: float = 0.0
    iou: float = 0.0
    landmarks: list = field(default_factory=list)   # [(picture x, picture y, model x, y, z)]
    notes: list = field(default_factory=list)
    _grid: tuple | None = None

    # the similarity
    def sim(self, x, y):
        c, sn = math.cos(math.radians(self.theta)), math.sin(math.radians(self.theta))
        return self.s * (c * x + sn * y) + self.tx, self.s * (sn * x - c * y) + self.ty

    def sim_inverse(self, X, Y):
        c, sn = math.cos(math.radians(self.theta)), math.sin(math.radians(self.theta))
        dx, dy = (X - self.tx) / self.s, (Y - self.ty) / self.s
        return c * dx + sn * dy, sn * dx - c * dy

    def copy_rigid(self) -> "Fit":
        return Fit(self.angle, self.s, self.theta, self.tx, self.ty, None, self.iou_rigid, self.iou_rigid, list(self.landmarks), [])

    # the bend
    def _warp_grid(self):
        if self.tps is None:
            return None
        if self._grid is None:
            t = self.tps
            # the spline is smooth: sample it on a grid around the character and interpolate between
            half = 0.9 * t.k
            step = max(1.0, t.k / 64.0)
            xs = np.arange(t.c[0] - half, t.c[0] + half + step, step)
            ys = np.arange(t.c[1] - half, t.c[1] + half + step, step)
            gx, gy = np.meshgrid(xs, ys)
            disp = t.displacement(np.stack([gx.ravel(), gy.ravel()], axis=1)).reshape(len(ys), len(xs), 2)
            self._grid = (xs[0], ys[0], step, disp)
        return self._grid

    def warp(self, X, Y):
        X = np.asarray(X, dtype=np.float64)
        Y = np.asarray(Y, dtype=np.float64)
        g = self._warp_grid()
        if g is None:
            return X, Y
        x0, y0, step, disp = g
        gh, gw = disp.shape[:2]
        fx = (X - x0) / step
        fy = (Y - y0) / step
        inside = (fx >= 0) & (fx <= gw - 1) & (fy >= 0) & (fy <= gh - 1)
        ox = np.zeros_like(X)
        oy = np.zeros_like(Y)
        if inside.any():
            v, _ = I.sample(disp, fx[inside] + 0.5, fy[inside] + 0.5)
            ox[inside] = v[:, 0]
            oy[inside] = v[:, 1]
        out = ~inside
        if out.any():
            d = self.tps.displacement(np.stack([X[out], Y[out]], axis=1))
            ox[out] = d[:, 0]
            oy[out] = d[:, 1]
        return X + ox, Y + oy

    def forward(self, P: np.ndarray, with_warp: bool = True):
        """Picture coordinates of model points (n, 3)."""
        x, y, _ = to_view(P, self.angle)
        X, Y = self.sim(x, y)
        if with_warp:
            X, Y = self.warp(X, Y)
        return X, Y

    def max_bend(self, P: np.ndarray) -> float:
        """The largest bend over these points, in picture pixels."""
        if self.tps is None:
            return 0.0
        x, y, _ = to_view(P, self.angle)
        X, Y = self.sim(x, y)
        WX, WY = self.warp(X, Y)
        return float(np.sqrt((WX - X) ** 2 + (WY - Y) ** 2).max()) if len(X) else 0.0


# ---- silhouettes ------------------------------------------------------------------------------------------------------------
def _cover(sx: np.ndarray, sy: np.ndarray, w: int, h: int) -> np.ndarray:
    out = np.zeros(w * h, dtype=bool)
    for tid, pidx, b0, b1, b2 in R._frags(sx, sy, np.ones_like(sx), w, h, lambda a: np.ones(len(a), dtype=bool)):
        out[pidx] = True
    return out.reshape(h, w)


def silhouette(pos_tris: np.ndarray, fit: Fit, w: int, h: int, scale: float = 1.0, with_warp: bool = True) -> np.ndarray:
    """The model's outline in the picture as a mask (h, w), for a picture drawn at `scale` times its own size."""
    P = pos_tris.reshape(-1, 3)
    X, Y = fit.forward(P, with_warp)
    m = _cover((X * scale).reshape(-1, 3), (Y * scale).reshape(-1, 3), w, h)
    return I.erode(I.dilate(m, 1), 1)


def iou(a: np.ndarray, b: np.ndarray) -> float:
    a = np.asarray(a, dtype=np.float64)
    b = np.asarray(b, dtype=np.float64)
    u = np.maximum(a, b).sum()
    return float(np.minimum(a, b).sum() / u) if u > 0 else 0.0


class _Canon:
    """The model's silhouette from one side, drawn once at a fixed size in view coordinates."""

    def __init__(self, pos_tris: np.ndarray, angle: float, px: int = 900):
        P = pos_tris.reshape(-1, 3)
        x, y, _ = to_view(P, angle)
        self.x0, self.x1 = float(x.min()), float(x.max())
        self.y0, self.y1 = float(y.min()), float(y.max())
        self.height = max(self.y1 - self.y0, 1e-6)
        self.width = max(self.x1 - self.x0, 1e-6)
        self.k = px / self.height
        self.pad = 4
        w = int(math.ceil(self.width * self.k)) + 2 * self.pad
        h = int(math.ceil(self.height * self.k)) + 2 * self.pad
        sx = ((x - self.x0) * self.k + self.pad).reshape(-1, 3)
        sy = ((self.y1 - y) * self.k + self.pad).reshape(-1, 3)
        self.mask = I.erode(I.dilate(_cover(sx, sy, w, h), 1), 1).astype(np.float32)
        self.blurred = {}

    def sampler(self, sigma: float):
        key = round(sigma, 1)
        if key not in self.blurred:
            self.blurred[key] = I.blur(self.mask, sigma).astype(np.float32) if sigma > 0.4 else self.mask
        return self.blurred[key]


class _Level:
    """The matte at one size, kept only around the character (its box grown by a third each way), with the full picture
    coordinates of every kept pixel's centre."""

    def __init__(self, matte: np.ndarray, max_side: int, box=None):
        H, W = matte.shape
        f = min(1.0, max_side / float(max(H, W)))
        self.w, self.h = max(8, int(round(W * f))), max(8, int(round(H * f)))
        self.fx, self.fy = W / float(self.w), H / float(self.h)
        self.m = I.resize(matte.astype(np.float32), self.w, self.h).astype(np.float32)
        if box is None:
            box = (0.0, 0.0, float(W), float(H))
        g = 0.34 * max(box[2] - box[0], box[3] - box[1])
        c0 = max(0, int((box[0] - g) / self.fx))
        c1 = min(self.w, int((box[2] + g) / self.fx) + 1)
        r0 = max(0, int((box[1] - g) / self.fy))
        r1 = min(self.h, int((box[3] + g) / self.fy) + 1)
        jj, ii = np.meshgrid(np.arange(c0, c1), np.arange(r0, r1))
        self.X = ((jj + 0.5) * self.fx).ravel()
        self.Y = ((ii + 0.5) * self.fy).ravel()
        self.mflat = self.m[r0:r1, c0:c1].ravel()
        self.msum = float(self.m.sum())


def _to_fit(p, canon: _Canon, angle: float) -> Fit:
    """Search parameters (log scale, picture x and y of the model's middle, roll) to a Fit. Searching on the middle instead of the
    offset keeps a change of roll or scale from throwing the model across the picture."""
    ls, cx, cy, th = p
    s = math.exp(ls)
    xc, yc = (canon.x0 + canon.x1) * 0.5, (canon.y0 + canon.y1) * 0.5
    c, sn = math.cos(math.radians(th)), math.sin(math.radians(th))
    return Fit(angle, s, th, cx - s * (c * xc + sn * yc), cy - s * (sn * xc - c * yc))


def _from_fit(f: Fit, canon: _Canon):
    X, Y = f.sim((canon.x0 + canon.x1) * 0.5, (canon.y0 + canon.y1) * 0.5)
    return [math.log(f.s), X, Y, f.theta]


def _score(p, canon: _Canon, lev: _Level, angle: float, sigma: float) -> float:
    f = _to_fit(p, canon, angle)
    x, y = f.sim_inverse(lev.X, lev.Y)
    S = canon.sampler(sigma)
    ci = ((canon.y1 - y) * canon.k + canon.pad).astype(np.int64)
    cj = ((x - canon.x0) * canon.k + canon.pad).astype(np.int64)
    ok = (ci >= 0) & (ci < S.shape[0]) & (cj >= 0) & (cj < S.shape[1])
    a = np.zeros(len(ci), dtype=np.float32)
    a[ok] = S[ci[ok], cj[ok]]
    inter = float(np.minimum(a, lev.mflat).sum())
    union = float(a.sum()) + lev.msum - inter
    return inter / union if union > 0 else 0.0


def _search(p, steps, min_steps, canon, lev, angle, sigma, budget=400):
    p = np.array(p, dtype=np.float64)
    steps = np.array(steps, dtype=np.float64)
    best = _score(p, canon, lev, angle, sigma)
    n = 0
    while n < budget and (steps > min_steps).any():
        improved = False
        for i in range(4):
            if steps[i] <= min_steps[i]:
                continue
            for sg in (1.0, -1.0):
                q = p.copy()
                q[i] += sg * steps[i]
                q[3] = max(-ROLL_MAX, min(ROLL_MAX, q[3]))
                v = _score(q, canon, lev, angle, sigma)
                n += 1
                if v > best + 1e-9:
                    best, p, improved = v, q, True
                    break
        if not improved:
            steps = steps * 0.5
    return p, best


def matte_box(matte: np.ndarray):
    ys, xs = np.nonzero(matte > 0.5)
    if len(ys) == 0:
        return None
    return float(xs.min()), float(ys.min()), float(xs.max() + 1), float(ys.max() + 1)


def fit_rigid(pos_tris: np.ndarray, matte: np.ndarray, angle: float, start: Fit | None = None, log=print) -> Fit:
    box = matte_box(matte)
    if box is None:
        raise ValueError("the matte is empty: nothing in the picture is marked as the character")
    H, W = matte.shape
    canon = _Canon(pos_tris, angle)
    c0, r0, c1, r1 = box
    mh, mw = r1 - r0, c1 - c0
    cut_bottom = r1 >= H - 1.5
    cut_top = r0 <= 0.5
    guesses = []
    xc = (canon.x0 + canon.x1) * 0.5
    yc = (canon.y0 + canon.y1) * 0.5
    if start is not None:
        guesses.append(_from_fit(start, canon))
    for kind in ("height", "width", "width-top"):
        if kind == "height":
            s = mh / canon.height
            tx = (c0 + c1) * 0.5 - s * xc
            ty = (r0 + r1) * 0.5 + s * yc
        else:
            s = mw / canon.width
            tx = (c0 + c1) * 0.5 - s * xc
            ty = (r0 + s * canon.y1) if kind == "width-top" else (r1 + s * canon.y0)
            if kind == "width" and not (cut_top or cut_bottom):
                ty = (r0 + r1) * 0.5 + s * yc
        guesses.append(_from_fit(Fit(angle, max(s, 1e-6), 0.0, tx, ty), canon))
    levels = [_Level(matte, n, box) for n in (160, 320, 640)]
    scored = []
    for g in guesses:
        lev = levels[0]
        s0 = math.exp(g[0])
        sig = 0.5 * lev.fx * canon.k / s0
        steps = [0.08, 0.04 * mh, 0.04 * mh, 4.0]
        mins = [0.01, lev.fx, lev.fy, 0.5]
        p, v = _search(g, steps, mins, canon, lev, angle, sig, budget=240)
        scored.append((v, p))
    scored.sort(key=lambda t: -t[0])
    best_v, best_p = scored[0]
    for li, lev in enumerate(levels[1:], 1):
        s0 = math.exp(best_p[0])
        sig = 0.5 * lev.fx * canon.k / s0
        steps = [0.02, 2.0 * lev.fx, 2.0 * lev.fy, 1.0] if li == 1 else [0.006, 1.2 * lev.fx, 1.2 * lev.fy, 0.4]
        mins = [0.003, 0.4 * lev.fx, 0.4 * lev.fy, 0.15] if li == 1 else [0.0008, 0.15 * lev.fx, 0.15 * lev.fy, 0.04]
        best_p, best_v = _search(best_p, steps, mins, canon, lev, angle, sig, budget=300)
    f = _to_fit(best_p, canon, angle)
    f.iou_rigid = f.iou = best_v
    if cut_bottom or cut_top:
        f.notes.append("the character is cut off at the %s of the picture" % ("bottom" if cut_bottom else "top"))
    return f


# ---- the bend -----------------------------------------------------------------------------------------------------------------
def _outline(mask: np.ndarray, n: int, rng, scale_x: float, scale_y: float):
    """Up to n points along the edge of a mask, in full picture coordinates, with outward normals."""
    b = I.boundary(mask)
    ys, xs = np.nonzero(b)
    if len(ys) == 0:
        return np.zeros((0, 2)), np.zeros((0, 2))
    if len(ys) > n:
        sel = rng.choice(len(ys), n, replace=False)
        ys, xs = ys[sel], xs[sel]
    sm = I.blur(mask.astype(np.float64), 1.5)
    gy = np.zeros_like(sm)
    gx = np.zeros_like(sm)
    gy[1:-1] = (sm[2:] - sm[:-2]) * 0.5
    gx[:, 1:-1] = (sm[:, 2:] - sm[:, :-2]) * 0.5
    nx, ny = -gx[ys, xs], -gy[ys, xs]
    nn = np.maximum(np.hypot(nx, ny), 1e-9)
    pts = np.stack([(xs + 0.5) * scale_x, (ys + 0.5) * scale_y], axis=1)
    return pts, np.stack([nx / nn, ny / nn], axis=1)


def _match(a, an, b, bn, dmax):
    """For each point of a, the nearest point of b that faces the same way and lies within dmax (or -1)."""
    out = np.full(len(a), -1, dtype=np.int64)
    dist = np.full(len(a), np.inf)
    if len(a) == 0 or len(b) == 0:
        return out, dist
    for s in range(0, len(a), 2048):
        d2 = ((a[s:s + 2048, None, :] - b[None, :, :]) ** 2).sum(axis=2)
        ok = (an[s:s + 2048] @ bn.T) > 0.3
        d2 = np.where(ok, d2, np.inf)
        j = np.argmin(d2, axis=1)
        dj = np.sqrt(d2[np.arange(len(j)), j])
        good = dj < dmax
        out[s:s + 2048] = np.where(good, j, -1)
        dist[s:s + 2048] = np.where(good, dj, np.inf)
    return out, dist


def fit_bend(pos_tris: np.ndarray, matte: np.ndarray, fit: Fit, landmarks=None, log=print, rounds: int = 5) -> Fit:
    """Adds the smooth bend to a fitted similarity (the similarity is kept)."""
    H, W = matte.shape
    lev = _Level(matte, 640, matte_box(matte))
    f = Fit(fit.angle, fit.s, fit.theta, fit.tx, fit.ty, None, fit.iou_rigid, fit.iou_rigid, list(landmarks or fit.landmarks), list(fit.notes))
    rigid = silhouette(pos_tris, f, lev.w, lev.h, 1.0 / lev.fx, with_warp=False)
    mm = lev.m > 0.5
    box = matte_box(matte)
    char_h = (box[3] - box[1]) if box else float(H)
    rng = np.random.default_rng(7)
    mpts, mnor = _outline(rigid, 420, rng, lev.fx, lev.fy)
    ppts, pnor = _outline(mm, 1600, rng, lev.fx, lev.fy)
    if len(mpts) < 12 or len(ppts) < 12:
        f.notes.append("too little outline to bend the fit")
        return f
    c = np.array([(box[0] + box[2]) * 0.5, (box[1] + box[3]) * 0.5]) if box else np.array([W * 0.5, H * 0.5])
    k = max(char_h, 8.0)
    lm_src, lm_dst = [], []
    for lmk in f.landmarks:
        px, py, mx, my, mz = lmk
        X, Y = f.forward(np.array([[mx, my, mz]]), with_warp=False)
        lm_src.append((X[0], Y[0]))
        lm_dst.append((px, py))
    lm_src = np.array(lm_src, dtype=np.float64).reshape(-1, 2)
    lm_dst = np.array(lm_dst, dtype=np.float64).reshape(-1, 2)
    lams = [0.3, 0.08, 0.02, 0.006, 0.003][:rounds]
    dmaxs = [0.10, 0.08, 0.06, 0.05, 0.045][:rounds]
    tps = None
    cur = mpts.copy()
    for lam, dm in zip(lams, dmaxs):
        dmax = dm * char_h
        fw, fd = _match(cur, mnor, ppts, pnor, dmax)
        bw, bd = _match(ppts, pnor, cur, mnor, dmax)
        tgt = np.zeros_like(mpts)
        cnt = np.zeros(len(mpts))
        ok = fw >= 0
        np.add.at(tgt, np.nonzero(ok)[0], ppts[fw[ok]])
        np.add.at(cnt, np.nonzero(ok)[0], 1.0)
        ok = bw >= 0
        np.add.at(tgt, bw[ok], ppts[ok])
        np.add.at(cnt, bw[ok], 1.0)
        have = cnt > 0
        if have.sum() < 8:
            break
        src = mpts[have]
        dst = tgt[have] / cnt[have][:, None]
        w = np.minimum(cnt[have], 3.0)
        if len(lm_src):
            src = np.concatenate([src, lm_src])
            dst = np.concatenate([dst, lm_dst])
            w = np.concatenate([w, np.full(len(lm_src), LANDMARK_WEIGHT)])
        if len(src) > 360:
            keep = np.concatenate([np.linspace(0, len(src) - len(lm_src) - 1, 360 - len(lm_src)).astype(np.int64),
                                   np.arange(len(src) - len(lm_src), len(src))])
            src, dst, w = src[keep], dst[keep], w[keep]
        tps = TPS.solve(src, dst, w, lam * BEND_STIFF, c, k)
        cur = mpts + tps.displacement(mpts)
    if tps is None:
        f.notes.append("the outlines did not match well enough to bend the fit")
        return f
    f.tps = tps
    bent = silhouette(pos_tris, f, lev.w, lev.h, 1.0 / lev.fx)
    f.iou = iou(bent, lev.m)
    f.iou_rigid = iou(rigid, lev.m)
    if f.iou < f.iou_rigid + 0.002 and not len(lm_src):
        f.notes.append("the bend did not improve the overlap (%.3f against %.3f), so it was dropped" % (f.iou, f.iou_rigid))
        f.tps = None
        f.iou = f.iou_rigid
    return f


def auto_fit(pos_tris: np.ndarray, matte: np.ndarray, angle: float, start: Fit | None = None, landmarks=None, bend: bool = True,
             log=print) -> Fit:
    f = fit_rigid(pos_tris, matte, angle, start, log)
    f.landmarks = list(landmarks or [])
    if bend:
        f = fit_bend(pos_tris, matte, f, f.landmarks, log)
    return f


# ---- pictures for the eye -------------------------------------------------------------------------------------------------------
def model_view(pos_tris: np.ndarray, nor_tris: np.ndarray, angle: float, w: int, h: int, uv=None, tex=None, textures=None,
               margin: float = 0.06):
    """The model drawn orthographically from that side to fill a w x h box. Returns (image (h, w, 3) uint8, triangle id per
    pixel (h, w), barycentrics (h, w, 3), the mapping (k, x0, ytop) with pixel = ((x - x0) k, (ytop - y) k))."""
    P = pos_tris.reshape(-1, 3)
    x, y, depth = to_view(P, angle)
    x0, x1, y0, y1 = x.min(), x.max(), y.min(), y.max()
    k = min(w * (1 - 2 * margin) / max(x1 - x0, 1e-6), h * (1 - 2 * margin) / max(y1 - y0, 1e-6))
    ox = (w - (x1 - x0) * k) * 0.5
    oy = (h - (y1 - y0) * k) * 0.5
    sx = ((x - x0) * k + ox).reshape(-1, 3)
    sy = ((y1 - y) * k + oy).reshape(-1, 3)
    dz = (depth - depth.min() + 1.0).reshape(-1, 3)
    tri, bary, _ = zbuffer(sx, sy, dz, w, h)
    img = shade(tri, bary, nor_tris, angle, uv, tex, textures, (h, w))
    return img, tri, bary, (k, x0 - ox / k, y1 + oy / k)


def zbuffer(sx, sy, depth, w: int, h: int):
    """Nearest triangle per pixel with depth interpolated linearly (an orthographic view). Returns (tri (h, w), bary (h, w, 3))."""
    tri = np.full(w * h, -1, dtype=np.int64)
    zb = np.full(w * h, np.inf)
    bary = np.zeros((w * h, 3), dtype=np.float32)
    for tid, pidx, b0, b1, b2 in R._frags(sx, sy, depth, w, h, lambda a: np.ones(len(a), dtype=bool)):
        z = b0 * depth[tid, 0] + b1 * depth[tid, 1] + b2 * depth[tid, 2]
        order = np.lexsort((z, pidx))
        pidx, z, tid, b0, b1, b2 = pidx[order], z[order], tid[order], b0[order], b1[order], b2[order]
        first = np.ones(len(pidx), dtype=bool)
        first[1:] = pidx[1:] != pidx[:-1]
        pidx, z, tid, b0, b1, b2 = pidx[first], z[first], tid[first], b0[first], b1[first], b2[first]
        win = z < zb[pidx]
        pidx, z, tid = pidx[win], z[win], tid[win]
        zb[pidx] = z
        tri[pidx] = tid
        bary[pidx, 0] = b0[win]
        bary[pidx, 1] = b1[win]
        bary[pidx, 2] = b2[win]
    return tri.reshape(h, w), bary.reshape(h, w, 3), zb.reshape(h, w)


def shade(tri, bary, nor_tris, angle, uv=None, tex=None, textures=None, shape=None, bg=(21, 7, 27)):
    h, w = shape
    img = np.empty((h, w, 3), dtype=np.float64)
    img[:] = bg
    m = tri >= 0
    if not m.any():
        return img.astype(np.uint8)
    t = tri[m]
    b = bary[m].astype(np.float64)
    n = np.einsum("pk,pkc->pc", b, nor_tris[t].astype(np.float64))
    n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9)
    r, u, d = view_axes(angle)
    lam = np.clip(n @ (0.45 * r + 0.55 * u + 0.75 * d) / np.linalg.norm(0.45 * r + 0.55 * u + 0.75 * d), 0, 1)
    sh = (0.35 + 0.65 * lam)[:, None]
    if uv is not None and textures is not None:
        uvp = np.einsum("pk,pkc->pc", b, uv[t].astype(np.float64))
        col = np.zeros((len(t), 3))
        tid = tex[t]
        for kk in np.unique(tid):
            s = tid == kk
            tx = textures[int(kk)]
            th_, tw_ = tx.shape[:2]
            uu = np.mod(uvp[s, 0], 1.0) * tw_
            vv = np.mod(uvp[s, 1], 1.0) * th_
            col[s] = tx[np.clip(vv.astype(np.int64), 0, th_ - 1), np.clip(uu.astype(np.int64), 0, tw_ - 1)]
        img[m] = col * (0.55 + 0.45 * sh)
    else:
        img[m] = np.array([200.0, 190.0, 205.0]) * sh
    return np.clip(img, 0, 255).astype(np.uint8)


def overlay(rgb: np.ndarray, matte: np.ndarray, pos_tris: np.ndarray, fit: Fit, max_side: int = 1024, ghost: bool = False,
            nor_tris=None) -> np.ndarray:
    """The picture, darkened where the matte says background, with the fitted model's outline in orange (the matte's outline in
    purple). ghost: the model drawn half see-through over it."""
    H, W = matte.shape
    f = min(1.0, max_side / float(max(H, W)))
    w, h = max(8, int(round(W * f))), max(8, int(round(H * f)))
    pic = I.resize(rgb.astype(np.float32), w, h)
    mt = I.resize(matte.astype(np.float32), w, h)
    out = pic * (0.35 + 0.65 * mt[:, :, None])
    sil = silhouette(pos_tris, fit, w, h, f)
    if ghost and nor_tris is not None:
        P = pos_tris.reshape(-1, 3)
        X, Y = fit.forward(P)
        _, _, depth = to_view(P, fit.angle)
        tri, bary, _ = zbuffer((X * f).reshape(-1, 3), (Y * f).reshape(-1, 3), (depth - depth.min() + 1.0).reshape(-1, 3), w, h)
        g = shade(tri, bary, nor_tris, fit.angle, shape=(h, w)).astype(np.float64)
        mm = (tri >= 0)[:, :, None]
        out = np.where(mm, out * 0.5 + g * 0.5, out)
    edge_m = I.boundary(I.dilate(sil, 1))
    edge_p = I.boundary(mt > 0.5)
    out[edge_p] = (201, 107, 255)
    out[edge_m] = (255, 83, 20)
    for i, lmk in enumerate(fit.landmarks):
        px, py = lmk[0] * f, lmk[1] * f
        yy, xx = np.ogrid[0:h, 0:w]
        disc = (xx - px) ** 2 + (yy - py) ** 2 <= 9
        out[disc] = (92, 255, 168)
    return np.clip(out, 0, 255).astype(np.uint8)

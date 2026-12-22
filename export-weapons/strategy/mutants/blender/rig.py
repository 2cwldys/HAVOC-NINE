"""The rig of a mutant without Blender: poses by joints, legs by where the feet stand, keyed channels. World axes at rest: x forward, y left, z up; degrees; +y bends the front down,
+x lifts the left side, +z turns to the left. A frame is one 3x4 matrix a bone (from the rest place)."""
import json, math, os, sys
import numpy as np
HERE = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'source'); V = lambda *a: np.array(a, float)


def E(r):
    if isinstance(r, np.ndarray) and r.shape == (3, 3): return r
    x, y, z = (math.radians(a) for a in r); cx, sx, cy, sy, cz, sz = math.cos(x), math.sin(x), math.cos(y), math.sin(y), math.cos(z), math.sin(z)
    return np.array([[cz * cy, cz * sy * sx - sz * cx, cz * sy * cx + sz * sx], [sz * cy, sz * sy * sx + cz * cx, sz * sy * cx - cz * sx], [-sy, cy * sx, cy * cx]])


def between(a, b):
    """the least turn that brings direction a to b"""
    a, b = a / np.linalg.norm(a), b / np.linalg.norm(b); v = np.cross(a, b); c = a @ b
    if c < -.9999: return E((0, 180, 0))
    K = np.array([[0, -v[2], v[1]], [v[2], 0, -v[0]], [-v[1], v[0], 0]]); return np.eye(3) + K + K @ K / (1 + c)


def quat(R):
    t = np.trace(R)
    if t > 0: s = math.sqrt(t + 1) * 2; q = V(s / 4, (R[2, 1] - R[1, 2]) / s, (R[0, 2] - R[2, 0]) / s, (R[1, 0] - R[0, 1]) / s)
    else:
        i = int(np.argmax(np.diag(R))); j, k = (i + 1) % 3, (i + 2) % 3; s = math.sqrt(max(1e-12, 1 + R[i, i] - R[j, j] - R[k, k])) * 2; q = np.zeros(4); q[0] = (R[k, j] - R[j, k]) / s; q[i + 1] = s / 4; q[j + 1] = (R[j, i] + R[i, j]) / s; q[k + 1] = (R[k, i] + R[i, k]) / s
    return q / np.linalg.norm(q)


def unquat(q): w, x, y, z = q; return np.array([[1 - 2 * (y * y + z * z), 2 * (x * y - w * z), 2 * (x * z + w * y)], [2 * (x * y + w * z), 1 - 2 * (x * x + z * z), 2 * (y * z - w * x)], [2 * (x * z - w * y), 2 * (y * z + w * x), 1 - 2 * (x * x + y * y)]])


def mix(A, B, w):
    if w <= 0: return A
    if w >= 1: return B
    a, b = quat(A), quat(B); b = -b if a @ b < 0 else b; q = a + (b - a) * w; return unquat(q / np.linalg.norm(q))


class Rig:
    def __init__(s, n):
        d = json.load(open(f'{HERE}/mesh_{n}.json')); s.n, s.names = n, [b['name'] for b in d['bones']]; s.par = {b['name']: b['parent'] for b in d['bones']}; s.piv = {b['name']: V(*b['at']) for b in d['bones']}; s.v, s.b = np.array(d['v']), np.array(d['b'])

    def pose(s): return Pose(s)


class Pose:
    def __init__(s, rig): s.g, s.r, s.m, s.up = rig, {}, {}, np.zeros(3)

    def G(s, b):
        """-> turn and shift of a bone from its rest place"""
        if b is None: return np.eye(3), s.up
        R, t = s.G(s.g.par[b]); c = s.g.piv[b]; q = E(s.r.get(b, (0, 0, 0))); return R @ q, R @ (c + s.m.get(b, 0) - q @ c) + t

    def at(s, b, p=None): R, t = s.G(b); return R @ (s.g.piv[b] if p is None else p) + t

    def two(s, a, b, end, T, w=1):
        """two bones a, b so that the joint `end` comes to T; keeps the side to which they bend"""
        A, B, C = s.g.piv[a], s.g.piv[b], s.g.piv[end]; R, t = s.G(s.g.par[a]); L = R.T @ (T - t) - A - s.m.get(a, 0); u, v = B - A, C - B; la, lb = np.linalg.norm(u), np.linalg.norm(v); d = np.clip(np.linalg.norm(L), abs(la - lb) + .5, (la + lb) * .995)
        n = np.cross(u, v); n /= np.linalg.norm(n); K = np.array([[0, -n[2], n[1]], [n[2], 0, -n[0]], [-n[1], n[0], 0]]); have = math.acos(np.clip(u @ v / la / lb, -1, 1)); want = math.acos(np.clip((d * d - la * la - lb * lb) / (2 * la * lb), -1, 1)); q = want - have
        Q = np.eye(3) + math.sin(q) * K + (1 - math.cos(q)) * K @ K; Ra = between(u + Q @ v, L); fa, fb = E(s.r.get(a, (0, 0, 0))), E(s.r.get(b, (0, 0, 0))); s.r[a], s.r[b] = mix(fa, Ra, w), mix(fb, Q, w); return np.linalg.norm(L) - d

    def face(s, b, W, w=1): R, _ = s.G(s.g.par[b]); s.r[b] = mix(E(s.r.get(b, (0, 0, 0))), R.T @ E(W), w) # the bone's turn as seen from the world

    def verts(s):
        M = [s.G(b) for b in s.g.names]; R = np.array([m[0] for m in M]); t = np.array([m[1] for m in M]); return np.einsum('nij,nj->ni', R[s.g.b], s.g.v) + t[s.g.b]

    def out(s): return [np.concatenate([R, t[:, None]], 1).round(5).tolist() for R, t in (s.G(b) for b in s.g.names)]


def pchip(ts, ys, t):
    """smooth through the keys, never past them"""
    ts, ys = np.array(ts, float), np.array(ys, float)
    if len(ts) == 1 or t <= ts[0]: return ys[0]
    if t >= ts[-1]: return ys[-1]
    h = np.diff(ts); d = np.diff(ys, axis=0) / h[:, None]; m = np.zeros_like(ys)
    for i in range(1, len(ts) - 1):
        a, b = d[i - 1], d[i]; w1, w2 = 2 * h[i] + h[i - 1], h[i] + 2 * h[i - 1]; ok = a * b > 0; m[i][ok] = (w1 + w2) / (w1 / a[ok] + w2 / b[ok])
    i = int(np.searchsorted(ts, t, 'right') - 1); x = (t - ts[i]) / h[i]; return ys[i] * (1 + 2 * x) * (1 - x) ** 2 + m[i] * h[i] * x * (1 - x) ** 2 + ys[i + 1] * x * x * (3 - 2 * x) + m[i + 1] * h[i] * x * x * (x - 1)


class Keys:
    """[(time, {channel: value})]; a channel a key does not name runs on between those that do; at the first and last key it is nought unless named"""
    def __init__(s, ks):
        s.end = ks[-1][0]; s.c = {}
        for i, (t, d) in enumerate(ks):
            for c, v in d.items(): s.c.setdefault(c, []).append((t, np.atleast_1d(np.array(v, float))))
        for c, l in s.c.items():
            if l[0][0] > 0: l.insert(0, (0., np.zeros_like(l[0][1]) if c[0] != '%' else np.ones(1)))

    def __call__(s, c, t, default=None):
        if c not in s.c: return default
        l = s.c[c]; return pchip([k[0] for k in l], [k[1] for k in l], t)

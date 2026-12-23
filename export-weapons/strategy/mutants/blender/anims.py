"""The movements of the three. python anims.py [name] -> anims_<name>.json and a check of the feet. fps, frames, events: msscript's (600 calls the script's event, 1004 a sound, 2001 the body falls)."""
from rig import *
S, C, PI2 = lambda p: math.sin(2 * math.pi * p), lambda p: math.cos(2 * math.pi * p), 2 * math.pi
STEP = ["common/npc_step1.wav", "common/npc_step3.wav", "common/npc_step2.wav", "common/npc_step4.wav"]
# legs: the bones from the trunk down, the last one stands on the ground; toe: from its joint to what touches the ground
LEGS = {'hound': {'F': (('armL', 'foreL', 'handL'), V(9, 0, -8.8)), 'H': (('thighL', 'shinL', 'metaL', 'footL'), V(8, 0, -2.8))},
        'breaker': {'F': (('armL', 'foreL', 'handL'), V(12, 0, -16)), 'H': (('thighL', 'shinL', 'footL'), V(13, 0, -7))}, 'reaper': {}}
sd = lambda b, side: b[:-1] + side if b.endswith('L') else b


def plant(P, kind, side, d=(0, 0, 0), pitch=0, w=1, tilt=0, yaw=0):
    """a foot stands d away from its place at rest, its heel up by pitch; tilt: the lean of the hock"""
    ch, toe = LEGS[P.g.n][kind]; ch = [sd(b, side) for b in ch]; W = E((0, pitch, 0)); T = P.g.piv[ch[-1]] + np.array(d, float) + toe - W @ toe
    if len(ch) == 4: M = E((0, tilt, 0)); H = T + M @ (P.g.piv[ch[2]] - P.g.piv[ch[3]]); P.two(ch[0], ch[1], ch[2], H, w); P.face(ch[2], (0, tilt, 0), w); P.face(ch[3], W, w); return 0
    o = P.two(ch[0], ch[1], ch[2], T, w); P.face(ch[2], (0, pitch, yaw), w); return o


def step(p, duty, travel, lift, rise=32, curl=55, reach=-14):
    """where a foot is at phase p of its stride: on the ground it goes back as fast as the body goes on"""
    p %= 1
    if p < duty: s = p / duty; return travel * (.5 - s), 0, rise * max(0, (s - .68) / .32) ** 2
    s = (p - duty) / (1 - duty); m = -(1 - duty) / duty; x = -.5 * (2 * s ** 3 - 3 * s * s + 1) + m * (s ** 3 - 2 * s * s + s) + .5 * (3 * s * s - 2 * s ** 3) + m * (s ** 3 - s * s)
    return travel * x, lift * math.sin(math.pi * s) ** .85, float(pchip([0, .3, .8, 1], [[rise], [curl], [reach], [0]], s)[0])


def keyed(P, K, t, loop=False):
    for b in P.g.names:
        v = K(b, t)
        if v is None and b.endswith('R'): v = K(b[:-1] + 'L', t); v = None if v is None else V(-v[0], v[1], -v[2])
        if v is not None: P.r[b] = tuple(v)
    m = K('_', t); P.up = np.zeros(3) if m is None else m
    for kind in LEGS[P.g.n]:
        for side in 'LR':
            d = K(kind + side, t, V(0, 0, 0, 0)); w = K('%' + kind + side, t); w = K('%' + kind, t, V(1)) if w is None else w
            if w[0] > 0: plant(P, kind, side, d[:3], d[3], float(w[0]), tilt=float((K('tilt' + side, t, K('tilt', t, V(0))))[0]))


CORE = {'hound': ('root', 'pelvis', 'chest'), 'breaker': ('root', 'pelvis', 'chest'), 'reaper': ('root', 'tail1')}
CHAIN = {'hound': ('neck head', 'tail1 tail2 tail3', 'armL foreL handL', 'armR foreR handR', 'thighL shinL metaL footL', 'thighR shinR metaR footR'), 'breaker': ('neck head', 'armL foreL handL', 'armR foreR handR', 'thighL shinL footL', 'thighR shinR footR'),
         'reaper': ('waist chest neck head', 'tail2 tail3', 'digL spadeL', 'digR spadeR', 'armL foreL bladeL', 'armR foreR bladeR')}
UP = V(0, 0, 1)


def limp(P, w):
    """a dead body: its trunk carries it, and each limb sinks from its joint until it lies on the ground (or is lifted onto it)"""
    g = P.g; core = np.isin(g.b, [g.names.index(b) for b in CORE[g.n]]); z = P.verts()[core][:, 2].min(); P.up = P.up - UP * z * w
    for ch in CHAIN[g.n]:
        for b in ch.split():
            R, t = P.G(b); J = R @ g.piv[b] + t; X = g.v[g.b == g.names.index(b)] @ R.T + t - J; d = X.mean(0); ax = np.cross(d, UP); L = np.linalg.norm(ax)
            if L < .15 * np.linalg.norm(d): ax = P.G(g.par[b])[0] @ V(0, 1, 0); ax = ax - UP * (ax @ UP); L = np.linalg.norm(ax)
            ax = -ax / (L or 1); K = np.array([[0, -ax[2], ax[1]], [ax[2], 0, -ax[0]], [-ax[1], ax[0], 0]]); el = math.degrees(math.asin(np.clip(d[2] / np.linalg.norm(d), -1, 1)))
            turn = lambda a: np.eye(3) + math.sin(math.radians(a)) * K + (1 - math.cos(math.radians(a))) * K @ K; low = lambda a: J[2] + (X @ turn(a).T)[:, 2].min(); s = 1 if low(1) < low(0) else -1; a = 0
            if low(0) > .3:
                while a < min(110 if b[:3] in ('arm', 'for', 'thi', 'shi', 'wai') else 38, el + 72) and low(s * (a + 2)) > 0: a += 2
            elif low(0) < -1.5:
                while a > -110 and low(s * a) < -1: a -= 2
            P.r[b] = P.G(g.par[b])[0].T @ turn(s * a * w) @ R


def make(rig, name, frames, fps, fn, loop=False, move=0, ev=(), settle=None, floor=True):
    """fn(P, t) poses P at t (0..1 of a loop, seconds of the others); settle: from that second on it lies on the ground"""
    out, low = [], []; mat = lambda v: v if isinstance(v, np.ndarray) and v.shape == (3, 3) else E(v)
    if settle is not None:   # how it lies in the end; every limb goes there the short way while the body falls
        P = rig.pose(); fn(P, (frames - 1) / fps); limp(P, 1); lies = {b: mat(P.r[b]) for ch in CHAIN[rig.n] for b in ch.split()}; deep = P.verts()[:, 2].min()
    for i in range(frames):
        P = rig.pose(); t = i / frames if loop else i / fps; fn(P, t); z = P.verts()[:, 2].min(); low.append(z)
        w = 0 if settle is None else min(1, max(0, (t - settle) / .30)); w = w * w * (3 - 2 * w)
        if floor and z < 0: P.up = P.up - V(0, 0, z * (1 - w))
        if w > 0:
            core = np.isin(P.g.b, [P.g.names.index(b) for b in CORE[P.g.n]])
            for b, R1 in lies.items():
                R0 = mat(P.r.get(b, (0, 0, 0))); D = R0.T @ R1; an = math.acos(max(-1, min(1, (np.trace(D) - 1) / 2)))
                if an < 1e-4: continue
                v = V(D[2, 1] - D[1, 2], D[0, 2] - D[2, 0], D[1, 0] - D[0, 1]); L = np.linalg.norm(v)
                if L < 1e-3: ax = V(0, 1, 0)
                else: ax = v / L
                K = np.array([[0, -ax[2], ax[1]], [ax[2], 0, -ax[0]], [-ax[1], ax[0], 0]]); P.r[b] = R0 @ (np.eye(3) + math.sin(an * w) * K + (1 - math.cos(an * w)) * K @ K)
            P.up = P.up - UP * P.verts()[core][:, 2].min() * w; z = P.verts()[:, 2].min()
            if z < deep * w - 2: P.up = P.up + UP * (deep * w - 2 - z)
        out.append(P.out())
    if loop: out.append(out[0])     # GoldSrc: the last frame of a loop is its first
    return dict(name=name, fps=fps, loop=loop, move=round(move, 2), ev=[list(e) for e in ev], M=out, low=(round(min(low), 1), round(max(low), 1)))


def key(rig, name, fps, ks, ev=(), settle=None, floor=True): K = Keys(ks); return make(rig, name, int(round(K.end * fps)) + 1, fps, lambda P, t: keyed(P, K, t), ev=ev, settle=settle, floor=floor)


def gait(rig, name, fps, n, travel, duty, ph, body, lift, rise, curl, x0=(0, 0), tilt=.0, sound=True):
    """ph: phase of each foot; body(P, p) poses the trunk; x0: the middle of the stance of fore and hind feet"""
    def fn(P, p):
        body(P, p)
        for f, q in ph.items():
            h = f[0] == 'H'; x, z, a = step(p + q, duty[h], travel[h], lift[h], rise[h], curl[h]); plant(P, f[0], f[1], (x + x0[h], 0, z), a, tilt=tilt * x + (a * .35 if h else 0))
    ev = sorted((int(round(((1 - q) % 1) * n)) % n, 1004, STEP[i % 4]) for i, (f, q) in enumerate(ph.items())) if sound else []
    return make(rig, name, n, fps, fn, True, travel[0] / duty[0], ev)


def hound(r):
    A = []
    def idle(P, p):
        b = S(p * 2); P.up = V(0, 0, -.8 + .6 * b); P.r.update(chest=(0, .8 * b, 0), pelvis=(0, -.6 * b, 1.5 * S(p)), neck=(0, 5 + 5 * S(p + .1), 11 * S(p)), head=(5 * S(p + .3), 4 * C(p), 12 * S(p - .05)), tail1=(0, -4, 7 * S(p * 2)), tail2=(0, -5, 10 * S(p * 2 - .12)), tail3=(0, -8, 14 * S(p * 2 - .24)))
        j = 4 + 4 * max(0, S(p * 4)); P.r.update(jawL=(0, j, j * .5), jawR=(0, j, -j * .5))
        for s in 'LR': plant(P, 'F', s), plant(P, 'H', s)
    A.append(make(r, 'idle', 48, 20, idle, True))
    def walk(P, p):
        P.up = V(0, 1.2 * S(p), -2.5 + .9 * S(p * 2 + .1)); P.r.update(root=(2 * S(p), 1.2 * S(p * 2), 0), pelvis=(-3 * S(p), 0, 6 * S(p + .1)), chest=(3 * S(p + .5), 0, -5 * S(p + .1)), neck=(0, 9 + 2.5 * S(p * 2 + .3), 4 * S(p + .1)), head=(0, -3 - 2 * S(p * 2 + .3), 3 * S(p)), tail1=(0, 2, 9 * S(p + .55)), tail2=(0, -4, 12 * S(p + .42)), tail3=(0, -6, 15 * S(p + .28)), jawL=(0, 5, 3))
        P.r['jawR'] = (0, 5, -3)
    A.append(gait(r, 'walk', 30, 26, (30, 30), (.64, .64), {'HL': 0, 'FL': .75, 'HR': .5, 'FR': .25}, walk, (6, 5), (26, 26), (48, 44), (0, 1), .35))
    def run(P, p): # a gallop: hind feet, stretch, fore feet, gathered
        f = C(p - .30); P.up = V(0, 0, -4 + 3.6 * S(p * 2 + .05) * .55 + 2.2 * f); P.r.update(root=(1.5 * S(p), -6.5 * S(p - .10), 0), pelvis=(0, -15 * C(p - .02), 0), chest=(0, 11 * C(p - .02), 0), neck=(0, 3 - 15 * C(p - .03), 0), head=(0, 3 + 7 * C(p + .02), 0), tail1=(0, 13 * C(p + .1) - 6, 3 * S(p)), tail2=(0, 12 * C(p - .03), 5 * S(p - .1)), tail3=(0, 12 * C(p - .16), 7 * S(p - .2)), jawL=(0, 12 + 5 * S(p), 8), jawR=(0, 12 + 5 * S(p), -8))
    A.append(gait(r, 'run', 30, 13, (42, 42), (.29, .29), {'HL': 0, 'HR': .90, 'FL': .50, 'FR': .39}, run, (10, 9), (40, 46), (74, 62), (4, 5), .55))
    # the bite: down and back, out and shut, a shake
    A.append(key(r, 'attack1', 30, [(0, {}), (.17, {'_': (-13, 0, -9), 'root': (0, 2, 0), 'neck': (0, -34, 0), 'head': (0, 6, 0), 'jawL': (0, 22, 16), 'tail1': (0, 14, 0), 'tail2': (0, 10, 0)}), (.27, {'_': (17, 0, -3), 'root': (0, 0, 0), 'neck': (0, 4, 0), 'head': (0, -8, 0), 'jawL': (0, 36, 28), 'FR': (20, 0, 0, 0), 'HL': (3, 0, 0, 24), 'tail1': (0, -10, 0)}), (.33, {'_': (21, 0, -5), 'neck': (0, 14, 0), 'head': (0, 10, 0), 'jawL': (0, -4, -2), 'FR': (20, 0, 0, 0), 'HL': (3, 0, 0, 30)}), (.42, {'_': (15, 0, -6), 'neck': (0, 12, 15), 'head': (20, 6, 13), 'jawL': (0, -4, -2), 'FR': (20, 0, 0, 0)}), (.51, {'_': (9, 0, -5), 'neck': (0, 9, -13), 'head': (-18, 5, -11), 'jawL': (0, -3, -2), 'HL': (0, 0, 0, 0), 'FR': (10, 0, 5, 20), 'tail1': (0, -4, 8)}), (.70, {'_': (0, 0, 0), 'neck': (0, 0, 0), 'head': (0, 0, 0), 'jawL': (0, 0, 0), 'root': (0, 0, 0), 'FR': (0, 0, 0, 0), 'tail1': (0, 0, 0), 'tail2': (0, 0, 0)})], [(9, 600, 'frame_attack')]))
    # the claws: up on the hind legs, right and left
    A.append(key(r, 'attack2', 30, [(0, {'%F': 1}), (.20, {'_': (-6, 0, 1), 'root': (0, -30, 0), 'pelvis': (0, 8, 0), 'neck': (0, 18, 0), 'head': (0, 12, 0), 'jawL': (0, 22, 16), '%F': 0, 'armL': (0, -28, -6), 'foreL': (0, 34, 0), 'handL': (0, 20, 0), 'armR': (0, -74, 20), 'foreR': (0, 6, 0), 'handR': (0, -10, 0), 'tail1': (0, 24, 0), 'tail2': (0, -10, 0)}), (.33, {'_': (6, 0, 0), 'root': (8, -22, 16), 'neck': (0, 18, -10), 'armR': (0, -44, 26), 'foreR': (0, 16, 0), 'handR': (0, 46, 0), 'armL': (0, -76, -20), 'foreL': (0, 6, 0), 'handL': (0, -10, 0)}), (.50, {'_': (10, 0, -2), 'root': (-8, -16, -16), 'neck': (0, 14, 12), 'head': (0, 8, 0), 'armL': (0, -40, -26), 'foreL': (0, 18, 0), 'handL': (0, 46, 0), 'armR': (0, -14, 0), 'foreR': (0, 14, 0), 'handR': (0, 10, 0), 'jawL': (0, 28, 20), '%F': 0}), (.66, {'_': (4, 0, -4), 'root': (0, -2, 0), '%F': 1, 'tail1': (0, 4, 0)}), (.84, {'_': (0, 0, 0), 'root': (0, 0, 0), 'pelvis': (0, 0, 0), 'neck': (0, 0, 0), 'head': (0, 0, 0), 'jawL': (0, 0, 0), 'armL': (0, 0, 0), 'foreL': (0, 0, 0), 'handL': (0, 0, 0), 'armR': (0, 0, 0), 'foreR': (0, 0, 0), 'handR': (0, 0, 0), 'tail1': (0, 0, 0), 'tail2': (0, 0, 0)})], [(10, 600, 'frame_attack'), (15, 600, 'frame_attack')]))
    # the leap: crouch, off, long in the air with claws ahead, down on the fore feet
    AIR = {'_': (6, 0, 20), 'root': (0, -20, 0), 'pelvis': (0, 0, 0), 'chest': (0, -4, 0), 'neck': (0, 8, 0), 'head': (0, 4, 0), 'jawL': (0, 24, 22), 'armL': (0, -52, 8), 'foreL': (0, 8, 0), 'handL': (0, 34, 0), 'armR': (0, -36, -8), 'foreR': (0, 22, 0), 'handR': (0, 34, 0), 'thighL': (0, 66, 0), 'shinL': (0, -46, 0), 'metaL': (0, 58, 0), 'footL': (0, 34, 0), 'tail1': (0, 14, 6), 'tail2': (0, -14, 8), 'tail3': (0, -16, 8), '%F': 0, '%H': 0}
    zero = {k: (0, 0, 0) for k in AIR if k[0] != '%'}
    A.append(key(r, 'leap', 30, [(0, {}), (.26, {'_': (-9, 0, -13), 'root': (0, 5, 0), 'pelvis': (0, 8, 0), 'neck': (0, -12, 0), 'head': (0, -4, 0), 'jawL': (0, 8, 5), 'tail1': (0, 16, 0), 'tail2': (0, 10, 0), '%F': 1, '%H': 1}), (.36, {'_': (12, 0, 2), 'root': (0, -26, 0), 'pelvis': (0, 6, 0), '%F': 0, '%H': 1, 'armL': (0, -30, 4), 'foreL': (0, 40, 0), 'handL': (0, 40, 0), 'armR': (0, -22, -4), 'foreR': (0, 44, 0), 'handR': (0, 40, 0), 'HL': (0, 0, 0, 40), 'HR': (0, 0, 0, 40), 'tilt': 34, 'jawL': (0, 14, 12)}), (.48, AIR), (.64, {**AIR, 'root': (0, -4, 0), '_': (6, 0, 19), 'armL': (0, -50, 6), 'thighL': (0, 48, 0), 'jawL': (0, 26, 24)}), (.76, {'_': (2, 0, 0), 'root': (0, 14, 0), '%F': 1, '%H': 0, 'thighL': (0, -4, 0), 'shinL': (0, 10, 0), 'metaL': (0, 24, 0), 'footL': (0, 20, 0), 'neck': (0, -6, 0), 'jawL': (0, -3, 0), 'tail1': (0, -18, 0)}), (.86, {'_': (0, 0, -10), 'root': (0, 6, 0), '%H': 1, 'HL': (0, 0, 0, 0), 'HR': (0, 0, 0, 0), 'tilt': 0, 'tail1': (0, -6, 0)}), (1.06, {**zero, '%F': 1, '%H': 1})], [(11, 600, 'frame_leap'), (16, 600, 'frame_attack')], floor=True))
    A.append(key(r, 'flinch', 30, [(0, {}), (.10, {'_': (-9, 2, -7), 'root': (10, -8, 8), 'neck': (0, -16, 20), 'head': (14, -12, 16), 'jawL': (0, 20, 14), 'tail1': (0, 20, -10)}), (.24, {'_': (-6, 1, -6), 'root': (4, 2, 4), 'neck': (0, 8, -6), 'head': (-6, 4, -8)}), (.46, {'_': (0, 0, 0), 'root': (0, 0, 0), 'neck': (0, 0, 0), 'head': (0, 0, 0), 'jawL': (0, 0, 0), 'tail1': (0, 0, 0)})]))
    # deaths: the fore legs give way, it falls on its side and stretches; or shot down running, over its head
    LIE = {'root': (82, 4, 6), 'pelvis': (4, 6, 0), 'chest': (0, -4, 0), 'neck': (0, 20, 10), 'head': (0, 14, 8), 'jawL': (0, 16, 12), 'jawR': (0, 8, -4), 'armL': (-24, -20, 0), 'foreL': (-8, 30, 0), 'handL': (0, 34, 0), 'armR': (0, -40, 0), 'foreR': (0, 12, 0), 'handR': (0, 28, 0), 'thighL': (-26, 4, 0), 'shinL': (-6, 4, 0), 'metaL': (0, 24, 0), 'footL': (0, 36, 0), 'thighR': (0, 32, 0), 'shinR': (0, -26, 0), 'metaR': (0, 30, 0), 'footR': (0, 40, 0), 'tail1': (0, -6, 6), 'tail2': (0, -4, 12), 'tail3': (0, 0, 14)}
    A.append(key(r, 'die1', 30, [(0, {'%F': 1, '%H': 1}), (.16, {'_': (4, 0, -14), 'root': (8, 14, 0), 'neck': (0, -26, -8), 'head': (0, -18, 0), 'jawL': (0, 26, 20), '%F': 1, '%H': 1, 'FL': (-8, 4, 0, 40), 'FR': (4, 0, 0, 10)}), (.44, {**LIE, '_': (6, -8, -24), 'root': (74, 6, 4), 'neck': (0, 4, -10), 'head': (0, -6, -14), 'tail1': (0, -20, 0), '%F': 0, '%H': 0}), (.56, {**LIE, '_': (6, -9, -24), 'neck': (0, 24, 12), 'thighL': (-10, -4, 0), 'tail1': (0, -10, 6)}), (.74, {**LIE, '_': (6, -9, -24), 'thighL': (-28, 14, 0), 'footL': (0, 46, 0), 'armL': (-26, -30, 0)}), (1.2, {**LIE, '_': (6, -9, -24)})], [(14, 2001, '')], settle=.30))
    BACK = {'root': (-86, 6, 24), 'pelvis': (0, -14, 0), 'chest': (0, 10, 0), 'neck': (0, 34, -14), 'head': (0, 20, -10), 'jawL': (0, 22, 18), 'jawR': (0, 14, -12), 'armL': (0, -10, 0), 'foreL': (0, 52, 0), 'handL': (0, 50, 0), 'armR': (24, 6, 0), 'foreR': (8, 40, 0), 'handR': (0, 46, 0), 'thighL': (0, -16, 0), 'shinL': (0, 20, 0), 'metaL': (0, 26, 0), 'footL': (0, 44, 0), 'thighR': (26, 6, 0), 'shinR': (6, 0, 0), 'metaR': (0, 30, 0), 'footR': (0, 44, 0), 'tail1': (0, 12, -10), 'tail2': (0, 10, -14), 'tail3': (0, 6, -14)}
    A.append(key(r, 'die2', 30, [(0, {'%F': 1, '%H': 1}), (.14, {'_': (14, 0, -16), 'root': (0, 30, 0), 'neck': (0, 26, 0), 'head': (0, 22, 0), 'jawL': (0, 20, 16), '%F': .3, '%H': 1, 'armL': (0, 40, 0), 'foreL': (0, 30, 0), 'handL': (0, 60, 0), 'HL': (0, 0, 0, 40), 'HR': (0, 0, 0, 40)}), (.34, {**BACK, '_': (34, 0, -4), 'root': (-34, 64, 18), 'neck': (0, 48, 0), 'head': (0, 40, 0), 'tail1': (0, -34, 0), 'tail2': (0, -24, 0), '%F': 0, '%H': 0}), (.56, {**BACK, '_': (46, 6, -22), 'root': (-80, 22, 26), 'thighL': (0, 24, 0), 'tail1': (0, -10, -20)}), (.68, {**BACK, '_': (48, 7, -24), 'root': (-88, 6, 24), 'thighL': (0, -26, 0), 'tail1': (0, 16, -10)}), (1.2, {**BACK, '_': (48, 7, -24)})], [(18, 2001, '')], settle=.36))
    return A


def breaker(r):
    A = []
    def idle(P, p):
        b = S(p); P.up = V(0, 0, -2 + 1.3 * b); P.r.update(root=(.8 * S(p - .2), 0, 0), chest=(0, -1.6 * b, 0), pelvis=(0, 1 * b, 0), neck=(0, 3 - 3 * S(p - .12), 6 * S(p + .3)), head=(2 * S(p + .3), 4 * S(p - .15), 5 * S(p + .22)), jaw=(0, 6 + 5 * S(p - .1), 0))
        for s in 'LR': plant(P, 'F', s), plant(P, 'H', s)
    A.append(make(r, 'idle', 48, 16, idle, True))
    def walk(P, p):
        P.up = V(1.5 * S(p * 2), 3.4 * S(p + .02), -7 + 1.7 * S(p * 2 + .2)); P.r.update(root=(4.5 * S(p + .02), 1.2 * S(p * 2 + .3), 3.5 * S(p + .25)), pelvis=(-5 * S(p + .05), 0, 4 * S(p + .2)), chest=(-2 * S(p), 1.5 * S(p * 2), -6 * S(p + .25)), neck=(0, 4 + 2 * S(p * 2 + .1), 4 * S(p + .22)), head=(-3 * S(p), 2 * S(p * 2 - .05), 3 * S(p + .15)), jaw=(0, 6 + 3 * S(p * 2), 0))
    A.append(gait(r, 'walk', 24, 30, (34, 34), (.66, .66), {'HL': 0, 'FL': .72, 'HR': .5, 'FR': .22}, walk, (10, 8), (18, 24), (34, 30), (-6, 4)))
    def run(P, p): # a heavy lope: fists, then feet
        P.up = V(0, 1.5 * S(p), -9 + 4.2 * S(p + .42)); P.r.update(root=(2.5 * S(p), 7 * S(p + .10), 0), pelvis=(0, -9 * C(p + .12), 0), chest=(0, 6 * C(p + .12), -4 * S(p)), neck=(0, 12 - 4 * C(p), 0), head=(0, 10 + 5 * C(p + .1), 0), jaw=(0, 14 + 5 * S(p), 0))
    A.append(gait(r, 'run', 30, 20, (44, 44), (.38, .38), {'FL': 0, 'FR': .87, 'HL': .52, 'HR': .42}, run, (15, 13), (24, 34), (46, 48), (-4, 4)))
    # the fist: weight to the left, the right fist up and round
    A.append(key(r, 'attack1', 30, [(0, {'%FR': 1}), (.36, {'_': (-8, 7, -3), 'root': (-9, -12, -14), 'chest': (0, -8, -16), 'neck': (0, 8, 16), 'head': (0, 8, 10), 'jaw': (0, 16, 0), '%FR': 0, 'armR': (26, -96, 18), 'foreR': (0, -46, 0), 'handR': (0, 10, 0)}), (.50, {'_': (9, 0, -8), 'root': (5, 10, 13), 'chest': (0, 10, 16), 'neck': (0, 0, -16), 'head': (0, -2, -10), 'jaw': (0, 24, 0), '%FR': .55, 'FR': (30, 5, 26, -12), 'armR': (6, -72, 16), 'foreR': (0, 6, 0), 'handR': (0, 20, 0), 'HR': (6, 0, 0, 18)}), (.58, {'_': (11, 1, -11), 'root': (7, 14, 16), 'chest': (0, 13, 18), 'neck': (0, -6, -16), 'jaw': (0, 20, 0), '%FR': 1, 'FR': (30, 5, 0, 0), 'HR': (6, 0, 0, 22)}), (.80, {'_': (6, 0, -7), 'root': (3, 6, 7), 'chest': (0, 5, 7), '%FR': 1, 'FR': (14, 2, 7, 16), 'HR': (3, 0, 0, 8)}), (1.10, {'_': (0, 0, 0), 'root': (0, 0, 0), 'chest': (0, 0, 0), 'neck': (0, 0, 0), 'head': (0, 0, 0), 'jaw': (0, 0, 0), '%FR': 1, 'FR': (0, 0, 0, 0), 'armR': (0, 0, 0), 'foreR': (0, 0, 0), 'handR': (0, 0, 0), 'HR': (0, 0, 0, 0)})], [(16, 600, 'frame_attack')]))
    # the ram: back on its haunches, then all of it behind the plate
    A.append(key(r, 'attack2', 30, [(0, {}), (.36, {'_': (-17, 0, -12), 'root': (0, 4, 0), 'chest': (0, 5, 0), 'neck': (0, 14, 0), 'head': (0, 18, 0), 'jaw': (0, 2, 0)}), (.50, {'_': (24, 0, -6), 'root': (0, 6, 0), 'chest': (0, 4, 0), 'neck': (0, 2, 0), 'head': (0, 10, 0), 'HL': (6, 0, 0, 34), 'HR': (6, 0, 0, 34)}), (.60, {'_': (26, 0, 1), 'root': (0, -8, 0), 'chest': (0, -7, 0), 'neck': (0, -20, 0), 'head': (0, -18, 0), 'jaw': (0, 24, 0), 'HL': (6, 0, 0, 34), 'HR': (6, 0, 0, 34)}), (.84, {'_': (10, 0, -5), 'root': (0, 0, 0), 'chest': (0, 0, 0), 'neck': (0, 4, 0), 'head': (0, 4, 0), 'jaw': (0, 10, 0), 'HL': (3, 0, 3, 14), 'HR': (3, 0, 3, 14)}), (1.12, {'_': (0, 0, 0), 'neck': (0, 0, 0), 'head': (0, 0, 0), 'jaw': (0, 0, 0), 'HL': (0, 0, 0, 0), 'HR': (0, 0, 0, 0)})], [(15, 600, 'frame_attack')]))
    # the slam: up, both fists over its head, down with everything; the ground shakes
    UP = {'_': (-6, 0, 3), 'root': (0, -22, 0), 'chest': (0, -14, 0), 'neck': (0, 12, 0), 'head': (0, 14, 0), 'jaw': (0, 26, 0), 'armL': (-14, -112, 0), 'foreL': (0, -38, 14), 'handL': (0, 20, 0), '%F': 0}
    A.append(key(r, 'slam', 30, [(0, {'%F': 1}), (.20, {'_': (-2, 0, -10), 'root': (0, 6, 0), 'neck': (0, 4, 0), 'jaw': (0, 4, 0), '%F': 1}), (.62, UP), (.78, {**UP, 'root': (0, -25, 0), 'armL': (-12, -120, 0), 'jaw': (0, 30, 0)}), (.92, {'_': (8, 0, -16), 'root': (0, 14, 0), 'chest': (0, 12, 0), 'neck': (0, -12, 0), 'head': (0, -8, 0), 'jaw': (0, 30, 0), '%F': 1, 'FL': (8, -4, 0, 0), 'FR': (8, 4, 0, 0), 'armL': (0, -62, 0), 'foreL': (0, 0, 0), 'handL': (0, 0, 0), 'HL': (0, 0, 0, 26), 'HR': (0, 0, 0, 26)}), (1.02, {'_': (8, 0, -19), 'root': (0, 13, 0), 'chest': (0, 13, 0), 'neck': (0, 4, 0), 'head': (0, 6, 0), '%F': 1, 'FL': (8, -4, 0, 0), 'FR': (8, 4, 0, 0), 'HL': (0, 0, 0, 10), 'HR': (0, 0, 0, 10)}), (1.26, {'_': (6, 0, -12), 'root': (0, 7, 0), 'chest': (0, 7, 0), 'jaw': (0, 12, 0), 'FL': (8, -4, 0, 0), 'FR': (8, 4, 0, 0), 'HL': (0, 0, 0, 0), 'HR': (0, 0, 0, 0)}), (1.60, {**{k: (0, 0, 0) for k in UP if k[0] != '%'}, '%F': 1, 'FL': (0, 0, 0, 0), 'FR': (0, 0, 0, 0)})], [(28, 600, 'frame_slam')]))
    A.append(key(r, 'flinch', 30, [(0, {}), (.12, {'_': (-7, 3, -5), 'root': (6, -5, 5), 'chest': (0, -5, 6), 'neck': (0, -10, 14), 'head': (8, -10, 12), 'jaw': (0, 24, 0)}), (.30, {'_': (-3, 1, -4), 'root': (-1, 2, 0), 'neck': (0, 6, -4), 'head': (0, 6, -4), 'jaw': (0, 10, 0)}), (.56, {'_': (0, 0, 0), 'root': (0, 0, 0), 'chest': (0, 0, 0), 'neck': (0, 0, 0), 'head': (0, 0, 0), 'jaw': (0, 0, 0)})]))
    # deaths: onto its plate, or a stagger and over on its side
    FACE = {'root': (5, 10, 4), 'pelvis': (0, 4, 0), 'chest': (0, 6, 0), 'neck': (0, -14, 8), 'head': (10, -22, 10), 'jaw': (0, -6, 0), 'armL': (62, 24, -10), 'foreL': (0, 30, 0), 'handL': (0, 30, 0), 'armR': (-36, -58, 0), 'foreR': (0, -30, 0), 'handR': (0, 0, 0), 'thighL': (26, -52, 0), 'shinL': (0, 92, 0), 'footL': (0, 60, 0), 'thighR': (-30, -40, 0), 'shinR': (0, 86, 0), 'footR': (0, 60, 0)}
    A.append(key(r, 'die1', 30, [(0, {'%F': 1, '%H': 1}), (.22, {'_': (-8, 0, -4), 'root': (0, -12, 0), 'chest': (0, -6, 0), 'neck': (0, -10, 8), 'head': (0, -14, 6), 'jaw': (0, 30, 0), '%F': 1, '%H': 1, 'FL': (0, 0, 6, 20)}), (.60, {'_': (4, 0, -20), 'root': (-4, 4, 0), 'neck': (0, 16, 0), 'head': (0, 14, 0), 'jaw': (0, 14, 0), '%F': 1, '%H': .5, 'FL': (10, 8, 0, 10), 'FR': (14, -10, 0, 0), 'thighL': (-10, -30, 0), 'shinL': (0, 60, 0), 'footL': (0, 40, 0)}), (.95, {**FACE, '_': (16, 0, -40), '%F': 0, '%H': 0, 'neck': (0, -26, 8), 'head': (10, -34, 10)}), (1.08, {**FACE, '_': (16, 0, -44), 'root': (4, 13, 4)}), (1.45, {**FACE, '_': (16, 0, -44), 'neck': (0, -16, 7), 'handL': (0, 36, 0), 'root': (5, 10.6, 4)}), (1.9, {**FACE, '_': (16, 0, -44)})], [(29, 2001, '')], settle=.80))
    SIDE = {'root': (86, -4, 10), 'pelvis': (8, 0, 0), 'chest': (-6, -4, 0), 'neck': (0, 8, 14), 'head': (0, 14, 12), 'jaw': (0, 22, 0), 'armL': (-46, -34, 0), 'foreL': (-24, -10, 0), 'handL': (0, 44, 0), 'armR': (0, -70, 0), 'foreR': (0, -26, 0), 'handR': (0, 20, 0), 'thighL': (-32, -26, 0), 'shinL': (-8, 34, 0), 'footL': (0, 36, 0), 'thighR': (0, 14, 0), 'shinR': (0, 10, 0), 'footR': (0, 40, 0)}
    A.append(key(r, 'die2', 30, [(0, {'%F': 1, '%H': 1}), (.20, {'_': (-10, 6, 0), 'root': (-10, -16, -6), 'neck': (0, -14, -10), 'head': (0, -14, 0), 'jaw': (0, 30, 0), '%F': .4, '%H': 1, 'armL': (0, -50, 0), 'foreL': (0, -20, 0)}), (.52, {'_': (-14, -10, -4), 'root': (22, -10, 6), 'neck': (0, 8, 14), 'head': (0, 10, 10), 'jaw': (0, 18, 0), '%F': .2, '%H': 1, 'HR': (0, -10, 0, 0), 'armL': (0, -76, 0), 'foreL': (0, -30, 0), 'armR': (0, -40, 0)}), (.90, {**SIDE, '_': (-14, -30, -16), 'root': (76, -6, 10), 'neck': (0, 0, -8), '%F': 0, '%H': 0}), (1.04, {**SIDE, '_': (-14, -32, -18), 'root': (89, -4, 10), 'armL': (-22, -40, 0), 'thighL': (-12, -30, 0)}), (1.24, {**SIDE, '_': (-14, -32, -18), 'root': (84, -4, 10)}), (1.9, {**SIDE, '_': (-14, -32, -18)})], [(28, 2001, '')], settle=.62))
    return A


def reaper(r):
    A = []; N = 5
    def tail(P, p, a, k=.16): P.r.update(tail1=(0, 0, a * S(p)), tail2=(0, 0, a * 1.3 * S(p - k)), tail3=(0, 0, a * 1.6 * S(p - 2 * k)))
    def legs(P, p, a, lift, duty=.6, kx=.2):
        for i in range(N):
            for side, o in (('L', 0), ('R', .5)):
                q = (p + i * kx + o) % 1; f = 1 if side == 'L' else -1
                if q < duty: s = q / duty; y, z = a * (1 - 2 * s), 0
                else: s = (q - duty) / (1 - duty); y, z = -a * math.cos(math.pi * s), lift * math.sin(math.pi * s)
                P.r[f'leg{i + 1}{side}'] = (z * f, 0, -y * f * -1 * -1)
    def petals(P, o, w=0):
        for s, f in (('L', 1), ('R', -1)): P.r['petal1' + s] = (-o * .7 * f, -o, (o + w) * f); P.r['petal2' + s] = (o * .7 * f, o, (o + w) * f)
    def arms(P, d, L=None, R=None):
        for s, f, q in (('L', 1, L or d), ('R', -1, R or d)):
            for b, v in zip(('arm', 'fore', 'blade'), q): P.r[b + s] = (v[0] * f, v[1], v[2] * f)
    REST = ((0, 0, 0), (0, 0, 0), (0, 0, 0))
    def idle(P, p):
        tail(P, p, 5); b = S(p * 2); P.r.update(waist=(3 * S(p), 2 * b, 0), chest=(-2 * S(p + .05), -2 * b, 5 * S(p + .1)), neck=(0, 3 * S(p * 2 + .15), 7 * S(p + .15)), head=(4 * S(p), 5 * S(p * 2 + .2), 9 * S(p + .2))); petals(P, -9 + 8 * S(p * 2 + .1)); arms(P, ((0, 4 * b, 2 * b), (0, -5 * b, 0), (0, 4 * S(p * 2 + .2), 0)))
        for s, f in (('L', 0), ('R', .5)): P.r['dig' + s] = (0, 9 * S(p * 2 + f), 0)
        legs(P, 0, 0, 0)
    A.append(make(r, 'idle', 48, 16, idle, True))
    def crawl(n, fps, a, amp, lean, spd):
        def fn(P, p):
            tail(P, p + .25, amp); P.up = V(0, 1.5 * S(p), 0); P.r.update(root=(0, 0, amp * .4 * S(p + .4)), waist=(3.5 * S(p), lean * 1.05 + 2 * S(p * 2), 0), chest=(-2 * S(p + .1), -lean * .22 + 2 * S(p * 2 + .1), -amp * .35 * S(p + .35)), neck=(0, -lean * .34 + 2 * S(p * 2 + .2), 0), head=(-2 * S(p), -lean * .2 + 3 * S(p * 2 + .3), 3 * S(p + .3))); petals(P, -12 + lean * .5 + 4 * S(p * 2))
            arms(P, REST, ((0, 6 + 7 * S(p) - lean * .75, 0), (0, -6 + 6 * S(p + .1) - lean * .25, 0), (0, 10 * S(p + .2) + lean * .55, 0)), ((0, 6 + 7 * S(p + .5) - lean * .75, 0), (0, -6 + 6 * S(p + .6) - lean * .25, 0), (0, 10 * S(p + .7) + lean * .55, 0)))
            for s, f in (('L', 0), ('R', .5)): P.r['dig' + s] = (0, -10 + 26 * S(p + f), 10 * C(p + f) * (1 if s == 'L' else -1))
            legs(P, p, a, 26)
        return make(r, n, spd[0], fps, fn, True, 2 * 14 * math.sin(math.radians(a)) / .6, [(0, 1004, 'common/npc_step1.wav'), (spd[0] // 2, 1004, 'common/npc_step3.wav')])
    A += [crawl('walk', 30, 26, 9, 6, (13,)), crawl('run', 40, 40, 17, 38, (9,))]
    def rp(o): return {'petal1L': (-o * .7, -o, o), 'petal2L': (o * .7, o, o)}
    z = lambda *b: {k: (0, 0, 0) for k in b}
    ALL = z('waist', 'chest', 'neck', 'head', 'petal1L', 'petal2L', 'armL', 'foreL', 'bladeL', 'armR', 'foreR', 'bladeR', 'digL', 'tail1', 'tail2', 'tail3')
    # one scythe from above, right to left
    A.append(key(r, 'attack1', 30, [(0, {}), (.26, {'waist': (0, -9, -10), 'chest': (0, -10, -20), 'neck': (0, 4, 14), 'head': (0, 6, 12), **rp(14), 'armR': (10, -34, 26), 'foreR': (0, -42, 8), 'bladeR': (0, -58, 0), 'armL': (0, 8, 0), 'tail1': (0, 0, 10), 'tail2': (0, 0, 12)}), (.38, {'waist': (0, 13, 8), 'chest': (0, 16, 16), 'neck': (0, 2, -10), 'head': (0, 0, -8), **rp(24), 'armR': (0, 10, 22), 'foreR': (0, 6, 14), 'bladeR': (0, 14, 0), 'tail1': (0, 0, -8), 'tail2': (0, 0, -6)}), (.46, {'waist': (0, 17, 12), 'chest': (0, 21, 22), 'neck': (0, 0, -14), 'head': (0, -2, -10), **rp(18), 'armR': (0, 22, 28), 'foreR': (0, 10, 18), 'bladeR': (0, 30, 0), 'tail1': (0, 0, -11)}), (.88, ALL)], [(11, 600, 'frame_attack')]))
    # both scythes together and the bite
    A.append(key(r, 'attack2', 30, [(0, {}), (.32, {'waist': (0, -12, 0), 'chest': (0, -16, 0), 'neck': (0, 0, 0), 'head': (0, -6, 0), **rp(24), 'armL': (-6, -22, 34), 'foreL': (0, -34, 26), 'bladeL': (0, -44, 0), 'digL': (0, -40, 20), 'armR': (6, -22, -34), 'foreR': (0, -34, -26), 'bladeR': (0, -44, 0), 'tail1': (0, 5, 0)}), (.45, {'waist': (0, 16, 0), 'chest': (0, 18, 0), 'neck': (0, 8, 0), 'head': (0, 4, 0), **rp(30), 'armL': (0, 8, -22), 'foreL': (0, 4, -24), 'bladeL': (0, 14, 0), 'digL': (0, -20, -16), 'armR': (0, 8, 22), 'foreR': (0, 4, 24), 'bladeR': (0, 14, 0)}), (.58, {'waist': (0, 22, 0), 'chest': (0, 24, 0), 'neck': (0, 18, 0), 'head': (0, 10, 0), **rp(-20), 'armL': (0, 12, -24), 'foreL': (0, 6, -26), 'bladeL': (0, 24, 0), 'digL': (0, 0, -10)}), (1.02, ALL)], [(14, 600, 'frame_attack'), (17, 600, 'frame_bite')]))
    # under the sand: it lies down, digs, sinks to its back plates; lies in wait; bursts out
    FLAT = {'waist': (0, 62, 0), 'chest': (0, 20, 0), 'neck': (0, 4, 0), 'head': (0, -14, 0), **rp(-20), 'armL': (0, -10, -8), 'foreL': (0, -12, -6), 'bladeL': (0, -8, 0), 'digL': (0, -70, 10), 'tail1': (0, 0, 0), 'tail2': (0, 0, 0), 'tail3': (0, 0, 0)}
    B = dict(floor=False); A.append(key(r, 'burrow', 30, [(0, {}), (.40, {**FLAT, '_': (-14, 0, 3)}), (.58, {**FLAT, '_': (-14, 2, -6), 'root': (3, 5, 4), 'tail1': (0, 0, 14), 'digL': (0, -30, 20)}), (.76, {**FLAT, '_': (-14, -2, -16), 'root': (-3, 4, -4), 'tail1': (0, 0, -14), 'digL': (0, -80, 0)}), (.94, {**FLAT, '_': (-14, 1, -24), 'root': (2, 2, 3), 'tail1': (0, 0, 10)}), (1.14, {**FLAT, '_': (-14, 0, -30), 'root': (0, 0, 0)})], [(12, 600, 'frame_dig'), (32, 600, 'frame_buried')], **B))
    K0 = Keys([(0, {**FLAT, '_': (-14, 0, -30)}), (1, {**FLAT, '_': (-14, 0, -30)})])
    def lie(P, p): keyed(P, K0, 0); P.up = P.up + V(0, 0, .5 * S(p)); P.r['tail1'] = (0, 0, 2 * S(p)); P.r['tail2'] = (0, 0, 3 * S(p - .2))
    A.append(make(r, 'buried', 30, 12, lie, True, floor=False))
    A.append(key(r, 'burst', 30, [(0, {**FLAT, '_': (-14, 0, -30)}), (.10, {**FLAT, '_': (-14, 0, -33)}), (.26, {'_': (2, 0, 3), 'waist': (0, -14, 0), 'chest': (0, -12, 0), 'neck': (0, -6, 0), 'head': (0, -8, 0), **rp(32), 'armL': (-10, -30, 40), 'foreL': (0, -40, 26), 'bladeL': (0, -50, 0), 'digL': (0, -50, 30), 'armR': (10, -30, -40), 'foreR': (0, -40, -26), 'bladeR': (0, -50, 0)}), (.38, {'_': (3, 0, 0), 'waist': (0, -6, 0), 'chest': (0, -8, 0), **rp(30), 'armL': (-8, -26, 38), 'armR': (8, -26, -38)}), (.52, {'_': (4, 0, 0), 'waist': (0, 20, 0), 'chest': (0, 20, 0), 'neck': (0, 10, 0), 'head': (0, 4, 0), **rp(20), 'armL': (0, 10, -14), 'foreL': (0, 4, -16), 'bladeL': (0, 14, 0), 'digL': (0, 0, 0), 'armR': (0, 10, 14), 'foreR': (0, 4, 16), 'bladeR': (0, 14, 0)}), (.96, {**ALL, '_': (0, 0, 0)})], [(5, 600, 'frame_burst'), (15, 600, 'frame_attack')], **B))
    A.append(key(r, 'flinch', 30, [(0, {}), (.10, {'waist': (0, -9, 0), 'chest': (6, -14, 12), 'neck': (0, -14, 10), 'head': (10, -10, 14), **rp(26), 'armL': (0, -16, 14), 'bladeL': (0, -24, 0)}), (.26, {'waist': (0, 4, 0), 'chest': (0, 6, -4), 'neck': (0, 8, 0), 'head': (0, 4, 0), **rp(4)}), (.50, ALL)]))
    # deaths: it folds forward onto its scythes; or straightens, turns and falls on its back
    DN = {'waist': (8, 58, 0), 'chest': (10, 24, 8), 'neck': (0, -8, 14), 'head': (24, -64, 18), 'petal1L': (10, 12, -6), 'petal2L': (6, -10, 14), 'armL': (-24, 34, 40), 'foreL': (0, 30, 34), 'bladeL': (0, -34, 0), 'armR': (14, -20, -26), 'foreR': (0, -30, -30), 'bladeR': (0, -30, 0), 'digL': (0, 60, 40), 'tail1': (0, 0, 10), 'tail2': (0, 0, 16), 'tail3': (0, 0, 20)}
    A.append(key(r, 'die1', 30, [(0, {}), (.18, {'waist': (0, -14, 0), 'chest': (0, -18, 10), 'neck': (0, -16, 0), 'head': (0, -14, 0), **rp(34), 'armL': (0, -30, 30), 'foreL': (0, -20, 0), 'bladeL': (0, -30, 0), 'armR': (0, -30, -30), 'foreR': (0, -20, 0), 'bladeR': (0, -30, 0)}), (.42, {'waist': (4, 6, 0), 'chest': (4, 10, 4), 'neck': (0, -6, 6), 'head': (0, -8, 8), **rp(20)}), (.80, {**DN, '_': (0, 0, 0), 'neck': (0, -20, 14), 'head': (16, -70, 16)}), (.94, {**DN, 'waist': (8, 52, 0)}), (1.06, DN), (1.5, DN)], [(24, 2001, '')], settle=.52))
    # it rears, twists and goes over backwards, the tail sweeping round on the sand; lies stretched out on its back, legs up, the scythes flat to both sides
    BK = {'_': (22, 0, 0), 'yaw': 180, 'roll': -180, 'waist': (0, 68, 5), 'chest': (0, 21, -8), 'neck': (0, -30, 9), 'head': (0, -50, 10), 'petal1L': (-20, -20, 30), 'petal2L': (16, 18, 22), 'digL': (0, -30, 24), 'tail1': (0, 0, 8), 'tail2': (0, -3, 14), 'tail3': (0, 2, 18), 'curl': 26}
    K2 = Keys([(0, {'_': (0, 0, 0), 'yaw': 0, 'roll': 0, 'curl': 0}), (.14, {'waist': (0, 14, 0), 'chest': (0, 16, 0), 'neck': (0, 14, 0), 'head': (0, 10, 0), **rp(-10)}),
               (.38, {'yaw': 12, 'roll': -10, 'waist': (0, -20, 0), 'chest': (0, -18, -6), 'neck': (0, -16, 0), 'head': (0, -20, 0), **rp(34), 'armL': (0, -46, 20), 'armR': (0, -46, -20), 'foreL': (0, -10, 0), 'foreR': (0, -10, 0), 'bladeL': (0, -34, 0), 'bladeR': (0, -34, 0), 'digL': (0, -40, 20), 'curl': -20}),
               (.60, {'yaw': 88, 'roll': -52, 'waist': (0, 16, 0), 'chest': (0, 4, 0), 'curl': -30}), (.80, {**BK, '_': (14, 0, 0), 'yaw': 158, 'roll': -100, 'waist': (0, 62, 8), 'curl': 10}),
               (1.0, {**BK, 'roll': -188}), (1.14, {**BK, 'roll': -177}), (1.26, BK), (1.5, BK)])
    def lay(P, b, u, n, uw, nw):
        """bone b points along uw in the world and turns its side n to nw; u: where it points at rest"""
        f = lambda a, c: (lambda a, c: np.stack([a, c, np.cross(a, c)], 1))(*(lambda a, c: (a, (c - a * (a @ c)) / np.linalg.norm(c - a * (a @ c))))(a / np.linalg.norm(a), c))
        P.r[b] = P.G(P.g.par[b])[0].T @ (f(V(*uw), V(*nw)) @ f(V(*u), V(*n)).T)
    def arms_(P, t):
        w = min(1, max(0, (t - .54) / .34)); w = w * w * (3 - 2 * w)
        if w > 0:
            for s, f in (('L', 1), ('R', -1)):
                e = 1 if f > 0 else 0; J = lambda b: P.g.piv[b + s]; was = {b: E(P.r.get(b + s, (0, 0, 0))) for b in ('arm', 'fore', 'blade')}
                for b, c, n, to, z in (('arm', 'fore', (1, 0, 0), (-.30 + .25 * e, f), 3), ('fore', 'blade', (0, f, 0), (-.45 + .5 * e, f), 1.5)):
                    d = J(c) - J(b); L = np.linalg.norm(d); h = max(-.95, min(.95, (z - P.at(b + s)[2]) / L)); q = V(*to) / np.linalg.norm(to) * math.sqrt(1 - h * h); lay(P, b + s, d, n, (q[0], q[1], h), (0, 0, 1))
                lay(P, 'blade' + s, (.2, 0, -1), (0, f, 0), (.95 if e else .5, f * (.55 if e else .85), -.01), (0, 0, 1))
                for b in was: P.r[b + s] = mix(was[b], P.r[b + s], w)
    def over(P, t):
        keyed(P, K2, t); P.r['root'] = E((0, 0, float(K2('yaw', t)[0]))) @ E((float(K2('roll', t)[0]), 0, 0)); c = float(K2('curl', t)[0]); q = max(0, t - .5) * math.exp(-3.2 * max(0, t - .9)) * 16
        for i in range(N):
            for s, f in (('L', 1), ('R', -1)): P.r[f'leg{i + 1}{s}'] = ((-c + (7 * math.sin(i * 2.4 + f) if t > .5 else 0) + q * math.sin(t * 34 + i * 1.7 + f)) * f, 0, 9 * math.sin(i * 1.9 + f))
        if t > .55:   # it lies on what is lowest, scythes apart
            u = min(1, (t - .55) / .25); u = u * u * (3 - 2 * u); arms_(P, t); back = np.array([x[:4] in ('root', 'tail') or x[:3] == 'leg' for x in P.g.names])[P.g.b]; R0 = P.r['root']; lo, hi = -30, 30
            for _ in range(9):   # as steep that both its shoulders and its tail end lie on the sand
                p = (lo + hi) / 2; P.r['root'] = E((0, p, 0)) @ R0; z = P.verts()[:, 2]; lo, hi = (p, hi) if z[back].min() > z[~back].min() else (lo, p)
            P.r['root'] = E((0, p * u, 0)) @ R0; arms_(P, t); P.up = P.up - UP * P.verts()[:, 2].min() * u
    A.append(make(r, 'die2', 46, 30, over, ev=[(25, 2001, '')]))
    return A


if __name__ == '__main__':
    for n in sys.argv[1:] or ('hound', 'breaker', 'reaper'):
        r = Rig(n); A = globals()[n](r); json.dump(A, open(f'{HERE}/anims_{n}.json', 'w'))
        for a in A:
            T = (len(a['M']) - 1) / a['fps']; print(f"{n:8}{a['name']:9}{len(a['M']):3} frames {T:5.2f} s", f"{a['move'] / T:4.0f} units/s" if a['move'] else ' ' * 12, 'lowest point', a['low'])

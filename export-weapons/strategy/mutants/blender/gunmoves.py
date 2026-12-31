"""The movements of the minigun mutants, all made for them: python gunmoves.py -> their list and a check of hands and feet. A movement is (seconds, loop, how far it carries him, events,
pose at a time). Events: 600 the script's, 1004 a sound, 2001 the body falls."""
from gunrig import *
S = lambda p: math.sin(2 * math.pi * p); C = lambda p: math.cos(2 * math.pi * p)
ST = dict(pel=(-3, 0, 35.7), pr=(0, 6, -22), tr=(2, 18.7, -12), nk=(0, 0, 0), hd=(-6, 11, 3), jaw=(7,), gp=(17.5, -7, 41.5), ga=(0, 0, 0), fl=(9.5, 8.5, 8, 0, 0), fr=(-11.5, -10, -34, 0, 0), cl=(-6, 0, -12), cr=(8, 0, 8), root=(0, 0, 0), sh=(0, 0, 0), lo=(0,), wp=(24, -10, 5), wa=(80, 0, -30), hl=(20, 22, 40), dl=(.6, .5, -.3), tl=(.5, -.6, .5), hr=(14, -26, 40), dr=(.6, -.5, -.3), tR=(.5, .6, .5))
HA = dict(ST, pel=(-3, 0, 36.7), pr=(0, 6, -16), tr=(4, 20, -6), hd=(-7, 11, 6), gp=(17, 10, 39), al=(-.12, -.95, .22), fc=(1, 0, -.1), br=(17,), bl=(-2,))
MA = dict(ST, pel=(-2, 0, 34.7), pr=(0, 10, -4), tr=(-3, 30, -24), hd=(8, 16, 0), jaw=(14,), cl=(0, 0, -16), cr=(6, 0, 14), fl=(13, 7.5, 6, 0, 0), fr=(-15, -9, -24, 0, 0), hl=(28, 11, 44), dl=(.88, .1, .45), tl=(.25, -.25, 1), hr=(2.5, -29, 57), dr=(.35, -.3, .9), tR=(-.1, .15, 1))


def pchip(T, Y, t):
    T = np.array(T, float); Y = np.array(Y, float); n = len(T)
    if n == 1 or t <= T[0]: return Y[0]
    if t >= T[-1]: return Y[-1]
    h = np.diff(T)[:, None]; d = np.diff(Y, axis=0) / h; m = np.zeros_like(Y)
    if n > 2:
        a, b = d[:-1], d[1:]; w1, w2 = 2 * h[1:] + h[:-1], h[1:] + 2 * h[:-1]; ok = a * b > 0
        with np.errstate(divide='ignore', invalid='ignore'): v = (w1 + w2) / (w1 / a + w2 / b)
        m[1:-1] = np.where(ok, np.nan_to_num(v), 0)
    i = min(int(np.searchsorted(T, t, 'right')) - 1, n - 2); s = (t - T[i]) / h[i, 0]; s2, s3 = s * s, s ** 3
    return (2 * s3 - 3 * s2 + 1) * Y[i] + (s3 - 2 * s2 + s) * h[i] * m[i] + (-2 * s3 + 3 * s2) * Y[i + 1] + (s3 - s2) * h[i] * m[i + 1]


def keys(base, ks):
    """ks: [(second, {what changes})]; what a key does not name stays as it was; '+x' adds to the base"""
    full, cur = [], dict(base)
    for t, k in ks:
        cur = dict(cur)
        for a, v in k.items(): cur[a.lstrip('+')] = tuple(np.add(base[a[1:]], v)) if a[0] == '+' else v
        full.append((t, cur))
    T = [t for t, _ in full]; return lambda t: {a: pchip(T, [f[a] for _, f in full], t) for a in base}


def build(k, w):
    """-> the pose of these numbers; w: gun, hammer, or blades"""
    p = Pose(); pr, tr = np.array(k['pr'], float), np.array(k['tr'], float); mid = lambda f: E(*(pr + (tr - pr) * f)); sh = np.array(k['sh'], float)
    p.P['pelvis'] = V(*k['pel']); p.R['pelvis'] = E(*pr); p.R['spine1'] = mid(.35); p.R['spine2'] = mid(.7); p.R['spine3'] = mid(1.); p.R['neck'] = p.R['spine3'] @ E(*k['nk']); p.R['head'] = E(*k['hd']); p.R['jaw'] = p.R['head'] @ E(0, k['jaw'][0], 0); X = p.R['spine3']; p.R['clavL'] = X @ E(*k['cl']); p.R['clavR'] = X @ E(*k['cr'])
    if w == 'gun':
        p.R['gun'] = E(*k['ga']); at = V(*k['gp']) + sh
        for _ in range(8):
            p.P['gun'] = at; a = p.grip('R', 0, GRIP_R, V(1, .1, -.12), V(.1, 0, 1), V(-.5, -1, -.15)); b = p.grip('L', 0, GRIP_L, V(.62, -.25, -.75), V(-.25, -1, 0), V(-.1, 1, -.55))
            if a + b < .02: break
            G = p.R['gun']; at = at + nrm(p.place('uarmR') - (at + G @ GRIP_R)) * a * .8 + nrm(p.place('uarmL') - (at + G @ GRIP_L)) * b * .8
        p.far = [a, b]
    elif w == 'hammer':
        at = V(*k['gp']) + sh
        for _ in range(8):
            lay(p, at, k['al'], k['fc']); a = p.shaft('R', k['br'][0], 1, V(-.4, -1, -.3)); b = p.shaft('L', k['bl'][0], 1, V(-.1, 1, -.5))
            if a + b < .02: break
            x = p.R['gun'][:, 0]; at = at + nrm(p.place('uarmR') - (at + x * k['br'][0])) * a * .8 + nrm(p.place('uarmL') - (at + x * k['bl'][0])) * b * .8
        p.far = [a, b]
    else: p.far = [p.arm('L', k['hl'], V(0, 1, -.7), k['dl'], k['tl']), p.arm('R', k['hr'], V(-.6, -.8, -.5), k['dr'], k['tR'])]
    p.far = [float(x) for x in p.far]; p.legs = [float(p.foot(s, *[float(v) for v in k[f]])) for s, f in (('L', 'fl'), ('R', 'fr'))]
    s = max(0., min(1., k['lo'][0])) if w != 'blades' else 0.
    if s > .001:    # the weapon slips out of his hands: they go their own way, it falls
        held = {h: (p.place('hand' + h), p.turn('hand' + h)) for h in 'LR'}; mix = lambda a, b: a * (1 - s) + np.array(b, float) * s
        for h, a, b, c, pole in (('L', 'hl', 'dl', 'tl', V(0, 1, -.7)), ('R', 'hr', 'dr', 'tR', V(-.6, -.8, -.5))): P_, R_ = held[h]; p.arm(h, mix(P_, k[a]), pole, mix(-R_[:, 2], k[b]), mix(R_[:, 0], k[c]))
    if any(abs(v) > .01 for v in k['root']):   # the whole body turned about its middle
        M = E(*k['root']); c = V(*k['pel']); need = [b for b in NAMES if b[:4] not in ('belt', 'tube')]; Q = {b: (p.turn(b), p.place(b)) for b in need}
        for b, (R, P) in Q.items(): p.R[b] = M @ R; p.P[b] = c + M @ (P - c)
    if s > .001: x = p.R['gun'][:, 0]; e = np.degrees([math.atan2(p.R['gun'][2, 1], p.R['gun'][2, 2]), -math.asin(max(-1, min(1, x[2]))), math.atan2(x[1], x[0])]); p.R['gun'] = E(*(e + ((np.array(k['wa'], float) - e + 180) % 360 - 180) * s)); p.P['gun'] = p.P['gun'] * (1 - s) + np.array(k['wp'], float) * s; p.R.pop('rotor', 0); p.P.pop('rotor', 0)     # the barrels fall with it
    p.fallen = s > .5; return p.loose(w == 'gun', s)


def step(p, duty, travel, lift):
    """where a foot is at phase p: on the ground it goes back as fast as he goes on -> x, lift, pitch"""
    p %= 1
    if p < duty: s = p / duty; return travel * (.5 - s), 0, 34 * max(0, (s - .7) / .3) ** 2
    s = (p - duty) / (1 - duty); m = -(1 - duty) / duty; x = -.5 * (2 * s ** 3 - 3 * s * s + 1) + m * (s ** 3 - 2 * s * s + s) + .5 * (3 * s * s - 2 * s ** 3) + m * (s ** 3 - s * s); return travel * x, lift * math.sin(math.pi * s) ** .85, 34 + 14 * s - 100 * s * s + 52 * s ** 3 * 1.0 if s < .999 else 0


def gait(base, travel, duty, lift, bob, sway, lean=0, wide=6.5, extra=None, side=0):
    """a loop of two steps; side: he goes to that side instead"""
    def f(p):
        k = {a: np.array(v, float) for a, v in base.items()}
        for foot, q, y in (('fl', 0, wide), ('fr', .5, -wide)):
            x, z, a = step(p + q, duty, travel, lift); a = max(-14, min(48, a)); b = base[foot]; roll_ = 5 * (1 - math.cos(math.radians(max(a, 0)))) * 2
            k[foot] = V(-3 + x + base['pel'][0] * .3, y, b[2] * .5, a, z + roll_) if not side else V(b[0] * .6, y + x * side, b[2], 0, z)
        k['pel'] = k['pel'] + V(0, -sway * S(p - .02), bob * C(2 * p + .15) - bob); k['pr'] = k['pr'] + V(2.5 * S(p), 0, 7 * C(p - .1)); k['tr'] = k['tr'] + V(-3 * S(p), lean + 1.5 * C(2 * p), -6 * C(p - .1)); k['hd'] = k['hd'] + V(2 * S(p), 1.5 * C(2 * p + .2), 0); k['gp'] = k['gp'] + V(1.2 * C(2 * p + .3), -1.3 * S(p), 1.6 * C(2 * p + .3))
        if extra: extra(k, p)
        return k
    return f


def jitter(t, a, seed=0): return a * V(math.sin(t * 91 + seed), math.sin(t * 113 + 2 + seed), math.sin(t * 77 + 4 + seed))
M = {}
def steady(f, sec, loop, calm=.045):
    """the arms never twist round their own length in a moment: where a limb points along its own side the turn would jump, so it is spread over the moments beside it"""
    N = max(8, round(sec * 60)); fix = {}
    def learn():
        F = [f(sec * i / N) for i in range(N + 1)]; g = np.exp(-.5 * (np.arange(-12, 13) / (calm * 60)) ** 2); g /= g.sum()
        for b in ('uarmL', 'foreL', 'uarmR', 'foreR'):
            R = [p.turn(b) for p in F]; Q = R[0]; th = [0.]
            for i in range(1, N + 1):
                u, v = R[i - 1][:, 2], R[i][:, 2]; c = np.cross(u, v); K = np.array([[0, -c[2], c[1]], [c[2], 0, -c[0]], [-c[1], c[0], 0]]); Q = (np.eye(3) + K + K @ K / max(1 + u @ v, 1e-6)) @ Q; th.append(math.atan2(R[i][:, 0] @ Q[:, 1], R[i][:, 0] @ Q[:, 0]))
            th = np.unwrap(th)
            if loop: line = th[-1] * np.arange(N + 1) / N; x = th - line; x = np.concatenate([x[-13:-1], x, x[1:13]]); s = np.convolve(x, g, 'valid') + line
            else: s = np.convolve(np.pad(th, 12, 'reflect', reflect_type='odd') if N >= 12 else np.pad(th, 12, 'edge'), g, 'valid')
            fix[b] = s - th
    def g_(t):
        if not fix: learn()
        p = f(t); x = max(0., min(1., t / sec)) * N if not loop else (t / sec % 1) * N
        for b, d in fix.items():
            i = min(int(x), N - 1); R = p.turn(b); near = i + (x - i > .5); a = d[near] if abs(d[i + 1] - d[i]) > 1 else d[i] + (d[i + 1] - d[i]) * (x - i); c, s = math.cos(a), math.sin(a); p.R[b] = R @ np.array([[c, -s, 0], [s, c, 0], [0, 0, 1]])
        return p
    return g_
def add(name, w, sec, f, loop=False, move=0, ev=()): M[name] = dict(name=name, w=w, sec=sec, loop=loop, move=move, ev=list(ev), f=steady(lambda t: build(f(t / sec if loop else t), w), sec, loop), k=f)
def breathe(base, w, name, sec=3.2):
    def f(p):
        k = {a: np.array(v, float) for a, v in base.items()}; b = S(p); k['tr'] = k['tr'] + V(0, -1.8 * b, 1.2 * S(p + .2)); k['pel'] = k['pel'] + V(0, .5 * S(p), .45 * b); k['hd'] = k['hd'] + V(3 * S(2 * p) * (S(p) > 0), -1.2 * b, 5 * S(p + .3)); k['jaw'] = k['jaw'] + V(2.5 * b); k['cl'] = k['cl'] + V(-2.4 * b, 0, 0); k['cr'] = k['cr'] + V(2.4 * b, 0, 0); k['gp'] = k['gp'] + V(.2 * b, 0, .7 * S(p - .06))
        if w == 'blades': k['hl'] = k['hl'] + V(1.2 * S(p + .1), 0, 1.4 * b); k['hr'] = k['hr'] + V(0, 1.0 * b, 1.5 * S(p + .15))
        return k
    add(name, w, sec, f, True)


# ---- with the gun (and the rocket launcher, on the same grips)
low_ = dict(ST, gp=(15, -8, 37), ga=(0, 7, 6), jaw=(4,)); breathe(low_, 'gun', 'idle'); breathe(ST, 'gun', 'aim', 2.4)
add('walk', 'gun', 1.15, gait(dict(ST, fl=(9, 8, 10, 0, 0), fr=(-9, -8, -14, 0, 0)), 38, .6, 6, 1.3, 1.8), True, 38 / .6)
add('spinup', 'gun', .9, keys(ST, [(0, {}), (.18, {'+pel': (-1.5, 0, -1), '+gp': (-2, 0, -1.5), 'jaw': (3,)}), (.5, {'+pel': (-.5, 0, -2.6), '+tr': (0, 5, 0), '+gp': (0, 0, -.6), '+hd': (0, 4, 0), 'jaw': (16,)}), (.9, {'+pel': (0, 0, -2.4), '+tr': (0, 4, 0), '+gp': (1, 0, 0), '+hd': (0, 3, 0), 'jaw': (18,)})]))
def fire(p):
    t = p * .6; k = {a: np.array(v, float) for a, v in ST.items()}; k['pel'] = k['pel'] + V(0, 0, -2.4) + jitter(t, .22); k['tr'] = k['tr'] + V(0, 4, 0) + jitter(t, .8, 1); k['hd'] = k['hd'] + V(0, 2, 0) + jitter(t, 1.3, 2); k['jaw'] = V(19 + 3 * math.sin(t * 60)); k['gp'] = k['gp'] + V(.6, 0, 0) + jitter(t, .42, 3) - V(abs(math.sin(t * 60)) * .8, 0, 0); k['ga'] = k['ga'] + jitter(t, .7, 5); return k
add('fire', 'gun', .6, fire, True)
add('rocket', 'gun', 1.1, keys(ST, [(0, {}), (.2, {'+gp': (.6, 0, .4), '+tr': (0, 3, 0), 'jaw': (12,)}), (.27, {'+gp': (-6.5, 0, 2.6), 'ga': (0, -13, -3), '+tr': (0, -11, -7), '+pel': (-3.5, 0, .4), '+hd': (0, -7, -3), 'jaw': (20,)}), (.55, {'+gp': (-3, 0, 1), 'ga': (0, -5, -1), '+tr': (0, -4, -3), '+pel': (-1.6, 0, -.4), '+hd': (0, -2, 0), 'jaw': (12,)}), (1.1, ST)]), ev=[(.24, 600, 'frame_rocket')])
def hurt(base, w, name, sec, k_, extra={}):
    add(name, w, sec, keys(base, [(0, {}), (.07 * sec / .5, {'+tr': (-7 * k_, -17 * k_, 14 * k_), '+hd': (-12 * k_, -20 * k_, 20 * k_), '+pel': (-3.0 * k_, 0, -.6), 'jaw': (24,), **extra}), (.2 * sec / .5, {'+tr': (-4 * k_, -8 * k_, 8 * k_), '+hd': (-6 * k_, 6 * k_, 8 * k_), '+pel': (-3.4 * k_, .6, -1.6), 'jaw': (15,), **{a: tuple(np.array(v) * .6) for a, v in extra.items()}}), (sec, base)]))
hurt(ST, 'gun', 'flinch', .5, .8, {'+gp': (-4, -2, -4), '+ga': (0, 13, -11)})
add('stagger', 'gun', 1.15, keys(ST, [(0, {}), (.1, {'+tr': (9, -26, 20), '+hd': (14, -26, 24), '+pel': (-4, 0, .3), '+gp': (-6, -3, 1), 'ga': (0, -16, -18), 'jaw': (26,)}), (.24, {'fl': (3, 9, 10, 0, 5), '+pel': (-8, 0, -1)}), (.4, {'+tr': (4, 6, 8), '+hd': (4, 14, 8), '+pel': (-10, 0, -4.5), '+gp': (-9, -2, -9), 'ga': (0, 20, -8), 'fl': (-7, 9, 10, 0, 0), 'jaw': (12,)}), (.62, {'+pel': (-9, 0, -4), 'fl': (-7, 9, 10, 0, 0)}), (.8, {'fl': (3, 8.8, 9, 0, 4), '+pel': (-5, 0, -2)}), (1.15, ST)]))
add('swing', 'gun', 1.25, keys(ST, [(0, {}), (.2, {'pr': (0, 4, -34), 'tr': (4, 12, -40), 'hd': (-4, 8, -4), '+pel': (-3, -1.5, -1), 'gp': (6, -17, 45), 'ga': (0, -6, -62), 'jaw': (8,)}), (.45, {'pr': (0, 3, -40), 'tr': (6, 9, -58), 'hd': (-6, 8, -6), '+pel': (-4, -2, -1.6), 'gp': (-2, -19, 47), 'ga': (0, -8, -84), 'jaw': (18,)}), (.6, {'pr': (0, 8, -8), 'tr': (0, 24, 0), 'hd': (0, 12, 2), '+pel': (3, 1, -3), 'gp': (19, -3, 42), 'ga': (0, 3, -4), 'jaw': (26,), 'fl': (14, 9, 14, 0, 0)}), (.72, {'pr': (0, 8, 20), 'tr': (-6, 22, 48), 'hd': (4, 12, 14), '+pel': (3, 3, -3), 'gp': (12, 13, 41), 'ga': (0, 6, 72), 'jaw': (22,)}), (.88, {'tr': (-6, 18, 52), 'gp': (10, 14, 40), 'ga': (0, 8, 78), 'jaw': (12,)}), (1.25, ST)]), ev=[(.6, 600, 'frame_swing')])
add('butt', 'gun', .85, keys(ST, [(0, {}), (.18, {'tr': (0, 8, -34), 'pr': (0, 4, -30), '+pel': (-4, 0, 0), 'gp': (7, -6, 50), 'ga': (0, -10, 58), 'hd': (-4, 8, 0), 'jaw': (8,)}), (.3, {'tr': (0, 27, 22), 'pr': (0, 9, 0), '+pel': (6, 0, -2.5), 'gp': (27, 1, 53), 'ga': (0, -14, 104), 'hd': (0, 14, 4), 'jaw': (26,), 'fl': (16, 8.5, 8, 0, 0)}), (.42, {'gp': (25, 1, 52), 'jaw': (18,)}), (.85, ST)]), ev=[(.29, 600, 'frame_butt')])
add('slam', 'gun', 1.75, keys(ST, [(0, {}), (.3, {'tr': (0, 4, -12), '+pel': (-3, 0, -3.5), 'gp': (12, -5, 52), 'ga': (0, -38, 0), 'jaw': (10,)}), (.68, {'tr': (0, -16, -8), 'pr': (0, -4, -14), 'pel': (-5, 0, 40), 'gp': (3, -4, 79), 'ga': (0, -74, 4), 'hd': (-2, -8, 2), 'jaw': (28,)}), (.86, {'gp': (2, -4, 80), 'ga': (0, -80, 4), 'tr': (0, -19, -8)}), (1.0, {'tr': (0, 46, 0), 'pr': (0, 20, -8), 'pel': (3, 0, 30), 'gp': (30, -3, 31), 'ga': (0, 34, 0), 'hd': (0, 26, 0), 'jaw': (26,), 'fl': (16, 9.5, 10, 0, 0)}), (1.06, {'gp': (30, -3, 27), 'ga': (0, 38, 0), 'tr': (0, 50, 0), 'pel': (3, 0, 28.5)}), (1.3, {'gp': (29, -3, 28), 'tr': (0, 46, 0), 'jaw': (14,)}), (1.75, ST)]), ev=[(1.0, 600, 'frame_slam')])


def dash(base, w, name, d, sec=.62):
    """a low lunge to that side, always facing you"""
    a, b = ('fl', 'fr') if d > 0 else ('fr', 'fl'); A, B_ = base[a], base[b]; o = lambda F, y, z, p=0: (F[0] * .7, F[1] + y * d, F[2], p, z)
    add(name, w, sec, keys(base, [(0, {}), (.08, {'+pel': (0, -3 * d, -5), '+tr': (4 * d, 4, 0), '+hd': (0, 3, 0)}), (.2, {'+pel': (1, 5 * d, -9), '+tr': (-22 * d, 9, 4 * d), '+hd': (-9 * d, 6, 0), a: o(A, 13, 5), b: o(B_, -9, 1.5, 30), 'jaw': (12,)}), (.36, {'+pel': (1, 3 * d, -11), '+tr': (-15 * d, 12, 4 * d), a: o(A, 8, 0), b: o(B_, -6, 3, 24)}), (.48, {'+pel': (0, 1 * d, -6), '+tr': (7 * d, 6, 0), '+hd': (4 * d, 3, 0), a: o(A, 2, 0), b: o(B_, 0, 0)}), (sec, base)]), move=0, ev=[(.05, 1004, 'gear')])
def roll(base, w, name, d, sec=1.05):
    """over the shoulder to that side and up again, the weapon held close"""
    tuck = {'pel': (-2, 0, 22), 'pr': (0, 34, 0), 'tr': (0, 66, 0), 'hd': (0, 84, 0), 'fl': (11, 5.5, 4, 38, 10), 'fr': (9, -5.5, -4, 38, 9), 'jaw': (5,), 'cl': (0, 0, -20), 'cr': (0, 0, 20)}
    if w == 'gun': tuck.update({'gp': (24, -2, 24), 'ga': (0, 30, 62)})
    if w == 'hammer': tuck.update({'gp': (21, 16, 26), 'al': (.1, -1, .06), 'fc': (1, 0, -.4), 'br': (24,)})
    if w == 'blades': tuck.update({'hl': (22, 7, 26), 'dl': (.7, -.5, -.5), 'tl': (0, .95, .2), 'hr': (22, -7, 28), 'dr': (.7, .5, -.5), 'tR': (0, -.95, .2)})
    add(name, w, sec, keys(base, [(0, {}), (.16, {**{a: tuple(np.array(base[a]) * .35 + np.array(v) * .65) for a, v in tuck.items()}, 'pel': (-2, 5 * d, 25), 'root': (-34 * d, 0, 0)}), (.34, {**tuck, 'pel': (-2, 0, 20), 'root': (-140 * d, 0, 0)}), (.56, {'pel': (-2, 0, 21), 'root': (-272 * d, 0, 0)}), (.7, {'root': (-342 * d, 0, 0), 'pel': (-2, 0, 24)}), (.82, {**{a: tuple(np.array(base[a]) * .8 + np.array(v) * .2) for a, v in tuck.items()}, 'pel': (-2, -1 * d, 28), 'root': (-362 * d, 0, 0)}), (sec, {**base, 'root': (-360 * d, 0, 0)})]), ev=[(.12, 1004, 'gear'), (.6, 1004, 'gear')])
def deaths(base, w, pre):
    FREE = {'hl': (-22, 34, 24), 'dl': (.1, .9, -.3), 'tl': (.8, 0, .4), 'hr': (-20, -34, 20), 'dr': (.1, -.9, -.3), 'tR': (.8, 0, .4), 'wp': (13, -20, 4.5), 'wa': (75, 0, -38)}; drop = {'gun': [{'gp': (20, -9, 34), 'ga': (0, 14, -14)}, {'gp': (17, -12, 40), 'ga': (0, 6, -30)}], 'hammer': [{'al': (-.1, -.9, .1), 'gp': (20, 11, 34)}, {'al': (-.1, -1, 0), 'gp': (17, 12, 42)}], 'blades': [{'hl': (22, 24, 40), 'hr': (14, -28, 40)}, {'hl': (-20, 34, 25), 'hr': (-22, -34, 22), 'dl': (0, .9, .3), 'dr': (0, -.9, .3), 'tl': (.8, .2, .3), 'tR': (.8, -.2, .3)}]}[w]
    if w == 'blades': FREE.update(tl=(0, .15, 1), tR=(0, -.15, 1)); drop[1].update(FREE)     # the blades lie flat beside him
    add(pre + 'die1', w, 1.7, keys(base, [(0, {}), (.12, {'+tr': (4, -34, 12), '+hd': (8, -34, 12), '+pel': (-4, 0, 0), 'jaw': (30,), **drop[0]}), (.42, {'root': (0, -30, 0), '+tr': (0, -26, 8), 'pel': (-12, 0, 33), 'fl': (6, 9, 12, -20, 4)}), (.8, {'root': (0, -80, 6), 'tr': (0, 2, 6), 'pr': (0, 4, 0), 'hd': (0, -8, 20), 'pel': (-26, 0, 10), 'fl': (-22, 10, 16, 12, -24), 'fr': (-26, -9, -24, 18, -26), 'lo': (1,), **FREE, **drop[1]}), (.92, {'root': (0, -86, 6), 'hd': (0, 6, 24), 'pel': (-27, 0, 9)}), (1.7, {'root': (0, -86, 6), 'hd': (0, -6, 34), 'jaw': (20,)})]), ev=[(.84, 2001, ''), (.78, 1004, 'drop')])
    add(pre + 'die2', w, 1.9, keys(base, [(0, {}), (.14, {'+tr': (-6, 20, -10), '+hd': (0, 26, 0), '+pel': (0, 0, -4), 'jaw': (28,)}), (.5, {'pel': (0, 0, 19), 'fl': (-16, 7, 6, 60, 3), 'fr': (-18, -8, -10, 60, 3), 'pr': (0, 2, -6), 'tr': (0, 16, -8), 'hd': (10, 34, -10), **drop[0]}), (.85, {'tr': (4, 24, -10), 'hd': (16, 44, -14), 'jaw': (16,)}), (1.25, {'root': (0, 66, 0), 'pel': (12, 0, 11), 'tr': (4, 14, -12), 'hd': (20, 6, -30), 'fl': (6, 8, 10, 40, -24), 'fr': (3, -8, -12, 40, -23), 'lo': (1,), 'hl': (24, 24, 40), 'dl': (.4, .3, .9), 'tl': (0, -.95, .3) if w == 'blades' else (.6, -.7, .1), 'hr': (20, -28, 30), 'dr': (.4, -.5, .7), 'tR': (0, .95, .3) if w == 'blades' else (.6, .7, .1), 'wp': (30, -22, 4.5), 'wa': (80, 0, -24)}), (1.34, {'root': (0, 74, 0), 'pel': (14, 0, 9.5), 'hd': (20, 0, -34)}), (1.9, {'root': (0, 74, 0)})]), ev=[(1.3, 2001, ''), (1.15, 1004, 'drop')])
for w, b, pre in (('gun', ST, ''), ('hammer', HA, 'h_'), ('blades', MA, 'm_')):
    for d, n in ((1, 'l'), (-1, 'r')): dash(b, w, f'{pre}dash_{n}', d); roll(b, w, f'{pre}roll_{n}', d)
    deaths(b, w, pre)


# ---- with the hammer
breathe(HA, 'hammer', 'h_idle'); add('h_walk', 'hammer', 1.05, gait(HA, 38, .6, 6, 1.3, 1.8), True, 38 / .6)
def hrun(k, p): k['al'] = V(-.45, -.85, .32) + V(.05 * S(2 * p), 0, 0); k['jaw'] = V(18 + 4 * S(2 * p))
add('h_run', 'hammer', .64, gait(dict(HA, pel=(-2, 0, 35.5), tr=(2, 34, -8), hd=(-4, 18, 4)), 37, .36, 11, 2.2, 1.6, 2, 5.5, hrun), True, 37 / .36)
hurt(HA, 'hammer', 'h_flinch', .5, .8, {'+gp': (-3, 0, -4)})
add('h_smash', 'hammer', 1.7, keys(HA, [(0, {}), (.32, {'pel': (-6, 0, 34), 'tr': (4, 2, -26), 'pr': (0, 2, -26), 'gp': (4, 2, 58), 'al': (-.45, -.35, .82), 'fc': (.8, 0, .5), 'br': (16,), 'jaw': (10,)}), (.72, {'pel': (-5, 0, 39.5), 'tr': (0, -18, -12), 'pr': (0, -5, -16), 'gp': (8, 0, 76), 'al': (-.85, -.12, .35), 'fc': (.3, 0, 1), 'br': (12,), 'hd': (-2, -6, 2), 'jaw': (30,)}), (.86, {'al': (-.92, -.1, .1), 'fc': (.1, 0, 1), 'gp': (8, 0, 77)}), (.905, {'al': (-.4, -.04, .92), 'fc': (.92, 0, .4), 'gp': (12, 0, 73)}), (.95, {'pel': (0, 0, 35), 'tr': (0, 14, -4), 'gp': (18, 0, 66), 'al': (.5, 0, .85), 'fc': (.85, 0, -.5), 'br': (8,), 'fl': (16, 9, 8, 0, 0)}), (1.04, {'pel': (4, 0, 27), 'tr': (0, 50, 0), 'pr': (0, 22, -8), 'gp': (24, 0, 26), 'al': (1, 0, -.32), 'fc': (-.3, 0, -1), 'br': (7,), 'hd': (0, 24, 0), 'jaw': (24,)}), (1.32, {'tr': (0, 47, 0), 'jaw': (12,)}), (1.7, HA)]), ev=[(1.03, 600, 'frame_slam')])
add('h_sweep', 'hammer', 1.35, keys(HA, [(0, {}), (.36, {'pr': (0, 4, -40), 'tr': (6, 8, -62), 'hd': (-6, 8, -8), 'pel': (-6, -2, 35), 'gp': (-2, -2, 47), 'al': (-.55, -.85, .25), 'fc': (.5, -.6, 0), 'jaw': (12,)}), (.5, {'tr': (6, 7, -66), 'jaw': (22,)}), (.66, {'pr': (0, 8, -6), 'tr': (0, 24, 2), 'hd': (0, 12, 2), 'pel': (2, 1, 32.5), 'gp': (17, 6, 42), 'al': (.92, -.3, .06), 'fc': (.2, 1, 0), 'jaw': (28,), 'fl': (15, 9, 14, 0, 0), 'br': (10,)}), (.78, {'pr': (0, 8, 22), 'tr': (-6, 22, 52), 'hd': (4, 12, 16), 'gp': (10, 15, 41), 'al': (.35, .95, .02), 'fc': (-1, .3, 0), 'br': (8,)}), (.92, {'tr': (-6, 18, 58), 'al': (-.1, 1, .05), 'fc': (-1, 0, 0), 'gp': (7, 16, 42), 'jaw': (12,)}), (1.1, {'tr': (0, 20, 22), 'al': (.9, .1, .45), 'fc': (0, 1, 0), 'gp': (14, 6, 43), 'br': (13,)}), (1.35, HA)]), ev=[(.66, 600, 'frame_swing')])
add('h_jab', 'hammer', .8, keys(HA, [(0, {}), (.2, {'tr': (0, 8, -34), 'pel': (-6, 0, 36), 'gp': (0, -4, 46), 'al': (.75, -.1, .5), 'fc': (.4, 0, -1), 'br': (20,), 'bl': (2,)}), (.31, {'tr': (0, 30, 8), 'pel': (5, 0, 33.5), 'gp': (19, 0, 46), 'al': (.97, 0, .22), 'fc': (.2, 0, -1), 'jaw': (26,), 'fl': (16, 8.5, 8, 0, 0)}), (.42, {'gp': (17, 0, 45)}), (.8, HA)]), ev=[(.3, 600, 'frame_butt')])
# ---- looking for somebody
def seek(base, w, name, sec, quick=1.):
    a = {'gun': [{'+gp': (0, -2, 1), 'ga': (0, 4, -14)}, {'+gp': (1, 3, 2), 'ga': (0, 2, 16)}], 'hammer': [{'+gp': (0, 1, -2)}, {'+gp': (0, -2, 1)}], 'blades': [{'+hr': (4, 2, -14), '+hl': (-6, 3, -4)}, {'+hr': (2, 4, -8), '+hl': (-4, 0, 6)}]}[w]
    add(name, w, sec, keys(base, [(0, {}), (.16 * sec, {'+tr': (0, 2, -20), '+hd': (6, 4, -38), 'jaw': (3,), **a[0]}), (.30 * sec, {'+hd': (12, 6, -44)}), (.36 * sec, {'+hd': (-4, 0, -30), 'jaw': (9,)}), (.52 * sec, {'+tr': (2, -3, 18), '+hd': (-8, 0, 36), **a[1]}), (.62 * sec, {'+hd': (-14, 8, 46), 'jaw': (4,)}), (.72 * sec, {'+tr': (0, 7, 10), '+hd': (4, -8, 20), '+pel': (0, 0, -1.6), 'jaw': (16,)}), (.84 * sec, {'+tr': (0, -2, 2), '+hd': (0, -10, 4), 'jaw': (22,)}), (sec, base)]))
seek(low_, 'gun', 'search', 4.6); seek(HA, 'hammer', 'h_search', 4.2); seek(MA, 'blades', 'm_search', 2.6)
def look(k, p): k['hd'] = k['hd'] + V(4 * S(p), 0, 30 * S(p)); k['tr'] = k['tr'] + V(0, 0, 8 * S(p))
add('wander', 'gun', 2.7, (lambda f: lambda p: (lambda k: (look(k, p), k)[1])(f(2 * p)))(gait(dict(low_, fl=(9, 8, 10, 0, 0), fr=(-9, -8, -14, 0, 0)), 34, .62, 5, 1.2, 2.2)), True, 2 * 34 / .62)
add('h_wander', 'hammer', 2.5, (lambda f: lambda p: (lambda k: (look(k, p), k)[1])(f(2 * p)))(gait(HA, 34, .62, 5, 1.2, 2.2)), True, 2 * 34 / .62)
# ---- with two machetes, or bare fists
breathe(MA, 'blades', 'm_idle', 1.9); fst = dict(MA, hl=(23, 11, 47), hr=(19, -12, 45), dl=(.8, -.2, .5), dr=(.85, .2, .4), tl=(-.2, -.5, .9), tR=(-.2, .5, .9), tr=(0, 28, -10)); breathe(fst, 'blades', 'f_idle', 1.5)
def arms_(k, p): c = C(p - .05); k['hl'] = V(15 - 15 * c, 15.5, 45 + 6 * abs(c) - 3 * c); k['dl'] = V(.75, -.15, .1 - .55 * c); k['tl'] = V(.45 + .3 * c, -.1, .9); k['hr'] = V(15 + 15 * c, -15.5, 45 + 6 * abs(c) + 3 * c); k['dr'] = V(.75, .15, .1 + .55 * c); k['tR'] = V(.45 - .3 * c, .1, .9); k['jaw'] = V(24 + 4 * S(2 * p))
add('m_run', 'blades', .5, gait(dict(MA, pel=(-1, 0, 35.5), pr=(0, 14, 0), tr=(0, 38, 0), hd=(0, 14, 0)), 37, .31, 15, 2.8, 1.2, 0, 4.5, arms_), True, 37 / .31)
hurt(MA, 'blades', 'm_flinch', .42, 1.0, {'+hl': (-8, 4, 2), '+hr': (-3, -2, -6)})
R_ = {'hr': (-4, -24, 70), 'dr': (-.2, -.3, .95), 'tR': (-.75, .1, .6)}; L_ = {'hl': (-4, 24, 70), 'dl': (-.2, .3, .95), 'tl': (-.75, -.1, .6)}
add('m_slash1', 'blades', .72, keys(MA, [(0, {}), (.17, {**R_, 'tr': (4, 8, -48), 'pr': (0, 6, -26), 'pel': (-4, -1, 36), 'jaw': (12,)}), (.29, {'hr': (27, -4, 52), 'dr': (.95, .3, -.1), 'tR': (.45, .85, .1), 'tr': (0, 30, 14), 'pr': (0, 10, 6), 'pel': (4, 1, 32), 'jaw': (28,), 'fr': (4, -9, -8, 0, 0)}), (.38, {'hr': (12, 16, 36), 'dr': (.3, .9, -.45), 'tR': (.1, .75, -.6), 'tr': (-4, 32, 42)}), (.72, MA)]), ev=[(.28, 600, 'frame_swing')])
add('m_slash2', 'blades', .72, keys(MA, [(0, {}), (.17, {**L_, 'tr': (-4, 8, 40), 'pr': (0, 6, 18), 'pel': (-4, 1, 36), 'jaw': (12,)}), (.29, {'hl': (27, 4, 52), 'dl': (.95, -.3, -.1), 'tl': (.45, -.85, .1), 'tr': (0, 30, -14), 'pr': (0, 10, -8), 'pel': (4, -1, 32), 'jaw': (28,)}), (.38, {'hl': (12, -16, 36), 'dl': (.3, -.9, -.45), 'tl': (.1, -.75, -.6), 'tr': (4, 32, -44)}), (.72, MA)]), ev=[(.28, 600, 'frame_swing')])
add('m_leap', 'blades', 1.0, keys(MA, [(0, {}), (.18, {'pel': (-3, 0, 25), 'tr': (0, 44, 0), 'hl': (4, 20, 34), 'hr': (4, -20, 34)}), (.36, {**R_, **L_, 'tr': (0, -8, 0), 'pr': (0, -2, 0), 'pel': (0, 0, 44), 'fl': (4, 7, 6, 40, 12), 'fr': (-12, -7, -8, 40, 12), 'jaw': (30,)}), (.52, {'hr': (27, -6, 40), 'dr': (.8, .1, -.6), 'tR': (.75, .2, .55), 'hl': (27, 6, 40), 'dl': (.8, -.1, -.6), 'tl': (.75, -.2, .55), 'tr': (0, 48, 0), 'pr': (0, 18, 0), 'pel': (3, 0, 28), 'fl': (15, 8, 6, 0, 0), 'fr': (-12, -9, -20, 0, 0)}), (.66, {'pel': (3, 0, 27)}), (1.0, MA)]), ev=[(.5, 600, 'frame_slam')])
P1 = {'hr': (4, -15, 50), 'dr': (.75, 0, .5)}; P2 = {'hl': (4, 15, 50), 'dl': (.75, 0, .5)}
add('f_punch1', 'blades', .55, keys(fst, [(0, {}), (.13, {**P1, 'tr': (2, 14, -44), 'pel': (-3, 0, 35)}), (.22, {'hr': (36, -3, 60), 'dr': (1, .05, .1), 'tR': (0, .8, .6), 'tr': (0, 32, 26), 'pel': (5, 0, 32.5), 'jaw': (26,)}), (.3, {'hr': (34, -3, 58)}), (.55, fst)]), ev=[(.21, 600, 'frame_swing')])
add('f_punch2', 'blades', .55, keys(fst, [(0, {}), (.13, {**P2, 'tr': (-2, 14, 30), 'pel': (-3, 0, 35)}), (.22, {'hl': (36, 3, 60), 'dl': (1, -.05, .1), 'tl': (0, -.8, .6), 'tr': (0, 32, -34), 'pel': (5, 0, 32.5), 'jaw': (26,)}), (.3, {'hl': (34, 3, 58)}), (.55, fst)]), ev=[(.21, 600, 'frame_swing')])
def prowl(k, p): look(k, p); k['hl'] = k['hl'] + V(-6 + 3 * S(2 * p), 0, -8); k['hr'] = k['hr'] + V(8 - 3 * S(2 * p), 4, -16); k['jaw'] = V(8)
add('m_wander', 'blades', 1.7, (lambda f: lambda p: (lambda k: (prowl(k, p), k)[1])(f(2 * p)))(gait(dict(MA, pel=(-2, 0, 33.5)), 34, .56, 7, 1.4, 1.6)), True, 2 * 34 / .56)
if __name__ == '__main__':
    for n, m in M.items():
        N = max(6, int(m['sec'] * 24)); F = [m['f'](m['sec'] * i / N) for i in range(N + 1)]; print(f"{n:10} {m['sec']:.2f} s{' loop' if m['loop'] else ''}  hands short {max(max(p.far) for p in F):.1f}  legs short {max(max(p.legs) for p in F):.1f}", 'belt', max(p.long['belt'][0] for p in F) if m['w'] == 'gun' else '')

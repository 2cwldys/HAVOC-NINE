"""A film of a fight with the minigun mutants in the hive, seen through your eyes, with sound.
blender ... --python gunfight.py -- frames <hive.npz> <parts> <soldiers> <out folder> <from> <to> [step]
            ... -- sound <parts> <sounds> <game's sound folder> <out.wav>       ... -- film <frames folder> <sound.wav> <out.mp4>"""
import os, sys, wave; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from gunstage import *
from gunmoves import E as turn_
FPS, END = 24, 49.6; W, H = 1280, 720; EYE = 64.
HEAD_ = ('neck', 'head', 'jaw', 'tube0', 'tube1', 'tube2', 'tube3', 'tube4'); LIMB = {'head': HEAD_, 'armL': ('foreL', 'handL'), 'armR': ('foreR', 'handR'), 'shoulderL': ('uarmL', 'foreL', 'handL'), 'shoulderR': ('uarmR', 'foreR', 'handR'), 'legR': ('shinR', 'footR')}
ANCHOR = {'head': 'neck', 'armL': 'foreL', 'armR': 'foreR', 'shoulderL': 'uarmL', 'shoulderR': 'uarmR', 'legR': 'shinR'}
rng = lambda *k: np.random.default_rng(abs(hash(k)) % 2 ** 32 if not any(isinstance(x, str) for x in k) else sum(ord(c) * (i + 7) for i, c in enumerate(''.join(map(str, k)))))
ease = lambda x: (lambda q: q * q * (3 - 2 * q))(min(1., max(0., x)))


def along(K, t):
    """a place on a list of (time, x, y[, z]), softly"""
    if t <= K[0][0]: return V(*K[0][1:])
    for a, b in zip(K, K[1:]):
        if t < b[0]: k = (t - a[0]) / (b[0] - a[0]); return V(*a[1:]) * (1 - k) + V(*b[1:]) * k
    return V(*K[-1][1:])


class Who:
    def __init__(s, name, kind, scale, path, look, do, cuts=(), says=(), strain=None, show=(0, 99)): s.name, s.kind, s.scale, s.path, s.look, s.do, s.cuts, s.says, s.strain, s.on = name, kind, scale, path, look, do, cuts, says, strain, show; s.body, s.gibs = None, {}; s.w = 'blades'

    def at(s, t): p = along(s.path, t); return V(p[0], p[1], 0)

    def yaw(s, t):
        def way(k, t):
            w = s.look[k][1]
            if w == 'way': d = s.at(t + .12) - s.at(t - .12)
            elif isinstance(w, (int, float)): return float(w)
            else: d = (ME.at(t) if w == 'me' else CAST[w].at(t)) - s.at(t)
            return math.degrees(math.atan2(d[1], d[0])) if np.linalg.norm(d[:2]) > .5 else 90.
        i = max([k for k, q in enumerate(s.look) if q[0] <= t] or [0]); y = way(i, t)
        if i and t - s.look[i][0] < .4: a = way(i - 1, s.look[i][0] - .01); k = ease((t - s.look[i][0]) / .4); y = a + ((y - a + 180) % 360 - 180) * k
        return y

    def pose(s, t):
        def one(i, t):
            t0, mv, rate = (*s.do[i], 1.)[:3]; m = gunmoves.M[mv]; u = (t - t0) * rate; return m['f'](u % m['sec'] if m['loop'] else min(max(u, 0), m['sec']))
        i = max([k for k, q in enumerate(s.do) if q[0] <= t] or [0]); p = one(i, t)
        if i and t - s.do[i][0] < .16:
            q = one(i - 1, t); k = ease((t - s.do[i][0]) / .16)
            A = {b: (q.turn(b) * (1 - k) + p.turn(b) * k, q.place(b) * (1 - k) + p.place(b) * k) for b in NAMES}
            for b, (R, T) in A.items(): u, _, v = np.linalg.svd(R); p.R[b] = u @ v; p.P[b] = T
        j = mouth(s.name, t)
        if j > .01: p.R['jaw'] = p.turn('jaw') @ turn_(0, 24 * j, 0)
        return p

    def move(s, t): return s.do[max([k for k, q in enumerate(s.do) if q[0] <= t] or [0])][1]

    def lost(s, t): return [c for c in s.cuts if c[0] <= t]


class Me:
    path = [(0, -20, 40), (4.2, -20, 100), (7.6, -20, 100), (8.3, -30, 95), (10.6, -28, 105), (13.9, -45, 105), (14.4, -45, 100), (14.7, -45, 80), (19.5, -25, 90), (21.6, -22, 88), (22.1, -8, 18), (23.6, -8, 24), (25.6, -25, 60), (28.6, -25, 80), (29.2, -60, 70), (29.5, -75, 45), (33.6, -70, 70), (35.0, 30, 70), (36.6, 20, 80), (39.6, 0, 78), (40.0, 14, 60), (40.6, 10, 58), (40.9, 6, 44), (42.3, 6, 44), (42.8, 26, 30), (60, 27, 30)]
    look = [(0, 40, 780, 50), (4.5, 'A'), (7.4, 'S2'), (8.3, 'A'), (11.0, 'D'), (13.0, 'E'), (17.3, 'C'), (26.9, 'B'), (32.9, 'A')]
    def at(s, t): return V(*along(s.path, t), 0)
ME = Me(); CAST = {}


def cast():
    C = CAST; add = lambda n, *a, **k: C.__setitem__(n, Who(n, *a, **k))
    add('A', 'butcher', 1.25, [(0, 50, 800), (3.0, -30, 640), (10.1, -30, 640), (10.6, 40, 640), (11.6, 40, 640), (13.6, 60, 830), (15, 260, 830), (30.4, 190, 455), (32.6, 0, 440), (36.4, 0, 440), (39.0, 0, 150), (42.9, 4, 118), (43.8, 0, 98)], [(0, 'way'), (3.1, 250), (4.2, 'me'), (7.0, 'S2'), (8.2, 'me'), (11.6, 'way'), (32.4, 'me')],
        [(0, 'wander'), (3.0, 'search', 1.6), (4.3, 'aim'), (6.0, 'spinup'), (6.9, 'fire'), (9.4, 'flinch'), (9.9, 'aim'), (10.1, 'dash_l'), (10.75, 'aim'), (11.6, 'walk', 1.5), (30.4, 'walk', 1.2), (32.6, 'aim'), (33.0, 'spinup'), (33.9, 'fire'), (36.4, 'walk', 1.7), (39.0, 'swing'), (40.25, 'butt'), (41.2, 'slam'), (43.0, 'walk', .5), (43.8, 'idle', .8)], says=[(.3, 'breath2', .8), (1.4, 'idle3'), (4.3, 'sight1'), (6.2, 'call1'), (9.42, 'pain1'), (10.2, 'dodge1'), (30.6, 'roar1'), (32.75, 'taunt5'), (36.7, 'taunt4'), (39.25, 'swing1'), (40.3, 'bark3'), (41.5, 'rage1'), (44.0, 'kill2'), (46.75, 'kill4')], show=(0, 15)) ; C['A'].on = ((0, 15), (30.4, 99))
    add('D', 'ripper', 1.12, [(10.4, 260, 455), (11.2, 20, 455), (12.4, -35, 175), (13.0, -40, 128)], [(0, 'way'), (11.6, 'me')], [(0, 'm_run'), (12.35, 'm_die2')], cuts=[(11.95, 'armR'), (12.35, 'head')], says=[(10.5, 'rush1')]); C['D'].on = ((10.4, 99),)
    add('E', 'ripper1', 1.18, [(12.5, 260, 455), (13.2, 20, 455), (14.0, -40, 220), (14.5, -45, 152), (15.0, -45, 138), (16.7, -45, 140), (17.4, -48, 165)], [(0, 'way'), (13.6, 'me')], [(0, 'm_run'), (14.0, 'm_leap'), (15.0, 'm_slash1'), (15.72, 'm_slash2'), (16.2, 'm_flinch'), (16.65, 'm_die1')], cuts=[(16.15, 'armL')], says=[(12.6, 'bark1'), (14.65, 'rush2'), (16.2, 'pain2'), (16.7, 'death2')]); C['E'].on = ((12.5, 99),)
    add('C', 'crusher', 1.28, [(16.0, 300, 455), (17.5, 10, 455), (19.0, -45, 235), (20.5, -40, 205), (21.4, -30, 172), (23.3, -28, 165), (23.7, -22, 110), (25.6, -24, 118), (26.4, -30, 140)], [(0, 'way'), (18.0, 'S1'), (20.3, 'me')], [(0, 'h_run'), (19.0, 'h_sweep'), (20.45, 'h_smash'), (22.3, 'h_walk'), (23.3, 'h_jab'), (24.15, 'h_flinch'), (24.7, 'h_idle'), (25.0, 'h_flinch'), (25.5, 'h_die1')], cuts=[(25.5, 'head')], says=[(16.6, 'smash1'), (19.3, 'swing1'), (20.5, 'smash2'), (24.15, 'pain4'), (25.0, 'pain3')], strain='toxic'); C['C'].on = ((16.0, 99),)
    add('B', 'warlord', 1.25, [(24.0, 330, 835), (27.0, 30, 800), (30.0, 30, 790), (31.0, -62, 760), (32.2, -62, 745), (33, -62, 760)], [(0, 'way'), (26.6, 'me')], [(0, 'walk', 1.5), (27.0, 'aim'), (28.0, 'rocket'), (29.1, 'aim'), (30.0, 'roll_l'), (31.05, 'aim'), (32.2, 'die1')], cuts=[(32.2, 'head')], says=[(26.9, 'taunt3'), (30.05, 'grunt1'), (31.2, 'bark2')], strain='alpha'); C['B'].on = ((24, 99),)
    for n, f, y, x, d in (('S1', 's1', 170, -90, 19.72), ('S2', 's2', 185, 45, 7.9)):
        C[n] = Man(n, f, [(0, x, y - 90), (1.4, x, y), (d, x, y), (d + .5, x + (0 if n == 'S2' else -16), y - (10 if n == 'S2' else 60))], [(0, 90.), (4.4, 'A'), *([(11.0, 'D'), (12.9, 'E'), (16.9, 'C')] if n == 'S1' else [])], d)


class Man(Who):
    """a soldier out of the game's own model"""
    def __init__(s, n, f, path, look, dead): super().__init__(n, f, 1, path, look, []); s.dead = dead; s.on = ((0, 99),); s.shots = SOLDIER[n]
    def frame(s, t):
        d = s.seq
        if t >= s.dead: k = 'die_back' if 'die_back' in d else 'normal_die1'; return d[k][min(int((t - s.dead) * (20 if k == 'die_back' else 30)), len(d[k]) - 1)]
        if t < 1.4: return d['run2'][int(t * 40) % 31]
        q = [x for x in s.shots if 0 <= t - x < .3]
        if q: return d['shoot_twohanded'][min(int((t - q[-1]) * 30), 20)]
        return d['aim_twohanded'][int(t * 30) % 31]


burst = lambda a, b, n=10.: [round(a + i / n, 3) for i in range(int((b - a) * n))]
SOLDIER = {'S1': burst(5.3, 6.3, 8) + burst(6.9, 7.8, 8) + burst(11.3, 12.3, 8) + burst(13.2, 14.0, 8) + burst(17.2, 19.0, 8), 'S2': burst(5.2, 6.1, 8) + burst(6.8, 7.8, 8)}
GUNNER = [(x, 'S2' if x < 8.1 else 'me') for x in burst(6.95, 9.35, 16)] + [(x, 'me') for x in burst(33.95, 36.35, 16)]
MINE = [(x, 'A', b) for x, b in zip(burst(8.7, 9.7), ['spine3'] * 10)] + [(x, 'D', b) for x, b in zip(burst(11.45, 12.4), ['spine2', 'spine3', 'uarmR', 'foreR', 'foreR', 'spine3', 'spine3', 'neck', 'head'])] + [(x, 'E', b) for x, b in zip(burst(15.7, 16.7), ['spine2', 'spine3', 'foreL', 'foreL', 'foreL', 'spine3', 'spine2', 'spine3', 'spine3', 'spine3'])] + [(x, 'C', 'spine3') for x in burst(17.8, 18.9)] + [(x, 'C', b) for x, b in zip(burst(23.95, 25.55), ['spine2', 'spine3', 'spine3', 'uarmR', 'spine3', 'spine2', 'spine3', 'spine3', 'spine3', 'spine3', 'neck', 'neck', 'spine3', 'neck', 'head', 'head'])] + [(x, 'B', b) for x, b in zip(burst(29.7, 30.3) + burst(31.3, 32.25), ['spine3'] * 6 + ['spine3'] * 6 + ['neck', 'head', 'head', 'head'])] + [(x, 'A', 'spine3') for x in burst(37.0, 38.6)]
ROCKET = (28.24, 29.25); BOOM = V(20, 125, 0); RELOAD = (33.2, 35.95)
SHAKE = [(12.35, 1, .3), (14.5, 5, .4), (15.28, 5, .35), (16.0, 5, .35), (21.63, 11, 1.2), (23.6, 8, .5), (29.25, 12, 1.), (39.6, 11, .7), (40.54, 8, .4), (42.2, 13, 1.)]
HURT = [(8.9, .25), (14.5, .5), (15.28, .5), (16.0, .5), (21.63, .55), (23.6, .5), (29.25, .55), (34.6, .3), (35.1, .3), (35.7, .35), (36.2, .35), (39.6, .7), (40.54, .7), (42.2, 1.)]
LOUD = {}


def read(f):
    w = wave.open(f); n, r, c, b = w.getnframes(), w.getframerate(), w.getnchannels(), w.getsampwidth(); x = np.frombuffer(w.readframes(n), {1: 'u1', 2: '<i2'}[b]).astype(float); x = (x - 128) / 128 if b == 1 else x / 32768; x = x.reshape(-1, c).mean(1); return np.interp(np.arange(int(len(x) * 44100 / r)) * r / 44100, np.arange(len(x)), x)


def mouth(who, t):
    """how far the mouth is open: as loud as the line is just then"""
    if not VOICES or who not in CAST: return 0.
    for q in CAST[who].says:
        f = q[1]
        if f not in LOUD: x = np.abs(read(f'{VOICES}/{f}.wav')); n = 1470; e = np.sqrt((x[:len(x) // n * n].reshape(-1, n) ** 2).mean(1)); LOUD[f] = e / e.max()
        i = (t - q[0]) * 30
        if 0 <= i < len(LOUD[f]) - 1: k = int(i); return float(min(1, 1.25 * (LOUD[f][k] * (1 - i + k) + LOUD[f][k + 1] * (i - k))))
    return 0.
VOICES = None


def camera(t):
    """-> eye, yaw, pitch, roll"""
    p = ME.at(t); v = np.linalg.norm((ME.at(t + .05) - ME.at(t - .05))[:2]) * 10; eye = V(p[0], p[1], EYE); L = ME.look
    def way(k, t):
        q = L[k]; o = V(*q[1:]) if len(q) == 4 else CAST[q[1]].at(t); o = o + V(0, 0, 46 + 24 * ease((230 - np.linalg.norm((o - eye)[:2])) / 130)); d = o - eye; return math.degrees(math.atan2(d[1], d[0])), math.degrees(math.atan2(d[2], np.linalg.norm(d[:2])))
    i = max(k for k, q in enumerate(L) if q[0] <= t); y, pt = way(i, t)
    if i and t - L[i][0] < .45: a = way(i - 1, L[i][0]); k = ease((t - L[i][0]) / .45); y = a[0] + ((y - a[0] + 180) % 360 - 180) * k; pt = a[1] * (1 - k) + pt * k
    w = min(v / 130, 1); eye[2] += 1.6 * w * abs(math.sin(t * 7.2)); r = .5 * w * math.sin(t * 7.2); pt = max(-32, min(12, pt))
    if 21.63 < t < 23.4: k = (t - 21.63); eye[2] += 34 * max(0, math.sin(min(1, k / .55) * math.pi)); q = math.exp(-k * 1.2); r += 13 * q * math.sin(k * 5.5); y += 9 * q * math.sin(k * 4.1); pt -= 8 * q
    for a, s, d in SHAKE:
        if a <= t < a + d: k = s * (1 - (t - a) / d) ** 2; g = rng(int(t * 24), 3); r += k * .5 * g.normal(); y += k * .35 * g.normal(); pt += k * .45 * g.normal()
    if 39.6 < t < 40.4: k = math.exp(-(t - 39.6) * 5); y += 34 * k; r -= 22 * k
    if t > 42.3: k = ease((t - 42.3) / .75); eye[2] = eye[2] * (1 - k) + 11 * k; r += -34 * k; pt = pt * (1 - k) + 38 * k
    return eye, y, pt, r


def atlas():
    """soft disc, splash, star of a flash, streak, smoke, ring"""
    n = 128; A = np.zeros((n, n * 6, 4), np.float32); y, x = np.mgrid[0:n, 0:n] / (n / 2) - 1 + 1 / n; r = np.hypot(x, y); a = np.arctan2(y, x); R = np.random.default_rng(4); A[..., :3] = 1
    def noise(k): g = R.random((k + 1, k + 1)); X, Y = (np.mgrid[0:n, 0:n] / n * k); i, j = Y.astype(int), X.astype(int); f, h = Y - i, X - j; f, h = f * f * (3 - 2 * f), h * h * (3 - 2 * h); return (g[i, j] * (1 - f) + g[i + 1, j] * f) * (1 - h) + (g[i, j + 1] * (1 - f) + g[i + 1, j + 1] * f) * h
    sum_ = lambda x, y, R: np.max([(q[2] - np.hypot(x - q[0], y - q[1])) * 14 for q in [(m * math.cos(b), m * math.sin(b), z) for m, b, z in zip(R.uniform(.5, .88, 22), R.uniform(0, 6.28, 22), R.uniform(.03, .11, 22))]], 0)
    N = noise(5) * .6 + noise(11) * .4; cells = [np.clip(1 - r, 0, 1) ** 1.6, np.clip(np.maximum((.52 + .9 * (N - .5) - r) * 6, sum_(x, y, R)), 0, 1), np.clip(1 - r / (.35 + .65 * np.abs(np.cos(a * 2.5 + .4)) ** 5), 0, 1) ** .8, np.clip(1 - np.abs(y) * 1.2, 0, 1) ** 2 * np.clip(1 - np.abs(x), 0, 1) ** .4, np.clip((1 - r) * 1.7, 0, 1) * np.clip(N * 1.7 - .25, 0, 1), np.clip(1 - np.abs(r - .84) * 7, 0, 1) * (.5 + N)]
    for i, c in enumerate(cells): A[:, i * n:(i + 1) * n, 3] = np.clip(c, 0, 1)
    I = bpy.data.images.new('fx', n * 6, n, alpha=True); I.alpha_mode = 'CHANNEL_PACKED'; I.pixels.foreach_set(A.ravel()); I.update(); return I


def fx_mat(img, add):
    m = bpy.data.materials.new('fx' + str(add)); m.use_nodes = True; N, L = m.node_tree.nodes, m.node_tree.links; N.clear(); nd = lambda x: N.new('ShaderNode' + x); t, c, e, tr, o, k = nd('TexImage'), nd('Attribute'), nd('Emission'), nd('BsdfTransparent'), nd('OutputMaterial'), nd('Math'); t.image = img; c.attribute_name = 'c'; k.operation = 'MULTIPLY'; L.new(t.outputs[1], k.inputs[0]); L.new(c.outputs['Alpha'], k.inputs[1]); L.new(c.outputs['Color'], e.inputs[0])
    if add: L.new(k.outputs[0], e.inputs[1]); g = nd('AddShader'); L.new(e.outputs[0], g.inputs[0]); L.new(tr.outputs[0], g.inputs[1])
    else: g = nd('MixShader'); L.new(k.outputs[0], g.inputs[0]); L.new(tr.outputs[0], g.inputs[1]); L.new(e.outputs[0], g.inputs[2])
    L.new(g.outputs[0], o.inputs[0]); m.surface_render_method = 'BLENDED'; m.use_backface_culling = False; return m


class Film:
    def __init__(s, hive, parts, act):
        s.sc, s.cam = stage(W, H, 82); world(hive); s.parts = parts; img = atlas(); s.fx = [fx_mat(img, False), fx_mat(img, True)]; s.old = []
        for n, c in CAST.items():
            if isinstance(c, Man): s.man(c, act + '/' + c.kind + '.json')
            else: c.body = Mutant(parts, c.kind, c.scale, strain=c.strain); c.w = c.body.w
        s.gun = Man.__new__(Man); s.man(s.gun, act + '/v.json', .9)
        d = json.load(open(parts + '/gun.json')); v = np.array([p for p, b in zip(d['v'], d['b']) if b == 'rotor']); s.muz = {'gun': V(v[:, 0].max() + 1, *v[:, 1:].mean(0)) - PIV['gun']}; d = json.load(open(parts + '/launcher.json')); v = np.array([p for p, b in zip(d['v'], d['b']) if b == 'gun']); s.muz['launcher'] = V(v[:, 0].max() + 1, *v[v[:, 0] > v[:, 0].max() - 6][:, 1:].mean(0)) - PIV['gun']
        s.li = [bpy.data.objects.new('l%d' % i, bpy.data.lights.new('l%d' % i, 'POINT')) for i in range(4)]; [bpy.context.collection.objects.link(l) for l in s.li]
        for l in s.li: l.data.shadow_soft_size = 4; l.data.use_shadow = False
        s.memo = {}; c = Part('r', 1); c.turned((0, 0, 0), (16, 0, 0), [(0, 1.9), (.7, 1.9), (.88, 1.2), (1, .1)], 'gun', 'iron', 10); vs, fs = c.hard[0][0](0); s.rk = mesh('rocket', vs, fs); m = bpy.data.materials.new('rk'); m.use_nodes = True; N = m.node_tree.nodes; N.clear(); e = N.new('ShaderNodeEmission'); e.inputs[0].default_value = (.12, .10, .08, 1); o = N.new('ShaderNodeOutputMaterial'); m.node_tree.links.new(e.outputs[0], o.inputs[0]); s.rk.data.materials.append(m)

    def man(s, c, f, power=1.15):
        d = json.load(open(f)); c.seq = {n: [np.array(q, np.float32) for q in x['frames']] for n, x in d['seqs'].items()}; n = len(next(iter(c.seq.values()))[0]) // 3; T = d['tx']; o = mesh('man', np.zeros((n, 3)), [(i, i + 1, i + 2) for i in range(0, n, 3)]); uv = np.array(d['uv'], np.float32).reshape(-1, 2); base = os.path.dirname(f)
        for i, t in enumerate(d['tex']):
            w, h = t['w'], t['h']; px = np.fromfile(base + '/' + os.path.basename(t['file']), 'u1').reshape(h, w, 4)[::-1] / 255.; I = bpy.data.images.new('m', w, h); q = np.ones((h, w, 4), np.float32); q[..., :3] = px[..., :3]; I.pixels.foreach_set(q.ravel()); I.update(); o.data.materials.append(glow_mat('m', I, power, .05))
        S = np.array([(t['w'], t['h']) for t in d['tex']])[np.repeat(np.array(T), 3)]; uv = uv / S; uv[:, 1] = 1 - uv[:, 1]; u = o.data.uv_layers.new(name='uv'); u.data.foreach_set('uv', uv.astype(np.float32).ravel()); o.data.polygons.foreach_set('material_index', T); o.data.polygons.foreach_set('use_smooth', [True] * len(T)); c.o = o

    # -- where a spot of someone was at some time
    def spot(s, n, t, b, off=(0, 0, 0)):
        k = (n, round(t, 3))
        if k not in s.memo: c = CAST[n]; p = c.pose(t); s.memo[k] = (p, turn_(0, 0, c.yaw(t)), c.at(t), c.body.scale)
        p, M, at, sc = s.memo[k]; return M @ (p.place(b) + p.turn(b) @ V(*off)) * sc + at

    def mine(s, t): eye, y, p, r = camera(t); f, sd, u = aim(s.cam, eye, y, p, r); return eye + f * 34 + sd * 5 - u * 7.5

    def quad(s, a, P, size, cell, col, A, roll=0., axis=None, flat=False):
        """a picture that looks at you; axis: a streak along it"""
        P = V(*P)
        if flat: x, y = V(1, 0, 0), V(0, 1, 0)
        elif axis is not None: x = nrm(axis); y = nrm(np.cross(x, P - s.eye))
        else: x, y = s.sd, s.up
        if not isinstance(size, tuple): size = (size, size)
        if roll: c, n = math.cos(roll), math.sin(roll); x, y = x * c + y * n, y * c - x * n
        x, y = x * size[0], y * size[1]; s.Q[a].append(((P - x - y, P + x - y, P + x + y, P - x + y), cell, (*col, A)))

    GREEN = ((.035, .15, .010), (.07, .26, .016), (.018, .075, .007))
    def blood(s, t, t0, P, D, n, key, red=False, speed=110., big=1.):
        """drops that fly, fall and stay on the floor"""
        g = rng(*key, n); u = t - t0; C = ((.16, .008, .006), (.24, .012, .01), (.08, .004, .004)) if red else s.GREEN
        for i in range(n):
            v = nrm(V(*D) + g.normal(0, .55, 3)) * speed * g.uniform(.3, 1.2); z = g.uniform(.7, 2.4) * big; c = C[i % 3]; fall = (v[2] + math.sqrt(max(0, v[2] ** 2 + 2 * 330 * max(P[2], .1)))) / 330; q = min(u, fall); X = P + v * q - V(0, 0, 165 * q * q)
            if u < fall: w = v - V(0, 0, 330 * u); s.quad(0, X, (z * 1.9, z * .8), 0, c, .95, axis=w)
            elif i % 3 == 0: s.quad(0, V(X[0], X[1], .35 + .01 * (i % 20)), z * g.uniform(1.6, 3.6), 1, c, .9, g.uniform(0, 6), flat=True)
        if u < .35: k = u / .35; s.quad(0, P + V(*D) * 12 * k, (3 + 8 * k) * min(big, 1.3), 4, C[1], .6 * (1 - k), g.uniform(0, 6))

    def gib(s, c, k, t, t0, limb):
        """the cut-off piece itself, tumbling"""
        S = LIMB[limb]; key = (t0, limb)
        if key not in c.gibs:
            p = c.pose(t0); M, at = turn_(0, 0, c.yaw(t0)), c.at(t0); X = c.body.shape(p); o0 = s.spot(c.name, t0, ANCHOR[limb]); L = []; I = {NAMES.index(b) for b in S}
            for (o, v, b), x in zip(c.body.o, X):
                F = [q.vertices[:] for q in o.data.polygons]; keep = [i for i, q in enumerate(F) if all(int(b[j]) in I for j in q)]
                if not keep: continue
                y = x @ M.T * c.body.scale + at - o0; n = mesh('gib', y, [F[i] for i in keep]); uv = np.empty(len(o.data.loops) * 2, np.float32); o.data.uv_layers[0].data.foreach_get('uv', uv); uv = uv.reshape(-1, 2); w = np.concatenate([uv[o.data.polygons[i].loop_start:o.data.polygons[i].loop_start + 3] for i in keep]); n.data.uv_layers.new(name='uv').data.foreach_set('uv', w.ravel()); n.data.materials.append(o.data.materials[0]); L.append(n)
            c.gibs[key] = (L, o0)
        L, o0 = c.gibs[key]; g = rng(c.name, limb); u = t - t0; d = nrm(o0 - camera(t0)[0]); v = V(d[0] * 40, d[1] * 40, 0) + V(g.normal(0, 60), g.normal(0, 30), 150); T = (v[2] + math.sqrt(v[2] ** 2 + 700 * max(o0[2] - 6, 1))) / 350; q = min(u, T); X = o0 + v * q - V(0, 0, 175 * q * q); a = g.uniform(300, 600) * q; Mx = turn_(a, a * .6, a * .3); M4 = __import__('mathutils').Matrix.Identity(4)
        for i in range(3):
            for j in range(3): M4[i][j] = Mx[i, j]
            M4[i][3] = X[i]
        for o in L: o.matrix_world = M4; o.hide_render = u < 0
        if u < T:
            for i in range(6): w = q - i * .03; w > 0 and s.quad(0, o0 + v * w - V(0, 0, 175 * w * w), 2.6 - .3 * i, 0, s.GREEN[i % 3], .85)
        else: s.quad(0, V(X[0], X[1], .5), 9 * min(1, .3 + (u - T)), 1, s.GREEN[2], .95, 1., flat=True)

    def frame(s, t):
        for o in s.old: bpy.data.objects.remove(o)
        s.old, s.Q = [], ([], []); s.memo.clear(); lights = []; eye, y, p, r = camera(t); s.eye = eye; s.f, s.sd, s.up = aim(s.cam, eye, y, p, r); add = lambda P, e, c: lights.append((P, e, c))
        for n, c in CAST.items():
            on = any(a <= t < b for a, b in c.on)
            if isinstance(c, Man):
                q = c.frame(t).reshape(-1, 3); R = turn_(0, 0, c.yaw(min(t, c.dead))); c.o.data.vertices.foreach_set('co', (q @ R.T + c.at(t) + V(0, 0, 36.2)).astype(np.float32).ravel()); c.o.data.update()
                for x in c.shots:
                    if 0 <= t - x < .3 and x < c.dead:
                        P = c.at(x) + R @ V(27, -3, 0) + V(0, 0, 53); tg = 'A' if x < 11 else 'D' if x < 12.8 else 'E' if x < 16.5 else 'C'; s.round(t, x, P, s.spot(tg, x, 'spine3'), 5000)
                        if t - x < .05: s.quad(1, P, 5, 2, (6, 3.4, 1.2), 1, x * 9); s.quad(1, P, 6, 0, (3, 1.5, .5), .7); add(P, 9e4, (1, .6, .25))
                        s.blood(t, x + .05, s.spot(tg, x, 'spine3', (6, 0, 0)), nrm(P - s.spot(tg, x, 'spine3')) + V(0, 0, .3), 4, (n, int(x * 100))) if t > x + .05 else None
                if t > c.dead: D = c.at(c.dead) + V(0, 0, 50); [s.blood(t, c.dead - .2 + i * .1, D + V(0, 0, 4 * i - 8), V(0, -1, .5), 10, (n, i), True) for i in range(5) if t > c.dead - .2 + i * .1]; s.quad(0, c.at(c.dead + 1) + V(-10, -22, .3), 26 * ease((t - c.dead - .7) / 3), 1, (.09, .004, .003), .95, 1, flat=True)
                continue
            for o, _, _ in c.body.o: o.hide_render = not on
            if not on: continue
            po = c.pose(t); mv = c.move(t); c.body.gone = {b: ANCHOR[l] for _, l in c.lost(t) for b in LIMB[l]}; spin = sum((min(t, b) - a) * 1600 for a, b in ((6.4, 9.6), (33.4, 36.6)) if t > a) if n == 'A' else 0
            c.body.show(po, c.at(t), c.yaw(t), 2 if 'die' in mv or 'roll' in mv else True, spin=spin if c.w == 'gun' else None)
            for t0, l in c.cuts:
                if l != 'head': s.gib(c, 0, t, t0, l) if t >= t0 else None
                if t < t0: continue
                P = s.spot(n, t0, ANCHOR[l]); u = t - t0; N = c.body.spot(po, ANCHOR[l])
                for i, z in enumerate((1., .72, .4)): s.quad(0, N + nrm(s.eye - N) * (2 + i) + V(0, 0, (2.5 if 'die' not in mv else 0) if l == 'head' else 0), (4.2 if l != 'head' else 8.5) * z, 1, (s.GREEN[2], (.05, .13, .012), (.30, .26, .15))[i], 1, i)
                if u < 2.2 and 'die' not in mv or u < .8: [s.blood(t, t0 + .1 * i, s.spot(n, t0 + .1 * i, ANCHOR[l]), V(0, 0, 1) if l == 'head' else V(.2, .3, .3), 5, (n, l, i), speed=120) for i in range(9) if u > .1 * i]
                if l == 'head':
                    P = s.spot(n, t0, 'head', (1, 0, 4)); s.blood(t, t0, P, V(0, 0, .5), 70, (n, 'boom'), speed=230, big=1.6)
                    if u < .6: k = u / .6; [s.quad(0, P + g_ * (6 + 20 * k), 7 + 15 * k, 4, s.GREEN[i % 2], .55 * (1 - k) ** 1.5, i) for i, g_ in enumerate(rng(n, 'm').normal(0, .7, (7, 3)))]
                    s.chunks(t, t0, P, n)
            if 'die' in mv: a = c.do[-1][0]; X = c.at(t) + turn_(0, 0, c.yaw(t)) @ V(-30 if 'die1' in mv else 40, 0, .4); s.quad(0, V(X[0], X[1], .4), 44 * ease((t - a - .9) / 4), 1, s.GREEN[2], .95, .6, flat=True)
        s.shooting(t, add)
        s.weapon(t, add)
        for i, l in enumerate(s.li): P, e, c_ = lights[i] if i < len(lights) else ((0, 0, -500), 0, (1, 1, 1)); l.location = P; l.data.energy = e; l.data.color = c_
        red = max([a * (1 - (t - x) / .55) for x, a in HURT if 0 <= t - x < .55] or [0]); dead = ease((t - 42.4) / 1.5) * .12; end = max(1 - t / .8, ease((t - 48.9) / .6), 0); X = eye + s.f * 1.2
        if red + dead > .01: s.quad(0, X, (3, 2), 0, (.35, .0, .0), min(.75, red * .55 + dead)); 
        if end > .01: s.full(X, (0, 0, 0), end)
        if 21.63 < t < 23.2: k = (t - 21.63) / 1.57; s.full(X, (.55, .5, .45), .30 * (1 - k) ** 2)
        for a in (0, 1): s.build(a)

    def full(s, X, c, A): n = len(s.Q[0]); [s.quad(0, X - s.f * .01 * i, (400, 400), 0, c, 1 - (1 - A) ** .5) for i in range(2)]; s.Q[0][n:] = [(q[0], q[1], q[2]) for q in s.Q[0][n:]]

    def chunks(s, t, t0, P, key):
        g = rng(key, 'bits'); u = t - t0
        for i in range(16):
            v = nrm(g.normal(0, 1, 3) + V(0, 0, .8)) * g.uniform(70, 210); T = (v[2] + math.sqrt(max(0, v[2] ** 2 + 700 * P[2]))) / 350; q = min(u, T); X = P + v * q - V(0, 0, 175 * q * q); X[2] = max(X[2], 1.4); z = g.uniform(1.6, 3.6); s.quad(0, X, (z, z * .75), 1, ((.10, .16, .03), (.30, .26, .17), (.05, .09, .02))[i % 3], 1, i + q * g.uniform(-14, 14)); u < T and s.quad(0, X - v * .02, z * 1.5, 0, s.GREEN[i % 3], .5)

    def round(s, t, t0, A, B_, v=4200.):
        d = B_ - A; L = np.linalg.norm(d); x = (t - t0) * v; d = d / L
        if x < L + 90: a, b = max(0, x), min(L, x + 110); b > a and s.quad(1, A + d * (a + b) / 2, ((b - a) / 2, .75), 3, (7, 3.6, 1.1), 1, axis=d)

    def shooting(s, t, add):
        for x, tg in GUNNER: # his minigun
            if not 0 <= t - x < .5: continue
            P = s.spot('A', x, 'gun', s.muz['gun']); g = rng(int(x * 1000)); B_ = (ME.at(x), CAST['S2'].at(x))[tg == 'S2']; B_ = V(B_[0], B_[1], 48) + V(*g.normal(0, (16, 6, 13) if tg == 'me' else (7, 4, 9))); d = nrm(B_ - P); B_ = B_ + d * (190 if tg == 'me' else 60); B_[2] = max(B_[2], .5); s.round(t, x, P, B_)
            if t - x < .045: s.quad(1, P + d * 6, 15 + g.uniform(0, 6), 2, (7, 3.8, 1.3), 1, g.uniform(0, 6)); s.quad(1, P, 24, 0, (2.2, 1.0, .3), .7); add(P + d * 14, 2.6e5, (1, .62, .28))
            if t - x > .12 and tg == 'S2': s.sparks(t, x + .12, B_, -d, int(x * 1000))
            u = t - x
            if u < .5 and int(x * 16) % 2 == 0: s.quad(0, P + V(0, 0, 26 * u) + d * 10, 5 + 22 * u, 4, (.16, .14, .13), .28 * (1 - u / .5), x)
        t0, t1 = ROCKET; A = s.spot('B', t0, 'gun', s.muz['launcher'])
        if t0 <= t < t0 + 2: # fire behind and before him, then the trail
            u = t - t0; u < .1 and (s.quad(1, A, 30, 2, (7, 3.6, 1.2), 1, 1), add(A, 5e5, (1, .6, .3))); B_ = V(BOOM[0], BOOM[1], 22); 
            for i in range(26): k = i / 26 * (t1 - t0); q = u - k; q > 0 and s.quad(0, A + (B_ - A) * k / (t1 - t0) + V(0, 0, 9 * q), 4 + 15 * q, 4, (.22, .2, .19), .5 * max(0, 1 - q / 1.4), i)
        s.rk.hide_render = not t0 <= t < t1
        if t0 <= t < t1:
            B_ = V(BOOM[0], BOOM[1], 22); d = nrm(B_ - A); X = A + (B_ - A) * (t - t0) / (t1 - t0); z = nrm(np.cross(d, V(0, 1, .01))); M4 = __import__('mathutils').Matrix.Identity(4); y = np.cross(z, d)
            for i in range(3): M4[i][0], M4[i][1], M4[i][2], M4[i][3] = d[i], y[i], z[i], X[i]
            s.rk.matrix_world = M4; g = rng(int(t * 24)); s.quad(1, X - d * 5, 10 + g.uniform(0, 5), 0, (7, 3.4, 1), 1); add(X - d * 6, 1.5e5, (1, .55, .2))
        u = t - t1; B_ = BOOM + V(0, 0, 18)
        if 0 <= u < 2:
            for i, o in enumerate(rng(77).normal(0, 1, (16, 3))): k = u / (.45 + .02 * i); k < 1 and s.quad(1, B_ + o * 26 * k ** .5 + V(0, 0, 20 * k), 22 + 30 * k, 4 if i % 2 else 0, (6 * (1 - k), 2.6 * (1 - k) ** 1.5, .7 * (1 - k) ** 2), 1 - k, i); s.quad(0, B_ + o * 34 * min(1, u * 2) + V(0, 0, 40 * u), 20 + 36 * u, 4, (.045, .04, .038), .6 * (1 - u / 2), i * 2)
            add(B_ + V(0, 0, 20), 2.2e6 * max(0, 1 - u / .5), (1, .55, .22)); s.sparks(t, t1, B_, V(0, 0, 1), 5, 40, 420)
        if t > t1: s.quad(0, V(BOOM[0], BOOM[1], .3), 38, 1, (.012, .011, .010), .85, 2, flat=True)
        for x, c, o in ((21.63, 'C', 62), (42.2, 'A', 48)): # the blow into the ground: ring, dust
            u = t - x
            if 0 <= u < 1.1:
                P = CAST[c].at(x) + turn_(0, 0, CAST[c].yaw(x)) @ V(o, 0, 1); k = u / .5; k < 1 and [s.quad(1, P + V(0, 0, h), 20 + 190 * k, 5, (1.6, 1.25, .8), .8 * (1 - k), flat=True) for h in (0, 3)]; [s.quad(0, P + V(math.cos(i), math.sin(i), .1) * (15 + 120 * u ** .6) + V(0, 0, 8 + 22 * u), 12 + 26 * u, 4, (.13, .11, .10), .5 * (1 - u / 1.1), i) for i in range(14)]; s.sparks(t, x, P + V(0, 0, 2), V(0, 0, 1), int(x), 24, 240)

    def sparks(s, t, t0, P, D, key, n=5, v=150):
        g = rng(key, 9); u = t - t0
        for i in range(n):
            w = nrm(V(*D) + g.normal(0, .7, 3)) * v * g.uniform(.4, 1); life = g.uniform(.12, .4)
            if 0 <= u < life: s.quad(1, P + w * u - V(0, 0, 165 * u * u), (3.2, .5), 3, (5, 2.6, .8), 1 - u / life, axis=w - V(0, 0, 330 * u))

    def weapon(s, t, add):
        """your own rifle, and what it does"""
        for x, n, b in MINE:
            u = t - x
            if not 0 <= u < 4: continue
            g = rng(int(x * 1000), 2); T = s.spot(n, x, b, (5, *g.normal(0, 1.6, 2))); eye, y, p, r = camera(x); f, sd, up = aim(s.cam, eye, y, p, r); A = eye + f * 34 + sd * 5 - up * 6; d = nrm(T - eye)
            if u < .25: s.round(t, x, A, T, 5200)
            if u > .04: hard = n in 'AB' and b == 'spine3' and int(x * 10) % 2; (s.sparks(t, x + .04, T, -d, int(x * 999), 9, 170) if hard else s.blood(t, x + .04, T, -d * .8 + V(0, 0, .35), 11, (n, int(x * 1000)), speed=125))
        s.f, s.sd, s.up = aim(s.cam, *camera(t)); fire = [x for x, _, _ in MINE if 0 <= t - x < .35]; S = s.gun.seq; q = S['idle'][0]; o = V(0, 0, 0); d = 0.
        if RELOAD[0] <= t < RELOAD[1]: q = S['reload'][min(int((t - RELOAD[0]) * 35), 95)]
        elif fire: q = S['sshoot1'][min(int((t - fire[-1]) * 30), 30)]
        for a, b in ((14.5, .4), (15.28, .4), (16.0, .4), (39.6, .7), (40.54, .5)): d += 5 * math.sin(math.pi * (t - a) / b) if a < t < a + b else 0
        if 21.63 < t < 23.7: d += 9 * ease((t - 21.63) / .2) * (1 - ease((t - 23.1) / .6))
        if t > 42.2: d += 60 * ease((t - 42.2) / .4)
        v = np.linalg.norm((ME.at(t + .05) - ME.at(t - .05))[:2]) * 10; w = min(v / 130, 1); X = np.array(q).reshape(-1, 3) + [0, .5 * w * math.sin(t * 7.2), -d - .3 * w * abs(math.sin(t * 7.2))]; Y = s.eye + X[:, :1] * s.f - X[:, 1:2] * s.sd + X[:, 2:] * s.up; s.gun.o.data.vertices.foreach_set('co', Y.astype(np.float32).ravel()); s.gun.o.data.update()
        if fire and t - fire[-1] < .045: P = s.eye + s.f * 35 + s.sd * 5.2 - s.up * 5.2; z = 2.6 + 1.6 * (int(fire[-1] * 977) % 5) / 4; s.quad(1, P, z, 2, (6, 3.4, 1.3), 1, fire[-1] * 7); s.quad(1, P, z * 1.3, 0, (3, 1.5, .5), .8); add(P + s.f * 6, 9e4, (1, .65, .3))

    def build(s, a):
        Q = s.Q[a]
        if not Q: return
        n = len(Q); o = mesh('fx', np.array([p for q in Q for p in q[0]]), [(4 * i, 4 * i + 1, 4 * i + 2, 4 * i + 3) for i in range(n)]); C = np.repeat(np.array([q[2] for q in Q], np.float32), 4, 0); at = o.data.attributes.new('c', 'FLOAT_COLOR', 'POINT'); at.data.foreach_set('color', C.ravel()); k = np.array([q[1] for q in Q])[:, None, None]; uv = np.tile(np.array([[(.01, .01), (.99, .01), (.99, .99), (.01, .99)]], np.float32), (n, 1, 1))
        full = np.array([abs(q[0][1][0] - q[0][0][0]) + abs(q[0][1][1] - q[0][0][1]) > 700 for q in Q]); uv[full] = .5; uv[..., 0] = (uv[..., 0] + k[..., 0]) / 6; o.data.uv_layers.new(name='uv').data.foreach_set('uv', uv.astype(np.float32).ravel()); o.data.materials.append(s.fx[a]); s.old.append(o)


def noises(game):
    """-> (time, file, loudness, who) of everything that is heard"""
    L = []; add = lambda t, f, v=1., w=None: L.append((t, f, v, w)); G = game + '/'
    for n, c in CAST.items():
        if isinstance(c, Man): [add(x, G + 'weapons/m4/m4-fire.wav', .42, n) for x in c.shots if x < c.dead]; add(c.dead, G + 'player/die2.wav' if n == 'S1' else G + 'player/die1.wav', .9, n); add(c.dead + .7, 'fall1', .5, n); continue
        for q in c.says: add(q[0], q[1], 1.5 * (q[2] if len(q) > 2 else 1), n)
        for i, q in enumerate(c.do):
            t0, mv, rate = (*q, 1.)[:3]; m = gunmoves.M[mv]; t1 = c.do[i + 1][0] if i + 1 < len(c.do) else END; k = mv.split('_')[-1] if mv[1] == '_' else mv
            if m['loop'] and any(x in mv for x in ('walk', 'run', 'wander')):
                st = m['sec'] / rate / (4 if 'wander' in mv else 2); j = 0
                while t0 + j * st < t1: x = t0 + j * st; any(a <= x < b for a, b in c.on) and (add(x, 'step%d' % (1 + j % 4), .75, n), j % 3 == 0 and add(x, 'gear%d' % (1 + (j // 3) % 4), .6, n)); j += 1
            if 'dash' in mv or 'roll' in mv: add(t0, 'gear_big1', 1., n); 'roll' in mv and add(t0 + .5, 'gear_big2', .8, n)
            if 'die' in mv: [add(t0 + e[0] - (.2 if e[2] != 'drop' else 0), 'drop' if e[2] == 'drop' else 'fall2', 1.5, n) for e in m['ev']]
            for e in m['ev']:
                if e[1] == 600 and mv != 'rocket': h = t0 + e[0] / rate; b = c.w == 'blades'; add(h - (.16 if b else .33), 'swing_blade' if b else 'swing_big', .9, n)
    for t, f in ((14.5, 'cut1'), (15.28, 'cut2'), (16.0, 'cut1'), (19.68, 'gun_hit'), (21.63, 'slam'), (23.6, 'gun_hit'), (39.6, 'gun_hit'), (40.54, 'gun_hit'), (42.2, 'slam')): add(t, f, 1.5, 'E' if f[:3] == 'cut' else 'C' if t < 30 else 'A')
    for a, b in ((6.0, 9.4), (33.0, 36.4)): add(a, 'gun_spinup', 1., 'A'); add(b, 'gun_spindown', 1., 'A')
    [add(x, 'gun_fire', .8, 'A') for x, _ in GUNNER[::2]]; [add(x, G + 'weapons/m4/m4-fire.wav', .6) for x, _, _ in MINE]; [add(x + .06, G + 'player/bodyhit%d.wav' % (1 + i % 4), .5, n) for i, (x, n, _) in enumerate(MINE)]; add(ROCKET[0], 'rocket_fire', 1.6, 'B'); add(ROCKET[1], 'slam', 1.9); add(ROCKET[1], G + 'explo/explode3.wav', 1.3); [add(x, G + 'player/pain%d.wav' % (1 + i % 4), .7) for i, x in enumerate((14.6, 16.05, 21.75, 23.65, 29.4, 34.7, 35.8, 39.7, 40.6))]; add(42.4, G + 'player/die3.wav', .8); add(42.9, G + 'player/land.wav', .8)
    for t in (12.35, 25.5, 32.2): add(t, G + 'player/splat.wav', 1.4, 'D' if t < 20 else 'C' if t < 30 else 'B'); add(t, G + 'player/headshot2.wav', 1., 'D' if t < 20 else 'C' if t < 30 else 'B')
    add(11.95, G + 'player/splat.wav', 1., 'D'); add(16.15, G + 'player/splat.wav', 1.1, 'E'); [add(RELOAD[0] + a, G + f'weapons/m4/{f}.wav', .8) for a, f in ((.5, 'clipout'), (1.3, 'clipin'), (2.1, 'boltpull'))]; return sorted(L, key=lambda q: q[0])


def sound(snd, game, out):
    n = int((END + .5) * 44100); X = np.zeros((n, 2)); wet = np.zeros(n); C = {}; miss = set()
    for t, f, v, w in noises(game):
        p = f if '/' in f else f'{snd}/{f}.wav'
        if p not in C:
            try: C[p] = read(p)
            except Exception as e: C[p] = None; miss.add(f'{p}: {e}')
        x = C[p]
        if x is None or t < 0: continue
        a = int(t * 44100); x = x[:max(0, n - a)]; L = R = v; far = 0
        if w: eye, y, _, _ = camera(t); d = CAST[w].at(t) - eye; D = np.linalg.norm(d[:2]); far = min(1, D / 900); g = v / (1 + (D / 330) ** 1.3); s = math.sin(math.radians(y) - math.atan2(d[1], d[0])) * .55 * min(1, D / 80); L, R = g * math.sqrt(.5 - s / 2) * 1.41, g * math.sqrt(.5 + s / 2) * 1.41
        X[a:a + len(x), 0] += x * L; X[a:a + len(x), 1] += x * R; wet[a:a + len(x)] += x * (L + R) / 2 * (.25 + .6 * far)
    g = np.random.default_rng(1); m = int(1.1 * 44100); k = 2 ** math.ceil(math.log2(n + m)); FW = np.fft.rfft(wet, k); hum = np.zeros(n); q = np.arange(n) / 44100
    for f, a in ((50, .012), (100.4, .007), (37.3, .010)): hum += a * np.sin(6.2832 * f * q) * (1 + .3 * np.sin(q * .7 + f))
    for c in (0, 1): ir = g.normal(0, 1, m) * np.exp(-np.arange(m) / 44100 * 5.2); ir = np.convolve(ir, np.ones(9) / 9, 'same'); ir[:600] *= .2; ir /= np.sqrt((ir ** 2).sum()); X[:, c] += np.fft.irfft(FW * np.fft.rfft(ir, k), k)[:n] * .5 + hum
    X *= np.minimum(1, np.minimum(q / .6, (END - q).clip(0) / .8))[:, None]; X *= .13 / np.sqrt((X ** 2).mean()); X = np.tanh(X * 1.1) * .93; w = wave.open(out, 'wb'); w.setnchannels(2); w.setsampwidth(2); w.setframerate(44100); w.writeframes((X * 32767).astype('<i2').tobytes()); w.close(); print('sound', out, round(float(np.sqrt((X ** 2).mean())), 3), 'missing', miss)


if __name__ == '__main__':
    a = sys.argv[sys.argv.index('--') + 1:]; cast()
    if a[0] == "at":
        VOICES = os.environ["SND"]; F = Film(*a[1:4]); F.sc.render.image_settings.file_format = "JPEG"
        for x in a[5].split(","): F.frame(float(x)); F.sc.render.filepath = f"{a[4]}/a{int(float(x) * 1000):06d}.jpg"; bpy.ops.render.render(write_still=True)
    if a[0] == 'frames':
        import time; VOICES = os.environ['SND']; F = Film(a[1], a[2], a[3]); t0 = time.time(); lo, hi, st = int(a[5]), int(a[6]), int(a[7]) if len(a) > 7 else 1; F.sc.render.image_settings.file_format = 'JPEG'; F.sc.render.image_settings.quality = 94
        for i in range(lo, min(hi, int(END * FPS)), st):
            f = f'{a[4]}/f{i:05d}.jpg'
            if st == 1 and os.path.exists(f) and not os.environ.get('AGAIN'): continue
            F.frame(i / FPS); F.sc.render.filepath = f; bpy.ops.render.render(write_still=True)
        print('frames', lo, hi, round(time.time() - t0, 1), 's', flush=True)
    if a[0] == 'sound':
        for c in CAST.values(): c.w = 'x' if isinstance(c, Man) else {'gun': 'gun', 'launcher': 'gun', 'hammer': 'hammer'}.get(SETS[c.kind][4], 'blades')
        sound(a[1], a[2], a[3])
    if a[0] == 'film':
        bpy.ops.wm.read_factory_settings(use_empty=True); sc = bpy.context.scene; sc.render.resolution_x, sc.render.resolution_y, sc.render.fps = W, H, FPS; sc.view_settings.view_transform = 'Standard'; L = sorted(x for x in os.listdir(a[1]) if x.endswith('.jpg')); q = sc.sequence_editor_create(); S = q.strips if hasattr(q, 'strips') else q.sequences; i = S.new_image('v', f'{a[1]}/{L[0]}', 1, 1); [i.elements.append(x) for x in L[1:]]; i.frame_final_duration = len(L); S.new_sound('a', a[2], 2, 1); sc.frame_start, sc.frame_end = 1, len(L)
        r = sc.render; ims = r.image_settings; hasattr(ims, 'media_type') and setattr(ims, 'media_type', 'VIDEO'); ims.file_format = 'FFMPEG'; r.ffmpeg.format = 'MPEG4'; r.ffmpeg.codec = 'H264'; r.ffmpeg.constant_rate_factor = 'MEDIUM'; r.ffmpeg.audio_codec = 'AAC'; r.ffmpeg.audio_bitrate = 192; r.ffmpeg.gopsize = 24; r.filepath = a[3]; r.use_file_extension = False; r.threads_mode = 'FIXED'; r.threads = 4; bpy.ops.render.render(animation=True); print('film', len(L), 'frames', os.path.getsize(a[3]) // 1024, 'KB')

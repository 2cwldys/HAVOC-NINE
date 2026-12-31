"""The sounds of the minigun mutants: H9XASH/ts/sound/monsters/minigun_mutant/*.wav. All of it is ours: the lines are spoken by the game's own offline voice
(H9XASH/ts/h9tts, Kokoro, Apache 2.0) and then made deep, wet and torn; everything else,
the gun, the blows, the cries, the breath and the gear, is put together from free recordings (minigun-mutant-sources, CC0, see its ORIGIN.txt). No sound of another game is used.

  python tools/make-minigun-mutant-sounds.py [--out <folder>] [--only name,name] [--tts <h9tts folder>] [--keep <folder for the plain voice>]

22050 Hz, 16 bit, one channel, as the game's other monster sounds. The same every time (fixed seeds); the plain voice is made once and kept.
The lines go out on the voice channel, so the engine opens the jaw (the model's mouth controller) with their loudness."""
import argparse, math, os, subprocess, wave
import numpy as np
SR = 22050; HERE = os.path.dirname(os.path.abspath(__file__)); GAME = os.path.join(HERE, '..', 'H9XASH', 'ts')
# name: (words, voice, how deep (1: as spoken), how torn 0..1)
LINES = {
    'sight1': ("There you are, you little shit!", 1, .76, .55), 'sight2': ("Fresh, fucking meat!", 3, .78, .7), 'sight3': ("I smell your fear. I fucking love it.", 1, .74, .5),
    'taunt1': ("I'll wear your skin!", 3, .76, .6), 'taunt2': ("Run, bitch! I like them warm.", 1, .76, .55), 'taunt3': ("Hold still, you worthless piece of shit!", 1, .77, .65), 'taunt4': ("I'm going to rip your fucking spine out!", 3, .78, .65), 'taunt5': ("Eat lead, motherfucker!", 1, .78, .7),
    'kill1': ("You're meat now. My meat.", 1, .72, .5), 'kill2': ("I'm gonna fuck up what's left of you.", 3, .75, .5), 'kill3': ("I'll hang your guts from the pipes.", 1, .74, .5), 'kill4': ("Your skull goes on my shoulder.", 3, .74, .5),
    'idle1': ("Where are you, meat?", 1, .72, .5), 'idle2': ("Hungry. So, fucking hungry.", 3, .70, .5), 'idle3': ("Blood! I want fucking blood!", 1, .75, .7), 'idle4': ("Stitch me up! Send me back! More!", 3, .77, .7),
    'smash1': ("Break! Break! Fucking break!", 3, .76, .7), 'smash2': ("I'll flatten you, maggot!", 1, .75, .65), 'rush1': ("Come here, you little bitch!", 3, .82, .65), 'rush2': ("I'll cut you to fucking ribbons!", 1, .82, .7), 'call1': ("Meat! Over here! Tear it apart!", 3, .78, .7),
    'hurt1': ("Is that all you've got, bitch?", 1, .77, .65), 'dodge1': ("Missed me, asshole!", 3, .78, .6)}


def band(x, lo, hi, soft=.25):
    """what lies between two pitches, with soft edges"""
    n = len(x); F = np.fft.rfft(x, n + 2048); f = np.maximum(np.fft.rfftfreq(n + 2048, 1 / SR), 1e-3); g = np.ones(len(f))
    if lo: g /= np.sqrt(1 + (lo / f) ** (2 / soft))
    if hi: g /= np.sqrt(1 + (f / hi) ** (2 / soft))
    return np.fft.irfft(F * g, n + 2048)[:n]


def speed(x, r): n = int(len(x) / r); return np.interp(np.arange(n) * r, np.arange(len(x)), x)
def follow(x, ms=12): k = max(1, int(SR * ms / 1000)); w = np.hanning(2 * k + 1); return np.sqrt(np.maximum(np.convolve(x * x, w / w.sum(), 'same'), 0))
def slow(n, hz, rng): m = max(4, int(n / SR * hz) + 4); return np.interp(np.linspace(0, m - 1.001, n), np.arange(m), rng.normal(0, 1, m))
def fit(x, n): return x[:n] if len(x) >= n else np.concatenate([x, np.zeros(n - len(x))])


def lower(x, r, grain=.052):
    """deeper by r, as long as before: short pieces laid over each other"""
    y = speed(x, r); g = int(grain * SR); h = g // 2; n = len(x); out = np.zeros(n + g * 2); w = np.hanning(g)
    for i in range(0, n - h, h):
        at = int(i / n * max(1, len(y) - g)); best, bs = at, -1e9
        for s in range(max(0, at - 90), min(len(y) - g - 1, at + 90), 6): # where the pieces fit best
            c = float(np.dot(y[s:s + h], out[i:i + h])); (best, bs) = (s, c) if c > bs else (best, bs)
        out[i:i + g] += fit(y[best:best + g], g) * w
    return out[:n]


def room(x, wet, rng, size=.16):
    n = int(size * SR * 2.2); ir = rng.normal(0, 1, n) * np.exp(-np.arange(n) / (size * SR * .38)); ir[:int(.006 * SR)] = 0; ir = band(ir, 180, 3200); ir /= np.sqrt((ir ** 2).sum()); m = len(x) + n; return fit(x, m) + wet * np.fft.irfft(np.fft.rfft(x, m) * np.fft.rfft(ir, m), m)


def pitch(x, lo=52, hi=270, hop=110):
    """-> how high it is spoken every 5 ms (0: no tone there, an s or a breath)"""
    w = int(.042 * SR); n = max(1, (len(x) - 2 * w) // hop); F = np.zeros(n); a, b = int(SR / hi), int(SR / lo); y = band(x, 50, 900); loud = follow(y, 20); top = loud.max() + 1e-9
    for i in range(n):
        s = y[i * hop:i * hop + 2 * w]
        if loud[min(len(x) - 1, i * hop + w)] < .045 * top: continue
        s = (s - s.mean()) * np.hanning(len(s)); S = np.fft.rfft(s, 4 * w); r = np.fft.irfft(S * np.conj(S))[:b + 2]; r = r / (r[0] + 1e-12) / np.maximum(.2, 1 - np.arange(b + 2) / (2 * w)); k = a + int(np.argmax(r[a:b])); q = [m for m in range(a + 1, k) if r[m] > .9 * r[k] and r[m] >= r[m - 1] and r[m] >= r[m + 1]]; k = q[0] if q else k
        if r[k] > .42: F[i] = SR / k
    v = F > 0; G = F.copy()
    for i in range(n):
        s = F[max(0, i - 4):i + 5]; s = s[s > 0]; G[i] = np.median(s) if v[i] and len(s) > 2 else 0
    return G, hop, w


def throat(x, deep, big, rng, rough=.4, slower=1.06, rise=1.):
    """the same voice out of a far bigger body: every beat of its folds is taken by itself and set down again further from the next (deep: of the pitch),
    the throat itself larger (big: of its resonances), and the beats uneven, as when the false folds swing along: that is a growl"""
    y = speed(x, big); F, hop, w = pitch(y); at = lambda i: F[min(len(F) - 1, max(0, (i - w) // hop))]; lp = band(y, 40, 700); M, V = [], []; i = w
    while i < len(y) - w: # where each beat starts
        f = at(i)
        if f: p = int(SR / f); a = max(0, i - p // 5); i = a + int(np.argmax(lp[a:i + p // 5 + 1])); M.append(i); V.append(p); i += p
        else: M.append(i); V.append(0); i += int(.006 * SR)
    M, V = np.array(M), np.array(V); mid = np.median(SR / V[V > 0]) if (V > 0).any() else 100.; stretch = big * slower; n = int(len(y) * stretch); out = np.zeros(n + 4096); t = float(M[0] * stretch); beat = 0; drift = 0.
    while t < n:
        k = int(np.argmin(np.abs(M - t / stretch))); m, p = M[k], V[k]
        if p:
            f = SR / p; f = mid * deep * (f / mid) ** rise; To = SR / f; drift = .85 * drift + rng.normal(0, .016); h = int(min(1.3 * p, To * .98)); a = (1., 1 - rough, 1 - rough * .35, 1 - rough * .8)[beat % 4] * rng.normal(1, .10); beat += 1; step = To * (1 + drift)
        else: h = int(.009 * SR); a = .62; step = .006 * SR; m = m + int(rng.integers(-40, 40))
        lo, hi = max(0, m - h), min(len(y), m + h); s = y[lo:hi] * np.hanning(2 * h)[lo - m + h:hi - m + h]
        if p: Q = np.fft.rfft(s, 2048); s = .82 * s + .30 * np.fft.irfft(np.abs(Q) * np.exp(1j * rng.uniform(0, 6.283, len(Q))), 2048)[:len(s)] * np.hanning(len(s)) # air through it
        c = int(t) - (m - lo)
        if c >= 0: out[c:c + len(s)] += a * s
        t += step
    return out[:n]


def body(y, rng, wet=.12, sub=.42):
    """a chest under it, nothing sharp above it"""
    y = y / (np.abs(y).max() + 1e-9); e = follow(y, 30); y = y / np.maximum(e, .22 * e.max()) ** .35; y = band(y, 48, 4300, .5); y = y + 1.15 * band(y, 60, 260) + .35 * band(y, 380, 900) - .35 * band(y, 2300, 4600); y = y / np.abs(y).max(); return room(np.tanh(1.35 * y), wet, rng, .13)


def voice(name, a):
    words, who, deep, torn = LINES[name]; os.makedirs(a.keep, exist_ok=True); w = os.path.join(a.keep, f'{name}.wav')
    if not os.path.exists(w) or a.fresh: subprocess.run([os.path.join(a.tts, 'bin', 'h9kokoro64.exe'), '--say', 'man', str(who), w, words, '--threads', '3', '--no-stream'], check=True, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, creationflags=0x08000000)
    with wave.open(w) as f: x = np.frombuffer(f.readframes(f.getnframes()), np.int16).astype(float) / 32768; r = f.getframerate()
    rng = np.random.default_rng(sum(map(ord, name)) * 7); x = speed(x, r / SR); x = band(x, 60, 8000); F, _, _ = pitch(x); f0 = float(np.median(F[F > 0])); want = 68 * (deep / .76)     # about 65 a second: as low as a very big man can growl
    y = throat(x, want / (f0 * .80), .80, rng, .30 + .35 * torn, 1.20, 1.25); under = throat(x, want * .5 / (f0 * .72), .72, rng, .25, 1.20, 1.1); m = min(len(y), len(under)); y = y[:m] / np.abs(y).max() + .40 * band(under[:m] / np.abs(under).max(), 35, 420)
    return body(y, rng)


def cry(files, low, rough, sec):
    """no words: free recordings of creatures and people (minigun-mutant-sources), out of the same throat"""
    rng = np.random.default_rng(sum(map(ord, files[0])) + low); L = []; big = .76
    for f in files: x = src(f); q = np.nonzero(follow(x, 15) > .03)[0]; x = x[max(0, q[0] - 200):q[-1] + 400]; F, _, _ = pitch(x); f0 = float(np.median(F[F > 0])) if (F > 0).any() else 120.; L.append(throat(x, low / (f0 * big), big, rng, rough, 1., .9))
    k = int(.05 * SR); y = L[0]
    for x in L[1:]: r = np.linspace(0, 1, k); y = np.concatenate([y[:-k], y[-k:] * (1 - r) + x[:k] * r, x[k:]])
    y = y[:int(sec * SR)]; m = min(len(y), int(.12 * SR)); y[-m:] *= np.linspace(1, 0, m) ** 1.5; return body(y, rng, .16)


def src(name, deep=1.):
    with wave.open(os.path.join(HERE, 'minigun-mutant-sources', name + '.wav')) as f: x = np.frombuffer(f.readframes(f.getnframes()), np.int16).astype(float) / 32768
    x = x / (np.abs(x).max() + 1e-9); return speed(x, deep) if deep != 1 else x
def lay(sec, *L):
    """[(when, what, how loud)] over each other"""
    y = np.zeros(int(sec * SR))
    for at, x, a in L: i = int(at * SR); m = min(len(x), len(y) - i); y[i:i + m] += a * x[:m]
    return y
def ride(x, rate):
    """a recording played faster and slower: rate for each moment of the result"""
    at = np.cumsum(rate) % (len(x) - 2); return np.interp(at, np.arange(len(x)), x)
def deep_(x, hz, a): return x + a * band(x, 25, hz)
def hall(x, wet, k, size=.16): return room(x, wet, np.random.default_rng(300 + k), size)


def gun(kind):
    """fire: two rounds in 0.1 s, a rifle's crack over the boom of a bigger one, and a tail that the next shot cuts off. The barrels turning: a chain winch, faster and slower"""
    if kind == 'fire':
        L = []
        for at, d in ((0, 1.), (.05, .94)): L += [(at, src('shot_ak47', .90 * d), 1.), (at, src('shot_mosin', .74 * d), .55), (at, band(src('shot_ak47', .95 * d), 1400, 0) * 1., .9), (at + .004, src('shot_far', .9 * d), .22), (at + .03, src('bfh1_metal_hit_05', 1.4 * d), .2)]
        return np.tanh(1.5 * lay(.62, *L))
    if kind == 'spinup': n = int(1.0 * SR); t = np.linspace(0, 1, n); w = ride(src('winch_7'), .45 + 1.35 * t ** 1.3); v = ride(src('winch_3'), .5 + 1.9 * t ** 1.5); return np.tanh(1.4 * lay(1.05, (0, src('bfh1_metal_hit_05', .7), .8), (.03, src('metalLatch', .7), .5), (0, deep_(w, 300, .8) * (.35 + .65 * t), .8), (0, v * t, .45)))
    n = int(1.35 * SR); t = np.linspace(0, 1, n); w = ride(src('winch_7'), 1.8 * (1 - t) ** 1.4 + .16); v = ride(src('winch_3'), 2.2 * (1 - t) ** 1.5 + .12); return np.tanh(1.4 * lay(1.45, (0, deep_(w, 300, .8) * (1 - t) ** .8, .85), (0, v * (1 - t) ** 1.6, .4), (1.22, src('metalLatch', .6), .3)))


SM = ['step_metal', 'step_metal_2', 'step_metal_3', 'step_metal_4']
def gear(kind, k=0):
    """plates, straps, the belt and loose iron on a heavy body"""
    if kind == 'rattle': return hall(lay(.62, (0, src('beltHandle' + str(1 + k % 2), .74), .5), (.03, src(SM[k % 4], .70), .8), (.17, src('rattle1', .8 + .07 * k), .42), (.29, src(SM[(k + 1) % 4], .62), .5), (.05, src('cloth1', .6), .5)), .14, k)
    if kind == 'big': return hall(lay(1.15, (0, src('clothBelt' + ('2' if k else ''), .58), .9), (.05, src(SM[k], .52), 1.), (.16, src('rattle1', .62), .8), (.30, src(SM[k + 1], .5), .9), (.34, src('metalPot3', .52), .30), (.52, src('bfh1_hit_07', .7), .9), (.55, src(SM[k + 2], .56), 1.), (.64, src('rattle1', .74), .6), (.72, src('clothBelt', .66), .6)), .2, k)
    if kind == 'step': return hall(np.tanh(1.5 * lay(.55, (0, src('bfh1_hit_07', .62 + .04 * k), 1.), (.005, src('stomp_01', .74 + .04 * k), .6), (.012, src(SM[k], .55), .7), (.09, src(SM[(k + 2) % 4], .7), .28))), .14, k)
    if kind == 'drop': return hall(np.tanh(1.6 * lay(2.2, (0, src('metal_slam_01', .6), 1.1), (0, src('bfh1_metal_falling_01', .55), .9), (.004, src('clank1', .5), .8), (.01, src('qubodupImpactMetal', .55), .9), (.30, src('bfh1_metal_hit_02', .55), .8), (.42, src('bfh1_metal_falling_02', .6), .5), (.74, src('metal_slam_01', .8), .5), (.80, src('rattle1', .6), .5), (1.0, src('metal_sheet_06', .6), .25))), .26, 9, .3)
    if kind == 'fall': return hall(np.tanh(1.5 * lay(1.95, (0, src('clothBelt', .46), .8), (.10, src(SM[0], .5), .6), (.16, src('dropLeather', .42), .7), (.24, src('bfh1_hit_02', .55 + .06 * k), 1.5), (.245, src('stomp_01', .5), .9), (.25, src(SM[1 + k], .42), .9), (.26, src('qubodupImpactMeat02', .6), .7), (.30, src('rattle1', .5), .8), (.46, src('clothBelt2', .4), .9), (.62, src('bfh1_hit_07', .55), .7), (.65, src(SM[2], .5), .6), (.8, src('cloth1', .38), .6))), .22, 20 + k, .24)


def wheeze(k):
    """in through torn pipes, out with a rattle: a breath, and a snore under it as loud as the breath is"""
    b = src('breath', (.62, .56, .70)[k]); w = min(len(b), int((2.9, 3.3, 2.4)[k] * SR)); b = b[:w]; e = follow(b, 60); e /= e.max(); s = src('snore_02', (.62, .55, .7)[k]); s = np.resize(s, w); c = np.resize(src('breath_02', (.55, .6, .5)[k]), w); return hall(np.tanh(1.5 * (band(b, 90, 3600) + .55 * s * np.maximum(e, .12) + .35 * c * e)), .16, 40 + k) * .8


def slam():
    """the sledgehammer meets the ground: iron, stone that breaks, and what falls down again"""
    return hall(np.tanh(1.9 * lay(1.7, (0, deep_(src('shot_far', .5), 150, 1.), 1.0), (0, src('bfh1_hit_02', .5), 1.4), (0, src('metal_slam_01', .55), .9), (.004, src('qubodupImpactStone', .6), 1.0), (.01, src('bfh1_rock_breaking_01', .7), .9), (.25, src('bfh1_rock_falling_01', .75), .6), (.55, src('bfh1_rock_falling_02', .7), .5))), .3, 42, .32)
def clang(): return hall(np.tanh(1.6 * lay(.75, (0, src('qubodupImpactMetal', .7), 1.), (0, src('bfh1_hit_02', .8), 1.), (.004, src('bfh1_metal_hit_03', .7), .5), (.01, src('qubodupImpactMeat02', .8), .8))), .14, 5)
def whoosh(names, low, sec): return hall(lay(sec, *[(at, src(n, low * d), a) for n, at, d, a in names]), .1, 81)
def cut(k): return hall(np.tanh(1.7 * lay(.6, (0, src('knifeSlice' + ('2' if k else ''), .74), .8), (.02, src('qubodupImpactMeat0' + str(1 + k), .72), 1.), (.03, src('bfh1_hit_07', .9), .6))), .1, 60 + k)
def thump(): return hall(np.tanh(1.8 * lay(.6, (0, src('bfh1_hit_02', .85), 1.), (.002, src('qubodupImpactMeat02', .82), 1.), (.005, src('bfh1_hit_08', .8), .5))), .1, 66)
def launch(): return np.tanh(1.7 * lay(2.2, (0, deep_(src('shot_far', .62), 160, .8), 1.1), (0, src('launch', .9), 1.1), (.0, src('swish_9', .3), .4)))


CRIES = { # recordings, how low (beats a second), how rough, how long at most
    'pain1': (('human_03',), 74, .5, .9), 'pain2': (('human_05',), 82, .5, .8), 'pain4': (('human_07',), 64, .55, .9), 'pain3': (('human_06', 'roar_04'), 70, .6, 1.5), 'grunt1': (('grunt_08',), 60, .5, .6), 'swing1': (('human_02',), 78, .5, .6),
    'snarl1': (('monster_20',), 48, .6, 1.6), 'snarl2': (('grunt_06', 'grunt_09'), 44, .6, 1.5), 'bark1': (('roar_04',), 74, .55, 1.1), 'bark2': (('roar_06',), 86, .55, 1.1), 'bark3': (('monster_12',), 66, .55, .9),
    'roar1': (('roar_05', 'roar_04'), 70, .6, 2.1), 'rage1': (('roar_04', 'roar_05', 'roar_06'), 78, .6, 2.6), 'rage2': (('roar_06', 'roar_05'), 62, .65, 2.1), 'death1': (('human_06', 'roar_05', 'grunt_06'), 60, .65, 2.6), 'death2': (('human_07', 'monster_20'), 54, .65, 2.4), 'death3': (('roar_06', 'monster_20'), 50, .7, 2.6)}
OTHER = {'gun_fire': lambda: gun('fire'), 'gun_spinup': lambda: gun('spinup'), 'gun_spindown': lambda: gun('spindown'), 'gun_hit': clang, **{f'gear{i + 1}': (lambda i=i: gear('rattle', i)) for i in range(4)}, 'gear_big1': lambda: gear('big', 0), 'gear_big2': lambda: gear('big', 1), **{f'step{i + 1}': (lambda i=i: gear('step', i)) for i in range(4)}, 'drop': lambda: gear('drop'), 'fall1': lambda: gear('fall', 0), 'fall2': lambda: gear('fall', 1),
         **{f'breath{i + 1}': (lambda i=i: wheeze(i)) for i in range(3)}, 'slam': slam, 'swing_big': lambda: whoosh((('swish_9', 0, 1., 1.), ('swish_7', .06, .9, .8), ('swish_9', .03, 1.9, .5)), .52, .6), 'swing_blade': lambda: whoosh((('swish_9', 0, 1.3, 1.), ('swish_7', .01, 1.9, .6)), 1., .35), 'cut1': lambda: cut(0), 'cut2': lambda: cut(1), 'punch': thump, 'rocket_fire': launch}
if __name__ == '__main__':
    p = argparse.ArgumentParser(); p.add_argument('--out', default=os.path.join(GAME, 'sound', 'monsters', 'minigun_mutant')); p.add_argument('--tts', default=os.path.join(GAME, 'h9tts')); p.add_argument('--keep', default=os.path.join(os.environ.get('TEMP', '.'), 'h9_minigun_mutant_voice')); p.add_argument('--only', default=''); p.add_argument('--fresh', action='store_true'); a = p.parse_args(); os.makedirs(a.out, exist_ok=True); only = [x for x in a.only.split(',') if x]
    for n in [*LINES, *CRIES, *OTHER]:
        if only and n not in only: continue
        y = voice(n, a) if n in LINES else cry(*CRIES[n]) if n in CRIES else OTHER[n](); y = y - y.mean(); e = follow(y, 20); last = np.nonzero(e > .012 * e.max())[0][-1]; y = y[:min(len(y), last + int(.03 * SR))]; k = min(len(y), int(.02 * SR)); y[-k:] *= np.linspace(1, 0, k); y = np.tanh(1.25 * y / np.abs(y).max()) / math.tanh(1.25) * .94
        with wave.open(os.path.join(a.out, n + '.wav'), 'wb') as f: f.setnchannels(1); f.setsampwidth(2); f.setframerate(SR); f.writeframes((y * 32767).astype('<i2').tobytes())
        print(f'{n:13s} {len(y) / SR:5.2f} s  loudness {np.sqrt((y ** 2).mean()):.2f}', flush=True)

"""The sounds of the heavy mutants: H9XASH/ts/sound/monsters/minigun_mutant/*.wav. All of them are put together from free recordings (minigun-mutant-sources, CC0,
see its ORIGIN.txt). The voices are actors' recordings, only cut, played slower and given a little chest and room;
the eight swearing lines (cuss1 to cuss8) are a synthetic voice, as no free recording swears. No sound of another game is used.

  python tools/make-minigun-mutant-sounds.py [--out <folder>] [--only name,name]

22050 Hz, 16 bit, one channel, as the game's other monster sounds. The same every time (fixed seeds).
The lines go out on the voice channel, so the engine opens the jaw (the model's mouth controller) with their loudness."""
import argparse, math, os, wave
import numpy as np
SR = 22050; HERE = os.path.dirname(os.path.abspath(__file__)); GAME = os.path.join(HERE, '..', 'H9XASH', 'ts')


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


def room(x, wet, rng, size=.16):
    n = int(size * SR * 2.2); ir = rng.normal(0, 1, n) * np.exp(-np.arange(n) / (size * SR * .38)); ir[:int(.006 * SR)] = 0; ir = band(ir, 180, 3200); ir /= np.sqrt((ir ** 2).sum()); m = len(x) + n; return fit(x, m) + wet * np.fft.irfft(np.fft.rfft(x, m) * np.fft.rfft(ir, m), m)


def real(files, deep, rest=.22, wet=.08):
    """a real voice, left as it is: the takes one after the other, long rests shortened, played slower and so deeper, a little chest under it and a little
    room round it. Nothing is cut into grains, torn or bent."""
    L = []
    for f in (files if isinstance(files, tuple) else (files,)):
        x = src(f); e = follow(x, 20); on = np.nonzero(e > .03 * e.max())[0]; x = x[max(0, on[0] - 300):on[-1] + 900]; e = follow(x, 20); q = e < .03 * e.max(); keep = np.ones(len(x), bool); i = 0
        while i < len(x): # a rest longer than `rest` loses its middle
            j = i
            while j < len(x) and q[j] == q[i]: j += 1
            if q[i] and j - i > rest * SR: m = int(rest * SR / 2); keep[i + m:j - m] = False
            i = j
        x = x[keep]; k = min(len(x) // 4, 200); x[:k] *= np.linspace(0, 1, k); x[-k:] *= np.linspace(1, 0, k); L.append(speed(x, deep)); L.append(np.zeros(int(.03 * SR)))
    y = np.concatenate(L[:-1]); e = follow(y, 60); y = y / np.maximum(e, .15 * e.max()) ** .3 # the quiet words a little nearer to the loud ones
    y = band(y, 45, 9000) + .5 * band(y, 60, 240); y = room(y / np.abs(y).max(), wet, np.random.default_rng(len(y)), .13); e = follow(y, 20); y = y * .21 / np.sqrt((y[e > .05 * e.max()] ** 2).mean())
    return level(y)


def swear(name, bed, slow=.76, k=0):
    """the swearing lines: a deep synthetic voice (s_cuss*, see ORIGIN.txt), slowed down as it is; under it a recorded growl as loud as the words"""
    one = lambda v: v / (np.sqrt((v ** 2).mean()) + 1e-9); d = speed(src(name), slow); g = speed(src(bed[0]), bed[1]); on = np.nonzero(follow(g, 20) > .1 * np.abs(g).max())[0]; g = g[on[0]:on[-1]]; g = g / (follow(g, 60) + .05)
    g = np.concatenate([g, g[::-1]] * 5)[:len(d)]; y = one(d) + .35 * one(band(g, 90, 1800) * follow(d, 35)); y = band(y, 45, 6500) - .45 * band(y, 45, 330) + 1.4 * band(y, 700, 3600)
    y = room(y / np.abs(y).max(), .08, np.random.default_rng(k), .13); e = follow(y, 20); return level(y * .21 / np.sqrt((y[e > .05 * e.max()] ** 2).mean()))


def level(y, top=.9, ms=6):
    """the loudest moments turned down gently and in time, so nothing is clipped"""
    k = int(SR * ms / 1000); a = np.abs(np.concatenate([np.zeros(k), y, np.zeros(k)])); peak = np.lib.stride_tricks.sliding_window_view(a, 2 * k + 1).max(1); g = np.minimum(1, top / np.maximum(peak, 1e-9)); w = np.hanning(2 * k + 1)
    return y * np.convolve(np.pad(g, k, mode='edge'), w / w.sum(), 'valid')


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
def body_hit(k):
    """a round goes into somebody: short, dull and wet, no ring"""
    return band(np.tanh(1.7 * lay(.26, (0, src('bfh1_hit_08', (.78, .70, .84, .74)[k]), 1.), (.001, src('qubodupImpactMeat0' + str(1 + k % 2), (1.05, .92, 1.18, .98)[k]), 1.), (0, src('stomp_01', (1.15, 1., 1.3, 1.1)[k]), .55))) * np.exp(-np.arange(int(.26 * SR)) / (.075 * SR)), 55, 4200)
def wall_hit(k):
    """a round into stone: one dry crack, then a little of what it breaks off"""
    t = np.arange(int(.38 * SR)); y = lay(.38, (0, src('qubodupImpactStone', (1.1, .95, 1.25, 1.02)[k]), 1.), (0, src('bfh1_hit_07', (1.2, 1.05, 1.35, 1.1)[k]), .6)) * np.exp(-t / (.045 * SR)); return band(np.tanh(1.6 * (y + lay(.38, (.018, src('bfh1_rock_falling_0' + str(1 + k % 2), (1.3, 1.45, 1.15, 1.6)[k]), .38)) * np.exp(-t / (.12 * SR)))), 90, 5200)
def whoosh(names, low, sec): return hall(lay(sec, *[(at, src(n, low * d), a) for n, at, d, a in names]), .1, 81)
def cut(k): return hall(np.tanh(1.7 * lay(.6, (0, src('knifeSlice' + ('2' if k else ''), .74), .8), (.02, src('qubodupImpactMeat0' + str(1 + k), .72), 1.), (.03, src('bfh1_hit_07', .9), .6))), .1, 60 + k)
def thump(): return hall(np.tanh(1.8 * lay(.6, (0, src('bfh1_hit_02', .85), 1.), (.002, src('qubodupImpactMeat02', .82), 1.), (.005, src('bfh1_hit_08', .8), .5))), .1, 66)
def launch(): return np.tanh(1.7 * lay(2.2, (0, deep_(src('shot_far', .62), 160, .8), 1.1), (0, src('launch', .9), 1.1), (.0, src('swish_9', .3), .4)))


O, D = .86, .93 # how much slower the orc's and the demon's voice run
VOICE = { # name: (recordings, how fast they run)
    'sight1': ('v_die_human_scum', O), 'sight2': ('v_nowhere_to_run', D), 'sight3': ('v_smell_flesh', D), 'call1': ('v_leave_no_survivors', O), 'rush1': ('v_keep_charging', O), 'rush2': ('v_not_welcome', D),
    'taunt1': ('v_die', O), 'taunt2': ('v_time_is_up', D), 'taunt3': ('v_mercy_is_for_the_weak', O), 'taunt4': ('v_weapons_are_useless', D), 'taunt5': ('v_kill_them_slowly', D), 'smash1': ('v_be_afraid', D), 'smash2': ('v_silence', D), 'hurt1': ('v_is_that_all_you_have', O),
    'kill1': ('v_i_expected_better', O), 'kill2': ('v_dinnertime', D), 'kill3': ('v_eat_your_soul', D), 'kill4': ('v_feed_you_to_my_pets', D),
    'idle1': ('v_search_everywhere', D), 'idle2': ('v_stay_for_dinner', D), 'idle3': ('v_orc_laugh', O), 'idle4': ('v_leave_no_human_alive', O), 'dodge1': ('v_snigger', D),
    'pain1': ('c_pain_1', .78), 'pain2': ('c_pain_2', .80), 'pain3': ('c_pain_long', .80), 'pain4': ('c_pain_4', .84), 'grunt1': ('c_grunt', .82), 'swing1': ('c_effort', .88),
    'snarl1': ('c_snarl', .92), 'snarl2': ('c_growl', .90), 'bark1': ('c_bark_1', .84), 'bark2': ('c_bark_2', .88), 'bark3': ('c_bark_3', .84), 'roar1': ('c_roar', .92), 'rage1': ('c_rage_1', .86), 'rage2': ('c_rage_2', .92),
    'death1': ('c_death_1', .78), 'death2': ('c_death_2', .80), 'death3': ('c_death_3', .90)}
GROWLS = [('c_growl', .75), ('c_growl_2', .8), ('c_snarl', .72)]
SWEAR = {f'cuss{i + 1}': (f's_cuss{i + 1}', GROWLS[i % 3], .76, i) for i in range(8)}
OTHER = {'gun_fire': lambda: gun('fire'), 'gun_spinup': lambda: gun('spinup'), 'gun_spindown': lambda: gun('spindown'), 'gun_hit': clang, **{f'body{i + 1}': (lambda i=i: body_hit(i)) for i in range(4)}, **{f'wall{i + 1}': (lambda i=i: wall_hit(i)) for i in range(4)}, **{f'gear{i + 1}': (lambda i=i: gear('rattle', i)) for i in range(4)}, 'gear_big1': lambda: gear('big', 0), 'gear_big2': lambda: gear('big', 1), **{f'step{i + 1}': (lambda i=i: gear('step', i)) for i in range(4)}, 'drop': lambda: gear('drop'), 'fall1': lambda: gear('fall', 0), 'fall2': lambda: gear('fall', 1),
         **{f'breath{i + 1}': (lambda i=i: wheeze(i)) for i in range(3)}, 'slam': slam, 'swing_big': lambda: whoosh((('swish_9', 0, 1., 1.), ('swish_7', .06, .9, .8), ('swish_9', .03, 1.9, .5)), .52, .6), 'swing_blade': lambda: whoosh((('swish_9', 0, 1.3, 1.), ('swish_7', .01, 1.9, .6)), 1., .35), 'cut1': lambda: cut(0), 'cut2': lambda: cut(1), 'punch': thump, 'rocket_fire': launch}
if __name__ == '__main__':
    p = argparse.ArgumentParser(); p.add_argument('--out', default=os.path.join(GAME, 'sound', 'monsters', 'minigun_mutant')); p.add_argument('--only', default=''); a = p.parse_args(); os.makedirs(a.out, exist_ok=True); only = [x for x in a.only.split(',') if x]
    for n in [*VOICE, *SWEAR, *OTHER]:
        if only and n not in only: continue
        y = real(*VOICE[n]) if n in VOICE else swear(*SWEAR[n]) if n in SWEAR else OTHER[n](); y = y - y.mean(); e = follow(y, 20); last = np.nonzero(e > .012 * e.max())[0][-1]; y = y[:min(len(y), last + int(.03 * SR))]; k = min(len(y), int(.02 * SR)); y[-k:] *= np.linspace(1, 0, k); y = y / np.abs(y).max(); y = (y if n in VOICE or n in SWEAR else np.tanh(1.25 * y) / math.tanh(1.25)) * .94
        with wave.open(os.path.join(a.out, n + '.wav'), 'wb') as f: f.setnchannels(1); f.setsampwidth(2); f.setframerate(SR); f.writeframes((y * 32767).astype('<i2').tobytes())
        print(f'{n:13s} {len(y) / SR:5.2f} s  loudness {np.sqrt((y ** 2).mean()):.2f}', flush=True)

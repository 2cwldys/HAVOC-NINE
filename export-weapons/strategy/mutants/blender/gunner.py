"""The minigun mutants, sculpted after the owner's picture (a riveted skull, pipes at its right side, a hose in the cheek, gold teeth): their parts, one at a time.
   blender --background --factory-startup --python gunner.py -- look <part> <folder>      pictures of the fine shape
Every part is made about its own joint; its RIGHT side (y < 0) is the left of the picture."""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from gunkit import *


def skull(c, skin='pale', low=0):
    """what the three heads share: a polished iron skull that runs over into the brow, on a short thick neck; low: how far the jaw hangs"""
    e, k, l = c.ell, c.cap, c.path; H = 'head'
    e((-.4, 0, 5.7), (5.6, 4.6, 4.9), H, 'steel', 1.2); e((2.0, 0, 5.4), (3.5, 3.8, 3.7), H, 'steel', 1.6); e((-3.3, 0, 3.4), (3.1, 3.7, 3.8), H, 'steel', 1.5)
    e((1.7, 0, 1.0), (3.1, 2.8, 4.0), H, skin, 1.0); k((-2.4, 0, -10), (-1.8, 0, 0), 4.0, 2.9, 'neck', skin, 1.2); c.patch((-1.6, 0, -6.5), (7, 7, 4.2), 'flesh', .8)
    for f in (1, -1): k((-5.4, 2.6 * f, -9), (-3, 3.0 * f, 1.5), 1.7, 1.0, 'neck', skin, 1.0); k((.6, 1.6 * f, -6.5), (-1.4, 3.3 * f, .2), 1.1, .8, 'neck', skin, .8)
    # the brow: a ledge far over the eyes, its inner ends pressed down onto the nose
    for f in (1, -1): l([(5.05, .25 * f, 2.7), (5.75, 1.1 * f, 3.05), (5.5, 2.2 * f, 3.65), (4.2, 3.35 * f, 4.1), (2.2, 3.9 * f, 4.0)], [.42, .55, .58, .52, .45], H, skin, 1.1)
    e((4.2, 0, 4.5), (1.75, 2.9, 1.7), H, 'steel', 1.3)
    # cheekbones, high and wide; the cheeks under them fallen in to the teeth
    for f in (1, -1): l([(4.3, 1.75 * f, .75), (3.75, 2.75 * f, 1.15), (2.0, 3.75 * f, 1.95), (-.6, 4.1 * f, 2.4)], [.62, .8, .7, .45], H, skin, .6); e((2.7, 3.25 * f, -1.3), (2.1, 1.25, 2.1), H, skin, .8, op=-1)


def eyes(c, skin='pale', only=(1, -1)):
    """black slits: a deep hole under the ledge, nothing in it but a wet glint, and three folds of skin under it"""
    H = 'head'
    for f in only: c.ell((4.3, 1.68 * f, 2.1), (2.3, 1.3, .66), H, 'void', .22, (f * 17, 0, 0), -1)
    for f in only:
        c.ell((3.0, 1.66 * f, 2.1), (.95, 1.0, .8), H, 'wet', .02); c.patch((3.5, 1.68 * f, 2.05), (1.35, 1.5, .85), 'void', 4); c.shade((4.6, 1.5 * f, 2.25), (1.7, 1.7, 1.0), .8); c.shade((5.0, .7 * f, 2.3), (1.0, .8, 1.1), .6)
        for i, (z, x, q) in enumerate(((1.32, 4.78, .24), (.98, 4.92, .22), (.52, 4.8, .26))): c.put(c.line([(x + .1, .72 * f, z - .12 + .05 * i), (x + .05, 1.6 * f, z - .1), (x - .75, 2.75 * f, z + .5 - .06 * i), (x - 1.7, 3.4 * f, z + 1.0 - .2 * i)], q, skin if i < 2 else 'raw', .02, .2)); c.put(c.line([(x + .1, .9 * f, z - .36), (x, 1.7 * f, z - .36), (x - .8, 2.8 * f, z + .22)], .1, 'dark', -.02, .1, -1))
        for i in range(4): c.put(c.line([(3.6, 2.95 * f, 2.35 - .22 * i), (2.7, 3.5 * f, 2.75 - .6 * i), (1.9, 3.8 * f, 3.0 - .8 * i)], .09, 'dark', -.02, .14, -1))
        # the brow is crusted over, bristles in it
        c.patch((6.0, 1.2 * f, 3.35), (1.2, 1.2, .42), 'crust', 1.6); c.patch((5.2, 2.5 * f, 3.95), (1.3, 1.0, .34), 'crust', 1.4)
        for i in range(70): t = c.rng.random() ** 1.2; p = V(6.1 - 1.4 * t * t, (.4 + 2.7 * t) * f, 3.2 + .95 * t + c.rng.normal(0, .24)); p = c.onto(p, .05)[0]; n = c.grad(p)[0]; q = p + n * c.rng.uniform(.04, .13) + V(.02, .22 * f, c.rng.uniform(-.12, .22)) * c.rng.uniform(.5, 1.3); c.horn([p, (p + q) / 2 + n * .05, q], [.07, .05, .02], H, 'black' if c.rng.random() < .75 else 'crust', 4); c.hard[-1] = (*c.hard[-1][:3], 'fine')
    for f in (1, -1): c.put(c.line([(5.5, .28 * f, 2.9), (5.65, .3 * f, 4.4)], .15, 'dark', -.04, .2, -1))


def nose(c, skin='pale'):
    """long and broad, lit along its ridge, its tip raw"""
    c.path([(5.05, 0, 2.7), (5.6, .02, 1.8), (6.15, .04, .75), (6.25, .04, .2)], [.5, .5, .58, .64], 'head', skin, .45); c.patch((6.9, -.3, .1), (.7, .6, .5), 'raw', .7)
    for f in (1, -1): c.ell((5.6, .72 * f, .05), (.62, .42, .44), 'head', skin, .28); c.ell((5.9, .38 * f, -.3), (.46, .24, .3), 'head', 'void', .1, op=-1); c.put(c.line([(5.5, .62 * f, 2.2), (5.6, .75 * f, 1.2), (5.5, 1.0 * f, .4)], .12, 'dark', -.02, .2, -1))


def mouth(c, skin='pale', gold=True, low=.55):
    """a black hole. Above it gold clumps, no two alike, in a thin torn lip; far under them a short row of small ones, and a lip like cracked clay"""
    H, J, R = 'head', 'jaw', c.rng; m = 'gold' if gold else 'bone'
    c.ell((2.4, 0, -.9), (3.0, 2.3, 1.1), H, skin, .7); c.path([(1.4, 2.6, -2.0), (4.0, 1.8, -1.25), (5.35, 0, -.6), (4.0, -1.8, -1.25), (1.4, -2.6, -2.0)], [.42, .42, .5, .42, .42], H, skin, .4)
    for f in (1, -1): c.path([(-1.2, 3.3 * f, .2), (-.6, 3.1 * f, -2.8), (2.4, 2.0 * f, -4.7 - low), (4.0, .7 * f, -5.1 - low)], [.65, .75, .8, .8], J, skin, .6)
    c.ell((3.3, 0, -4.7 - low), (1.6, 1.4, .9), J, 'grey', .6); c.ell((4.45, 0, -5.2 - low), (.75, .9, .75), J, 'grey', .4); c.ell((1.2, 0, -4.7 - low), (2.4, 1.8, .7), J, skin, .6)
    c.path([(1.4, 2.1, -4.5 - low), (3.6, 1.45, -4.0 - low), (4.7, 0, -3.55 - low), (3.6, -1.45, -4.0 - low), (1.4, -2.1, -4.5 - low)], [.42, .5, .62, .5, .42], J, 'grey', .35)
    c.ell((3.4, 0, -2.25 - low * .5), (3.0, 2.0, 1.5 + low * .5), H, 'void', .2, op=-1); c.ell((1.0, 0, -2.4 - low * .5), (1.5, 1.6, 1.5), H, 'void', .2)
    c.patch((3.2, 0, -2.4 - low * .5), (2.05, 1.95, 1.45 + low * .4), 'void', 4); c.shade((4.4, 0, -2.6 - low * .5), (1.6, 2.6, 1.3), .55); c.shade((3.6, 2.0, -2.2), (1.4, 1.0, 1.6), .6); c.shade((3.6, -2.0, -2.2), (1.4, 1.0, 1.6), .5)
    for i, y in enumerate((-1.95, -1.38, -.72, 0.0, .66, 1.24, 1.8)):
        x = 2.9 + 2.15 * math.sqrt(max(0, 1 - (y / 2.35) ** 2)); w = (.24, .31, .35, .38, .31, .34, .23)[i]; L = (.9, 1.25, 1.1, 1.4, 1.05, 1.3, .85)[i]; a = y * .42; d = V(math.cos(a), math.sin(a), 0); p = V(x, y, -.85 - .13 * y * y)
        c.horn([p, p + d * .16 - V(0, 0, L * .35), p + d * .1 - V(0, .03 * R.normal(), L * .75), p - d * .05 - V(0, 0, L)], [w * .85, w * 1.12, w, w * .5], H, m if i != 1 else 'bone', 6, (tuple(d), .7))
        for q in range(4): t = R.uniform(.15, .75); o = p + d * w * .62 - V(0, R.uniform(-.7, .7) * w, L * t); s_ = R.uniform(.09, .16); c.horn([o - d * s_, o + d * s_], [s_ * 1.2, s_ * .7], H, m, 5); c.hard[-1] = (*c.hard[-1][:3], 'fine')
    for i in range(6): y = (i - 2.5) * .43; x = 2.75 + 1.75 * math.sqrt(1 - (y / 1.9) ** 2); L = R.uniform(.7, 1.05); p = V(x, y, -3.7 - low - .16 * y * y); c.horn([p, p + V(.06, 0, L * .6), p + V(-.03, 0, L)], [.2, .2, .1], J, m if R.random() < .6 else 'bone', 5, ((1, 0, 0), .7))
    for i in range(13): y = R.uniform(-1.6, 1.6); c.put(c.line([(5.2, y, -3.5 - low), (4.9, y * 1.05, -4.4 - low), (4.6, y * .9, -5.2 - low)], .09, 'void', -.02, .1, -1))
    c.put(c.line([(5.4, -.9, -.75), (5.7, 0, -.62), (5.4, .9, -.75)], .22, skin, .04, .15))


def furrows(c, side=0):
    """the face's folds: raw ones that run from the nose down over the cheek; the lines of the forehead are cut into the iron"""
    p = c.put
    for f in (1, -1):
        p(c.line([(5.7, .95 * f, .3), (5.1, 1.55 * f, -.5), (4.4, 2.1 * f, -1.5), (3.6, 2.3 * f, -2.6)], .3, 'dark', -.06, .3, -1))
        for i, (m, q) in enumerate((('pale', .3), ('raw', .36), ('pale', .28), ('raw', .3))): x, y, z = 5.15 - .42 * i, (1.35 + .5 * i) * f, .55 - .02 * i; p(c.line([(x, y, z), (x - .45, y + .5 * f, z - .8), (x - 1.1, y + .62 * f, z - 1.75)], q, m, .02, .22)); p(c.line([(x - .1, y + .3 * f, z + .05), (x - .6, y + .8 * f, z - .75), (x - 1.2, y + .85 * f, z - 1.6)], .1, 'torn' if i % 2 else 'dark', -.02, .1, -1))
        for i in range(5): z = -.6 - .75 * i; p(c.line([(1.9, 3.2 * f, z), (.4, 3.7 * f, z - .3), (-.9, 3.6 * f, z - .1)], .3, 'raw' if i % 2 else 'pale', .02, .25)); p(c.line([(1.8, 3.2 * f, z - .38), (.3, 3.7 * f, z - .68)], .08, 'dark', -.02, .1, -1))
    for z, a, b in ((5.35, .5, 3.3), (5.85, .1, 3.6), (6.5, .0, 3.7), (7.15, .3, 3.0), (7.9, .8, 2.2)): p(c.line([(5.6, a, z), (5.0, (a + b) / 2, z + .12), (4.0, b, z - .05)], .085, 'void', -.02, .1, -1))
    p(c.line([(4.5, -.35, 8.3), (5.2, .0, 7.0), (5.5, .5, 5.6), (5.75, .85, 4.5)], .1, 'void', -.03, .1, -1), c.line([(5.0, -.35, 7.4), (5.35, -.3, 6.2)], .06, 'void', -.02, .1, -1))
    for i in range(6): z = 7.5 - .32 * i; p(c.line([(5.0, -.62 + .05 * i, z), (5.2, .1 + .05 * i, z - .22)], .055, 'void', -.01, .08, -1))


def on_skull(c, x0, x1, z0, z1, f, off, n=12):
    """a sheet that lies on the side of the head like skin: fn(u, v) for slab; x0, x1 may be functions of v"""
    X = lambda q, v: q(v) if callable(q) else q
    T = np.array([[V(X(x0, j / n) + (X(x1, j / n) - X(x0, j / n)) * i / n, 0, z0 + (z1 - z0) * j / n) for j in range(n + 1)] for i in range(n + 1)]); P = T.reshape(-1, 3); C = V(-.6, 0, 3.4); D = P - C; D[:, 1] = f * np.sqrt(np.maximum(.5, 30 - (D[:, 0] ** 2 + D[:, 2] ** 2))); P = c.onto(C + D, -off, 8).reshape(n + 1, n + 1, 3)
    def fn(u, v):
        u = u if f < 0 else 1 - u; a, b = min(max(u, 0), 1) * n, min(max(v, 0), 1) * n; i, j = min(int(a), n - 1), min(int(b), n - 1); a -= i; b -= j; return (P[i, j] * (1 - a) + P[i + 1, j] * a) * (1 - b) + (P[i, j + 1] * (1 - a) + P[i + 1, j + 1] * a) * b
    return fn


def pipes(c):
    """what was put into the right side of its head: plates that lie in the skin and follow the skull, tubes that go into the flesh, the skin round them swollen and black-veined"""
    H, R = 'head', c.rng; fr = lambda v: (.6 + 1.9 * math.sin(3.0 * v + .1), )[0]
    A = on_skull(c, -4.7, fr, -2.2, 8.6, -1, .18); rim = [A(1.04, v) for v in np.linspace(0, 1, 9)]
    c.put(c.line([p + V(.05, 0, 0) for p in rim[1:]], .42, 'steel', .12, .6), c.line([p - V(.15, 0, 0) for p in rim[1:]], .17, 'raw', .05, .2))
    for i in range(15): p = rim[i % 9]; c.put(c.vein(p + V(.4, 0, 0), (1, .2, R.uniform(-.7, .7)), R.uniform(1.5, 3.6), R.uniform(.07, .12), .5, .25, 'dark'))
    n = lambda p: c.grad(p)[0]
    c.slab(A, 5, 6, .5, H, 'black', None, .05, .12, 5)
    c.slab(on_skull(c, -4.2, lambda v: -.6 + .8 * v, 3.2, 8.0, -1, .75), 3, 3, .5, H, 'iron', 'black', .09, .1, 6); c.slab(on_skull(c, -3.6, lambda v: .4 - .5 * v, -1.6, 2.6, -1, .7), 3, 3, .5, H, 'black', 'iron', .1, .1, 7)
    c.slab(on_skull(c, .1, lambda v: 1.5 + .6 * math.sin(3.1 * v), -.6, 7.2, -1, .6), 2, 4, .4, H, 'iron', 'black', .12, .06, 8)
    def spot(x, z, off=0.): p = c.onto(V(x, -4.6, z), 0, 8)[0]; q = n(p); return p + q * off, q
    # the upright cylinder, a thin bright rod beside it, their brass foot; all of it hugging the temple
    a, _ = spot(1.0, -1.4, .95); b, _ = spot(1.1, 7.9, .95); m_, _ = spot(1.2, 3.2, 1.15)
    c.turned(a, m_, [(0, .5), (.08, .72), (.2, .72), (.22, .55), (.9, .55), (.92, .74), (1, .74)], H, 'black', 8); c.turned(m_, b, [(0, .74), (.06, .5), (.5, .5), (.52, .66), (.62, .66), (.64, .46), (.92, .46), (.94, .6), (1, .35)], H, 'black', 8)
    a2, _ = spot(1.95, -.6, .5); b2, _ = spot(2.0, 6.6, .55); c.turned(a2, b2, [(0, .2), (.06, .2), (.07, .3), (.14, .3), (.15, .15), (.86, .15), (.87, .3), (.95, .3), (1, .2)], H, 'steel', 5)
    # two barrels that look out of it, a lens deep in each
    for (x, z), rr, L, mt in (((-1.1, 1.7), 1.12, 1.9, 'brass'), ((-1.4, 4.7), 1.05, 1.5, 'black')):
        p, q = spot(x, z, .3); d = nrm(q + V(.75, 0, -.05)); e_ = p + d * L; c.turned(p, e_, [(0, rr * .95), (.4, rr * .95), (.44, rr * .8), (.66, rr * .8), (.7, rr * 1.12), (.94, rr * 1.12), (1, rr)], H, 'black' if mt == 'black' else 'iron', 10, rr * .74); c.turned(e_ - d * .28, e_ + d * .08, [(0, rr * 1.14), (.5, rr * 1.16), (1, rr * .98)], H, mt, 10, rr * .76); c.turned(p + d * L * .5, p + d * (L * .62), [(0, rr * .72), (1, rr * .6)], H, 'wet', 7)
    # knobs, nuts and caps, pressed together
    for x, z, rr, mt in ((-.4, 6.6, .72, 'black'), (-2.6, 6.6, .85, 'black'), (-1.6, 7.7, .75, 'iron'), (-3.4, 4.9, .85, 'black'), (-3.0, 2.8, .7, 'iron'), (-3.4, .9, .8, 'black'), (-2.4, -.9, .75, 'black'), (.0, 8.4, .62, 'black'), (-.2, 3.2, .5, 'iron'), (-2.2, 3.4, .4, 'steel'), (-.4, .1, .45, 'black')):
        p, q = spot(x, z, .55); c.turned(p, p + q * rr * 1.15, [(0, rr), (.3, rr), (.34, rr * .7), (.6, rr * .7), (.64, rr * .92), (.94, rr * .86), (1, rr * .5)], H, mt, 7)
    # claws that hold the brow
    for z, tz, tx in ((6.5, 6.25, 4.5), (4.9, 4.95, 5.0)):
        p, q = spot(1.6, z, .75); t = c.onto(V(tx, -1.9, tz), .1)[0]; mid = c.onto((p + t) / 2 + V(0, -.6, 0), -.38)[0]; c.hose([p, mid, t + c.grad(t)[0] * .22], .27, H, 'black', .12, .5, 6); c.turned(mid, mid + nrm(t - mid) * 1.0, [(0, .3), (.1, .4), (.8, .36), (1, .22)], H, 'steel', 6)
        for o in (-.22, .05, .3): e_ = c.onto(t + V(.5, .75, o * 1.5))[0]; c.horn([t + c.grad(t)[0] * .2, (t + e_) / 2 + c.grad(t)[0] * .22, e_], [.13, .11, .03], H, 'steel', 4); c.hard[-1] = (*c.hard[-1][:3], 'fine')
    # tubes: out of one plate, into the next, into the neck; the fine copper one goes into the cheek
    def loop(p0, p1, out, rr, mt, rib=0., via=0.): a, qa = spot(*p0, .5); b, qb = spot(*p1, .1); mi = (a + b) / 2 + nrm(qa + qb) * out + V(via, 0, 0); c.hose([a, a + qa * out * .7, mi, b + qb * out * .5, b - qb * .3], rr, H, mt, rib, .4, 6)
    loop((-2.6, 6.6), (-3.4, .9), 1.5, .36, 'black', .14, -.4); loop((-1.6, 7.7), (-3.6, 3.0), 1.7, .26, 'rubber', 0, -.8); loop((-3.4, 4.9), (-2.4, -.9), 1.2, .3, 'black', .16, -.5); loop((.0, 8.4), (-2.4, 6.0), 1.0, .24, 'rubber'); loop((-.4, 6.6), (.4, 3.4), .7, .16, 'steel'); loop((-2.2, 3.4), (-.4, .1), .9, .14, 'raw')
    p, q = spot(1.0, -1.5, .95); c.turned(p + V(.05, -.05, -.9), p + V(0, 0, .25), [(0, .74), (.4, .78), (.45, .62), (.8, .62), (.85, .76), (1, .7)], H, 'brass', 8)
    e_ = c.onto(V(3.2, -2.3, -2.2), .2)[0]; c.hose([p + V(0, 0, -.8), p + V(.25, -.15, -1.9), p + V(1.4, -.1, -2.5), e_ + V(-.1, -1.0, -.7), e_ + V(.25, .1, 0)], .42, H, 'brass', .32, .26, 7); c.put(c.line([e_ + V(.0, -.4, .6), e_ + V(.6, -.1, .1), e_ + V(.2, -.2, -.7)], .22, 'scar', .05, .2))
    w = [spot(2.2, 3.2, .3)[0], c.onto(V(3.9, -3.2, 1.0), -.12)[0], c.onto(V(4.6, -2.3, -.6), -.1)[0], c.onto(V(4.9, -1.7, -1.0), .05)[0]]; c.hose(w, .085, H, 'steel', 0, 1, 4)
    c.shade((-1.0, -5, 2.5), (4.2, 1.6, 6.0), .25)


def cables(c):
    """thin loose ones at the other side"""
    H = 'head'; c.slab(on_skull(c, -3.8, lambda v: .2 + 1.4 * math.sin(3 * v), .2, 7.8, 1, .3), 3, 4, .5, H, 'black', 'iron', .08, .08, 9)
    for p, r in (((-.6, 4.8, 7.4), .8), ((-2.0, 4.9, 5.4), .95), ((.3, 5.0, 5.2), .75), ((-1.0, 5.0, 3.0), 1.0), ((-2.7, 4.6, 7.0), .7)): q = V(*p); d = V(.1, 1, .05); c.turned(q - d * r * .6, q + d * r * .7, [(0, r), (.4, r), (.45, r * .7), (.9, r * .7), (1, r * .5)], H, 'black', 7)
    c.hose([(-1.0, 5.4, 3.0), (.2, 7.0, 1.6), (.4, 6.6, -2.4), (-1.6, 5.4, -4.4)], .42, H, 'rubber', 0, 1, 6); c.hose([(-2.0, 5.5, 5.2), (-1.4, 7.4, 3.2), (-1.2, 7.6, -.6), (-2.4, 6.2, -4.0)], .3, H, 'rubber', .1, .4, 5); c.hose([(.3, 5.5, 5.2), (1.6, 6.2, 3.8), (1.9, 5.4, .8), (.4, 4.3, -1.4)], .2, H, 'dark', 0, 1, 4)


def head4():
    """the picture's own"""
    c = Part('head4', 5); skull(c); nose(c); mouth(c); furrows(c); eyes(c)
    c.patch((4.4, -2.6, .3), (1.2, 1.1, 1.3), 'raw', 1.6); c.patch((3.2, 3.0, 4.0), (1.6, 1.2, 1.2), 'worn', 1.3); c.patch((3.5, -3.2, 3.6), (1.0, .8, 1.0), 'brass', .9); c.patch((-1.6, .6, 10), (2.6, 2.4, 1.4), 'worn', .9); c.patch((3.2, 3.0, 8.4), (1.6, 1.4, 1.4), 'iron', 1.0)
    for i in range(5): c.put(c.line([(4.6 - c.rng.uniform(0, 3), c.rng.uniform(-3, 3), 9.6), (4.6 - c.rng.uniform(0, 3), c.rng.uniform(-3, 3), 9.0)], .05, 'dark', -.01, .08, -1))
    p = c.onto(V(3.3, -1.7, 9.4))[0]; n = c.grad(p)[0]; c.turned(p - n * .1, p + n * .16, [(0, .74), (.6, .74), (1, .6)], 'head', 'black', 8); c.rivet(p + n * .1, n, .42, 'head', 'steel', True)
    for q in ((-.6, 2.9, 9.6), (-3.0, .2, 10.2)): p = c.onto(V(*q))[0]; c.rivet(p, c.grad(p)[0], .26, 'head', 'black')
    c.seam([(1.0, 3.7, .2), (2.6, 3.0, -1.2), (3.2, 2.2, -3.0)], .45, .55, .08, .14)
    c.shade((3.0, 4.4, 2.6), (6.0, 2.7, 6.5), .6); c.shade((3.4, 0, -6.4), (3.4, 3.4, 1.8), .5); pipes(c); cables(c); return c


def a_skull(c, skin='pale'):
    """what the first three heads share: a heavy skull bent forward over a short thick neck"""
    e, k, l = c.ell, c.cap, c.path; H = 'head'
    e((-.3, 0, 5.6), (5.5, 4.5, 4.7), H, 'steel', 1.2); e((2.2, 0, 5.0), (3.2, 3.7, 3.7), H, 'steel', 1.5); e((-3.2, 0, 3.4), (3.1, 3.7, 3.8), H, 'steel', 1.5)
    e((1.9, 0, 1.4), (3.1, 2.95, 3.8), H, skin, 1.0)                                                             # the middle of the face
    k((-2.4, 0, -10), (-1.6, 0, 0), 4.0, 3.0, 'neck', skin, 1.2); c.patch((-1.6, 0, -6.5), (7, 7, 4.2), 'flesh', .8)
    for f in (1, -1): k((-5.4, 2.6 * f, -9), (-3, 3.2 * f, 1.5), 1.7, 1.1, 'neck', skin, 1.2); k((.8, 1.6 * f, -6.5), (-1.4, 3.5 * f, .2), 1.2, .9, 'neck', skin, .9)
    # brow: a heavy ledge, drawn together over the nose
    for f in (1, -1): l([(4.85, .35 * f, 3.3), (5.35, 1.4 * f, 3.72), (4.7, 2.8 * f, 4.6), (2.9, 3.7 * f, 4.4)], [.66, .92, .8, .55], H, skin, .55); k((4.95, .55 * f, 3.3), (5.0, .5 * f, 4.7), .42, .3, H, skin, .4)
    # cheekbones, the flesh under them fallen in
    for f in (1, -1): l([(4.0, 1.9 * f, 1.35), (3.3, 3.1 * f, 1.7), (1.4, 3.95 * f, 2.3), (-.8, 4.2 * f, 2.5)], [.75, .85, .65, .45], H, skin, .7); e((2.6, 3.3 * f, -.5), (2.0, 1.05, 2.0), H, skin, .8, op=-1)
    # eyes: black, a wet glint far in
    for f in (1, -1): e((4.7, 1.62 * f, 2.55), (2.0, 1.15, .84), H, 'void', .3, (f * -16, 0, 0), -1)
    for f in (1, -1): e((3.3, 1.6 * f, 2.5), (.9, .92, .86), H, 'wet', .02); l([(4.05, .72 * f, 2.05), (4.5, 1.6 * f, 1.72), (3.9, 2.6 * f, 2.2)], [.14, .2, .14], H, skin, .2); c.patch((3.7, 1.62 * f, 2.55), (1.2, 1.35, 1.0), 'void', 4); c.shade((4.7, 1.5 * f, 2.6), (1.5, 1.7, 1.1), .75)


def a_nose(c, skin='pale'):
    c.path([(4.7, 0, 3.6), (5.5, .02, 2.3), (6.35, .05, .85)], [.5, .5, .72], 'head', skin, .5)
    for f in (1, -1): c.ell((5.65, .68 * f, .62), (.62, .42, .46), 'head', skin, .3); c.ell((6.05, .42 * f, .28), (.42, .22, .26), 'head', 'dark', .12, op=-1)


def a_mouth(c, skin='pale', gold=True, gap=1.0):
    """bared teeth, the lips torn back; the lower jaw is a bone of its own"""
    H, J = 'head', 'jaw'
    c.ell((2.2, 0, -.55), (3.0, 2.5, 1.2), H, skin, .8); c.path([(1.0, 3.0, -.4), (4.0, 1.9, -.35), (5.05, 0, -.1), (4.0, -1.9, -.35), (1.0, -3.0, -.4)], [.5, .55, .62, .55, .5], H, skin, .5)
    for f in (1, -1): c.path([(-1.2, 3.5 * f, .6), (-.6, 3.35 * f, -2.0), (2.6, 2.2 * f, -3.6), (4.2, .7 * f, -3.9)], [.7, .8, .8, .85], J, skin, .6)
    c.ell((3.3, 0, -3.6), (1.7, 1.45, .95), J, skin, .6); c.ell((4.5, 0, -4.1), (.8, .95, .7), J, skin, .4); c.ell((1.4, 0, -3.8), (2.4, 1.9, .7), J, skin, .6)
    c.path([(1.2, 2.75, -2.6), (3.9, 1.7, -2.75), (4.75, 0, -2.75), (3.9, -1.7, -2.75), (1.2, -2.75, -2.6)], [.4, .42, .46, .42, .4], J, skin, .4)
    c.ell((3.2, 0, -1.55), (2.6, 2.15, .95 * gap), H, 'torn', .3, op=-1); c.ell((1.5, 0, -1.6), (1.6, 1.7, .9), H, 'void', .3); c.patch((3.0, 0, -1.6), (2.0, 2.0, .8), 'void', 3); c.shade((4.2, 0, -1.7), (1.7, 2.8, 1.1), .45); c.shade((3.2, 2.6, -1.4), (1.4, 1.0, 1.6), .5); c.shade((3.2, -2.6, -1.4), (1.4, 1.0, 1.6), .5)
    m = 'gold' if gold else 'bone'
    for i in range(8): # upper teeth, long, none like the next
        a = (i - 3.5) * .27; y = 1.95 * math.sin(a * 1.15); x = 2.75 + 1.98 * math.cos(a * 1.15); L = c.rng.uniform(.95, 1.3) * (1.12 if i in (1, 6) else 1); w = .27
        c.horn([(x - .1, y, -.45), (x + .06, y, -.45 - L * .6), (x - .04, y * .98, -.45 - L)], [w, w * 1.05, w * .62], H, m if c.rng.random() < .85 else 'bone', 5, ((math.cos(a), math.sin(a), 0), .62))
    for i in range(8):
        a = (i - 3.5) * .25; y = 1.75 * math.sin(a * 1.15); x = 2.65 + 1.9 * math.cos(a * 1.15); L = c.rng.uniform(.7, 1.0); w = .24
        c.horn([(x - .1, y, -2.75), (x + .05, y, -2.75 + L * .6), (x - .05, y, -2.75 + L)], [w, w, w * .6], J, m if c.rng.random() < .7 else 'bone', 5, ((math.cos(a), math.sin(a), 0), .62))


def a_furrows(c):
    """the wrinkles of a face that has frowned for a hundred years"""
    p = c.put
    for i, z in enumerate((5.5, 6.15, 6.85, 7.6)): p(c.line([(5, -2.0 + .2 * i, z - .2), (5.5, -.7, z + .06), (5.5, .8, z), (4.9, 2.2 - .25 * i, z - .25)], .13, 'steel', -.05, .22, -1))
    for f in (1, -1):
        p(c.line([(5.6, .85 * f, 1.0), (4.9, 1.7 * f, .1), (4.3, 2.3 * f, -1.0)], .2, 'pale', -.08, .3, -1)); p(c.line([(5.3, 1.1 * f, 1.3), (4.6, 2.2 * f, .4), (3.8, 2.75 * f, -.7)], .3, 'pale', .1, .35))
        p(c.line([(4.6, 1.2 * f, 1.5), (4.1, 2.4 * f, 1.35), (3.2, 3.2 * f, 1.9)], .13, 'pale', -.04, .2, -1)); p(c.line([(4.5, 1.1 * f, 1.0), (3.9, 2.5 * f, .8)], .1, 'pale', -.03, .2, -1))
        for i in range(3): p(c.line([(3.7, 2.9 * f, 2.7 - .35 * i), (2.6, 3.7 * f, 2.6 - .75 * i)], .09, 'pale', -.03, .15, -1))
        p(c.line([(5.4, .25 * f, 3.5), (5.35, .3 * f, 4.8)], .14, 'pale', -.05, .2, -1))


def a_pipes(c):
    """the works at the right side of its head, as in the picture"""
    H = 'head'
    c.slab(lambda u, v: (lambda a, z: V(-.8 + 3.6 * math.cos(a), -4.75 - .25 * math.sin(3.1 * v), z))(2.4 - 1.9 * u, -.6 + 7.6 * v), 3, 3, .5, H, 'iron', 'edge', .1, .06)
    c.turned((1.7, -5.1, -1.6), (1.9, -5.2, 8.2), [(0, .62), (.06, .85), (.12, .85), (.13, .6), (.45, .6), (.46, .82), (.54, .82), (.55, .55), (.88, .55), (.9, .78), (.97, .78), (1, .4)], H, 'edge', 8)
    c.turned((2.7, -4.75, -1.0), (2.75, -4.8, 6.4), [(0, .3), (.1, .3), (.11, .42), (.17, .42), (.18, .28), (.9, .28), (.91, .4), (1, .4)], H, 'steel', 6)
    c.turned((-.4, -5.0, 2.0), (2.7, -7.6, 1.5), [(0, 1.25), (.3, 1.25), (.32, 1.05), (.62, 1.05), (.64, 1.42), (.94, 1.42), (1, 1.28)], H, 'brass', 10, .92); c.turned((1.2, -6.35, 1.73), (1.7, -6.75, 1.66), [(0, .9), (1, .9)], H, 'dark', 8)
    c.turned((-1.2, -4.9, 4.9), (1.0, -7.0, 4.8), [(0, 1.0), (.55, 1.0), (.57, 1.2), (.92, 1.2), (1, 1.05)], H, 'iron', 9, .75)
    for z, y, a in ((7.3, -.4, 8), (6.2, -.7, -4)): # two clamps that bite into the brow
        c.turned((1.8, -5.2, z), (4.55, -2.7, z - .5), [(0, .42), (.5, .36), (.52, .5), (.62, .5), (.64, .3), (1, .24)], H, 'steel', 6); c.box((4.55, -2.55, z - .55), (1.1, .5, .42), H, 'steel', (0, 0, 42 + a))
    for p, r in (((-1.6, -4.9, 7.6), 1.15), ((.2, -4.6, 8.9), .95), ((-2.9, -4.6, 6.2), 1.05), ((-3.4, -4.3, 4.2), 1.1), ((-2.2, -5.3, 3.2), .9), ((-2.7, -4.8, 1.8), 1.0)): # the cluster of knobs behind
        d = nrm(V(p[0] * .25 - .2, p[1], (p[2] - 5) * .5)); q = V(*p); c.turned(q - d * r * .8, q + d * r * .8, [(0, r * .9), (.35, r), (.4, r * .78), (.62, r * .78), (.66, r * .95), (.95, r * .8), (1, r * .5)], H, 'iron' if r > 1 else 'edge', 7)
    c.hose([(1.7, -5.1, -1.5), (2.1, -5.4, -3.0), (3.6, -4.9, -3.1), (4.3, -3.5, -2.2), (3.6, -2.55, -1.5)], .55, H, 'brass', .28, .42, 7)       # the ribbed one that goes into the cheek
    c.hose([(-1.6, -5.5, 7.6), (-.6, -6.7, 6.6), (-1.3, -6.9, 3.6), (-1.8, -6.0, 1.0), (-1.2, -5.3, -1.6)], .42, H, 'rubber', 0, 1, 6); c.hose([(-2.9, -5.2, 6.4), (-3.4, -6.5, 4.6), (-3.2, -6.2, 1.4), (-2.6, -5.0, -1.4)], .5, H, 'iron', .12, .5, 6)
    c.hose([(2.6, -4.9, 3.0), (4.2, -4.1, 1.4), (4.75, -2.8, -.3), (4.7, -2.0, -1.0)], .13, H, 'dark', 0, 1, 4)            # the wire across its cheek
    c.turned((1.75, -5.15, -2.4), (1.75, -5.15, -1.2), [(0, .95), (.4, .95), (.45, .75), (1, .75)], H, 'brass', 8)


def a_cables(c):
    """thin loose ones at the other side"""
    H = 'head'; c.slab(lambda u, v: (lambda a, z: V(-1.4 + 3.0 * math.cos(a), 4.7 + .2 * math.sin(3.1 * v), z))(.7 + 1.8 * u, 1.0 + 6.4 * v), 2, 3, .4, H, 'iron', 'edge', .1, .05)
    for p, r in (((-.6, 4.8, 7.4), .8), ((-2.0, 4.9, 5.4), .95), ((.3, 5.0, 5.2), .75), ((-1.0, 5.0, 3.0), 1.0), ((-2.7, 4.6, 7.0), .7)): q = V(*p); d = V(.1, 1, .05); c.turned(q - d * r * .6, q + d * r * .7, [(0, r), (.4, r), (.45, r * .7), (.9, r * .7), (1, r * .5)], H, 'iron', 7)
    c.hose([(-1.0, 5.4, 3.0), (.2, 7.0, 1.6), (.4, 6.6, -2.4), (-1.6, 5.4, -4.4)], .42, H, 'rubber', 0, 1, 6); c.hose([(-2.0, 5.5, 5.2), (-1.4, 7.4, 3.2), (-1.2, 7.6, -.6), (-2.4, 6.2, -4.0)], .3, H, 'rubber', .1, .4, 5); c.hose([(.3, 5.5, 5.2), (1.6, 6.2, 3.8), (1.9, 5.4, .8), (.4, 4.3, -1.4)], .2, H, 'dark', 0, 1, 4)


def head1():
    """sewn across the brow, the works in a frame at its side"""
    c = Part('head1', 5); a_skull(c); a_nose(c); a_mouth(c); a_furrows(c)
    # where the metal of the skull ends: a lip, half grown over
    rim = [(-5.0, -2.6, 3.0), (-1.5, -4.6, 4.1), (2.2, -3.9, 5.0), (4.6, -2.0, 5.35), (5.3, -.2, 5.1), (4.7, 2.0, 5.4), (2.4, 3.9, 5.0), (-1.5, 4.7, 4.2), (-5.0, 2.6, 3.0)]
    c.put(c.line(rim, .17, 'torn', -.04, .12, -1, taper=False), c.line([(x, y, z - .32) for x, y, z in rim], .26, 'scar', .08, .3, taper=False))
    c.patch((5.4, 0, 1.6), (1.4, .9, 1.7), 'grey', 1.6); c.patch((4.2, -2.4, 1.0), (1.5, 1.2, 1.3), 'flesh', 2); c.patch((4.6, .2, -.45), (1.3, 1.7, .4), 'torn', 1.6); c.patch((3.6, 1.8, -3.0), (1.6, 1.4, 1), 'grey', 1.5); c.patch((-1, 2, 9.4), (2.4, 2, 1.4), 'iron', 1.4); c.patch((1.6, -2.4, 8.6), (1.4, 1.2, 1.2), 'worn', 1.3); c.patch((2.4, -3.6, 5.6), (1.4, 1.2, 1.0), 'worn', 1.6)
    # the scars of the forehead, one sewn
    c.seam([(4.3, 1.1, 8.9), (5.2, .55, 7.2), (5.4, .9, 5.6), (5.0, 1.1, 4.5)], .5, .62, .09, .13); c.put(c.line([(4.1, -.6, 9.0), (4.95, -.9, 7.6)], .09, 'dark', -.02, .1, -1), c.line([(4.7, -1.5, 7.9), (4.5, -.2, 8.5)], .08, 'dark', -.02, .1, -1), c.line([(3.0, 2.9, 7.6), (4.2, 2.6, 5.8)], .1, 'dark', -.02, .1, -1))
    c.seam([(4.6, -1.9, .9), (4.0, -2.9, -.6), (3.0, -3.0, -2.6)], .45, .55, .08, .14); c.seam([(1.0, 3.9, .6), (2.9, 3.2, -.4), (3.6, 2.4, -1.6)], .5, .6, .09, .16)
    p = c.onto(V(2.9, -1.9, 9.6))[0]; c.rivet(p, c.grad(p)[0], .52, 'head', 'edge', True)
    for q in ((-.2, 2.9, 9.6), (-2.6, .2, 10.4), (3.2, 2.9, 7.0)): p = c.onto(V(*q))[0]; c.rivet(p, c.grad(p)[0], .26, 'head', 'edge')
    for _ in range(4): c.put(c.vein((c.rng.uniform(-3, 0), 3.8, c.rng.uniform(-4, 0)), (.3, 0, 1), 4, .16))
    a_pipes(c); a_cables(c); return c


def head2():
    """half its face is gone down to the bone; a red lamp sits in that eye"""
    c = Part('head2', 11); a_skull(c); a_nose(c); a_mouth(c, gold=False, gap=1.25); a_furrows(c); H = 'head'
    c.patch((3.0, 3.0, 1.2), (3.6, 2.5, 4.6), 'bone', 5); c.patch((2.5, 2.6, -3.0), (3.4, 2.2, 1.9), 'bone', 5); c.patch((5.6, .6, .9), (1.3, .7, 1.2), 'torn', 3); c.patch((3.6, -2.4, -.4), (1.9, 1.4, 1.8), 'flesh', 2); c.patch((.4, 0, 9), (3.4, 3.4, 1.8), 'worn', 1.2)
    edge = [(4.4, 1.0, 5.6), (5.35, .35, 4.2), (5.5, .55, 2.6), (5.3, .75, 1.2), (4.9, .5, -.1)]; c.put(c.line(edge, .32, 'torn', .05, .25), c.line([(x, y - .5, z) for x, y, z in edge], .22, 'scar', .06, .3)); c.put(c.line([(4.4, .4, -3.0), (3.8, .3, -4.6)], .3, 'torn', .05, .2))
    c.ell((5.7, .55, .9), (.8, .55, .8), H, 'dark', .2, op=-1); c.ell((3.4, 3.3, -.4), (1.5, .9, 1.4), H, 'dark', .4, op=-1)
    c.put(*[c.line([(2.2, 3.9, 3.4 + i), (3.6, 3.2, 3.1 + i * 1.2), (4.7, 2.2, 3.5 + i * 1.2)], .09, 'dark', -.02, .1, -1) for i in range(3)]); c.put(*[c.line([(3.0 - i * .5, 3.4, -1.0), (3.2 - i * .5, 3.0, -2.6)], .2, 'torn', .1, .15) for i in range(4)])
    c.turned((3.1, 1.62, 2.55), (4.7, 1.72, 2.55), [(0, 1.0), (.6, 1.0), (.65, .78), (1, .78)], H, 'edge', 8, .55); c.turned((4.0, 1.67, 2.55), (4.25, 1.69, 2.55), [(0, .54), (1, .5)], H, 'glow', 6)
    c.seam([(4.0, -1.2, 9.2), (5.0, -1.6, 7.0), (4.9, -2.4, 5.0), (3.6, -3.4, 3.2)], .5, .62, .09, .14); c.seam([(4.9, -1.6, .8), (4.0, -2.8, -.8), (2.6, -3.0, -3.0)], .5, .55, .09, .15); c.seam([(-3.5, -1, 9.4), (0, .8, 10.3), (2.8, 1.8, 9.4), (4.4, 2.2, 7.0)], .55, .75, .1, .14, 'edge')
    for q in ((-.2, -2.9, 9.6), (3.4, -2.6, 8.2), (-2.6, .2, 10.4), (2.6, 3.2, 7.6)): p = c.onto(V(*q))[0]; c.rivet(p, c.grad(p)[0], .34, H, 'edge')
    for _ in range(5): c.put(c.vein((c.rng.uniform(-3, 1), -3.8, c.rng.uniform(-4, 1)), (.3, 0, 1), 5, .17))
    c.hose([(-3.6, -3.6, 6.0), (-5.6, -5.6, 3.4), (-5.4, -5.6, -.6), (-3.8, -4.4, -4.6)], .8, H, 'brass', .22, .6, 7); c.hose([(-4.6, -1.4, 7.6), (-7.0, -2.6, 4.6), (-6.8, -3.0, 0), (-4.6, -2.4, -4.6)], .6, H, 'rubber', .1, .5, 6)
    c.turned((-1.2, -3.2, 3.8), (-1.0, -5.6, 3.8), [(0, 2.1), (.35, 2.1), (.4, 1.7), (.7, 1.7), (.75, 1.2), (1, 1.1)], H, 'iron', 9); a_cables(c); return c


def head3():
    """a breathing mask, sewn on; two thick hoses run back from it"""
    c = Part('head3', 23); a_skull(c); a_nose(c); a_furrows(c); H = 'head'
    for f in (1, -1): c.path([(-1.2, 3.5 * f, .6), (-.6, 3.35 * f, -2.0), (2.6, 2.2 * f, -3.6), (4.2, .7 * f, -3.9)], [.7, .9, .9, .85], 'jaw', 'pale', .6)
    c.ell((2.0, 0, -2.0), (3.2, 2.7, 2.4), 'jaw', 'pale', .8)
    c.patch((3.2, 2.7, 2.6), (2.2, 1.8, 1.8), 'flesh', 2); c.patch((3.8, 0, 7.4), (2.4, 3.0, 1.4), 'worn', 1.2); c.patch((4.2, -2.4, 1.6), (1.4, 1.2, 1.0), 'torn', 1.5)
    # the mask: a snout of iron over nose and mouth, on a rim that is sewn to the face
    ring = [(5.6, 0, 1.9), (4.9, 1.7, 1.0), (4.0, 2.7, -.9), (3.4, 2.5, -3.2), (3.6, 0, -4.4), (3.4, -2.5, -3.2), (4.0, -2.7, -.9), (4.9, -1.7, 1.0), (5.6, 0, 1.9)]
    c.hose(ring, .48, H, 'leather', 0, 1, 5, low=14)
    c.slab(lambda u, v: (lambda a, b: V(3.4 + 3.5 * math.cos(b) * math.cos(a), 2.75 * math.cos(b) * math.sin(a), -1.15 + 3.0 * math.sin(b)))(-1.45 + 2.9 * u, -1.25 + 2.5 * v), 4, 4, .3, H, 'iron', 'edge', .07, .10)
    c.turned((5.6, 0, -1.4), (8.0, 0, -2.0), [(0, 1.55), (.3, 1.55), (.34, 1.25), (.55, 1.25), (.6, 1.5), (1, 1.4)], H, 'edge', 10, 1.05); c.turned((6.9, 0, -1.75), (7.45, 0, -1.88), [(0, 1.05), (1, 1.05)], H, 'dark', 8)
    for i in range(5): c.box((7.75, 0, -2.75 + i * .42), (.18, 2.1, .13), H, 'edge', (0, 14, 0)); c.hard[-1] = (*c.hard[-1][:3], 'fine')
    for f in (1, -1):
        c.turned((4.9, 1.5 * f, -2.0), (5.6, 3.6 * f, -2.4), [(0, 1.1), (.5, 1.1), (.55, .9), (1, .9)], H, 'brass', 8); c.hose([(5.3, 3.0 * f, -2.3), (4.9, 5.0 * f, -3.0), (2.0, 5.9 * f, -3.6), (-2.0, 5.4 * f, -3.4), (-4.8, 3.6 * f, -4.6)], .82, H, 'brass', .24, .55, 7)
        c.slab(lambda u, v, f=f: V(3.9 - 6.6 * (u if f < 0 else 1 - u), f * (2.9 + 1.35 * math.sin(math.pi * (.15 + .7 * (u if f < 0 else 1 - u)))), -.7 + (u if f < 0 else 1 - u) * 1.6 + .9 * v), 4, 1, .16, H, 'leather', None)
    T = np.array(ring[:-1]); mid = T.mean(0)
    for i in range(24): # the stitches that hold it
        t = i / 24 * 8; j = int(t); p = T[j] + (T[(j + 1) % 8] - T[j]) * (t - j); o = nrm(p - mid) * .95; o[0] -= .3; a = c.onto(p + o, .0)[0]; c.horn([a, (a + p) / 2 + V(.35, 0, 0), p + V(.45, 0, 0)], [.1, .11, .1], H, 'thread', 5); c.hard[-1] = (*c.hard[-1][:3], 'fine')
    c.seam([(1.2, 2.6, 9.4), (3.6, 1.8, 8.8), (4.9, 1.6, 7.0), (4.7, 2.4, 5.2)], .55, .66, .1, .15); c.seam([(-3.6, -2.6, 8.4), (-.6, -3.2, 9.0), (2.6, -2.8, 8.2), (4.3, -2.5, 6.0)], .55, .7, .1, .15, 'edge'); c.put(c.line([(4.9, .8, 7.7), (5.2, -.6, 6.2), (5.0, -1.8, 5.0)], .13, 'torn', -.02, .15, -1))
    for q in ((-.2, 0, 10.4), (2.9, 0, 9.9), (4.6, 0, 8.4)): p = c.onto(V(*q))[0]; c.rivet(p, c.grad(p)[0], .42, H, 'edge', True)
    for _ in range(5): c.put(c.vein((c.rng.uniform(-3, 1), 3.9 * c.rng.choice([-1, 1]), c.rng.uniform(-3, 2)), (.2, 0, 1), 5, .16))
    small_pipes(c); return c


def small_pipes(c):
    H = 'head'
    for f in (1, -1):
        c.turned((-1.0, 3.6 * f, 3.4), (-1.0, 5.6 * f, 3.4), [(0, 1.8), (.4, 1.8), (.45, 1.45), (.75, 1.45), (.8, 1.0), (1, .9)], H, 'iron', 9); c.hose([(-1.0, 5.2 * f, 3.4), (-2.6, 6.6 * f, 5.6), (-4.8, 4.2 * f, 7.0), (-4.6, 2.4 * f, 6.2)], .36, H, 'rubber', 0, 1, 5)
    for x, z in ((-2.6, 10.2), (-.2, 10.7), (2.2, 10.2)): c.turned((x, 0, z - .8), (x, 0, z + .5), [(0, .7), (.6, .7), (.65, .45), (1, .35)], H, 'edge', 6)


# ---- arms: hanging straight down from the shoulder (0, 0, 0); elbow 12 lower, wrist 23.5, the fist about a bar along x at 27; s: 1 the left one, -1 the right one
def arm(name, seed, s, look):
    c = Part(name, seed); U, F, W = (b + ('L' if s > 0 else 'R') for b in ('uarm', 'fore', 'hand')); e, k, l = c.ell, c.cap, c.path; m0, m1 = (('flesh', 'pale'), ('pale', 'flesh'), ('flesh', 'flesh'))[look]
    e((0, 1.4 * s, -1.4), (5.3, 4.8, 5.6), U, m0, 1.0); k((0, .6 * s, 0), (0, 0, -12), 3.0, 2.6, U, m0, 1.0)
    l([(2.2, -.2 * s, -3.6), (2.9, -.3 * s, -7.0), (1.3, 0, -11.2)], [2.4, 3.3, 1.7], U, m0, .8); l([(-2.0, .8 * s, -3.6), (-2.7, .9 * s, -6.6), (-1.6, .2 * s, -11.6)], [2.5, 3.2, 1.9], U, m0, .8); l([(.2, 2.4 * s, -4.5), (.6, 2.2 * s, -8.6), (.9, 1.4 * s, -12)], [1.7, 1.6, 1.4], U, m0, .7)
    e((-.4, 0, -12.2), (2.9, 2.6, 2.7), F, m1, 1.0); k((0, 0, -12), (.2, 0, -23.5), 2.6, 1.9, F, m1, 1)
    l([(1.4, 1.4 * s, -11.6), (1.9, 1.7 * s, -15.4), (.9, .9 * s, -21.6)], [2.0, 2.8, 1.35], F, m1, .8); l([(-1.2, 1.2 * s, -13.0), (-1.7, 1.5 * s, -16.4), (-.6, .8 * s, -22)], [1.6, 2.0, 1.1], F, m1, .7); l([(.6, -1.4 * s, -13.0), (.8, -1.8 * s, -16.4), (.4, -.9 * s, -21.8)], [1.9, 2.5, 1.2], F, m1, .7)
    # the fist, closed about its bar
    e((0, 1.15 * s, -25.8), (2.5, 1.4, 2.5), W, m1, .8); k((.1, .6 * s, -23.2), (0, 1.0 * s, -25.0), 1.75, 1.7, W, m1, .8)
    for i in range(4):
        x = 1.95 - i * 1.28; r = (.72, .78, .75, .64)[i]; l([(x, 1.7 * s, -26.6), (x, 1.05 * s, -28.6), (x, -.7 * s, -28.9), (x, -1.5 * s, -27.5), (x, -1.0 * s, -26.3)], [r * 1.12, r * 1.08, r, r * .95, r * .8], W, m1, .16); e((x, 1.9 * s, -27.6), (r * 1.05, r * .8, r * .9), W, m1, .3)
        c.horn([(x, -1.75 * s, -26.9), (x, -1.35 * s, -26.1), (x, -.9 * s, -25.7)], [.42, .4, .12], W, 'thread', 5, ((0, 1, 0), .6)); c.hard[-1] = (*c.hard[-1][:3], 'fine')
    l([(2.2, .6 * s, -24.6), (2.9, -.7 * s, -26.0), (2.3, -1.6 * s, -27.3)], [.95, .85, .7], W, m1, .4)
    # veins first, so that cuts and stitches lie over them
    R = c.rng
    for i in range(11): a = R.uniform(0, 6.28); c.put(c.vein((3.6 * math.cos(a), 3.6 * math.sin(a), R.uniform(-5, -2)), (0, 0, -1), R.uniform(8, 16), R.uniform(.17, .29), .3, .16))
    for i in range(10): a = R.uniform(0, 6.28); c.put(c.vein((3.2 * math.cos(a), 3.2 * math.sin(a), R.uniform(-17, -12)), (0, 0, -1), R.uniform(7, 12), R.uniform(.15, .25), .3, .16))
    for i in range(4): c.put(c.vein((R.uniform(-1.6, 1.8), 2.2 * s, -24.4), (0, 0, -1), 4, .14, .3, .1))
    # pieces sewn together: rings of stitches round the arm, and long cuts
    def ring(z, tilt, rr, a0=0, a1=6.28, n=14): return [c.onto(V(rr * math.cos(a0 + (a1 - a0) * i / n), rr * math.sin(a0 + (a1 - a0) * i / n), z + tilt * math.sin(a0 + (a1 - a0) * i / n + 1)))[0] for i in range(n + 1)]
    c.seam(ring((-10.4, -12.4, -9.6)[look], 1.0, 3.6), 1.0, 1.05, .19, .28); c.seam(ring((-20.4, -6.2, -18.6)[look], .8, 2.6 if look != 1 else 4), .9, .95, .17, .24)
    cuts = (([(3.4, 2.6 * s, -2.0), (3.9, 1.6 * s, -5.4), (4.2, -1.2 * s, -8.8)], [(2.6, 2.8 * s, -13.6), (3.0, 1.0 * s, -17.0), (1.9, -.6 * s, -20)]), ([(.4, 5.4 * s, -1.4), (2.6, 3.8 * s, -4.6)], [(3.2, 1.6 * s, -14), (3.4, 1.0 * s, -18.6), (1.8, 1.4 * s, -21.8)], [(-1, 3.4 * s, -14), (-1.6, 2.8 * s, -19.4)]), ([(4.0, 2.4 * s, -.6), (4.4, .2 * s, -3.6), (4.4, .6 * s, -8.2)], [(1.0, 3.6 * s, -13), (2.6, 2.6 * s, -16.4)]))[look]
    for q in cuts: c.seam(q, .95, .95, .18, .28)
    # torn open: the flesh under the skin shows, strands of it across
    holes = ((( 1.6, 3.9, -7.4), 2.3, 3.0), ((2.6, 1.8, -15.4), 1.7, 2.6)), (((3.6, .2, -8.4), 2.2, 2.8), ((-.6, 2.6, -16.6), 1.9, 3.0), ((1.4, 4.9, -1.0), 1.8, 1.8)), (((2.4, 3.4, -4.4), 2.4, 3.4), ((3.0, .2, -17.2), 1.7, 3.2), ((-2.6, 2.6, -9.4), 1.8, 2.2))
    for (x, y, z), r, h in holes[look]:
        p = c.onto(V(x, y * s, z))[0]; n = c.grad(p)[0]; t = nrm(np.cross(n, V(0, 0, 1))); up = np.cross(t, n); b = c.bone_at(p); c.v.append(dict(t='e', c=p + n * .1, r=V(.75, r * .62, h * .62), R=np.stack([n, t, up], 1), bone=b, mat='torn', k=.35, op=-1)); c.patch(p, (r * .85, r * .85, h * .8), 'torn', 2.5)
        for i in range(5): o = (i - 2) * r * .24; c.put(c.line([p + t * o + up * h * .55, p + t * (o + R.normal(0, .2)) + up * R.normal(0, .3), p + t * o - up * h * .55], .24, 'torn', -.02, .12))
        for i in range(11): a = i / 11 * 6.28; q = p + t * math.cos(a) * r * .66 + up * math.sin(a) * h * .66; c.put(c.line([q, q + (t * math.cos(a + .5) * r + up * math.sin(a + .5) * h) * .3], .24, 'scar', .05, .25))
        q = p - up * h * .5; c.put(*[c.line([q + t * o, q + t * o * 1.1 - up * R.uniform(2, 4.5)], .13, 'blood', .06, .2) for o in (-.7, .1, .6)])
    for i in range(7): a = R.uniform(0, 6.28); z = R.uniform(-21, -1); p = V(4 * math.cos(a), 4 * math.sin(a), z); c.put(c.line([p, p + V(R.normal(0, 1), R.normal(0, 1), R.uniform(-2.4, 2.4))], .14, 'scar', .02, .15))
    for i in range(9): a = R.uniform(0, 6.28); c.patch((3 * math.cos(a), 3 * math.sin(a), R.uniform(-26, 0)), R.uniform(.8, 2.0), R.choice(['blood', 'grey', 'pale', 'scar']), 1.0)
    c.slab(lambda u, v: (lambda a: V(2.75 * math.cos(a) * (1 - .1 * v), (.95 + 1.75 * math.sin(a)) * s, -24.0 - 1.9 * v))(6.283 * u * s), 10, 1, .28, W, 'leather'); c.patch((.5, 2.0 * s, -27.6), (2.8, 1.2, 1.0), 'blood', 1.2); c.patch((-1.6, 1.8 * s, -25.4), 1.1, 'scar', 1)
    # iron driven into it
    if look != 1: c.slab(lambda u, v: (lambda a, z: V(2.75 * math.cos(a), 2.7 * math.sin(a), z))(6.28 * u, -21.2 - 2.0 * v), 9, 1, .5, F, 'iron', 'edge', .2, .05)
    if look == 1: c.slab(lambda u, v: (lambda a, z, q: V(q * math.cos(a), q * math.sin(a), z))(1.57 * s + 2.2 * (u - .5), -12.8 - 8.0 * v, 3.75 - .9 * v), 4, 3, .4, F, 'worn', 'edge', .07, .1)
    for z in ((-14.2, -18.6), (-3.4,), (-13.6, -11.0))[look]: p = c.onto(V(-1.0, 3.8 * s, z))[0]; c.rivet(p, c.grad(p)[0], .55, c.bone_at(p), 'edge', True)
    if look != 1: c.hose([c.onto(V(-2.0, 3.0 * s, z), o)[0] for z, o in ((-13.4, .3), (-14.4, -.4), (-16.6, -.45), (-18.8, -.45), (-20.4, -.4), (-21.2, .3))], .5, F, 'rubber' if look else 'brass', .2, .5, 6)
    return c


def arms(look): return lambda: [arm(f'arm{look + 1}{"rl"[s > 0]}', 40 + look * 7 + (s > 0), s, look) for s in (1, -1)]


# ---- the trunk, legs and shoulder plates stand where they stand on the body: ground 0, hips 41
def dome(cx, cy, cz, rx, ry, rz, a0, a1, b0, b1, f, flare=0): return lambda u, v: (lambda a, b, q: V(cx + rx * math.sin(a) * q, cy + f * ry * math.cos(a) * math.sin(b) * q, cz + rz * math.cos(a) * math.cos(b) * (q if flare < 0 else 1)))(a0 + (a1 - a0) * (u if f < 0 else 1 - u), b0 + (b1 - b0) * v, 1 + abs(flare) * v ** 3)


def waist(c, cloth='leather'):
    """what every set has below the ribs: belly, belt, hanging plates, torn cloth, and the drum on the back"""
    e, l = c.ell, c.path; e((0, 0, 42.4), (6.4, 8.2, 4.6), 'pelvis', 'iron', 1.2)
    c.slab(lambda u, v: (lambda a, z: V(7.2 * math.cos(a), 9.0 * math.sin(a), z))(6.283 * u, 42.6 + 3.0 * v), 12, 1, .7, 'pelvis', 'iron', 'edge', .14, .08)
    c.turned((6.7, 0, 44.0), (8.4, 0, 44.0), [(0, 2.7), (.5, 2.7), (.55, 2.1), (.9, 2.0), (1, 1.5)], 'pelvis', 'edge', 8); c.turned((8.2, 0, 44), (8.7, 0, 44), [(0, 1.1), (1, .8)], 'pelvis', 'dark', 6)
    for a0, w, h, b in ((.62, .5, 9.5, 'thighL'), (-.62, .5, 9.5, 'thighR'), (1.5, .42, 8.5, 'thighL'), (-1.5, .42, 8.5, 'thighR'), (2.5, .5, 9.5, 'thighL'), (-2.5, .5, 9.5, 'thighR')):
        c.slab(lambda u, v, a0=a0, w=w, h=h: (lambda a, q: V(q * 7.4 * math.cos(a), q * 9.3 * math.sin(a), 43.4 - h * (1 - v)))(a0 + w * (2 * u - 1), 1.02 + .13 * (1 - v)), 3, 2, .55, b, 'worn' if a0 in (-.62, 2.5) else 'iron', 'edge', .07, .25, seed=int(a0 * 10) + 30)
    for y, w, L, x, b in ((0, 2.6, 15, 7.6, 'pelvis'), (0, 3.2, 17, -7.4, 'pelvis')): c.slab(lambda u, v, y=y, w=w, L=L, x=x: V(x + (.6 * math.sin(6 * u + 3 * v)) * (1 - v), (1 if x > 0 else -1) * (y + w * (2 * u - 1) * (1 + .12 * (1 - v))), 43.2 - L * (1 - v) - (1 - v) * 1.4 * math.sin(9 * u)), 3, 3, .22, b, 'cloth', None, 0, .1)


def drum(c):
    c.turned((-12.4, -6.6, 55.0), (-12.4, 6.6, 55.0), [(0, 4.2), (.04, 6.0), (.14, 6.0), (.16, 5.5), (.3, 5.5), (.32, 6.0), (.36, 6.0), (.38, 5.5), (.62, 5.5), (.64, 6.0), (.68, 6.0), (.7, 5.5), (.84, 5.5), (.86, 6.0), (.96, 6.0), (1, 4.2)], 'spine3', 'iron', 12)
    for f in (1, -1): c.turned((-12.4, 6.4 * f, 55.0), (-12.4, 7.6 * f, 55.0), [(0, 2.6), (.5, 2.4), (1, 1.8)], 'spine3', 'edge', 8); c.box((-7.6, 4.0 * f, 57.0), (5.0, 1.5, 7.0), 'spine3', 'worn')
    c.box((-10.4, 0, 61.6), (4.4, 5.0, 2.2), 'spine3', 'worn', (0, 24, 0))
    chute(c); c.hose([(-12.4, 7.2, 53.6), (-9.0, 10.8, 50.0), (-2.0, 10.2, 47.6), (4.0, 8.0, 48.6), (6.2, 5.0, 51.0)], 1.0, 'spine2', 'brass', .22, .8, 7)


def chute(c):
    from gunrig import PORT
    P = [V(-12.6, -7.0, 55.0), V(-10.6, -10.4, 54.2), V(-6.6, -11.8, 53.2), V(-2.2, -11.9, 52.2), V(2.0, -11.0, 51.2), PORT]; n = 9; L = np.linspace(0, 1, 60)
    def at(t): t = min(t * 5, 4.999); i = int(t); return P[i] + (P[i + 1] - P[i]) * (t - i)
    for i in range(n): # plates that slide over each other
        a, b = at(i / n), at((i + 1.25) / n if i < n - 1 else 1.); d = b - a; yaw = math.degrees(math.atan2(d[1], d[0])); c.box((a + b) / 2, (np.linalg.norm(d), 2.3 - .22 * (i % 2), 6.6 - .3 * (i % 2)), 'spine2' if i > 1 else 'spine3', 'iron' if i % 2 else 'worn', (0, -math.degrees(math.asin(d[2] / np.linalg.norm(d))), yaw), bev=.3)
        if i % 2 == 0: m = (a + b) / 2; o = nrm(V(d[1], -d[0], 0)); [c.rivet(m + o * 1.15 + V(0, 0, z), o, .42, 'spine2' if i > 1 else 'spine3', 'edge') for z in (-2.2, 2.2)]
    d = nrm(PORT - P[4]); yaw = math.degrees(math.atan2(d[1], d[0])); c.box(PORT - d * .5, (1.6, 3.6, 7.8), 'spine2', 'edge', (0, 14, yaw), bev=.35); c.box(PORT + d * .22, (.5, 2.2, 5.8), 'spine2', 'void', (0, 14, yaw))


def tubes(c):
    """the picture's three fat hoses from the right shoulder up into the works at the head: links, as they bend with it"""
    from gunrig import PIV, TUBE
    for i in range(TUBE):
        o = PIV[f'tube{i}']
        for k, y in ((1.75, .15), (0, -.35), (-1.75, .1)): c.hose([o + V(k, y, -.5), o + V(k, y, 1.3), o + V(k, y, 3.1)], .86 if k else .95, f'tube{i}', 'brass', .10, 1.3, 8, low=1)
    for k in (1.75, 0, -1.75): c.turned((1.6 + k, -10.5, 59.4), (1.6 + k, -10.9, 61.6), [(0, 1.25), (.3, 1.25), (.34, 1.05), (1, 1.05)], 'spine3', 'edge', 8)
    c.box((1.6, -10.2, 59.6), (6.4, 2.8, 1.6), 'spine3', 'iron', (10, 0, 0), bev=.3)


def collar(c, mats=('iron', 'iron', 'edge'), r0=8.6, drop=4.6):
    """thick and in layers, high behind the neck and open under the chin"""
    for r, z, x, q, m in ((r0, 62.6, .4, 1.6, mats[0]), (r0 - .8, 64.2, .3, 1.15, mats[1]), (r0 - .5, 65.2, .3, .45, mats[2])): c.hose([(x + r * math.cos(a) * (1.02 if math.cos(a) > 0 else .84), r * .95 * math.sin(a), z - drop * max(0, math.cos(a)) ** 1.5 + 1.8 * max(0, -math.cos(a))) for a in np.linspace(-math.pi, math.pi, 13)], q, 'spine3', m, 0, 1, 6 if q > 1 else 4, low=14)


def head_hoses(c):
    """the picture's three fat hoses from the right shoulder up behind the works at the head, and thin ones at the left"""
    tubes(c)
    c.hose([(3.4, 5.4, 66.4), (7.4, 8.0, 63.0), (8.6, 8.8, 58.4), (6.6, 9.4, 55.4)], .4, 'spine3', 'rubber', 0, 1, 5); c.hose([(4.6, 5.0, 65.6), (9.4, 5.8, 61.4), (9.4, 6.6, 56.6), (7.4, 8.0, 53.6)], .28, 'spine3', 'edge', .2, .35, 5)


CHEST = lambda y, z, out=0.: (lambda a, v: V(1.0 + (8.2 + out) * math.cos(a) * (1 - .10 * (v - .55) ** 2 * 4) - .6 * abs(math.sin(a)), y, z))(math.asin(max(-1, min(1, y / 10.0))), (z - 50.8) / 11.6)
def nape(c):
    """a bull's neck that grows out of the shoulders; the head is sewn onto it"""
    e, k, l = c.ell, c.cap, c.path; k((-2.4, 0, 59.0), (-.5, 0, 65.4), 5.0, 4.3, 'spine3', 'flesh', 1.8); k((-.5, 0, 65.4), (1.0, 0, 70.6), 4.3, 3.5, 'neck', 'flesh', 1.6)
    for f in (1, -1):
        l([(-3.0, 9.6 * f, 62.2), (-2.8, 6.2 * f, 64.6), (-1.6, 3.3 * f, 68.6)], [2.3, 2.6, 1.6], 'spine3' , 'flesh', 1.5); l([(4.0, 1.5 * f, 61.4), (3.5, 2.4 * f, 65.4)], [.7, 1.15], 'spine3', 'flesh', 1.4); l([(3.5, 2.4 * f, 65.4), (.8, 3.5 * f, 70.6)], [1.15, 1.0], 'neck', 'flesh', .9); l([(-4.6, 1.8 * f, 61.0), (-2.6, 1.9 * f, 70.0)], [2.0, 1.5], 'neck', 'flesh', .8)
    l([(3.6, 0, 65.0), (4.1, 0, 68.6)], [.7, 1.2], 'neck', 'flesh', 1.0)
    for i in range(7): a = -2.6 + i * .85; c.put(c.vein((6 * math.cos(a), 6 * math.sin(a), 63.4), (0, 0, 1), c.rng.uniform(3, 5.5), c.rng.uniform(.16, .24), .3, .15))
    ring = [c.onto(V(.6 + 6 * math.cos(a), 6 * math.sin(a), 69.0 + .5 * math.sin(2 * a + 1) - .6 * math.cos(a)))[0] for a in np.linspace(-math.pi, math.pi, 17)]; c.seam(ring, 1.0, 1.1, .18, .3)
    for a in (-.9, .2, 1.4, 2.8): p = c.onto(V(.6 + 5 * math.cos(a), 5 * math.sin(a), 68.3))[0]; c.put(c.line([p, p - V(0, 0, 1.6), p - V(0, .3, 3.0)], .14, 'blood', .05, .2)); c.patch(p, 1.3, 'blood', .9)
    for a in (-2, -.4, 1.0, 2.2): c.patch((.6 + 4.4 * math.cos(a), 4.4 * math.sin(a), 65), 1.9, 'pale', .8)


def ribcage(c, m, belly): c.ell((-.4, 0, 56.6), (7.7, 10.2, 7.4), 'spine3', m, 1.5); c.ell((.4, 0, 51.5), (6.5, 8.4, 5.4), 'spine2', belly, 1.5); c.ell((.4, 0, 47.0), (6.3, 7.8, 4.6), 'spine1', belly, 1.5); c.cap((-3.4, -5.4, 61.6), (-3.4, 5.4, 61.6), 4.0, 4.0, 'spine3', m, 2); nape(c)
def quilt(c, m='leather'):
    for i in range(6): c.path([(5.6 - .1 * i, -5.2, 46.6 + i * 1.35), (7.0, 0, 46.2 + i * 1.35), (5.6 - .1 * i, 5.2, 46.6 + i * 1.35)], [.5, .62, .5], 'spine1' if i < 3 else 'spine2', m, .25)
def breast(c, m='grey', rim='iron', z0=50.8, dent=.25): c.slab(lambda u, v: (lambda a, z: V(1.0 + 8.2 * math.cos(a) * (1 - .10 * (v - .55) ** 2 * 4) - .6 * abs(math.sin(a)), 10.0 * math.sin(a), z))(-1.18 + 2.36 * u, z0 + (62.4 - z0) * v), 6, 4, .8, 'spine3', m, rim, .055, dent)


def trunk4():
    """the picture's: a grey plate, cracked and bolted, under a black collar"""
    c = Part('trunk4', 3); ribcage(c, 'grey', 'leather'); quilt(c); breast(c)
    for y, z in ((6.2, 59.4), (-6.2, 59.4), (6.0, 52.6), (-6.0, 52.6)): p = CHEST(y, z); c.turned(p - V(.2, 0, 0), p + V(.62, y * .02, 0), [(0, 1.1), (.45, 1.1), (.5, .8), (1, .65)], 'spine3', 'edge', 7, .38)
    for w in (((-1.0, 60.6), (-2.2, 58.0), (-1.2, 56.2), (-3.4, 53.0)), ((-2.2, 58.0), (-5.2, 57.0)), ((3.4, 60.8), (4.0, 58.8), (6.8, 57.0)), ((-1.2, 56.2), (1.8, 54.6), (2.6, 51.8))): P = [CHEST(*p) + V(.02, 0, 0) for p in w]; c.horn(P, [.13] * len(P), 'spine3', 'void', 4); c.hard[-1] = (*c.hard[-1][:3], 'fine')
    collar(c); waist(c); drum(c); head_hoses(c); c.patch((5, 4, 48), 3, 'blood', 1); c.patch((6, -3, 51), 2.4, 'blood', 1); return c


def trunk1(pack=True):
    """bare: a chest sewn together from three others, straps across it"""
    c = Part('trunk1', 4); ribcage(c, 'flesh', 'flesh'); e, l = c.ell, c.path; R = c.rng
    for f in (1, -1): e((4.0, 4.5 * f, 57.6), (4.6, 5.0, 3.7), 'spine3', 'flesh' if f > 0 else 'pale', .8); e((-1.0, 9.2 * f, 54.0), (4.4, 2.0, 5.6), 'spine3', 'flesh', .9); l([(-2.0, 4.0 * f, 65.0), (-1.2, 8.0 * f, 63.4), (0, 11.4 * f, 61.0)], [2.8, 2.9, 2.6], 'spine3', 'flesh', 1.2)
    for z, b in ((52.6, 'spine2'), (49.8, 'spine2'), (47.0, 'spine1')):
        for f in (1, -1): e((5.6, 2.1 * f, z), (1.7, 2.0, 1.45), b, 'flesh' if (z > 50) == (f > 0) else 'pale', .5)
    c.seam([(5.0, 8.4, 61.4), (8.0, 4.4, 58.6), (8.4, .3, 55.2)], 1.1, 1.15, .2, .3); c.seam([(4.6, -8.6, 61.0), (7.8, -4.4, 58.4), (8.4, .3, 55.2)], 1.1, 1.15, .2, .3); c.seam([(8.4, .3, 55.2), (7.4, .1, 51.0), (7.0, 0, 46.6)], 1.15, 1.2, .2, .32); c.seam([(1.0, 9.8, 57.0), (3.6, 8.6, 52.6), (3.4, 7.8, 47.6)], 1.0, 1.1, .18, .26); c.seam([(-7.6, -5, 60), (-7.9, 0, 58), (-7.4, 5, 55)], 1.1, 1.2, .2, .28)
    p = c.onto(V(6.6, -6.4, 53.6))[0]; n = c.grad(p)[0]; t = nrm(np.cross(n, V(0, 0, 1))); up = np.cross(t, n); c.v.append(dict(t='e', c=p + n * .2, r=V(1.5, 2.3, 2.6), R=np.stack([n, t, up], 1), bone='spine2', mat='torn', k=.4, op=-1)); c.patch(p, (2.9, 3.1, 3.3), 'torn', 2.2) # a hole in its side, the ribs show
    for i in range(3): z = p[2] + 1.6 - i * 1.6; c.horn([p + t * -2.6 + V(0, 0, z - p[2] + .4) - n * .6, p + V(0, 0, z - p[2]) - n * .35, p + t * 2.6 + V(0, 0, z - p[2] - .3) - n * .7], [.42, .5, .4], 'spine2', 'bone', 5)
    for i in range(16): a = R.uniform(-1.3, 1.3); c.put(c.vein((8 * math.cos(a), 10 * math.sin(a), R.uniform(50, 62)), (0, R.choice([-1, 1]), R.uniform(-1, .3)), R.uniform(5, 11), R.uniform(.16, .27), .35, .15))
    for i in range(8): a = R.uniform(-1.2, 1.2); p = V(8 * math.cos(a), 10 * math.sin(a), R.uniform(47, 61)); c.put(c.line([p, p + V(0, R.normal(0, 2), R.normal(0, 2))], .15, 'scar', .02, .15)); c.patch(p + V(0, R.normal(0, 3), R.normal(0, 3)), R.uniform(1, 2.4), R.choice(['blood', 'grey', 'scar']), .9)
    def strap(y0, z0, y1, z1, w, off): # over the chest, following it
        P = [c.onto(V(12 * math.cos(math.asin(max(-1, min(1, y / 11.)))), y, z), -off)[0] for y, z in ((y0 + (y1 - y0) * i / 12, z0 + (z1 - z0) * i / 12) for i in range(13))]; s = nrm(V(0, -(z1 - z0), y1 - y0)); fn = lambda u, v: (lambda a: (lambda i: P[i] + (P[i + 1] - P[i]) * (a - i))(min(int(a), 11)))(u * 12) + s * w * (v - .5)
        c.slab(fn, 6, 1, .35, 'spine3', 'leather', None); return fn
    f1 = strap(9.6, 61.8, -8.0, 47.6, 2.3, .35)
    for u in (.3, .62): p = f1(u, .5); c.box(p + V(.25, 0, 0), (.6, 2.8, 3.0), 'spine3', 'edge', (38, 0, 0)); c.box(p + V(.45, 0, 0), (.5, 1.5, 1.7), 'spine3', 'void', (38, 0, 0))
    for z in (59.6, 61.4): p = c.onto(V(8, -5.5, z))[0]; c.rivet(p, c.grad(p)[0], .55, 'spine3', 'edge', True)
    waist(c)
    if pack: drum(c); return c
    # nothing on its back but a chain, slung round it
    links(c, [c.onto(V(12 * math.cos(math.asin(max(-1, min(1, y / 11.5)))), y, z), -.45)[0] for y, z in zip(np.linspace(-9.6, 9.6, 15), np.linspace(61.5, 50.0, 15))], 'spine3'); links(c, [c.onto(V(-12 * math.cos(math.asin(max(-1, min(1, y / 11.5)))), y, z), -.45)[0] for y, z in zip(np.linspace(9.6, -9.6, 15), np.linspace(50.0, 61.5, 15))], 'spine3'); return c


def links(c, P, bone, r=.95, w=.3):
    """a chain laid along P"""
    L = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=1))]); P = np.array(P); at = lambda x: V(*[np.interp(x, L, P[:, i]) for i in range(3)]); n = int(L[-1] / (r * 1.5))
    for i in range(n):
        x = (i + .5) * L[-1] / n; o, d = at(x), nrm(at(x + .4) - at(x - .4)); u = c.grad(o)[0] if c.v else V(0, 0, 1); u = nrm(u - d * (u @ d)); u = np.cross(d, u) if i % 2 else u; u = nrm(u + np.cross(d, u) * .5); c.hose([o + d * r * math.cos(a) * 1.15 + u * r * .72 * math.sin(a) for a in np.linspace(0, 2 * math.pi, 9)], w, bone, 'edge' if i % 3 else 'worn', 0, 1, 4, low=6); c.hard[-1] = (*c.hard[-1][:3], 'fine')


def trunk5(): return trunk1(False)


def small_skull(c, p, s, bone, yaw=0, mat='bone'):
    """a trophy"""
    C, S = math.cos(yaw), math.sin(yaw); T = lambda x, y, z: V(*p) + s * V(x * C - y * S, x * S + y * C, z); rot = (0, 0, math.degrees(yaw)); e = lambda q, r, m, k, op=1: c.ell(T(*q), V(*r) * s, bone, m, k * s, rot, op)
    e((-.3, 0, .5), (1.5, 1.25, 1.3), mat, .4); e((.8, 0, -.7), (.75, .75, 1.0), mat, .4)
    for f in (1, -1): e((1.15, .5 * f, .1), (.7, .36, .36), 'void', .08, -1)
    e((1.6, 0, -.45), (.4, .18, .28), 'void', .05, -1)
    for i in range(4): e((1.5, (i - 1.5) * .28, -1.45), (.14, .11, .3), mat, .03)


def trunk2():
    """black iron with ribs forged on it, spikes and what it took from others"""
    c = Part('trunk2', 6); ribcage(c, 'iron', 'cloth'); breast(c, 'iron', 'black', 51.6, .3); quilt(c, 'cloth')
    for f in (1, -1):
        for i in range(5): z = 60.4 - i * 2.0; c.horn([CHEST(.5 * f, z, .2), CHEST(4.0 * f, z + .5 - .1 * i, .5), CHEST(7.6 * f, z - .4 - .2 * i, .3), CHEST(9.4 * f, z - 1.9 - .2 * i, -.2)], [.55, .68, .6, .3], 'spine3', 'bone' if i in (1, 4) else 'edge', 6)
    c.horn([CHEST(0, 61.6, .3), CHEST(0, 57, .6), CHEST(0, 51.4, .3), V(8.6, 0, 48.0)], [1.0, .95, .75, .1], 'spine3', 'edge', 6)
    for y, z, L in ((0, 58.6, 3.2), (0, 54.6, 2.6)): p = CHEST(y, z, .8); c.horn([p, p + V(L * .6, 0, .3), p + V(L, 0, .9)], [.75, .45, .05], 'spine3', 'edge', 5)
    small_skull(c, (8.9, -4.6, 42.6), 1.35, 'pelvis', -.45); small_skull(c, (8.4, 5.0, 42.0), 1.2, 'pelvis', .55); small_skull(c, (9.2, .4, 40.6), 1.1, 'pelvis', .05)
    c.hose([(6.6, -8.0, 45.4), (8.8, -4.0, 43.9), (9.3, .4, 42.3), (8.7, 4.6, 43.4), (6.4, 8.2, 45.4)], .3, 'pelvis', 'edge', .5, .75, 5); collar(c, ('black', 'iron', 'bone'), 8.8, 4.4)
    for a in (2.0, 2.6, 3.14, 3.7, 4.3): p = V(.3 + 7.2 * math.cos(a), 8.2 * math.sin(a), 65.4); c.horn([p, p + V(math.cos(a) * .7, math.sin(a) * .7, 2.4), p + V(math.cos(a) * .6, math.sin(a) * .6, 4.6)], [.7, .45, .05], 'spine3', 'edge', 5)
    waist(c); drum(c); return c


def trunk3():
    """a heavy suit against whatever is down there: rubber and hide, a brass ring for a collar, valves, flasks"""
    c = Part('trunk3', 7); ribcage(c, 'leather', 'rubber'); 
    for i in range(7): z = 45.8 + i * 1.5; c.hose([(.4 + (6.9 + .1 * i) * math.cos(a), (8.4 + .12 * i) * math.sin(a), z) for a in np.linspace(-math.pi, math.pi, 13)], .85, 'spine1' if i < 3 else 'spine2', 'rubber', 0, 1, 5, low=12)
    breast(c, 'leather', 'rubber', 55.4, .1)
    for r, z, q, m in ((8.8, 62.2, 1.5, 'brass'), (8.4, 64.0, .7, 'edge')): c.hose([(.5 + r * math.cos(a), r * .95 * math.sin(a), z - 3.0 * max(0, math.cos(a)) + 1.0 * max(0, -math.cos(a))) for a in np.linspace(-math.pi, math.pi, 13)], q, 'spine3', m, 0, 1, 6, low=14)
    for i in range(10): a = i * math.pi / 5 + .3; p = V(.5 + 8.8 * math.cos(a) + 1.3 * math.cos(a), 8.36 * math.sin(a) + 1.3 * math.sin(a), 62.4 - 3.0 * max(0, math.cos(a)) + 1.0 * max(0, -math.cos(a))); c.turned(p, p + V(math.cos(a), math.sin(a), 0) * .7, [(0, .6), (.6, .6), (1, .35)], 'spine3', 'edge', 6)
    p = CHEST(-4.4, 57.6, .3); c.turned(p, p + V(1.6, -.4, 0), [(0, 2.5), (.3, 2.5), (.36, 2.1), (.8, 2.1), (.85, 2.4), (1, 2.2)], 'spine3', 'brass', 10, 1.7); c.turned(p + V(.7, -.17, 0), p + V(1.1, -.27, 0), [(0, 1.7), (1, 1.7)], 'spine3', 'pale', 8); c.horn([p + V(1.15, -.3, 0), p + V(1.2, .5, .9)], [.16, .05], 'spine3', 'void', 4)
    for y in (2.6, 5.2, 7.6): p = CHEST(y, 55.4, .9); c.turned(p + V(0, 0, -3.4), p + V(0, 0, 4.0), [(0, .8), (.06, 1.15), (.72, 1.15), (.8, .7), (.86, .7), (.88, .95), (1, .8)], 'spine3', 'brass' if y != 5.2 else 'worn', 8)
    c.box(CHEST(5.1, 56.6, 1.6), (.8, 8.0, 1.2), 'spine3', 'leather', (0, 0, 28)); c.hose([CHEST(-4.4, 55.2, .6), CHEST(-3.6, 52.0, 2.2), CHEST(1.0, 51.0, 2.4), CHEST(2.6, 52.6, 1.0)], .5, 'spine3', 'brass', .25, .5, 6)
    for f in (1, -1): c.hose([(-10.6, 4.6 * f, 59.6), (-9.8, 6.4 * f, 63.6), (-6.4, 8.6 * f, 65.4), (-2.4, 9.0 * f, 64.6), (-.6, 8.6 * f, 62.6)], 1.1, 'spine3', 'rubber', .2, .8, 7)
    waist(c); drum(c); return c


def lames(c, f, b, k=1.0, n=4, mats=('iron',), rim='edge', lift=0., reach=1.0, dent=.5, front=1.5):
    """a shoulder guard of n plates that lie over each other like a crayfish's: the first from the neck over the shoulder, the others down the arm; -> place on it by (row, u, v)"""
    prof = [V(6.6, 63.2 + lift), V(10.2, 65.3 + lift * .8), V(14.2, 65.0 + lift * .4), V(17.6, 62.2), V(19.6, 58.0), V(20.4, 53.0)]; L = np.concatenate([[0], np.cumsum([np.linalg.norm(q - p) for p, q in zip(prof, prof[1:])])]); tot = L[-1] * reach
    def at(s):
        s = max(0., min(s, L[-1] - 1e-6)); i = int(np.searchsorted(L, s, 'right') - 1); t = (s - L[i]) / (L[i + 1] - L[i]); p0, p1, p2, p3 = prof[max(i - 1, 0)], prof[i], prof[i + 1], prof[min(i + 2, len(prof) - 1)]; return .5 * (2 * p1 + (p2 - p0) * t + (2 * p0 - 5 * p1 + 4 * p2 - p3) * t * t + (3 * p1 - p0 - 3 * p2 + p3) * t ** 3)
    cut = [0, .44, .64, .82, 1.0] if n == 4 else [0, .55, .8, 1.0] if n == 3 else [0, 1.0]; fns = []
    for i in range(n):
        def fn(u, v, i=i, out=0.):
            s = (cut[i] - (.05 if i else 0) + (cut[i + 1] - cut[i] + (.05 if i else 0)) * v) * tot; p = at(s); d = nrm(at(s + .3) - at(s - .3)); nn = V(-d[1], d[0]); nn = nn if nn[1] > 0 or nn[0] > 0 else -nn; a = (2 * u - 1) * front; w = (8.0 - .35 * i) * k; h = (.12 + .55 * v ** 2) - .16 * i + out; y, z = p + nn * (h - (1 - math.cos(a)) * 8.2 * k); return V(-.4 + (w + h) * math.sin(a), f * (12.5 + (y - 12.5) * k), 60 + (z - 60) * k - .5 * (1 - math.cos(a)))
        fns.append(fn); m = mats[i % len(mats)]; c.slab((lambda u, v, fn=fn: fn(u if f > 0 else 1 - u, v)), 7, 4 if i == 0 else 2, .7, b if i < 2 or n == 1 else 'uarm' + b[-1], m, rim, .06 if i == 0 else .14, dent, seed=12 + i * 3 + (f > 0))
        for u in (.12, .5, .88): p = fn(u, .86); q = nrm(fn(u, .86, out=1.) - p); c.rivet(p, q, .5, b if i < 2 or n == 1 else 'uarm' + b[-1], rim, u == .5)
    return fns


def cracks(c, fn, b, lines): 
    for w in lines: P = [fn(p[0] + (q[0] - p[0]) * t / 5, p[1] + (q[1] - p[1]) * t / 5, out=-.06) for p, q in zip(w, w[1:]) for t in range(5)]; c.horn(P, [.14] * len(P), b, 'void', 4); c.hard[-1] = (*c.hard[-1][:3], 'fine')
def guard(c, fn, b, m='edge', r=.7, h=3.0, u0=.1, u1=.9): # a raised lip along the neck, against blows to the head
    c.slab(lambda u, v: fn(u0 + (u1 - u0) * u, .04, out=.1) + V(0, 0, 1) * h * v * math.sin(math.pi * (.12 + .76 * u)) + (fn(.5, .04) - fn(.5, .2)) * .25 * v, 6, 2, .6, b, m, 'edge', .12, .25)


def pads4():
    """the picture's: black, light at the edges; the right one larger, scraped down to the brown"""
    c = Part('pads4', 9); a = lames(c, -1, 'clavR', 1.10, 4, ('worn', 'iron', 'worn', 'iron'), 'edge', 1.0, dent=.8); b = lames(c, 1, 'clavL', 1.0, 4, ('iron', 'black', 'iron', 'black'), 'edge', .3); guard(c, a[0], 'clavR', 'worn', h=3.4); guard(c, b[0], 'clavL', 'iron', h=2.4)
    return c


def pads1():
    """one plate only, strapped to the right shoulder; the left is bare"""
    c = Part('pads1', 10); a = lames(c, -1, 'clavR', 1.04, 3, ('worn', 'worn', 'iron'), 'edge', .4, dent=.9); return c


def pads5():
    """none: iron bolts driven into the shoulders"""
    c = Part('pads5', 15); R = c.rng
    for f, b in ((-1, 'uarmR'), (1, 'uarmL')):
        for i in range(5): a = -1.1 + i * .55; n = nrm(V(math.sin(a), .75 * f, .8)); p = V(0, 13.5 * f + 1.4 * f, 58.6) + V(5.3, 4.8, 5.6) * n; c.turned(p - n * .4, p + n * .5, [(0, 1.0), (.6, 1.0), (1, .7)], b, 'edge', 6); c.horn([p, p + n * (1.6 + 1.4 * (i % 2)), p + n * (2.8 + 2.2 * (i % 2)) + V(0, 0, .5)], [.55, .4, .06], b, 'worn' if i % 2 else 'edge', 5)
    return c


def pads2():
    """spikes on both, a skull on one"""
    c = Part('pads2', 12)
    for f, b, k in ((-1, 'clavR', 1.06), (1, 'clavL', 1.06)):
        a = lames(c, f, b, k, 3, ('black', 'iron', 'black'), 'edge', .8, dent=.4); guard(c, a[0], b, 'black', h=4.2)
        for u, v, L in ((.2, .45, 3.4), (.5, .38, 5.2), (.8, .45, 3.4), (.35, .8, 3.0), (.65, .8, 3.0)): p = a[0](u, v); n = nrm(a[0](u, v, out=1.) - p); q = nrm(n + V(0, 0, .55)); c.turned(p - n * .3, p + n * .5, [(0, 1.3), (.6, 1.3), (1, .9)], b, 'edge', 7); c.horn([p, p + n * L * .5, p + n * L * .55 + q * L * .5], [.85, .5, .05], b, 'edge', 6)
    p = V(4.4, -16.6, 66.0); small_skull(c, p, 1.7, 'clavR', -.5); return c


def pads3():
    """rubber and hide in rolls, a brass cap"""
    c = Part('pads3', 13)
    for f, b in ((-1, 'clavR'), (1, 'clavL')):
        a = lames(c, f, b, .98, 3, ('leather', 'rubber', 'leather'), 'brass', .2, dent=.12)
        p = a[0](.5, .62); n = nrm(a[0](.5, .62, out=1.) - p); c.turned(p - n * .4, p + n * 1.6, [(0, 3.4), (.35, 3.4), (.45, 2.9), (.75, 2.6), (1, 1.2)], b, 'brass', 10); c.turned(p + n * 1.2, p + n * 2.4, [(0, .9), (.6, .9), (1, .6)], b, 'edge', 6)
    return c


def leg(s):
    n = 'L' if s > 0 else 'R'; c = Part('leg' + n.lower(), 60 + (s > 0)); T, S, F = 'thigh' + n, 'shin' + n, 'foot' + n; e, k, l = c.ell, c.cap, c.path; y = 5.0 * s
    k((0, y, 40.5), (0, y + .2 * s, 23), 5.3, 3.9, T, 'leather', 1.2); e((1.2, y + .6 * s, 34), (4.9, 4.7, 7.4), T, 'leather', 1.2); e((0, y, 22.6), (4.0, 3.7, 3.7), S, 'leather', 1.2); k((-.4, y, 21), (-.6, y + .2 * s, 6), 3.9, 3.0, S, 'leather', 1); e((-1.9, y, 16.4), (3.0, 3.3, 5.4), S, 'leather', 1)
    for i in range(5): z = 30 - i * 1.7; l([(3.6, y - 3 * s, z + .6), (4.6, y, z - .5), (3.4, y + 3.4 * s, z + .5)], [.35, .5, .35], T, 'leather', .4)
    k((-1.2, y, 5.4), (-.6, y + .2 * s, 9), 3.7, 3.6, F, 'iron', 1); e((-2.6, y, 3.0), (3.2, 3.2, 3.0), F, 'iron', .8); l([(-1.0, y, 3.4), (4.4, y + .4 * s, 3.0), (7.0, y + .7 * s, 2.4)], [3.2, 3.2, 2.7], F, 'iron', 1); c.ell((2, y, -3.2), (14, 8, 3.2), F, 'iron', .2, op=-1)
    c.box((2.4, y + .3 * s, .75), (13.6, 7.2, 1.5), F, 'dark', (0, 0, 4 * s)); c.slab(dome(5.2, y + .5 * s, 1.0, 5.0, 3.9, 3.7, -.35, 1.35, -1.45, 1.45, 1), 3, 4, .5, F, 'worn', 'iron', .08, .3)
    for z in (6.4, 8.6): c.slab(lambda u, v, z=z: (lambda a: V(-.8 + 4.0 * math.cos(a), y + 3.9 * math.sin(a), z - .5 + 1.0 * v))(6.283 * u), 9, 1, .35, F, 'worn')
    c.slab(dome(.2, y, 23.0, 5.2, 4.8, 4.8, -1.2, 1.2, -1.3, 1.3, 1) if 0 else (lambda u, v: (lambda a, b: V(.4 + 4.9 * math.cos(a) * math.cos(b), y + 4.5 * math.sin(a), 23.2 + 4.9 * math.sin(b)))(-1.25 + 2.5 * u, -1.15 + 2.3 * v)), 4, 4, .6, S, 'edge' if s < 0 else 'iron', 'iron' if s < 0 else 'edge', .07, .14)
    c.slab(lambda u, v: (lambda a, z, q: V(-.3 + q * math.cos(a), y + q * .97 * math.sin(a), z))(-1.5 + 3.0 * u, 7.6 + 12.2 * v, 4.35 + .75 * v), 4, 3, .6, S, 'iron', 'edge', .06, .2, seed=70 + s)
    c.slab(lambda u, v: (lambda a, z, q: V(.4 + q * math.cos(a), y + q * .97 * math.sin(a), z))(.55 * s - 1.05 + 2.1 * u, 27.6 + 10.0 * v, 5.4 + .5 * v), 4, 3, .6, T, 'worn' if s < 0 else 'iron', 'edge', .07, .2, seed=80 + s)
    for z in (28.6, 36.0): c.slab(lambda u, v, z=z: (lambda a, q: V(.3 + q * math.cos(a), y + q * .98 * math.sin(a), z - .6 + 1.2 * v))(6.283 * u, 5.4 if z < 30 else 5.8), 9, 1, .3, T, 'leather')
    p = V(.4, y + 5.9 * s, 33); c.box(p, (3.4, 1.8, 4.4), T, 'leather'); return c


def pads6():
    """great round shoulder plates: the right one bigger, scraped to the brown; the left one black. Both with a light rim, a second plate under them"""
    c = Part('pads6', 9)
    for f, k, b, m in ((-1, 1.18, 'clavR', 'worn'), (1, 1.0, 'clavL', 'iron')):
        y = 14.2 * f; c.slab(dome(-.6, y, 58.6, 8.6 * k, 8.0 * k, 8.8 * k, -1.25, 1.25, -.95, 1.75, f, .10), 8, 7, .8, b, m, 'edge' if f > 0 else 'iron', .05, .55 if f < 0 else .3, seed=12 + f)
        c.slab(dome(-.6, y + .6 * f, 57.4, 7.8 * k, 7.6 * k, 7.8 * k, -1.2, 1.2, .9, 2.15, f), 7, 3, .7, b, 'iron', 'edge', .08, .2, seed=22 + f)
        fn = dome(-.6, y, 58.6, 8.9 * k, 8.3 * k, 9.1 * k, -1.2, 1.2, -.95, 1.75, f, .10); c.hose([fn(i / 10, .93) for i in range(11)], .55, b, 'edge', 0, 1, 5, low=9); c.hose([fn(i / 10, .05) for i in range(11)], .6, b, 'edge', 0, 1, 5, low=9)
        for u in (.12, .37, .63, .88): p = fn(u, .82); q = nrm(p - V(-.6, y, 58.6)); c.rivet(p - q * .3, q, .62, b, 'edge', u in (.37, .63))
        if f > 0:
            for u, v in ((.3, .35), (.5, .3), (.7, .35)): p = fn(u, v); q = nrm(p - V(-.6, y, 58.6)); c.horn([p - q * .5, p + q * 2.2, p + q * 4.0 + V(-.6, .5, .3)], [.95, .6, .06], b, 'edge', 5)
    return c


# ---- the gun, about its own middle: the bore runs along +x at z 0; the barrels turn with the bone rotor
GRIP_R, GRIP_L = (-15.6, 0, .4), (3.4, .6, 8.6)
def gun():
    c = Part('gun', 17); G = 'gun'
    c.box((-3.2, 0, .3), (11.0, 7.6, 7.8), G, 'iron', bev=.5); c.box((-2.6, 0, 4.5), (8.0, 5.0, 1.8), G, 'worn', bev=.4); c.box((-2.2, 0, -4.4), (7.2, 5.6, 2.2), G, 'worn', bev=.4)
    for f in (1, -1):
        c.box((-3.4, 3.9 * f, .8), (7.4, .9, 4.6), G, 'worn', bev=.2)
        for x in (-6.4, -.4):
            for z in (-.9, 2.5): c.rivet((x, 4.3 * f, z), (0, f, 0), .5, G, 'edge')
        for i in range(4): c.box((-3.4 + 0, 4.4 * f, -.4 + i * .8), (4.2, .25, .28), G, 'dark'); c.hard[-1] = (*c.hard[-1][:3], 'fine')
    c.turned((2.0, 0, 0), (7.6, 0, 0), [(0, 4.3), (.12, 4.6), (.3, 4.6), (.34, 4.15), (.6, 4.15), (.64, 4.6), (.9, 4.6), (1, 4.0)], G, 'iron', 12, 3.6)
    for i in range(8): a = i * math.pi / 4; c.rivet((3.1, 4.55 * math.cos(a), 4.55 * math.sin(a)), (0, math.cos(a), math.sin(a)), .4, G, 'edge')
    c.turned((-12.6, 0, .3), (-8.4, 0, .3), [(0, 2.2), (.1, 3.0), (.4, 3.2), (.44, 2.7), (.7, 2.7), (.74, 3.3), (1, 3.3)], G, 'edge', 10); c.turned((-8.0, -2.6, -4.8), (2.6, -2.6, -4.8), [(0, .9), (.08, 1.5), (.6, 1.5), (.64, 1.2), (1, 1.2)], G, 'brass', 8)
    # the rear grip, a bar in a bow; the one on top, across the gun, for the other hand
    c.turned((-15.6, 0, -3.6), (-15.6, 0, 4.4), [(0, .8), (1, .8)], G, 'leather', 7)
    for z in (-3.4, 4.2): c.hose([(-15.6, 0, z), (-14.0, 0, z * 1.02), (-11.4, 0, z * .62)], .62, G, 'iron', 0, 1, 6)
    c.turned((3.4, -3.2, 8.6), (3.4, 4.4, 8.6), [(0, 1.0), (.06, 1.0), (.08, .78), (.92, .78), (.94, 1.0), (1, 1.0)], G, 'leather', 7)
    for y in (-2.8, 4.0): c.box((3.2, y, 6.3), (1.7, .8, 5.4), G, 'iron', (0, 0, 0))
    c.box((-9.4, 0, 5.4), (3.4, 1.2, 1.6), G, 'edge', (0, -14, 0))
    # the belt's mouth at its right, and what hangs from it
    c.box((-3.0, -5.6, -.6), (4.6, 3.6, 4.4), G, 'edge', (18, 0, 0), bev=.3); c.box((-3.0, -7.5, -1.4), (5.6, .7, 3.4), G, 'iron', (18, 0, 0), bev=.2)
    c.hose([(-9.0, 2.6, 1.0), (-7.0, 5.6, 1.8), (-1.0, 6.0, -1.0), (4.0, 4.4, -1.6)], .55, G, 'brass', .22, .6, 6); c.hose([(-9.6, 1.4, 3.0), (-6.0, 4.6, 5.0), (.6, 3.4, 5.2), (4.4, 2.6, 3.8)], .34, G, 'rubber', 0, 1, 5)
    c.patch((0, 0, 0), .1, 'iron'); return c


def launcher():
    """a rocket launcher on the gun's own grips: a scorched tube with a rocket's nose in its mouth, two more waiting on its flank"""
    c = Part('launcher', 19); G = 'gun'; tube = [(0, 4.6), (.04, 5.2), (.09, 4.6), (.13, 3.7), (.30, 3.7), (.31, 4.05), (.36, 4.05), (.37, 3.7), (.66, 3.7), (.67, 4.1), (.71, 4.1), (.72, 3.7), (.90, 3.7), (.915, 4.5), (.98, 4.5), (1, 4.2)]
    c.turned((-17.0, 0, 1.6), (25.0, 0, 1.6), tube, G, 'worn', 12, 3.2); c.turned((-17.4, 0, 1.6), (-14.0, 0, 1.6), [(0, 3.6), (.5, 2.6), (1, 1.4)], G, 'void', 10)
    c.turned((14.0, 0, 1.6), (26.6, 0, 1.6), [(0, 2.7), (.45, 2.7), (.5, 2.9), (.58, 2.9), (.62, 2.5), (.8, 1.7), (.94, .8), (1, .25)], G, 'torn', 10); c.turned((21.0, 0, 1.6), (21.7, 0, 1.6), [(0, 2.95), (1, 2.95)], G, 'gold', 10)
    c.box((-3.0, 0, -3.2), (12.0, 5.4, 4.2), G, 'iron', bev=.4); c.box((-2.0, 0, 5.2), (12.0, 3.0, 1.6), G, 'iron', bev=.3); c.box((9.5, 0, -2.6), (5.0, 3.6, 3.2), G, 'edge', bev=.3)
    for f in (1, -1):
        c.box((-4.0, 3.4 * f, 1.8), (9.0, 1.1, 4.6), G, 'iron', bev=.2)
        for x in (-7.6, -.4):
            for z in (.2, 3.4): c.rivet((x, 3.95 * f, z), (0, f, 0), .5, G, 'edge')
    for y, z in ((5.6, 3.4), (5.4, -.8)): # two more rockets, strapped on at its left
        c.turned((-7.5, y, z), (9.0, y, z), [(0, 1.1), (.04, 1.5), (.7, 1.5), (.72, 1.7), (.77, 1.7), (.8, 1.45), (.93, .7), (1, .15)], G, 'iron', 8)
        c.turned((4.4, y, z), (5.3, y, z), [(0, 1.76), (1, 1.76)], G, 'gold', 8)
        for a in range(4): t = a * math.pi / 2 + .78; c.box((-6.4, y + 1.7 * math.cos(t), z + 1.7 * math.sin(t)), (2.6, .22, 1.5), G, 'edge', (math.degrees(t) - 90, 0, 0))
    for x in (-3.4, 3.2): c.box((x, 5.2, 1.3), (1.0, 4.4, 8.6), G, 'leather', bev=.3)
    c.turned((-3.0, -4.2, 6.2), (5.0, -4.2, 6.2), [(0, 1.0), (.1, 1.3), (.7, 1.3), (.74, 1.6), (1, 1.6)], G, 'black', 8, 1.2); c.turned((4.4, -4.2, 6.2), (4.7, -4.2, 6.2), [(0, 1.2), (1, 1.1)], G, 'wet', 7); c.box((-.6, -3.4, 4.6), (2.0, 1.6, 2.2), G, 'iron')
    c.turned((-15.6, 0, -4.6), (-15.6, 0, 3.4), [(0, .8), (1, .8)], G, 'leather', 7); c.hose([(-15.6, 0, -4.4), (-13.4, 0, -5.0), (-8.4, 0, -4.2)], .62, G, 'iron', 0, 1, 6)
    c.turned((3.4, -3.2, 8.6), (3.4, 4.4, 8.6), [(0, 1.0), (.06, 1.0), (.08, .78), (.92, .78), (.94, 1.0), (1, 1.0)], G, 'leather', 7)
    for y in (-2.8, 4.0): c.box((3.2, y * .8, 6.4), (1.7, .8, 5.2), G, 'iron', (-8 if y > 0 else 8, 0, 0))
    c.horn([(12.6, -4.4, 4.4), (17.0, -4.6, 5.0), (22.0, -4.4, 4.6)], [.7, .6, .06], G, 'edge', 5); c.horn([(12.6, 4.4, 4.4), (17.0, 4.6, 5.0), (22.0, 4.4, 4.6)], [.7, .6, .06], G, 'edge', 5)
    c.hose([(-10.0, -2.6, -2.0), (-7.0, -4.6, -4.2), (2.0, -4.4, -4.6), (7.0, -2.8, -1.4)], .5, G, 'brass', .22, .6, 6); return c


def belt():
    from gunrig import PIV, BELT
    c = Part('belt', 20)
    for i in range(BELT):
        o = PIV[f'belt{i}']; b = f'belt{i}'
        for k in range(3):
            p = o + V(0, -.55 - 1.15 * k, 0); c.turned(p + V(-2.4, 0, 0), p + V(2.9, 0, 0), [(0, .5), (.05, .56), (.6, .56), (.67, .38), (.86, .38), (1, .06)], b, 'gold', 6)
            for x in (-1.3, .3): c.box(p + V(x, 0, 0), (.55, 1.3, 1.3), b, 'iron', bev=.2)
    return c


def machetes():
    """two rusty blades, each in its fist"""
    from gunrig import PIV, BAR
    out = []
    for n, f in (('handR', -1), ('handL', 1)):
        c = Part('machete' + n[-1].lower(), 23 + f); o = PIV[n] + BAR; c.turned(o + V(-3.6, 0, 0), o + V(3.4, 0, 0), [(0, 1.15), (.1, .8), (.9, .8), (1, .95)], n, 'leather', 7); c.box(o + V(3.7, 0, 0), (.7, 1.6, 3.4), n, 'edge', bev=.15); L, N = 27.0, 9; prof = [(0, 1.5, -1.5), (.12, 1.5, -1.6), (.35, 1.55, -2.0), (.6, 1.6, -2.7), (.8, 1.7, -3.3), (.93, 1.4, -3.0), (1.0, .4, -1.2)]
        def make(hi, o=o, R=np.random.default_rng(5 + f)): # the back thick, the edge thin and full of notches
            M = 90 if hi else 7; X = np.linspace(0, 1, M + 1); T, E_ = (np.interp(X, [p[0] for p in prof], [p[i] for p in prof]) for i in (1, 2)); E_ = E_ + (np.clip(R.normal(0, .16, M + 1), 0, 1) if hi else 0); vs, fs = [], []
            for x, t, e in zip(X, T, E_): m = t * .2 + e * .8; vs += [o + V(4 + x * L, y, z) for y, z in ((.30, t), (.28, m), (.03, e), (-.03, e), (-.28, m), (-.30, t))]
            for i in range(M):
                for k in range(6): fs.append((i * 6 + k, i * 6 + (k + 1) % 6, i * 6 + 6 + (k + 1) % 6, i * 6 + 6 + k))
            return vs, fs + [(5, 4, 3, 2, 1, 0), tuple(range(M * 6, M * 6 + 6))]
        c.add(make, n, 'worn'); c.patch(o + V(22, 0, -1.6), (9, 2, 2.6), 'blood', 1.0); c.patch(o + V(12, 0, -2.0), (5, 2, .8), 'edge', 1.0); out.append(c)
    return out


def hammer():
    """a sledgehammer out of a girder and a block of an engine; its head at x 40, it strikes with -z"""
    c = Part('hammer', 21); G = 'gun'; c.turned((-9, 0, 0), (47.5, 0, 0), [(0, 1.0), (.01, 1.5), (.05, 1.5), (.06, .95), (.82, 1.1), (1, 1.1)], G, 'worn', 8)
    for x0, x1 in ((-6, 3), (12, 23)): c.hose([(x, 0, 0) for x in np.linspace(x0, x1, 5)], 1.18, G, 'leather', .18, .8, 7, low=2)
    c.box((40, 0, 0), (12.0, 11.0, 17.0), G, 'iron', bev=.7)
    for z in (-1, 1):
        c.box((40, 0, 9.4 * z), (13.6, 12.6, 3.2), G, 'worn', bev=.6); c.box((40, 0, 11.6 * z), (11.6, 10.6, 1.8), G, 'edge', bev=.5)
        for x in (-1, 1):
            for y in (-1, 1): c.turned((40 + 4.3 * x, 3.8 * y, 12.2 * z), (40 + 4.3 * x, 3.8 * y, 14.6 * z), [(0, 1.5), (.35, 1.4), (1, .25)], G, 'edge', 6)
        c.patch((40, 0, 12 * z), (6, 6, 3), 'blood', 1.2)
    for z in (-4.4, 0, 4.4): c.box((40, 0, z), (13.0, 12.0, 1.2), G, 'edge', bev=.3)
    for f in (1, -1):
        for x in (36.4, 43.6):
            for z in (-2.2, 2.2): c.rivet((x, 5.5 * f, z), (0, f, 0), .7, G, 'edge')
        c.turned((40, 5.2 * f, 0), (40, 6.6 * f, 0), [(0, 2.4), (.5, 2.4), (.6, 1.8), (1, 1.6)], G, 'brass', 10)
    c.turned((46.4, 0, 0), (52.0, 0, 0), [(0, 2.2), (.2, 2.0), (1, .15)], G, 'edge', 6); c.turned((31.0, 0, 0), (34.2, 0, 0), [(0, 1.5), (.3, 2.4), (1, 2.6)], G, 'edge', 8)
    for t in (0, 1): links(c, [V(34.6 + 11 * u, 6.3 * math.sin(6.283 * u + t * 3.14), 7.0 * math.cos(6.283 * u + t * 3.14)) * V(1, 1, .3) for u in np.linspace(0, 1, 14)], G, 1.0, .3) if t == 0 else None
    links(c, [V(29.5 + .5 * i, 1.5 * math.cos(i * 1.1), 1.5 * math.sin(i * 1.1)) for i in range(10)], G, .8, .26); return c


def rotor():
    c = Part('rotor', 18); R = 'rotor'; n = 6
    for i in range(n):
        a = i * 2 * math.pi / n; y, z = 2.45 * math.cos(a), 2.45 * math.sin(a); c.turned((4.0, y, z), (27.0, y, z), [(0, 1.0), (.5, 1.0), (.52, 1.18), (.56, 1.18), (.58, .98), (.93, .98), (.94, 1.22), (1, 1.22)], R, 'steel' if i % 2 else 'edge', 7, .72)
    for x, w, r in ((9.4, 1.5, 3.95), (17.6, 1.2, 3.8), (24.0, 1.6, 3.9)): c.turned((x, 0, 0), (x + w, 0, 0), [(0, r - .4), (.15, r), (.85, r), (1, r - .4)], R, 'iron' if x != 17.6 else 'worn', 12)
    c.turned((4.0, 0, 0), (25.8, 0, 0), [(0, 1.3), (.96, 1.3), (1, .6)], R, 'dark', 6); return c


def veined(head, seed):
    """swollen veins over the temples, the brow, the cheeks and down the neck"""
    def f():
        c = head(); keep, c.rng = c.rng, np.random.default_rng(seed); R = c.rng
        for s in (1, -1):
            for i in range(4): c.put(c.vein((R.uniform(-1, 3.4), 3.6 * s, R.uniform(1.6, 4.2)), (R.uniform(-.6, .5), 0, 1), R.uniform(4, 7.5), R.uniform(.13, .19), .35, .2))
            for i in range(3): c.put(c.vein((R.uniform(-2, 2), 3.6 * s, R.uniform(-3, 0)), (R.uniform(-.3, .3), 0, -1), R.uniform(3.5, 6), R.uniform(.14, .2), .35, .18))
        c.rng = keep; return c
    return f


PARTS = {'head4': (veined(head4, 41), .11), 'head1': (veined(head1, 42), .11), 'head2': (veined(head2, 43), .11), 'head3': (veined(head3, 44), .11), 'arms1': (arms(0), .16), 'arms2': (arms(1), .16), 'arms3': (arms(2), .16), **{f'trunk{i}': (globals()[f'trunk{i}'], .26) for i in (1, 2, 3, 4, 5)}, **{f'pads{i}': (globals()[f'pads{i}'], .3) for i in (1, 2, 3, 4, 5, 6)}, 'hammer': (hammer, .3), 'machetes': (machetes, .3), 'legs': (lambda: [leg(1), leg(-1)], .3), 'gun': (lambda: [gun(), rotor(), belt()], .3), 'launcher': (launcher, .3)}
VIEW = {'head': ((.8, -.5, 2.0), 36, ((24, 22), (64, 10), (-46, 8), (0, 2))), 'arms': ((0, 0, -14), 60, ((0, 5), (60, 5), (-60, 5), (180, 5))), 'trunk': ((-2, 0, 54), 62, ((15, 6), (70, 6), (-55, 6), (180, 14))), 'legs': ((0, 0, 21), 74, ((15, 6), (70, 6), (-55, 6), (180, 10))), 'pads': ((0, 0, 58), 74, ((15, 6), (75, 6), (-60, 6), (150, 30))), 'gun': ((5, 0, 0), 72, ((60, 14), (100, 8), (-70, 20), (12, 12)))}
def keep(n, folder):
    """the fine shape of a part, where it sits on the body at rest, in <folder>/<part>.blend"""
    from gunrig import PIV, HEAD
    bpy.ops.wm.read_factory_settings(use_empty=True); fn, vox = PARTS[n]; C = fn(); C = C if isinstance(C, list) else [C]
    for i, c in enumerate(C):
        O = fine(c, vox); at = PIV['head'] if n[:4] == 'head' else PIV['uarmL' if i == 0 else 'uarmR'] if n[:4] == 'arms' else V(0, 0, 0); k = HEAD if n[:4] == 'head' else 1.
        for o in O:
            m = o.data; P = np.empty(len(m.vertices) * 3); m.vertices.foreach_get('co', P); m.vertices.foreach_set('co', (P.reshape(-1, 3) * k + at).ravel()); b = np.empty(len(m.vertices), int); m.attributes['bone'].data.foreach_get('value', b); assert b.min() >= 0, (n, o.name)
        only(O[0]); [o.select_set(True) for o in O]; bpy.ops.object.join(); O[0].name = f'{n}_{i}'
    bpy.ops.wm.save_as_mainfile(filepath=f'{folder}/{n}.blend', compress=False); print('kept', n)


def fetch(names, folder, pose, scale=1.0, off=(0, 0, 0)):
    from gunrig import move
    out = []
    for n in names:
        with bpy.data.libraries.load(f'{folder}/{n}.blend') as (a, b): b.objects = [o for o in a.objects if o.startswith(n + '_')]
        for o in b.objects:
            bpy.context.collection.objects.link(o); m = o.data; P = np.empty(len(m.vertices) * 3); m.vertices.foreach_get('co', P); b_ = np.empty(len(m.vertices), int); m.attributes['bone'].data.foreach_get('value', b_); m.vertices.foreach_set('co', (move(pose, b_, P.reshape(-1, 3), scale) + V(*off)).ravel()); m.update(); out.append(o)
    return out


def scene():
    """a wet floor and a glow behind, like the burning sky of the picture"""
    sc = bpy.context.scene; w = bpy.data.worlds.new('w'); w.use_nodes = True; w.node_tree.nodes['Background'].inputs[0].default_value = (.010, .008, .008, 1); sc.world = w; cam = bpy.data.objects.new('cam', bpy.data.cameras.new('cam')); bpy.context.collection.objects.link(cam); sc.camera = cam
    def flat(name, vs, col): o = mesh(name, [V(*v) for v in vs], [(0, 1, 2, 3)]); m = bpy.data.materials.new(name); m.use_nodes = True; N, L = m.node_tree.nodes, m.node_tree.links; N.clear(); e = N.new('ShaderNodeEmission'); u = N.new('ShaderNodeOutputMaterial'); L.new(e.outputs[0], u.inputs[0]); col(N, L, e); o.data.materials.append(m)
    def ground(N, L, e):
        g = N.new('ShaderNodeNewGeometry'); n = N.new('ShaderNodeTexNoise'); n.inputs['Scale'].default_value = .09; n.inputs['Detail'].default_value = 8; L.new(g.outputs['Position'], n.inputs['Vector']); r = N.new('ShaderNodeValToRGB'); r.color_ramp.elements[0].color = (.006, .005, .005, 1); r.color_ramp.elements[1].color = (.05, .036, .028, 1); L.new(n.outputs[0], r.inputs[0]); a = N.new('ShaderNodeAmbientOcclusion'); a.inputs['Distance'].default_value = 26; m = N.new('ShaderNodeMix'); m.data_type = 'RGBA'; m.blend_type = 'MULTIPLY'; m.inputs[0].default_value = 1; L.new(r.outputs[0], m.inputs[6]); L.new(a.outputs['AO'], m.inputs[7]); L.new(m.outputs[2], e.inputs[0])
    def wall(N, L, e):
        def nd(t, **k): x = N.new('ShaderNode' + t); [setattr(x, a, v) for a, v in k.items()]; return x
        u = nd('UVMap'); b = nd('TexBrick'); b.inputs['Color1'].default_value = (.050, .034, .025, 1); b.inputs['Color2'].default_value = (.026, .020, .017, 1); b.inputs['Mortar'].default_value = (.003, .002, .002, 1); b.inputs['Scale'].default_value = 1; b.inputs['Mortar Size'].default_value = .012; b.inputs['Brick Width'].default_value = 1.6; b.inputs['Row Height'].default_value = 1.0; L.new(u.outputs[0], b.inputs['Vector'])
        n = nd('TexNoise'); n.inputs['Scale'].default_value = 2.2; n.inputs['Detail'].default_value = 9; n.inputs['Roughness'].default_value = .7; L.new(u.outputs[0], n.inputs['Vector']); r = nd('ValToRGB'); r.color_ramp.elements[0].position = .34; r.color_ramp.elements[0].color = (.25, .22, .2, 1); r.color_ramp.elements[1].position = .7; r.color_ramp.elements[1].color = (1.7, 1.25, .9, 1); L.new(n.outputs[0], r.inputs[0])
        m = nd('Mix', data_type='RGBA', blend_type='MULTIPLY'); m.inputs[0].default_value = 1; L.new(b.outputs[0], m.inputs[6]); L.new(r.outputs[0], m.inputs[7]); s = nd('SeparateXYZ'); L.new(u.outputs[0], s.inputs[0]); h = nd('MapRange'); L.new(s.outputs[1], h.inputs[0]); h.inputs[1].default_value = 0; h.inputs[2].default_value = 6; h.inputs[3].default_value = 1.5; h.inputs[4].default_value = .25; q = nd('Mix', data_type='RGBA', blend_type='MULTIPLY'); q.inputs[0].default_value = 1; L.new(m.outputs[2], q.inputs[6]); L.new(h.outputs[0], q.inputs[7]); L.new(q.outputs[2], e.inputs[0])
    flat('ground', ((-260, -260, 0), (260, -260, 0), (260, 260, 0), (-260, 260, 0)), ground); n = 96; R_ = 200; vs, fs = [], []
    for i in range(n + 1): a = 2 * math.pi * i / n; vs += [V(R_ * math.cos(a), R_ * math.sin(a), 0), V(R_ * math.cos(a), R_ * math.sin(a), 260)]
    fs = [(2 * i, 2 * i + 1, 2 * i + 3, 2 * i + 2) for i in range(n)]; o = mesh('wall', vs, fs); uv = o.data.uv_layers.new(name='uv'); [setattr(uv.data[l.index], 'uv', ((l.vertex_index // 2) * 2 * math.pi * R_ / n / 44, (l.vertex_index % 2) * 260 / 44)) for l in o.data.loops]; m = bpy.data.materials.new('wall'); m.use_nodes = True; N, L = m.node_tree.nodes, m.node_tree.links; N.clear(); e = N.new('ShaderNodeEmission'); u = N.new('ShaderNodeOutputMaterial'); L.new(e.outputs[0], u.inputs[0]); wall(N, L, e); o.data.materials.append(m)


if __name__ == '__main__':
    a = sys.argv[sys.argv.index('--') + 1:]
    if a[0] == 'keep': [keep(n, a[2]) for n in a[1].split(',')]
    if a[0] == 'whole': # whole <head> <arms> <folder of parts> <picture> [yaw pitch size]
        from gunrig import stance, stance_h, stance_m
        bpy.ops.wm.read_factory_settings(use_empty=True); cycles(int(os.environ.get('SPP', '20'))); scene(); n = os.environ.get('SET', a[1][-1]); w = os.environ.get('GUN', 'gun'); fetch([a[1], a[2], 'trunk' + n.replace('6', '5'), *(['pads' + os.environ.get('PADS', n)] if n != '6' else []), 'legs', *([w] if w != 'fists' else [])], a[3], {'hammer': stance_h, 'machetes': stance_m, 'fists': stance_m}.get(w, stance)())
        for i, (t, yaw, pitch, d, lens, size) in enumerate((((4, 0, 40), 22, 3, 140, 62, (1000, 1100)), ((6, -2, 60), 26, 7, 88, 62, (1000, 800)), ((2, 0, 37), 80, 6, 190, 62, (900, 900)), ((2, 0, 37), 160, 14, 190, 62, (900, 900)))[:int(a[5]) if len(a) > 5 else 4]): shoot(f'{a[4]}_{i}.png', t, -yaw, pitch, d, lens, size)
    if a[0] == 'look':
        for n in a[1].split(','):
            bpy.ops.wm.read_factory_settings(use_empty=True); cycles(12); fn, vox = PARTS[n]; C = fn(); C = C if isinstance(C, list) else [C]; t, d, vs = VIEW[n.rstrip('0123456789')]
            for i, c in enumerate(C):
                for o in fine(c, vox):
                    if n[:4] == 'arms': o.location.y = (1 - 2 * i) * 7
            for i, (y, p) in enumerate(vs[:int(a[3])] if len(a) > 3 else vs): shoot(f'{a[2]}/{n}_{i}.png', t, -y, p, d, 60, (640, 640))

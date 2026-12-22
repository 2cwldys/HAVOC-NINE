# side 3 (yellow): plated armour in charcoal grey with yellow panels, closed helmet with a white slit      blender: hel.py <class> [samples] [pixels]
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from kit import *
import looks
A = sys.argv[sys.argv.index("--") + 1:]; CLS = A[0]; SAMPLES = int(A[1]) if len(A) > 1 else 32; SIZE = int(A[2]) if len(A) > 2 else 1024; SRC = os.path.join(HERE, "..", "source")
for o in list(bpy.data.objects): bpy.data.objects.remove(o)
DEC = os.path.join(SRC, "dec_hel.png"); CROSS = os.path.join(SRC, "dec_cross.png"); WHITE = (.62, .63, .60);
W = dict(heavy=1.16, breacher=1.08, engineer=1.03, officer=.97, marksman=.93, recon=.90).get(CLS, 1.0); fat = lambda rings, k=W: [(r[0], *(q * k for q in r[1:4]), *r[4:]) for r in rings]; WL = 1 + (W - 1) * .6; lim = lambda r, k: tuple(q * k for q in r)   # how stout the class is
L = looks.HEL; lin = lambda c: tuple(((q + .055) / 1.055) ** 2.4 if q > .04 else q / 12.92 for q in c)
Y, C, K = lin((.80, .69, .035)), lin((.142, .142, .154)), lin((.06, .06, .065)); C2 = tuple(q * .62 for q in C); BARE = (.085, .085, .088)   # darker than the tank's: beside the present soldiers it would shine
suit = ribbed("suit", (.014, .0145, .017), 1.35); web = cloth("web", [(.016, .016, .018)], wr=.05); rub = plain("rub", (.011, .011, .012), .75); gl = plain("glove", (.018, .0185, .021), .7); dark = plain("dark", (.022, .0225, .025), .5); steel = plain("steel", (.12, .12, .125), .45); glass = plain("glass", (.012, .015, .018), .12); light = plain("light", (.93, .97, .80), .3, 0, 1.6)
grey = armour("grey", C, .74, .5, .45); grey2 = armour("grey2", C2, .74, .5, .45); yel = armour("yel", Y, .82, .5, .4, metal=BARE)
ydec = lambda n, *d: armour(n, Y, .82, .5, .4, metal=BARE, dec=[(DEC, K, *q, 0, 0) for q in d])
bolt = lambda n, p, r=.24: cyl(n, p[0] - p[1] * .1, p[0] + p[1] * .16, r, steel, n=6, bev=.04)
# ---- the trunk: a ribbed suit, a grey breast and back shell, bands over the belly
def trunk(z_): return B("Bacino") if z_ < 42.4 else B("Dorso") if z_ < 46.4 else B("Dorso1") if z_ < 50.4 else B("Dorso2") if z_ < 57.2 else B("Dorso3") if z_ < 62 else B("Collo")
spine = lambda p: trunk(p.z); chest = B("Dorso2")
T = Tube(fat([((CX, .3, 34.6), 4.6, 3.6, 4.2), ((CX, .2, 36.2), 6.6, 4.4, 5.0), ((CX, 0, 39.2), 7.2, 4.7, 5.2), ((CX, -.3, 43), 6.6, 4.4, 4.5), ((CX, -.6, 47), 6.4, 4.4, 4.2, 2.2), ((CX, -.9, 52), 7.7, 5.1, 4.8, 2.3), ((CX, -.9, 55.6), 8.3, 5.3, 5.2, 2.4), ((CX, -.8, 58.9), 7.9, 4.5, 4.9, 2.3), ((CX, -.7, 61.1), 5.2, 3.4, 3.8), ((CX, -.8, 62.8), 3.2, 2.8, 2.9), ((CX, -1.1, 65), 2.8, 2.7, 2.7)]), level=True); z = T.tz
LOFT("torso", "trunk", T, suit, spine, [0, z(36.2), z(39.2), z(42.6), z(46.2), z(48.6), z(52), z(56), z(59.4), z(61.2), z(63.2)], 14, off=lambda t, a: .15 if t < z(48) or t > z(60.5) else .75, caps=(.6, None), hi=dict(nt=40, na=48), ext=1.0)
into("torso", plate("breast", T, (z(47.9), z(59.8)), (-68, 68), grey2, .35, .55, (.16, .16, .22, .22)), plate("bk", T, (z(46.5), z(60)), (112, 248), grey2, .35, .55, (.12, .12, .16, .16)))
for i, zz in enumerate((47.0, 44.9)): into("torso", plate(f"ab{i}", T, (z(zz - 1.75), z(zz)), (-40 + i * 3, 40 - i * 3), grey, .2, .5, (.12, .12, .04, .04), cl=.5, nt=5), *[plate(f"ob{i}{s}", T, (z(zz - 1.75), z(zz)), (s * (46 - i * 3), s * 96), grey2, .12, .45, (.03, .03, .03, .03), nt=5) for s in (-1, 1)])
into("torso", *[plate(f"side{s}{q}", T, (z(q), z(q + 2.6)), (s * 76, s * 106), grey2, .2, .4, (.2, .2, .2, .2), nt=5) for s in (-1, 1) for q in (49.4, 52.6)])
def chest_plates(z0=50.0, z1=58.7, a1=56, off=1.0, th=.5, keel=True, yoke=True):
    for s in (-1, 1): m = ydec("ydec", (*on(T, z(55), 27, off + th), 1.75)) if s == 1 else yel; PLATE(f"ch{s}", "trunk", T, (z(z0), z(z1)), (s * 8, s * a1), m, chest, (3, 3), off=off, th=th, cut=(.10, .40, .0, .30), cl=.35, bulge=.35, dens=1.15)
    into("ch1", *[bolt(f"b{i}", on(T, z(q), a, 1.75), .2) for i, (q, a) in enumerate(((51.3, 13), (57.6, 13), (57.6, 38), (53.9, 51)))]); into("ch-1", *[bolt(f"c{i}", on(T, z(q), -a, 1.75), .2) for i, (q, a) in enumerate(((51.3, 13), (57.6, 13), (57.6, 38), (53.9, 51)))])
    PLATE("keel", "trunk", T, (z(49.3), z(59.0)), (-5.5, 5.5), grey, chest, (1, 2), off=1.05, th=.75, cut=(.2, .2, .1, .1), bev=.18); into("keel", plate("keel2", T, (z(56.6), z(58.0)), (-3.4, 3.4), light, 1.85, .12, bev=.04))
    if yoke: back_yoke()
def back_yoke():
    PLATE("yoke", "yoke", T, (z(56.4), z(60.6)), (122, 238), yel, chest, (4, 1), off=1.0, th=.5, cut=(.10, .10, .22, .22), cl=.5); into("yoke", *[bolt(f"y{a}", on(T, z(58), a, 1.6)) for a in (134, 226)])
def gorget(a0=38, z0=60.4, z1=66.6, m=None, r=1.0):
    """a high collar round the helmet, open in front"""
    GT = Tube([((CX, -1.0, z0), 8.6 * r, 6.4 * r, 6.4 * r, 2.4), ((CX, -1.3, (z0 + z1) / 2), 7.9 * r, 6.9 * r, 6.4 * r, 2.4), ((CX, -1.4, z1), 7.7 * r, 7.0 * r, 6.4 * r, 2.4)], level=True); s = PLATE("gor", "collar", GT, (0, 1), (a0, 360 - a0), grey, B("Dorso3"), (10, 1), off=0, th=.7, hi=dict(na=60), lok=dict(sink=.1)); s.both = True; into("gor", plate("gor2", GT, (.62, .98), (a0 + 2, 358 - a0), m or yel, .72, .2, na=60, nt=4)); return GT
def tassets(G, m, z1=27, a=(-46, 40), y=None):
    """plates on the thighs' front, which go up with them"""
    t = G.tz; PLATE("ta", "tass", G, (t(38.9), t(z1)), a, m, B("SX Coscia"), (3, 2), off=.55, th=.6, cut=(.05, .05, .22, .22), cl=.3, bulge=.3, mirror=True)
    if y: into("ta", plate("ta2", G, (t(37.4), t(z1 + 5)), (a[0] * .62, a[1] * .62), y, 1.2, .3, (.1, .1, .25, .25), cl=.4, bulge=.3))
def power_pack():
    pk = armour("pack", C, .42, dirt=.35, dec=[(DEC, Y, (CX, 8.6, 52.0), (0, 1, 0), 2.45, 0, .15)]); by = -.9; bn = "pack"
    BOX("pk", "trunk", (CX, 7.0 + by, 51.6), (9.4, 3.8, 9.6), pk, bn, .55, taper=(.86, .84), skip="b"); BOX("pk2", "trunk", (CX, 6.5 + by, 46.0), (7.6, 2.9, 1.7), grey2, bn, .3, skip="b"); BOX("pkt", "trunk", (CX, 6.7 + by, 56.9), (6.6, 2.4, 1.2), yel, bn, .3, skip="b")
    into("pk", *[box(f"vent{x}", (CX + x, 8.1 + by, 48.0), (1.1, 1.2, .5), dark, .1) for x in (-2.6, -.9, .9, 2.6)], *[box(f"lb{i}", (CX - 3.3 + i * .55, 8.9 + by, 48.9), (.3, .12, .75), yel, .02) for i in range(5)], *[cyl(f"pb{x}{q}", (CX + x, 8.6 + by, q), (CX + x, 9.2 + by - (.25 if q > 50 else 0), q), .26, steel, n=6, bev=.04) for a, q in ((3.6, 54.9), (4.1, 48.4)) for x in (a, -a)])
    s = CYL("tk", "trunk", (CX + 5.4, 6.7 + by, 47.6), (CX + 5.4, 6.7 + by, 55.4), 1.15, dark, bn, n=6, bev=.3, mirror=True); s.hi += [cyl("tkb", (CX + 5.4, 6.7 + by, 49.8), (CX + 5.4, 6.7 + by, 50.9), 1.22, yel, bev=.05)]
    PIPE("hz", "trunk", [(CX + 5.4, 6.7 + by, 55.2), (CX + 5.1, 5.9 + by, 58.6), (CX + 4.2, 4.2 + by, 61.6), (CX + 3.3, 2.5 + by, 64.2)], .5, rub, [bn, bn, B("Dorso3"), B("Collo"), B("Testa")], 5, 4, mirror=True, ext=.4)
def belt(front=True):
    PLATE("belt", "trunk", T, (z(39.7), z(42.0)), (180, 539.9), web, B("Bacino"), (14, 1), off=.45, th=.45, hi=dict(na=60, nt=4)); BOX("buckle", "trunk", T.at(z(40.8), 0, 1.0), (2.8, .7, 2.2), steel, B("Bacino"), .2, skip="f")
    for i, (a, w, m) in enumerate(((31, 2.8, grey2), (150, 3.4, web))[0 if front else 1:]): pouch(f"po{i}", "trunk", T, z(39.9), a, (w, 1.9, 3.6), (m, grey), B("Bacino"), mirror=True)
    if front: PLATE("cod", "trunk", T, (z(35.4), z(39.4)), (-24, 24), grey, B("Bacino"), (2, 2), off=.3, th=.5, cut=(.45, .45, .06, .06), cl=.9)
# ---- legs (the left one; the right is its mirror)
def legs(r=(3.72, 3.4, 2.65, 2.55, 1.85), side=True, knee=True):
    G = leg_tube(lim(r, WL)); t = G.tz; LOFT("leg", "legs", G, suit, thigh(), [0, t(38), t(32), t(26), t(22.6), t(20.2), t(15.6), t(10), t(6.8)], 10, off=lambda q, a: .4 if q < t(9) else .1, seam=-90, hi=dict(nt=60, na=40), ext=1.3, mirror=True)
    into("leg", plate("tf", G, (t(36.2), t(24.6)), (-40, 34), grey, .12, .5, (.18, .18, .30, .30), cl=.35, bulge=.2), plate("tb", G, (t(35), t(25.4)), (140, 215), grey2, .1, .45, (.2, .2, .25, .25)), plate("sf", G, (t(18.9), t(5.4)), (-66, 66), grey, .15, .5, (.16, .16, .24, .24), ridge=.35, bulge=.1), plate("sy", G, (t(15.2), t(8.8)), (18, 58), yel, .72, .25, (.1, .3, .3, .1), cl=.3), plate("sb", G, (t(18.2), t(7.4)), (104, 256), grey2, .12, .5, (.2, .2, .15, .15)), *[plate(f"ts{q}", G, (t(q), t(q - 1)), (0, 359.9), web, .05, .2, na=40, nt=3, bev=.05) for q in (37.2, 26.4)])
    if side: PLATE("to", "legs", G, (t(38.4), t(25.6)), (42, 128), yel, B("SX Coscia"), (2, 2), off=.35, th=.5, cut=(.22, .10, .30, .22), cl=.35, bulge=.25, mirror=True)
    N = knee_tube(2.68 * WL)
    if knee: PLATE("kn", "knee", N, (.16, 1), (-62, 62), yel, B("SX Polpaccio"), (4, 3), off=.12, th=.6, cut=(.40, .40, .42, .42), cl=.42, bulge=.55, bev=.2, mirror=True); into("kn", plate("kn2", N, (.44, .74), (-16, 16), grey, 1.25, .35, (.25, .25, .25, .25), cl=.4))
    _, F, P = BOOT("boot", gl, rub, 7.6); into("boot", plate("toe", F, (.72, 1), (-86, 86), grey, .12, .35, (0, 0, .25, .25)), plate("ins", F, (.52, .70), (-78, 78), grey2, .15, .4, (.15, .15, .05, .05)), plate("an", Tube([(P(.1, 7.6), 2.3, 2.35), (P(0, 5.6), 2.25, 2.35)]), (.1, .9), (0, 359.9), grey2, .1, .3, na=40, nt=4)); return G
# ---- arms (the left one), hands, shoulder plates
def pads(wide=1.0, m=None, tall=1.0, lift=0.0, low_=None):
    S = V(SH) - V((8.7, .4, 57.4)); q = lambda x, y, z_: tuple(V((x + (x - 7.7) * (wide - 1) * .6, y, 57.4 + (z_ - 57.4) * tall + lift)) + S); D = Tube([(q(7.7, .3, 61.2), 1.6 * wide, 2.2 * wide), (q(8.7, .3, 60.4), 3.0 * wide, 3.4 * wide), (q(9.5, .3, 57.4), 3.7 * wide, 4.1 * wide), (q(10.1, .4, 53.6), 3.5 * wide, 3.8 * wide)], level=True)
    s = PLATE("pad", "pads", D, (.06, .74), (-28, 202), (m(D) if callable(m) else m) or ydec("pdec", (*on(D, .50, 84, .9), 1.5)), "pad_l", (6, 3), off=.25, th=.6, cut=(0, 0, .10, .10), bev=.2, hi=dict(nt=20, na=30), mirror=True, dens=1.1); PLATE("padb", "pads", D, (.76, .99), (-14, 188), low_ or grey, "pad_l", (5, 1), off=.1, th=.5, cut=(.02, .02, .10, .10), cl=.6, hi=dict(nt=6, na=30), mirror=True); return D
def arms(r=(2.85, 2.4, 2.1, 2.15, 1.5)):
    G = arm_tube(lim(r, W)); t = G.tz; LOFT("arm", "arms", G, suit, upper, [0, t(58.4), t(54), t(49.6), t(46.4), t(42.6), t(37.4)], 8, off=.15, seam=-90, caps=(.45, None), hi=dict(nt=44, na=30), mirror=True)
    PLATE("fo", "arms", G, (t(46), t(38.8)), (-10, 130), yel, B("SX Avambraccio"), (3, 2), off=.3, th=.5, cut=(.18, .18, .22, .22), bulge=.15, ridge=.2, mirror=True); into("arm", plate("fu", G, (t(44.2), t(39.6)), (160, 320), grey, .05, .4, (.2, .2, .2, .2)), plate("cu", G, (t(38.7), t(38.1)), (0, 359.9), web, .05, .3, na=36, nt=3))
    e = V(EL) + V((.1, 1.5, .1)); s = lo_cyl("el", "elbow", e + V((0, -.4, 0)), e + V((0, 1.6, 0)), 2.25, lambda p: B("SX Braccio superiore") if p.z > EL[2] + .6 else B("SX Avambraccio"), 1.4, 8, (0, 1), mirror=True); s.hi += [ball("el", e, 2.3, grey, (1, .72, 1)), cyl("elr", e + V((0, .9, 0)), e + V((0, 1.7, 0)), 1.35, grey, r2=1.1, bev=.2)]
    HAND("hand", gl, grey); return G
# ---- the helmet
def helmet(crown=True, light_=False, muzzle=True, crest=True):
    HB = B("Testa"); H = Tube([((CX, -1.7, 61.9), 2.68, 3.21, 2.78, 2.30), ((CX, -1.6, 63.2), 3.42, 4.39, 3.64, 2.40), ((CX, -1.5, 65.5), 3.96, 5.08, 4.39, 2.40), ((CX, -1.4, 67.9), 4.23, 5.08, 5.14, 2.35), ((CX, -1.3, 70.2), 4.23, 4.71, 5.24, 2.30), ((CX, -1.1, 72.4), 3.53, 3.75, 4.39, 2.20), ((CX, -.9, 73.75), 2.03, 2.14, 2.68), ((CX, -.9, 74.2), .54, .54, .64)], level=True); h = lambda q: H.tz(q + .95)
    LOFT("hd", "head", H, grey2, HB, [0, h(62.4), h(65.4), h(68.7), h(70.4), h(72.0), h(72.9), 1], 14, off=lambda t, a: .45 if t > h(69) or (abs(a if a < 180 else a - 360) > 95) else .2, caps=(None, .2), hi=dict(nt=36, na=48), ext=.9, dens=1.2)
    GLASS.append(dict(kind="band", part="hd", c=[CX, -1.45], z=[66.45, 69.65], a=74, eye=2.0))
    into("hd", plate("vis", H, (h(65.5), h(68.7)), (-74, 74), glass, .12, .3, (.10, .10, .02, .02), cl=.7, nt=10, na=36, bev=.08, ridge=.18), plate("vl", H, (h(66.7), h(67.25)), (-60, 60), light, .42, .12, nt=2, na=36, bev=.02, ridge=.18), *[plate(f"mv{i}", H, (h(63.0 + i * .75), h(63.35 + i * .75)), (-10, 10), dark, 1.2, .12, nt=2, bev=.03) for i in range(3)])
    if not light_: PLATE("brow", "head", H, (h(68.5), h(70.4)), (-80, 80), grey, HB, (6, 1), off=.25, th=.75, cut=(0, 0, .12, .12), cl=.9, ridge=.35, bev=.16, hi=dict(na=36), dens=1.2)
    for s in (-1, 1): into("hd", *([plate(f"cr{s}", H, (h(69.7), h(72.75)), (s * 11, s * 66), yel, .25, .4, (.0, .12, .05, .35), cl=.6), plate(f"crb{s}", H, (h(67.6), h(72.75)), (s * 100, s * 170), yel, .15, .45, (.1, .1, .3, .05), cl=.5)] if crown else []), plate(f"ck{s}", H, (h(62.4), h(65.5)), (s * 24, s * 84), grey, .1, .4, (.15, .35, .0, .0), cl=.8))
    p, n = on(H, h(66.6), 90, .3); CYL("er", "head", p - n * .4, p + n * .6, 1.55, grey, HB, n=8, bev=.2, caps=(0, 1), mirror=True, dens=1.2); into("er", cyl("er2", p + n * .5, p + n * .75, .95, dark), cyl("er3", p + n * .7, p + n * .82, .34, light, bev=.02))
    if crest: PLATE("crest", "head", H, (h(68.8), h(72.5)), (-7, 7), grey, HB, (1, 3), off=.3, th=.55, cut=(.1, .1, .3, .3)); PLATE("cresb", "head", H, (h(64), h(72.5)), (172, 188), grey, HB, (1, 4), off=.3, th=.55, cut=(.1, .1, .2, .2))
    if muzzle: PLATE("mz", "head", H, (h(62.3), h(65.6)), (-22, 22), grey2, HB, (2, 2), off=.45, th=.8, cut=(.22, .22, .10, .10), cl=.6, bev=.2, dens=1.2)
    into("hd", plate("nk", H, (h(62), h(66)), (128, 232), grey, .1, .45, (.15, .15, .1, .1))); return H
LOFT("collar", "collar", Tube([((CX, -.8, 60.4), 5.0, 3.9, 4.1, 2.2), ((CX, -.9, 61.9), 4.3, 3.9, 3.9, 2.2), ((CX, -1.1, 63.4), 3.9, 3.8, 3.7, 2.2)], level=True), grey2, lambda p: B("Dorso3") if p.z < 61 else B("Collo"), [0, .5, 1], 12, off=.05, hi=dict(nt=8, na=40))
hazard = lambda n: stripes(n, Y, (.012, .012, .013), BARE)
def crossed(n, col, *d, **k): return armour(n, col, k.get("wear", .6), .5, .5, metal=BARE, dec=[(CROSS, WHITE, *q, 0, .0) for q in d])
def cape(n, m, z1, span, wide=1.0, na=9, **k):
    C = Tube([((CX, -.2, 61.0), 8.6 * wide, 4.6, 6.6, 2.3), ((CX, 0, 56), 9.8 * wide, 5.6, 7.6, 2.4), ((CX, .2, 48), 10.0 * wide, 6, 8.0, 2.4), ((CX, .3, 40), 10.2 * wide, 6.4, 8.7, 2.4), ((CX, .4, 30), 10.8 * wide, 7, 9.7, 2.3), ((CX, .5, 21), 11.4 * wide, 7, 10.6, 2.3)], level=True)
    return CLOTH(n, "cape", C, m, low, span, lambda a: C.tz(z1), na, 6, both=True, fray=.012, **k), C
if CLS == "assault": chest_plates(); power_pack(); belt(); legs(); pads(); arms(); helmet()
if CLS == "heavy":        # twice the outline: a collar higher than the chin, shoulders like barrels, a box of belts on the back that feeds round the hip
    chest_plates(48.6, 59.4, 66, 1.3, .9); gorget(); belt(False); G = legs(); tassets(G, grey, 26.5, y=yel); pads(1.34, tall=1.12, lift=.7); arms(); helmet(crest=False, muzzle=False)
    pk = armour("pack", C, .7, dirt=.35, dec=[(DEC, Y, (CX, 12.5, 52.6), (0, 1, 0), 2.6, 0, .15)]); BOX("am", "pack", (CX, 9.0, 52.2), (14.5, 6.6, 11.6), pk, "pack", .5, skip="b"); into("am", *[box(f"amr{q}", (CX, 9.0, q), (14.9, 7.0, .9), yel if q > 50 else grey2, .2) for q in (47.6, 56.9)], *[box(f"aml{x}", (CX + x, 12.4, 57), (1.6, .7, 2.0), steel, .2) for x in (-4.6, 4.6)])
    CYL("dr", "pack", (CX - 5.2, 8.6, 60.4), (CX + 5.2, 8.6, 60.4), 2.7, grey, "pack", n=7, bev=.3); into("dr", *[cyl(f"dr{x}", (CX + x - .5, 8.6, 60.4), (CX + x + .5, 8.6, 60.4), 2.8, yel, bev=.1) for x in (-3.4, 3.4)])
    pts = [(CX - 6.4, 9.0, 47.4), (CX - 10.2, 6.0, 44.6), (CX - 10.6, .5, 43.6), (CX - 8.2, -5.0, 44.4), (CX - 4.4, -7.2, 45.4)]; brass = armour("brass", (.30, .19, .045), .5, metal=(.12, .09, .05)); PIPE("feed", "feed", pts, 1.15, dark, ["pack", B("Dorso"), B("Dorso"), B("Dorso"), B("Dorso"), B("Dorso")], 4, 5, ext=.8); P = [np.array(p, float) for p in pts]
    for n_ in ("belt", "feed", "gor", "dr"): piece(n_).soft = True             # round edges: fewer normals (a submodel holds 2048)
    BOX("fbx", "feed", (CX - 4.6, -6.9, 45.6), (3.4, 1.8, 3.4), grey, B("Dorso"), .25); into("feed", *[box(f"fd{i}", cr(P, (i + .5) / 26), (1.0, 1.0, 2.5), brass, .2, V((1, 0, 0)).rotation_difference(V(cr(P, min(1, (i + 1) / 26)) - cr(P, i / 26))).to_matrix()) for i in range(26)])
if CLS == "officer":      # a tall comb and a cape, no pack
    chest_plates(); belt(); legs(); pads(.9); arms(); helmet(crest=False)
    FN = [(-5.9, 70.6), (-5.3, 74.4), (-2.6, 77.4), (1.4, 78.4), (4.8, 77.2), (7.2, 73.8), (7.7, 69.2), (6.4, 65.2), (4.2, 66.5), (2.0, 71.0), (-2.0, 72.6)]; SLAB("fin", "fin", [(CX - .8, y, q) for y, q in FN], (1.6, 0, 0), yel, B("Testa"), .12, dens=1.1)
    m = cloth("cape", [tuple(q * .86 for q in Y), tuple(q * .72 for q in Y)], .10, 8, wr=.34, dec=[(DEC, K, (CX, 7.9, 50.5), (0, 1, .05), 3.9, 0, .15)], patchy=.25); s, CT = cape("cape", m, 25.5, (104, 256)); into("cape", plate("chm", CT, (CT.tz(27.6), CT.tz(24.9)), (104, 256), web, .3, .3, na=60, nt=4, wob=.4))
    into("torso", plate("sash", T, (z(46.6), z(47.6)), (-100, 100), yel, .9, .2, na=40, nt=4)); s = BOX("hol", "trunk", T.at(z(38.4), -96, 1.5), (2.2, 3.4, 5.6), web, B("DX Coscia"), .3)
if CLS == "engineer":     # tools: a crane arm over the shoulder, gas bottles, an apron, the welding shield pushed up
    hz = hazard("hz"); chest_plates(); belt(False); G = legs(); tassets(G, hz, 24.5, (-52, 46)); pads(); arms(); helmet(crest=False)
    pk = armour("pack", C, .7, dirt=.4, dec=[(DEC, Y, (CX - 1.5, 11.3, 53.4), (0, 1, 0), 2.2, 0, .15)]); BOX("tp", "pack", (CX - 1.5, 8.2, 52.6), (9.4, 6.0, 14.0), pk, "pack", .4, skip="b"); into("tp", box("tph", (CX - 1.5, 8.2, 47.2), (9.7, 6.3, 2.4), hz, .15), box("tpl", (CX - 1.5, 8.2, 59.0), (9.7, 6.3, .8), yel, .2), *[box(f"tpd{i}", (CX - 1.5, 11.2, 50.2 - i * .9 + 7.4), (6.5, .4, .4), dark, .1) for i in range(2)])
    CYL("gb", "pack", (CX + 5.6, 7.8, 46.4), (CX + 5.6, 7.8, 58.8), 2.1, yel, "pack", r2=1.7, n=7, bev=.6); into("gb", cyl("gb1", (CX + 5.6, 7.8, 49), (CX + 5.6, 7.8, 50.4), 2.2, dark), cyl("gb2", (CX + 5.6, 7.8, 58.6), (CX + 5.6, 7.8, 60.2), .8, steel))
    J = [V((CX - 5.2, 8.6, 58.5)), V((CX - 7.6, 10.0, 72.5)), V((CX - 9.0, 1.5, 77.5)), V((CX - 9.2, -3.2, 73.6))]
    for i, r in enumerate((1.15, .95, .7)): CYL(f"cr{i}", "crane", J[i], J[i + 1], r, (grey, yel, grey)[i], "pack", n=5, bev=.1)
    into("cr0", ball("cj0", J[1], 1.3, dark)); into("cr1", ball("cj1", J[2], 1.0, dark)); BOX("claw", "crane", J[3] + V((0, -.4, -.9)), (2.4, 1.2, 2.4), dark, "pack", .2, taper=(.5, .8))
    q = [(CX - 3.9, -7.0, 72.0), (CX + 3.9, -7.0, 72.0), (CX + 4.4, -9.6, 77.6), (CX + 3.0, -10.6, 80.0), (CX - 3.0, -10.6, 80.0), (CX - 4.4, -9.6, 77.6)]; SLAB("weld", "weld", q, (0, -.55, -.25), yel, B("Testa"), .12); into("weld", *[box(f"wel{i}", (CX, -9.35, 75.8), sz, m, .1, V((0, 1, 0)).rotation_difference(V((0, -.9, -.42))).to_matrix()) for i, sz, m in ((2, (6.6, .5, 3.2), dark), (3, (5.0, .9, 1.7), glass))])
if CLS == "medic":        # wide: a big case with a white cross, a rolled stretcher across the shoulders, bags at both hips
    wh = armour("white", (.50, .51, .48), .7, .5, .6, metal=BARE); chest_plates(); belt(); legs(); G = arms(); t = G.tz; H = helmet(); h = lambda q: H.tz(q + .95); pads(m=lambda D: crossed("cpad", C, (*on(D, .46, 84, .9), 1.9)), low_=yel)
    into("arm", plate("wb", G, (t(52.4), t(49.6)), (0, 359.9), cloth("wcl", [(.50, .51, .48)], .4, 13, wr=.12), .35, .3, nt=6, na=44, bev=.08, wob=.3)); into("brow", plate("bw", H, (h(68.9), h(70.0)), (-74, 74), wh, 1.02, .12, na=36, nt=3, bev=.03, ridge=.35))
    BOX("mb", "pack", (CX, 8.7, 51.0), (13.2, 6.4, 11.8), crossed("cbox", C, ((CX, 12.0, 50.4), (0, 1, 0), 4.0)), "pack", .7, skip="b"); into("mb", box("mbl", (CX, 8.7, 56.3), (13.5, 6.7, 1.3), yel, .3), box("mbs", (CX, 8.7, 45.2), (13.4, 6.6, .5), wh, .1))
    can = cloth("canvas", [(.105, .10, .085), (.075, .072, .06)], .3, 12, wr=.15); CYL("str", "pack", (CX - 10.2, 7.6, 60.0), (CX + 10.2, 7.6, 60.0), 2.1, can, "pack", n=7, bev=.5); into("str", *[cyl(f"stb{x}", (CX + x - .5, 7.6, 60), (CX + x + .5, 7.6, 60), 2.2, m_, bev=.1) for x, m_ in ((-6.5, yel), (6.5, yel), (0, web))])
    s = pouch("hb", "trunk", T, z(37.6), 122, (5.2, 3.6, 6.8), (crossed("cbag", C2, (tuple(on(T, z(37.4), 122, 3.9)[0]), tuple(on(T, z(37.4), 122, 3.9)[1]), 1.6)), grey), B("Bacino"), 2.2, 1.6, mirror=True)
if CLS == "marksman":     # slim, a long cloak, one long eye, the rifle's case across the back
    chest_plates(a1=50, yoke=False); belt(False); legs(side=False); arms(); helmet(crest=False)
    MT = Tube([((CX, -.9, 63.6), 4.6, 4.4, 4.6), ((CX, -.6, 62.4), 7.2, 5.2, 6.1, 2.1), ((CX, -.4, 61.0), 10.6, 5.8, 7.3, 2.3), ((CX, -.4, 58.2), 12.9, 6.8, 8.5, 2.4), ((CX, -.4, 54.6), 13.5, 7.2, 9.2, 2.4), ((CX, -.3, 50), 13.5, 7.4, 9.7, 2.4)], level=True)
    def mb(p): x = p.x - CX; return B("Collo") if p.z > 63 else B("Dorso3") if p.z > 61.6 else ("pad_l" if x > 0 else "pad_r") if abs(x) > 7.2 and not (p.y > 3 and p.z < 53) else "pack" if p.y > 2.5 else B("Dorso3") if p.z > 57.4 else B("Dorso2")
    fr = lambda a: abs((a + 180) % 360 - 180); yc = cloth("ycl", [tuple(q * .86 for q in Y), tuple(q * .62 for q in Y)], .14, 9, wr=.28, patchy=.25)
    CLOTH("mantle", "mantle", MT, yc, mb, (0, 360), lambda a: .80 - .34 * max(0, 1 - fr(a) / 70) - .10 * max(0, 1 - abs(fr(a) - 90) / 40), 20, 4, wave=.6, lift=.2, both=True)
    cc = cloth("ccl", [(.030, .030, .033), (.018, .018, .020)], .14, 9, wr=.32, dec=[(DEC, Y, (CX, 9.0, 38.5), (0, 1, .1), 3.4, 0, .15)]); s, CT = cape("cape", cc, 19.5, (100, 260), .98, 9); into("cape", plate("chm", CT, (CT.tz(23.2), CT.tz(20.4)), (100, 260), yc, .3, .3, na=60, nt=4, wob=.4))
    CYL("scope", "scope", (CX - 2.0, -5.6, 68.1), (CX - 2.0, -11.6, 68.1), 1.25, grey, B("Testa"), r2=1.6, n=8, bev=.15); into("scope", cyl("sc1", (CX - 2.0, -11.0, 68.1), (CX - 2.0, -11.7, 68.1), 1.62, yel, bev=.1), cyl("sc2", (CX - 2.0, -11.3, 68.1), (CX - 2.0, -11.8, 68.1), 1.2, light, bev=.02), cyl("sc3", (CX - 2.0, -7.6, 68.1), (CX - 2.0, -8.6, 68.1), 1.5, dark, bev=.1))
    CYL("rcase", "pack", (CX + 6.4, 10.3, 43.0), (CX - 6.0, 9.6, 73.0), 1.45, grey, "pack", n=6, bev=.3); into("rcase", *[cyl(f"rcy{i}", V((CX + 6.4, 10.3, 43.0)).lerp(V((CX - 6.0, 9.6, 73.0)), f), V((CX + 6.4, 10.3, 43.0)).lerp(V((CX - 6.0, 9.6, 73.0)), f + .035), 1.55, yel, bev=.05) for i, f in enumerate((.06, .86))])
if CLS == "breacher":     # heavy in front: a blast plate from chin to belly with shells across it, a plate on the forearm
    belt(False); G = legs(); tassets(G, yel, 25, (-52, 46)); arms(); pads(1.14, tall=1.05); helmet(crest=False); back_yoke()
    PLATE("bl", "blast", T, (z(45.0), z(60.4)), (-62, 62), ydec("bdec", (*on(T, z(57.0), 0, 3.2), 2.3)), chest, (6, 4), off=2.0, th=1.1, cut=(.14, .14, .20, .20), cl=.26, bulge=.5, bev=.3, ext=1.0); into("bl", plate("blh", T, (z(45.6), z(47.6)), (-46, 46), hazard("hz"), 2.95, .4, na=40, nt=4), *[bolt(f"bb{a}{q}", on(T, z(q), a, 3.3), .32) for a in (-50, 50) for q in (50, 58)])
    brass = armour("brass", (.50, .32, .07), .3, metal=(.2, .15, .08)); PLATE("shl", "blast", T, (z(48.7), z(52.7)), (-47, 47), web, chest, (6, 1), off=3.3, th=1.0, cut=(0, 0, 0, 0), hi=dict(na=40)); into("shl", *[c for i in range(12) for p, n in [on(T, z(50.7), -44 + 8 * i, 4.35)] for c in (cyl(f"sh{i}", p + V((0, 0, -1.0)), p + V((0, 0, 1.75)), .66, plain("shell", (.20, .20, .19), .5), bev=.12), cyl(f"sb{i}", p + V((0, 0, -1.75)), p + V((0, 0, -.8)), .7, brass, bev=.08))])
    GF = Tube([((CX, -1.0, 60.6), 8.6, 7.4, 6.4, 2.4), ((CX, -1.3, 63.2), 7.9, 7.8, 6.4, 2.4), ((CX, -1.4, 65.9), 7.5, 7.7, 6.4, 2.4)], level=True); s = PLATE("ng", "collar", GF, (0, 1), (-100, 100), grey, B("Dorso3"), (8, 1), off=0, th=.7, cut=(0, 0, .10, .10), cl=.8, hi=dict(na=50), lok=dict(sink=.1)); s.both = True; into("ng", plate("ng2", GF, (.70, .97), (-74, 74), yel, .72, .2, na=50, nt=4))
    q = [(-6.2, 38.0), (-6.2, 48.5), (-4.4, 51.5), (4.6, 51.5), (6.2, 48.5), (6.2, 38.0), (4.0, 34.2), (-3.8, 34.2)]; SX = lambda w: EL[0] + (w - EL[2]) * (WR[0] - EL[0]) / (WR[2] - EL[2]) + 2.0; tilt = V((0, 0, 1)).rotation_difference(V((SX(1) - SX(0), 0, 1))).to_matrix(); SLAB("shield", "shield", [(SX(w), y - 1.8, w) for y, w in q], (1.0, 0, 0), grey, B("SX Avambraccio"), .15)
    into("shield", box("shy", (SX(43.6) + 1.05, -1.8, 43.6), (.35, 9.6, 11.6), yel, .12, tilt), box("shh", (SX(36.6) + 1.15, -1.8, 36.6), (.35, 7.0, 1.6), dark, .08, tilt), box("shs", (SX(47) + 1.2, -1.8, 47.0), (.4, 6.0, 1.1), dark, .1, tilt))
if CLS == "recon":        # the bare outline: no plates that stand out, a scarf, one long antenna
    chest_plates(51.4, 58.4, 50, .7, .4); belt(False); GL = legs(side=False); G = arms(); helmet(light_=True, muzzle=False, crest=False); t, tl = G.tz, GL.tz
    into("arm", plate("yb", G, (t(57.2), t(50.8)), (20, 160), yel, .1, .45, (.2, .2, .25, .25), cl=.3)); into("leg", plate("yt", GL, (tl(35.4), tl(27)), (52, 126), yel, .1, .45, (.2, .2, .25, .25), cl=.3))
    yc = cloth("ycl", [tuple(q * .86 for q in Y), tuple(q * .60 for q in Y)], .2, 9, wr=.28, patchy=.3); SC = Tube([((CX, -.7, 59.8), 7.4, 5.4, 5.6), ((CX, -.9, 61.4), 6.0, 5.6, 5.0), ((CX, -1.1, 63.0), 5.1, 5.3, 4.7), ((CX, -1.2, 64.2), 4.5, 4.7, 4.3)], level=True); LOFT("scarf", "collar", SC, yc, lambda p: B("Dorso3") if p.z < 61 else B("Collo"), [0, .36, .7, 1], 10, off=.1, hi=dict(nt=24, na=60, wob=.4, folds=1.0, fs=.6))
    C_ = Tube([((CX + 1.5, .2, 61.6), 7, 5, 5.6), ((CX + 2, .5, 55), 7, 5, 6.6), ((CX + 2.5, .8, 46), 7, 5, 8.0)], level=True); CLOTH("tail", "cape", C_, yc, low, (138, 176), lambda a: .92, 3, 4, both=True, fine=(40, 30))
    BOX("rad", "pack", (CX - 3.4, 5.9, 53.6), (5.4, 2.6, 7.2), grey2, "pack", .35, skip="b"); into("rad", box("rad2", (CX - 3.4, 7.2, 55.6), (4.0, .4, 1.6), yel, .1)); CYL("ant", "ant", (CX + 5.2, -.2, 68.4), (CX + 6.8, 3.4, 87.5), .32, dark, B("Testa"), r2=.13, n=3, bev=0, ext=.3); BOX("tip", "ant", (CX + 6.8, 3.4, 87.6), (.8, .8, 1.3), yel, B("Testa"), .1)
bake(os.path.join(SRC, f"hel_{CLS}.png"), SIZE, SAMPLES); write(os.path.join(SRC, f"hel_{CLS}.json"))
